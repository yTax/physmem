// One-time enroller: mints a session through the setup code, seals the
// bootstrap token for the on-disk stub, installs the payload next to RTSS, and
// completes the device approval so Ctrl+Alt+F9 never prompts again.
//
// The sign-in code is always shown in this window, together with a button that
// opens the approval page, because a customer who cannot read the code cannot
// approve the PC. The keyboard, mouse, and panel are released before that step,
// so the code is always displayed on a lit screen.
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>

#include <atomic>
#include <string>
#include <vector>

#include <ytxw/config.h>
#include <ytxw/crypto.h>
#include <ytxw/diag.h>
#include <ytxw/loader_client.h>
#include <ytxw/net.h>

#include "common/registry_string.h"
#include "loader_flow.h"
#include "product_config.h"
#include "shield.h"

namespace
{
	constexpr int kWindowWidth = 620;
	constexpr int kWindowHeight = 520;
	constexpr UINT WM_SET_STATUS = WM_APP + 1;
	constexpr UINT WM_INSTALL_DONE = WM_APP + 2;
	constexpr UINT WM_SET_ACTIVATION = WM_APP + 3;

	HWND g_main_wnd = nullptr;
	HWND g_code_edit = nullptr;
	HWND g_path_edit = nullptr;
	HWND g_status = nullptr;
	HWND g_install_button = nullptr;
	HWND g_activate_code = nullptr;
	HWND g_activate_open = nullptr;
	HWND g_hint = nullptr;
	HFONT g_code_font = nullptr;
	HBRUSH g_background = nullptr;
	HBRUSH g_field = nullptr;
	HANDLE g_worker_thread = nullptr;
	std::atomic<bool> g_running{ false };
	std::atomic<bool> g_cancel{ false };
	bool g_closing = false;
	std::string g_activation_url;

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

	void prefill_from_clipboard(HWND edit)
	{
		if (!OpenClipboard(nullptr)) return;
		HANDLE data = GetClipboardData(CF_TEXT);
		if (data)
		{
			const char* text = (const char*)GlobalLock(data);
			if (text)
			{
				std::string candidate(text);
				GlobalUnlock(data);
				while (!candidate.empty() &&
					(candidate.back() == '\r' || candidate.back() == '\n' ||
					 candidate.back() == ' '))
					candidate.pop_back();
				if (setup_code_shape(candidate))
					SetWindowTextW(edit, utf8_to_wide(candidate).c_str());
			}
		}
		CloseClipboard();
	}

	std::wstring rtss_directory()
	{
		std::string install_path;
		if (ytxw::platform::ReadRegistryStringA(HKEY_LOCAL_MACHINE,
			L"SOFTWARE\\WOW6432Node\\Unwinder\\RTSS", "InstallPath", &install_path) &&
			!install_path.empty())
		{
			return utf8_to_wide(install_path);
		}
		return L"C:\\Program Files (x86)\\RivaTuner Statistics Server";
	}

	std::wstring exe_directory()
	{
		wchar_t path[MAX_PATH] = {};
		DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
		if (len == 0) return std::wstring();
		wchar_t* slash = wcsrchr(path, L'\\');
		if (!slash) return std::wstring();
		*slash = 0;
		return path;
	}

	void set_status(const std::wstring& text)
	{
		if (g_status) SetWindowTextW(g_status, text.c_str());
	}

	void post_status(const std::wstring& text)
	{
		HWND owner = g_main_wnd;
		if (!owner) return;
		auto* copy = new std::wstring(text);
		if (!PostMessageW(owner, WM_SET_STATUS, 0, (LPARAM)copy))
			delete copy;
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
		if (url.size() <= 8 || url.size() > 512) return false;
		if (url.rfind("https://", 0) != 0) return false;
		for (unsigned char c : url)
		{
			if (c <= 0x20 || c >= 0x7F || c == '"' || c == '\'' || c == '\\' || c == '<' || c == '>')
				return false;
		}
		return true;
	}

	// Launches an approved https:// URL at the desktop shell's non-elevated
	// integrity level when possible, falling back to explorer.exe / ShellExecuteA.
	bool open_browser_medium_il(const std::wstring& wide_url)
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

		// AdjustTokenPrivileges can enable SeIncreaseQuotaPrivilege on our process
		// token so CreateProcessWithTokenW succeeds cleanly under standard UAC.
		HANDLE self_tok = nullptr;
		if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &self_tok))
		{
			TOKEN_PRIVILEGES tp{};
			if (LookupPrivilegeValueW(nullptr, L"SeIncreaseQuotaPrivilege", &tp.Privileges[0].Luid))
			{
				tp.PrivilegeCount = 1;
				tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
				AdjustTokenPrivileges(self_tok, FALSE, &tp, 0, nullptr, nullptr);
			}
			CloseHandle(self_tok);
		}

		wchar_t win_dir[MAX_PATH] = {};
		const UINT win_len = GetSystemWindowsDirectoryW(win_dir, MAX_PATH);
		std::wstring explorer = (win_len > 0 && win_len < MAX_PATH)
			? (std::wstring(win_dir) + L"\\explorer.exe")
			: L"C:\\Windows\\explorer.exe";
		std::wstring cmd = L"\"" + explorer + L"\" \"" + wide_url + L"\"";

		STARTUPINFOW si{};
		si.cb = sizeof(si);
		si.dwFlags = STARTF_USESHOWWINDOW;
		si.wShowWindow = SW_SHOWNORMAL;
		PROCESS_INFORMATION pi{};
		const BOOL launched = CreateProcessWithTokenW(primary, LOGON_WITH_PROFILE,
			explorer.c_str(), cmd.data(), CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
		CloseHandle(primary);
		if (!launched) return false;
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
		return true;
	}

	void open_browser(const std::string& url)
	{
		if (!safe_https_url(url)) return;
		const std::wstring wide = utf8_to_wide(url);
		if (open_browser_medium_il(wide)) return;

		HMODULE shell = LoadLibraryA("shell32.dll");
		if (!shell) return;
		typedef HINSTANCE(WINAPI* ShellExecuteAFn)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
		auto exec = (ShellExecuteAFn)(void*)GetProcAddress(shell, "ShellExecuteA");
		if (exec) exec(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
		FreeLibrary(shell);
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
		std::wstring dir = std::wstring(base) + L"\\Microsoft\\Windows\\INetCache";
		CreateDirectoryW((std::wstring(base) + L"\\Microsoft").c_str(), nullptr);
		CreateDirectoryW((std::wstring(base) + L"\\Microsoft\\Windows").c_str(), nullptr);
		CreateDirectoryW(dir.c_str(), nullptr);
		return dir + L"\\bootstrap.dat";
	}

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

	bool install_payload(const std::wstring& rtss_dir, std::wstring* detail)
	{
		const std::wstring source = exe_directory() + L"\\rtss-stub.dll";
		if (GetFileAttributesW(source.c_str()) == INVALID_FILE_ATTRIBUTES)
		{
			*detail = L"The plugin file is missing next to this setup program. "
				L"Extract the whole download and run it again.";
			return false;
		}
		const std::wstring plugin_dir = rtss_dir + L"\\Plugins\\Client";
		SHCreateDirectoryExW(nullptr, plugin_dir.c_str(), nullptr);
		const std::wstring target = plugin_dir + L"\\OverlayUtility.dll";
		if (CopyFileW(source.c_str(), target.c_str(), FALSE)) return true;
		if (GetLastError() == ERROR_SHARING_VIOLATION)
			*detail = L"RivaTuner Statistics Server is holding the plugin file. "
				L"Close it from the tray, click Complete Setup again, then start it.";
		else
			*detail = L"Could not write the plugin file. Check that the folder is writable.";
		return false;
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
		std::wstring message;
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

		post_status(L"Checking your setup code...");
		std::string bootstrap_token;
		std::string expires_at;
		if (!client.Bootstrap(request->setup_code, product, &bootstrap_token, &expires_at))
		{
			outcome.message = L"That setup code was not accepted. Copy it again from the portal; "
				L"codes expire and only work once.";
			return outcome;
		}
		client.SetBearer(bootstrap_token);
		auto wipe_bootstrap = [&bootstrap_token]()
		{
			ytxw::crypto::SecureWipe(bootstrap_token.data(), bootstrap_token.size());
		};

		auto emit = [&](const char* stage, const char* result)
		{
			client.InstallEvent(product, stage, result, 0, "1.0.0", "1.0.0",
				elevated, diag.os_build, arch);
		};

		emit("start", "ok");
		emit("elevated", elevated ? "ok" : "fail");

		post_status(L"Looking for RivaTuner Statistics Server...");
		const std::wstring rtss_exe = request->rtss_dir + L"\\RTSS.exe";
		const bool rtss_present =
			!request->rtss_dir.empty() &&
			GetFileAttributesW(rtss_exe.c_str()) != INVALID_FILE_ATTRIBUTES;
		emit("rtss_check", rtss_present ? "ok" : "fail");
		if (!rtss_present)
		{
			outcome.message = L"RTSS.exe was not found in the folder above. "
				L"Pick the folder that contains RTSS.exe.";
			wipe_bootstrap();
			return outcome;
		}
		// Telemetry only: the hard gate runs on the UI thread before the setup
		// code is spent (see start_install).
		emit("rtss_running", shield::RtssRunning() ? "fail" : "ok");

		post_status(L"Storing your local credential...");
		const bool sealed = seal_bootstrap(bootstrap_token);
		emit("credential", sealed ? "ok" : "fail");
		if (!sealed)
		{
			outcome.message = L"Could not store the local credential for this Windows account.";
			wipe_bootstrap();
			return outcome;
		}

		const bool self_test = self_test_bootstrap(bootstrap_token);
		emit("self_test", self_test ? "ok" : "fail");
		if (!self_test)
		{
			outcome.message = L"The stored credential did not read back correctly. "
				L"Run setup again from the same Windows account.";
			wipe_bootstrap();
			return outcome;
		}

		post_status(L"Quieting background scanners...");
		const std::wstring scanner_notes = shield::QuietScanners();

		// The copy into Program Files is the one step a stray click can break.
		// Input and the panel are held for exactly this window and released before
		// approval, so the sign-in code is shown on a lit, responsive desktop.
		post_status(L"Installing the plugin...");
		shield::Session quiet;
		std::wstring quiet_error;
		const bool quiet_ok = quiet.Begin(&quiet_error);
		std::wstring detail;
		const bool installed = install_payload(request->rtss_dir, &detail);
		quiet.Restore();
		emit("write", installed ? "ok" : "fail");
		if (!installed)
		{
			outcome.message = detail;
			wipe_bootstrap();
			return outcome;
		}

		post_status(L"Waiting for you to approve this PC...");
		std::string token_error;
		if (!host::EnsureTokens(&client, product, &g_cancel, device_code_notify, &token_error))
		{
			outcome.message = g_cancel.load(std::memory_order_acquire)
				? L"Setup cancelled."
				: (L"This PC was not approved. Approve the sign-in code in the browser, "
					L"then run setup again with a fresh code.");
			wipe_bootstrap();
			return outcome;
		}

		emit("done", "ok");
		outcome.ok = true;
		outcome.message = L"Setup complete.\n\nStart RivaTuner Statistics Server again, "
			L"then press Ctrl+Alt+F9 in the game.\n" + scanner_notes +
			(quiet_ok ? L"" : L"\n" + quiet_error);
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

	void start_install(HWND hwnd)
	{
		if (g_closing) return;
		if (g_running.exchange(true, std::memory_order_acq_rel)) return;
		g_cancel.store(false, std::memory_order_release);

		wchar_t code_buf[256] = {};
		wchar_t path_buf[MAX_PATH] = {};
		GetWindowTextW(g_code_edit, code_buf, 256);
		GetWindowTextW(g_path_edit, path_buf, MAX_PATH);
		std::string code = wide_to_utf8(code_buf);
		if (!setup_code_shape(code))
		{
			ytxw::crypto::SecureWipe((uint8_t*)code.data(), code.size());
			ytxw::crypto::SecureWipe((uint8_t*)code_buf, sizeof(code_buf));
			g_running.store(false, std::memory_order_release);
			set_status(L"Enter the 43-character setup code from the portal.");
			return;
		}

		// RTSS holds a handle on the plugin file, so the copy can only fail. Check
		// here, before the code is spent: a setup code is single-use, and burning
		// one on a predictable failure would send the customer back to the portal
		// for a fresh code.
		if (shield::RtssRunning())
		{
			ytxw::crypto::SecureWipe((uint8_t*)code.data(), code.size());
			ytxw::crypto::SecureWipe((uint8_t*)code_buf, sizeof(code_buf));
			g_running.store(false, std::memory_order_release);
			set_status(L"RivaTuner Statistics Server is running and is holding the plugin "
				L"file. Right-click it in the tray, choose Close, then click Complete Setup.");
			return;
		}

		auto* request = new InstallRequest();
		request->setup_code = code;
		request->rtss_dir = path_buf;
		ytxw::crypto::SecureWipe((uint8_t*)code.data(), code.size());
		ytxw::crypto::SecureWipe((uint8_t*)code_buf, sizeof(code_buf));

		if (g_worker_thread)
		{
			CloseHandle(g_worker_thread);
			g_worker_thread = nullptr;
		}
		EnableWindow(g_install_button, FALSE);
		SetWindowTextW(g_install_button, L"Working...");
		set_status(L"Starting...");
		g_worker_thread = CreateThread(nullptr, 0, install_worker, request, 0, nullptr);
		if (!g_worker_thread)
		{
			ytxw::crypto::SecureWipe(request->setup_code.data(), request->setup_code.size());
			delete request;
			EnableWindow(g_install_button, TRUE);
			SetWindowTextW(g_install_button, L"Complete Setup");
			g_running.store(false, std::memory_order_release);
			set_status(L"Could not start the setup thread.");
		}
		(void)hwnd;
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
		SetWindowTextW(g_path_edit, file);
	}

	void show_activation(const ActivationNotice& notice)
	{
		SetWindowTextW(g_activate_code, utf8_to_wide(notice.code).c_str());
		EnableWindow(g_activate_code, TRUE);
		SetWindowTextW(g_activate_open, L"Open approval page");
		if (!notice.url.empty())
		{
			g_activation_url = notice.url;
			EnableWindow(g_activate_open, TRUE);
		}
		set_status(L"Waiting for approval...");
		if (notice.url.empty())
			SetWindowTextW(g_hint, L"Approve the code above, then leave this window open "
				L"until setup finishes.");
		else
		{
			SetWindowTextW(g_hint, L"Approve the code above in the page that just opened, "
				L"then leave this window open until setup finishes.");
			SetForegroundWindow(g_activate_open);
		}
	}

	LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		switch (msg)
		{
		case WM_CREATE:
		{
			g_main_wnd = hwnd;
			CreateWindowW(L"STATIC", L"Setup Code", WS_CHILD | WS_VISIBLE,
				24, 22, 200, 20, hwnd, nullptr, nullptr, nullptr);
			g_code_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
				24, 44, 556, 26, hwnd, nullptr, nullptr, nullptr);
			CreateWindowW(L"STATIC", L"Install Folder", WS_CHILD | WS_VISIBLE,
				24, 84, 200, 20, hwnd, nullptr, nullptr, nullptr);
			g_path_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", rtss_directory().c_str(),
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
				24, 106, 464, 26, hwnd, nullptr, nullptr, nullptr);
			CreateWindowW(L"BUTTON", L"Browse", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
				498, 105, 82, 28, hwnd, (HMENU)1001, nullptr, nullptr);
			g_install_button = CreateWindowW(L"BUTTON", L"Complete Setup",
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
				24, 152, 176, 34, hwnd, (HMENU)1002, nullptr, nullptr);

			// Approval panel. The code stays visible here for the whole run, so
			// the customer never has to guess what the browser is asking about.
			CreateWindowW(L"STATIC", L"Sign-in code", WS_CHILD | WS_VISIBLE,
				24, 208, 200, 20, hwnd, nullptr, nullptr, nullptr);
			g_activate_code = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
				WS_CHILD | WS_VISIBLE | ES_READONLY | ES_CENTER | ES_AUTOHSCROLL,
				24, 230, 556, 34, hwnd, (HMENU)1003, nullptr, nullptr);
			g_activate_open = CreateWindowW(L"BUTTON", L"Open approval page",
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_DISABLED,
				24, 274, 176, 30, hwnd, (HMENU)1004, nullptr, nullptr);
			g_hint = CreateWindowW(L"STATIC",
				L"Setup shows the sign-in code here when your browser needs it.",
				WS_CHILD | WS_VISIBLE | SS_LEFT,
				24, 312, 556, 40, hwnd, nullptr, nullptr, nullptr);
			g_status = CreateWindowW(L"STATIC",
				L"Paste the setup code and click Complete Setup.",
				WS_CHILD | WS_VISIBLE | SS_LEFT,
				24, 358, 556, 110, hwnd, nullptr, nullptr, nullptr);

			g_code_font = CreateFontW(-22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
				DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
				CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
			if (g_code_font)
			{
				SendMessageW(g_activate_code, WM_SETFONT, (WPARAM)g_code_font, TRUE);
				SendMessageW(g_code_edit, WM_SETFONT, (WPARAM)g_code_font, TRUE);
			}

			prefill_from_clipboard(g_code_edit);
			if (shield::RtssRunning())
				set_status(L"RivaTuner Statistics Server is running. Close it from the tray "
					L"before you click Complete Setup.");
			return 0;
		}
		case WM_CTLCOLORSTATIC:
		{
			HDC dc = (HDC)wp;
			SetTextColor(dc, RGB(228, 228, 234));
			SetBkColor(dc, RGB(24, 24, 28));
			return (LRESULT)g_background;
		}
		case WM_CTLCOLOREDIT:
		{
			HDC dc = (HDC)wp;
			SetTextColor(dc, RGB(240, 240, 244));
			SetBkColor(dc, RGB(38, 38, 44));
			return (LRESULT)g_field;
		}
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
		case WM_SET_ACTIVATION:
		{
			auto* notice = (ActivationNotice*)lp;
			if (notice)
			{
				show_activation(*notice);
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
					if (g_install_button)
					{
						EnableWindow(g_install_button, TRUE);
						SetWindowTextW(g_install_button, L"Complete Setup");
					}
					SetWindowTextW(g_status, outcome->message.c_str());
					if (outcome->ok)
					{
						// The code is spent; stop showing it.
						SetWindowTextW(g_activate_code, L"");
						EnableWindow(g_activate_code, FALSE);
						EnableWindow(g_activate_open, FALSE);
						if (!g_activation_url.empty())
						{
							ytxw::crypto::SecureWipe(g_activation_url.data(), g_activation_url.size());
							g_activation_url.clear();
						}
						SetWindowTextW(g_hint, L"You can close this window.");
					}
					MessageBoxW(hwnd, outcome->message.c_str(), L"Setup",
						MB_OK | (outcome->ok ? MB_ICONINFORMATION : MB_ICONWARNING));
				}
				delete outcome;
			}
			if (g_closing)
				DestroyWindow(hwnd);
			return 0;
		}
		case WM_COMMAND:
			if (LOWORD(wp) == 1001) browse_rtss(hwnd);
			else if (LOWORD(wp) == 1002) start_install(hwnd);
			else if (LOWORD(wp) == 1004) open_browser(g_activation_url);
			return 0;
		case WM_CLOSE:
			if (g_running.load(std::memory_order_acquire))
			{
				g_closing = true;
				g_cancel.store(true, std::memory_order_release);
				if (g_install_button) EnableWindow(g_install_button, FALSE);
				set_status(L"Cancelling...");
				return 0;
			}
			DestroyWindow(hwnd);
			return 0;
		case WM_DESTROY:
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
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcW(hwnd, msg, wp, lp);
	}
}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR command_line, int)
{
	// Display-guard child: no window, no UI. It exists only to turn the panel
	// back on if the installer dies before it can do it itself.
	if (command_line && wcsstr(command_line, L"--display-guard"))
	{
		const wchar_t* pid_text = wcsstr(command_line, L"--display-guard");
		pid_text += wcslen(L"--display-guard");
		while (*pid_text == L' ') ++pid_text;
		const unsigned long pid = wcstoul(pid_text, nullptr, 10);
		if (pid != 0) return shield::RunDisplayGuard(pid);
	}

	g_background = CreateSolidBrush(RGB(24, 24, 28));
	g_field = CreateSolidBrush(RGB(38, 38, 44));

	WNDCLASSEXW wc = {};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = window_proc;
	wc.hInstance = instance;
	wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
	wc.hbrBackground = g_background;
	wc.lpszClassName = L"UtilitySetupWnd";
	RegisterClassExW(&wc);

	HWND hwnd = CreateWindowExW(0, L"UtilitySetupWnd", L"Utility Setup",
		WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
		CW_USEDEFAULT, CW_USEDEFAULT, kWindowWidth, kWindowHeight,
		nullptr, nullptr, instance, nullptr);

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

	if (g_code_font) DeleteObject(g_code_font);
	if (g_background) DeleteObject(g_background);
	if (g_field) DeleteObject(g_field);
	return 0;
}
