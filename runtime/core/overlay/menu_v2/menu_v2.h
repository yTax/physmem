#pragma once
#include "imgui.h"
#include <cmath>
#include <core/overlay/menu/helpers/image.h>
#include <core/overlay/menu/headers/fonts.h>
#include <core/overlay/menu/data/logo.h>
#include <core/overlay/menu/data/fonts.h>
#include <core/overlay/menu/sections/fonts_shared.h>
#include <core/overlay/menu/headers/widgets.h>
#include <core/overlay/menu/headers/functions.h>
#include <core/game/features/settings.h>
#include <core/overlay/monitors.h>
#include <core/game/features/exploits/exploits_actions.h>
#include <core/overlay/menu/sections/lists.h>
#include <core/overlay/menu/sections/locations.h>
#include <core/overlay/menu/sections/configs.h>
#include <core/overlay/menu/sections/friend_helper.h>
#include <core/overlay/menu/sections/handling_editor.h>
#include <core/overlay/menu/widgets/value_popup.h>
#include <core/overlay/menu_v2/themes.h>

namespace menu_v2
{
	namespace tokens
	{
		inline ImU32 page        = IM_COL32( 15,  15,  17, 255);
		inline ImU32 menu_bg     = IM_COL32( 15,  15,  17, 255);
		inline ImU32 sidebar_bg  = IM_COL32( 12,  12,  14, 255);
		inline ImU32 panel_bg    = IM_COL32( 21,  21,  24, 255);
		inline ImU32 control_bg  = IM_COL32( 28,  28,  32, 255);
		inline ImU32 hover_bg    = IM_COL32( 36,  36,  41, 255);
		inline ImU32 border      = IM_COL32(255, 255, 255,  14);
		inline ImU32 border_hov  = IM_COL32(255, 255, 255,  34);
		inline ImU32 hairline    = IM_COL32(255, 255, 255,   9);
		inline ImU32 t1          = IM_COL32(238, 239, 243, 255);
		inline ImU32 t2          = IM_COL32(150, 152, 160, 255);
		inline ImU32 t3          = IM_COL32( 98, 100, 108, 255);
		inline ImU32 active_row  = IM_COL32(255, 255, 255,  10);
		inline ImU32 ok          = IM_COL32( 74, 222, 128, 255);
		inline ImU32 accent      = IM_COL32(128, 112, 248, 255);
		inline ImU32 on_accent   = IM_COL32(255, 255, 255, 255);
	}

	inline auto apply_theme() -> void
	{
		ImVec4 acc(0.502f, 0.439f, 0.973f, 1.f);
		{
			static color_edit_t* accent_opt = nullptr;
			if (!accent_opt) accent_opt = cfg->fill<color_edit_t>("Menu Accent Color##color");
			if (accent_opt)
				acc = ImVec4(accent_opt->color[0], accent_opt->color[1], accent_opt->color[2], 1.f);
		}

		const float lum   = 0.2126f * acc.x + 0.7152f * acc.y + 0.0722f * acc.z;
		const bool  light = lum > 0.62f;

		tokens::accent    = ImGui::ColorConvertFloat4ToU32(acc);
		tokens::on_accent = light ? tokens::page : IM_COL32(255, 255, 255, 255);

		clr->accent    = ImColor(acc);
		clr->on_accent = light ? ImColor(tokens::page) : ImColor(255, 255, 255, 255);

		clr->window.background      = ImColor(21, 21, 24);
		clr->window.sub_background  = ImColor(18, 18, 20);
		clr->window.stroke          = ImColor(34, 34, 39);
		clr->window.section         = ImColor(28, 28, 32);

		clr->widgets.background     = ImColor(28, 28, 32);
		clr->widgets.sub_background = ImColor(38, 38, 43);
		clr->widgets.text           = ImColor(238, 239, 243);
		clr->widgets.text_inactive  = ImColor(158, 160, 168);
		clr->widgets.stroke         = ImColor(40, 40, 45);
		clr->widgets.sub_stroke     = ImColor(56, 56, 62);
	}

	namespace dims_base
	{
		constexpr float menu_w     = 950.f;
		constexpr float menu_h     = 580.f;
		constexpr float radius     = 12.f;

		constexpr float side_w     = 216.f;
		constexpr float side_pad   = 12.f;
		constexpr float brand_h    = 68.f;
		constexpr float search_h   = 34.f;
		constexpr float cat_h      = 24.f;
		constexpr float row_h      = 36.f;
		constexpr float row_gap    = 2.f;
		constexpr float group_gap  = 10.f;
		constexpr float user_h     = 62.f;

		constexpr float topbar_h   = 76.f;
		constexpr float bar_pad_x  = 16.f;
		constexpr float tab_h      = 34.f;
		constexpr float tab_pad    = 14.f;
		constexpr float tab_gap    = 2.f;
		constexpr float tab_icon   = 13.f;
		constexpr float iconbtn    = 32.f;

		constexpr float content_pad = 14.f;

		constexpr float font_brand = 16.f;
		constexpr float font_label = 14.f;
		constexpr float font_small = 12.f;
		constexpr float font_cat   = 11.f;
	}

	namespace dims
	{
		inline float menu_w      = dims_base::menu_w;
		inline float menu_h      = dims_base::menu_h;
		inline float radius      = dims_base::radius;
		inline float side_w      = dims_base::side_w;
		inline float side_pad    = dims_base::side_pad;
		inline float brand_h     = dims_base::brand_h;
		inline float search_h    = dims_base::search_h;
		inline float cat_h       = dims_base::cat_h;
		inline float row_h       = dims_base::row_h;
		inline float row_gap     = dims_base::row_gap;
		inline float group_gap   = dims_base::group_gap;
		inline float user_h      = dims_base::user_h;
		inline float topbar_h    = dims_base::topbar_h;
		inline float bar_pad_x   = dims_base::bar_pad_x;
		inline float tab_h       = dims_base::tab_h;
		inline float tab_pad     = dims_base::tab_pad;
		inline float tab_gap     = dims_base::tab_gap;
		inline float tab_icon    = dims_base::tab_icon;
		inline float iconbtn     = dims_base::iconbtn;
		inline float content_pad = dims_base::content_pad;
		inline float font_brand  = dims_base::font_brand;
		inline float font_label  = dims_base::font_label;
		inline float font_small  = dims_base::font_small;
		inline float font_cat    = dims_base::font_cat;

		constexpr float bar_dur_ms = 240.f;
		constexpr float sub_dur_ms = 180.f;
		constexpr int   max_subs   = 10;

		inline auto apply_scale(float s) -> void
		{
			menu_w      = dims_base::menu_w      * s;
			menu_h      = dims_base::menu_h      * s;
			radius      = dims_base::radius      * s;
			side_w      = dims_base::side_w      * s;
			side_pad    = dims_base::side_pad    * s;
			brand_h     = dims_base::brand_h     * s;
			search_h    = dims_base::search_h    * s;
			cat_h       = dims_base::cat_h       * s;
			row_h       = dims_base::row_h       * s;
			row_gap     = dims_base::row_gap     * s;
			group_gap   = dims_base::group_gap   * s;
			user_h      = dims_base::user_h      * s;
			topbar_h    = dims_base::topbar_h    * s;
			bar_pad_x   = dims_base::bar_pad_x   * s;
			tab_h       = dims_base::tab_h       * s;
			tab_pad     = dims_base::tab_pad     * s;
			tab_gap     = dims_base::tab_gap     * s;
			tab_icon    = dims_base::tab_icon    * s;
			iconbtn     = dims_base::iconbtn     * s;
			content_pad = dims_base::content_pad * s;
			font_brand  = dims_base::font_brand  * s;
			font_label  = dims_base::font_label  * s;
			font_small  = dims_base::font_small  * s;
			font_cat    = dims_base::font_cat    * s;
		}
	}

	namespace state
	{
		inline float scale = 1.f;

		inline int   active_idx = 0;
		inline bool  close_request = false;

		inline ImTextureID logo_tex = nullptr;

		inline ImVec2 pos_offset     = ImVec2(0.f, 0.f);
		inline bool   dragging       = false;
		inline ImVec2 drag_start_mp  = ImVec2(0.f, 0.f);
		inline ImVec2 drag_start_off = ImVec2(0.f, 0.f);

		inline float bar_y_from    = 0.f;
		inline float bar_y_to      = 0.f;
		inline float bar_y_t       = 1.f;
		inline float bar_y_display = 0.f;
		inline int   bar_last_idx  = -1;

		inline float row_hover[16] = {};
		inline float row_active[16] = {};
		inline int   screen_tab    = 8;

		inline float sub_from[dims::max_subs]    = {};
		inline float sub_to[dims::max_subs]      = {};
		inline float sub_t[dims::max_subs]       = {};
		inline float sub_display[dims::max_subs] = {};
		inline int   active_sub_idx = 0;
		inline int   sub_last_main  = -1;
		inline bool  sub_open       = false;
		inline float sub_open_a     = 0.f;
		inline float sub_combo_hov  = 0.f;
		inline ImRect sub_combo_rect = ImRect(0.f, 0.f, 0.f, 0.f);

		inline int   display_main  = 0;
		inline int   display_sub   = 0;
		inline float swap_phase    = 1.f;
		inline bool  swap_out_mode = false;

		inline char  search_buf[128]  = {};
		inline int   search_len       = 0;
		inline bool  search_active    = false;
		inline float search_focus     = 0.f;
		inline float search_cursor_t  = 0.f;
		inline float search_popup_a   = 0.f;

		inline float btn_hover[4] = {};


		inline float fps_ema = 0.f;
	}

	struct nav_item { ui::icon ic; const char* label; };

	inline const nav_item items[] = {
		{ ui::icon::mouse_f,   "Legitbot"  },
		{ ui::icon::glasses_f, "Visuals"   },
		{ ui::icon::users_f,   "Lists"     },
		{ ui::icon::bomb_f,    "Exploits"  },
		{ ui::icon::map_pin_f, "Locations" },
		{ ui::icon::folder_f,  "Configs"   },
		{ ui::icon::gear_f,    "Settings"  },
		{ ui::icon::none,      "" },
	};
	constexpr int items_count = int(sizeof(items) / sizeof(items[0]));

	struct sub_item { ui::icon ic; const char* label; const char* desc; };

	inline const sub_item legitbot_subs[] = {
		{ ui::icon::target,  "Aimbot",     "Automatic aim assistance"                 },
		{ ui::icon::pointer, "Silent Aim", "Redirects bullets without moving the view" },
		{ ui::icon::zap,     "Triggerbot", "Fires when the crosshair is on a target"  },
	};
	inline const sub_item visuals_subs[] = {
		{ ui::icon::users, "Players",  "Player and NPC visuals" },
		{ ui::icon::car,   "Vehicles", "Vehicle visuals"        },
	};
	inline const sub_item lists_subs[] = {
		{ ui::icon::users,     "Players",  "Nearby players and actions"  },
		{ ui::icon::car,       "Vehicles", "Nearby vehicles and actions" },
		{ ui::icon::user_plus, "Friends",  "Friend helper and proximity" },
	};
	inline const sub_item exploits_subs[] = {
		{ ui::icon::user,  "Player",  "Player exploits"  },
		{ ui::icon::car,   "Vehicle", "Vehicle exploits" },
		{ ui::icon::gun,   "Weapon",  "Weapon exploits"  },
	};
	inline const sub_item locations_subs[] = {
		{ ui::icon::send,     "Teleport", "Teleport presets"     },
		{ ui::icon::bookmark, "Saved",    "Your saved locations" },
	};
	inline const sub_item settings_subs[] = {
		{ ui::icon::sliders, "General", "Overlay and menu settings" },
		{ ui::icon::type,    "ESP",     "ESP font and rendering"    },
	};
	inline const sub_item configs_subs[] = {
		{ ui::icon::folder, "Profiles", "Save and load profiles" },
	};
	inline const sub_item unused_subs[] = {
		{ ui::icon::none, "", "" },
	};

	struct main_subs { const sub_item* items; int count; };
	inline const main_subs subs_table[] = {
		{ legitbot_subs,  int(sizeof(legitbot_subs)  / sizeof(sub_item)) },
		{ visuals_subs,   int(sizeof(visuals_subs)   / sizeof(sub_item)) },
		{ lists_subs,     int(sizeof(lists_subs)     / sizeof(sub_item)) },
		{ exploits_subs,  int(sizeof(exploits_subs)  / sizeof(sub_item)) },
		{ locations_subs, int(sizeof(locations_subs) / sizeof(sub_item)) },
		{ configs_subs,   int(sizeof(configs_subs)   / sizeof(sub_item)) },
		{ settings_subs,  int(sizeof(settings_subs)  / sizeof(sub_item)) },
		{ unused_subs,    0 },
	};

	inline float ease_out_cubic(float t)
	{
		const float u = 1.f - t;
		return 1.f - u * u * u;
	}

	inline auto username_cached() -> const std::string&
	{
		static std::string s;
		static bool done = false;
		if (!done)
		{
			done = true;
			wchar_t wbuf[256] = {};
			DWORD   sz        = (DWORD)(sizeof(wbuf) / sizeof(wbuf[0]));
			s = "Guest";
			if (GetUserNameW(wbuf, &sz) && sz > 1)
			{
				int need = WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, nullptr, 0, nullptr, nullptr);
				if (need > 1)
				{
					std::string out((size_t)need - 1, char(0));
					WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, out.data(), need, nullptr, nullptr);
					s = out;
				}
			}
		}
		return s;
	}

	inline ImU32 with_alpha_f(ImU32 base, float a)
	{
		ImU32 base_a = (base >> 24) & 0xFFu;
		ImU32 out    = ImU32(ImClamp(a, 0.f, 1.f) * float(base_a));
		return (base & 0x00FFFFFFu) | (out << 24);
	}

	inline ImU32 lerp_col(ImU32 a, ImU32 b, float t)
	{
		return theme::fx::lerp(a, b, t);
	}

	inline void tracked_text(ImDrawList* dl, ImFont* fnt, float sz, ImVec2 pos, ImU32 col, const char* text, float track)
	{
		float x = pos.x;
		for (const char* c = text; *c; ++c)
		{
			char s1[2] = { *c, 0 };
			dl->AddText(fnt, sz, ImVec2(IM_FLOOR(x), pos.y), col, s1);
			x += fnt->CalcTextSizeA(sz, FLT_MAX, 0.f, s1).x + track;
		}
	}

	inline float tracked_width(ImFont* fnt, float sz, const char* text, float track)
	{
		float w = 0.f;
		for (const char* c = text; *c; ++c)
		{
			char s1[2] = { *c, 0 };
			w += fnt->CalcTextSizeA(sz, FLT_MAX, 0.f, s1).x + (c[1] ? track : 0.f);
		}
		return w;
	}

	inline auto sync_scale() -> void
	{
		apply_theme();

		static int scale_applied_pct = -1;
		const int pct = 100;
		if (pct == scale_applied_pct) return;

		float s = (float)pct / 100.f;
		state::scale = s;
		dims::apply_scale(s);
		(void)font->get(ui_font_bold_data, dims::font_brand);
		(void)font->get(ui_font_data, dims::font_label);
		(void)font->get(ui_font_data, dims::font_small);
		(void)font->get(ui_font_bold_data, dims::font_cat);
		scale_applied_pct = pct;
	}

	inline void caption(const char* text)
	{
		ImDrawList* dl  = gui->window_drawlist();
		ImFont*     fnt = font->get(ui_font_bold_data, 11);
		const float  w  = ImGui::GetContentRegionAvail().x;
		const float  h  = SCALE(22.f);
		const ImVec2 c  = ImGui::GetCursorScreenPos();
		ImGui::Dummy(ImVec2(w, h));
		if (!fnt) return;
		const float  track = SCALE(1.2f);
		const float  tw    = tracked_width(fnt, fnt->FontSize, text, track);
		const float  cy    = c.y + h * 0.5f;
		tracked_text(dl, fnt, fnt->FontSize, ImVec2(c.x + SCALE(2.f), IM_FLOOR(cy - fnt->FontSize * 0.5f)), draw->get_clr(clr->widgets.text_inactive), text, track);
		dl->AddLine(ImVec2(c.x + SCALE(2.f) + tw + SCALE(10.f), IM_FLOOR(cy) + 0.5f), ImVec2(c.x + w, IM_FLOOR(cy) + 0.5f), draw->get_clr(clr->window.stroke), SCALE(1.f));
	}

	inline void label_row(const char* label, float right_slot_w, ImRect* out_slot)
	{
		ImFont* fnt = font->get(ui_font_data, 15);
		const float  panel_w = ImGui::GetContentRegionAvail().x;
		const float  row_h   = SCALE(elements->checkbox.height);
		const ImVec2 cur     = ImGui::GetCursorScreenPos();

		ImGui::Dummy(ImVec2(panel_w, row_h));

		::draw->text_clipped(gui->window_drawlist(), fnt,
			ImVec2(cur.x + SCALE(2.f), cur.y), ImVec2(cur.x + panel_w - right_slot_w - SCALE(8.f), cur.y + row_h),
			::draw->get_clr(clr->widgets.text), label, NULL, NULL, ImVec2(0.f, 0.5f));

		if (out_slot)
			*out_slot = ImRect(ImVec2(cur.x + panel_w - right_slot_w, cur.y), ImVec2(cur.x + panel_w, cur.y + row_h));
	}

	inline void accent_row()
	{
		ImRect slot;
		label_row("Accent Color", SCALE(elements->checkbox.add_size), &slot);
		var->gui.color_edit_rect = ImRect(ImVec2(slot.Min.x - SCALE(3.f), slot.Min.y), ImVec2(slot.Max.x - SCALE(3.f), slot.Max.y));
		widgets->color_edit("Menu Accent Color##color");
	}

	inline void key_row(const char* label, const char* key_id, const char* cfg_name)
	{
		const float bind_w = SCALE(110.f);
		const float bind_h = SCALE(elements->keybind.height);
		ImRect slot;
		label_row(label, bind_w, &slot);
		const ImVec2 after_row = ImGui::GetCursorScreenPos();

		ImGui::SetCursorScreenPos(ImVec2(slot.Min.x, IM_FLOOR(slot.GetCenter().y - bind_h * 0.5f)));
		if (auto* c = cfg->fill<checkbox_t>(cfg_name))
			widgets->key_select(key_id, &c->key_data.key);

		ImGui::SetCursorScreenPos(after_row);
	}

	inline void two_panels(const char* left_id, void (*left)(), const char* right_id, void (*right)())
	{
		gui->begin_group();
		{
			widgets->begin_child(left_id);
			left();
			widgets->end_child();
		}
		gui->end_group();

		gui->sameline(0.f, SCALE(elements->content.spacing.x));

		gui->begin_group();
		{
			widgets->begin_child(right_id);
			right();
			widgets->end_child();
		}
		gui->end_group();
	}

	inline void render_content(float dt_ms, float fx_s)
	{
		int main = state::display_main;
		int sub  = state::display_sub;

		switch (main)
		{
		case 0:
			switch (sub)
			{
			case 0:
				two_panels("legit_aimbot_left", []
				{
					widgets->checkbox("Aimbot");
					widgets->checkbox("Smooth##ab");
					if (settings::aimbot::smooth())
					{
						widgets->dropdown("Aim Style##ab");
						widgets->slider_int("Smooth Horizontal##ab");
						widgets->slider_int("Smooth Vertical##ab");
						widgets->slider_int("Aim Speed##ab");
					}
					widgets->checkbox("Roll Aim Boost##ab");
					if (settings::aimbot::roll_aim_boost())
						widgets->slider_float("Roll Boost Multiplier##ab");
					widgets->checkbox("Sticky Aim##ab");
					widgets->checkbox("Show FOV##ab");
					widgets->color_edit("Show FOV##ab_color");
					widgets->checkbox("Show Line##ab");
					widgets->color_edit("Show Line##ab_color");
				},
				"legit_aimbot_right", []
				{
					widgets->slider_float("FOV X##ab");
					widgets->slider_float("FOV Y##ab");
					widgets->slider_float("Max Distance##ab");
					widgets->dropdown("Hitbox##ab");
					if (settings::aimbot::hitbox() == 4)
						widgets->multi_dropdown("Closest Bones##ab");
					widgets->dropdown("Target Selection##ab");
					widgets->multi_dropdown("Targets##ab");
					widgets->checkbox("Visible Check##ab");
					widgets->checkbox("Respect Weapon Range##ab");
				});
				break;
			case 1:
				two_panels("legit_silent_left", []
				{
					widgets->checkbox("Silent Aim");
					widgets->checkbox("Magic Bullet");
					widgets->checkbox("Instant Hit##silent");
					widgets->checkbox("Prediction");
					widgets->checkbox("Target Lock");
					widgets->checkbox("Target Wheels");
					widgets->dropdown_cog("Target Wheels##mode");
					widgets->slider_int("Miss Chance");
					widgets->checkbox("Show FOV");
					widgets->color_edit("Show FOV##color");
					widgets->checkbox("Aim Line");
					widgets->color_edit("Aim Line##color");
				},
				"legit_silent_right", []
				{
					widgets->slider_float("FOV X");
					widgets->slider_float("FOV Y");
					widgets->slider_float("Max Distance");
					widgets->dropdown("Hitbox");
					if (settings::silent::hitbox() == 4)
						widgets->multi_dropdown("Closest Bones");
					widgets->multi_dropdown("Targets##silent");
					widgets->checkbox("Visible Check##silent");
					widgets->checkbox("Respect Weapon Range");
				});
				break;
			case 2:
				two_panels("legit_trigger_left", []
				{
					widgets->checkbox("Triggerbot");
					widgets->dropdown("Fire Mode##trig");
					if (settings::trigger::fire_mode() == 1)
						widgets->slider_int("Shot Interval##trig");
					widgets->checkbox("Random Delay##trig");
					if (settings::trigger::random_delay_enabled())
					{
						widgets->slider_int("Delay Min##trig");
						widgets->slider_int("Delay Max##trig");
					}
					else
					{
						widgets->slider_int("Delay##trig");
					}
					widgets->slider_int("Shot Count##trig");
					widgets->checkbox("Head Only##trig");
				},
				"legit_trigger_right", []
				{
					widgets->slider_float("Max Distance##trig");
					widgets->slider_float("Max Target Speed##trig");
					widgets->multi_dropdown("Targets##trig");
					widgets->checkbox("Visible Check##trig");
					widgets->checkbox("Respect Range##trig");
					widgets->checkbox("Skip In Vehicle##trig");
				});
				break;
			}
			break;
		case 1:
			switch (sub)
			{
			case 0:
				two_panels("esp_peds_left", []
				{
					widgets->checkbox("Enable Visuals");
					widgets->slider_float("Render Distance");
					widgets->multi_dropdown("Targets##esp");
					widgets->color_edit("Show Friends##color");
					widgets->checkbox("Visible Check##esp");
					widgets->checkbox("Show Flags");
					widgets->color_edit("Show Flags##color");
					widgets->checkbox("Enable View Angle");
					widgets->color_edit("Enable View Angle##color");
					widgets->checkbox("Spectator List");
					widgets->checkbox("Radar##radar", []() {
						widgets->slider_float("Radar Size##radar");
						widgets->slider_float("Radar Range##radar");
						widgets->checkbox("Radar Rotate##radar");
						widgets->checkbox("Radar Show Peds##radar");
						widgets->checkbox("Radar Show Names##radar");
					});
					widgets->checkbox("Target RGB");
				},
				"esp_peds_right", []
				{
					widgets->checkbox("Enable Box");
					widgets->color_edit("Enable Box##vis");
					widgets->color_edit("Enable Box##invis");
					widgets->box_style_cog("Enable Box##style", "Enable Box##fill");

					widgets->checkbox("Enable Skeleton");
					widgets->color_edit("Enable Skeleton##vis");
					widgets->color_edit("Enable Skeleton##invis");

					widgets->checkbox("Enable Head Circle");
					widgets->color_edit("Enable Head Circle##vis");
					widgets->color_edit("Enable Head Circle##invis");
					widgets->head_circle_cog("Head Circle Style", "Head Circle Size", "Head Circle Thickness");


					widgets->checkbox("Enable Name");
					widgets->color_position_dual("Enable Name");

					widgets->checkbox("Enable Health");
					widgets->color_position("Health Position");

					widgets->checkbox("Enable Armor");
					widgets->color_position("Armor Position");

					widgets->checkbox("Enable Weapon");
					widgets->color_position_dual("Enable Weapon", "Hide Unarmed");
					widgets->dropdown("Enable Weapon##display");
					widgets->checkbox("Hide Unarmed");
					if (settings::esp::weapon_display() == 0)
						widgets->slider_float("Weapon Icon Size");

					widgets->checkbox("Enable Distance");
					widgets->color_position_dual("Enable Distance");
				});
				break;
			case 1:
				two_panels("esp_vehicles_left", []
				{
					widgets->checkbox("Enable Vehicle ESP");
					widgets->slider_float("Vehicle Render Distance");
					widgets->checkbox("Only Unoccupied");

					widgets->checkbox("Enable Vehicle Box");
					widgets->color_edit("Enable Vehicle Box##color");
					if (settings::vehicle_esp::box())
						widgets->dropdown("Vehicle Box Style");

					widgets->checkbox("Enable Vehicle Marker");
					widgets->color_edit("Enable Vehicle Marker##color");
					widgets->slider_float_cog("Vehicle Marker Size");

					widgets->checkbox("Enable Vehicle Skeleton");
					widgets->color_edit("Enable Vehicle Skeleton##color");

					widgets->checkbox("Enable Vehicle Wheels");
					widgets->slider_float_cog("Vehicle Wheels Radius");

					widgets->checkbox("Enable Vehicle Health");
					widgets->color_position("Enable Vehicle Health");
				},
				"esp_vehicles_right", []
				{
					widgets->checkbox("Enable Vehicle Name");
					widgets->color_edit("Enable Vehicle Name##color");

					widgets->checkbox("Enable Vehicle Distance");
					widgets->color_edit("Enable Vehicle Distance##color");

					widgets->checkbox("Enable Vehicle Speed");
					widgets->color_edit("Enable Vehicle Speed##color");

					widgets->checkbox("Enable Vehicle Plate");
					widgets->color_edit("Enable Vehicle Plate##color");

					widgets->checkbox("Enable Vehicle Driver");
					widgets->checkbox("Enable Vehicle Lock State");
				});
				break;
			}
			break;
		case 2:
			switch (sub)
			{
			case 0: sections::lists::render_panels();          break;
			case 1: sections::lists::render_panels_vehicles(); break;
			case 2: sections::friend_helper::render_panels();  break;
			}
			break;
		case 3:
			switch (sub)
			{
			case 0:
				two_panels("exploits_player_left", []
				{
					widgets->checkbox("God Mode##xp");
					widgets->checkbox("Anti HS##xp", []() {
						widgets->checkbox("Clear Others##antihs_xp");
					});
					widgets->checkbox("Bubble##xp", []() {
						widgets->checkbox("Clear Others##bubble_xp");
					});
					widgets->checkbox("Invisible##xp");
					widgets->checkbox("Desync##xp");
					widgets->checkbox("Fake Lag##xp");
					widgets->slider_int("Fake Lag Ms##xp");
					widgets->checkbox("Friend Protect##xp");
					widgets->checkbox("Solo Session##xp");
				},
				"exploits_player_right", []
				{
					if (widgets->button("TP to Waypoint##xp").value_changed)
						if (auto fn = features::exploits::actions::tp_to_waypoint) fn();
					widgets->checkbox("Auto TP to Waypoint##xp");
					widgets->checkbox("NoClip##xp");
					widgets->slider_float("NoClip Speed##xp");
					widgets->dropdown("NoClip Modifier##xp");
					widgets->checkbox("Fast Run##xp");
					widgets->slider_float_cog("Fast Run Speed##xp");
					widgets->checkbox("No Collision##xp");
					widgets->checkbox("Infinite Combat Roll##xp");
					widgets->checkbox("No Ragdoll##xp");
					widgets->checkbox("Infinite Stamina##xp");
					widgets->checkbox("Anti Speedboost##xp");
					widgets->checkbox("Anti Peek##xp", []() {
						widgets->slider_float("Range##anti_peek");
						widgets->dropdown("##anti_peek_mode");
					});
				});
				break;
			case 1:
				two_panels("exploits_vehicle_left", []
				{
					widgets->checkbox("Vehicle God Mode##xp");
					widgets->checkbox("Seat Belt##xp");
					widgets->checkbox("Don't Fall Off##xp");
					widgets->checkbox("Tyres Don't Burst##xp");
					widgets->checkbox("Super Handling##xp");
					widgets->checkbox("Horn Boost##xp");
					widgets->slider_float("Horn Boost Speed##xp");
					widgets->checkbox("Unlock All Nearby##xp");
					widgets->checkbox("Lock All Nearby##xp");

					if (widgets->button_keybind("Fix Vehicle", "Fix Vehicle Bind##xp").value_changed)
						if (auto fn = features::exploits::actions::fix_current_vehicle) fn();
				},
				"exploits_vehicle_right", []
				{
					widgets->checkbox("Vehicle Custom Color##xp");
					widgets->color_edit("Primary Color##xp");
					widgets->color_edit("Secondary Color##xp");
					widgets->checkbox("Vehicle Rainbow##xp");
					widgets->slider_float("Rainbow Speed##xp");

					if (widgets->button("Edit Handling##xp").value_changed)
						features::exploits::actions::handling_popup_open = true;
				});
				break;
			case 2:
				two_panels("exploits_weapon_left", []
				{
					widgets->checkbox("No Recoil##xp");
					widgets->checkbox("No Spread##xp");
					widgets->checkbox("Rapid Fire##xp");
					widgets->checkbox("Double Damage##xp");
					widgets->checkbox("Infinite Range##xp");
					widgets->checkbox("Infinite Ammo##xp");
					widgets->checkbox("No Reload##xp");
					widgets->checkbox("Unlock Actions##xp");
				},
				"exploits_weapon_right", []
				{
					widgets->checkbox("Edit Weapon Size##xp");
					widgets->slider_float("Weapon Size##xp");

					widgets->slider_int("Ammo Amount##xp");
					if (widgets->button("Add Ammo##xp").value_changed)
						if (auto fn = features::exploits::actions::add_ammo)
							fn(settings::exploits::ammo_amount());
				});
				break;
			}
			break;
		case 4:
			switch (sub)
			{
			case 0: sections::locations::render_locations(); break;
			case 1: sections::locations::render_saved();     break;
			}
			break;
		case 6:
			switch (sub)
			{
			case 0:
				two_panels("config_general_left", []
				{
					widgets->checkbox("Stream Proof");
					if (settings::misc::stream_proof())
						widgets->checkbox("Show Cursor In Captures");
					if (settings::misc::stream_proof())
						widgets->checkbox("Keybind List");
					{
						auto mons = ::overlay::monitors::list();
						if (auto* d = cfg->fill<dropdown_t>("Projector Monitor"))
						{
							d->items.clear();
							if (mons.empty()) d->items.push_back("Default");
							else for (size_t i = 0; i < mons.size(); ++i)
							{
								char buf[64];
								std::snprintf(buf, sizeof buf, "Monitor %zu%s",
									i + 1, mons[i].primary ? " (Primary)" : "");
								d->items.push_back(buf);
							}
							if (d->callback < 0) d->callback = 0;
							if (d->callback >= (int)d->items.size()) d->callback = 0;
						}
					}
					widgets->checkbox("Projector");
					widgets->dropdown("Projector Monitor");
					widgets->checkbox("Projector Cursor");
					if (settings::misc::projector_enabled())
						widgets->checkbox("Overlay On Projector");
					widgets->checkbox("VSync");
					widgets->slider_int("Max FPS");
					ImGui::Dummy(ImVec2(0.f, SCALE(4.f)));
					if (widgets->button("Unload").value_changed)
						if (auto fn = features::exploits::actions::hard_unload) fn();
				},
				"config_general_right", []
				{
					accent_row();
					key_row("Menu Key",  "##menu_key_bind",  "Menu Key");
					key_row("Panic Key", "##panic_key_bind", "Panic Key");
				});
				break;
			case 1:
			{
				gui->begin_group();
				{
					widgets->begin_child("config_esp_font_left");
					{
						widgets->dropdown    ("ESP Font");
						widgets->slider_float("ESP Font Size");
						widgets->checkbox    ("ESP Font Outline");
						if (settings::esp::font_outline())
						{
							widgets->color_edit  ("ESP Font Outline##color");
							widgets->slider_float("ESP Font Outline Thickness");
						}
						widgets->slider_float("Skeleton Thickness");
					}
					widgets->end_child();
				}
				gui->end_group();
				break;
			}
			}
			break;
		case 5:
			switch (sub)
			{
			case 0: sections::configs::render_panels(); break;
			}
			break;
		}
	}

	inline bool icon_button(ImDrawList* dl, ImVec2 tl, float sz, float& hover, float dt_ms, bool active = false)
	{
		const ImVec2 br(tl.x + sz, tl.y + sz);
		const bool   hov = ImGui::IsMouseHoveringRect(tl, br, false);
		hover += ((hov || active ? 1.f : 0.f) - hover) * (1.f - std::exp(-dt_ms * 0.02f));
		if (hover > 0.01f)
			dl->AddRectFilled(tl, br, with_alpha_f(tokens::hover_bg, hover), sz * 0.25f);
		if (active)
			dl->AddRect(tl, br, tokens::border, sz * 0.25f);
		return hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
	}

	inline void render_sub_popup(ImDrawList* dl, ImVec2 br, float dt_ms, float fx_s)
	{
		const int       main_idx   = state::active_idx;
		const sub_item* subs       = subs_table[main_idx].items;
		const int       subs_count = ImMin(subs_table[main_idx].count, dims::max_subs);

		if (state::search_active || subs_count <= 0)
			state::sub_open = false;

		const float target_a = state::sub_open ? 1.f : 0.f;
		const float dur_ms   = state::sub_open ? 200.f : 140.f;
		const float step     = dt_ms / dur_ms;
		if      (state::sub_open_a < target_a) state::sub_open_a = ImMin(target_a, state::sub_open_a + step);
		else if (state::sub_open_a > target_a) state::sub_open_a = ImMax(target_a, state::sub_open_a - step);

		if (state::sub_open_a <= 0.001f)
		{
			for (int k = 0; k < dims::max_subs; ++k)
				state::sub_display[k] = 0.f;
			return;
		}

		ImFont* fnt_lbl = font->get(ui_font_data, dims::font_label);

		const float ease  = ease_out_cubic(state::sub_open_a);
		const float row_h = 32.f * fx_s;
		const float pad   = 4.f * fx_s;
		const float r     = 8.f * fx_s;

		const ImRect& cb = state::sub_combo_rect;
		const float   w  = cb.GetWidth();
		const float   h  = pad * 2.f + row_h * float(subs_count) + (float(subs_count) - 1.f) * 2.f * fx_s;

		const ImVec2 p_tl(cb.Min.x, cb.Max.y + 6.f * fx_s - (1.f - ease) * 6.f * fx_s);
		const ImVec2 p_br(p_tl.x + w, ImMin(br.y - 8.f * fx_s, p_tl.y + h));

		const bool click_now = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
		const bool in_pop    = ImGui::IsMouseHoveringRect(p_tl, p_br, false);
		const bool in_combo  = ImGui::IsMouseHoveringRect(cb.Min, cb.Max, false);
		if (click_now && state::sub_open && !in_pop && !in_combo)
			state::sub_open = false;

		ImGui::SetNextWindowPos(p_tl);
		ImGui::SetNextWindowSize(ImVec2(w, p_br.y - p_tl.y));
		if (state::sub_open)
			ImGui::SetNextWindowFocus();
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 0));
		const ImGuiWindowFlags extra = state::sub_open ? 0 : ImGuiWindowFlags_NoInputs;
		ImGui::Begin("##mv2_sub_popup", nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings |
			ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground | extra);
		ImGui::End();
		ImGui::PopStyleColor();
		ImGui::PopStyleVar(2);

		dl->AddRectFilled(p_tl, p_br, with_alpha_f(tokens::control_bg, ease), r);
		dl->AddRect(p_tl, p_br, with_alpha_f(tokens::border_hov, ease), r);

		dl->PushClipRect(p_tl, p_br, true);

		float ry = p_tl.y + pad;
		for (int i = 0; i < subs_count; ++i)
		{
			const ImVec2 r_tl(p_tl.x + pad, ry);
			const ImVec2 r_br(p_br.x - pad, ry + row_h);

			const bool active = (i == state::active_sub_idx);
			const bool hov    = state::sub_open && ImGui::IsMouseHoveringRect(r_tl, r_br, false);

			if (hov && click_now)
			{
				state::active_sub_idx = i;
				state::sub_open       = false;
			}

			state::sub_display[i] += ((hov ? 1.f : 0.f) - state::sub_display[i]) * (1.f - std::exp(-dt_ms * 0.02f));

			const float d = state::sub_display[i];
			if (d > 0.01f)
				dl->AddRectFilled(r_tl, r_br, with_alpha_f(tokens::hover_bg, d * ease), r * 0.75f);

			const float k_ = ImMax(d, active ? 1.f : 0.f);
			const float cy = ry + row_h * 0.5f;

			if (fnt_lbl)
			{
				const ImVec2 ls = fnt_lbl->CalcTextSizeA(fnt_lbl->FontSize, FLT_MAX, 0.f, subs[i].label);
				dl->AddText(fnt_lbl, fnt_lbl->FontSize, ImVec2(IM_FLOOR(r_tl.x + 12.f * fx_s), IM_FLOOR(cy - ls.y * 0.5f)), with_alpha_f(lerp_col(tokens::t2, tokens::t1, k_), ease), subs[i].label);
			}

			if (active)
				dl->AddCircleFilled(ImVec2(r_br.x - 14.f * fx_s, cy), 3.f * fx_s, with_alpha_f(tokens::accent, ease), 12);

			ry += row_h + 2.f * fx_s;
		}

		dl->PopClipRect();
	}

	inline void render_search_popup(ImVec2 tl, ImVec2 br, ImRect search_rect, float dt_ms)
	{
		ImFont* fnt_wm  = font->get(ui_font_bold_data, 15);
		ImFont* fnt_lbl = font->get(ui_font_data, dims::font_label);
		ImFont* fnt_sm  = font->get(ui_font_data, dims::font_small);

		const float target_a = state::search_active ? 1.f : 0.f;
		const float dur_ms   = state::search_active ? 260.f : 180.f;
		const float step     = dt_ms / dur_ms;
		if      (state::search_popup_a < target_a) state::search_popup_a = ImMin(target_a, state::search_popup_a + step);
		else if (state::search_popup_a > target_a) state::search_popup_a = ImMax(target_a, state::search_popup_a - step);

		if (state::search_popup_a <= 0.001f) return;

		const float pa   = state::search_popup_a;
		const float ease = ease_out_cubic(pa);

		const ImVec2 pop_tl(tl.x + dims::side_w, tl.y + dims::topbar_h);
		const ImVec2 pop_br(br.x, br.y);
		const float  pop_w = pop_br.x - pop_tl.x;
		const float  pop_h = pop_br.y - pop_tl.y;

		const float slide_y = -(1.f - ease) * 10.f;

		const float card_pad = dims::content_pad;
		const float card_w   = pop_w - card_pad * 2.f;
		const float card_h   = pop_h - card_pad * 2.f;

		const ImVec2 card_tl(pop_tl.x + card_pad, pop_tl.y + card_pad + slide_y);
		const ImVec2 card_br(card_tl.x + card_w, card_tl.y + card_h);

		const bool click_now = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
		const bool in_card   = ImGui::IsMouseHoveringRect(card_tl, card_br, false);
		const bool in_search = ImGui::IsMouseHoveringRect(search_rect.Min, search_rect.Max, false);
		if (click_now && state::search_active && !in_card && !in_search)
			state::search_active = false;

		const float saved_var_alpha = var->style.alpha;
		var->style.alpha = ease;

		ImGuiStyle& s = ImGui::GetStyle();
		const float saved_scroll_sz = s.ScrollbarSize;
		const float saved_scroll_rd = s.ScrollbarRounding;
		s.ScrollbarSize     = 5.f;
		s.ScrollbarRounding = 999.f;
		const float saved_vs_sz = var->style.scrollbar_size;
		const float saved_vs_rd = var->style.scrollbar_rounding;
		var->style.scrollbar_size     = 3.f;
		var->style.scrollbar_rounding = 999.f;

		ImGui::SetNextWindowPos(pop_tl);
		ImGui::SetNextWindowSize(ImVec2(pop_w, pop_h));
		if (state::search_active)
			ImGui::SetNextWindowFocus();
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ease);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
		ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, int(150.f * ease)));
		const ImGuiWindowFlags pop_extra = state::search_active ? 0 : ImGuiWindowFlags_NoInputs;
		if (ImGui::Begin("##mv2_search_popup", nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings |
			ImGuiWindowFlags_NoNav | pop_extra))
		{
			ImDrawList* wdl = ImGui::GetWindowDrawList();

			wdl->AddRectFilled(card_tl, card_br, tokens::panel_bg, 10.f);
			wdl->AddRect(card_tl, card_br, IM_COL32(255, 255, 255, 20), 10.f, 0, 1.f);

			float cur_y = card_tl.y + 14.f;

			if (fnt_wm)
			{
				const char* hdr = state::search_len > 0 ? "Results" : "Search";
				const float hsz = fnt_wm->FontSize;
				const ImVec2 hs = fnt_wm->CalcTextSizeA(hsz, FLT_MAX, 0.f, hdr);
				wdl->AddText(fnt_wm, hsz, ImVec2(IM_FLOOR(card_tl.x + 18.f), IM_FLOOR(cur_y)), tokens::t1, hdr);

				if (fnt_sm && state::search_len > 0)
				{
					std::string q = state::search_buf;
					for (auto& ch : q) ch = (char)std::tolower((unsigned char)ch);
					int matches = 0;
					for (size_t i = 0; i < cfg->order.size(); ++i)
					{
						const std::string& name = cfg->order[i].first;
						size_t pp = name.find("##");
						if (pp != std::string::npos)
						{
							std::string suf = name.substr(pp);
							if (suf.find("color") != std::string::npos) continue;
							if (suf == "##vis" || suf == "##invis") continue;
							if (suf == "##style" || suf == "##fill" || suf == "##display" || suf == "##mode") continue;
						}
						std::string base = pp == std::string::npos ? name : name.substr(0, pp);
						std::string lname = base;
						for (auto& ch : lname) ch = (char)std::tolower((unsigned char)ch);
						if (lname.find(q) != std::string::npos) matches++;
					}
					char buf[32];
					std::snprintf(buf, sizeof(buf), "%d result%s", matches, matches == 1 ? "" : "s");
					const float csz = fnt_sm->FontSize;
					const ImVec2 cs = fnt_sm->CalcTextSizeA(csz, FLT_MAX, 0.f, buf);
					wdl->AddText(fnt_sm, csz, ImVec2(IM_FLOOR(card_br.x - 18.f - cs.x), IM_FLOOR(cur_y + (hs.y - cs.y) * 0.5f)), tokens::t3, buf);
				}

				cur_y += hs.y + 12.f;
			}

			wdl->AddLine(ImVec2(card_tl.x + 18.f, cur_y), ImVec2(card_br.x - 18.f, cur_y), tokens::hairline, 1.f);
			cur_y += 10.f;

			if (state::search_len == 0)
			{
				const float cy = cur_y + 54.f;
				ui::icon_draw(wdl, ui::icon::search, ImVec2(card_tl.x + card_w * 0.5f, cy), 30.f, with_alpha_f(tokens::t3, 0.9f), 2.f);
				if (fnt_lbl)
				{
					const char* hint = "Type to search across every option";
					const ImVec2 hs = fnt_lbl->CalcTextSizeA(fnt_lbl->FontSize, FLT_MAX, 0.f, hint);
					wdl->AddText(fnt_lbl, fnt_lbl->FontSize, ImVec2(IM_FLOOR(card_tl.x + card_w * 0.5f - hs.x * 0.5f), IM_FLOOR(cy + 28.f)), with_alpha_f(tokens::t2, 0.8f), hint);
				}
			}
			else
			{
				ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.f, 12.f));
				ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.f, 6.f));
				ImGui::SetCursorScreenPos(ImVec2(card_tl.x + 8.f, cur_y));
				ImGui::BeginChild("##search_scroll", ImVec2(card_w - 16.f, card_br.y - cur_y - 10.f), false,
					ImGuiWindowFlags_NoSavedSettings);
				{
					auto section_of = [](const std::string& full) -> const char* {
						size_t pp = full.find("##");
						if (pp != std::string::npos)
						{
							std::string s = full.substr(pp + 2);
							if (s == "ab")     return "Aimbot";
							if (s == "trig")   return "Trigger";
							if (s == "silent") return "Silent";
							if (s == "xp")     return "Exploits";
							if (s == "esp")    return "ESP";
						}
						static const char* silent_names[] = {
							"Silent Aim", "FOV X", "FOV Y", "Max Distance", "Miss Chance",
							"Hitbox", "Closest Bones", "Show FOV", "Aim Line", "Magic Bullet",
							"Visible Check", "Target Lock", "Target Wheels", "Prediction",
							"Respect Weapon Range", "Targets"
						};
						for (const char* n : silent_names)
							if (full == n) return "Silent";
						return "";
					};

					auto name_ptr = [](const std::string& key, int type) -> std::string* {
						switch (type) {
						case checkbox_type:       { auto* d = cfg->fill<checkbox_t>(key);       return d ? &d->name : nullptr; }
						case slider_int_type:     { auto* d = cfg->fill<slider_int_t>(key);     return d ? &d->name : nullptr; }
						case slider_float_type:   { auto* d = cfg->fill<slider_float_t>(key);   return d ? &d->name : nullptr; }
						case range_int_type:      { auto* d = cfg->fill<range_int_t>(key);      return d ? &d->name : nullptr; }
						case range_float_type:    { auto* d = cfg->fill<range_float_t>(key);    return d ? &d->name : nullptr; }
						case dropdown_type:       { auto* d = cfg->fill<dropdown_t>(key);       return d ? &d->name : nullptr; }
						case multi_dropdown_type: { auto* d = cfg->fill<multi_dropdown_t>(key); return d ? &d->name : nullptr; }
						case color_edit_type:     { auto* d = cfg->fill<color_edit_t>(key);     return d ? &d->name : nullptr; }
						}
						return nullptr;
					};

					std::string q = state::search_buf;
					for (auto& ch : q) ch = (char)std::tolower((unsigned char)ch);

					int matches = 0;
					for (size_t i = 0; i < cfg->order.size(); ++i)
					{
						const std::string& name = cfg->order[i].first;
						size_t pp = name.find("##");
						if (pp != std::string::npos)
						{
							std::string suf = name.substr(pp);
							if (suf.find("color") != std::string::npos) continue;
							if (suf == "##vis" || suf == "##invis") continue;
							if (suf == "##style" || suf == "##fill" || suf == "##display" || suf == "##mode") continue;
						}
						std::string base = pp == std::string::npos ? name : name.substr(0, pp);
						std::string lname = base;
						for (auto& ch : lname) ch = (char)std::tolower((unsigned char)ch);
						if (lname.find(q) == std::string::npos) continue;

						const int t = cfg->order[i].second;
						const char* sec = section_of(name);
						std::string* np = (sec[0] != '\0') ? name_ptr(name, t) : nullptr;
						std::string  orig;
						if (np) { orig = *np; *np = base + "  \xC2\xB7  " + sec; }

						switch (t)
						{
						case checkbox_type:       widgets->checkbox(name);       break;
						case slider_int_type:     widgets->slider_int(name);     break;
						case slider_float_type:   widgets->slider_float(name);   break;
						case range_int_type:      widgets->range_int(name);      break;
						case range_float_type:    widgets->range_float(name);    break;
						case dropdown_type:       widgets->dropdown(name);       break;
						case multi_dropdown_type: widgets->multi_dropdown(name); break;
						case color_edit_type:     widgets->color_edit(name);     break;
						}

						if (np) *np = orig;
						matches++;
					}

					if (matches == 0 && fnt_lbl)
					{
						const ImVec2 avail = ImGui::GetContentRegionAvail();
						const ImVec2 org   = ImGui::GetCursorScreenPos();
						const char* nores  = "No results found";
						const ImVec2 ns = fnt_lbl->CalcTextSizeA(fnt_lbl->FontSize, FLT_MAX, 0.f, nores);
						ImGui::GetWindowDrawList()->AddText(fnt_lbl, fnt_lbl->FontSize,
							ImVec2(IM_FLOOR(org.x + avail.x * 0.5f - ns.x * 0.5f), IM_FLOOR(org.y + 40.f)),
							with_alpha_f(tokens::t2, 0.8f), nores);
					}
				}
				ImGui::EndChild();
				ImGui::PopStyleVar(2);
			}
		}
		ImGui::End();
		ImGui::PopStyleColor();
		ImGui::PopStyleVar(2);

		s.ScrollbarSize     = saved_scroll_sz;
		s.ScrollbarRounding = saved_scroll_rd;
		var->style.scrollbar_size     = saved_vs_sz;
		var->style.scrollbar_rounding = saved_vs_rd;
		var->style.alpha = saved_var_alpha;
	}

	inline void render()
	{
		const ImVec2 ds     = ImGui::GetIO().DisplaySize;
		const ImVec2 mp     = ImGui::GetIO().MousePos;
		const float  raw_dt = ImGui::GetIO().DeltaTime * 1000.f;
		const float  dt_ms  = ImMin(33.f, raw_dt);
		const float  fx_s   = state::scale;

		if (raw_dt > 250.f)
		{
			state::search_active   = false;
			state::search_popup_a  = 0.f;
			state::search_len      = 0;
			state::search_buf[0]   = 0;
			state::search_focus    = 0.f;
			state::search_cursor_t = 0.f;
			state::swap_phase      = 1.f;
			state::swap_out_mode   = false;
			state::bar_y_display   = state::bar_y_to;
		}

		{
			const float pre_cx = (ds.x - dims::menu_w) * 0.5f + state::pos_offset.x;
			const float pre_cy = (ds.y - dims::menu_h) * 0.5f + state::pos_offset.y;
			const ImVec2 pre_tl(pre_cx, pre_cy);
			const ImVec2 pre_br(pre_tl.x + dims::menu_w, pre_tl.y + dims::menu_h);
			const ImVec2 bar_tl(pre_tl.x + dims::side_w, pre_tl.y);
			const ImVec2 bar_br(pre_br.x, pre_tl.y + dims::topbar_h);
			const ImVec2 brand_tl(pre_tl.x, pre_br.y - dims::brand_h);
			const ImVec2 brand_br(pre_tl.x + dims::side_w, pre_br.y);

			const bool in_drag = ImGui::IsMouseHoveringRect(bar_tl, bar_br, false) || ImGui::IsMouseHoveringRect(brand_tl, brand_br, false);

			if (!state::dragging)
			{
				const bool imgui_wants = ImGui::GetIO().WantCaptureMouse;
				if (in_drag && !imgui_wants && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				{
					state::dragging       = true;
					state::drag_start_mp  = mp;
					state::drag_start_off = state::pos_offset;
				}
			}
			else if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
			{
				state::pos_offset.x = state::drag_start_off.x + (mp.x - state::drag_start_mp.x);
				state::pos_offset.y = state::drag_start_off.y + (mp.y - state::drag_start_mp.y);
				const float half_x = (ds.x - dims::menu_w) * 0.5f;
				const float half_y = (ds.y - dims::menu_h) * 0.5f;
				state::pos_offset.x = ImClamp(state::pos_offset.x, -half_x, half_x);
				state::pos_offset.y = ImClamp(state::pos_offset.y, -half_y, half_y);
			}
			else
			{
				state::dragging = false;
			}
		}

		const ImVec2 tl(IM_FLOOR((ds.x - dims::menu_w) * 0.5f + state::pos_offset.x), IM_FLOOR((ds.y - dims::menu_h) * 0.5f + state::pos_offset.y));
		const ImVec2 br(tl.x + dims::menu_w, tl.y + dims::menu_h);

		ImDrawList* dl    = ImGui::GetForegroundDrawList();
		ImDrawList* bg_dl = ImGui::GetBackgroundDrawList();

		bg_dl->AddRectFilled(ImVec2(tl.x + dims::side_w, tl.y), br, tokens::menu_bg, dims::radius, ImDrawFlags_RoundCornersRight);

		dl->PushClipRect(tl, br, true);

		ImFont* fnt_brand = font->get(ui_font_bold_data, dims::font_brand);
		ImFont* fnt_lbl   = font->get(ui_font_data, dims::font_label);
		ImFont* fnt_sm    = font->get(ui_font_data, dims::font_small);
		ImFont* fnt_cat   = font->get(ui_font_bold_data, dims::font_cat);
		ImFont* fnt_bold  = font->get(ui_font_bold_data, 13.f * fx_s);

		const ImVec2 s_br(tl.x + dims::side_w, br.y);
		const float  pad  = dims::side_pad;

		const float  sc_y = tl.y + 16.f * fx_s;
		const ImRect sc_rect(ImVec2(tl.x + pad, sc_y), ImVec2(s_br.x - pad, sc_y + dims::search_h));

		{
			const bool sc_hov = ImGui::IsMouseHoveringRect(sc_rect.Min, sc_rect.Max, false);
			const bool ctrl_k = (import::call::get_async_key_state(VK_CONTROL) & 0x8000) && ImGui::IsKeyPressed(ImGuiKey_K, false);
			if (ctrl_k) state::search_active = true;
			if (sc_hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) state::search_active = true;

			if (state::search_active)
			{
				ImGuiIO& io = ImGui::GetIO();
				for (int i = 0; i < io.InputQueueCharacters.Size; ++i)
				{
					const ImWchar c = io.InputQueueCharacters[i];
					if (c >= 32 && c < 127 && state::search_len < (int)sizeof(state::search_buf) - 1)
					{
						state::search_buf[state::search_len++] = (char)c;
						state::search_buf[state::search_len] = 0;
					}
				}
				if (ImGui::IsKeyPressed(ImGuiKey_Backspace, true) && state::search_len > 0)
					state::search_buf[--state::search_len] = 0;
				if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
				{
					if (state::search_len > 0) { state::search_len = 0; state::search_buf[0] = 0; }
					else                       { state::search_active = false; }
				}
				state::search_cursor_t += dt_ms;
			}
			else
			{
				state::search_cursor_t = 0.f;
			}
			state::search_focus += ((state::search_active || sc_hov ? 1.f : 0.f) - state::search_focus) * (1.f - std::exp(-dt_ms * 0.02f));
		}

		{
			const float cx     = tl.x + dims::side_w;
			const float tb_bot = tl.y + dims::topbar_h;

			dl->AddLine(ImVec2(cx, IM_FLOOR(tb_bot) + 0.5f), ImVec2(br.x, IM_FLOOR(tb_bot) + 0.5f), tokens::hairline, 1.f);

			if (state::sub_last_main != state::active_idx)
			{
				state::sub_last_main  = state::active_idx;
				state::active_sub_idx = 0;
				state::sub_open       = false;
				for (int k = 0; k < dims::max_subs; ++k)
				{
					state::sub_from[k]    = 0.f;
					state::sub_to[k]      = 0.f;
					state::sub_t[k]       = 1.f;
					state::sub_display[k] = 0.f;
				}
				state::sub_from[0]    = 1.f;
				state::sub_to[0]      = 1.f;
				state::sub_display[0] = 1.f;
			}

			float right_x = br.x - dims::bar_pad_x;
			{
				const float by = IM_FLOOR(tl.y + 10.f * fx_s + (dims::tab_h + 8.f * fx_s - dims::iconbtn) * 0.5f);

				const ImVec2 close_tl(right_x - dims::iconbtn, by);
				if (icon_button(dl, close_tl, dims::iconbtn, state::btn_hover[0], dt_ms))
					state::close_request = true;
				ui::icon_draw(dl, ui::icon::close, ImVec2(close_tl.x + dims::iconbtn * 0.5f, by + dims::iconbtn * 0.5f), 11.f * fx_s, state::btn_hover[0] > 0.5f ? tokens::t1 : tokens::t2, 1.6f);
				right_x -= dims::iconbtn + dims::tab_gap;

				const ImVec2 gear_tl(right_x - dims::iconbtn, by);
				if (icon_button(dl, gear_tl, dims::iconbtn, state::btn_hover[1], dt_ms, state::active_idx == 6))
					state::active_idx = 6;
				ui::icon_draw(dl, ui::icon::gear, ImVec2(gear_tl.x + dims::iconbtn * 0.5f, by + dims::iconbtn * 0.5f), 14.f * fx_s, state::active_idx == 6 ? tokens::accent : (state::btn_hover[1] > 0.5f ? tokens::t1 : tokens::t2));
				right_x -= dims::iconbtn + dims::tab_gap * 2.f;

				{
					const float fps_raw = ImGui::GetIO().Framerate;
					if (state::fps_ema <= 0.f) state::fps_ema = fps_raw;
					else state::fps_ema += (fps_raw - state::fps_ema) * 0.08f;
					char fps_buf[16];
					std::snprintf(fps_buf, sizeof fps_buf, "%.0f", state::fps_ema);
					if (fnt_bold)
					{
						const ImVec2 ts = fnt_bold->CalcTextSizeA(fnt_bold->FontSize, FLT_MAX, 0.f, fps_buf);
						const float  ph = 28.f * fx_s;
						const float  pw = ts.x + 32.f * fx_s;
						const ImVec2 pa(IM_FLOOR(right_x - pw), IM_FLOOR(tl.y + 10.f * fx_s + (dims::tab_h + 8.f * fx_s - ph) * 0.5f));
						const ImVec2 pb(IM_FLOOR(right_x), pa.y + ph);
						dl->AddRectFilled(pa, pb, tokens::control_bg, ph * 0.5f);
						dl->AddRect(pa, pb, tokens::border, ph * 0.5f);
						dl->AddCircleFilled(ImVec2(pa.x + 13.f * fx_s, (pa.y + pb.y) * 0.5f), 3.f * fx_s, tokens::ok, 12);
						dl->AddText(fnt_bold, fnt_bold->FontSize, ImVec2(IM_FLOOR(pa.x + 22.f * fx_s), IM_FLOOR((pa.y + pb.y - ts.y) * 0.5f)), tokens::t1, fps_buf);
						right_x -= pw + dims::tab_gap * 2.f;
					}
				}
			}

			const int       main_idx   = state::active_idx;
			const sub_item* subs       = subs_table[main_idx].items;
			const int       subs_count = ImMin(subs_table[main_idx].count, dims::max_subs);

			const float ct_pad  = 4.f * fx_s;
			const float bar_y   = IM_FLOOR(tl.y + 10.f * fx_s);
			const float cb_x    = cx + dims::bar_pad_x;
			const float cb_y    = bar_y + ct_pad;
			const float cb_w    = ImMin(200.f * fx_s, right_x - dims::tab_gap - cb_x);
			const float cb_h    = dims::tab_h;
			const float cb_r    = 8.f * fx_s;

			const ImVec2 cb_tl(cb_x, cb_y);
			const ImVec2 cb_br(cb_x + cb_w, cb_y + cb_h);
			state::sub_combo_rect = ImRect(cb_tl, cb_br);

			const bool cb_hov = ImGui::IsMouseHoveringRect(cb_tl, cb_br, false);
			if (cb_hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				state::sub_open = !state::sub_open;

			state::sub_combo_hov += ((cb_hov || state::sub_open ? 1.f : 0.f) - state::sub_combo_hov) * (1.f - std::exp(-dt_ms * 0.02f));

			dl->AddRectFilled(cb_tl, cb_br, lerp_col(tokens::control_bg, tokens::hover_bg, state::sub_combo_hov), cb_r);

			const float open_e = ease_out_cubic(state::sub_open_a);

			if (fnt_lbl && state::active_sub_idx >= 0 && state::active_sub_idx < subs_count)
			{
				const char*  lbl = subs[state::active_sub_idx].label;
				const ImVec2 ls  = fnt_lbl->CalcTextSizeA(fnt_lbl->FontSize, FLT_MAX, 0.f, lbl);
				dl->PushClipRect(cb_tl, ImVec2(cb_br.x - 30.f * fx_s, cb_br.y), true);
				dl->AddText(fnt_lbl, fnt_lbl->FontSize, ImVec2(IM_FLOOR(cb_tl.x + 14.f * fx_s), IM_FLOOR(cb_tl.y + (cb_h - ls.y) * 0.5f)), lerp_col(tokens::t2, tokens::t1, state::sub_combo_hov), lbl);
				dl->PopClipRect();
			}

			ui::chevron(dl, ImVec2(cb_br.x - 16.f * fx_s, cb_tl.y + cb_h * 0.5f), 4.f * fx_s, theme::fx::PI * open_e, lerp_col(tokens::t3, tokens::t1, state::sub_combo_hov), 1.6f * fx_s);

			if (fnt_sm && state::active_sub_idx >= 0 && state::active_sub_idx < subs_count)
			{
				const char* desc = subs[state::active_sub_idx].desc;
				dl->AddText(fnt_sm, fnt_sm->FontSize, ImVec2(IM_FLOOR(cb_x + 2.f * fx_s), IM_FLOOR(bar_y + dims::tab_h + ct_pad * 2.f + 7.f * fx_s)), tokens::t3, desc);
			}
		}

		{
			const float ct_top   = tl.y + dims::topbar_h;
			const float ct_left  = tl.x + dims::side_w;
			const float ct_right = br.x;
			const float ct_bot   = br.y;
			const float ct_pad   = dims::content_pad;

			if (state::display_main != state::active_idx || state::display_sub != state::active_sub_idx)
				state::swap_out_mode = true;

			const float swap_rate = dt_ms / 160.f;
			if (state::swap_out_mode)
			{
				state::swap_phase -= swap_rate;
				if (state::swap_phase <= 0.f)
				{
					state::swap_phase    = 0.f;
					state::display_main  = state::active_idx;
					state::display_sub   = state::active_sub_idx;
					state::swap_out_mode = false;
				}
			}
			else
			{
				state::swap_phase = ImMin(1.f, state::swap_phase + swap_rate);
			}

			const float swap_ease  = ease_out_cubic(state::swap_phase);
			const float swap_alpha = swap_ease;
			const float swap_ty    = 6.f * (1.f - state::swap_phase);

			const float saved_var_alpha = var->style.alpha;
			var->style.alpha = swap_alpha;

			ImGuiStyle& s = ImGui::GetStyle();
			const float  saved_scroll_sz = s.ScrollbarSize;
			const float  saved_scroll_rd = s.ScrollbarRounding;
			const ImVec4 saved_sbg       = s.Colors[ImGuiCol_ScrollbarBg];
			const ImVec4 saved_sgr       = s.Colors[ImGuiCol_ScrollbarGrab];
			const ImVec4 saved_sgrh      = s.Colors[ImGuiCol_ScrollbarGrabHovered];
			const ImVec4 saved_sgra      = s.Colors[ImGuiCol_ScrollbarGrabActive];
			s.ScrollbarSize                         = 5.f;
			s.ScrollbarRounding                     = 999.f;
			s.Colors[ImGuiCol_ScrollbarBg]          = ImVec4(0, 0, 0, 0);
			s.Colors[ImGuiCol_ScrollbarGrab]        = ImVec4(1.f, 1.f, 1.f, 0.18f);
			s.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(1.f, 1.f, 1.f, 0.34f);
			s.Colors[ImGuiCol_ScrollbarGrabActive]  = ImVec4(1.f, 1.f, 1.f, 0.50f);

			const float  saved_vs_sz = var->style.scrollbar_size;
			const float  saved_vs_rd = var->style.scrollbar_rounding;
			const ImVec2 saved_vs_bp = var->style.scrollbar_border_padding;
			const float  saved_vs_cp = var->style.scrollbar_content_padding;
			var->style.scrollbar_size            = 3.f;
			var->style.scrollbar_rounding        = 999.f;
			var->style.scrollbar_border_padding  = ImVec2(5, 10);
			var->style.scrollbar_content_padding = 0.f;

			ImGui::SetNextWindowPos(ImVec2(ct_left + ct_pad, ct_top + ct_pad + swap_ty));
			ImGui::SetNextWindowSize(ImVec2(ct_right - ct_left - ct_pad * 2.f, ct_bot - ct_top - ct_pad * 2.f));
			ImGui::SetNextWindowScroll(ImVec2(0.f, 0.f));
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, swap_alpha);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(1, 1));
			ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 5.f);
			ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 999.f);
			ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          IM_COL32(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        IM_COL32(255, 255, 255, 50));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, IM_COL32(255, 255, 255, 90));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  IM_COL32(255, 255, 255, 130));
			if (ImGui::Begin("##mv2_content", nullptr,
				ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
				ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
				ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground |
				ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
				ImGuiWindowFlags_NoNav))
			{
				render_content(dt_ms, fx_s);
			}
			ImGui::End();
			ImGui::PopStyleColor(5);
			ImGui::PopStyleVar(4);

			s.ScrollbarSize                         = saved_scroll_sz;
			s.ScrollbarRounding                     = saved_scroll_rd;
			s.Colors[ImGuiCol_ScrollbarBg]          = saved_sbg;
			s.Colors[ImGuiCol_ScrollbarGrab]        = saved_sgr;
			s.Colors[ImGuiCol_ScrollbarGrabHovered] = saved_sgrh;
			s.Colors[ImGuiCol_ScrollbarGrabActive]  = saved_sgra;

			var->style.scrollbar_size            = saved_vs_sz;
			var->style.scrollbar_rounding        = saved_vs_rd;
			var->style.scrollbar_border_padding  = saved_vs_bp;
			var->style.scrollbar_content_padding = saved_vs_cp;
			var->style.alpha = saved_var_alpha;
		}

		render_sub_popup(dl, br, dt_ms, fx_s);
		render_search_popup(tl, br, sc_rect, dt_ms);

		{
			dl->AddRectFilled(tl, s_br, tokens::sidebar_bg, dims::radius, ImDrawFlags_RoundCornersLeft);
			dl->AddLine(ImVec2(IM_FLOOR(s_br.x) + 0.5f, tl.y), ImVec2(IM_FLOOR(s_br.x) + 0.5f, br.y), tokens::hairline, 1.f);

			{
				if (!state::logo_tex)
				{
					unsigned char logo_bytes[overlay::data::logo::kSize];
					overlay::data::logo::decode(logo_bytes);
					state::logo_tex = image->load(logo_bytes, (int)overlay::data::logo::kSize);
					SecureZeroMemory(logo_bytes, sizeof(logo_bytes));
				}

				char brand_text[16] = {};
				char version_text[32] = {};
				YTXW_XOR_LABEL(brand_text, "Titan");
				if (engine::def::gta_build > 0)
					snprintf(version_text, sizeof(version_text),
						"v3  \xC2\xB7  b%d", engine::def::gta_build);
				else
					YTXW_XOR_LABEL(version_text, "v3");

				const float  tile  = IM_FLOOR(36.f * fx_s);
				const float  b_top = br.y - dims::brand_h;
				const ImVec2 t_tl(tl.x + pad + 4.f * fx_s, IM_FLOOR(b_top + (dims::brand_h - tile) * 0.5f));
				const ImVec2 t_br(t_tl.x + tile, t_tl.y + tile);

				dl->AddLine(ImVec2(tl.x + pad, IM_FLOOR(b_top) + 0.5f), ImVec2(s_br.x - pad, IM_FLOOR(b_top) + 0.5f), tokens::hairline, 1.f);
				dl->AddRectFilled(t_tl, t_br, tokens::accent, 9.f * fx_s);
				if (state::logo_tex)
				{
					const float in = tile * 0.17f;
					dl->AddImage(state::logo_tex, ImVec2(t_tl.x + in, t_tl.y + in), ImVec2(t_br.x - in, t_br.y - in), ImVec2(0, 0), ImVec2(1, 1), tokens::on_accent);
				}

				const float tx = t_br.x + 11.f * fx_s;
				if (fnt_brand)
				{
					const ImVec2 bs = fnt_brand->CalcTextSizeA(fnt_brand->FontSize, FLT_MAX, 0.f, brand_text);
					dl->AddText(fnt_brand, fnt_brand->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(t_tl.y + tile * 0.5f - bs.y - 1.f * fx_s)), tokens::t1, brand_text);
				}
				if (fnt_sm)
				{
					dl->AddText(fnt_sm, fnt_sm->FontSize * 0.92f, ImVec2(IM_FLOOR(tx), IM_FLOOR(t_tl.y + tile * 0.5f + 2.f * fx_s)), tokens::t3, version_text);
				}
				SecureZeroMemory(brand_text, sizeof(brand_text));
				SecureZeroMemory(version_text, sizeof(version_text));
			}

			{
				const float  f   = ImClamp(state::search_focus, 0.f, 1.f);
				const ImU32  bg  = lerp_col(tokens::control_bg, tokens::hover_bg, f * 0.5f);
				const float  rr  = 5.f * fx_s;
				dl->AddRectFilled(sc_rect.Min, sc_rect.Max, bg, rr);
				if (state::search_active)
					dl->AddRect(sc_rect.Min, sc_rect.Max, with_alpha_f(tokens::accent, 0.55f), rr, 0, 1.f);

				const float mid_y  = IM_FLOOR(sc_rect.GetCenter().y) + 0.5f;
				const float text_x = sc_rect.Min.x + 14.f * fx_s;
				const float icon_x = sc_rect.Max.x - 16.f * fx_s;
				const float right_lim = icon_x - 10.f * fx_s;

				if (state::search_len > 0)
				{
					const float  cs = 12.f * fx_s;
					const ImVec2 ca(icon_x - cs * 0.5f, IM_FLOOR(mid_y - cs * 0.5f));
					const ImVec2 cb(ca.x + cs, ca.y + cs);
					const bool   ch = ImGui::IsMouseHoveringRect(ca, cb, false);
					if (ch && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
					{
						state::search_len = 0;
						state::search_buf[0] = 0;
					}
					ui::icon_draw(dl, ui::icon::close, ImVec2(icon_x, mid_y), 10.f * fx_s, ch ? tokens::t1 : tokens::t3, 1.3f);
				}
				else
				{
					ui::icon_draw(dl, ui::icon::search, ImVec2(icon_x, mid_y), 11.f * fx_s, lerp_col(tokens::t3, tokens::t2, f), 1.3f);
				}

				if (fnt_bold)
				{
					dl->PushClipRect(ImVec2(text_x, sc_rect.Min.y), ImVec2(right_lim, sc_rect.Max.y), true);
					const bool   has_text = state::search_len > 0;
					const char*  to_draw  = has_text ? state::search_buf : "Search";
					ImFont*      fnt      = has_text ? fnt_lbl : fnt_bold;
					const ImVec2 ts       = fnt->CalcTextSizeA(fnt->FontSize, FLT_MAX, 0.f, to_draw);
					const float  ty       = IM_FLOOR(mid_y - ts.y * 0.5f + 0.5f);
					dl->AddText(fnt, fnt->FontSize, ImVec2(IM_FLOOR(text_x), ty), has_text ? tokens::t1 : lerp_col(tokens::t2, tokens::t1, f * 0.5f), to_draw);

					if (state::search_active)
					{
						const float blink = 0.5f + 0.5f * std::sin(state::search_cursor_t * 0.006f);
						const float cx_p  = has_text ? text_x + ts.x + 2.f : text_x;
						dl->AddLine(ImVec2(IM_FLOOR(cx_p) + 0.5f, ty + 1.f), ImVec2(IM_FLOOR(cx_p) + 0.5f, ty + ts.y - 1.f), IM_COL32(255, 255, 255, int(210.f * blink)), 1.f);
					}
					dl->PopClipRect();
				}
			}

			struct nav_group { const char* label; int idx[6]; int count; };
			static const nav_group groups[] = {
				{ "MAIN",  { 0, 1, 3, 2, 4 },    5 },
				{ "OTHER", { 5, 6 },             2 },
			};

			const float row_l = tl.x + pad;
			const float row_r = s_br.x - pad;
			const float ic_cx = row_l + 19.f * fx_s;
			const float lbl_x = row_l + 34.f * fx_s;
			const float row_r_ = 9.f * fx_s;

			ImFont* fnt_nav = font->get(ui_font_bold_data, dims::font_label);

			float y = sc_rect.Max.y + 14.f * fx_s;

			for (const nav_group& g : groups)
			{
				if (fnt_cat)
				{
					const float sz = fnt_cat->FontSize;
					tracked_text(dl, fnt_cat, sz, ImVec2(IM_FLOOR(row_l + 10.f * fx_s), IM_FLOOR(y + (dims::cat_h - sz) * 0.5f)), tokens::t3, g.label, 1.3f * fx_s);
				}
				y += dims::cat_h;

				for (int k = 0; k < g.count; ++k)
				{
					const int i = g.idx[k];
					if (i < 0 || i >= items_count) continue;

					const ImVec2 row_tl(row_l, y);
					const ImVec2 row_br(row_r, y + dims::row_h);

					const bool active  = (i == state::active_idx);
					const bool row_hov = ImGui::IsMouseHoveringRect(row_tl, row_br, false);

					if (row_hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
						state::active_idx = i;

					state::row_hover[i]  += ((row_hov ? 0.5f : 0.f) - state::row_hover[i])  * (1.f - std::exp(-dt_ms * 0.02f));
					state::row_active[i] += ((active ? 1.f : 0.f) - state::row_active[i]) * (1.f - std::exp(-dt_ms * 0.014f));

					const float a_ = state::row_active[i];
					const float k_ = ImMax(a_, state::row_hover[i]);
					if (a_ > 0.01f)
					{
						dl->AddRectFilled(row_tl, row_br, with_alpha_f(tokens::hover_bg, a_), row_r_);
						dl->AddRect(row_tl, row_br, with_alpha_f(tokens::border, a_), row_r_);
					}

					const ImVec2 icon_ctr(ic_cx, y + dims::row_h * 0.5f);
					const ImU32  dim      = IM_COL32(118, 120, 128, 255);
					const ImU32  icon_col = lerp_col(dim, tokens::t1, k_);
					ui::icon_draw(dl, items[i].ic, icon_ctr, 12.f * fx_s, icon_col, 1.4f * fx_s, lerp_col(tokens::sidebar_bg, tokens::hover_bg, a_));

					if (fnt_nav)
					{
						const char*  lbl   = items[i].label;
						const float  lb_sz = fnt_nav->FontSize;
						const ImVec2 l_sz  = fnt_nav->CalcTextSizeA(lb_sz, FLT_MAX, 0.f, lbl);
						dl->AddText(fnt_nav, lb_sz, ImVec2(IM_FLOOR(lbl_x), IM_FLOOR(icon_ctr.y - l_sz.y * 0.5f)), lerp_col(dim, tokens::t1, k_), lbl);
					}

					y += dims::row_h + dims::row_gap;
				}

				y += dims::group_gap + 6.f * fx_s;
			}

		}

		dl->PopClipRect();

		dl->AddRect(tl, br, tokens::border, dims::radius, 0, 1.f);


		{
			static const section_id v2_to_section[] = {
				section_id::legit,
				section_id::esp,
				section_id::lists,
				section_id::exploits,
				section_id::location,
				section_id::config,
				section_id::configs,
				section_id::lists,
			};
			const int idx = state::active_idx;
			if (idx >= 0 && idx < (int)(sizeof(v2_to_section) / sizeof(v2_to_section[0])))
			{
				var->gui.active_section = v2_to_section[idx];
				const int sec_i = (int)v2_to_section[idx];
				if (sec_i >= 0 && sec_i < (int)var->gui.active_subsections.size())
					var->gui.active_subsections[sec_i] = state::active_sub_idx;
			}
		}

		{
			const ImVec2 menu_size(dims::menu_w, dims::menu_h);
			const ImColor saved_win_bg  = clr->window.background;
			const ImColor saved_win_sub = clr->window.sub_background;
			const ImColor saved_win_str = clr->window.stroke;
			clr->window.background     = ImColor(tokens::page);
			clr->window.sub_background = ImColor(tokens::panel_bg);
			clr->window.stroke         = ImColor(255, 255, 255, 22);

			sections::handling_editor::render_popup(tl, menu_size);
			value_popup::render();

			clr->window.background     = saved_win_bg;
			clr->window.sub_background = saved_win_sub;
			clr->window.stroke         = saved_win_str;
		}
	}
}
