#pragma once

#include <core/overlay/menu/menu.h>
#include <core/overlay/menu_v2/menu_v2.h>
#include <core/overlay/menu/data/fonts.h>
#include <core/overlay/menu/data/custom_font_data.h>
#include <core/overlay/menu/data/game_icons.h>
#include <core/overlay/menu/data/material_icons_data.h>
#include <core/overlay/menu/data/fa_solid_data.h>
#include <core/overlay/menu/sections/fonts_shared.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace overlay
{
	namespace window
	{
		inline char class_name[32] = {};
		inline bool class_registered = false;

		// Never activate the overlay when it is clicked: FiveM must keep the
		// foreground/raw-input focus while the menu is open. When the menu is
		// closed, WS_EX_TRANSPARENT sends clicks straight back to the game.
		// WS_EX_LAYERED is required for WS_EX_TRANSPARENT to exclude the
		// window from cross-process hit-testing. Without it the overlay
		// swallows clicks even though GetWindowLongPtr reports TRANSPARENT.
		// The swapchain is a composition swapchain, so LAYERED does not
		// conflict with DXGI; the alpha attributes are only a formality.
		constexpr LONG_PTR ex_base =
			WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
			WS_EX_NOREDIRECTIONBITMAP;
		constexpr LONG_PTR ex_click_through = ex_base | WS_EX_TRANSPARENT;

		inline auto apply_ex_style(HWND hwnd, LONG_PTR style) -> void
		{
			if (!hwnd) return;
			SetWindowLongPtrA(hwnd, GWL_EXSTYLE, style);
			// Extended-style changes do not always refresh the hit-test
			// region on a DirectComposition window until the frame changes.
			SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
				SWP_FRAMECHANGED);
		}

		LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
		{
			if (msg == WM_MOUSEACTIVATE)
				return MA_NOACTIVATE;

			if (msg == WM_NCHITTEST && !overlay::utils::menu_opened)
				return HTTRANSPARENT;

			if (msg == WM_INPUT)
			{
				UINT size = 0;
				GetRawInputData((HRAWINPUT)lparam, RID_INPUT, NULL, &size, sizeof(RAWINPUTHEADER));
				if (size > 0 && size <= 4096)
				{
					alignas(8) BYTE buf[4096];
					if (GetRawInputData((HRAWINPUT)lparam, RID_INPUT, buf, &size, sizeof(RAWINPUTHEADER)) == size)
					{
						// The buffer normally follows the calling process ABI
						// (16-byte header in RTSS.exe). Some WOW64 paths hand
						// back a 64-bit record; derive the union offset from
						// dwSize instead of assuming one layout.
						DWORD raw_type = 0, raw_size = 0;
						memcpy(&raw_type, buf, sizeof(raw_type));
						memcpy(&raw_size, buf + sizeof(raw_type), sizeof(raw_size));
						const size_t compiled_off = sizeof(RAWINPUTHEADER);
						const size_t union_off = raw_size == compiled_off + sizeof(RAWMOUSE)
							? compiled_off
							: (raw_size == 24 + sizeof(RAWMOUSE) ? 24 : compiled_off);
						if (raw_type == RIM_TYPEMOUSE && raw_size >= union_off + sizeof(RAWMOUSE))
						{
							USHORT button_flags = 0, button_data = 0;
							const BYTE* mouse = buf + union_off;
							memcpy(&button_flags, mouse + offsetof(RAWMOUSE, ulButtons), sizeof(button_flags));
							memcpy(&button_data, mouse + offsetof(RAWMOUSE, ulButtons) + sizeof(button_flags), sizeof(button_data));
							if (button_flags & RI_MOUSE_WHEEL)
							{
								const short delta = (short)button_data;
								if (overlay::utils::menu_opened)
									ImGui_ImplWin32_WndProcHandler(globals::def::overlay_window, WM_MOUSEWHEEL, MAKEWPARAM(0, delta), 0);
							}
						}
					}
				}
				return 0;
			}

			if (overlay::utils::menu_opened && ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam))
				return 0;

			switch (msg)
			{
			case WM_DESTROY:
				PostQuitMessage(0);
				return 0;
			}

			return import::call::def_window_proc_a(hwnd, msg, wparam, lparam);
		}

		auto create() -> bool
		{
			RECT target_rect{};
			HWND hTarget = globals::def::game_window;
			if (hTarget)
			{
				GetClientRect(hTarget, &target_rect);
				MapWindowPoints(hTarget, nullptr, reinterpret_cast<LPPOINT>(&target_rect), 2);
			}

			int win_x = target_rect.left;
			int win_y = target_rect.top;
			int win_w = target_rect.right - target_rect.left;
			int win_h = target_rect.bottom - target_rect.top;
			if (win_w <= 0 || win_h <= 0)
			{
				win_x = 0; win_y = 0;
				win_w = GetSystemMetrics(SM_CXSCREEN);
				win_h = GetSystemMetrics(SM_CYSCREEN);
			}

			overlay::utils::overlay_size = math::vector::vector_2(win_w, win_h);

			{
				const char charset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
				DWORD seed = GetTickCount() ^ (GetCurrentProcessId() * 2654435761u);
				const int len = 10 + (seed & 0x5);
				for (int i = 0; i < len && i < 31; ++i) {
					seed = seed * 1664525u + 1013904223u;
					class_name[i] = charset[(seed >> 16) % (sizeof(charset) - 1)];
				}
				class_name[len] = '\0';
			}

			WNDCLASSEXA wc = {};
			wc.cbSize = sizeof(WNDCLASSEXA);
			wc.style = CS_HREDRAW | CS_VREDRAW;
			wc.lpfnWndProc = overlay::window::window_proc;
			wc.cbClsExtra = 0;
			wc.cbWndExtra = 0;
			wc.hInstance = GetModuleHandleA(NULL);
			wc.hIcon = NULL;
			wc.hCursor = LoadCursor(NULL, IDC_ARROW);
			wc.hbrBackground = (HBRUSH)RGB(0, 0, 0);
			wc.lpszMenuName = NULL;
			wc.lpszClassName = class_name;
			wc.hIconSm = NULL;

			ATOM cls = import::call::register_class_ex_a(&wc);
			if (!cls && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
			{
				DEV_LOG("overlay::window::create: RegisterClassExA failed gle=%lu",
					(unsigned long)GetLastError());
				return false;
			}
			class_registered = true;

			globals::def::overlay_window = import::call::create_window_ex_a(
				overlay::window::ex_click_through,
				class_name, class_name,
				WS_POPUP,
				win_x, win_y, win_w, win_h,
				NULL, NULL, wc.hInstance, NULL);

			if (!globals::def::overlay_window)
			{
				DEV_LOG("overlay::window::create: CreateWindowExA failed gle=%lu",
					(unsigned long)GetLastError());
				return false;
			}

			// A layered window must set its attributes or it is not composed.
			// DirectComposition still provides the actual pixels; alpha 255
			// keeps the composed surface unchanged.
			if (!import::call::set_layered_window_attributes(globals::def::overlay_window,
				0, 255, LWA_ALPHA))
			{
				DEV_LOG("overlay::window::create: SetLayeredWindowAttributes failed gle=%lu",
					(unsigned long)GetLastError());
			}

			// Set the capture exclusion before the window is first shown so
			// DWM never hands an already-visible overlay to an open capture
			// session. stream_proof::sync() keeps verifying it later.
			if (settings::misc::stream_proof())
			{
				import::call::set_window_display_affinity(
					globals::def::overlay_window, stream_proof::defs::WDA_EXCLUDE);
			}

			import::call::show_window(globals::def::overlay_window, SW_SHOWNA);
			UpdateWindow(globals::def::overlay_window);

			DEV_LOG("overlay::window::create: hwnd=%p class=%s rect=%d,%d %dx%d",
				globals::def::overlay_window, class_name, win_x, win_y, win_w, win_h);
			return true;
		}
	}

	auto setup_d3d() -> bool
	{
		if (overlay::defs::init_d3d(globals::def::overlay_window) == false)
		{
			overlay::defs::cleanup_device();
			return false;
		}

		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO(); (void)io;

		ImGui_ImplWin32_Init(globals::def::overlay_window);
		ImGui_ImplDX11_Init(overlay::context::device, overlay::context::context);

		io.MouseDrawCursor = false;
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		io.IniFilename = nullptr;
		io.LogFilename = nullptr;

		overlay::utils::io = &io;

		ImFontConfig font_config;
		font_config.PixelSnapH = false;
		font_config.FontDataOwnedByAtlas = false;
		font_config.OversampleH = 2;
		font_config.OversampleV = 2;
		font_config.RasterizerMultiply = 1.2f;

		static const ImWchar ranges[] =
		{
			0x0020, 0x00FF,
			0x0400, 0x052F,
			0x2640, 0x2642,
			0x2DE0, 0x2DFF,
			0xA640, 0xA69F,
			0,
		};

		font_config.GlyphRanges = ranges;

		overlay::utils::overlay_font = overlay::utils::io->Fonts->AddFontFromMemoryTTF(&inter_bold_binary, sizeof inter_bold_binary, 15.0f, &font_config, ranges);

		ImFontConfig name_cfg = {};
		name_cfg.FontDataOwnedByAtlas = true;
		name_cfg.OversampleH = 2;
		name_cfg.OversampleV = 2;
		name_cfg.PixelSnapH = false;
		name_cfg.RasterizerMultiply = 1.15f;
		name_cfg.GlyphRanges = ranges;

		overlay::utils::name_font = overlay::utils::io->Fonts->AddFontFromFileTTF(xor_a("C:\\Windows\\Fonts\\tahoma.ttf"), 16.0f, &name_cfg, ranges);
		if (!overlay::utils::name_font)
			overlay::utils::name_font = overlay::utils::overlay_font;

		ImFontConfig gender_cfg = {};
		gender_cfg.FontDataOwnedByAtlas = true;
		gender_cfg.OversampleH = 2;
		gender_cfg.OversampleV = 2;
		gender_cfg.PixelSnapH = true;
		gender_cfg.RasterizerMultiply = 1.25f;

		static const ImWchar gender_ranges[] = { 0x2640, 0x2642, 0 };
		gender_cfg.GlyphRanges = gender_ranges;

		fonts_shared::gender_font = overlay::utils::io->Fonts->AddFontFromFileTTF(xor_a("C:\\Windows\\Fonts\\seguisym.ttf"), 22.0f, &gender_cfg, gender_ranges);
		if (!fonts_shared::gender_font)
			fonts_shared::gender_font = overlay::utils::name_font;

		ImFontConfig icon_cfg = {};
		icon_cfg.FontDataOwnedByAtlas = false;
		icon_cfg.OversampleH = 2;
		icon_cfg.OversampleV = 2;
		icon_cfg.PixelSnapH = true;
		icon_cfg.RasterizerMultiply = 1.1f;
		static const ImWchar icon_ranges[] = { 0x0020, 0x00FF, 0 };
		icon_cfg.GlyphRanges = icon_ranges;

		overlay::utils::esp_icon_font = overlay::utils::io->Fonts->AddFontFromMemoryTTF(icons_data.data(), (int)icons_data.size(), 14.0f, &icon_cfg, icon_ranges);
		if (!overlay::utils::esp_icon_font)
			overlay::utils::esp_icon_font = overlay::utils::overlay_font;

		ImFontConfig mdl2_cfg = {};
		mdl2_cfg.FontDataOwnedByAtlas = true;
		mdl2_cfg.OversampleH = 2;
		mdl2_cfg.OversampleV = 2;
		mdl2_cfg.PixelSnapH = true;
		mdl2_cfg.RasterizerMultiply = 1.05f;
		static const ImWchar mdl2_ranges[] = { 0xE000, 0xF8FF, 0 };
		mdl2_cfg.GlyphRanges = mdl2_ranges;

		fonts_shared::mdl2_icon_font = overlay::utils::io->Fonts->AddFontFromFileTTF(xor_a("C:\\Windows\\Fonts\\segmdl2.ttf"), 12.0f, &mdl2_cfg, mdl2_ranges);
		if (!fonts_shared::mdl2_icon_font)
			fonts_shared::mdl2_icon_font = overlay::utils::io->Fonts->AddFontFromFileTTF(xor_a("C:\\Windows\\Fonts\\SegoeIcons.ttf"), 12.0f, &mdl2_cfg, mdl2_ranges);
		if (!fonts_shared::mdl2_icon_font)
			fonts_shared::mdl2_icon_font = overlay::utils::overlay_font;

		fonts_shared::mdl2_icon_font_lg = overlay::utils::io->Fonts->AddFontFromFileTTF(xor_a("C:\\Windows\\Fonts\\segmdl2.ttf"), 16.0f, &mdl2_cfg, mdl2_ranges);
		if (!fonts_shared::mdl2_icon_font_lg)
			fonts_shared::mdl2_icon_font_lg = overlay::utils::io->Fonts->AddFontFromFileTTF(xor_a("C:\\Windows\\Fonts\\SegoeIcons.ttf"), 16.0f, &mdl2_cfg, mdl2_ranges);
		if (!fonts_shared::mdl2_icon_font_lg)
			fonts_shared::mdl2_icon_font_lg = fonts_shared::mdl2_icon_font;

		ImFontConfig game_icons_cfg = {};
		game_icons_cfg.FontDataOwnedByAtlas = false;
		game_icons_cfg.OversampleH = 2;
		game_icons_cfg.OversampleV = 2;
		game_icons_cfg.PixelSnapH = true;
		game_icons_cfg.RasterizerMultiply = 1.05f;
		static const ImWchar game_icons_ranges[] = { 0xE900, 0xE92C, 0 };
		game_icons_cfg.GlyphRanges = game_icons_ranges;

		fonts_shared::game_icons_font = overlay::utils::io->Fonts->AddFontFromMemoryTTF(game_icons_data.data(), (int)game_icons_data.size(), 16.0f, &game_icons_cfg, game_icons_ranges);
		if (!fonts_shared::game_icons_font)
			fonts_shared::game_icons_font = fonts_shared::mdl2_icon_font;

		ImFontConfig material_icons_cfg = {};
		material_icons_cfg.FontDataOwnedByAtlas = false;
		material_icons_cfg.OversampleH = 2;
		material_icons_cfg.OversampleV = 2;
		material_icons_cfg.PixelSnapH = true;
		material_icons_cfg.RasterizerMultiply = 1.05f;
		static const ImWchar material_icons_ranges[] = {
			0xE04B, 0xE04B,
			0xE04F, 0xE04F,
			0xE14D, 0xE14D,
			0xE157, 0xE157,
			0xE405, 0xE405,
			0xE569, 0xE569,
			0xE56C, 0xE56C,
			0xE163, 0xE163,
			0xE168, 0xE168,
			0xE1E1, 0xE1E1,
			0xE2C7, 0xE2C7,
			0xE323, 0xE323,
			0xE3A5, 0xE3A5,
			0xE3E7, 0xE3E7,
			0xE40A, 0xE40A,
			0xE429, 0xE429,
			0xE531, 0xE531,
			0xE539, 0xE539,
			0xE55C, 0xE55F,
			0xE6B1, 0xE6B1,
			0xE6E1, 0xE6E1,
			0xE7FB, 0xE7FE,
			0xE80B, 0xE80B,
			0xE80E, 0xE80E,
			0xE866, 0xE866,
			0xE868, 0xE869,
			0xE87D, 0xE87D,
			0xE897, 0xE898,
			0xE8B8, 0xE8B8,
			0xE8F4, 0xE8F5,
			0xE90E, 0xE90E,
			0xE917, 0xE917,
			0xE922, 0xE922,
			0xE9ED, 0xE9ED,
			0xEA0B, 0xEA0B,
			0xEA34, 0xEA34,
			0xEF66, 0xEF66,
			0xF04B, 0xF04B,
			0xF19E, 0xF19E,
			0xF218, 0xF218,
			0
		};
		material_icons_cfg.GlyphRanges = material_icons_ranges;

		fonts_shared::material_icons_font = overlay::utils::io->Fonts->AddFontFromMemoryTTF(
			(void*)overlay::data::material_icons::data, (int)overlay::data::material_icons::size,
			18.0f, &material_icons_cfg, material_icons_ranges);
		if (!fonts_shared::material_icons_font)
			fonts_shared::material_icons_font = fonts_shared::mdl2_icon_font;

		ImFontConfig fa_cfg = {};
		fa_cfg.FontDataOwnedByAtlas = false;
		fa_cfg.OversampleH = 2;
		fa_cfg.OversampleV = 2;
		fa_cfg.PixelSnapH = true;
		fa_cfg.RasterizerMultiply = 1.05f;
		static const ImWchar fa_ranges[] = {
			0xE19B, 0xE19B,
			0xE4E9, 0xE4E9,
			0xF001, 0xF002,
			0xF004, 0xF005,
			0xF007, 0xF007,
			0xF00A, 0xF00A,
			0xF00C, 0xF00D,
			0xF012, 0xF013,
			0xF017, 0xF017,
			0xF019, 0xF019,
			0xF023, 0xF023,
			0xF02E, 0xF02E,
			0xF031, 0xF031,
			0xF03A, 0xF03A,
			0xF03D, 0xF03D,
			0xF054, 0xF054,
			0xF057, 0xF058,
			0xF05A, 0xF05B,
			0xF05E, 0xF05E,
			0xF067, 0xF067,
			0xF06E, 0xF06E,
			0xF070, 0xF071,
			0xF078, 0xF078,
			0xF07B, 0xF07B,
			0xF09C, 0xF09C,
			0xF0AC, 0xF0AD,
			0xF0C0, 0xF0C1,
			0xF0C5, 0xF0C5,
			0xF0E7, 0xF0E7,
			0xF108, 0xF108,
			0xF11C, 0xF11C,
			0xF124, 0xF124,
			0xF140, 0xF140,
			0xF185, 0xF185,
			0xF1B9, 0xF1B9,
			0xF1DE, 0xF1DE,
			0xF1E2, 0xF1E2,
			0xF234, 0xF235,
			0xF245, 0xF245,
			0xF2E7, 0xF2E7,
			0xF3C5, 0xF3C5,
			0xF3ED, 0xF3ED,
			0xF504, 0xF504,
			0xF507, 0xF507,
			0xF530, 0xF530,
			0xF53F, 0xF53F,
			0xF553, 0xF553,
			0xF5FD, 0xF5FD,
			0xF6DE, 0xF6DE,
			0xF72B, 0xF72B,
			0xF7C0, 0xF7C0,
			0xF8CC, 0xF8CC,
			0
		};
		fa_cfg.GlyphRanges = fa_ranges;

		fonts_shared::fa_solid_font = overlay::utils::io->Fonts->AddFontFromMemoryTTF(
			fa_solid_data.data(), (int)fa_solid_data.size(),
			18.0f, &fa_cfg, fa_ranges);
		if (!fonts_shared::fa_solid_font)
			fonts_shared::fa_solid_font = fonts_shared::mdl2_icon_font;

		ImFontConfig fa_sm_cfg = fa_cfg;
		fonts_shared::fa_solid_font_sm = overlay::utils::io->Fonts->AddFontFromMemoryTTF(
			fa_solid_data.data(), (int)fa_solid_data.size(),
			13.0f, &fa_sm_cfg, fa_ranges);
		if (!fonts_shared::fa_solid_font_sm)
			fonts_shared::fa_solid_font_sm = fonts_shared::fa_solid_font;

		ImFontConfig weapon_cfg = {};
		weapon_cfg.FontDataOwnedByAtlas = false;
		weapon_cfg.OversampleH = 2;
		weapon_cfg.OversampleV = 2;
		weapon_cfg.PixelSnapH = true;
		static const ImWchar weapon_ranges[] = { 0x0020, 0x007F, 0 };
		weapon_cfg.GlyphRanges = weapon_ranges;

		fonts_shared::weapon_font_a = overlay::utils::io->Fonts->AddFontFromMemoryTTF(
			weapon_font_data::weapons_font, (int)sizeof(weapon_font_data::weapons_font),
			32.0f, &weapon_cfg, weapon_ranges);
		fonts_shared::weapon_font_b = overlay::utils::io->Fonts->AddFontFromMemoryTTF(
			weapon_font_data::weapons_font2, (int)sizeof(weapon_font_data::weapons_font2),
			32.0f, &weapon_cfg, weapon_ranges);
		fonts_shared::weapon_font_a_sm = overlay::utils::io->Fonts->AddFontFromMemoryTTF(
			weapon_font_data::weapons_font, (int)sizeof(weapon_font_data::weapons_font),
			20.0f, &weapon_cfg, weapon_ranges);
		if (!fonts_shared::weapon_font_a) fonts_shared::weapon_font_a = overlay::utils::overlay_font;
		if (!fonts_shared::weapon_font_b) fonts_shared::weapon_font_b = fonts_shared::weapon_font_a;
		if (!fonts_shared::weapon_font_a_sm) fonts_shared::weapon_font_a_sm = fonts_shared::weapon_font_a;

		font->get(icons_data, 5.f);
		font->get(icons_data, 6.f);
		font->get(icons_data, 8.f);
		font->get(icons_data, 10.f);
		font->get(icons_data, 12.f);
		font->get(icons_data, 14.f);
		font->get(ui_font_data, 10.f);
		font->get(ui_font_data, 11.f);
		font->get(ui_font_data, 12.f);
		font->get(ui_font_data, 13.f);
		font->get(ui_font_data, 14.f);
		font->get(ui_font_data, 15.f);
		font->get(ui_font_data, 17.f);
		font->get(ui_font_data, 20.f);
		font->get(ui_font_bold_data, 11.f);
		font->get(ui_font_bold_data, 12.f);
		font->get(ui_font_bold_data, 13.f);
		font->get(ui_font_bold_data, 14.f);
		font->get(ui_font_bold_data, 15.f);
		font->get(ui_font_bold_data, 16.f);
		font->get(ui_font_bold_data, 17.f);
		font->get(ui_font_bold_data, 18.f);

		for (int s = 8; s <= 32; ++s)
		{
			font->get(custom_font_data,  (float)s);
			font->get(onest_medium_data, (float)s);
		}

		font->update();

		return true;
	}

	auto handle_input() -> void
	{
		POINT cursor_position;
		import::call::get_cursor_pos(&cursor_position);

		POINT cursor_local = cursor_position;
		if (globals::def::overlay_window)
			ScreenToClient(globals::def::overlay_window, &cursor_local);

		HWND fg = import::call::get_foreground_window();
		const bool overlay_focused = (fg == globals::def::overlay_window);

		if (overlay::utils::cursor_last_position.x != cursor_position.x || overlay::utils::cursor_last_position.y != cursor_position.y)
		{
			if (!overlay_focused)
				ImGui_ImplWin32_WndProcHandler(0, WM_MOUSEMOVE, 0, MAKELPARAM(cursor_local.x, cursor_local.y));

			overlay::utils::cursor_last_position = cursor_position;
		}

		static bool     key_state[256] = {};
		static uint64_t last_key_poll_ms = 0;

		uint64_t now_ms_key = (uint64_t)GetTickCount64();
		if (now_ms_key - last_key_poll_ms >= 8)
		{
			last_key_poll_ms = now_ms_key;

			auto poll_range = [&](int lo, int hi)
			{
				for (int vk = lo; vk <= hi; vk++)
				{
					bool down = (import::call::get_async_key_state(vk) & 0x8000) != 0;
					if (down != key_state[vk])
					{
						if (!overlay_focused)
							ImGui_ImplWin32_WndProcHandler(0, down ? WM_KEYDOWN : WM_KEYUP, vk, 0);
						key_state[vk] = down;
					}
				}
			};

			poll_range(0x08, 0x2F);
			poll_range(0x30, 0x5A);
			poll_range(0x5B, 0x5F);
			poll_range(0x60, 0x87);
			poll_range(0x90, 0x92);
			poll_range(0xA0, 0xA5);
			poll_range(0xBA, 0xC0);
			poll_range(0xDB, 0xDF);
		}

		static bool  char_state[256] = {};
		static float char_repeat[256] = {};
		constexpr float repeat_initial = 0.45f;
		constexpr float repeat_rate = 0.033f;

		const float dt = overlay::utils::io->DeltaTime;

		if (overlay::utils::menu_opened)
		for (int i = 0; i <= 160; i++)
		{
			const char* c = globals::engine::get_key_c(i);
			if (!c && i != VK_BACK) continue;

			const bool down = (import::call::get_async_key_state(i) & 0x8000) != 0;
			const bool was_down = char_state[i];

			bool fire = false;

			if (down && !was_down)
			{
				fire = true;
				char_repeat[i] = repeat_initial;
			}
			else if (down && was_down)
			{
				char_repeat[i] -= dt;
				if (char_repeat[i] <= 0.f)
				{
					fire = true;
					char_repeat[i] = repeat_rate;
				}
			}

			if (fire && !overlay_focused)
			{
				if (i == VK_BACK)
				{
					overlay::utils::io->AddKeyEvent(ImGuiKey_Backspace, true);
					overlay::utils::io->AddKeyEvent(ImGuiKey_Backspace, false);
				}
				else
				{
					BYTE kbd_state[256] = {};
					GetKeyboardState(kbd_state);
					WCHAR wbuf[4] = {};
					int n = ToUnicode((UINT)i, MapVirtualKeyW((UINT)i, MAPVK_VK_TO_VSC), kbd_state, wbuf, 4, 0);
					for (int k = 0; k < n; ++k)
						ImGui_ImplWin32_WndProcHandler(globals::def::overlay_window, WM_CHAR, wbuf[k], 0);
				}
			}

			char_state[i] = down;
		}

		static bool mouse_state[5] = {};
		constexpr int  mouse_vk[5] = { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2 };
		constexpr UINT mouse_msg_down[5] = { WM_LBUTTONDOWN, WM_RBUTTONDOWN, WM_MBUTTONDOWN, WM_XBUTTONDOWN, WM_XBUTTONDOWN };
		constexpr UINT mouse_msg_up[5] = { WM_LBUTTONUP,   WM_RBUTTONUP,   WM_MBUTTONUP,   WM_XBUTTONUP,   WM_XBUTTONUP };
		constexpr WORD mouse_xbutton[5] = { 0, 0, 0, XBUTTON1, XBUTTON2 };

		for (int i = 0; i < 5; i++)
		{
			bool down = (import::call::get_async_key_state(mouse_vk[i]) & 0x8000) != 0;
			if (down != mouse_state[i])
			{
				if (!overlay_focused)
				{
					WPARAM w = mouse_xbutton[i] != 0 ? MAKEWPARAM(0, mouse_xbutton[i]) : 0;
					ImGui_ImplWin32_WndProcHandler(0, down ? mouse_msg_down[i] : mouse_msg_up[i], w, MAKELPARAM(cursor_local.x, cursor_local.y));
				}
				mouse_state[i] = down;
			}
		}
	}

	auto sync_window() -> void
	{
		HWND hTarget = globals::def::game_window;
		HWND hOver = globals::def::overlay_window;
		if (!hOver) return;

		{
			static uint64_t last_sync_ms = 0;
			static HWND     last_target  = nullptr;
			const uint64_t  now_ms = (uint64_t)GetTickCount64();
			if (hTarget == last_target && now_ms - last_sync_ms < 33) return;
			last_sync_ms = now_ms;
			last_target  = hTarget;
		}

		int  out_x = 0, out_y = 0, out_w = 0, out_h = 0;
		bool ok = false;

		if (hTarget)
		{
			RECT cli{};
			if (GetClientRect(hTarget, &cli))
			{
				POINT tl{ cli.left, cli.top };
				POINT br{ cli.right, cli.bottom };
				ClientToScreen(hTarget, &tl);
				ClientToScreen(hTarget, &br);
				int w = br.x - tl.x;
				int h = br.y - tl.y;
				if (w > 0 && h > 0)
				{
					out_x = tl.x; out_y = tl.y;
					out_w = w;    out_h = h;
					ok = true;
				}
			}

			if (!ok)
			{
				HMONITOR hm = MonitorFromWindow(hTarget, MONITOR_DEFAULTTONEAREST);
				MONITORINFO mi{ sizeof(mi) };
				if (hm && GetMonitorInfoA(hm, &mi))
				{
					out_x = mi.rcMonitor.left;
					out_y = mi.rcMonitor.top;
					out_w = mi.rcMonitor.right - mi.rcMonitor.left;
					out_h = mi.rcMonitor.bottom - mi.rcMonitor.top;
					ok = true;
				}
			}
		}

		if (ok && settings::misc::projector_enabled() && settings::misc::overlay_on_projector())
		{
			auto m = overlay::monitors::target_rect(settings::misc::projector_monitor());
			if (m.w > 0 && m.h > 0)
			{
				RECT f = overlay::projector::fit_rect(out_w, out_h, (int)m.w, (int)m.h);
				out_x = (int)m.x + f.left;
				out_y = (int)m.y + f.top;
				out_w = f.right - f.left;
				out_h = f.bottom - f.top;
			}
		}

		if (ok)
		{
			static int last_x = INT_MIN, last_y = INT_MIN, last_w = 0, last_h = 0;
			if (out_x != last_x || out_y != last_y || out_w != last_w || out_h != last_h)
			{
				const bool size_changed = (out_w != last_w || out_h != last_h) && last_w > 0 && last_h > 0;
				MoveWindow(hOver, out_x, out_y, out_w, out_h, FALSE);
				overlay::utils::overlay_size = math::vector::vector_2(out_w, out_h);
				last_x = out_x; last_y = out_y; last_w = out_w; last_h = out_h;

				if (size_changed && overlay::context::swap_chain && overlay::context::device && overlay::context::context)
				{
					overlay::context::context->OMSetRenderTargets(0, nullptr, nullptr);
					overlay::defs::cleanup_render_target();
					overlay::context::swap_chain->ResizeBuffers(0, (UINT)out_w, (UINT)out_h, DXGI_FORMAT_UNKNOWN, 0);
					overlay::defs::create_render_target();
				}
			}
		}

		{
			static uint64_t last_topmost_ms = 0;
			static HWND     last_fg         = nullptr;
			HWND     fg  = import::call::get_foreground_window();
			uint64_t now = (uint64_t)GetTickCount64();
			const bool game_or_overlay_fg = hTarget && (fg == hTarget || fg == hOver);

			if (!game_or_overlay_fg)
			{
				if (IsWindowVisible(hOver))
					ShowWindow(hOver, SW_HIDE);
				last_fg = fg;
			}
			else
			{
				const bool shown = !IsWindowVisible(hOver);
				if (shown)
					ShowWindow(hOver, SW_SHOWNA);

				if (shown || fg != last_fg || now - last_topmost_ms >= 1000)
				{
					import::call::set_window_pos(hOver, HWND_TOPMOST, 0, 0, 0, 0,
						SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
					last_topmost_ms = now;
					last_fg         = fg;
				}
			}
		}
	}

	auto set_raw_mouse(bool enable) -> void
	{
		RAWINPUTDEVICE rid;
		rid.usUsagePage = 0x01;
		rid.usUsage = 0x02;
		rid.dwFlags = enable ? RIDEV_INPUTSINK : RIDEV_REMOVE;
		rid.hwndTarget = enable ? globals::def::overlay_window : nullptr;
		RegisterRawInputDevices(&rid, 1, sizeof(rid));
	}

	inline std::atomic<bool> g_overlay_shutdown_done{ false };

	// Idempotent teardown: ImGui -> D3D11/DComp -> HWND -> window class.
	// Called by the overlay thread on stop and again (safely) by the host
	// stop hook after worker join.
	auto shutdown() -> void
	{
		if (g_overlay_shutdown_done.exchange(true)) return;

		nvidia_capture::shutdown();
		overlay::projector::stop();
		for (int i = 0; i < 10 && overlay::projector::alive.load(std::memory_order_acquire); ++i)
			Sleep(5);

		if (menu_v2::state::logo_tex)
		{
			reinterpret_cast<ID3D11ShaderResourceView*>(menu_v2::state::logo_tex)->Release();
			menu_v2::state::logo_tex = nullptr;
		}

		if (overlay::utils::io)
		{
			ImGui_ImplDX11_Shutdown();
			ImGui_ImplWin32_Shutdown();
			ImGui::DestroyContext();
			overlay::utils::io = nullptr;
		}

		overlay::defs::cleanup_device();

		HWND h = globals::def::overlay_window;
		globals::def::overlay_window = nullptr;
		if (h)
		{
			ShowWindow(h, SW_HIDE);
			if (!DestroyWindow(h))
				PostMessageA(h, WM_CLOSE, 0, 0);
		}

		if (overlay::window::class_registered)
		{
			UnregisterClassA(overlay::window::class_name, GetModuleHandleA(nullptr));
			overlay::window::class_registered = false;
		}
		overlay::utils::menu_opened = false;
	}

	auto initialize() -> bool
	{
		stream_proof::reset();
		nvidia_capture::reset();

		if (!overlay::window::create())
		{
			overlay::shutdown();
			return false;
		}

		if (!overlay::setup_d3d())
		{
			DEV_LOG("overlay::initialize: setup_d3d failed");
			overlay::shutdown();
			return false;
		}

		DEV_LOG("overlay::initialize: hwnd=%p overlay_size=%dx%d",
			globals::def::overlay_window,
			(int)overlay::utils::overlay_size.x, (int)overlay::utils::overlay_size.y);

#ifdef CLIENT_DEV_LOCAL
		// The developer sees the menu immediately after attaching, and both
		// the configured menu key and VK_INSERT toggle it below.
		overlay::utils::menu_opened = true;
		if (globals::def::overlay_window)
		{
			overlay::window::apply_ex_style(globals::def::overlay_window,
				overlay::window::ex_base);
		}
		DEV_LOG("overlay::initialize: dev menu forced open");
#endif

		HANDLE hr_timer = CreateWaitableTimerExW(nullptr, nullptr,
			CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
		if (!hr_timer)
			hr_timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);

		auto target_tp = std::chrono::steady_clock::now();
		bool first_present_logged = false;

		while (!runtime::should_stop())
		{
			game::runtime_slots::refresh();
			MSG msg;
			while (import::call::peek_message_a(&msg, NULL, 0, 0, PM_REMOVE))
			{
				import::call::translate_message(&msg);
				import::call::dispatch_message_a(&msg);

				if (msg.message == WM_QUIT)
				{
					runtime::request_stop();
					break;
				}
			}
			if (runtime::should_stop()) break;

			if (globals::def::game_window && !IsWindow(globals::def::game_window))
			{
				if (HWND hOver = globals::def::overlay_window)
				{
					LONG_PTR ex = GetWindowLongPtrA(hOver, GWL_EXSTYLE);
					if (!(ex & WS_EX_TRANSPARENT))
						overlay::window::apply_ex_style(hOver, ex | WS_EX_TRANSPARENT);
					ShowWindow(hOver, SW_HIDE);
				}
				globals::def::game_window = nullptr;
			}

			static int monitor_hz = 0;
			if (!monitor_hz)
			{
				DEVMODEW dm{};
				dm.dmSize = sizeof(dm);
				if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
					monitor_hz = (int)dm.dmDisplayFrequency;
				else
					monitor_hz = 60;
				if (monitor_hz < 60)  monitor_hz = 60;
				if (monitor_hz > 240) monitor_hz = 240;
			}

			int fps_cap = settings::misc::max_fps();
			if (fps_cap > monitor_hz) fps_cap = monitor_hz;

			bool skip_render = false;
			bool game_active = true;
			{
				HWND fg = import::call::get_foreground_window();
				if (fg != globals::def::game_window && fg != globals::def::overlay_window)
				{
					fps_cap     = 10;
					skip_render = true;
					game_active = false;
				}
			}

			static bool prev_game_active = true;
			const bool just_tabbed_out = prev_game_active && !game_active;
			prev_game_active = game_active;
			if (just_tabbed_out) skip_render = false;

			static bool idle_prev_frame = false;
			if (game_active && idle_prev_frame && fps_cap > 60) fps_cap = 60;

			if (fps_cap < 10)  fps_cap = 10;
			if (fps_cap > 1000) fps_cap = 1000;
			auto frame_time = std::chrono::microseconds(1000000 / fps_cap);
			target_tp += frame_time;

			auto now = std::chrono::steady_clock::now();
			if (target_tp < now)
				target_tp = now;

			auto wait_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(target_tp - now).count();
			if (wait_ns > 0)
			{
				if (hr_timer)
				{
					LARGE_INTEGER due;
					due.QuadPart = -(wait_ns / 100);
					if (SetWaitableTimer(hr_timer, &due, 0, nullptr, nullptr, FALSE))
					{
						HANDLE waits[2] = { hr_timer, runtime::stop_event_handle() };
						DWORD wr = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
						if (wr == WAIT_OBJECT_0 + 1) break;
					}
				}
				else
				{
					DWORD wait_ms = (DWORD)((std::max)(1LL, wait_ns / 1000000LL));
					if (runtime::wait_stop(wait_ms) == WAIT_OBJECT_0) break;
				}
			}

			TITAN_SEH_TRY
			{
				overlay::sync_window();
				cfg->init_config();
				menu_v2::sync_scale();
				font->update();
				cfg->process_keybinds();
				stream_proof::sync();
				nvidia_capture::sync(
					settings::misc::stream_proof() &&
					stream_proof::applied.load(std::memory_order_acquire));
				overlay::projector::sync();

				{
					int pk_imgui = settings::misc::panic_key_imgui();
					int pk_vk = 0;
					if (pk_imgui >= ImGuiKey_A && pk_imgui <= ImGuiKey_Z)
						pk_vk = 'A' + (pk_imgui - ImGuiKey_A);
					else if (pk_imgui >= ImGuiKey_0 && pk_imgui <= ImGuiKey_9)
						pk_vk = '0' + (pk_imgui - ImGuiKey_0);
					else if (pk_imgui >= ImGuiKey_F1 && pk_imgui <= ImGuiKey_F12)
						pk_vk = 0x70 + (pk_imgui - ImGuiKey_F1);
					else if (pk_imgui >= ImGuiKey_F13 && pk_imgui <= ImGuiKey_F24)
						pk_vk = 0x7C + (pk_imgui - ImGuiKey_F13);
					else if (pk_imgui >= ImGuiKey_Keypad0 && pk_imgui <= ImGuiKey_Keypad9)
						pk_vk = 0x60 + (pk_imgui - ImGuiKey_Keypad0);
					else switch (pk_imgui)
					{
					case ImGuiKey_MouseLeft:    pk_vk = 0x01; break;
					case ImGuiKey_MouseRight:   pk_vk = 0x02; break;
					case ImGuiKey_MouseMiddle:  pk_vk = 0x04; break;
					case ImGuiKey_MouseX1:      pk_vk = 0x05; break;
					case ImGuiKey_MouseX2:      pk_vk = 0x06; break;
					case ImGuiKey_Insert:       pk_vk = 0x2D; break;
					case ImGuiKey_Delete:       pk_vk = 0x2E; break;
					case ImGuiKey_Home:         pk_vk = 0x24; break;
					case ImGuiKey_End:          pk_vk = 0x23; break;
					case ImGuiKey_PageUp:       pk_vk = 0x21; break;
					case ImGuiKey_PageDown:     pk_vk = 0x22; break;
					case ImGuiKey_Tab:          pk_vk = 0x09; break;
					case ImGuiKey_Space:        pk_vk = 0x20; break;
					case ImGuiKey_Enter:        pk_vk = 0x0D; break;
					case ImGuiKey_Backspace:    pk_vk = 0x08; break;
					case ImGuiKey_Escape:       pk_vk = 0x1B; break;
					case ImGuiKey_LeftShift:    pk_vk = 0xA0; break;
					case ImGuiKey_RightShift:   pk_vk = 0xA1; break;
					case ImGuiKey_LeftCtrl:     pk_vk = 0xA2; break;
					case ImGuiKey_RightCtrl:    pk_vk = 0xA3; break;
					case ImGuiKey_LeftAlt:      pk_vk = 0xA4; break;
					case ImGuiKey_RightAlt:     pk_vk = 0xA5; break;
					case ImGuiKey_LeftSuper:    pk_vk = 0x5B; break;
					case ImGuiKey_RightSuper:   pk_vk = 0x5C; break;
					case ImGuiKey_LeftArrow:    pk_vk = 0x25; break;
					case ImGuiKey_RightArrow:   pk_vk = 0x27; break;
					case ImGuiKey_UpArrow:      pk_vk = 0x26; break;
					case ImGuiKey_DownArrow:    pk_vk = 0x28; break;
					case ImGuiKey_Menu:         pk_vk = 0x5D; break;
					case ImGuiKey_CapsLock:     pk_vk = 0x14; break;
					case ImGuiKey_ScrollLock:   pk_vk = 0x91; break;
					case ImGuiKey_NumLock:      pk_vk = 0x90; break;
					case ImGuiKey_PrintScreen:  pk_vk = 0x2C; break;
					case ImGuiKey_Pause:        pk_vk = 0x13; break;
					case ImGuiKey_KeypadDecimal:pk_vk = 0x6E; break;
					case ImGuiKey_KeypadDivide: pk_vk = 0x6F; break;
					case ImGuiKey_KeypadMultiply:pk_vk = 0x6A; break;
					case ImGuiKey_KeypadSubtract:pk_vk = 0x6D; break;
					case ImGuiKey_KeypadAdd:    pk_vk = 0x6B; break;
					case ImGuiKey_KeypadEnter:  pk_vk = 0x0D; break;
					case ImGuiKey_Apostrophe:   pk_vk = 0xDE; break;
					case ImGuiKey_Comma:        pk_vk = 0xBC; break;
					case ImGuiKey_Minus:        pk_vk = 0xBD; break;
					case ImGuiKey_Period:       pk_vk = 0xBE; break;
					case ImGuiKey_Slash:        pk_vk = 0xBF; break;
					case ImGuiKey_Semicolon:    pk_vk = 0xBA; break;
					case ImGuiKey_Equal:        pk_vk = 0xBB; break;
					case ImGuiKey_LeftBracket:  pk_vk = 0xDB; break;
					case ImGuiKey_Backslash:    pk_vk = 0xDC; break;
					case ImGuiKey_RightBracket: pk_vk = 0xDD; break;
					case ImGuiKey_GraveAccent:  pk_vk = 0xC0; break;
					}

					static int  pk_last_vk = 0;
					static bool pk_armed = false;

					if (pk_vk != pk_last_vk)
					{

						pk_last_vk = pk_vk;
						pk_armed = false;
					}

					if (pk_vk != 0)
					{
						const bool down = (import::call::get_async_key_state(pk_vk) & 0x8000) != 0;
						if (!pk_armed && !down) pk_armed = true;
						if (pk_armed && down)
						{
							game::cleanup::hide_overlay_windows();
							game::cleanup::restore_all();
							runtime::request_stop();
							break;
						}
					}
				}

				ImGui_ImplDX11_NewFrame();
				ImGui_ImplWin32_NewFrame();
				ImGui::NewFrame();

				{
					int menu_key_vk = settings::misc::menu_key_vk();
					static bool menu_key_was_down = false;
					bool menu_closed_now = false;
					const bool menu_key_now_down =
						(import::call::get_async_key_state(menu_key_vk) & 0x8000) != 0
#ifdef CLIENT_DEV_LOCAL
						|| (import::call::get_async_key_state(VK_INSERT) & 0x8000) != 0
#endif
						;

					if (menu_key_now_down && !menu_key_was_down && game_active)
					{
						menu_key_was_down = true;
						overlay::utils::menu_opened = !overlay::utils::menu_opened;

						HWND hOver = globals::def::overlay_window;
						HWND hGame = globals::def::game_window;
						if (overlay::utils::menu_opened)
						{
							overlay::window::apply_ex_style(hOver, overlay::window::ex_base);
						}
						else
						{
							menu_closed_now = true;
							overlay::window::apply_ex_style(hOver, overlay::window::ex_click_through);
							if (hGame) SetForegroundWindow(hGame);
						}
						DEV_LOG("overlay: menu %s ex=%llx fg=%p game=%p overlay=%p",
							overlay::utils::menu_opened ? "opened" : "closed",
							(unsigned long long)GetWindowLongPtrA(hOver, GWL_EXSTYLE),
							import::call::get_foreground_window(), hGame, hOver);
					}
					else if (!menu_key_now_down)
					{
						menu_key_was_down = false;
					}

					if (auto fn = features::exploits::actions::config_tick)
						fn(menu_closed_now);

					// The software cursor is drawn into the overlay and the
					// overlay is the surface WDA excludes. Keeping it on while
					// the menu is open only affects the local view; it does not
					// leak into captures. Never hide it from the customer.
					overlay::utils::io->MouseDrawCursor =
						overlay::utils::menu_opened && game_active;
				}

				HWND fg = import::call::get_foreground_window();
				if (fg == globals::def::game_window || fg == globals::def::overlay_window)
				{
					overlay::handle_input();

#define OVERLAY_GUARD(call) TITAN_SEH_TRY { call; } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) { ImGui::ErrorCheckEndFrameRecover(nullptr); }

					OVERLAY_GUARD(features::visuals::players::impl::render());
					OVERLAY_GUARD(features::visuals::vehicles::impl::render());
					OVERLAY_GUARD(features::visuals::spectators::impl::render());
					OVERLAY_GUARD(features::visuals::keybind_list::impl::render());
					OVERLAY_GUARD(features::visuals::radar::impl::render());
					OVERLAY_GUARD(features::legit::silent_aim::render());
					if (auto fn = features::exploits::actions::friend_helper_render_3d) { OVERLAY_GUARD(fn()); }

					if (overlay::utils::menu_opened)
					{
						OVERLAY_GUARD(menu_v2::render());

						if (menu_v2::state::close_request)
						{
							menu_v2::state::close_request = false;
							overlay::utils::menu_opened   = false;
							DEV_LOG("overlay: menu closed");
							HWND hOver = globals::def::overlay_window;
							HWND hGame = globals::def::game_window;
							overlay::window::apply_ex_style(hOver, overlay::window::ex_click_through);
							if (hGame) SetForegroundWindow(hGame);
						}
					}

#undef OVERLAY_GUARD

				}

				ImGui::Render();

				ImDrawData* dd = ImGui::GetDrawData();
				const bool has_content = dd && dd->TotalVtxCount > 0;
				static bool last_had_content = true;

				bool same_frame = false;
				{
					static uint64_t last_hash  = 0;
					static bool     last_valid = false;

					if (dd && !overlay::utils::menu_opened && dd->TotalVtxCount < 20000)
					{
						auto mix = [](uint64_t h, const void* data, size_t len) -> uint64_t
						{
							const uint8_t* p = (const uint8_t*)data;
							while (len >= 8)
							{
								uint64_t w;
								memcpy(&w, p, 8);
								h = (h ^ w) * 0x9E3779B97F4A7C15ull;
								h ^= h >> 29;
								p += 8; len -= 8;
							}
							uint64_t tail = 0;
							if (len) memcpy(&tail, p, len);
							h = (h ^ tail ^ ((uint64_t)len << 56)) * 0x9E3779B97F4A7C15ull;
							return h ^ (h >> 32);
						};

						uint64_t h = 0xCBF29CE484222325ull;
						h = mix(h, &dd->DisplaySize, sizeof(dd->DisplaySize));
						for (int n = 0; n < dd->CmdListsCount; n++)
						{
							const ImDrawList* cl = dd->CmdLists[n];
							h = mix(h, cl->VtxBuffer.Data, (size_t)cl->VtxBuffer.Size * sizeof(ImDrawVert));
							h = mix(h, cl->IdxBuffer.Data, (size_t)cl->IdxBuffer.Size * sizeof(ImDrawIdx));
							for (int c = 0; c < cl->CmdBuffer.Size; c++)
							{
								const ImDrawCmd& cmd = cl->CmdBuffer[c];
								const ImTextureID tex = cmd.GetTexID();
								h = mix(h, &cmd.ClipRect, sizeof(cmd.ClipRect));
								h = mix(h, &tex, sizeof(tex));
								h = mix(h, &cmd.ElemCount, sizeof(cmd.ElemCount));
							}
						}

						same_frame = last_valid && h == last_hash && !skip_render;
						last_hash  = h;
						last_valid = !skip_render;
					}
					else
					{
						last_valid = false;
					}
				}

				if (!skip_render && !same_frame && (has_content || last_had_content)
					&& overlay::context::context
					&& overlay::context::render_target_view
					&& overlay::context::swap_chain)
				{
					static constexpr float clear_color[4] = { 0, 0, 0, 0 };
					overlay::context::context->OMSetRenderTargets(1, &overlay::context::render_target_view, NULL);
					overlay::context::context->ClearRenderTargetView(overlay::context::render_target_view, clear_color);

					ImGui_ImplDX11_RenderDrawData(dd);

					TITAN_SEH_TRY
					{
						const HRESULT present_hr = overlay::context::swap_chain->Present(0, 0);
						if (!first_present_logged && SUCCEEDED(present_hr))
						{
							first_present_logged = true;
							DEV_LOG("overlay: first frame presented");
						}
					}
					TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) { }
				}
				last_had_content = has_content;
				idle_prev_frame  = !has_content;
			}
			TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER)
			{

			}
		}

		if (hr_timer) CloseHandle(hr_timer);
		overlay::shutdown();
		return true;
	}
}
