#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <core/overlay/menu/sections/fonts_shared.h>
#include <core/overlay/menu/sections/locations_model.h>

namespace sections
{
	namespace locations
	{
		struct location_t
		{
			std::string name;
			float       x, y, z;
		};

		namespace def
		{

			inline const std::vector<location_t> presets = {
				{"Maze Bank Tower", -75.0f,  -818.0f, 326.0f},
				{"Airport LS",       -1037.f, -2738.f,  20.f},
				{"FIB Building",      135.7f, -749.9f,  258.2f},
				{"Airport SS",        1747.f,  3273.f,  41.f},
				{"Mount Chiliad",     501.6f,  5604.f,  797.0f},
				{"Casino",            925.0f,  46.0f,   81.0f},
				{"Military Base",    -2358.f,  3249.f,  32.8f},
				{"Vinewood Sign",     711.0f,  1200.0f, 350.0f},
				{"Observatory",      -438.6f,  1077.2f, 352.4f},
				{"LSPD HQ",           425.1f,  -979.5f, 30.7f},
				{"Grove Street",      85.0f,  -1959.0f, 21.0f},
				{"Vespucci Beach",   -1183.f, -1497.f,   4.4f},
				{"Sandy Shores",      1855.f,  3683.f,  34.0f},
				{"Paleto Bay",       -276.7f,  6635.f,   7.5f},
				{"Maze Bank Arena",  -324.9f, -1973.f,  27.7f},
				{"Del Perro Pier",   -1850.f, -1231.f,  13.0f},
			};

			inline char        loc_search_buf[64]  = {};
			inline char        sav_search_buf[64]  = {};
			inline char        new_name_buf[64]    = {};
			inline std::string selected_loc;
			inline std::string selected_saved;

			inline std::unordered_map<std::string, float> loc_row_y;
			inline std::unordered_map<std::string, float> sav_row_y;
		}

		inline auto matches(const std::string& name, const char* buf) -> bool
		{
			if (!buf || buf[0] == '\0') return true;
			std::string n = name, q = buf;
			std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c){ return (char)std::tolower(c); });
			std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c){ return (char)std::tolower(c); });
			return n.find(q) != std::string::npos;
		}

		// Saved teleport locations are part of the Cloud Configs v2 document
		// (`locations` array). Nothing is written to the registry: the config
		// serializer snapshots def::saved and the deserializer restores it.
		inline auto save_to_disk() -> void
		{
			def::saved_loaded = true;
		}

		inline auto load_from_disk() -> void
		{
			def::saved_loaded = true;
		}

		inline auto ensure_loaded() -> void
		{
			if (def::saved_loaded) return;
			def::saved_loaded = true;
		}

		inline auto sorted_saved() -> std::vector<size_t>
		{
			std::vector<size_t> idx(def::saved.size());
			for (size_t i = 0; i < idx.size(); ++i) idx[i] = i;
			std::sort(idx.begin(), idx.end(), [](size_t a, size_t b) {
				const auto& sa = def::saved[a];
				const auto& sb = def::saved[b];
				if (sa.favorite != sb.favorite) return sa.favorite;
				return sa.name < sb.name;
			});
			return idx;
		}

		inline auto draw_row(const std::string& key, const std::string& display, bool selected, bool fav, std::unordered_map<std::string, float>& row_y_map, size_t i, float row_pitch, float row_h, ImVec2 start_pos, float row_w, ImFont* fnt, bool* out_clicked) -> ImRect
		{
			const float target_y = i * row_pitch;
			auto it_y = row_y_map.find(key);
			if (it_y == row_y_map.end()) it_y = row_y_map.emplace(key, target_y).first;
			gui->easing(it_y->second, target_y, 12.f, dynamic_easing);

			ImGui::SetCursorPos(ImVec2(start_pos.x, start_pos.y + it_y->second));

			const ImVec2 cursor = ImGui::GetCursorScreenPos();
			const ImRect row_rect{ cursor, ImVec2(cursor.x + row_w, cursor.y + row_h) };

			ImGui::PushID((int)i);
			ImGui::InvisibleButton("##row", ImVec2(row_w, row_h));
			const bool hovered = ImGui::IsItemHovered();
			if (out_clicked) *out_clicked = ImGui::IsItemClicked();
			ImGui::PopID();

			const bool active_visual = hovered || selected;
			if (active_visual)
			{
				ImU32 bg = selected ? draw->get_clr(clr->accent, 0.22f)
				                    : draw->get_clr(clr->widgets.sub_background);
				draw->rect_filled(gui->window_drawlist(), row_rect.Min, row_rect.Max, bg, SCALE(3.f));
			}

			const float pad_x = SCALE(10.f);
			const float icon_gap = SCALE(8.f);
			ImU32 name_col = active_visual ? draw->get_clr(clr->widgets.text) : draw->get_clr(clr->widgets.text_inactive);

			float text_x = row_rect.Min.x + pad_x;

			if (fav)
			{
				const ImU32 fav_col = draw->get_clr(ImVec4(1.f, 1.f, 1.f, 1.f));
				const float r_out = SCALE(5.f);
				const float r_in  = r_out * 0.42f;
				const ImVec2 c{ text_x + r_out, (row_rect.Min.y + row_rect.Max.y) * 0.5f };

				ImVec2 pts[10];
				for (int i = 0; i < 10; ++i)
				{

					const float a = -1.5707963f + (i * 0.6283185f);
					const float r = (i & 1) ? r_in : r_out;
					pts[i] = ImVec2(c.x + cosf(a) * r, c.y + sinf(a) * r);
				}
				gui->window_drawlist()->AddConvexPolyFilled(pts, 10, fav_col);

				text_x += r_out * 2.f + icon_gap;
			}

			draw->text_clipped(gui->window_drawlist(), fnt,
				ImVec2(text_x, row_rect.Min.y), ImVec2(row_rect.Max.x - pad_x, row_rect.Max.y),
				name_col, display.c_str(), gui->text_end(display.c_str()), NULL,
				ImVec2(0.f, 0.5f));

			return row_rect;
		}

		inline auto begin_panel_styles() -> void
		{
			ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,     SCALE(5.f));
			ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, SCALE(3.f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,     ImVec2(SCALE(0.f), SCALE(4.f)));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,         IM_COL32(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,       draw->get_clr(clr->widgets.sub_stroke));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered,draw->get_clr(clr->widgets.stroke));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, draw->get_clr(clr->accent));
			ImGui::PushStyleColor(ImGuiCol_ChildBg,             IM_COL32(0, 0, 0, 0));
		}
		inline auto end_panel_styles() -> void
		{
			ImGui::PopStyleColor(5);
			ImGui::PopStyleVar(3);
		}

		struct btn_anim_t { float hover{0}, press{0}; ImVec4 fg{clr->widgets.text_inactive}; };

		inline auto action_button(const char* id, const char* label, ImVec4 accent_color, btn_anim_t& a, float panel_w) -> bool
		{
			ImFont* fnt = font->get(ui_font_data, 14);

			const bool disabled_scope = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;

			const float btn_h    = SCALE(28.f);
			const ImVec2 cursor  = ImGui::GetCursorScreenPos();
			const ImRect r{ cursor, ImVec2(cursor.x + panel_w, cursor.y + btn_h) };

			ImGui::PushID(id);
			ImGui::InvisibleButton("##b", ImVec2(panel_w, btn_h));
			const bool hovered = ImGui::IsItemHovered() && !disabled_scope;
			const bool active  = ImGui::IsItemActive()  && !disabled_scope;
			const bool clicked = ImGui::IsItemClicked() && !disabled_scope;
			ImGui::PopID();

			gui->easing(a.hover, hovered ? 1.f : 0.f, 8.f, static_easing);
			gui->easing(a.press, active  ? 1.f : 0.f, 16.f, dynamic_easing);
			gui->easing(a.fg,    hovered ? clr->widgets.text.Value : clr->widgets.text_inactive.Value, 16.f, dynamic_easing);

			const float rounding = SCALE(elements->button.rounding);
			ImDrawList* dl = gui->window_drawlist();
			draw->rect_filled(dl, r.Min, r.Max, draw->get_clr(clr->widgets.background), rounding);
			draw->rect_filled(dl, r.Min, r.Max, draw->get_clr(clr->widgets.sub_stroke, 0.30f * a.hover), rounding);
			draw->rect_filled(dl, r.Min, r.Max, draw->get_clr(accent_color, 0.20f * a.press), rounding);
			draw->rect       (dl, r.Min, r.Max, draw->get_clr(clr->widgets.stroke), rounding, 0, SCALE(1));

			draw->text_clipped(dl, fnt, r.Min, r.Max, draw->get_clr(a.fg), label, NULL, NULL, ImVec2(0.5f, 0.5f));
			return clicked;
		}

		inline auto render_left_locations(float panel_w) -> void
		{
			ImFont* fnt = font->get(ui_font_data, 14);
			if (!fnt) return;

			widgets->list_search_field("Search location", def::loc_search_buf, sizeof def::loc_search_buf, panel_w);

			std::vector<const location_t*> rows;
			rows.reserve(def::presets.size());
			for (const auto& p : def::presets)
				if (matches(p.name, def::loc_search_buf)) rows.push_back(&p);

			begin_panel_styles();
			const float scroll_h = ImGui::GetContentRegionAvail().y;
			if (var->gui.reset_scroll) ImGui::SetNextWindowScroll(ImVec2(-1.f, 0.f));
			ImGui::BeginChild("##loc_scroll", ImVec2(panel_w, scroll_h), false, ImGuiWindowFlags_NoMove);

			const float row_h     = SCALE(22.f);
			const float row_pitch = row_h + SCALE(2.f);

			std::unordered_set<std::string> seen;
			for (size_t i = 0; i < rows.size(); ++i) seen.insert(rows[i]->name + "#" + std::to_string(i));
			for (auto it = def::loc_row_y.begin(); it != def::loc_row_y.end(); )
				it = (seen.find(it->first) == seen.end()) ? def::loc_row_y.erase(it) : std::next(it);

			const ImVec2 start_pos = ImGui::GetCursorPos();
			const float  total_h   = rows.size() * row_pitch;
			ImGui::Dummy(ImVec2(1.f, total_h));

			const bool has_scrollbar = (rows.size() * row_pitch) > scroll_h;
			const float scrollbar_gap = has_scrollbar ? SCALE(14.f) : 0.f;
			const float row_w = ImGui::GetContentRegionAvail().x - scrollbar_gap;

			for (size_t i = 0; i < rows.size(); ++i)
			{
				const auto* p = rows[i];
				const std::string key = p->name + "#" + std::to_string(i);
				bool clicked = false;
				draw_row(key, p->name, def::selected_loc == p->name, false, def::loc_row_y, i, row_pitch, row_h, start_pos, row_w, fnt, &clicked);
				if (clicked)
					def::selected_loc = (def::selected_loc == p->name) ? std::string{} : p->name;
			}

			ImGui::EndChild();
			end_panel_styles();
		}

		inline auto render_right_locations() -> void
		{
			ImFont* fnt = font->get(ui_font_data, 14);
			const float panel_w = ImGui::GetContentRegionAvail().x;

			ImGui::Dummy(ImVec2(0.f, SCALE(2.f)));
			draw->text_clipped(gui->window_drawlist(), fnt,
				ImGui::GetCursorScreenPos(), ImVec2(ImGui::GetCursorScreenPos().x + panel_w, ImGui::GetCursorScreenPos().y + SCALE(18.f)),
				draw->get_clr(clr->widgets.text_inactive), "Teleport Options", NULL, NULL, ImVec2(0.5f, 0.5f));
			ImGui::Dummy(ImVec2(0.f, SCALE(22.f)));

			static btn_anim_t tp_a, wp_a;
			if (action_button("loc_tp", "Teleport to Location", clr->accent.Value, tp_a, panel_w))
			{
				const location_t* sel = nullptr;
				for (const auto& p : def::presets) if (p.name == def::selected_loc) { sel = &p; break; }
				if (sel && features::exploits::actions::teleport_to)
					features::exploits::actions::teleport_to(sel->x, sel->y, sel->z);
			}
			ImGui::Dummy(ImVec2(0.f, SCALE(4.f)));
			if (action_button("loc_wp", "Teleport to Waypoint", clr->accent.Value, wp_a, panel_w))
			{
				if (auto fn = features::exploits::actions::tp_to_waypoint) fn();
			}
		}

		inline auto render_left_saved(float panel_w) -> void
		{
			ensure_loaded();
			ImFont* fnt = font->get(ui_font_data, 14);
			if (!fnt) return;

			widgets->list_search_field("Search", def::sav_search_buf, sizeof def::sav_search_buf, panel_w);

			auto order = sorted_saved();
			std::vector<size_t> rows;
			rows.reserve(order.size());
			for (auto idx : order)
				if (matches(def::saved[idx].name, def::sav_search_buf)) rows.push_back(idx);

			begin_panel_styles();
			const float scroll_h = ImGui::GetContentRegionAvail().y;
			if (var->gui.reset_scroll) ImGui::SetNextWindowScroll(ImVec2(-1.f, 0.f));
			ImGui::BeginChild("##sav_scroll", ImVec2(panel_w, scroll_h), false, ImGuiWindowFlags_NoMove);

			const float row_h     = SCALE(22.f);
			const float row_pitch = row_h + SCALE(2.f);

			std::unordered_set<std::string> seen;
			for (size_t i = 0; i < rows.size(); ++i) seen.insert(def::saved[rows[i]].name + "#" + std::to_string(i));
			for (auto it = def::sav_row_y.begin(); it != def::sav_row_y.end(); )
				it = (seen.find(it->first) == seen.end()) ? def::sav_row_y.erase(it) : std::next(it);

			const ImVec2 start_pos = ImGui::GetCursorPos();
			const float  total_h   = rows.size() * row_pitch;
			ImGui::Dummy(ImVec2(1.f, total_h));

			const bool has_scrollbar = (rows.size() * row_pitch) > scroll_h;
			const float scrollbar_gap = has_scrollbar ? SCALE(14.f) : 0.f;
			const float row_w = ImGui::GetContentRegionAvail().x - scrollbar_gap;

			for (size_t i = 0; i < rows.size(); ++i)
			{
				const auto& s = def::saved[rows[i]];
				const std::string key = s.name + "#" + std::to_string(i);
				bool clicked = false;
				draw_row(key, s.name, def::selected_saved == s.name, s.favorite, def::sav_row_y, i, row_pitch, row_h, start_pos, row_w, fnt, &clicked);
				if (clicked)
					def::selected_saved = (def::selected_saved == s.name) ? std::string{} : s.name;
			}

			if (rows.empty())
			{
				const ImVec2 cursor = ImGui::GetCursorScreenPos();
				draw->text_clipped(gui->window_drawlist(), fnt,
					cursor, ImVec2(cursor.x + row_w, cursor.y + fnt->FontSize),
					draw->get_clr(clr->widgets.text_inactive),
					"no saved locations", NULL, NULL, ImVec2(0.5f, 0.5f));
			}

			ImGui::EndChild();
			end_panel_styles();
		}

		inline auto find_saved(const std::string& name) -> saved_t*
		{
			for (auto& s : def::saved) if (s.name == name) return &s;
			return nullptr;
		}

		inline auto render_right_saved() -> void
		{
			ensure_loaded();
			ImFont* fnt = font->get(ui_font_data, 14);
			const float panel_w = ImGui::GetContentRegionAvail().x;

			ImGui::Dummy(ImVec2(0.f, SCALE(2.f)));
			draw->text_clipped(gui->window_drawlist(), fnt,
				ImGui::GetCursorScreenPos(), ImVec2(ImGui::GetCursorScreenPos().x + panel_w, ImGui::GetCursorScreenPos().y + SCALE(18.f)),
				draw->get_clr(clr->widgets.text_inactive), "Save Current Position", NULL, NULL, ImVec2(0.f, 0.5f));
			ImGui::Dummy(ImVec2(0.f, SCALE(18.f)));

			widgets->input_field("Location name##loc_new_name", def::new_name_buf, (int)sizeof(def::new_name_buf));
			ImGui::Dummy(ImVec2(0.f, SCALE(4.f)));

			static btn_anim_t save_a;
			if (action_button("loc_save", "Save Location", clr->accent.Value, save_a, panel_w))
			{
				if (def::new_name_buf[0] != '\0')
				{
					float x = 0, y = 0, z = 0;
					if (auto fn = features::exploits::actions::get_local_pos; fn && fn(&x, &y, &z))
					{
						std::string nm = def::new_name_buf;

						if (auto* existing = find_saved(nm))
						{
							existing->x = x; existing->y = y; existing->z = z;
						}
						else
						{
							def::saved.push_back({ nm, x, y, z, false });
						}
						def::new_name_buf[0] = '\0';
						save_to_disk();
					}
				}
			}

			ImGui::Dummy(ImVec2(0.f, SCALE(14.f)));
			draw->text_clipped(gui->window_drawlist(), fnt,
				ImGui::GetCursorScreenPos(), ImVec2(ImGui::GetCursorScreenPos().x + panel_w, ImGui::GetCursorScreenPos().y + SCALE(18.f)),
				draw->get_clr(clr->widgets.text_inactive), "Actions", NULL, NULL, ImVec2(0.f, 0.5f));
			ImGui::Dummy(ImVec2(0.f, SCALE(18.f)));

			saved_t* sel = def::selected_saved.empty() ? nullptr : find_saved(def::selected_saved);

			if (!sel)
			{
				draw->text_clipped(gui->window_drawlist(), fnt,
					ImGui::GetCursorScreenPos(), ImVec2(ImGui::GetCursorScreenPos().x + panel_w, ImGui::GetCursorScreenPos().y + SCALE(18.f)),
					draw->get_clr(clr->widgets.text_inactive), "Select a saved location", NULL, NULL, ImVec2(0.f, 0.5f));
				return;
			}

			char info[128];
			snprintf(info, sizeof info, "Selected: %s", sel->name.c_str());
			draw->text_clipped(gui->window_drawlist(), fnt,
				ImGui::GetCursorScreenPos(), ImVec2(ImGui::GetCursorScreenPos().x + panel_w, ImGui::GetCursorScreenPos().y + SCALE(18.f)),
				draw->get_clr(clr->widgets.text), info, NULL, NULL, ImVec2(0.f, 0.5f));
			ImGui::Dummy(ImVec2(0.f, SCALE(18.f)));

			char coords[128];
			snprintf(coords, sizeof coords, "X: %.1f  Y: %.1f  Z: %.1f", sel->x, sel->y, sel->z);
			draw->text_clipped(gui->window_drawlist(), fnt,
				ImGui::GetCursorScreenPos(), ImVec2(ImGui::GetCursorScreenPos().x + panel_w, ImGui::GetCursorScreenPos().y + SCALE(18.f)),
				draw->get_clr(clr->widgets.text_inactive), coords, NULL, NULL, ImVec2(0.f, 0.5f));
			ImGui::Dummy(ImVec2(0.f, SCALE(18.f)));

			static btn_anim_t stp_a, sfav_a, sdel_a;
			if (action_button("sav_tp", "Teleport", clr->accent.Value, stp_a, panel_w))
			{
				if (features::exploits::actions::teleport_to)
					features::exploits::actions::teleport_to(sel->x, sel->y, sel->z);
			}
			ImGui::Dummy(ImVec2(0.f, SCALE(4.f)));

			if (action_button("sav_fav", sel->favorite ? "Unfavorite" : "Favorite", ImVec4(1.f, 0.78f, 0.20f, 1.f), sfav_a, panel_w))
			{
				sel->favorite = !sel->favorite;
				save_to_disk();
			}
			ImGui::Dummy(ImVec2(0.f, SCALE(4.f)));

			if (action_button("sav_del", "Delete", ImVec4(0.92f, 0.30f, 0.30f, 1.f), sdel_a, panel_w))
			{

				for (auto it = def::saved.begin(); it != def::saved.end(); ++it)
				{
					if (it->name == sel->name) { def::saved.erase(it); break; }
				}
				def::selected_saved.clear();
				save_to_disk();
			}
		}

		inline auto render_panels_impl(void (*left_renderer)(float), void (*right_renderer)()) -> void
		{
			const float total_w = ImGui::GetContentRegionAvail().x;
			const float total_h = ImGui::GetContentRegionAvail().y;
			const float gap     = SCALE(elements->content.spacing.x);
			const float panel_w = (total_w - gap) * 0.5f;
			const float panel_h = total_h;

			const float rounding = SCALE(elements->child.rounding);
			const ImVec2 padding = SCALE(elements->child.padding);

			ImDrawList* dl = gui->window_drawlist();

			ImVec2 left_pos = ImGui::GetCursorScreenPos();
			ImVec2 left_max = ImVec2(left_pos.x + panel_w, left_pos.y + panel_h);
			draw->rect_filled(dl, left_pos, left_max, draw->get_clr(clr->window.sub_background), rounding);
			draw->rect(dl, left_pos, left_max, draw->get_clr(clr->window.stroke), rounding, 0, SCALE(1));

			ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
			ImGui::BeginChild("##loc_left_panel", ImVec2(panel_w, panel_h), false,
				ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
			{
				left_renderer(ImGui::GetContentRegionAvail().x);
			}
			ImGui::EndChild();
			ImGui::PopStyleVar();
			ImGui::PopStyleColor();

			ImGui::SameLine(0.f, gap);

			ImVec2 right_pos = ImGui::GetCursorScreenPos();
			ImVec2 right_max = ImVec2(right_pos.x + panel_w, right_pos.y + panel_h);
			draw->rect_filled(dl, right_pos, right_max, draw->get_clr(clr->window.sub_background), rounding);
			draw->rect(dl, right_pos, right_max, draw->get_clr(clr->window.stroke), rounding, 0, SCALE(1));

			ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
			ImGui::BeginChild("##loc_right_panel", ImVec2(panel_w, panel_h), false,
				ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
			{
				if (right_renderer) right_renderer();
			}
			ImGui::EndChild();
			ImGui::PopStyleVar();
			ImGui::PopStyleColor();
		}

		inline auto render_locations() -> void { render_panels_impl(render_left_locations, render_right_locations); }
		inline auto render_saved()     -> void { render_panels_impl(render_left_saved,     render_right_saved); }
	}
}
