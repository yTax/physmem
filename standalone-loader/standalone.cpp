#include <windows.h>

#include <atomic>
#include <string>

#include <ytxw/config.h>

#include "loader_flow.h"

namespace
{
	std::atomic<bool> g_cancel{ false };
	HANDLE g_worker = nullptr;
	HANDLE g_stop_event = nullptr;
	HWND g_window = nullptr;
	HWND g_status = nullptr;
	host::Delivery g_delivery{};
	std::string g_error;

	void set_status(const std::string& text)
	{
		if (g_status) SetWindowTextA(g_status, text.c_str());
	}

	void notify(const std::string& text)
	{
		set_status(text);
	}

	DWORD WINAPI worker(LPVOID)
	{
		host::Delivery delivery;
		std::string error;
		if (!host::RunDelivery(ytxw::YTXW_HOST_STANDALONE_PROCESS, &g_cancel, &notify, &delivery, &error))
		{
			g_error = error;
			set_status("Loader failed: " + error);
			return 0;
		}
		g_delivery = delivery;
		set_status("Runtime active. F10 to panic, close to exit.");
		WaitForSingleObject(g_stop_event, INFINITE);
		host::StopDelivery(&g_delivery);
		return 0;
	}

	void request_stop()
	{
		g_cancel.store(true, std::memory_order_release);
		if (g_stop_event) SetEvent(g_stop_event);
		if (g_worker)
		{
			WaitForSingleObject(g_worker, 900);
			CloseHandle(g_worker);
			g_worker = nullptr;
		}
		host::StopDelivery(&g_delivery);
	}

	LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		switch (msg)
		{
		case WM_CREATE:
			g_status = CreateWindowExA(0, "STATIC", "Initializing...",
				WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
				16, 16, 420, 150, hwnd, nullptr, GetModuleHandleA(nullptr), nullptr);
			return 0;
		case WM_HOTKEY:
			if (wp == 2)
			{
				request_stop();
				PostMessageA(hwnd, WM_CLOSE, 0, 0);
			}
			return 0;
		case WM_CLOSE:
			request_stop();
			DestroyWindow(hwnd);
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcA(hwnd, msg, wp, lp);
	}
}

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int)
{
	g_stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);

	WNDCLASSEXA wc = {};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = wnd_proc;
	wc.hInstance = instance;
	wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wc.lpszClassName = "LoaderWindow";
	RegisterClassExA(&wc);

	g_window = CreateWindowExA(WS_EX_TOPMOST, "LoaderWindow", "Loader",
		WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
		CW_USEDEFAULT, CW_USEDEFAULT, 480, 220,
		nullptr, nullptr, instance, nullptr);
	if (!g_window) return 0;

	RegisterHotKey(g_window, 2, MOD_CONTROL | MOD_ALT, VK_F10);
	ShowWindow(g_window, SW_SHOWNORMAL);
	UpdateWindow(g_window);

	g_worker = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);

	MSG msg;
	while (GetMessageA(&msg, nullptr, 0, 0) > 0)
	{
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}

	request_stop();
	if (g_stop_event) CloseHandle(g_stop_event);
	return 0;
}
