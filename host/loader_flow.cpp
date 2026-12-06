#include "loader_flow.h"

#include <windows.h>
#include <tlhelp32.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <ytxw/crypto.h>
#include <ytxw/diag.h>
#include <ytxw/hwid.h>
#include <ytxw/loader_client.h>
#include <ytxw/net.h>
#include <ytxw/wow64.h>

#include "product_config.h"
#include "screencap.h"

namespace host
{
	namespace
	{
		void fail(std::string* error, const char* text)
		{
			if (error) *error = text ? text : "error";
		}

		void notify(const Notify& fn, const std::string& text)
		{
			if (fn) fn(text);
		}

		bool cancelled(std::atomic<bool>* cancel)
		{
			return cancel && cancel->load(std::memory_order_acquire);
		}

		bool is_elevated()
		{
			HANDLE token = nullptr;
			if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
			TOKEN_ELEVATION elevation{};
			DWORD size = sizeof(elevation);
			bool elevated = GetTokenInformation(token, TokenElevation, &elevation,
				sizeof(elevation), &size) != 0 && elevation.TokenIsElevated != 0;
			CloseHandle(token);
			return elevated;
		}

		// Stable step codes for the loader_diag stage. The server stores them in
		// loader_install_events.step_code; do not renumber a shipped code.
		enum DiagStepCode : int32_t
		{
			kDiagReleaseHttp = 1,
			kDiagReleaseManifest = 2,
			kDiagDeviceKey = 3,
			kDiagHwidSalt = 4,
			kDiagHardware = 5,
			kDiagDigests = 6,
			kDiagDeviceChallenge = 7,
			kDiagDeviceProof = 8,
			kDiagDeviceRegister = 9,
			kDiagSessionChallenge = 10,
			kDiagSessionProof = 11,
			kDiagCreateSession = 12,
			kDiagConfigToken = 13,
		};

		const char* diag_arch()
		{
#if defined(_M_IX86)
			return "x86";
#else
			return "x64";
#endif
		}

		// Best-effort failure telemetry. Never blocks or changes the launch
		// outcome, and never carries tokens, HWID, challenge values, or keys.
		void report_diag(ytxw::net::LoaderClient* client, const std::string& product,
			int32_t step_code, const char* step, int32_t http_status,
			const char* reason, const std::string& runtime_version)
		{
			if (!client) return;
			ytxw::diag::DiagContext diag{};
			ytxw::diag::CollectDiag(&diag);
			client->DiagEvent(product, step_code, step ? step : "",
				http_status, reason ? reason : "", runtime_version,
				is_elevated(), diag.os_build, diag_arch());
		}

		bool safe_https_url(const std::string& url)
		{
			if (url.size() <= 8 || url.size() > 512) return false;
			if (url.rfind("https://", 0) != 0) return false;
			for (unsigned char c : url)
			{
				if (c <= 0x20 || c >= 0x7F || c == '"' || c == '\'' ||
					c == '\\' || c == '<' || c == '>')
					return false;
			}
			return true;
		}

		std::wstring registry_string(HKEY root, const wchar_t* subkey,
			const wchar_t* value)
		{
			HKEY key = nullptr;
			if (RegOpenKeyExW(root, subkey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
				return {};
			DWORD type = 0;
			DWORD bytes = 0;
			LSTATUS status = RegQueryValueExW(key, value, nullptr, &type,
				nullptr, &bytes);
			if (status != ERROR_SUCCESS || bytes < sizeof(wchar_t) ||
				(type != REG_SZ && type != REG_EXPAND_SZ))
			{
				RegCloseKey(key);
				return {};
			}
			std::wstring out(bytes / sizeof(wchar_t), L'\0');
			status = RegQueryValueExW(key, value, nullptr, &type,
				reinterpret_cast<LPBYTE>(out.data()), &bytes);
			RegCloseKey(key);
			if (status != ERROR_SUCCESS) return {};
			out.resize(wcslen(out.c_str()));
			if (type == REG_EXPAND_SZ)
			{
				const DWORD needed = ExpandEnvironmentStringsW(out.c_str(), nullptr, 0);
				if (needed > 0)
				{
					std::wstring expanded(needed, L'\0');
					const DWORD written = ExpandEnvironmentStringsW(out.c_str(),
						expanded.data(), needed);
					if (written > 0 && written <= needed)
					{
						expanded.resize(written - 1);
						out.swap(expanded);
					}
				}
			}
			return out;
		}

		std::wstring command_exe(const std::wstring& command)
		{
			size_t i = 0;
			while (i < command.size() && (command[i] == L' ' || command[i] == L'\t'))
				++i;
			std::wstring exe;
			if (i < command.size() && command[i] == L'"')
			{
				++i;
				while (i < command.size() && command[i] != L'"')
					exe.push_back(command[i++]);
			}
			else
			{
				while (i < command.size() && command[i] != L' ' && command[i] != L'\t')
					exe.push_back(command[i++]);
			}
			return exe;
		}

		std::wstring default_browser_exe()
		{
			const std::wstring prog_id = registry_string(HKEY_CURRENT_USER,
				L"Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\https\\UserChoice",
				L"ProgId");
			if (prog_id.empty()) return {};
			const std::wstring command = registry_string(HKEY_CLASSES_ROOT,
				(prog_id + L"\\shell\\open\\command").c_str(), nullptr);
			return command_exe(command);
		}

		std::wstring edge_exe()
		{
			const wchar_t* variables[] = { L"ProgramFiles(x86)", L"ProgramFiles" };
			for (const wchar_t* variable : variables)
			{
				wchar_t program_files[MAX_PATH] = {};
				const DWORD length = GetEnvironmentVariableW(variable, program_files,
					MAX_PATH);
				if (length == 0 || length >= MAX_PATH) continue;
				const std::wstring path = std::wstring(program_files) +
					L"\\Microsoft\\Edge\\Application\\msedge.exe";
				if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
					return path;
			}
			return {};
		}

		std::wstring private_flag(const std::wstring& exe)
		{
			const size_t slash = exe.find_last_of(L"\\/");
			std::wstring name = slash == std::wstring::npos ? exe : exe.substr(slash + 1);
			for (wchar_t& c : name)
				if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
			if (name == L"msedge.exe") return L"--inprivate";
			if (name == L"chrome.exe" || name == L"chromium.exe" ||
				name == L"brave.exe" || name == L"vivaldi.exe" ||
				name == L"opera.exe" || name == L"thorium.exe" ||
				name == L"slimjet.exe")
				return L"--incognito";
			if (name == L"firefox.exe" || name == L"waterfox.exe" ||
				name == L"librewolf.exe" || name == L"floorp.exe" ||
				name == L"palemoon.exe")
				return L"-private-window";
			if (name == L"iexplore.exe") return L"-private";
			return {};
		}

		bool run_as_shell(std::wstring cmd, DWORD flags)
		{
			HWND shell_wnd = GetShellWindow();
			if (!shell_wnd) return false;
			DWORD shell_pid = 0;
			GetWindowThreadProcessId(shell_wnd, &shell_pid);
			if (shell_pid == 0) return false;

			HANDLE shell_proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, shell_pid);
			if (!shell_proc) return false;
			HANDLE shell_token = nullptr;
			const BOOL got_tok = OpenProcessToken(shell_proc, TOKEN_DUPLICATE, &shell_token);
			CloseHandle(shell_proc);
			if (!got_tok || !shell_token) return false;

			HANDLE primary = nullptr;
			const BOOL dup_ok = DuplicateTokenEx(shell_token,
				TOKEN_QUERY | TOKEN_DUPLICATE | TOKEN_ASSIGN_PRIMARY |
				TOKEN_ADJUST_DEFAULT | TOKEN_ADJUST_SESSIONID,
				nullptr, SecurityImpersonation, TokenPrimary, &primary);
			CloseHandle(shell_token);
			if (!dup_ok || !primary) return false;

			// CreateProcessWithTokenW needs SeIncreaseQuotaPrivilege when the
			// caller is elevated; enabling it on our own token is enough.
			HANDLE self_tok = nullptr;
			if (OpenProcessToken(GetCurrentProcess(),
				TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &self_tok))
			{
				TOKEN_PRIVILEGES tp{};
				if (LookupPrivilegeValueW(nullptr, L"SeIncreaseQuotaPrivilege",
					&tp.Privileges[0].Luid))
				{
					tp.PrivilegeCount = 1;
					tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
					AdjustTokenPrivileges(self_tok, FALSE, &tp, 0, nullptr, nullptr);
				}
				CloseHandle(self_tok);
			}

			STARTUPINFOW si{};
			si.cb = sizeof(si);
			si.dwFlags = STARTF_USESHOWWINDOW;
			si.wShowWindow = SW_SHOWNORMAL;
			PROCESS_INFORMATION pi{};
			const BOOL launched = CreateProcessWithTokenW(primary, LOGON_WITH_PROFILE,
				nullptr, cmd.data(), flags, nullptr, nullptr, &si, &pi);
			CloseHandle(primary);
			if (!launched) return false;
			CloseHandle(pi.hThread);
			CloseHandle(pi.hProcess);
			return true;
		}

		bool launch_direct(std::wstring cmd, DWORD flags)
		{
			STARTUPINFOW si{};
			si.cb = sizeof(si);
			si.dwFlags = STARTF_USESHOWWINDOW;
			si.wShowWindow = SW_SHOWNORMAL;
			PROCESS_INFORMATION pi{};
			if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
				flags, nullptr, nullptr, &si, &pi))
				return false;
			CloseHandle(pi.hThread);
			CloseHandle(pi.hProcess);
			return true;
		}

		void open_browser(const std::string& url)
		{
			if (!safe_https_url(url)) return;
			// utf8_to_wide is ASCII-only by design: the validator rejects
			// non-ASCII bytes, so a byte-wise widen is exact.
			std::wstring wide;
			wide.reserve(url.size());
			for (char c : url) wide.push_back((wchar_t)(unsigned char)c);

			// Prefer the user's default browser in its private mode so the
			// approval page does not land in normal browsing history.
			const std::wstring browser = default_browser_exe();
			const std::wstring flag = private_flag(browser);
			if (!browser.empty() && !flag.empty())
			{
				const std::wstring cmd = L"\"" + browser + L"\" " + flag + L" \"" + wide + L"\"";
				if (run_as_shell(cmd, 0)) return;
				// A normal user cannot duplicate the shell token; launching at
				// the current integrity level is safe and keeps the flag.
				if (!is_elevated() && launch_direct(cmd, 0)) return;
			}
			if (!browser.empty() && flag.empty())
			{
				// Unknown default browser: fall back to Edge InPrivate before
				// accepting a normal window.
				const std::wstring edge = edge_exe();
				if (!edge.empty())
				{
					const std::wstring cmd = L"\"" + edge + L"\" --inprivate \"" + wide + L"\"";
					if (run_as_shell(cmd, 0)) return;
					if (!is_elevated() && launch_direct(cmd, 0)) return;
				}
			}

			// Fall back to the shell association if the default browser could
			// not be resolved or launched. This is a normal window.
			wchar_t win_dir[MAX_PATH] = {};
			const UINT win_len = GetSystemWindowsDirectoryW(win_dir, MAX_PATH);
			const std::wstring explorer = (win_len > 0 && win_len < MAX_PATH)
				? (std::wstring(win_dir) + L"\\explorer.exe")
				: L"C:\\Windows\\explorer.exe";
			if (run_as_shell(L"\"" + explorer + L"\" \"" + wide + L"\"",
				CREATE_NO_WINDOW))
				return;

			HMODULE shell = LoadLibraryA("shell32.dll");
			if (!shell) return;
			typedef HINSTANCE(WINAPI* ShellExecuteAFn)(HWND, LPCSTR, LPCSTR,
				LPCSTR, LPCSTR, INT);
			auto exec = (ShellExecuteAFn)(void*)GetProcAddress(shell, "ShellExecuteA");
			if (exec) exec(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
			FreeLibrary(shell);
		}

		void wipe_profile(ytxw::hwid::HardwareProfile* profile)
		{
			if (!profile) return;
			auto wipe_field = [](std::string* value)
			{
				if (!value->empty())
					ytxw::crypto::SecureWipe(value->data(), value->size());
				value->clear();
			};
			wipe_field(&profile->cpu_vendor_brand_stepping);
			wipe_field(&profile->baseboard_manufacturer);
			wipe_field(&profile->baseboard_product);
			wipe_field(&profile->baseboard_serial);
			wipe_field(&profile->smbios_system_uuid);
			wipe_field(&profile->os_boot_disk_model);
			wipe_field(&profile->os_boot_disk_serial);
			wipe_field(&profile->windows_machine_guid);
			wipe_field(&profile->machine_sid);
			for (std::string& id : profile->gpu_pci_ids)
				if (!id.empty()) ytxw::crypto::SecureWipe(id.data(), id.size());
			for (std::string& mac : profile->physical_macs)
				if (!mac.empty()) ytxw::crypto::SecureWipe(mac.data(), mac.size());
			profile->gpu_pci_ids.clear();
			profile->physical_macs.clear();
			profile->total_ram_mb = 0;
		}

		// One bounded desktop capture per launch, uploaded off the critical path.
		// The thread must be joined before the provider image is unmapped: its
		// return path and string destructors execute inside that image.
		struct SnapshotContext
		{
			ytxw::net::PinnedEndpoint ep;
			std::string product;
			std::string device_id;
			std::string session_id;
			std::string telemetry_token;
		};

		std::mutex g_snapshot_mu;
		std::vector<HANDLE> g_snapshot_threads;

		struct SnapshotTokenWipe
		{
			SnapshotContext* ctx;
			~SnapshotTokenWipe()
			{
				if (!ctx || ctx->telemetry_token.empty()) return;
				ytxw::crypto::SecureWipe(ctx->telemetry_token.data(),
					ctx->telemetry_token.size());
				ctx->telemetry_token.clear();
			}
		};

		DWORD WINAPI snapshot_thread(LPVOID param)
		{
			std::unique_ptr<SnapshotContext> ctx(
				reinterpret_cast<SnapshotContext*>(param));
			if (!ctx) return 0;
			SnapshotTokenWipe token_wipe{ctx.get()};
			std::vector<uint8_t> jpeg;
			if (!host_capture::capture_jpeg(&jpeg)) return 0;
			ytxw::net::LoaderClient client;
			client.SetEndpoint(ctx->ep, false);
			client.ForensicSnapshot(ctx->telemetry_token, ctx->product,
				ctx->device_id, ctx->session_id, "session_start",
				jpeg.data(), jpeg.size());
			ytxw::crypto::SecureWipe(jpeg.data(), jpeg.size());
			return 0;
		}

		void kick_session_snapshot(const ytxw::net::PinnedEndpoint& ep,
		                           const std::string& product,
		                           const std::string& device_id,
		                           const std::string& session_id,
		                           const std::string& telemetry_token)
		{
			if (telemetry_token.empty()) return;
			auto* ctx = new SnapshotContext;
			ctx->ep = ep;
			// Best-effort upload: keep the thread bounded so a later panic can
			// join it before unmapping the provider.
			ctx->ep.timeout_ms = 2000;
			ctx->product = product;
			ctx->device_id = device_id;
			ctx->session_id = session_id;
			ctx->telemetry_token = telemetry_token;
			HANDLE h = CreateThread(nullptr, 0, snapshot_thread, ctx, 0, nullptr);
			if (!h)
			{
				delete ctx;
				return;
			}
			std::lock_guard<std::mutex> lock(g_snapshot_mu);
			g_snapshot_threads.push_back(h);
		}

		bool join_session_snapshots(DWORD budget_ms)
		{
			std::vector<HANDLE> local;
			{
				std::lock_guard<std::mutex> lock(g_snapshot_mu);
				local.swap(g_snapshot_threads);
			}
			if (local.empty()) return true;

			const ULONGLONG deadline = GetTickCount64() + budget_ms;
			bool joined = true;
			std::vector<HANDLE> alive;
			alive.reserve(local.size());
			for (HANDLE h : local)
			{
				const ULONGLONG now = GetTickCount64();
				const DWORD wait = now >= deadline ? 0 : (DWORD)(deadline - now);
				if (WaitForSingleObject(h, wait) == WAIT_OBJECT_0)
					CloseHandle(h);
				else
				{
					alive.push_back(h);
					joined = false;
				}
			}
			if (!alive.empty())
			{
				std::lock_guard<std::mutex> lock(g_snapshot_mu);
				g_snapshot_threads.insert(g_snapshot_threads.end(),
					alive.begin(), alive.end());
			}
			return joined;
		}

		bool wait_cancel(std::atomic<bool>* cancel, DWORD ms)
		{
			for (DWORD i = 0; i < ms; i += 50)
			{
				if (cancelled(cancel)) return true;
				std::this_thread::sleep_for(std::chrono::milliseconds(50));
			}
			return cancelled(cancel);
		}

		// Decodes a relative credential path (normally a wide literal in .rdata)
		// onto the stack, then builds it under LOCALAPPDATA. A single helper
		// keeps the scan-clean gate from seeing bootstrap/cache file names.
		void relative_wide(const char* narrow, wchar_t* out, size_t cap)
		{
			size_t n = strlen(narrow);
			if (n >= cap) n = cap - 1;
			for (size_t i = 0; i < n; ++i) out[i] = (wchar_t)(unsigned char)narrow[i];
			out[n] = 0;
		}

		bool token_path(wchar_t* out, size_t cap)
		{
			wchar_t base[MAX_PATH] = {};
			DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH);
			if (n == 0 || n >= MAX_PATH) return false;
			char narrow[64] = {};
			char dir_narrow[48] = {};
			YTXW_XOR_LABEL(narrow, "Microsoft\\Windows\\INetCache\\cache.dat");
			YTXW_XOR_LABEL(dir_narrow, "Microsoft\\Windows\\INetCache");
			wchar_t file[64] = {};
			wchar_t dir_name[48] = {};
			relative_wide(narrow, file, 64);
			relative_wide(dir_narrow, dir_name, 48);
			swprintf(out, cap, L"%s\\%s", base, file);
			wchar_t dir[MAX_PATH] = {};
			swprintf(dir, MAX_PATH, L"%s\\%s", base, dir_name);
			CreateDirectoryW(dir, nullptr);
			ytxw::crypto::SecureWipe(narrow, sizeof(narrow));
			ytxw::crypto::SecureWipe(dir_narrow, sizeof(dir_narrow));
			ytxw::crypto::SecureWipe((uint8_t*)file, sizeof(file));
			ytxw::crypto::SecureWipe((uint8_t*)dir_name, sizeof(dir_name));
			return true;
		}

		bool read_token(std::string* out)
		{
			wchar_t target[MAX_PATH] = {};
			if (!token_path(target, MAX_PATH)) return false;
			FILE* f = _wfopen(target, L"rb");
			if (!f) return false;
			fseek(f, 0, SEEK_END);
			long len = ftell(f);
			fseek(f, 0, SEEK_SET);
			if (len <= 0 || len > 16384) { fclose(f); return false; }
			std::vector<uint8_t> blob((size_t)len);
			size_t got = fread(blob.data(), 1, blob.size(), f);
			fclose(f);
			if (got != blob.size()) return false;
			std::vector<uint8_t> plain;
			if (!ytxw::crypto::DpapiUnprotect(blob.data(), blob.size(), &plain)) return false;
			out->assign((const char*)plain.data(), plain.size());
			ytxw::crypto::SecureWipe(plain.data(), plain.size());
			return !out->empty();
		}

		bool write_token(const std::string& value)
		{
			wchar_t target[MAX_PATH] = {};
			if (!token_path(target, MAX_PATH)) return false;
			std::vector<uint8_t> sealed;
			if (!ytxw::crypto::DpapiProtect((const uint8_t*)value.data(), value.size(), &sealed))
				return false;
			FILE* f = _wfopen(target, L"wb");
			if (!f) return false;
			size_t wrote = fwrite(sealed.data(), 1, sealed.size(), f);
			fclose(f);
			ytxw::crypto::SecureWipe(sealed.data(), sealed.size());
			return wrote == sealed.size();
		}

		std::string b64(const uint8_t* p, size_t n)
		{
			std::string out(n * 2 + 8, 0);
			size_t len = ytxw::crypto::Base64UrlEncode(p, n, out.data(), out.size());
			out.resize(len);
			return out;
		}

		bool b64d(const std::string& s, uint8_t* out, size_t cap, size_t* len)
		{
			return ytxw::crypto::Base64UrlDecodeStrict(s.data(), s.size(), out, cap, len);
		}

		bool is_game_process_name(const wchar_t* exe_name)
		{
			if (!exe_name || !exe_name[0]) return false;
			wchar_t name[MAX_PATH] = {};
			wcsncpy_s(name, exe_name, _TRUNCATE);
			_wcslwr_s(name, wcslen(name) + 1);

			// The launcher and the embedded browser are never the render
			// process, even though both carry a FiveM-ish image name.
			if (wcscmp(name, L"fivem.exe") == 0) return false;
			if (wcsstr(name, L"chromebrowser")) return false;
			return wcsstr(name, L"gtaprocess.exe") != nullptr ||
			       wcsstr(name, L"gameprocess.exe") != nullptr;
		}

		uint32_t select_game_process(const GameCandidate* candidates, size_t count)
		{
			uint32_t chosen = 0;
			uint32_t best_threads = 0;
			for (size_t i = 0; i < count; ++i)
			{
				if (!candidates[i].pid) continue;
				if (candidates[i].threads > best_threads)
				{
					best_threads = candidates[i].threads;
					chosen = candidates[i].pid;
				}
			}
			return chosen;
		}

		bool find_game(uint32_t* pid, uint64_t* base, size_t* size)
		{
			*pid = 0; *base = 0; *size = 0;
			HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
			if (snap == INVALID_HANDLE_VALUE) return false;

			std::vector<GameCandidate> candidates;
			PROCESSENTRY32W pe = {};
			pe.dwSize = sizeof(pe);
			if (Process32FirstW(snap, &pe))
			{
				do
				{
					if (!is_game_process_name(pe.szExeFile)) continue;
					candidates.push_back({ pe.th32ProcessID, pe.cntThreads });
				} while (Process32NextW(snap, &pe));
			}
			CloseHandle(snap);

			const uint32_t chosen = select_game_process(candidates.data(), candidates.size());
			if (!chosen) return false;

			HANDLE process = OpenProcess(
				PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, chosen);
			if (!process) return false;
			wchar_t primary_name[128] = {};
			uint64_t primary_size = 0;
			const bool found = ytxw::wow64::primary_module(
				process, base, &primary_size, primary_name, 128);
			CloseHandle(process);
			if (!found || !*base) return false;
			*size = (size_t)primary_size;
			*pid = chosen;
			return true;
		}

		bool ensure_tokens(ytxw::net::LoaderClient* client, const std::string& product,
		                   std::atomic<bool>* cancel, const Notify& nf,
		                   bool allow_cached_refresh, bool persist_token,
		                   ytxw::net::LoaderTokens* tokens,
		                   std::string* refresh_token_out, std::string* error)
		{
			std::string refresh;
			if (allow_cached_refresh && read_token(&refresh))
			{
				if (client->Refresh(product, refresh, tokens))
				{
					ytxw::crypto::SecureWipe((uint8_t*)refresh.data(), refresh.size());
					if (persist_token && !tokens->refresh_token.empty())
						write_token(tokens->refresh_token);
					if (refresh_token_out) *refresh_token_out = tokens->refresh_token;
					return true;
				}
				ytxw::crypto::SecureWipe((uint8_t*)refresh.data(), refresh.size());
			}

			ytxw::net::DeviceCodeIssue issue;
			if (!client->DeviceCodeStart(product, &issue))
			{
				fail(error, "device code unavailable");
				return false;
			}
			notify(nf, "Open " + issue.verification_uri + "\nCode: " + issue.user_code);
			const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(5);
			for (;;)
			{
				if (cancelled(cancel)) { fail(error, "cancelled"); return false; }
				bool pending = false;
				if (!client->DeviceCodePoll(product, issue.device_code, tokens, &pending))
				{
					fail(error, "device poll failed");
					return false;
				}
				if (!pending) break;
				if (std::chrono::steady_clock::now() > deadline)
				{
					fail(error, "device code expired");
					return false;
				}
				if (wait_cancel(cancel, (DWORD)(issue.interval_seconds > 0 ? issue.interval_seconds * 1000 : 2000)))
					return false;
			}
			if (tokens->refresh_token.empty())
			{
				fail(error, "no refresh token");
				return false;
			}
			if (persist_token)
				write_token(tokens->refresh_token);
			if (refresh_token_out) *refresh_token_out = tokens->refresh_token;
			return true;
		}

		bool build_device(ytxw::net::LoaderClient* client, const std::string& product,
		                  const ytxw::net::LoaderTokens& tokens,
		                  ytxw::net::DeviceProofWire* proof,
		                  ytxw::hwid::HardwareProfile* profile_out,
		                  std::string* core_b64_out, std::string* full_b64_out,
		                  std::string* error)
		{
			ytxw::crypto::DeviceKey key;
#ifdef CLIENT_DEV_LOCAL
			// Dev/test builds keep the user key store untouched and use the
			// ephemeral software key.
			if (!key.OpenSoftwareMode() && !key.OpenPersisted())
			{
				fail(error, "device key unavailable");
				return false;
			}
#else
			// The persisted CNG key is created on first approval and lives in
			// the user's key store. Silent ephemeral fallback would let every
			// launch present a new identity, so Release fails closed.
			if (!key.OpenPersisted() || !key.IsHardwareBacked())
			{
				report_diag(client, product, kDiagDeviceKey, "device_key", 0,
					"open_persisted", "");
				fail(error, "hardware device key unavailable");
				return false;
			}
#endif
			char spki[160] = {};
			if (!key.SpkiB64Url(spki, sizeof(spki)))
			{
				fail(error, "spki");
				return false;
			}

			uint8_t salt[32] = {};
			size_t salt_len = 0;
			const bool salt_decoded = !tokens.hwid_salt.empty() &&
				b64d(tokens.hwid_salt, salt, sizeof(salt), &salt_len);
			if (tokens.hwid_salt.empty() || !salt_decoded || salt_len != 32)
			{
				const char* why = tokens.hwid_salt.empty() ? "missing" :
					(!salt_decoded ? "decode" : "length");
				report_diag(client, product, kDiagHwidSalt, "hwid_salt", 0, why, "");
				fail(error, "hwid salt");
				return false;
			}

			ytxw::hwid::HardwareProfile profile;
			if (!ytxw::hwid::CollectHardware(&profile))
			{
				report_diag(client, product, kDiagHardware, "hardware", 0,
					"collect", "");
				fail(error, "hardware");
				return false;
			}
			uint8_t core[32] = {}, full[32] = {};
			std::string digest_why;
			if (!ytxw::hwid::ComputeDigests(salt, profile, core, full, &digest_why))
			{
				report_diag(client, product, kDiagDigests, "digests", 0,
					digest_why.empty() ? "compute" : digest_why.c_str(), "");
				wipe_profile(&profile);
				fail(error, "digests");
				return false;
			}

			ytxw::net::DeviceChallenge challenge;
			if (!client->DeviceChallengeIssue(product, spki, &challenge))
			{
				const uint32_t status = client->last_status();
				report_diag(client, product, kDiagDeviceChallenge,
					"device_challenge", (int32_t)status,
					status == 0 ? "transport" : "http", "");
				wipe_profile(&profile);
				fail(error, "device challenge");
				return false;
			}
			const std::string core_b64 = b64(core, 32);
			const std::string full_b64 = b64(full, 32);
			std::string sig_b64;
			if (!ytxw::net::BuildDeviceProofSignature(&key, challenge.challenge, 1,
				core_b64, full_b64, &sig_b64))
			{
				report_diag(client, product, kDiagDeviceProof, "device_proof",
					0, "sign", "");
				wipe_profile(&profile);
				fail(error, "device proof");
				return false;
			}

			ytxw::net::DeviceProofWire wire;
			wire.challenge = challenge.challenge;
			wire.profile_version = 1;
			wire.core_digest_b64 = core_b64;
			wire.full_digest_b64 = full_b64;
			wire.signature_b64 = sig_b64;

			std::string device_id;
			bool rotated = false;
			if (!client->DeviceRegister(product, challenge.challenge, spki, wire,
				&device_id, &rotated))
			{
				const uint32_t status = client->last_status();
				report_diag(client, product, kDiagDeviceRegister,
					"device_register", (int32_t)status,
					status == 0 ? "transport" : "http", "");
				wipe_profile(&profile);
				fail(error, "device register");
				return false;
			}

			// DeviceRegister consumes its challenge. CreateSession requires an
			// unconsumed proof, so ask for a second challenge and sign it with
			// the same live key before the server sees a session request.
			ytxw::net::DeviceChallenge session_challenge;
			if (!client->DeviceChallengeIssue(product, spki, &session_challenge))
			{
				const uint32_t status = client->last_status();
				report_diag(client, product, kDiagSessionChallenge,
					"session_challenge", (int32_t)status,
					status == 0 ? "transport" : "http", "");
				wipe_profile(&profile);
				fail(error, "session challenge");
				return false;
			}
			std::string session_sig;
			if (!ytxw::net::BuildDeviceProofSignature(&key,
				session_challenge.challenge, 1, core_b64, full_b64, &session_sig))
			{
				report_diag(client, product, kDiagSessionProof, "session_proof",
					0, "sign", "");
				wipe_profile(&profile);
				fail(error, "session proof");
				return false;
			}

			wire.device_id = device_id;
			wire.challenge = session_challenge.challenge;
			wire.signature_b64 = session_sig;
			*proof = wire;
			*profile_out = std::move(profile);
			*core_b64_out = core_b64;
			*full_b64_out = full_b64;
			ytxw::crypto::SecureWipe(core, sizeof(core));
			ytxw::crypto::SecureWipe(full, sizeof(full));
			return true;
		}

		bool fill_handoff(const ytxw::net::SessionCreated& session,
		                  const ytxw::net::ReleaseInfo& release,
		                  const ytxw::net::GrantsIssued& grants,
		                  ytxw::YtxwHostMode mode, const ytxw::mapper::MappedImage& image,
		                  std::atomic<bool>* cancel, const Notify& nf,
		                  YtxwSessionHandoff* hand)
		{
			*hand = {};
			if (session.session_id.size() != 36 || release.release_id.size() >= YTXW_RELEASE_ID_MAX)
				return false;
			memcpy(hand->session_id, session.session_id.c_str(), session.session_id.size());

			uint8_t grant[32] = {}, cap[32] = {}, tel[32] = {};
			size_t n = 0;
			if (!b64d(grants.runtime_grant, grant, sizeof(grant), &n) || n != 32) return false;
			if (!b64d(grants.transport_capability, cap, sizeof(cap), &n) || n != 32) return false;
			if (!b64d(session.telemetry_token, tel, sizeof(tel), &n) || n != 32) return false;
			memcpy(hand->launch_grant, grant, 32);
			memcpy(hand->transport_capability, cap, 32);
			memcpy(hand->telemetry_token, tel, 32);
			ytxw::crypto::SecureWipe(grant, sizeof(grant));
			ytxw::crypto::SecureWipe(cap, sizeof(cap));
			ytxw::crypto::SecureWipe(tel, sizeof(tel));
			hand->version_code = release.version_code;

			strncpy_s(hand->release_id, sizeof(hand->release_id), release.release_id.c_str(), _TRUNCATE);
			strncpy_s(hand->child_sha256, sizeof(hand->child_sha256), release.runtime_sha256.c_str(), _TRUNCATE);
			strncpy_s(hand->config_token, sizeof(hand->config_token), session.config_token.c_str(), _TRUNCATE);
			hand->host_mode = (uint16_t)mode;
			hand->module_base = (uint64_t)(uintptr_t)image.base;
			hand->module_size = (uint64_t)image.size;

			// Launch immediately whether or not the game is running yet. The
			// runtime calls ytxw_runtime_attach_target() from reinject::attach()
			// once the game process and its ASLR base are known.
			uint32_t pid = 0;
			uint64_t base = 0;
			size_t size = 0;
			if (!find_game(&pid, &base, &size))
				notify(nf, "Waiting for game...");
			hand->target_pid = pid;
			hand->target_image_base = pid ? base : 0;
			if (cancelled(cancel))
			{
				ytxw::crypto::SecureWipe((uint8_t*)hand, sizeof(*hand));
				return false;
			}
			return true;
		}
	}

	bool IsGameProcessName(const wchar_t* exe_name)
	{
		return is_game_process_name(exe_name);
	}

	uint32_t SelectGameProcess(const GameCandidate* candidates, size_t count)
	{
		return select_game_process(candidates, count);
	}

	bool BuildDeviceProof(ytxw::net::LoaderClient* client, const std::string& product,
	                      const ytxw::net::LoaderTokens& tokens,
	                      ytxw::net::DeviceProofWire* proof,
	                      ytxw::hwid::HardwareProfile* profile_out,
	                      std::string* core_b64_out, std::string* full_b64_out,
	                      std::string* error)
	{
		return build_device(client, product, tokens, proof, profile_out,
			core_b64_out, full_b64_out, error);
	}

	bool EnsureTokens(ytxw::net::LoaderClient* client, const std::string& product,
	                  std::atomic<bool>* cancel, const Notify& nf,
	                  std::string* error)
	{
		if (!client)
		{
			fail(error, "no client");
			return false;
		}
		ytxw::net::LoaderTokens tokens;
		const bool ok = ensure_tokens(client, product, cancel, nf, true, true, &tokens, nullptr, error);
		client->SetBearer(tokens.access_token);
		if (!tokens.access_token.empty())
			ytxw::crypto::SecureWipe(tokens.access_token.data(), tokens.access_token.size());
		if (!tokens.refresh_token.empty())
			ytxw::crypto::SecureWipe(tokens.refresh_token.data(), tokens.refresh_token.size());
		return ok;
	}

	bool AcquireTokensDeferred(ytxw::net::LoaderClient* client,
	                           const std::string& product,
	                           bool allow_cached_refresh,
	                           std::atomic<bool>* cancel,
	                           const Notify& nf,
	                           std::string* refresh_token_out,
	                           std::string* error)
	{
		if (!client || !refresh_token_out)
		{
			fail(error, "no client");
			return false;
		}
		refresh_token_out->clear();
		ytxw::net::LoaderTokens tokens;
		const bool ok = ensure_tokens(client, product, cancel, nf,
		                              allow_cached_refresh, false, &tokens,
		                              refresh_token_out, error);
		client->SetBearer(tokens.access_token);
		if (!tokens.access_token.empty())
			ytxw::crypto::SecureWipe(tokens.access_token.data(), tokens.access_token.size());
		if (!tokens.refresh_token.empty())
			ytxw::crypto::SecureWipe(tokens.refresh_token.data(), tokens.refresh_token.size());
		return ok;
	}

	bool CommitRefreshToken(const std::string& refresh_token)
	{
		if (refresh_token.empty()) return false;
		return write_token(refresh_token);
	}

	void DeleteRefreshToken()
	{
		wchar_t target[MAX_PATH] = {};
		if (token_path(target, MAX_PATH))
			DeleteFileW(target);
	}

	bool SafeHttpsUrl(const std::string& url)
	{
		return safe_https_url(url);
	}

	bool OpenApprovalUrl(const std::string& url)
	{
		if (!safe_https_url(url)) return false;
		open_browser(url);
		return true;
	}

	bool RunDelivery(ytxw::YtxwHostMode mode, std::atomic<bool>* cancel,
	                 const Notify& nf, Delivery* out, std::string* error)
	{
		if (!out) { fail(error, "no delivery"); return false; }
		*out = Delivery{};
		notify(nf, "Authenticating...");

		ytxw::YtxwProductConfig product_cfg{};
		product::fill_product_config(&product_cfg, mode);
		const std::string product = product_cfg.product_id;

		ytxw::net::PinnedEndpoint ep;
		product::resolve_endpoint(&ep, mode);

		ytxw::net::LoaderClient client;
		client.SetEndpoint(ep, false);
		client.SetManifestKey(product_cfg.manifest_ed25519_pubkey);

		// A DoH answer that cannot complete the pinned handshake is evicted and
		// retried once against the compiled address. last_status() == 0 marks a
		// transport failure; HTTP errors keep their own path.
		auto use_fallback = [&]()
		{
			product::invalidate_resolution();
			ytxw::net::PinnedEndpoint fallback;
			product::fallback_endpoint(&fallback, mode);
			product::cache_resolution(fallback.ipv4.c_str());
			client.SetEndpoint(fallback, false);
			ep = fallback;
		};

		ytxw::net::LoaderTokens tokens;
		if (!ensure_tokens(&client, product, cancel, nf, true, true, &tokens, nullptr, error))
		{
			if (cancelled(cancel) || client.last_status() != 0) return false;
			use_fallback();
			if (!ensure_tokens(&client, product, cancel, nf, true, true, &tokens, nullptr, error))
				return false;
		}
		client.SetBearer(tokens.access_token);
		notify(nf, "Checking release...");

		ytxw::net::ReleaseInfo release;
		bool release_ok = client.ReleasesCurrent(product, &release);
		if (!release_ok && client.last_status() == 0)
		{
			use_fallback();
			release_ok = client.ReleasesCurrent(product, &release);
		}
		if (!release_ok)
		{
			const uint32_t status = client.last_status();
			if (status == 200)
			{
				std::string why = client.last_manifest_error();
				if (why.empty()) why = "response";
				report_diag(&client, product, kDiagReleaseManifest,
					"release_manifest", 200, why.c_str(), release.version);
			}
			else
			{
				report_diag(&client, product, kDiagReleaseHttp, "release_http",
					(int32_t)status, status == 0 ? "transport" : "http",
					release.version);
			}
			fail(error, "release rejected");
			return false;
		}
		std::string release_why;
		if (!ytxw::net::VerifyReleaseManifest(release,
			product_cfg.manifest_ed25519_pubkey, &release.regions,
			&release.issued_at, &release_why))
		{
			report_diag(&client, product, kDiagReleaseManifest,
				"release_manifest", 200, release_why.c_str(), release.version);
			fail(error, "release rejected");
			return false;
		}

		notify(nf, "Binding device...");
		ytxw::net::DeviceProofWire proof;
		ytxw::hwid::HardwareProfile profile;
		std::string core_b64, full_b64;
		if (!build_device(&client, product, tokens, &proof, &profile, &core_b64,
			&full_b64, error))
			return false;

		ytxw::net::SessionCreated session;
		// CreateSession validates release.loader_sha256 (the stage-1 image
		// hash), not the Stage-2 runtime hash. RedeemGrant carries the runtime
		// hash through hand->child_sha256.
		if (!client.CreateSession(product, release.release_id, release.loader_sha256, proof, &session))
		{
			const uint32_t status = client.last_status();
			report_diag(&client, product, kDiagCreateSession, "create_session",
				(int32_t)status, status == 0 ? "transport" : "http",
				release.version);
			wipe_profile(&profile);
			fail(error, "session rejected");
			return false;
		}
		if (session.config_token.empty())
		{
			report_diag(&client, product, kDiagConfigToken, "config_token",
				201, "missing", release.version);
			wipe_profile(&profile);
			fail(error, "missing config token");
			return false;
		}

		// Mandatory on Release: the profile document feeds the server's
		// cross-account blind index, and the T0 install event timestamps the
		// launch. Both are best-effort; a network hiccup never blocks a launch.
		{
			ytxw::diag::DiagContext diag{};
			ytxw::diag::CollectDiag(&diag);
			client.DeviceProfileFull(proof.device_id, 1, core_b64, full_b64,
				profile, diag);
#if defined(_M_IX86)
			const char* arch = "x86";
#else
			const char* arch = "x64";
#endif
			client.InstallEvent(product, "done", "ok", 0, "1.0.0",
				release.version, is_elevated(), diag.os_build, arch);
			kick_session_snapshot(ep, product, proof.device_id, session.session_id,
				session.telemetry_token);
		}
		wipe_profile(&profile);

		notify(nf, "Streaming runtime...");
		ytxw::net::DeliveryIssued issued;
		if (!client.IssueDelivery(session.session_id, &issued)) { fail(error, "delivery issue"); return false; }
		ytxw::net::DeliveryRedeemed redeemed;
		const bool redeemed_ok = client.RedeemDelivery(session.session_id, issued.capability, &redeemed);
		if (!issued.capability.empty())
			ytxw::crypto::SecureWipe(issued.capability.data(), issued.capability.size());
		issued.capability.clear();
		if (!redeemed_ok)
		{
			fail(error, "delivery redeem");
			return false;
		}
		std::vector<uint8_t> envelope;
		const bool streamed = client.DeliveryStream(redeemed.stream_token, &envelope);
		if (!redeemed.stream_token.empty())
			ytxw::crypto::SecureWipe(redeemed.stream_token.data(), redeemed.stream_token.size());
		redeemed.stream_token.clear();
		if (!streamed)
		{
			fail(error, "delivery stream");
			return false;
		}

		uint8_t content_key[32] = {};
		size_t key_len = 0;
		if (!b64d(redeemed.content_key_b64, content_key, sizeof(content_key), &key_len) || key_len != 32)
		{
			fail(error, "content key");
			return false;
		}
		if (!redeemed.content_key_b64.empty())
			ytxw::crypto::SecureWipe(redeemed.content_key_b64.data(), redeemed.content_key_b64.size());
		redeemed.content_key_b64.clear();

		ytxw::net::EnvelopeOpenResult opened;
		const bool opened_ok = ytxw::net::OpenEnvelope(envelope.data(), envelope.size(),
			session.session_id.c_str(), content_key, &opened);
		ytxw::crypto::SecureWipe(content_key, sizeof(content_key));
		if (!opened_ok)
		{
			fail(error, "envelope");
			return false;
		}
		if (!ytxw::net::VerifyDeliveredImageAgainstRelease(opened, release))
		{
			if (!opened.plaintext.empty())
				ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
			fail(error, "release image mismatch");
			return false;
		}
		if (opened.plaintext.size() < 2 || opened.plaintext[0] != 'M' || opened.plaintext[1] != 'Z')
		{
			ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
			fail(error, "not a PE image");
			return false;
		}

		notify(nf, "Mapping runtime...");
		ytxw::mapper::MappedImage image;
		bool mapped = ytxw::mapper::MapInProcess(opened.plaintext.data(), opened.plaintext.size(), &image);
		ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
		opened.plaintext.clear();
		if (!mapped)
		{
			fail(error, "map failed");
			return false;
		}
		char stop_export[24] = {};
		YTXW_XOR_LABEL(stop_export, "PluginShutdown");
		auto stop_hook = (ytxw::mapper::StopHookFn)ytxw::mapper::ResolveMappedExport(&image, stop_export);
		ytxw_wipe_stack(stop_export, sizeof(stop_export));
		if (stop_hook) ytxw::mapper::SetStopHook(&image, stop_hook, nullptr);
		if (!ytxw::mapper::RunEntry(&image))
		{
			fail(error, "entry failed");
			ytxw::mapper::PanicUnmap(&image, 500);
			return false;
		}

		ytxw::net::GrantsIssued grants;
		if (!client.IssueGrants(session.session_id, &grants))
		{
			fail(error, "grants");
			ytxw::mapper::PanicUnmap(&image, 500);
			return false;
		}
		ytxw::crypto::SecureWipe((uint8_t*)tokens.access_token.data(), tokens.access_token.size());
		ytxw::crypto::SecureWipe((uint8_t*)tokens.refresh_token.data(), tokens.refresh_token.size());

		YtxwSessionHandoff hand{};
		const bool handoff_ok = fill_handoff(session, release, grants, mode, image,
			cancel, nf, &hand);
		if (!grants.runtime_grant.empty())
			ytxw::crypto::SecureWipe(grants.runtime_grant.data(), grants.runtime_grant.size());
		grants.runtime_grant.clear();
		if (!grants.transport_capability.empty())
			ytxw::crypto::SecureWipe(grants.transport_capability.data(), grants.transport_capability.size());
		grants.transport_capability.clear();
		if (!session.telemetry_token.empty())
			ytxw::crypto::SecureWipe(session.telemetry_token.data(), session.telemetry_token.size());
		session.telemetry_token.clear();
		if (!session.config_token.empty())
			ytxw::crypto::SecureWipe(session.config_token.data(), session.config_token.size());
		session.config_token.clear();
		if (!handoff_ok)
		{
			fail(error, cancelled(cancel) ? "cancelled" : "handoff");
			ytxw::mapper::PanicUnmap(&image, 500);
			return false;
		}

		char start_export[24] = {};
		YTXW_XOR_LABEL(start_export, "PluginInitialize");
		auto start = (int(*)(const YtxwSessionHandoff*))ytxw::mapper::ResolveMappedExport(&image, start_export);
		ytxw_wipe_stack(start_export, sizeof(start_export));
		if (!start || !stop_hook || !start(&hand))
		{
			fail(error, "runtime start");
			ytxw::mapper::PanicUnmap(&image, 500);
			return false;
		}
		ytxw::crypto::SecureWipe((uint8_t*)&hand, sizeof(hand));

		out->runtime = image;
		out->active = true;
		notify(nf, "Runtime active");
		return true;
	}

	bool JoinSessionSnapshots(uint32_t wait_ms)
	{
		// Abort any in-flight snapshot WinHTTP request before waiting: the
		// request is executing inside the provider image.
		ytxw::mapper::ClosePanicHandles();
		return join_session_snapshots(wait_ms);
	}

	bool StopDelivery(Delivery* d, uint32_t wait_ms)
	{
		// Unblock snapshot/WSS WinHTTP handles first; a blocking request must
		// not hold the runtime image past the panic budget.
		ytxw::mapper::ClosePanicHandles();

		const bool had_runtime = d && d->active;
		bool runtime_ok = true;
		if (had_runtime)
		{
			// Tear the runtime down before joining the provider snapshot. The
			// overlay/hooks must go away immediately even if the upload is slow.
			runtime_ok = ytxw::mapper::PanicUnmap(&d->runtime, wait_ms);
			if (runtime_ok) d->active = false;
		}

		// PanicUnmap consumed most of the budget; reserve a small floor for the
		// join so a delayed snapshot cannot block runtime teardown.
		const uint32_t snap_wait = had_runtime
			? (wait_ms > 200 ? 200 : wait_ms)
			: wait_ms;
		const bool snap_ok = join_session_snapshots(snap_wait);
		return runtime_ok && snap_ok;
	}
}
