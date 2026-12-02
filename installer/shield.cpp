// Quiet window around the privileged plugin copy: the background scanners that
// hold handles on new binaries are paused, a paired keyboard/mouse hold stops a
// stray click from interrupting the write, and a topmost black curtain covers
// the desktop while the copy runs. The curtain is a normal window; it never
// disconnects the monitor or changes display power state.
//
// Deliberately narrow and fully reversible. No service start type is touched
// and no security product is disabled, so the scanners return on their own
// schedule and a reboot is never required.
#include "shield.h"

#include <windows.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <winsvc.h>

#include <cwchar>
#include <string>

namespace shield
{
	namespace
	{
		// Services that scan or index freshly written files. Stopping is enough;
		// the start type is never modified, so they return on reboot and on
		// their own triggers.
		const wchar_t* const kServiceNames[] = {
			L"SysMain",
			L"DusmSvc",
			L"PcaSvc",
			L"DPS",
			L"DiagTrack",
			L"WSearch",
		};

		bool process_running(const wchar_t* wanted)
		{
			HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
			if (snap == INVALID_HANDLE_VALUE) return false;
			PROCESSENTRY32W entry = {};
			entry.dwSize = sizeof(entry);
			bool found = false;
			if (Process32FirstW(snap, &entry))
			{
				do
				{
					if (_wcsicmp(entry.szExeFile, wanted) == 0)
					{
						found = true;
						break;
					}
				} while (Process32NextW(snap, &entry));
			}
			CloseHandle(snap);
			return found;
		}

		struct GuardContext
		{
			HANDLE armed = nullptr;
			HANDLE release = nullptr;
			volatile LONG blocked = 0;
		};

		DWORD WINAPI input_guard(LPVOID param)
		{
			GuardContext* ctx = (GuardContext*)param;
			const BOOL ok = BlockInput(TRUE);
			InterlockedExchange(&ctx->blocked, ok ? 1 : 0);
			SetEvent(ctx->armed);
			if (ok)
			{
				// Separate manual-reset event: armed is already set, so waiting
				// on it would return at once and drop the block.
				WaitForSingleObject(ctx->release, INFINITE);
				Sleep(40);
				BlockInput(FALSE);
			}
			return 0;
		}

		LRESULT CALLBACK curtain_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
		{
			if (msg == WM_ERASEBKGND) return 1;
			return DefWindowProcW(hwnd, msg, wp, lp);
		}

		HWND create_curtain()
		{
			static bool registered = false;
			const wchar_t* cls = L"UtilitySetupCurtain";
			if (!registered)
			{
				WNDCLASSEXW wc = {};
				wc.cbSize = sizeof(wc);
				wc.lpfnWndProc = curtain_proc;
				wc.hInstance = GetModuleHandleW(nullptr);
				wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
				wc.lpszClassName = cls;
				if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
					return nullptr;
				registered = true;
			}

			const int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
			const int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
			const int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
			const int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
			HWND window = CreateWindowExW(
				WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
				cls, L"", WS_POPUP | WS_VISIBLE,
				x, y, w > 0 ? w : 1, h > 0 ? h : 1,
				nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
			if (!window) return nullptr;
			ShowWindow(window, SW_SHOWNOACTIVATE);
			UpdateWindow(window);
			SetWindowPos(window, HWND_TOPMOST, x, y, w, h,
				SWP_NOACTIVATE | SWP_SHOWWINDOW);
			return window;
		}
	}

	Session::~Session()
	{
		Restore();
	}

	bool RtssRunning()
	{
		return process_running(L"RTSS.exe");
	}

	namespace
	{
		BOOL CALLBACK close_pid_windows(HWND hwnd, LPARAM lp)
		{
			const DWORD wanted = (DWORD)lp;
			DWORD pid = 0;
			GetWindowThreadProcessId(hwnd, &pid);
			if (pid == wanted)
				PostMessageW(hwnd, WM_CLOSE, 0, 0);
			return TRUE;
		}
	}

	bool CloseRtss(unsigned int timeout_ms)
	{
		static const wchar_t* const kTargets[] = {
			L"RTSS.exe",
			L"RTSSHooksLoader64.exe",
			L"RTSSHooksLoader.exe",
			L"EncoderServer64.exe",
			L"EncoderServer.exe",
		};
		if (!RtssRunning()) return true;

		HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (snap != INVALID_HANDLE_VALUE)
		{
			PROCESSENTRY32W pe = {};
			pe.dwSize = sizeof(pe);
			if (Process32FirstW(snap, &pe))
			{
				do
				{
					if (_wcsicmp(pe.szExeFile, L"RTSS.exe") == 0)
						EnumWindows(close_pid_windows, (LPARAM)pe.th32ProcessID);
				} while (Process32NextW(snap, &pe));
			}
			CloseHandle(snap);
		}

		const DWORD gentle = timeout_ms > 2000 ? 2000 : timeout_ms / 2;
		for (DWORD waited = 0; waited < gentle; waited += 100)
		{
			if (!RtssRunning()) return true;
			Sleep(100);
		}

		snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (snap != INVALID_HANDLE_VALUE)
		{
			PROCESSENTRY32W pe = {};
			pe.dwSize = sizeof(pe);
			if (Process32FirstW(snap, &pe))
			{
				do
				{
					for (const wchar_t* name : kTargets)
					{
						if (_wcsicmp(pe.szExeFile, name) == 0)
						{
							HANDLE proc = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
							if (proc)
							{
								TerminateProcess(proc, 0);
								WaitForSingleObject(proc, 1500);
								CloseHandle(proc);
							}
							break;
						}
					}
				} while (Process32NextW(snap, &pe));
			}
			CloseHandle(snap);
		}

		for (DWORD waited = 0; waited < 2000; waited += 100)
		{
			if (!RtssRunning()) return true;
			Sleep(100);
		}
		return !RtssRunning();
	}

	namespace
	{
		bool open_shell_primary_token(HANDLE* out_primary)
		{
			if (!out_primary) return false;
			*out_primary = nullptr;
			HWND shell = GetShellWindow();
			if (!shell) return false;
			DWORD pid = 0;
			GetWindowThreadProcessId(shell, &pid);
			if (!pid) return false;
			HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
			if (!proc) return false;
			HANDLE tok = nullptr;
			const BOOL got_tok = OpenProcessToken(proc, TOKEN_QUERY | TOKEN_DUPLICATE, &tok);
			CloseHandle(proc);
			if (!got_tok) return false;
			HANDLE primary = nullptr;
			const BOOL dup = DuplicateTokenEx(tok,
				TOKEN_QUERY | TOKEN_DUPLICATE | TOKEN_ASSIGN_PRIMARY |
				TOKEN_ADJUST_DEFAULT | TOKEN_ADJUST_SESSIONID,
				nullptr, SecurityImpersonation, TokenPrimary, &primary);
			CloseHandle(tok);
			if (!dup) return false;
			*out_primary = primary;
			return true;
		}

		void enable_increase_quota()
		{
			HANDLE self_tok = nullptr;
			if (!OpenProcessToken(GetCurrentProcess(),
				TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &self_tok))
				return;
			TOKEN_PRIVILEGES tp{};
			if (LookupPrivilegeValueW(nullptr, L"SeIncreaseQuotaPrivilege", &tp.Privileges[0].Luid))
			{
				tp.PrivilegeCount = 1;
				tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
				AdjustTokenPrivileges(self_tok, FALSE, &tp, 0, nullptr, nullptr);
			}
			CloseHandle(self_tok);
		}
	}

	bool InstallRtssViaWinget(const std::wstring& target_dir, std::wstring* error)
	{
		std::wstring winget_exe = L"winget.exe";
		HANDLE shell_primary = nullptr;
		if (open_shell_primary_token(&shell_primary))
		{
			PWSTR local = nullptr;
			if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, shell_primary, &local)) && local)
			{
				const std::wstring candidate = std::wstring(local) +
					L"\\Microsoft\\WindowsApps\\winget.exe";
				CoTaskMemFree(local);
				if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
					winget_exe = candidate;
			}
			CloseHandle(shell_primary);
		}
		else
		{
			wchar_t local[MAX_PATH] = {};
			if (GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH) > 0)
			{
				const std::wstring candidate = std::wstring(local) +
					L"\\Microsoft\\WindowsApps\\winget.exe";
				if (GetFileAttributesW(candidate.c_str()) != INVALID_FILE_ATTRIBUTES)
					winget_exe = candidate;
			}
		}

		std::wstring cmd = L"\"" + winget_exe +
			L"\" install --id Guru3D.RTSS --exact --source winget --silent "
			L"--accept-package-agreements --accept-source-agreements --disable-interactivity";
		if (!target_dir.empty())
			cmd += L" --location \"" + target_dir + L"\"";

		STARTUPINFOW si = {};
		si.cb = sizeof(si);
		si.dwFlags = STARTF_USESHOWWINDOW;
		si.wShowWindow = SW_HIDE;
		PROCESS_INFORMATION pi = {};
		if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
			CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
		{
			if (error)
				*error = L"Windows Package Manager (winget) could not be started to install "
					L"RivaTuner Statistics Server automatically. Install RTSS 7.3.7 and click Complete Setup.";
			return false;
		}
		CloseHandle(pi.hThread);
		const DWORD wait_rc = WaitForSingleObject(pi.hProcess, 180000);
		DWORD exit_code = 1;
		GetExitCodeProcess(pi.hProcess, &exit_code);
		CloseHandle(pi.hProcess);
		if (wait_rc != WAIT_OBJECT_0)
		{
			if (error)
				*error = L"Automatic RivaTuner Statistics Server installation timed out.";
			return false;
		}
		(void)exit_code;
		return true;
	}

	bool LaunchRtssDesktopUser(const std::wstring& rtss_exe)
	{
		if (rtss_exe.empty() || GetFileAttributesW(rtss_exe.c_str()) == INVALID_FILE_ATTRIBUTES)
			return false;
		if (RtssRunning()) return true;

		std::wstring work_dir = rtss_exe;
		const size_t slash = work_dir.find_last_of(L"\\/");
		if (slash != std::wstring::npos) work_dir.resize(slash);

		enable_increase_quota();
		HANDLE primary = nullptr;
		if (open_shell_primary_token(&primary))
		{
			wchar_t win_dir[MAX_PATH] = {};
			const UINT win_len = GetSystemWindowsDirectoryW(win_dir, MAX_PATH);
			const std::wstring explorer = (win_len > 0 && win_len < MAX_PATH)
				? (std::wstring(win_dir) + L"\\explorer.exe")
				: L"C:\\Windows\\explorer.exe";
			std::wstring cmd = L"\"" + explorer + L"\" \"" + rtss_exe + L"\"";
			STARTUPINFOW si = {};
			si.cb = sizeof(si);
			si.dwFlags = STARTF_USESHOWWINDOW;
			si.wShowWindow = SW_SHOWNORMAL;
			PROCESS_INFORMATION pi = {};
			const BOOL launched = CreateProcessWithTokenW(primary, LOGON_WITH_PROFILE,
				explorer.c_str(), cmd.data(), CREATE_NO_WINDOW, nullptr,
				work_dir.empty() ? nullptr : work_dir.c_str(), &si, &pi);
			CloseHandle(primary);
			if (launched)
			{
				CloseHandle(pi.hThread);
				CloseHandle(pi.hProcess);
				return true;
			}
		}

		std::wstring cmd = L"\"" + rtss_exe + L"\"";
		STARTUPINFOW si = {};
		si.cb = sizeof(si);
		PROCESS_INFORMATION pi = {};
		if (!CreateProcessW(rtss_exe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
			0, nullptr, work_dir.empty() ? nullptr : work_dir.c_str(), &si, &pi))
			return false;
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
		return true;
	}

	std::wstring QuietScanners()
	{
		int running = 0;
		int stopped = 0;

		SC_HANDLE manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
		if (!manager)
			return L"Could not reach the service manager; background scanners were left alone.";

		for (const wchar_t* name : kServiceNames)
		{
			SC_HANDLE service = OpenServiceW(manager, name,
				SERVICE_QUERY_STATUS | SERVICE_STOP);
			if (!service) continue;
			SERVICE_STATUS status = {};
			if (QueryServiceStatus(service, &status) &&
				status.dwCurrentState == SERVICE_RUNNING)
			{
				running++;
				if (ControlService(service, SERVICE_CONTROL_STOP, &status))
					stopped++;
			}
			CloseServiceHandle(service);
		}
		CloseServiceHandle(manager);

		if (running == 0)
			return L"No background scanners were running.";

		wchar_t line[192] = {};
		swprintf_s(line, L"Paused %d of %d background scanners during the copy. "
			L"Windows restarts them on its own schedule.", stopped, running);
		return line;
	}

	bool Session::Begin(std::wstring* error)
	{
		if (active_) return true;

		GuardContext* ctx = new GuardContext();
		ctx->armed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		ctx->release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (!ctx->armed || !ctx->release)
		{
			if (ctx->armed) CloseHandle(ctx->armed);
			if (ctx->release) CloseHandle(ctx->release);
			delete ctx;
			if (error) *error = L"Could not prepare the input lock.";
			return false;
		}

		HANDLE thread = CreateThread(nullptr, 64 * 1024, input_guard, ctx, 0, nullptr);
		if (!thread)
		{
			CloseHandle(ctx->armed);
			CloseHandle(ctx->release);
			delete ctx;
			if (error) *error = L"Could not start the input lock.";
			return false;
		}

		// If BlockInput is slow or hung inside win32k, signal release and wait
		// for the thread. Only free ctx if the thread actually exited — freeing
		// while a hung worker is still alive would cause a use-after-free when
		// it eventually wakes.
		if (WaitForSingleObject(ctx->armed, 4000) != WAIT_OBJECT_0)
		{
			SetEvent(ctx->release);
			const bool exited = WaitForSingleObject(thread, 2000) == WAIT_OBJECT_0;
			CloseHandle(thread);
			if (exited)
			{
				CloseHandle(ctx->armed);
				CloseHandle(ctx->release);
				delete ctx;
			}
			if (error) *error = L"The input lock did not engage. Close other installers and try again.";
			return false;
		}

		input_thread_ = (void*)thread;
		events_ = (void*)ctx;
		curtain_ = (void*)create_curtain();
		active_ = true;
		return true;
	}

	void Session::Restore()
	{
		if (curtain_)
		{
			DestroyWindow((HWND)curtain_);
			curtain_ = nullptr;
		}

		GuardContext* ctx = (GuardContext*)events_;
		bool thread_exited = true;
		if (active_ && ctx)
		{
			SetEvent(ctx->release);
			if (input_thread_)
				thread_exited = WaitForSingleObject((HANDLE)input_thread_, 3000) == WAIT_OBJECT_0;
		}
		if (input_thread_) CloseHandle((HANDLE)input_thread_);
		if (ctx && thread_exited)
		{
			CloseHandle(ctx->armed);
			CloseHandle(ctx->release);
			delete ctx;
		}
		input_thread_ = nullptr;
		events_ = nullptr;
		active_ = false;
	}
}
