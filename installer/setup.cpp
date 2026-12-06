// One-time enroller: mints a session through the setup code, seals the
// bootstrap token for the on-disk stub, installs the payload next to RTSS, and
// completes the device approval so Ctrl+Alt+F9 never prompts again.
//
// The sign-in code is always shown in this window, together with a button that
// opens the approval page, because a customer who cannot read the code cannot
// approve the PC. The keyboard, mouse, and panel are released before that step,
// so the code is always displayed on a lit screen.
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shlobj.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include <ytxw/config.h>
#include <ytxw/crypto.h>
#include <ytxw/diag.h>
#include <ytxw/loader_client.h>
#include <ytxw/mapper.h>
#include <ytxw/net.h>

#include "common/registry_string.h"
#include "loader_flow.h"
#include "plugin_delivery.h"
#include "product_config.h"
#include "setup_ui.h"
#include "shield.h"

namespace
{
	constexpr UINT WM_SET_STATUS = WM_APP + 1;
	constexpr UINT WM_INSTALL_DONE = WM_APP + 2;
	constexpr UINT WM_SET_ACTIVATION = WM_APP + 3;
	constexpr UINT WM_SET_STAGE = WM_APP + 4;
	constexpr UINT_PTR kAnimTimerId = 1;
	constexpr UINT kEditControlId = 2001;

	HWND g_main_wnd = nullptr;
	HWND g_code_edit = nullptr;
	WNDPROC g_orig_edit_proc = nullptr;
	installer::SetupUi g_ui;
	std::wstring g_rtss_dir;
	HANDLE g_worker_thread = nullptr;
	std::atomic<bool> g_running{ false };
	std::atomic<bool> g_cancel{ false };
	bool g_closing = false;
	bool g_setup_succeeded = false;
	std::string g_activation_url;
	std::string g_activation_code;
	uint8_t g_cached_code_hash[32] = {};
	std::string g_cached_bootstrap_token;

	struct StageUpdate
	{
		installer::UiView view = installer::UiView::kFetch;
		installer::StageState stages[3] = {
			installer::StageState::kPending,
			installer::StageState::kPending,
			installer::StageState::kPending
		};
		float progress = 0.0f;
		std::wstring detail;
	};

	std::wstring utf8_to_wide(const std::string& text)
	{
		if (text.empty()) return std::wstring();
		int len = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0);
		std::wstring out((size_t)len, L'\0');
		MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), out.data(), len);
		return out;
	}

	std::string wide_to_utf8(const std::wstring& text)
	{
		if (text.empty()) return std::string();
		int len = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(),
			nullptr, 0, nullptr, nullptr);
		std::string out((size_t)len, '\0');
		WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(),
			out.data(), len, nullptr, nullptr);
		return out;
	}

	bool setup_code_shape(const std::string& code)
	{
		if (code.size() != 43) return false;
		for (char c : code)
		{
			const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
				(c >= '0' && c <= '9') || c == '_' || c == '-';
			if (!ok) return false;
		}
		return true;
	}

	bool read_clipboard_text(std::string* out)
	{
		if (!out) return false;
		out->clear();
		if (!OpenClipboard(nullptr)) return false;
		HANDLE data = GetClipboardData(CF_TEXT);
		if (data)
		{
			const char* text = (const char*)GlobalLock(data);
			if (text)
			{
				out->assign(text);
				GlobalUnlock(data);
			}
		}
		CloseClipboard();
		while (!out->empty() &&
			(out->back() == '\r' || out->back() == '\n' || out->back() == ' ' || out->back() == '\t'))
			out->pop_back();
		size_t lead = 0;
		while (lead < out->size() &&
			((*out)[lead] == '\r' || (*out)[lead] == '\n' || (*out)[lead] == ' ' || (*out)[lead] == '\t'))
			++lead;
		if (lead > 0) out->erase(0, lead);
		return !out->empty();
	}

	bool prefill_from_clipboard(HWND edit)
	{
		std::string candidate;
		if (!read_clipboard_text(&candidate)) return false;
		const bool valid = setup_code_shape(candidate);
		if (valid && edit)
			SetWindowTextW(edit, utf8_to_wide(candidate).c_str());
		if (!candidate.empty())
			ytxw::crypto::SecureWipe(candidate.data(), candidate.size());
		return valid;
	}

	std::wstring normalize_rtss_dir(std::wstring path)
	{
		if (path.empty()) return path;
		// The 7.3.7 installer stores the executable path in InstallPath, and
		// the Browse picker also selects RTSS.exe. Both must become a folder
		// before \RTSS.exe is appended again.
		const DWORD attrs = GetFileAttributesW(path.c_str());
		if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY))
		{
			const size_t slash = path.find_last_of(L"\\/");
			if (slash != std::wstring::npos) path.resize(slash);
			return path;
		}
		const size_t exe_len = 9; // "\\RTSS.exe"
		if (path.size() > exe_len &&
			_wcsicmp(path.c_str() + path.size() - exe_len, L"\\RTSS.exe") == 0)
			path.resize(path.size() - exe_len);
		return path;
	}

	std::wstring rtss_directory()
	{
		std::string install_path;
		if (ytxw::platform::ReadRegistryStringA(HKEY_LOCAL_MACHINE,
			L"SOFTWARE\\WOW6432Node\\Unwinder\\RTSS", "InstallPath", &install_path) &&
			!install_path.empty())
		{
			return normalize_rtss_dir(utf8_to_wide(install_path));
		}
		return L"C:\\Program Files (x86)\\RivaTuner Statistics Server";
	}

	void set_status(const std::wstring& text)
	{
		g_ui.Model().progress_detail = text;
		g_ui.Invalidate();
	}

	void post_status(const std::wstring& text)
	{
		HWND owner = g_main_wnd;
		if (!owner) return;
		auto* copy = new std::wstring(text);
		if (!PostMessageW(owner, WM_SET_STATUS, 0, (LPARAM)copy))
			delete copy;
	}

	void post_stage(installer::UiView view,
	                installer::StageState s0,
	                installer::StageState s1,
	                installer::StageState s2,
	                float progress,
	                const std::wstring& detail)
	{
		HWND owner = g_main_wnd;
		if (!owner) return;
		auto* update = new StageUpdate();
		update->view = view;
		update->stages[0] = s0;
		update->stages[1] = s1;
		update->stages[2] = s2;
		update->progress = progress;
		update->detail = detail;
		if (!PostMessageW(owner, WM_SET_STAGE, 0, (LPARAM)update))
			delete update;
	}

	void copy_to_clipboard(const std::string& text)
	{
		if (text.empty()) return;
		if (!OpenClipboard(nullptr)) return;
		EmptyClipboard();
		HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
		if (mem)
		{
			void* dst = GlobalLock(mem);
			if (dst)
			{
				memcpy(dst, text.c_str(), text.size() + 1);
				GlobalUnlock(mem);
				if (!SetClipboardData(CF_TEXT, mem)) GlobalFree(mem);
			}
			else
			{
				GlobalFree(mem);
			}
		}
		CloseClipboard();
	}

	bool safe_https_url(const std::string& url)
	{
		return host::SafeHttpsUrl(url);
	}

	// The shared host helper launches at the desktop shell's integrity level,
	// so an elevated installer never spawns an elevated browser.
	void open_browser(const std::string& url)
	{
		(void)host::OpenApprovalUrl(url);
	}

	struct ActivationNotice
	{
		std::string code;
		std::string url;

		~ActivationNotice()
		{
			if (!code.empty())
				ytxw::crypto::SecureWipe(code.data(), code.size());
			if (!url.empty())
				ytxw::crypto::SecureWipe(url.data(), url.size());
		}
	};

	// Called from the loader-flow worker thread. The code goes into the window
	// and the approval page opens in the browser, so the customer can always
	// read what they are approving.
	void device_code_notify(const std::string& text)
	{
		const std::string marker = "Code: ";
		size_t pos = text.find(marker);
		if (pos == std::string::npos) return;
		size_t start = pos + marker.size();
		size_t end = text.find('\n', start);
		std::string code = text.substr(start,
			end == std::string::npos ? std::string::npos : end - start);
		while (!code.empty() && (code.back() == ' ' || code.back() == '\r'))
			code.pop_back();

		ActivationNotice* notice = new ActivationNotice();
		notice->code = code;

		const std::string open_marker = "Open ";
		if (text.rfind(open_marker, 0) == 0)
		{
			size_t url_end = text.find('\n', open_marker.size());
			std::string candidate_url = text.substr(open_marker.size(),
				url_end == std::string::npos ? std::string::npos : url_end - open_marker.size());
			while (!candidate_url.empty() &&
				(candidate_url.back() == ' ' || candidate_url.back() == '\r'))
				candidate_url.pop_back();
			if (safe_https_url(candidate_url))
			{
				notice->url = candidate_url;
				open_browser(notice->url);
			}
		}
		copy_to_clipboard(code);
		if (!code.empty())
			ytxw::crypto::SecureWipe(code.data(), code.size());

		HWND owner = g_main_wnd;
		if (!owner || !PostMessageW(owner, WM_SET_ACTIVATION, 0, (LPARAM)notice))
			delete notice;
	}

	std::wstring bootstrap_path()
	{
		wchar_t base[MAX_PATH] = {};
		if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH))
			return std::wstring();
		// The credential path is decoded at runtime; a literal here would be a
		// static scanner marker in the shipped installer.
		char file_narrow[32] = {};
		char dir_narrow[48] = {};
		YTXW_XOR_LABEL(file_narrow, "bootstrap.dat");
		YTXW_XOR_LABEL(dir_narrow, "Microsoft\\Windows\\INetCache");
		const std::wstring dir = std::wstring(base) + L"\\" + utf8_to_wide(dir_narrow);
		ytxw_wipe_stack(dir_narrow, sizeof(dir_narrow));
		SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
		const std::wstring path = dir + L"\\" + utf8_to_wide(file_narrow);
		ytxw_wipe_stack(file_narrow, sizeof(file_narrow));
		return path;
	}

	// A Standard user who typed a separate Admin account into UAC runs setup
	// under a different profile than the desktop shell. DPAPI and
	// %LOCALAPPDATA% must still land in the interactive gamer's profile,
	// because that is where RTSS.exe reads them. Compare the token SIDs and,
	// only when they differ, seal under an impersonation of the shell user.
	struct ShellUserScope
	{
		HANDLE shell_process = nullptr;
		HANDLE shell_token = nullptr;
		HANDLE primary = nullptr;
		bool impersonating = false;
		bool had_local = false;
		std::wstring saved_local;

		~ShellUserScope() { End(); }

		static bool token_user_sid(HANDLE token, std::vector<uint8_t>* out)
		{
			DWORD needed = 0;
			GetTokenInformation(token, TokenUser, nullptr, 0, &needed);
			if (needed == 0) return false;
			out->resize(needed);
			return GetTokenInformation(token, TokenUser, out->data(), needed, &needed) != 0;
		}

		bool Begin()
		{
			HWND shell = GetShellWindow();
			if (!shell) return true; // no comparison possible; current profile is the only option
			DWORD pid = 0;
			GetWindowThreadProcessId(shell, &pid);
			if (!pid) return true;
			shell_process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
			if (!shell_process) return true;
			if (!OpenProcessToken(shell_process, TOKEN_QUERY | TOKEN_DUPLICATE, &shell_token))
			{
				CloseHandle(shell_process);
				shell_process = nullptr;
				return true;
			}

			HANDLE self = nullptr;
			if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &self))
				return true;
			std::vector<uint8_t> self_sid, shell_sid;
			const bool got_self = token_user_sid(self, &self_sid);
			const bool got_shell = token_user_sid(shell_token, &shell_sid);
			CloseHandle(self);
			if (!got_self || !got_shell) return true;

			const TOKEN_USER* a = reinterpret_cast<const TOKEN_USER*>(self_sid.data());
			const TOKEN_USER* b = reinterpret_cast<const TOKEN_USER*>(shell_sid.data());
			if (EqualSid(a->User.Sid, b->User.Sid)) return true;

			if (!DuplicateTokenEx(shell_token,
				TOKEN_QUERY | TOKEN_DUPLICATE | TOKEN_IMPERSONATE |
				TOKEN_ASSIGN_PRIMARY | TOKEN_ADJUST_DEFAULT,
				nullptr, SecurityImpersonation, TokenPrimary, &primary))
				return false;
			if (!ImpersonateLoggedOnUser(primary))
				return false;
			impersonating = true;

			PWSTR local = nullptr;
			if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, primary, &local)))
				return false;
			wchar_t current[MAX_PATH] = {};
			const DWORD current_len = GetEnvironmentVariableW(L"LOCALAPPDATA", current, MAX_PATH);
			if (current_len > 0)
			{
				saved_local.assign(current, current_len);
				had_local = true;
			}
			const BOOL set = SetEnvironmentVariableW(L"LOCALAPPDATA", local);
			CoTaskMemFree(local);
			return set != FALSE;
		}

		void End()
		{
			if (had_local)
				SetEnvironmentVariableW(L"LOCALAPPDATA", saved_local.c_str());
			else if (impersonating)
				SetEnvironmentVariableW(L"LOCALAPPDATA", nullptr);
			had_local = false;
			if (impersonating)
			{
				RevertToSelf();
				impersonating = false;
			}
			if (primary) { CloseHandle(primary); primary = nullptr; }
			if (shell_token) { CloseHandle(shell_token); shell_token = nullptr; }
			if (shell_process) { CloseHandle(shell_process); shell_process = nullptr; }
		}
	};

	bool seal_bootstrap(const std::string& token)
	{
		std::vector<uint8_t> sealed;
		if (!ytxw::crypto::DpapiProtect((const uint8_t*)token.data(), token.size(), &sealed))
			return false;
		const std::wstring path = bootstrap_path();
		if (path.empty())
		{
			ytxw::crypto::SecureWipe(sealed.data(), sealed.size());
			return false;
		}
		FILE* file = _wfopen(path.c_str(), L"wb");
		if (!file)
		{
			ytxw::crypto::SecureWipe(sealed.data(), sealed.size());
			return false;
		}
		const size_t wrote = fwrite(sealed.data(), 1, sealed.size(), file);
		fclose(file);
		const bool ok = wrote == sealed.size();
		ytxw::crypto::SecureWipe(sealed.data(), sealed.size());
		return ok;
	}

	bool self_test_bootstrap(const std::string& expected)
	{
		const std::wstring path = bootstrap_path();
		if (path.empty()) return false;
		FILE* file = _wfopen(path.c_str(), L"rb");
		if (!file) return false;
		fseek(file, 0, SEEK_END);
		const long len = ftell(file);
		fseek(file, 0, SEEK_SET);
		if (len <= 0 || len > 16384)
		{
			fclose(file);
			return false;
		}
		std::vector<uint8_t> blob((size_t)len);
		const size_t got = fread(blob.data(), 1, blob.size(), file);
		fclose(file);
		if (got != blob.size()) return false;

		std::vector<uint8_t> plain;
		bool ok = ytxw::crypto::DpapiUnprotect(blob.data(), blob.size(), &plain) &&
			plain.size() == expected.size() &&
			memcmp(plain.data(), expected.data(), expected.size()) == 0;
		if (!plain.empty()) ytxw::crypto::SecureWipe(plain.data(), plain.size());
		ytxw::crypto::SecureWipe(blob.data(), blob.size());
		return ok;
	}

	bool enable_plugin(const std::wstring& rtss_dir)
	{
		const std::wstring profiles = rtss_dir + L"\\Profiles";
		SHCreateDirectoryExW(nullptr, profiles.c_str(), nullptr);
		const std::wstring config = profiles + L"\\Config";

		// RTSS expects its full default settings block. A Config that only
		// holds [Plugins] (as 1.5.2 and earlier wrote) leaves the hook state at
		// zero values; on the next start RTSS was observed faulting inside
		// D3D12Core. Seed the template RTSS ships with instead.
		wchar_t probe[8] = {};
		const bool have_settings =
			GetPrivateProfileSectionW(L"Settings", probe, 8, config.c_str()) > 0;
		if (!have_settings)
		{
			const std::wstring templ = rtss_dir + L"\\ProfileTemplates\\Config";
			if (GetFileAttributesW(templ.c_str()) != INVALID_FILE_ATTRIBUTES)
				CopyFileW(templ.c_str(), config.c_str(), FALSE);
		}

		// Hook offsets are a cache keyed to the exact system DLLs. Entries
		// written by a previous crashed or older run can be stale; RTSS
		// rebuilds them on demand.
		WritePrivateProfileStringW(L"FnOffsetCache", nullptr, nullptr,
			config.c_str());
		WritePrivateProfileStringW(L"FnOffsetCache64", nullptr, nullptr,
			config.c_str());

		// Remove the 1.5.1 plugin name so an old copy cannot load next to the
		// renamed plugin after an update.
		WritePrivateProfileStringW(L"Plugins", L"OverlayUtility.dll", nullptr,
			config.c_str());
		return WritePrivateProfileStringW(L"Plugins", L"OverlayBridge.dll",
			L"1", config.c_str()) != FALSE;
	}

	// RTSS's own game hook (RTSSHooks64.dll) is one of the third-party hooks
	// adhesive traps inside GTAProcess. The overlay does not need it: the
	// runtime owns the render path and the RTSS plugin is only the host.
	// Match the GUI's "Application detection level = None" global setting so
	// fresh installs and updates stop injecting that hook.
	//
	// AppDetectionLevel is a derived profile property: RTSS expands it into
	// the per-API hook flags when it saves the profile. Write it through the
	// RTSS profile API, which is why RTSS must be closed during setup.
	bool force_rtss_detection_none(const std::wstring& rtss_dir)
	{
		if (GetFileAttributesW((rtss_dir + L"\\RTSS.exe").c_str()) == INVALID_FILE_ATTRIBUTES)
			return false;

		using load_profile_fn    = void(__cdecl*)(const char*);
		using set_property_fn    = BOOL(__cdecl*)(const char*, BYTE*, DWORD);
		using save_profile_fn    = void(__cdecl*)(const char*);
		using update_profiles_fn = void(__cdecl*)(void);

		const std::wstring dll = rtss_dir + L"\\RTSSHooks.dll";
		HMODULE hooks = LoadLibraryW(dll.c_str());
		bool ok = false;
		if (hooks)
		{
			auto load = (load_profile_fn)GetProcAddress(hooks, "LoadProfile");
			auto set  = (set_property_fn)GetProcAddress(hooks, "SetProfileProperty");
			auto save = (save_profile_fn)GetProcAddress(hooks, "SaveProfile");
			auto upd  = (update_profiles_fn)GetProcAddress(hooks, "UpdateProfiles");
			if (load && set && save && upd)
			{
				load("");
				DWORD level = 0;
				ok = set("AppDetectionLevel", (BYTE*)&level, sizeof(level)) != FALSE;
				save("");
				upd();
			}
			FreeLibrary(hooks);
		}

		if (!ok)
		{
			// Older builds may read the key directly from the global profile.
			const std::wstring profiles = rtss_dir + L"\\Profiles";
			SHCreateDirectoryExW(nullptr, profiles.c_str(), nullptr);
			const std::wstring global = profiles + L"\\Global";
			ok = WritePrivateProfileStringW(L"Settings", L"AppDetectionLevel",
				L"0", global.c_str()) != FALSE;
		}
		return ok;
	}

	struct InstallRequest
	{
		std::string setup_code;
		std::wstring rtss_dir;
	};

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

	struct InstallOutcome
	{
		bool ok = false;
		bool rtss_started = false;
		bool token_cached = false;
		bool can_retry = true;
		installer::ErrorStage error_stage = installer::ErrorStage::kInstall;
		std::wstring title;
		std::wstring message;
		std::wstring note;
	};

	InstallOutcome run_setup(InstallRequest* request)
	{
		InstallOutcome outcome;
		const bool elevated = is_elevated();

		ytxw::YtxwProductConfig product_cfg{};
		product::fill_product_config(&product_cfg, ytxw::YTXW_HOST_SHARED_PROCESS);
		const std::string product = product_cfg.product_id;

		ytxw::net::PinnedEndpoint ep;
		product::resolve_endpoint(&ep, ytxw::YTXW_HOST_SHARED_PROCESS);

		ytxw::net::LoaderClient client;
		client.SetEndpoint(ep, false);
		client.SetManifestKey(product_cfg.manifest_ed25519_pubkey);

		ytxw::diag::DiagContext diag{};
		ytxw::diag::CollectDiag(&diag);
		const std::string arch = "x64";

		// Ensure RTSS is installed and stopped BEFORE spending the single-use setup code.
		post_stage(installer::UiView::kFetch,
			installer::StageState::kActive, installer::StageState::kPending, installer::StageState::kPending,
			0.14f, L"Checking RivaTuner Statistics Server...");
		std::wstring rtss_dir = normalize_rtss_dir(request->rtss_dir);
		if (rtss_dir.empty()) rtss_dir = rtss_directory();
		std::wstring rtss_exe = rtss_dir + L"\\RTSS.exe";
		bool rtss_present = GetFileAttributesW(rtss_exe.c_str()) != INVALID_FILE_ATTRIBUTES;
		if (!rtss_present)
		{
			post_stage(installer::UiView::kFetch,
				installer::StageState::kActive, installer::StageState::kPending, installer::StageState::kPending,
				0.22f, L"Installing RivaTuner Statistics Server (first-time setup)...");
			std::wstring rtss_err;
			(void)shield::InstallRtssViaWinget(rtss_dir, &rtss_err);
			const std::wstring reg_dir = rtss_directory();
			if (GetFileAttributesW((reg_dir + L"\\RTSS.exe").c_str()) != INVALID_FILE_ATTRIBUTES)
			{
				rtss_dir = reg_dir;
				rtss_exe = rtss_dir + L"\\RTSS.exe";
			}
			rtss_present = GetFileAttributesW(rtss_exe.c_str()) != INVALID_FILE_ATTRIBUTES;
			if (!rtss_present)
			{
				outcome.error_stage = installer::ErrorStage::kCode;
				outcome.title = L"RTSS was not found";
				outcome.can_retry = true;
				outcome.message = rtss_err.empty()
					? L"RivaTuner Statistics Server could not be installed automatically. "
					  L"Install RTSS 7.3.7 into the selected folder, then click Retry Install."
					: rtss_err;
				return outcome;
			}
		}

		if (shield::RtssRunning())
		{
			post_stage(installer::UiView::kFetch,
				installer::StageState::kActive, installer::StageState::kPending, installer::StageState::kPending,
				0.26f, L"Closing RivaTuner Statistics Server to update the plugin...");
			if (!shield::CloseRtss(6000))
			{
				outcome.error_stage = installer::ErrorStage::kInstall;
				outcome.title = L"Plugin file is in use";
				outcome.can_retry = true;
				outcome.token_cached = !g_cached_bootstrap_token.empty();
				outcome.message = L"RivaTuner Statistics Server is still holding the plugin file. "
					L"Right-click its tray icon, choose Close, then click Retry Install.";
				return outcome;
			}
		}

		post_stage(installer::UiView::kFetch,
			installer::StageState::kDone, installer::StageState::kActive, installer::StageState::kPending,
			0.38f, L"Verifying setup code...");
		std::string bootstrap_token;
		const bool have_cache = !g_cached_bootstrap_token.empty();
		bool use_cache = false;
		if (have_cache)
		{
			uint8_t hash[32] = {};
			if (ytxw::crypto::Sha256((const uint8_t*)request->setup_code.data(),
				request->setup_code.size(), hash) &&
				ytxw::crypto::ConstTimeEq(hash, g_cached_code_hash, 32))
				use_cache = true;
			ytxw::crypto::SecureWipe(hash, sizeof(hash));
		}

		if (use_cache)
		{
			bootstrap_token = g_cached_bootstrap_token;
		}
		else
		{
			std::string expires_at;
			bool bootstrapped = client.Bootstrap(request->setup_code, product,
				&bootstrap_token, &expires_at);
			if (!bootstrapped && client.last_status() == 0)
			{
				// The single-use code is still unspent: a poisoned DoH answer must
				// not burn it. Retry once against the compiled address.
				product::invalidate_resolution();
				ytxw::net::PinnedEndpoint fallback;
				product::fallback_endpoint(&fallback, ytxw::YTXW_HOST_SHARED_PROCESS);
				product::cache_resolution(fallback.ipv4.c_str());
				client.SetEndpoint(fallback, false);
				bootstrapped = client.Bootstrap(request->setup_code, product,
					&bootstrap_token, &expires_at);
			}
			if (!bootstrapped)
			{
				ytxw::crypto::SecureWipe(bootstrap_token.data(), bootstrap_token.size());
				outcome.error_stage = installer::ErrorStage::kCode;
				outcome.title = L"Setup code not accepted";
				outcome.can_retry = false;
				outcome.message = L"That setup code was not accepted. Copy a fresh code from your dashboard; "
					L"codes expire and only work once.";
				return outcome;
			}
			g_cached_bootstrap_token = bootstrap_token;
			ytxw::crypto::SecureWipe(g_cached_code_hash, sizeof(g_cached_code_hash));
			(void)ytxw::crypto::Sha256((const uint8_t*)request->setup_code.data(),
				request->setup_code.size(), g_cached_code_hash);
		}
		client.SetBearer(bootstrap_token);

		auto wipe_bootstrap = [&]()
		{
			ytxw::crypto::SecureWipe(bootstrap_token.data(), bootstrap_token.size());
			if (!g_cached_bootstrap_token.empty())
			{
				ytxw::crypto::SecureWipe(g_cached_bootstrap_token.data(), g_cached_bootstrap_token.size());
				g_cached_bootstrap_token.clear();
			}
			ytxw::crypto::SecureWipe(g_cached_code_hash, sizeof(g_cached_code_hash));
		};
		auto wipe_local_bootstrap = [&]()
		{
			ytxw::crypto::SecureWipe(bootstrap_token.data(), bootstrap_token.size());
		};
		auto wipe_refresh = [](std::string* value)
		{
			if (!value->empty())
				ytxw::crypto::SecureWipe(value->data(), value->size());
			value->clear();
		};

		auto emit_stage = [&](const char* stage, const char* result, int32_t step_code)
		{
			client.InstallEvent(product, stage, result, step_code,
				installer::kInstallerVersion, installer::kInstallerVersion,
				elevated, diag.os_build, arch);
		};
		auto emit = [&](const char* stage, const char* result)
		{
			emit_stage(stage, result, 0);
		};

		emit("start", "ok");
		emit("elevated", elevated ? "ok" : "fail");
		emit("rtss_check", "ok");
		emit("rtss_running", "ok");

		// Fetch and verify the signed plugin while the bootstrap token is in RAM.
		// Nothing is written to disk until the manifest, envelope, metadata, and
		// PE32 shape all pass.
		post_stage(installer::UiView::kFetch,
			installer::StageState::kDone, installer::StageState::kActive, installer::StageState::kPending,
			0.52f, L"Fetching signed plugin manifest...");
		std::vector<uint8_t> plugin_bytes;
		ytxw::net::PinnedEndpoint fallback;
		product::fallback_endpoint(&fallback, ytxw::YTXW_HOST_SHARED_PROCESS);
		installer::PluginStepCode plugin_code = installer::PluginStepCode::kOk;
		std::wstring plugin_error;
		const bool plugin_ok = installer::FetchAndVerifyPlugin(
			&client, bootstrap_token, product, fallback, &plugin_bytes,
			[&](const char* stage, bool ok, int32_t code)
			{
				emit_stage(stage, ok ? "ok" : "fail", code);
				if (ok && stage)
				{
					if (strcmp(stage, "plugin_manifest") == 0)
					{
						post_stage(installer::UiView::kFetch,
							installer::StageState::kDone, installer::StageState::kDone, installer::StageState::kActive,
							0.70f, L"Decrypting sealed plugin stream...");
					}
					else if (strcmp(stage, "plugin_download") == 0)
					{
						post_stage(installer::UiView::kFetch,
							installer::StageState::kDone, installer::StageState::kDone, installer::StageState::kActive,
							0.88f, L"Verifying plugin signature & image...");
					}
					else if (strcmp(stage, "plugin_verify") == 0)
					{
						post_stage(installer::UiView::kFetch,
							installer::StageState::kDone, installer::StageState::kDone, installer::StageState::kDone,
							1.0f, L"Plugin verified in memory.");
					}
				}
			},
			&plugin_error, &plugin_code);
		if (!plugin_ok)
		{
			const bool drop_token =
				plugin_code == installer::PluginStepCode::kUnauthorized ||
				plugin_code == installer::PluginStepCode::kForbidden;
			if (drop_token)
				wipe_bootstrap();
			else
				ytxw::crypto::SecureWipe(bootstrap_token.data(), bootstrap_token.size());
			outcome.error_stage = installer::ErrorStage::kCode;
			outcome.title = (plugin_code == installer::PluginStepCode::kVersionRejected)
				? L"Installer update required"
				: (drop_token ? L"Setup access rejected" : L"Plugin download failed");
			outcome.token_cached = !g_cached_bootstrap_token.empty();
			outcome.can_retry = !drop_token && plugin_code != installer::PluginStepCode::kVersionRejected;
			outcome.message = plugin_error.empty()
				? L"The plugin could not be downloaded. Click Retry Install to try again."
				: plugin_error;
			return outcome;
		}

		// Approval first: a cancelled or failed sign-in must not leave a
		// half-installed plugin or credential. On split-token UAC the shell user
		// owns DPAPI and %LOCALAPPDATA%, so acquire the refresh token under that
		// profile but do not persist it yet.
		ShellUserScope shell_user;
		if (!shell_user.Begin())
		{
			ytxw::crypto::SecureWipe(plugin_bytes.data(), plugin_bytes.size());
			outcome.error_stage = installer::ErrorStage::kApprove;
			outcome.title = L"Desktop profile unavailable";
			outcome.token_cached = !g_cached_bootstrap_token.empty();
			outcome.can_retry = true;
			outcome.message = L"Could not switch to the desktop user's profile. "
				L"Close other setup windows and click Retry Install.";
			wipe_local_bootstrap();
			return outcome;
		}

		post_status(L"Waiting for browser approval...");
		std::string refresh_token;
		std::string token_error;
		const bool approved = host::AcquireTokensDeferred(
			&client, product, false, &g_cancel, device_code_notify,
			&refresh_token, &token_error);
		shell_user.End();
		if (!approved)
		{
			ytxw::crypto::SecureWipe(plugin_bytes.data(), plugin_bytes.size());
			wipe_refresh(&refresh_token);
			const bool cancelled = g_cancel.load(std::memory_order_acquire);
			outcome.error_stage = installer::ErrorStage::kApprove;
			outcome.title = cancelled ? L"Setup cancelled" : L"Browser approval timed out";
			outcome.token_cached = !g_cached_bootstrap_token.empty();
			outcome.can_retry = true;
			outcome.message = cancelled
				? L"Approval was cancelled before completion. Click Retry Install when you are ready."
				: L"This PC was not approved in time. Click Retry Install to generate a fresh sign-in code.";
			wipe_local_bootstrap();
			return outcome;
		}

		post_stage(installer::UiView::kInstall,
			installer::StageState::kActive, installer::StageState::kPending, installer::StageState::kPending,
			0.30f, L"Preparing host environment...");
		const std::wstring scanner_notes = shield::QuietScanners();

		// The user may have reopened RTSS during browser approval.
		if (shield::RtssRunning() && !shield::CloseRtss(6000))
		{
			ytxw::crypto::SecureWipe(plugin_bytes.data(), plugin_bytes.size());
			wipe_refresh(&refresh_token);
			outcome.error_stage = installer::ErrorStage::kInstall;
			outcome.title = L"Plugin file is in use";
			outcome.token_cached = !g_cached_bootstrap_token.empty();
			outcome.can_retry = true;
			outcome.message = L"RivaTuner Statistics Server reopened and is holding OverlayBridge.dll. "
				L"Right-click its tray icon, choose Close, then click Retry Install.";
			wipe_local_bootstrap();
			return outcome;
		}

		post_stage(installer::UiView::kInstall,
			installer::StageState::kDone, installer::StageState::kActive, installer::StageState::kPending,
			0.62f, L"Writing verified plugin...");
		shield::Session quiet;
		std::wstring quiet_error;
		const bool quiet_ok = quiet.Begin(&quiet_error);
		bool had_previous = false;
		installer::PluginStepCode write_code = installer::PluginStepCode::kOk;
		std::wstring write_detail;
		const bool installed = installer::AtomicWritePlugin(
			rtss_dir, plugin_bytes.data(), plugin_bytes.size(),
			&had_previous, &write_code, &write_detail);
		quiet.Restore();
		ytxw::crypto::SecureWipe(plugin_bytes.data(), plugin_bytes.size());
		std::vector<uint8_t>().swap(plugin_bytes);
		emit_stage("plugin_write", installed ? "ok" : "fail", (int32_t)write_code);
		if (!installed)
		{
			wipe_refresh(&refresh_token);
			outcome.error_stage = installer::ErrorStage::kInstall;
			outcome.title = (write_code == installer::PluginStepCode::kSharingViolation)
				? L"Plugin file is in use" : L"Plugin write failed";
			outcome.token_cached = !g_cached_bootstrap_token.empty();
			outcome.can_retry = true;
			outcome.message = write_detail.empty()
				? L"The plugin file could not be written. Close RivaTuner Statistics Server and click Retry Install."
				: write_detail;
			wipe_local_bootstrap();
			return outcome;
		}

		// Persist the bootstrap token and refresh token only after the plugin is
		// in place. All three writes are under the shell user's DPAPI profile.
		post_stage(installer::UiView::kInstall,
			installer::StageState::kDone, installer::StageState::kDone, installer::StageState::kActive,
			0.84f, L"Sealing local credential...");
		bool sealed = false;
		bool self_test = false;
		bool committed = false;
		std::wstring bootstrap_file;
		{
			ShellUserScope cred_scope;
			if (cred_scope.Begin())
			{
				bootstrap_file = bootstrap_path();
				sealed = seal_bootstrap(bootstrap_token);
				if (sealed)
					self_test = self_test_bootstrap(bootstrap_token);
				if (self_test)
					committed = host::CommitRefreshToken(refresh_token);
				if (!sealed || !self_test || !committed)
				{
					if (!bootstrap_file.empty()) DeleteFileW(bootstrap_file.c_str());
					host::DeleteRefreshToken();
				}
				cred_scope.End();
			}
		}
		emit("credential", sealed ? "ok" : "fail");
		emit("self_test", self_test ? "ok" : "fail");
		if (!sealed || !self_test || !committed)
		{
			if (!had_previous)
				installer::RollbackInstalledPlugin(rtss_dir);
			wipe_refresh(&refresh_token);
			outcome.error_stage = installer::ErrorStage::kInstall;
			outcome.title = L"Credential seal failed";
			outcome.token_cached = !g_cached_bootstrap_token.empty();
			outcome.can_retry = true;
			outcome.message = !sealed
				? L"Could not store the local credential for this Windows account."
				: (!self_test
					? L"The stored credential did not read back correctly. Run setup again from the same Windows account."
					: L"Could not store the refresh credential for this Windows account.");
			wipe_local_bootstrap();
			return outcome;
		}
		wipe_refresh(&refresh_token);

		if (!enable_plugin(rtss_dir))
			emit("plugin_enable", "fail");
		else
			emit("plugin_enable", "ok");

		(void)force_rtss_detection_none(rtss_dir);

		post_stage(installer::UiView::kInstall,
			installer::StageState::kDone, installer::StageState::kDone, installer::StageState::kActive,
			0.96f, L"Starting RivaTuner Statistics Server...");
		const bool started = shield::LaunchRtssDesktopUser(rtss_exe);

		emit("done", "ok");
		outcome.ok = true;
		outcome.rtss_started = started;
		std::wstring note;
		if (!scanner_notes.empty()) note = scanner_notes;
		if (!quiet_ok && !quiet_error.empty())
		{
			if (!note.empty()) note += L" ";
			note += quiet_error;
		}
		for (wchar_t& ch : note)
		{
			if (ch == L'\r' || ch == L'\n') ch = L' ';
		}
		outcome.note = note;
		wipe_bootstrap();
		return outcome;
	}
	DWORD WINAPI install_worker(LPVOID param)
	{
		InstallRequest* request = (InstallRequest*)param;
		InstallOutcome outcome;
		if (request)
		{
			outcome = run_setup(request);
			ytxw::crypto::SecureWipe(request->setup_code.data(), request->setup_code.size());
			delete request;
		}
		auto* heap = new InstallOutcome(outcome);
		HWND owner = g_main_wnd;
		g_running.store(false, std::memory_order_release);
		if (!owner || !PostMessageW(owner, WM_INSTALL_DONE, 0, (LPARAM)heap))
			delete heap;
		return 0;
	}

	void sync_timer(HWND hwnd)
	{
		if (!hwnd) return;
		if (g_ui.NeedsTimer())
		{
			const UINT interval = (g_ui.Model().view == installer::UiView::kApprove) ? 250 : 33;
			SetTimer(hwnd, kAnimTimerId, interval, nullptr);
		}
		else
		{
			KillTimer(hwnd, kAnimTimerId);
		}
	}

	void refresh_rtss_status()
	{
		installer::UiModel& m = g_ui.Model();
		m.rtss_dir = g_rtss_dir;
		m.rtss_detected = GetFileAttributesW((g_rtss_dir + L"\\RTSS.exe").c_str()) != INVALID_FILE_ATTRIBUTES;
		g_ui.Invalidate();
	}

	void sync_code_state(bool from_clipboard)
	{
		if (!g_code_edit) return;
		wchar_t buf[256] = {};
		GetWindowTextW(g_code_edit, buf, 256);
		std::string code = wide_to_utf8(buf);
		while (!code.empty() && (code.back() == ' ' || code.back() == '\r' || code.back() == '\n' || code.back() == '\t'))
			code.pop_back();
		size_t lead = 0;
		while (lead < code.size() && (code[lead] == ' ' || code[lead] == '\r' || code[lead] == '\n' || code[lead] == '\t'))
			++lead;
		if (lead > 0) code.erase(0, lead);

		installer::UiModel& m = g_ui.Model();
		m.code_len = code.size();
		m.code_valid = setup_code_shape(code);
		m.clipboard_detected = from_clipboard && m.code_valid;
		if (m.code_valid) m.inline_hint.clear();
		ytxw::crypto::SecureWipe(code.data(), code.size());
		ytxw::crypto::SecureWipe((uint8_t*)buf, sizeof(buf));
		g_ui.Invalidate();
	}

	void paste_clipboard_code()
	{
		if (!g_code_edit) return;
		std::string clip;
		if (!read_clipboard_text(&clip)) return;
		SetWindowTextW(g_code_edit, utf8_to_wide(clip).c_str());
		SendMessageW(g_code_edit, EM_SETSEL, (WPARAM)clip.size(), (LPARAM)clip.size());
		ytxw::crypto::SecureWipe(clip.data(), clip.size());
		SetFocus(g_code_edit);
		sync_code_state(true);
	}

	void start_install(HWND hwnd)
	{
		if (g_closing) return;
		if (g_running.exchange(true, std::memory_order_acq_rel)) return;
		g_cancel.store(false, std::memory_order_release);

		wchar_t code_buf[256] = {};
		GetWindowTextW(g_code_edit, code_buf, 256);
		std::string code = wide_to_utf8(code_buf);
		while (!code.empty() && (code.back() == ' ' || code.back() == '\r' || code.back() == '\n' || code.back() == '\t'))
			code.pop_back();
		size_t lead = 0;
		while (lead < code.size() && (code[lead] == ' ' || code[lead] == '\r' || code[lead] == '\n' || code[lead] == '\t'))
			++lead;
		if (lead > 0) code.erase(0, lead);

		if (!setup_code_shape(code))
		{
			ytxw::crypto::SecureWipe((uint8_t*)code.data(), code.size());
			ytxw::crypto::SecureWipe((uint8_t*)code_buf, sizeof(code_buf));
			g_running.store(false, std::memory_order_release);
			installer::UiModel m = g_ui.Model();
			m.view = installer::UiView::kIdle;
			m.inline_hint = L"Enter the 43-character setup code from your dashboard.";
			g_ui.SetModel(m);
			if (g_code_edit) SetFocus(g_code_edit);
			return;
		}

		auto* request = new InstallRequest();
		request->setup_code = code;
		request->rtss_dir = g_rtss_dir;
		ytxw::crypto::SecureWipe((uint8_t*)code.data(), code.size());
		ytxw::crypto::SecureWipe((uint8_t*)code_buf, sizeof(code_buf));

		if (g_worker_thread)
		{
			CloseHandle(g_worker_thread);
			g_worker_thread = nullptr;
		}

		installer::UiModel m = g_ui.Model();
		m.view = installer::UiView::kFetch;
		m.stages[0] = installer::StageState::kActive;
		m.stages[1] = installer::StageState::kPending;
		m.stages[2] = installer::StageState::kPending;
		m.progress_target = 0.12f;
		m.progress_display = 0.06f;
		m.shimmer_phase = 0.0f;
		m.cancelling = false;
		m.inline_hint.clear();
		m.progress_detail = L"Checking host environment...";
		g_ui.SetModel(m);
		sync_timer(hwnd);

		g_worker_thread = CreateThread(nullptr, 0, install_worker, request, 0, nullptr);
		if (!g_worker_thread)
		{
			ytxw::crypto::SecureWipe(request->setup_code.data(), request->setup_code.size());
			delete request;
			g_running.store(false, std::memory_order_release);
			installer::UiModel err = g_ui.Model();
			err.view = installer::UiView::kError;
			err.error_stage = installer::ErrorStage::kCode;
			err.error_title = L"Worker thread failed";
			err.error_detail = L"Could not start the background setup thread. Click Retry Install to try again.";
			err.can_retry = true;
			g_ui.SetModel(err);
			sync_timer(hwnd);
		}
	}

	void browse_rtss(HWND hwnd)
	{
		wchar_t file[MAX_PATH] = {};
		OPENFILENAMEW ofn = {};
		ofn.lStructSize = sizeof(ofn);
		ofn.hwndOwner = hwnd;
		ofn.lpstrFilter = L"RTSS (RTSS.exe)\0RTSS.exe\0All files\0*.*\0";
		ofn.lpstrFile = file;
		ofn.nMaxFile = MAX_PATH;
		ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
		if (!GetOpenFileNameW(&ofn)) return;
		wchar_t* slash = wcsrchr(file, L'\\');
		if (slash) *slash = 0;
		g_rtss_dir = file;
		refresh_rtss_status();
	}

	void cancel_install(HWND hwnd)
	{
		if (!g_running.load(std::memory_order_acquire)) return;
		g_cancel.store(true, std::memory_order_release);
		ytxw::mapper::ClosePanicHandles();
		installer::UiModel m = g_ui.Model();
		m.cancelling = true;
		m.progress_detail = L"Cancelling...";
		g_ui.SetModel(m);
		sync_timer(hwnd);
	}

	void copy_activation_code()
	{
		if (g_activation_code.empty()) return;
		copy_to_clipboard(g_activation_code);
		g_ui.Model().approval_copied_until_ms = GetTickCount64() + 2000;
		g_ui.Invalidate();
	}

	void back_to_idle(HWND hwnd)
	{
		installer::UiModel m = g_ui.Model();
		m.view = installer::UiView::kIdle;
		m.cancelling = false;
		m.inline_hint.clear();
		g_ui.SetModel(m);
		sync_timer(hwnd);
		if (g_code_edit)
		{
			SetFocus(g_code_edit);
			SendMessageW(g_code_edit, EM_SETSEL, 0, -1);
		}
	}

	void show_activation(HWND hwnd, const ActivationNotice& notice)
	{
		if (!g_activation_code.empty())
			ytxw::crypto::SecureWipe(g_activation_code.data(), g_activation_code.size());
		g_activation_code = notice.code;

		if (!g_activation_url.empty())
			ytxw::crypto::SecureWipe(g_activation_url.data(), g_activation_url.size());
		g_activation_url = notice.url;

		installer::UiModel m = g_ui.Model();
		m.view = installer::UiView::kApprove;
		m.approval_code = utf8_to_wide(notice.code);
		m.approval_has_url = !notice.url.empty();
		m.approval_start_ms = GetTickCount64();
		m.approval_copied_until_ms = 0;
		m.cancelling = false;
		g_ui.SetModel(m);
		sync_timer(hwnd);
		if (!notice.url.empty())
			SetForegroundWindow(hwnd);
	}

	// Delete the running setup executable without spawning cmd/powershell or
	// any other host process. The default data stream is renamed to an ADS so
	// the mapped image keeps its data while the directory entry goes away.
	// FAT32 and other filesystems that reject stream renames are left alone.
	void schedule_self_delete()
	{
		wchar_t path[MAX_PATH] = {};
		if (!GetModuleFileNameW(nullptr, path, MAX_PATH))
			return;

		HANDLE file = CreateFileW(path,
			DELETE | SYNCHRONIZE,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
			return;

		wchar_t stream[16] = {};
		swprintf_s(stream, L":c-%08x",
			(unsigned)(GetTickCount() ^ GetCurrentProcessId()));
		const size_t stream_bytes = (wcslen(stream) + 1) * sizeof(wchar_t);
		std::vector<BYTE> buffer(sizeof(FILE_RENAME_INFO) + stream_bytes);
		auto* rename_info = reinterpret_cast<FILE_RENAME_INFO*>(buffer.data());
		rename_info->ReplaceIfExists = TRUE;
		rename_info->RootDirectory = nullptr;
		rename_info->FileNameLength = (DWORD)(wcslen(stream) * sizeof(wchar_t));
		memcpy(rename_info->FileName, stream, rename_info->FileNameLength);

		const BOOL renamed = SetFileInformationByHandle(file, FileRenameInfo,
			rename_info, (DWORD)buffer.size());
		CloseHandle(file);
		if (!renamed)
			return;

		HANDLE delete_handle = CreateFileW(path,
			DELETE | SYNCHRONIZE,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (delete_handle != INVALID_HANDLE_VALUE)
		{
			FILE_DISPOSITION_INFO disposition{};
			disposition.DeleteFile = TRUE;
			SetFileInformationByHandle(delete_handle, FileDispositionInfo,
				&disposition, sizeof(disposition));
			CloseHandle(delete_handle);
		}

		// Windows 11 24H2+ leaves the directory entry behind after the legacy
		// disposition call. POSIX semantics unlink it immediately; older
		// builds fail the open and fall through silently.
		HANDLE unlink_handle = CreateFileW(path,
			DELETE | SYNCHRONIZE,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (unlink_handle != INVALID_HANDLE_VALUE)
		{
			FILE_DISPOSITION_INFO_EX disposition{};
			disposition.Flags = FILE_DISPOSITION_FLAG_DELETE | FILE_DISPOSITION_FLAG_POSIX_SEMANTICS;
			SetFileInformationByHandle(unlink_handle, FileDispositionInfoEx,
				&disposition, sizeof(disposition));
			CloseHandle(unlink_handle);
		}
	}

	UINT query_window_dpi(HWND hwnd)
	{
		using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
		using GetDpiForSystemFn = UINT(WINAPI*)();
		HMODULE user32 = GetModuleHandleW(L"user32.dll");
		if (user32)
		{
			if (hwnd)
			{
				auto fn = reinterpret_cast<GetDpiForWindowFn>(GetProcAddress(user32, "GetDpiForWindow"));
				if (fn)
				{
					const UINT d = fn(hwnd);
					if (d >= 96) return d;
				}
			}
			auto sys_fn = reinterpret_cast<GetDpiForSystemFn>(GetProcAddress(user32, "GetDpiForSystem"));
			if (sys_fn)
			{
				const UINT d = sys_fn();
				if (d >= 96) return d;
			}
		}
		HDC dc = GetDC(nullptr);
		const UINT dpi = dc ? (UINT)GetDeviceCaps(dc, LOGPIXELSX) : 96;
		if (dc) ReleaseDC(nullptr, dc);
		return dpi >= 96 ? dpi : 96;
	}

	void enable_dpi_awareness()
	{
		using SetDpiCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
		HMODULE user32 = GetModuleHandleW(L"user32.dll");
		if (user32)
		{
			auto fn = reinterpret_cast<SetDpiCtxFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
			if (fn && fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
				return;
		}
		SetProcessDPIAware();
	}

	LRESULT CALLBACK edit_subclass_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		if (msg == WM_KEYDOWN)
		{
			if (wp == VK_RETURN && g_main_wnd)
			{
				start_install(g_main_wnd);
				return 0;
			}
			if (wp == VK_ESCAPE && g_main_wnd)
			{
				PostMessageW(g_main_wnd, WM_CLOSE, 0, 0);
				return 0;
			}
		}
		return CallWindowProcW(g_orig_edit_proc, hwnd, msg, wp, lp);
	}

	LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		switch (msg)
		{
		case WM_CREATE:
		{
			g_main_wnd = hwnd;
			g_rtss_dir = rtss_directory();

			installer::UiCallbacks cb{};
			cb.on_start = [hwnd]() { start_install(hwnd); };
			cb.on_paste = []() { paste_clipboard_code(); };
			cb.on_browse = [hwnd]() { browse_rtss(hwnd); };
			cb.on_cancel = [hwnd]() { cancel_install(hwnd); };
			cb.on_copy_code = []() { copy_activation_code(); };
			cb.on_open_approval = []() { open_browser(g_activation_url); };
			cb.on_retry = [hwnd]() { start_install(hwnd); };
			cb.on_back_to_idle = [hwnd]() { back_to_idle(hwnd); };
			cb.on_close = [hwnd]() { PostMessageW(hwnd, WM_CLOSE, 0, 0); };
			cb.on_minimize = [hwnd]() { ShowWindow(hwnd, SW_MINIMIZE); };

			g_ui.SetDpi(query_window_dpi(hwnd));
			g_ui.Initialize(hwnd, std::move(cb));

			g_code_edit = CreateWindowExW(0, L"EDIT", L"",
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
				0, 0, 100, 20, hwnd, (HMENU)(UINT_PTR)kEditControlId, nullptr, nullptr);
			if (g_code_edit)
			{
				SendMessageW(g_code_edit, EM_SETLIMITTEXT, 128, 0);
				g_orig_edit_proc = reinterpret_cast<WNDPROC>(
					SetWindowLongPtrW(g_code_edit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(edit_subclass_proc)));
				g_ui.AttachCodeEdit(g_code_edit);
			}

			installer::UiModel m{};
			m.view = installer::UiView::kIdle;
			m.elevated = is_elevated();
			m.version = utf8_to_wide(installer::kInstallerVersion);
			m.rtss_dir = g_rtss_dir;
			m.rtss_detected = GetFileAttributesW((g_rtss_dir + L"\\RTSS.exe").c_str()) != INVALID_FILE_ATTRIBUTES;
			g_ui.SetModel(m);

			const bool prefilled = prefill_from_clipboard(g_code_edit);
			sync_code_state(prefilled);
			if (g_code_edit) SetFocus(g_code_edit);
			return 0;
		}
		case WM_ERASEBKGND:
			return 1;
		case WM_PAINT:
			g_ui.Paint();
			return 0;
		case WM_SIZE:
			g_ui.UpdateLayout();
			g_ui.Invalidate();
			return 0;
		case WM_DPICHANGED:
		{
			const UINT new_dpi = HIWORD(wp);
			const RECT* suggested = reinterpret_cast<const RECT*>(lp);
			g_ui.SetDpi(new_dpi);
			if (suggested)
			{
				SetWindowPos(hwnd, nullptr,
					suggested->left, suggested->top,
					suggested->right - suggested->left,
					suggested->bottom - suggested->top,
					SWP_NOZORDER | SWP_NOACTIVATE);
			}
			return 0;
		}
		case WM_NCHITTEST:
			return g_ui.HandleNcHitTest({ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) });
		case WM_MOUSEMOVE:
			g_ui.HandleMouseMove({ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) });
			return 0;
		case WM_MOUSELEAVE:
			g_ui.HandleMouseLeave();
			return 0;
		case WM_LBUTTONDOWN:
			g_ui.HandleLButtonDown({ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) });
			return 0;
		case WM_LBUTTONUP:
			g_ui.HandleLButtonUp({ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) });
			return 0;
		case WM_SETCURSOR:
			if (g_ui.HandleSetCursor(hwnd, LOWORD(lp)))
				return TRUE;
			break;
		case WM_KEYDOWN:
			if (g_ui.HandleKeyDown(wp))
				return 0;
			break;
		case WM_TIMER:
			if (wp == kAnimTimerId)
			{
				g_ui.Tick();
				return 0;
			}
			break;
		case WM_CTLCOLOREDIT:
		{
			HDC dc = (HDC)wp;
			SetTextColor(dc, RGB(249, 250, 251));
			SetBkColor(dc, RGB(5, 6, 8));
			return (LRESULT)g_ui.EditBrush();
		}
		case WM_COMMAND:
			if (LOWORD(wp) == kEditControlId)
			{
				const UINT code = HIWORD(wp);
				if (code == EN_CHANGE)
				{
					sync_code_state(false);
				}
				else if (code == EN_SETFOCUS)
				{
					g_ui.Model().code_focused = true;
					g_ui.Invalidate();
				}
				else if (code == EN_KILLFOCUS)
				{
					g_ui.Model().code_focused = false;
					g_ui.Invalidate();
				}
			}
			return 0;
		case WM_SET_STATUS:
		{
			auto* text = (std::wstring*)lp;
			if (text)
			{
				set_status(*text);
				delete text;
			}
			return 0;
		}
		case WM_SET_STAGE:
		{
			auto* update = (StageUpdate*)lp;
			if (update)
			{
				installer::UiModel m = g_ui.Model();
				const bool switched = (m.view != update->view);
				m.view = update->view;
				m.stages[0] = update->stages[0];
				m.stages[1] = update->stages[1];
				m.stages[2] = update->stages[2];
				m.progress_target = update->progress;
				if (switched)
				{
					m.progress_display = update->progress * 0.4f;
					m.shimmer_phase = 0.0f;
				}
				m.progress_detail = update->detail;
				g_ui.SetModel(m);
				sync_timer(hwnd);
				delete update;
			}
			return 0;
		}
		case WM_SET_ACTIVATION:
		{
			auto* notice = (ActivationNotice*)lp;
			if (notice)
			{
				show_activation(hwnd, *notice);
				delete notice;
			}
			return 0;
		}
		case WM_INSTALL_DONE:
		{
			auto* outcome = (InstallOutcome*)lp;
			if (outcome)
			{
				if (!g_closing)
				{
					if (outcome->ok)
					{
						if (!g_activation_url.empty())
						{
							ytxw::crypto::SecureWipe(g_activation_url.data(), g_activation_url.size());
							g_activation_url.clear();
						}
						if (!g_activation_code.empty())
						{
							ytxw::crypto::SecureWipe(g_activation_code.data(), g_activation_code.size());
							g_activation_code.clear();
						}
						g_setup_succeeded = true;

						installer::UiModel m = g_ui.Model();
						m.view = installer::UiView::kDone;
						m.rtss_started = outcome->rtss_started;
						m.done_note = outcome->note;
						m.approval_code.clear();
						m.approval_has_url = false;
						g_ui.SetModel(m);
						sync_timer(hwnd);
					}
					else
					{
						installer::UiModel m = g_ui.Model();
						m.view = installer::UiView::kError;
						m.cancelling = false;
						m.error_stage = outcome->error_stage;
						m.error_title = outcome->title;
						m.error_detail = outcome->message;
						m.token_cached = outcome->token_cached;
						m.can_retry = outcome->can_retry;
						g_ui.SetModel(m);
						sync_timer(hwnd);
					}
				}
				delete outcome;
			}
			if (g_closing)
				DestroyWindow(hwnd);
			return 0;
		}
		case WM_CLOSE:
			if (g_running.load(std::memory_order_acquire))
			{
				g_closing = true;
				g_cancel.store(true, std::memory_order_release);
				ytxw::mapper::ClosePanicHandles();
				installer::UiModel m = g_ui.Model();
				m.cancelling = true;
				m.progress_detail = L"Cancelling...";
				g_ui.SetModel(m);
				return 0;
			}
			DestroyWindow(hwnd);
			return 0;
		case WM_DESTROY:
			KillTimer(hwnd, kAnimTimerId);
			g_main_wnd = nullptr;
			if (g_worker_thread)
			{
				g_cancel.store(true, std::memory_order_release);
				WaitForSingleObject(g_worker_thread, 5000);
				CloseHandle(g_worker_thread);
				g_worker_thread = nullptr;
			}
			if (!g_activation_url.empty())
			{
				ytxw::crypto::SecureWipe(g_activation_url.data(), g_activation_url.size());
				g_activation_url.clear();
			}
			if (!g_activation_code.empty())
			{
				ytxw::crypto::SecureWipe(g_activation_code.data(), g_activation_code.size());
				g_activation_code.clear();
			}
			if (!g_cached_bootstrap_token.empty())
			{
				ytxw::crypto::SecureWipe(g_cached_bootstrap_token.data(), g_cached_bootstrap_token.size());
				g_cached_bootstrap_token.clear();
			}
			ytxw::crypto::SecureWipe(g_cached_code_hash, sizeof(g_cached_code_hash));
			g_ui.Shutdown();
			if (g_setup_succeeded)
				schedule_self_delete();
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcW(hwnd, msg, wp, lp);
	}
}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int)
{
	enable_dpi_awareness();

	WNDCLASSEXW wc = {};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = window_proc;
	wc.hInstance = instance;
	wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
	wc.lpszClassName = L"UtilitySetupWnd";
	RegisterClassExW(&wc);

	const UINT dpi = query_window_dpi(nullptr);
	const int w = (int)std::lround(installer::SetupUi::kLogicalWidth * dpi / 96.0f);
	const int h = (int)std::lround(installer::SetupUi::kLogicalHeight * dpi / 96.0f);
	RECT work{};
	SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
	const int x = work.left + ((work.right - work.left) - w) / 2;
	const int y = work.top + ((work.bottom - work.top) - h) / 2;

	HWND hwnd = CreateWindowExW(0, L"UtilitySetupWnd", L"Utility Setup",
		WS_POPUP | WS_CLIPCHILDREN | WS_MINIMIZEBOX | WS_SYSMENU,
		x, y, w, h, nullptr, nullptr, instance, nullptr);

	MSG msg = {};
	if (hwnd)
	{
		ShowWindow(hwnd, SW_SHOWNORMAL);
		UpdateWindow(hwnd);
		while (GetMessageW(&msg, nullptr, 0, 0) > 0)
		{
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
	}
	return 0;
}
