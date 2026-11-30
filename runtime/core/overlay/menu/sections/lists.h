#pragma once

#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <core/overlay/menu/sections/lists_data.h>
#include <core/overlay/menu/sections/fonts_shared.h>
#include <core/overlay/menu/sections/friends_data.h>
#include <core/overlay/menu/sections/enemies_data.h>
#include <core/game/features/exploits/exploits_actions.h>

namespace sections
{
	namespace lists
	{
		namespace def
		{
			inline char        search_buf[64] = {};
			inline std::string selected_player;
			inline int         selected_netid = 0;

			inline std::vector<uint64_t> order;
			inline bool                  list_hovered = false;

			inline std::string  rc_player;
			inline int          rc_netid   = 0;
			inline int          rc_count   = 0;
			inline uint64_t     rc_last_ms = 0;
			constexpr uint64_t  RC_WINDOW_MS = 500;

			inline std::unordered_map<uint64_t, float> row_hover;
		}

		namespace def_v
		{
			inline char        search_buf[64] = {};
			inline std::string selected_vehicle;
			inline std::unordered_map<std::string, float> row_hover;
		}

		inline auto lower_copy(std::string s) -> std::string
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
			return s;
		}

		inline auto matches_search(const std::string& name, const char* buf) -> bool
		{
			if (!buf || buf[0] == '\0') return true;
			return lower_copy(name).find(lower_copy(buf)) != std::string::npos;
		}

		inline auto dist_text(float d, char* out, size_t n) -> void
		{
			if (d >= 1000.f) snprintf(out, n, "%.1fkm", d / 1000.f);
			else             snprintf(out, n, "%.0fm", d);
		}

		inline auto initial_of(const std::string& name) -> char
		{
			for (unsigned char c : name)
				if (std::isalnum(c)) return (char)std::toupper(c);
			return '?';
		}

		inline auto name_hue(const std::string& name) -> float
		{
			uint32_t h = 2166136261u;
			for (unsigned char c : name) { h ^= c; h *= 16777619u; }
			return (float)(h % 360u) / 360.f;
		}

		inline auto begin_scroll_styles() -> void
		{
			ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,     SCALE(4.f));
			ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, SCALE(2.f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,     ImVec2(0.f, SCALE(4.f)));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          IM_COL32(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        draw->get_clr(clr->widgets.sub_stroke));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, draw->get_clr(clr->widgets.stroke));
			ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  draw->get_clr(clr->accent));
			ImGui::PushStyleColor(ImGuiCol_ChildBg,              IM_COL32(0, 0, 0, 0));
		}

		inline auto end_scroll_styles() -> void
		{
			ImGui::PopStyleColor(5);
			ImGui::PopStyleVar(3);
		}

		inline auto empty_state(const char* text) -> void
		{
			ImFont* fnt = font->get(ui_font_data, 13);
			if (!fnt) return;
			const ImVec2 cur = ImGui::GetCursorScreenPos();
			const float  w   = ImGui::GetContentRegionAvail().x;
			const float  h   = ImGui::GetContentRegionAvail().y;
			const ImVec2 ts  = fnt->CalcTextSizeA(fnt->FontSize, FLT_MAX, 0.f, text);
			gui->window_drawlist()->AddText(fnt, fnt->FontSize, ImVec2(IM_FLOOR(cur.x + (w - ts.x) * 0.5f), IM_FLOOR(cur.y + ImMax(0.f, h * 0.5f - ts.y))), draw->get_clr(clr->widgets.text_inactive, 0.8f), text);
		}

		struct grid_anim { float hover{ 0.f }; float press{ 0.f }; };

		inline auto grid_button(const char* id, ui::icon ic, const char* label, bool active, float w, float h) -> bool
		{
			ImFont* fnt = font->get(ui_font_bold_data, 12);
			const ImVec2 cur = ImGui::GetCursorScreenPos();
			const ImRect r{ cur, ImVec2(cur.x + w, cur.y + h) };

			ImGui::PushID(id);
			ImGui::InvisibleButton("##gb", ImVec2(w, h));
			const bool hovered = ImGui::IsItemHovered();
			const bool held    = ImGui::IsItemActive();
			const bool clicked = ImGui::IsItemClicked();
			auto* a = gui->anim_container<grid_anim>(ImGui::GetItemID());
			ImGui::PopID();

			gui->easing(a->hover, hovered ? 1.f : 0.f, 10.f, static_easing);
			gui->easing(a->press, held    ? 1.f : 0.f, 18.f, dynamic_easing);

			ImDrawList* dl = gui->window_drawlist();
			const float  rr = SCALE(8.f);

			dl->AddRectFilled(r.Min, r.Max, draw->get_clr(clr->widgets.background), rr);
			if (a->hover > 0.01f)
				dl->AddRectFilled(r.Min, r.Max, draw->get_clr(clr->widgets.sub_background, a->hover), rr);
			if (a->press > 0.01f)
				dl->AddRectFilled(r.Min, r.Max, draw->get_clr(clr->accent, 0.12f * a->press), rr);
			dl->AddRect(r.Min, r.Max, active ? draw->get_clr(clr->accent, 0.75f) : draw->get_clr(clr->widgets.stroke, 0.6f + 0.4f * a->hover), rr, 0, SCALE(1.f));

			const ImU32 ic_col = active ? draw->get_clr(clr->accent) : draw->get_clr(hovered ? clr->widgets.text : clr->widgets.text_inactive);
			ui::icon_draw(dl, ic, ImVec2(r.GetCenter().x, r.Min.y + h * 0.40f), SCALE(15.f), ic_col, SCALE(1.4f));

			if (fnt)
			{
				const ImVec2 ts = fnt->CalcTextSizeA(fnt->FontSize, FLT_MAX, 0.f, label);
				dl->AddText(fnt, fnt->FontSize, ImVec2(IM_FLOOR(r.GetCenter().x - ts.x * 0.5f), IM_FLOOR(r.Max.y - SCALE(9.f) - ts.y)), draw->get_clr(hovered || active ? clr->widgets.text : clr->widgets.text_inactive), label);
			}

			if (active)
				dl->AddCircleFilled(ImVec2(r.Max.x - SCALE(9.f), r.Min.y + SCALE(9.f)), SCALE(2.5f), draw->get_clr(clr->accent), 10);

			return clicked;
		}

		inline auto grid_row(float& cell_w, float gap, int& col, float cell_h) -> void
		{
			if (col == 1)
			{
				ImGui::SameLine(0.f, gap);
			}
			else if (col == 2)
			{
				col = 0;
				ImGui::Dummy(ImVec2(0.f, gap));
			}
			(void)cell_w; (void)cell_h;
		}

		inline auto status_chip(ImDrawList* dl, float& right, float cy, const char* text, ImVec4 col) -> void
		{
			ImFont* f = font->get(ui_font_bold_data, 10);
			if (!f) return;
			const float w = ui::chip(dl, f, right, cy, text, draw->get_clr(col, 0.16f), draw->get_clr(col, 0.45f), draw->get_clr(col), SCALE(7.f), SCALE(18.f), SCALE(5.f));
			right -= w + SCALE(6.f);
		}

		inline auto glyph_centered(ImDrawList* dl, ImFont* f, const ImVec2& c, ImU32 col, char ch) -> void
		{
			const ImFontGlyph* g = f->FindGlyph((ImWchar)(unsigned char)ch);
			if (!g) return;
			const char s[2] = { ch, 0 };
			const float gx = (g->X0 + g->X1) * 0.5f;
			const float gy = (g->Y0 + g->Y1) * 0.5f;
			dl->AddText(f, f->FontSize, ImVec2(IM_FLOOR(c.x - gx + 0.5f), IM_FLOOR(c.y - gy + 0.5f)), col, s);
		}

		inline auto text_mid(ImDrawList* dl, ImFont* f, float x, float cy, float right, ImU32 col, const char* text) -> void
		{
			if (!f || right <= x) return;
			dl->PushClipRect(ImVec2(x, cy - f->FontSize), ImVec2(right, cy + f->FontSize), true);
			dl->AddText(f, f->FontSize, ImVec2(IM_FLOOR(x), IM_FLOOR(cy - f->FontSize * 0.5f)), col, text);
			dl->PopClipRect();
		}

		inline auto draw_avatar(ImDrawList* dl, ImVec2 c, float r, const std::string& name, ImVec4 tint, float emphasis) -> void
		{
			ImFont* f = font->get(ui_font_bold_data, r >= SCALE(16.f) ? 15 : 12);
			c = ImVec2(IM_FLOOR(c.x) + 0.5f, IM_FLOOR(c.y) + 0.5f);
			dl->AddCircleFilled(c, r, draw->get_clr(tint, 0.18f + 0.10f * emphasis), 32);
			dl->AddCircle(c, r, draw->get_clr(tint, 0.35f + 0.35f * emphasis), 32, SCALE(1.f));
			if (f) glyph_centered(dl, f, c, draw->get_clr(tint), initial_of(name));
		}

		inline auto row_tint(const std::string& name, bool is_friend, bool is_enemy, bool is_admin) -> ImVec4
		{
			if (is_enemy)  { float* c = settings::esp::enemy_color();  return ImVec4(c[0], c[1], c[2], 1.f); }
			if (is_friend) { float* c = settings::esp::friend_color(); return ImVec4(c[0], c[1], c[2], 1.f); }
			if (is_admin)  return ImVec4(1.f, 0.45f, 0.45f, 1.f);
			float r, g, b;
			ImGui::ColorConvertHSVtoRGB(name_hue(name), 0.38f, 0.92f, r, g, b);
			return ImVec4(r, g, b, 1.f);
		}

		inline auto render_players_list() -> void
		{
			ImFont* fnt    = font->get(ui_font_bold_data, 13);
			ImFont* fnt_sm = font->get(ui_font_data, 12);
			if (!fnt || !fnt_sm) return;

			const float panel_w = ImGui::GetContentRegionAvail().x;

			widgets->list_search_field("Search player", def::search_buf, sizeof def::search_buf, panel_w);

			auto rows = lists_data::snapshot_players();

			rows.erase(std::remove_if(rows.begin(), rows.end(),
				[](const lists_data::player_row_t& r) {
					return r.distance > settings::esp::render_distance() || !matches_search(r.name, def::search_buf);
				}),
				rows.end());

			std::sort(rows.begin(), rows.end(), [](const lists_data::player_row_t& a, const lists_data::player_row_t& b) { return a.distance < b.distance; });

			if (def::list_hovered && !def::order.empty())
			{
				std::unordered_map<uint64_t, int> rank;
				rank.reserve(def::order.size());
				for (size_t i = 0; i < def::order.size(); ++i) rank.emplace(def::order[i], (int)i);
				const auto rank_of = [&](const lists_data::player_row_t& r) { const auto it = rank.find(r.ped); return it == rank.end() ? INT_MAX : it->second; };
				std::stable_sort(rows.begin(), rows.end(), [&](const lists_data::player_row_t& a, const lists_data::player_row_t& b) { return rank_of(a) < rank_of(b); });
			}
			def::order.clear();
			for (const auto& r : rows) def::order.push_back(r.ped);

			{
				ImFont* fc = font->get(ui_font_bold_data, 10);
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				const float  h   = SCALE(20.f);
				if (fc)
				{
					char buf[32];
					snprintf(buf, sizeof buf, "%zu IN RANGE", rows.size());
					gui->window_drawlist()->AddText(fc, fc->FontSize, ImVec2(IM_FLOOR(cur.x + SCALE(4.f)), IM_FLOOR(cur.y + (h - fc->FontSize) * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.85f), buf);
					const char* hint = "2x right-click friend  ·  3x enemy";
					const ImVec2 hs  = fc->CalcTextSizeA(fc->FontSize, FLT_MAX, 0.f, hint);
					gui->window_drawlist()->AddText(fc, fc->FontSize, ImVec2(IM_FLOOR(cur.x + panel_w - hs.x - SCALE(4.f)), IM_FLOOR(cur.y + (h - fc->FontSize) * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.55f), hint);
				}
				ImGui::Dummy(ImVec2(panel_w, h));
			}

			begin_scroll_styles();
			const float scroll_h = ImGui::GetContentRegionAvail().y;
			if (var->gui.reset_scroll) ImGui::SetNextWindowScroll(ImVec2(-1.f, 0.f));
			ImGui::BeginChild("##list_scroll", ImVec2(panel_w, scroll_h), false, ImGuiWindowFlags_NoMove);
			def::list_hovered = ImGui::IsWindowHovered();

			const float row_h   = SCALE(38.f);
			const float row_gap = SCALE(3.f);
			const float av_r    = SCALE(12.f);
			const float pad_x   = SCALE(6.f);
			const bool  has_sb  = rows.size() * (row_h + row_gap) > scroll_h;
			const float sb_gap  = has_sb ? SCALE(10.f) : 0.f;

			for (auto it = def::row_hover.begin(); it != def::row_hover.end(); )
			{
				bool alive = false;
				for (const auto& r : rows) if (r.ped == it->first) { alive = true; break; }
				it = alive ? std::next(it) : def::row_hover.erase(it);
			}

			for (size_t i = 0; i < rows.size(); ++i)
			{
				const auto& r = rows[i];
				const float row_w = ImGui::GetContentRegionAvail().x - sb_gap;
				const ImVec2 cur  = ImGui::GetCursorScreenPos();
				const ImRect rr{ cur, ImVec2(cur.x + row_w, cur.y + row_h) };

				ImGui::PushID((int)i);
				ImGui::InvisibleButton("##row", ImVec2(row_w, row_h));
				const bool hovered     = ImGui::IsItemHovered();
				const bool clicked     = ImGui::IsItemClicked(ImGuiMouseButton_Left);
				const bool right_click = ImGui::IsItemClicked(ImGuiMouseButton_Right);
				ImGui::PopID();

				const bool selected = !r.name.empty() && def::selected_player == r.name && def::selected_netid == r.netid;
				if (clicked)
				{
					if (selected) { def::selected_player.clear(); def::selected_netid = 0; }
					else          { def::selected_player = r.name; def::selected_netid = r.netid; }
				}

				if (right_click && !r.name.empty())
				{
					const uint64_t now = (uint64_t)GetTickCount64();
					if (def::rc_player != r.name || def::rc_netid != r.netid || now - def::rc_last_ms > def::RC_WINDOW_MS)
					{
						def::rc_player = r.name;
						def::rc_netid  = r.netid;
						def::rc_count  = 0;
					}
					def::rc_count++;
					def::rc_last_ms = now;
				}

				float& hv = def::row_hover[r.ped];
				gui->easing(hv, (hovered || selected) ? 1.f : 0.f, 12.f, static_easing);

				const bool is_enemy  = enemies_data::is_enemy(r.name, r.netid);
				const bool is_friend = !is_enemy && friends_data::is_friend(r.name, r.netid);
				const ImVec4 tint    = row_tint(r.name, is_friend, is_enemy, r.is_admin);

				ImDrawList* dl = gui->window_drawlist();
				const float  rad = SCALE(8.f);
				if (selected)
				{
					dl->AddRectFilled(rr.Min, rr.Max, draw->get_clr(clr->widgets.sub_background), rad);
					dl->AddRect(rr.Min, rr.Max, draw->get_clr(clr->accent, 0.65f), rad, 0, SCALE(1.f));
				}
				else if (hv > 0.01f)
				{
					dl->AddRectFilled(rr.Min, rr.Max, draw->get_clr(clr->widgets.sub_background, 0.7f * hv), rad);
				}

				const ImVec2 av_c(rr.Min.x + pad_x + av_r + SCALE(2.f), rr.GetCenter().y);
				draw_avatar(dl, av_c, av_r, r.name, tint, hv);

				char ds[16];
				dist_text(r.distance, ds, sizeof ds);
				const ImVec2 dsz = fnt_sm->CalcTextSizeA(fnt_sm->FontSize, FLT_MAX, 0.f, ds);
				const float  dist_right = rr.Max.x - pad_x - SCALE(4.f);
				dl->AddText(fnt_sm, fnt_sm->FontSize, ImVec2(IM_FLOOR(dist_right - dsz.x), IM_FLOOR(rr.GetCenter().y - fnt_sm->FontSize * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.6f + 0.4f * hv), ds);

				float tag_right = dist_right - dsz.x - SCALE(10.f);
				if (is_enemy)       status_chip(dl, tag_right, rr.GetCenter().y, "ENEMY",  tint);
				else if (is_friend) status_chip(dl, tag_right, rr.GetCenter().y, "FRIEND", tint);
				else if (r.is_admin) status_chip(dl, tag_right, rr.GetCenter().y, "ADMIN", tint);

				const float name_x = av_c.x + av_r + SCALE(10.f);
				text_mid(dl, fnt, name_x, rr.GetCenter().y, tag_right - SCALE(4.f),
					draw->get_clr((selected || hv > 0.5f) ? clr->widgets.text : clr->widgets.text_inactive, 0.85f + 0.15f * hv), r.name.c_str());

				ImGui::Dummy(ImVec2(0.f, row_gap));
			}

			if (rows.empty())
				empty_state("No players in range");

			ImGui::EndChild();
			end_scroll_styles();

			if (def::rc_count > 0)
			{
				const uint64_t now = (uint64_t)GetTickCount64();
				if (now - def::rc_last_ms > def::RC_WINDOW_MS)
				{
					const std::string name = def::rc_player;
					const int         nid  = def::rc_netid;
					const int         cnt  = def::rc_count;
					def::rc_player.clear();
					def::rc_netid = 0; def::rc_count = 0; def::rc_last_ms = 0;
					if (!name.empty())
					{
						if (cnt == 2)      { enemies_data::remove_all_by_name(name); friends_data::toggle(name, nid); }
						else if (cnt >= 3) { friends_data::remove_all_by_name(name); enemies_data::toggle(name, nid); }
					}
				}
			}
		}

		inline auto render_players_actions() -> void
		{
			ImFont* f_name = font->get(ui_font_bold_data, 16);
			ImFont* f_sub  = font->get(ui_font_data, 12);
			if (!f_name || !f_sub) return;

			const float panel_w = ImGui::GetContentRegionAvail().x;

			lists_data::player_row_t target{};
			bool has_target = false;
			if (!def::selected_player.empty())
			{
				for (const auto& r : lists_data::snapshot_players())
					if (r.name == def::selected_player && r.netid == def::selected_netid) { target = r; has_target = true; break; }
			}

			if (!has_target)
			{
				empty_state("Select a player");
				return;
			}

			const bool is_enemy  = enemies_data::is_enemy(target.name, target.netid);
			const bool is_friend = !is_enemy && friends_data::is_friend(target.name, target.netid);
			const ImVec4 tint    = row_tint(target.name, is_friend, is_enemy, target.is_admin);

			{
				ImDrawList* dl  = gui->window_drawlist();
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				const float  h   = SCALE(52.f);
				const float  av  = SCALE(18.f);
				const ImVec2 ac(cur.x + SCALE(4.f) + av, cur.y + h * 0.5f);
				draw_avatar(dl, ac, av, target.name, tint, 1.f);

				const float tx = ac.x + av + SCALE(12.f);
				text_mid(dl, f_name, tx, cur.y + SCALE(8.f) + f_name->FontSize * 0.5f, cur.x + panel_w, draw->get_clr(clr->widgets.text), target.name.c_str());

				char ds[16];
				dist_text(target.distance, ds, sizeof ds);
				char sub[64];
				snprintf(sub, sizeof sub, "%s away  ·  ID %d", ds, target.netid);
				dl->AddText(f_sub, f_sub->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(cur.y + h - SCALE(8.f) - f_sub->FontSize)), draw->get_clr(clr->widgets.text_inactive), sub);

				float right = cur.x + panel_w - SCALE(2.f);
				if (is_enemy)        status_chip(dl, right, ac.y, "ENEMY",  tint);
				else if (is_friend)  status_chip(dl, right, ac.y, "FRIEND", tint);
				else if (target.is_admin) status_chip(dl, right, ac.y, "ADMIN", tint);

				ImGui::Dummy(ImVec2(panel_w, h));
				const float ly = IM_FLOOR(ImGui::GetCursorScreenPos().y) + 0.5f;
				dl->AddLine(ImVec2(cur.x, ly), ImVec2(cur.x + panel_w, ly), ui::white(0.06f), 1.f);
				ImGui::Dummy(ImVec2(panel_w, SCALE(10.f)));
			}

			namespace act = features::exploits::actions;
			const float gap    = SCALE(8.f);
			const float cell_w = IM_FLOOR((panel_w - gap) * 0.5f);
			const float cell_h = SCALE(56.f);
			int col = 0;

			auto place = [&](const char* id, ui::icon ic, const char* label, bool active) -> bool
			{
				if (col == 1) ImGui::SameLine(0.f, gap);
				const bool c = grid_button(id, ic, label, active, cell_w, cell_h);
				if (++col == 2) { col = 0; ImGui::Dummy(ImVec2(0.f, gap)); }
				return c;
			};

			const bool attached = act::is_fake_attached && act::is_fake_attached();
			const bool spec     = act::is_spectating    && act::is_spectating();

			if (place("l_tp", ui::icon::send, "Teleport", false))
				if (act::teleport_to) act::teleport_to(target.coords.x, target.coords.y, target.coords.z);

			if (place("l_fr", is_friend ? ui::icon::user_minus : ui::icon::user_plus, is_friend ? "Unfriend" : "Add Friend", is_friend))
				friends_data::toggle(target.name, target.netid);

			if (place("l_cp", ui::icon::copy, "Copy Ped", false))
				if (act::copy_ped) act::copy_ped(target.name.c_str());

			if (place("l_co", ui::icon::shirt, "Copy Outfit", false))
				if (act::copy_outfit) act::copy_outfit(target.name.c_str());

			if (place("l_fa", ui::icon::link, attached ? "Detach" : "Attach", attached))
				if (act::fake_attach) act::fake_attach(target.name.c_str(), !attached);

			if (place("l_sp", ui::icon::video, spec ? "Stop Spectate" : "Spectate", spec))
				if (act::spectate) act::spectate(target.name.c_str(), !spec);
		}

		inline auto vehicle_key(const lists_data::vehicle_row_t& r, std::unordered_map<std::string, int>& dedup) -> std::string
		{
			std::string base = r.name + "##" + r.plate;
			int& n = dedup[base];
			return base + "##" + std::to_string(n++);
		}

		inline auto render_vehicles_list() -> void
		{
			ImFont* fnt    = font->get(ui_font_bold_data, 13);
			ImFont* fnt_sm = font->get(ui_font_data, 11);
			if (!fnt || !fnt_sm) return;

			const float panel_w = ImGui::GetContentRegionAvail().x;

			widgets->list_search_field("Search vehicle", def_v::search_buf, sizeof def_v::search_buf, panel_w);

			auto rows = lists_data::snapshot_vehicles();
			rows.erase(std::remove_if(rows.begin(), rows.end(),
				[](const lists_data::vehicle_row_t& r) {
					return r.distance > settings::vehicle_esp::render_distance() || !(matches_search(r.name, def_v::search_buf) || matches_search(r.plate, def_v::search_buf));
				}),
				rows.end());
			std::sort(rows.begin(), rows.end(), [](const lists_data::vehicle_row_t& a, const lists_data::vehicle_row_t& b) { return a.distance < b.distance; });

			{
				ImFont* fc = font->get(ui_font_bold_data, 10);
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				const float  h   = SCALE(20.f);
				if (fc)
				{
					char buf[32];
					snprintf(buf, sizeof buf, "%zu IN RANGE", rows.size());
					gui->window_drawlist()->AddText(fc, fc->FontSize, ImVec2(IM_FLOOR(cur.x + SCALE(4.f)), IM_FLOOR(cur.y + (h - fc->FontSize) * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.85f), buf);
				}
				ImGui::Dummy(ImVec2(panel_w, h));
			}

			begin_scroll_styles();
			const float scroll_h = ImGui::GetContentRegionAvail().y;
			if (var->gui.reset_scroll) ImGui::SetNextWindowScroll(ImVec2(-1.f, 0.f));
			ImGui::BeginChild("##list_v_scroll", ImVec2(panel_w, scroll_h), false, ImGuiWindowFlags_NoMove);

			const float row_h   = SCALE(40.f);
			const float row_gap = SCALE(3.f);
			const float pad_x   = SCALE(6.f);
			const float ic_box  = SCALE(24.f);
			const bool  has_sb  = rows.size() * (row_h + row_gap) > scroll_h;
			const float sb_gap  = has_sb ? SCALE(10.f) : 0.f;

			std::unordered_map<std::string, int> dedup;
			std::vector<std::string> keys;
			keys.reserve(rows.size());
			for (const auto& r : rows) keys.push_back(vehicle_key(r, dedup));

			for (auto it = def_v::row_hover.begin(); it != def_v::row_hover.end(); )
			{
				bool alive = false;
				for (const auto& k : keys) if (k == it->first) { alive = true; break; }
				it = alive ? std::next(it) : def_v::row_hover.erase(it);
			}

			for (size_t i = 0; i < rows.size(); ++i)
			{
				const auto& r   = rows[i];
				const auto& key = keys[i];
				const float row_w = ImGui::GetContentRegionAvail().x - sb_gap;
				const ImVec2 cur  = ImGui::GetCursorScreenPos();
				const ImRect rr{ cur, ImVec2(cur.x + row_w, cur.y + row_h) };

				ImGui::PushID((int)i);
				ImGui::InvisibleButton("##row", ImVec2(row_w, row_h));
				const bool hovered = ImGui::IsItemHovered();
				const bool clicked = ImGui::IsItemClicked();
				ImGui::PopID();

				const bool selected = def_v::selected_vehicle == key;
				if (clicked) def_v::selected_vehicle = selected ? std::string{} : key;

				float& hv = def_v::row_hover[key];
				gui->easing(hv, (hovered || selected) ? 1.f : 0.f, 12.f, static_easing);

				ImDrawList* dl = gui->window_drawlist();
				const float rad = SCALE(8.f);
				if (selected)
				{
					dl->AddRectFilled(rr.Min, rr.Max, draw->get_clr(clr->widgets.sub_background), rad);
					dl->AddRect(rr.Min, rr.Max, draw->get_clr(clr->accent, 0.65f), rad, 0, SCALE(1.f));
				}
				else if (hv > 0.01f)
				{
					dl->AddRectFilled(rr.Min, rr.Max, draw->get_clr(clr->widgets.sub_background, 0.7f * hv), rad);
				}

				const ImVec4 tint = r.has_driver ? (r.driver_is_npc ? ImVec4(0.70f, 0.72f, 0.78f, 1.f) : clr->accent.Value) : ImVec4(0.55f, 0.57f, 0.63f, 1.f);
				const ImVec2 bmin(rr.Min.x + pad_x + SCALE(2.f), rr.GetCenter().y - ic_box * 0.5f);
				const ImVec2 bmax(bmin.x + ic_box, bmin.y + ic_box);
				dl->AddRectFilled(bmin, bmax, draw->get_clr(tint, 0.16f + 0.08f * hv), SCALE(7.f));
				ui::icon_draw(dl, ui::icon::car, ImVec2((bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f), SCALE(13.f), draw->get_clr(tint), SCALE(1.4f));

				char ds[16];
				dist_text(r.distance, ds, sizeof ds);
				const ImVec2 dsz = fnt_sm->CalcTextSizeA(fnt_sm->FontSize, FLT_MAX, 0.f, ds);
				const float  dist_right = rr.Max.x - pad_x - SCALE(4.f);
				dl->AddText(fnt_sm, fnt_sm->FontSize, ImVec2(IM_FLOOR(dist_right - dsz.x), IM_FLOOR(rr.GetCenter().y - dsz.y * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.6f + 0.4f * hv), ds);

				float tag_right = dist_right - dsz.x - SCALE(10.f);
				if (r.has_driver) status_chip(dl, tag_right, rr.GetCenter().y, r.driver_is_npc ? "NPC" : "PLAYER", tint);

				const float tx  = bmax.x + SCALE(10.f);
				const float txr = tag_right - SCALE(4.f);
				const ImU32 ncol = draw->get_clr((selected || hv > 0.5f) ? clr->widgets.text : clr->widgets.text_inactive, 0.85f + 0.15f * hv);
				if (r.plate.empty())
				{
					text_mid(dl, fnt, tx, rr.GetCenter().y, txr, ncol, r.name.c_str());
				}
				else
				{
					text_mid(dl, fnt, tx, rr.Min.y + SCALE(6.f) + fnt->FontSize * 0.5f, txr, ncol, r.name.c_str());
					dl->AddText(fnt_sm, fnt_sm->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(rr.Max.y - SCALE(7.f) - fnt_sm->FontSize)), draw->get_clr(clr->widgets.text_inactive, 0.75f), r.plate.c_str());
				}

				ImGui::Dummy(ImVec2(0.f, row_gap));
			}

			if (rows.empty())
				empty_state("No vehicles in range");

			ImGui::EndChild();
			end_scroll_styles();
		}

		inline auto render_vehicles_actions() -> void
		{
			ImFont* f_name = font->get(ui_font_bold_data, 16);
			ImFont* f_sub  = font->get(ui_font_data, 12);
			if (!f_name || !f_sub) return;

			const float panel_w = ImGui::GetContentRegionAvail().x;

			lists_data::vehicle_row_t target{};
			bool has_target = false;
			if (!def_v::selected_vehicle.empty())
			{
				std::unordered_map<std::string, int> dedup;
				for (const auto& r : lists_data::snapshot_vehicles())
					if (vehicle_key(r, dedup) == def_v::selected_vehicle) { target = r; has_target = true; break; }
			}

			if (!has_target)
			{
				empty_state("Select a vehicle");
				return;
			}

			{
				ImDrawList* dl  = gui->window_drawlist();
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				const float  h   = SCALE(52.f);
				const float  box = SCALE(36.f);
				const ImVec2 bmin(cur.x + SCALE(4.f), cur.y + (h - box) * 0.5f);
				const ImVec2 bmax(bmin.x + box, bmin.y + box);
				dl->AddRectFilled(bmin, bmax, draw->get_clr(clr->accent, 0.18f), SCALE(9.f));
				ui::icon_draw(dl, ui::icon::car, ImVec2((bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f), SCALE(18.f), draw->get_clr(clr->accent), SCALE(1.5f));

				const float tx = bmax.x + SCALE(12.f);
				text_mid(dl, f_name, tx, cur.y + SCALE(8.f) + f_name->FontSize * 0.5f, cur.x + panel_w, draw->get_clr(clr->widgets.text), target.name.c_str());

				char ds[16];
				dist_text(target.distance, ds, sizeof ds);
				char sub[96];
				if (target.plate.empty()) snprintf(sub, sizeof sub, "%s away", ds);
				else                      snprintf(sub, sizeof sub, "%s away  ·  %s", ds, target.plate.c_str());
				dl->AddText(f_sub, f_sub->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(cur.y + h - SCALE(8.f) - f_sub->FontSize)), draw->get_clr(clr->widgets.text_inactive), sub);

				ImGui::Dummy(ImVec2(panel_w, h));
				const float ly = IM_FLOOR(ImGui::GetCursorScreenPos().y) + 0.5f;
				dl->AddLine(ImVec2(cur.x, ly), ImVec2(cur.x + panel_w, ly), ui::white(0.06f), 1.f);
				ImGui::Dummy(ImVec2(panel_w, SCALE(10.f)));
			}

			namespace act = features::exploits::actions;
			const float gap    = SCALE(8.f);
			const float cell_w = IM_FLOOR((panel_w - gap) * 0.5f);
			const float cell_h = SCALE(56.f);
			int col = 0;

			auto place = [&](const char* id, ui::icon ic, const char* label) -> bool
			{
				if (col == 1) ImGui::SameLine(0.f, gap);
				const bool c = grid_button(id, ic, label, false, cell_w, cell_h);
				if (++col == 2) { col = 0; ImGui::Dummy(ImVec2(0.f, gap)); }
				return c;
			};

			const char* key = def_v::selected_vehicle.c_str();
			(void)target;

			if (place("v_unlock", ui::icon::unlock, "Unlock"))
				if (act::set_vehicle_lock) act::set_vehicle_lock(key, true);
			if (place("v_lock", ui::icon::lock, "Lock"))
				if (act::set_vehicle_lock) act::set_vehicle_lock(key, false);
		}

		inline auto two_cards(const char* left_id, void (*left)(), const char* right_id, void (*right)()) -> void
		{
			gui->begin_group();
			widgets->begin_child(left_id);
			left();
			widgets->end_child();
			gui->end_group();

			gui->sameline(0.f, SCALE(elements->content.spacing.x));

			gui->begin_group();
			widgets->begin_child(right_id);
			right();
			widgets->end_child();
			gui->end_group();
		}

		inline auto render_panels()          -> void { two_cards("lists_players_left",  render_players_list,  "lists_players_right",  render_players_actions);  }
		inline auto render_panels_vehicles() -> void { two_cards("lists_vehicles_left", render_vehicles_list, "lists_vehicles_right", render_vehicles_actions); }
	}
}
