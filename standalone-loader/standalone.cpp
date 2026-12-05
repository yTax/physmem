#include <windows.h>

#include <atomic>
#include <cstring>
#include <mutex>
#include <string>

#include <ytxw/config.h>
#include <ytxw/crypto.h>

#include "loader_flow.h"

namespace
{
	constexpr UINT WM_SET_STATUS = WM_APP + 1;
	constexpr UINT WM_SET_ACTIVATION = WM_APP + 2;
	constexpr int kOpenButtonId = 1001;

	std::atomic<bool> g_cancel{ false };
	std::atomic<bool> g_stop_requested{ false };
	std::mutex g_delivery_mu;
	HANDLE g_worker = nullptr;
	HANDLE g_stop_event = nullptr;
	HWND g_window = nullptr;
	HWND g_status = nullptr;
	HWND g_code_edit = nullptr;
	HWND g_open_button = nullptr;
	HFONT g_code_font = nullptr;
	host::Delivery g_delivery{};
	std::string g_activation_url;

	struct ActivationNotice
	{
		std::string code;
		std::string url;

		~ActivationNotice()
		{
			if (!code.empty()) ytxw::crypto::SecureWipe(code.data(), code.size());
			if (!url.empty()) ytxw::crypto::SecureWipe(url.data(), url.size());
		}
	};

	void post_status(const std::string& text)
	{
		HWND owner = g_window;
		if (!owner) return;
		auto* copy = new std::string(text);
		if (!PostMessageA(owner, WM_SET_STATUS, 0, (LPARAM)copy))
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
		return host::SafeHttpsUrl(url);
	}

	void open_browser(const std::string& url)
	{
		(void)host::OpenApprovalUrl(url);
	}

	// Parses the device-code notice ("Open <url>\nCode: <code>") and hands the
	// window a notice for the UI thread. Never touches an HWND from this thread.
	void notify(const std::string& text)
	{
		const std::string marker = "Code: ";
		size_t code_pos = text.find(marker);
		if (code_pos == std::string::npos)
		{
			post_status(text);
			return;
		}

		ActivationNotice* notice = new ActivationNotice();
		size_t start = code_pos + marker.size();
		size_t end = text.find('\n', start);
		notice->code = text.substr(start,
			end == std::string::npos ? std::string::npos : end - start);
		while (!notice->code.empty() &&
			(notice->code.back() == ' ' || notice->code.back() == '\r'))
			notice->code.pop_back();

		const std::string open_marker = "Open ";
		if (text.rfind(open_marker, 0) == 0)
		{
			size_t url_end = text.find('\n', open_marker.size());
			std::string candidate = text.substr(open_marker.size(),
				url_end == std::string::npos ? std::string::npos
				                             : url_end - open_marker.size());
			while (!candidate.empty() &&
				(candidate.back() == ' ' || candidate.back() == '\r'))
				candidate.pop_back();
			if (safe_https_url(candidate)) notice->url = candidate;
		}

		copy_to_clipboard(notice->code);
		if (!notice->url.empty()) open_browser(notice->url);

		HWND owner = g_window;
		if (!owner || !PostMessageA(owner, WM_SET_ACTIVATION, 0, (LPARAM)notice))
			delete notice;
	}

	DWORD WINAPI worker(LPVOID)
	{
		host::Delivery delivery;
		std::string error;
		if (!host::RunDelivery(ytxw::YTXW_HOST_STANDALONE_PROCESS, &g_cancel,
			&notify, &delivery, &error))
		{
			post_status("Loader failed: " + error);
			host::JoinSessionSnapshots(900);
			return 0;
		}
		{
			std::lock_guard<std::mutex> lock(g_delivery_mu);
			g_delivery = delivery;
		}
		post_status("Runtime active. F10 to panic, close to exit.");
		WaitForSingleObject(g_stop_event, INFINITE);
		{
			std::lock_guard<std::mutex> lock(g_delivery_mu);
			host::StopDelivery(&g_delivery);
		}
		return 0;
	}

	// Runs on the UI thread only. The worker owns its delivery teardown; the
	// fallback below runs only when the worker failed to exit in time.
	void request_stop()
	{
		if (g_stop_requested.exchange(true)) return;
		g_cancel.store(true, std::memory_order_release);
		if (g_stop_event) SetEvent(g_stop_event);
		if (g_worker)
		{
			const DWORD wait = WaitForSingleObject(g_worker, 3000);
			CloseHandle(g_worker);
			g_worker = nullptr;
			if (wait != WAIT_OBJECT_0)
			{
				std::lock_guard<std::mutex> lock(g_delivery_mu);
				host::StopDelivery(&g_delivery, 900);
			}
		}
	}

	void show_activation(const ActivationNotice& notice)
	{
		SetWindowTextA(g_code_edit, notice.code.c_str());
		EnableWindow(g_open_button, notice.url.empty() ? FALSE : TRUE);
		if (!notice.url.empty())
		{
			g_activation_url = notice.url;
			SetForegroundWindow(g_open_button);
		}
		post_status(notice.url.empty()
			? "Approve the sign-in code above to continue."
			: "Approve the sign-in code in the page that just opened.");
	}

	LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
	{
		switch (msg)
		{
		case WM_CREATE:
			g_status = CreateWindowExA(0, "STATIC", "Initializing...",
				WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
				16, 16, 440, 60, hwnd, nullptr, GetModuleHandleA(nullptr), nullptr);
			g_code_edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
				WS_CHILD | WS_VISIBLE | ES_READONLY | ES_CENTER | ES_AUTOHSCROLL,
				16, 84, 440, 34, hwnd, nullptr, GetModuleHandleA(nullptr), nullptr);
			g_open_button = CreateWindowExA(0, "BUTTON", "Open approval page",
				WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_DISABLED,
				16, 128, 180, 30, hwnd, (HMENU)(INT_PTR)kOpenButtonId,
				GetModuleHandleA(nullptr), nullptr);
			g_code_font = CreateFontA(-22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
				DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
				CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
			if (g_code_font)
				SendMessageA(g_code_edit, WM_SETFONT, (WPARAM)g_code_font, TRUE);
			return 0;
		case WM_SET_STATUS:
		{
			auto* text = (std::string*)lp;
			if (text)
			{
				SetWindowTextA(g_status, text->c_str());
				// A successful start spends the device code: clear it and the
				// approval URL instead of leaving them on screen.
				if (text->rfind("Runtime active", 0) == 0)
				{
					SetWindowTextA(g_code_edit, "");
					EnableWindow(g_open_button, FALSE);
					if (!g_activation_url.empty())
					{
						ytxw::crypto::SecureWipe(g_activation_url.data(),
							g_activation_url.size());
						g_activation_url.clear();
					}
				}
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
		case WM_COMMAND:
			if (LOWORD(wp) == kOpenButtonId)
				open_browser(g_activation_url);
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
			g_window = nullptr;
			if (!g_activation_url.empty())
			{
				ytxw::crypto::SecureWipe(g_activation_url.data(), g_activation_url.size());
				g_activation_url.clear();
			}
			if (g_code_font)
			{
				DeleteObject(g_code_font);
				g_code_font = nullptr;
			}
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
		CW_USEDEFAULT, CW_USEDEFAULT, 500, 230,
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
