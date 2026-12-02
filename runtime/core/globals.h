#pragma once

#define GAME_WINDOW_CLASS				xor_a("grcWindow")

namespace runtime
{
	inline HANDLE g_stop_event = nullptr;
	inline std::atomic<bool> g_stop_requested{ false };

	inline auto init_stop() -> HANDLE
	{
		if (!g_stop_event)
			g_stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		return g_stop_event;
	}

	inline auto stop_event_handle() -> HANDLE
	{
		return g_stop_event ? g_stop_event : init_stop();
	}

	inline auto should_stop() -> bool
	{
		if (g_stop_requested.load(std::memory_order_acquire)) return true;
		HANDLE h = g_stop_event;
		return h && WaitForSingleObject(h, 0) == WAIT_OBJECT_0;
	}

	inline auto request_stop() -> void
	{
		g_stop_requested.store(true, std::memory_order_release);
		if (HANDLE h = stop_event_handle()) SetEvent(h);
	}

	inline auto wait_stop(DWORD ms) -> DWORD
	{
		return WaitForSingleObject(stop_event_handle(), ms);
	}

	inline auto reset_stop() -> void
	{
		g_stop_requested.store(false, std::memory_order_release);
		if (HANDLE h = init_stop()) ResetEvent(h);
	}
}

namespace globals
{
	namespace def
	{
		HWND game_window;
		HWND overlay_window;

		DWORD pid;

		inline std::atomic<HWND> foreground_window { nullptr };


		inline auto is_game_foreground() -> bool
		{
			return foreground_window.load(std::memory_order_relaxed) == game_window;
		}
	}

	namespace engine
	{
		auto gen_random_string(const int length) -> std::string
		{
			std::string str(xor_a("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"));

			std::random_device rd;
			std::mt19937 generator(rd());

			std::shuffle(str.begin(), str.end(), generator);

			return str.substr(0, length);
		}

		auto initialize(char* argv[]) -> void
		{
			(void)argv;
			// Never mutate the host process priority class. Worker threads ask
			// for THREAD_PRIORITY_ABOVE_NORMAL individually.
		}

		auto get_key_c(int code) -> char*
		{
			switch (code)
			{
			case 0x30: return (char*)"0"; case 0x31: return (char*)"1"; case 0x32: return (char*)"2";
			case 0x33: return (char*)"3"; case 0x34: return (char*)"4"; case 0x35: return (char*)"5";
			case 0x36: return (char*)"6"; case 0x37: return (char*)"7"; case 0x38: return (char*)"8";
			case 0x39: return (char*)"9"; case 0x41: return (char*)"a"; case 0x42: return (char*)"b";
			case 0x43: return (char*)"c"; case 0x44: return (char*)"d"; case 0x45: return (char*)"e";
			case 0x46: return (char*)"f"; case 0x47: return (char*)"g"; case 0x48: return (char*)"h";
			case 0x49: return (char*)"i"; case 0x4A: return (char*)"j"; case 0x4B: return (char*)"k";
			case 0x4C: return (char*)"l"; case 0x4D: return (char*)"m"; case 0x4E: return (char*)"n";
			case 0x4F: return (char*)"o"; case 0x50: return (char*)"p"; case 0x51: return (char*)"q";
			case 0x52: return (char*)"r"; case 0x53: return (char*)"s"; case 0x54: return (char*)"t";
			case 0x55: return (char*)"u"; case 0x56: return (char*)"v"; case 0x57: return (char*)"w";
			case 0x58: return (char*)"x"; case 0x59: return (char*)"y"; case 0x5A: return (char*)"z";
			case VK_SPACE: return (char*)" "; case VK_OEM_PERIOD: return (char*)".";
			case VK_OEM_MINUS: return (char*)"-"; case VK_OEM_COMMA: return (char*)",";
			default: return nullptr;
			}
		}

		auto get_process_id() -> DWORD
		{
			DWORD pid_with_highest_thread_count = 0;
			DWORD highest_thread_count = 0;

			HANDLE hSnap = import::call::create_toolhelp32_snapshot(TH32CS_SNAPPROCESS, NULL);
			if (hSnap == INVALID_HANDLE_VALUE)
				return 0;

			PROCESSENTRY32W pe{};
			pe.dwSize = sizeof(pe);

			if (import::call::process32_first_w(hSnap, &pe))
			{
				do
				{
					wchar_t wc[MAX_PATH] = {};
					wcsncpy_s(wc, pe.szExeFile, _TRUNCATE);
					_wcslwr_s(wc, wcslen(wc) + 1);

					// The launcher and its CEF browser share the prefix but are
					// never the render process; only the GTA child qualifies.
					if (wcscmp(wc, xor_w(L"fivem.exe")) != 0 &&
						!wcsstr(wc, xor_w(L"chromebrowser")) &&
						(wcsstr(wc, xor_w(L"gtaprocess.exe")) ||
						 wcsstr(wc, xor_w(L"gameprocess.exe"))))
					{
						if (pe.cntThreads > highest_thread_count)
						{
							highest_thread_count = pe.cntThreads;
							pid_with_highest_thread_count = pe.th32ProcessID;
						}
					}
				} while (import::call::process32_next_w(hSnap, &pe));
			}

			import::call::close_handle(hSnap);
			return pid_with_highest_thread_count;
		}

#ifdef CLIENT_DEV_LOCAL
		auto get_process_name(DWORD pid) -> std::wstring
		{
			if (!pid) return std::wstring();

			HANDLE hSnap = import::call::create_toolhelp32_snapshot(TH32CS_SNAPPROCESS, NULL);
			if (hSnap == INVALID_HANDLE_VALUE)
				return std::wstring();

			PROCESSENTRY32W pe{};
			pe.dwSize = sizeof(pe);

			std::wstring name;
			if (import::call::process32_first_w(hSnap, &pe))
			{
				do
				{
					if (pe.th32ProcessID == pid)
					{
						name.assign(pe.szExeFile);
						break;
					}
				} while (import::call::process32_next_w(hSnap, &pe));
			}

			import::call::close_handle(hSnap);
			return name;
		}
#endif
	}
}
