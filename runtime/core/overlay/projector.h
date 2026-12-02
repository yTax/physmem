#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace overlay
{
	namespace projector
	{
		inline std::atomic<bool> run            { false };
		inline std::atomic<bool> alive          { false };
		inline std::atomic<int>  cur_monitor_idx{ 0     };
		inline std::thread       worker;
		inline std::mutex        worker_mu;
		inline std::string       window_class_name;
		inline std::string       cursor_class_name;
		inline bool              window_class_registered = false;
		inline bool              cursor_class_registered = false;

		constexpr DWORD TNP_FLAGS = 0x1 | 0x4 | 0x8;

		inline LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
		inline LRESULT CALLBACK cursor_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

		inline auto random_class_name(const char* prefix) -> std::string
		{
			return std::string(prefix) + globals::engine::gen_random_string(12);
		}

		inline auto ensure_classes() -> bool
		{
			if (!window_class_registered)
			{
				window_class_name = random_class_name("PX");
				WNDCLASSEXA wc{};
				wc.cbSize        = sizeof(wc);
				wc.style         = CS_HREDRAW | CS_VREDRAW;
				wc.lpfnWndProc   = wnd_proc;
				wc.hInstance     = GetModuleHandleA(nullptr);
				wc.hCursor       = LoadCursorA(nullptr, IDC_ARROW);
				wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
				wc.lpszClassName = window_class_name.c_str();
				if (!RegisterClassExA(&wc) &&
					GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
					return false;
				window_class_registered = true;
			}
			if (!cursor_class_registered)
			{
				cursor_class_name = random_class_name("CX");
				WNDCLASSEXA wc{};
				wc.cbSize        = sizeof(wc);
				wc.lpfnWndProc   = cursor_wnd_proc;
				wc.hInstance     = GetModuleHandleA(nullptr);
				wc.hbrBackground = nullptr;
				wc.lpszClassName = cursor_class_name.c_str();
				if (!RegisterClassExA(&wc) &&
					GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
					return false;
				cursor_class_registered = true;
			}
			return true;
		}

		inline auto release_classes() -> void
		{
			if (cursor_class_registered)
			{
				UnregisterClassA(cursor_class_name.c_str(), GetModuleHandleA(nullptr));
				cursor_class_registered = false;
			}
			if (window_class_registered)
			{
				UnregisterClassA(window_class_name.c_str(), GetModuleHandleA(nullptr));
				window_class_registered = false;
			}
			window_class_name.clear();
			cursor_class_name.clear();
		}

		inline LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
		{

			if (msg == WM_ERASEBKGND) return 1;
			return DefWindowProcA(hwnd, msg, wp, lp);
		}

		constexpr UINT CURSOR_W = 32;
		constexpr UINT CURSOR_H = 32;

		constexpr COLORREF CURSOR_TRANSPARENT_KEY = RGB(255, 0, 255);

		inline auto fit_rect(int srcW, int srcH, int dstW, int dstH) -> RECT
		{
			if (srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0)
				return RECT{ 0, 0, dstW, dstH };
			float sa = (float)srcW / (float)srcH;
			float da = (float)dstW / (float)dstH;
			RECT r{};
			if (sa > da)
			{
				int h = (int)(dstW / sa);
				r.left = 0; r.right = dstW;
				r.top  = (dstH - h) / 2; r.bottom = r.top + h;
			}
			else
			{
				int w = (int)(dstH * sa);
				r.top = 0; r.bottom = dstH;
				r.left = (dstW - w) / 2; r.right = r.left + w;
			}
			return r;
		}

		inline LRESULT CALLBACK cursor_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
		{
			return DefWindowProcA(hwnd, msg, wp, lp);
		}

		inline auto render_cursor_layered(HWND cursor_wnd, int x, int y) -> void
		{
			static HDC      cached_memDC  = nullptr;
			static HBITMAP  cached_hbm    = nullptr;
			static HGDIOBJ  cached_oldBmp = nullptr;
			static void*    cached_pixels = nullptr;
			static HCURSOR  last_cur      = nullptr;
			static int      last_x        = INT_MIN;
			static int      last_y        = INT_MIN;

			if (!cached_memDC)
			{
				HDC screenDC = GetDC(nullptr);
				if (!screenDC) return;
				cached_memDC = CreateCompatibleDC(screenDC);
				ReleaseDC(nullptr, screenDC);
				if (!cached_memDC) return;

				BITMAPINFO bi{};
				bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
				bi.bmiHeader.biWidth       = CURSOR_W;
				bi.bmiHeader.biHeight      = CURSOR_H;
				bi.bmiHeader.biPlanes      = 1;
				bi.bmiHeader.biBitCount    = 32;
				bi.bmiHeader.biCompression = BI_RGB;

				cached_hbm = CreateDIBSection(cached_memDC, &bi, DIB_RGB_COLORS, &cached_pixels, nullptr, 0);
				if (!cached_hbm) { DeleteDC(cached_memDC); cached_memDC = nullptr; return; }
				cached_oldBmp = SelectObject(cached_memDC, cached_hbm);
			}

			CURSORINFO ci{};
			ci.cbSize = sizeof(ci);
			HCURSOR hCur = (GetCursorInfo(&ci) && ci.hCursor)
				? ci.hCursor
				: LoadCursorA(nullptr, IDC_ARROW);

			if (hCur != last_cur)
			{
				std::memset(cached_pixels, 0, CURSOR_W * CURSOR_H * 4);
				if (hCur)
				{
					DrawIconEx(cached_memDC, 0, 0, hCur, CURSOR_W, CURSOR_H, 0, nullptr, DI_NORMAL);
					uint8_t* p = (uint8_t*)cached_pixels;
					for (size_t i = 0; i < CURSOR_W * CURSOR_H; ++i)
					{
						uint8_t b = p[i*4 + 0], g = p[i*4 + 1], r = p[i*4 + 2], a = p[i*4 + 3];
						if (a == 0 && (b | g | r))
							p[i*4 + 3] = 255;
					}
				}
				last_cur = hCur;
			}

			if (x == last_x && y == last_y) return;
			last_x = x; last_y = y;

			POINT pt_dst { x, y };
			POINT pt_src { 0, 0 };
			SIZE  sz     { (LONG)CURSOR_W, (LONG)CURSOR_H };
			BLENDFUNCTION bf{};
			bf.BlendOp             = AC_SRC_OVER;
			bf.SourceConstantAlpha = 255;
			bf.AlphaFormat         = AC_SRC_ALPHA;

			UpdateLayeredWindow(cursor_wnd, nullptr, &pt_dst, &sz,
				cached_memDC, &pt_src, 0, &bf, ULW_ALPHA);
		}

		inline auto create_cursor_window() -> HWND
		{
			if (!cursor_class_registered || cursor_class_name.empty())
				return nullptr;
			HWND w = CreateWindowExA(
				WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST
				| WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
				cursor_class_name.c_str(), "", WS_POPUP,
				0, 0, CURSOR_W, CURSOR_H,
				nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
			return w;
		}

		inline auto map_cursor(HWND src, HWND wnd, int& out_x, int& out_y) -> bool
		{
			POINT cp{};
			if (!GetCursorPos(&cp)) return false;
			RECT sr{}, cr{};
			if (!GetWindowRect(src, &sr)) return false;
			if (!GetWindowRect(wnd, &cr)) return false;

			int sw = sr.right - sr.left, sh = sr.bottom - sr.top;
			int dw = cr.right - cr.left, dh = cr.bottom - cr.top;
			if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return false;
			if (cp.x < sr.left || cp.x > sr.right
			 || cp.y < sr.top  || cp.y > sr.bottom) return false;

			RECT fit = fit_rect(sw, sh, dw, dh);
			float rx = (cp.x - sr.left) / (float)sw;
			float ry = (cp.y - sr.top)  / (float)sh;

			out_x = cr.left + fit.left + (int)(rx * (fit.right  - fit.left));
			out_y = cr.top  + fit.top  + (int)(ry * (fit.bottom - fit.top));
			return true;
		}

		inline auto loop(int initial_monitor_idx) -> void
		{
			alive.store(true, std::memory_order_release);

			HWND src = FindWindowA(GAME_WINDOW_CLASS, nullptr);
			if (!src) src = globals::def::game_window;
			if (!src)
			{
				alive.store(false);
				run.store(false);
				return;
			}

			auto mon = overlay::monitors::target_rect(initial_monitor_idx);
			int cur_mi = initial_monitor_idx;

			HWND wnd = CreateWindowExA(
				WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
				window_class_name.c_str(), "", WS_POPUP,
				(int)mon.x, (int)mon.y, (int)mon.w, (int)mon.h,
				nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
			if (!wnd)
			{
				alive.store(false);
				run.store(false);
				return;
			}

			ShowWindow(wnd, SW_SHOWNA);
			SetWindowPos(wnd, HWND_TOPMOST,
				(int)mon.x, (int)mon.y, (int)mon.w, (int)mon.h,
				SWP_NOACTIVATE | SWP_SHOWWINDOW);

			HTHUMBNAIL thumb = nullptr;
			HRESULT hr = DwmRegisterThumbnail(wnd, src, &thumb);
			if (FAILED(hr) || !thumb)
			{
				DestroyWindow(wnd);
				alive.store(false);
				run.store(false);
				return;
			}

			HWND cursor_wnd = nullptr;

			auto refit = [&]() {
				RECT sr{}, cr{};
				if (!GetWindowRect(src, &sr)) return;
				if (!GetClientRect(wnd, &cr)) return;
				int sw = sr.right - sr.left, sh = sr.bottom - sr.top;
				int cw = cr.right - cr.left, ch = cr.bottom - cr.top;
				DWM_THUMBNAIL_PROPERTIES p{};
				p.dwFlags               = TNP_FLAGS;
				p.opacity               = 255;
				p.fVisible              = TRUE;
				p.fSourceClientAreaOnly = FALSE;
				p.rcDestination         = fit_rect(sw, sh, cw, ch);
				DwmUpdateThumbnailProperties(thumb, &p);
			};
			refit();

			int last_sw = 0, last_sh = 0;
			MSG msg{};
			while (run.load(std::memory_order_acquire))
			{

				while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE))
				{
					TranslateMessage(&msg);
					DispatchMessageA(&msg);
				}

				int wanted = cur_monitor_idx.load(std::memory_order_relaxed);
				if (wanted != cur_mi)
				{
					auto nm = overlay::monitors::target_rect(wanted);
					SetWindowPos(wnd, HWND_TOPMOST, (int)nm.x, (int)nm.y, (int)nm.w, (int)nm.h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
					cur_mi = wanted;
					refit();
				}

				RECT sr{};
				if (GetWindowRect(src, &sr))
				{
					int sw = sr.right - sr.left, sh = sr.bottom - sr.top;
					if (sw != last_sw || sh != last_sh)
					{
						last_sw = sw; last_sh = sh;
						refit();
					}
				}

				bool cursor_pref = settings::misc::projector_cursor();
				if (cursor_pref && !cursor_wnd)
				{
					cursor_wnd = create_cursor_window();
				}
				else if (!cursor_pref && cursor_wnd)
				{
					DestroyWindow(cursor_wnd);
					cursor_wnd = nullptr;
				}

				if (cursor_wnd)
				{

					CURSORINFO ci{};
					ci.cbSize = sizeof(ci);
					bool shown = GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) != 0;

					int cx = 0, cy = 0;
					bool mapped = shown && map_cursor(src, wnd, cx, cy);

					if (mapped)
					{

						if (!IsWindowVisible(cursor_wnd))
							ShowWindow(cursor_wnd, SW_SHOWNA);
						render_cursor_layered(cursor_wnd, cx, cy);
					}
					else if (IsWindowVisible(cursor_wnd))
					{
						ShowWindow(cursor_wnd, SW_HIDE);
					}
				}

				Sleep(16);
			}

			if (cursor_wnd) { DestroyWindow(cursor_wnd); cursor_wnd = nullptr; }
			DwmUnregisterThumbnail(thumb);
			DestroyWindow(wnd);
			alive.store(false, std::memory_order_release);
		}

		inline auto start(int monitor_idx) -> void
		{
			std::lock_guard<std::mutex> lock(worker_mu);
			if (run.load(std::memory_order_acquire)) return;
			if (worker.joinable())
				worker.join();
			if (!ensure_classes())
				return;
			cur_monitor_idx.store(monitor_idx, std::memory_order_relaxed);
			run.store(true, std::memory_order_release);
			worker = std::thread(loop, monitor_idx);
		}

		inline auto stop() -> void
		{
			run.store(false, std::memory_order_release);
			std::lock_guard<std::mutex> lock(worker_mu);
			if (worker.joinable() &&
				worker.get_id() != std::this_thread::get_id())
				worker.join();
			release_classes();
		}

		inline auto sync() -> void
		{
			const bool want = settings::misc::projector_enabled();
			if (want)
			{
				int sel = settings::misc::projector_monitor();
				if (!run.load(std::memory_order_acquire))
				{

					if (!alive.load(std::memory_order_acquire))
						start(sel);
				}
				else
				{
					cur_monitor_idx.store(sel, std::memory_order_relaxed);
				}
			}
			else if (run.load(std::memory_order_acquire))
			{
				stop();
			}
		}
	}
}
