// Quiet window around the privileged plugin copy: the background scanners that
// hold handles on new binaries, a paired keyboard/mouse hold so a stray click
// cannot interrupt a write into Program Files, and a display blank for the copy.
//
// Deliberately narrow and fully reversible. No service start type is touched and
// no security product is disabled, so the scanners return on their own schedule
// and a reboot is never required. The panel is woken before input is released,
// and a detached child wakes it too if this process dies mid-copy.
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

		DWORD WINAPI input_guard(LPVOID param)
		{
			HANDLE* pair = (HANDLE*)param; // [0] armed, [1] release
			const BOOL blocked = BlockInput(TRUE);
			SetEvent(pair[0]); // armed, or failed; the caller reads which
			if (blocked)
			{
				// Separate manual-reset event: the armed signal above is already
				// set, so waiting on it would return at once and drop the block.
				WaitForSingleObject(pair[1], INFINITE);
				Sleep(60);
				BlockInput(FALSE);
			}
			return 0;
		}

		// SC_MONITORPOWER: 2 = off, -1 = on. Broadcast, because a single window
		// can be owned by a fullscreen app that ignores it.
		void monitor_power(LPARAM state)
		{
			SendMessageTimeoutW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER,
				state, SMTO_ABORTIFHUNG | SMTO_BLOCK, 4000, nullptr);
		}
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

		// Two events, heap-owned so the guard thread can outlive this frame:
		// "armed" tells the caller BlockInput returned, "release" holds the guard
		// until Restore. Sharing one manual-reset event would let the guard fall
		// straight through and unblock immediately.
		HANDLE* pair = new HANDLE[2]();
		pair[0] = CreateEventW(nullptr, TRUE, FALSE, nullptr); // armed
		pair[1] = CreateEventW(nullptr, TRUE, FALSE, nullptr); // release
		if (!pair[0] || !pair[1])
		{
			if (pair[0]) CloseHandle(pair[0]);
			if (pair[1]) CloseHandle(pair[1]);
			delete[] pair;
			if (error) *error = L"Could not prepare the input lock.";
			return false;
		}
		HANDLE thread = CreateThread(nullptr, 64 * 1024, input_guard, pair, 0, nullptr);
		if (!thread)
		{
			CloseHandle(pair[0]);
			CloseHandle(pair[1]);
			delete[] pair;
			if (error) *error = L"Could not start the input lock.";
			return false;
		}
		// If BlockInput is slow or already held elsewhere, release immediately so
		// no exit path leaves input stuck.
		if (WaitForSingleObject(pair[0], 4000) != WAIT_OBJECT_0)
		{
			SetEvent(pair[1]);
			WaitForSingleObject(thread, 2000);
			CloseHandle(thread);
			CloseHandle(pair[0]);
			CloseHandle(pair[1]);
			delete[] pair;
			if (error) *error = L"The input lock did not engage. Close other installers and try again.";
			return false;
		}
		input_thread_ = (void*)thread;
		events_ = (void*)pair;
		active_ = true;

		// Only after the input lock is confirmed. If BlockInput failed above we
		// bail out before touching the display, so there is nothing to wake.
		monitor_power(2);
		display_off_ = true;
		return true;
	}

	void Session::Restore()
	{
		// Wake first: this is the one call that must not be skipped, and it must
		// land before input returns so the customer sees a lit screen the moment
		// the mouse works again.
		if (display_off_)
		{
			monitor_power((LPARAM)-1);
			display_off_ = false;
		}
		HANDLE* pair = (HANDLE*)events_;
		if (active_ && pair)
		{
			SetEvent(pair[1]);
			if (input_thread_)
				WaitForSingleObject((HANDLE)input_thread_, 3000);
		}
		if (input_thread_) CloseHandle((HANDLE)input_thread_);
		if (pair)
		{
			CloseHandle(pair[0]);
			CloseHandle(pair[1]);
			delete[] pair;
		}
		input_thread_ = nullptr;
		events_ = nullptr;
		active_ = false;
	}

	bool SpawnDisplayGuard()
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

	int RunDisplayGuard(unsigned long parent_pid)
	{
		HANDLE parent = OpenProcess(SYNCHRONIZE, FALSE, parent_pid);
		if (parent)
		{
			WaitForSingleObject(parent, INFINITE);
			CloseHandle(parent);
		}
		// This process only exists because the installer may end without running
		// Restore(). One wake-up is a no-op when the panel was never blanked.
		monitor_power((LPARAM)-1);
		return 0;
	}
}
