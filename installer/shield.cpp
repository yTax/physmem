// Quiet window around the privileged plugin copy: the background scanners that
// hold handles on new binaries, a paired keyboard/mouse hold so a stray click
// cannot interrupt a write into Program Files, and a display blank for the copy.
//
// Deliberately narrow and fully reversible. No service start type is touched and
// no security product is disabled, so the scanners return on their own schedule
// and a reboot is never required. A scoped watchdog child restores the panel on
// an unexpected exit or timeout and exits quietly as soon as Restore() runs.
#include "shield.h"

#include <windows.h>
#include <tlhelp32.h>
#include <winsvc.h>

#include <cwchar>

namespace shield
{
	namespace
	{
		constexpr wchar_t kGuardArg[] = L"--display-guard";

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

		std::wstring guard_done_event_name(DWORD pid)
		{
			wchar_t buf[64] = {};
			swprintf_s(buf, L"Local\\UtilitySetupDone_%lu", (unsigned long)pid);
			return buf;
		}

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

		bool query_monitor_on()
		{
			HANDLE device = CreateFileW(L"\\\\.\\LCD", GENERIC_READ,
				FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
			if (device == INVALID_HANDLE_VALUE) return true;
			BOOL on = TRUE;
			const bool ok = GetDevicePowerState(device, &on) != FALSE;
			CloseHandle(device);
			return ok ? on != FALSE : true;
		}

		// SC_MONITORPOWER: 2 = off, -1 = on. Broadcast, because a single window
		// can be owned by a fullscreen app that ignores it.
		void monitor_power(LPARAM state)
		{
			DWORD_PTR result = 0;
			SendMessageTimeoutW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER,
				state, SMTO_ABORTIFHUNG | SMTO_BLOCK, 2000, &result);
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

		bool spawn_guard_child()
		{
			wchar_t self[MAX_PATH] = {};
			if (GetModuleFileNameW(nullptr, self, MAX_PATH) == 0) return false;

			wchar_t command[MAX_PATH + 64] = {};
			swprintf_s(command, L"\"%s\" %s %lu", self, kGuardArg,
				(unsigned long)GetCurrentProcessId());

			STARTUPINFOW startup = {};
			startup.cb = sizeof(startup);
			startup.dwFlags = STARTF_USESHOWWINDOW;
			startup.wShowWindow = SW_HIDE;
			PROCESS_INFORMATION process = {};
			if (!CreateProcessW(nullptr, command, nullptr, nullptr, FALSE,
				CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
				return false;
			CloseHandle(process.hThread);
			CloseHandle(process.hProcess);
			return true;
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

		// Create the scoped done event before spawning the child so the child
		// can open it immediately and exit cleanly when Restore() signals it.
		const std::wstring done_name = guard_done_event_name(GetCurrentProcessId());
		HANDLE done_ev = CreateEventW(nullptr, TRUE, FALSE, done_name.c_str());
		if (done_ev)
		{
			ResetEvent(done_ev);
			spawn_guard_child();
			guard_done_ = (void*)done_ev;
		}

		GuardContext* ctx = new GuardContext();
		ctx->armed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		ctx->release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (!ctx->armed || !ctx->release)
		{
			if (ctx->armed) CloseHandle(ctx->armed);
			if (ctx->release) CloseHandle(ctx->release);
			delete ctx;
			if (guard_done_)
			{
				SetEvent((HANDLE)guard_done_);
				CloseHandle((HANDLE)guard_done_);
				guard_done_ = nullptr;
			}
			if (error) *error = L"Could not prepare the input lock.";
			return false;
		}

		HANDLE thread = CreateThread(nullptr, 64 * 1024, input_guard, ctx, 0, nullptr);
		if (!thread)
		{
			CloseHandle(ctx->armed);
			CloseHandle(ctx->release);
			delete ctx;
			if (guard_done_)
			{
				SetEvent((HANDLE)guard_done_);
				CloseHandle((HANDLE)guard_done_);
				guard_done_ = nullptr;
			}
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
			if (guard_done_)
			{
				SetEvent((HANDLE)guard_done_);
				CloseHandle((HANDLE)guard_done_);
				guard_done_ = nullptr;
			}
			if (error) *error = L"The input lock did not engage. Close other installers and try again.";
			return false;
		}

		input_thread_ = (void*)thread;
		events_ = (void*)ctx;
		active_ = true;

		// Only blank when the panel is currently lit and input lock succeeded.
		display_was_on_ = query_monitor_on();
		if (display_was_on_ && InterlockedCompareExchange(&ctx->blocked, 0, 0) != 0)
		{
			monitor_power(2);
			display_off_ = true;
		}
		return true;
	}

	void Session::Restore()
	{
		// Wake the display first so the screen is lit the moment input returns.
		if (display_off_)
		{
			if (display_was_on_)
				monitor_power((LPARAM)-1);
			display_off_ = false;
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

		// Tell the watchdog child that normal restore finished so it exits
		// right away instead of outliving the copy phase.
		if (guard_done_)
		{
			SetEvent((HANDLE)guard_done_);
			CloseHandle((HANDLE)guard_done_);
			guard_done_ = nullptr;
		}
	}

	int RunDisplayGuard(unsigned long parent_pid)
	{
		const std::wstring done_name = guard_done_event_name((DWORD)parent_pid);
		HANDLE done_ev = OpenEventW(SYNCHRONIZE, FALSE, done_name.c_str());
		HANDLE parent = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)parent_pid);

		HANDLE handles[2] = {};
		DWORD count = 0;
		DWORD done_index = 0xFFFFFFFFu;
		if (done_ev)
		{
			done_index = count;
			handles[count++] = done_ev;
		}
		if (parent)
		{
			handles[count++] = parent;
		}

		bool clean_done = false;
		if (count > 0)
		{
			// 30-second ceiling: if the copy phase hangs without exiting or
			// signalling done, wake the display anyway.
			const DWORD wait = WaitForMultipleObjects(count, handles, FALSE, 30000);
			if (done_index != 0xFFFFFFFFu && wait == WAIT_OBJECT_0 + done_index)
				clean_done = true;
		}

		if (!clean_done)
			monitor_power((LPARAM)-1);

		if (done_ev) CloseHandle(done_ev);
		if (parent) CloseHandle(parent);
		return 0;
	}
}
