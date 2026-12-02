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
#include <tlhelp32.h>
#include <winsvc.h>

#include <cwchar>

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
