// One-time enroller: mints a session through the setup code, seals the
// bootstrap token for the on-disk stub, installs the payload next to RTSS, and
// completes the device approval so Ctrl+Alt+F9 never prompts again.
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

namespace
{
	constexpr int kWindowWidth = 600;
	constexpr int kWindowHeight = 330;
	constexpr UINT WM_SET_STATUS = WM_APP + 1;
	constexpr UINT WM_INSTALL_DONE = WM_APP + 2;

	HWND g_code_edit = nullptr;
	HWND g_path_edit = nullptr;
	HWND g_status = nullptr;
	HWND g_install_button = nullptr;
	HBRUSH g_background = nullptr;
	HBRUSH g_field = nullptr;
	std::atomic<bool> g_running{ false };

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
		HWND target = g_status;
		if (!target) return;
		auto* copy = new std::wstring(text);
		if (!PostMessageW(GetParent(target), WM_SET_STATUS, 0, (LPARAM)copy))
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

	void open_browser(const std::string& url)
	{
		if (url.empty()) return;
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
	};

	DWORD WINAPI activation_prompt(LPVOID param)
	{
		ActivationNotice* notice = (ActivationNotice*)param;
		if (!notice) return 0;
		std::string message = "Sign-in code copied to clipboard:\n\n" + notice->code +
			"\n\nApprove at the browser activation page to continue.";
		MessageBoxA(nullptr, message.c_str(), "Activation",
			MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
		ytxw::crypto::SecureWipe(notice->code.data(), notice->code.size());
		delete notice;
		return 0;
	}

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

		const std::string open_marker = "Open ";
		if (text.rfind(open_marker, 0) == 0)
		{
			size_t url_end = text.find('\n', open_marker.size());
			open_browser(text.substr(open_marker.size(), url_end - open_marker.size()));
		}
		copy_to_clipboard(code);

		ActivationNotice* notice = new ActivationNotice();
		notice->code = code;
		CreateThread(nullptr, 0, activation_prompt, notice, 0, nullptr);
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
			*detail = L"Payload file is missing next to the setup program.";
			return false;
		}
		const std::wstring plugin_dir = rtss_dir + L"\\Plugins\\Client";
		SHCreateDirectoryExW(nullptr, plugin_dir.c_str(), nullptr);
		const std::wstring target = plugin_dir + L"\\OverlayUtility.dll";
		if (CopyFileW(source.c_str(), target.c_str(), FALSE)) return true;
		if (GetLastError() == ERROR_SHARING_VIOLATION)
			*detail = L"Close RivaTuner Statistics Server and run setup again.";
		else
			*detail = L"Could not write the plugin file.";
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

		post_status(L"Requesting setup token...");
		std::string bootstrap_token;
		std::string expires_at;
		if (!client.Bootstrap(request->setup_code, product, &bootstrap_token, &expires_at))
		{
			outcome.message = L"Invalid or expired setup code.";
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

		post_status(L"Checking RivaTuner Statistics Server...");
		const std::wstring rtss_exe = request->rtss_dir + L"\\RTSS.exe";
		const bool rtss_present =
			!request->rtss_dir.empty() &&
			GetFileAttributesW(rtss_exe.c_str()) != INVALID_FILE_ATTRIBUTES;
		emit("rtss_check", rtss_present ? "ok" : "fail");
		if (!rtss_present)
		{
			outcome.message = L"RTSS.exe was not found at the selected path.";
			wipe_bootstrap();
			return outcome;
		}

		post_status(L"Sealing credentials...");
		const bool sealed = seal_bootstrap(bootstrap_token);
		emit("credential", sealed ? "ok" : "fail");
		if (!sealed)
		{
			outcome.message = L"Could not store the local credential.";
			wipe_bootstrap();
			return outcome;
		}

		const bool self_test = self_test_bootstrap(bootstrap_token);
		emit("self_test", self_test ? "ok" : "fail");
		if (!self_test)
		{
			outcome.message = L"Credential self-test failed.";
			wipe_bootstrap();
			return outcome;
		}

		post_status(L"Installing plugin...");
		std::wstring detail;
		const bool installed = install_payload(request->rtss_dir, &detail);
		emit("write", installed ? "ok" : "fail");
		if (!installed)
		{
			outcome.message = detail;
			wipe_bootstrap();
			return outcome;
		}

		post_status(L"Approving this PC...");
		std::string token_error;
		if (!host::EnsureTokens(&client, product, nullptr, device_code_notify, &token_error))
		{
			outcome.message = L"Device approval failed.";
			wipe_bootstrap();
			return outcome;
		}

		emit("done", "ok");
		outcome.ok = true;
		outcome.message = L"Setup complete. Restart RivaTuner Statistics Server and press Ctrl+Alt+F9 in-game.";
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
		if (!PostMessageW(g_install_button ? GetParent(g_install_button) : nullptr,
			WM_INSTALL_DONE, 0, (LPARAM)heap))
			delete heap;
		g_running.store(false, std::memory_order_release);
		return 0;
	}

	void start_install(HWND hwnd)
	{
		if (g_running.exchange(true, std::memory_order_acq_rel)) return;

		wchar_t code_buf[256] = {};
		wchar_t path_buf[MAX_PATH] = {};
		GetWindowTextW(g_code_edit, code_buf, 256);
		GetWindowTextW(g_path_edit, path_buf, MAX_PATH);
		std::string code = wide_to_utf8(code_buf);
		if (!setup_code_shape(code))
		{
			g_running.store(false, std::memory_order_release);
			set_status(L"Enter the 43-character setup code from the portal.");
			return;
		}

		auto* request = new InstallRequest();
		request->setup_code = code;
		request->rtss_dir = path_buf;
		ytxw::crypto::SecureWipe((uint8_t*)code_buf, sizeof(code_buf));

		EnableWindow(g_install_button, FALSE);
		set_status(L"Starting...");
		if (!CreateThread(nullptr, 0, install_worker, request, 0, nullptr))
		{
			delete request;
			EnableWindow(g_install_button, TRUE);
			g_running.store(false, std::memory_order_release);
			set_status(L"Could not start the installer thread.");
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

	LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		switch (msg)
		{
		case WM_CREATE:
		{
			CreateWindowW(L"STATIC", L"Setup Code", WS_CHILD | WS_VISIBLE,
				24, 22, 120, 20, hwnd, nullptr, nullptr, nullptr);
			g_code_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
				24, 44, 540, 26, hwnd, nullptr, nullptr, nullptr);
			CreateWindowW(L"STATIC", L"Server Folder", WS_CHILD | WS_VISIBLE,
				24, 84, 120, 20, hwnd, nullptr, nullptr, nullptr);
			g_path_edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", rtss_directory().c_str(),
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
				24, 106, 448, 26, hwnd, nullptr, nullptr, nullptr);
			CreateWindowW(L"BUTTON", L"Browse", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
				482, 105, 82, 28, hwnd, (HMENU)1001, nullptr, nullptr);
			g_install_button = CreateWindowW(L"BUTTON", L"Complete Setup",
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
				24, 152, 160, 32, hwnd, (HMENU)1002, nullptr, nullptr);
			g_status = CreateWindowW(L"STATIC", L"Paste the setup code and click Complete Setup.",
				WS_CHILD | WS_VISIBLE | SS_LEFT,
				24, 200, 540, 96, hwnd, nullptr, nullptr, nullptr);
			prefill_from_clipboard(g_code_edit);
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
		case WM_INSTALL_DONE:
		{
			auto* outcome = (InstallOutcome*)lp;
			if (outcome)
			{
				if (g_install_button) EnableWindow(g_install_button, TRUE);
				SetWindowTextW(g_status, outcome->message.c_str());
				MessageBoxW(hwnd, outcome->message.c_str(), L"Setup",
					MB_OK | (outcome->ok ? MB_ICONINFORMATION : MB_ICONWARNING));
				delete outcome;
			}
			return 0;
		}
		case WM_COMMAND:
			if (LOWORD(wp) == 1001) browse_rtss(hwnd);
			else if (LOWORD(wp) == 1002) start_install(hwnd);
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcW(hwnd, msg, wp, lp);
	}
}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int)
{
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

	if (g_background) DeleteObject(g_background);
	if (g_field) DeleteObject(g_field);
	return 0;
}
