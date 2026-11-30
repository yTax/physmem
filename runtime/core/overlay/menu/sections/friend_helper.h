#pragma once

#include <core/overlay/menu/sections/friends_data.h>
#include <core/overlay/menu/sections/lists.h>

namespace sections
{
	namespace friend_helper
	{
		inline auto caption_line(const char* text) -> void
		{
			ImFont* f = font->get(ui_font_bold_data, 10);
			const float   w   = ImGui::GetContentRegionAvail().x;
			const ImVec2  cur = ImGui::GetCursorScreenPos();
			const float   h   = SCALE(22.f);
			if (f)
				gui->window_drawlist()->AddText(f, f->FontSize, ImVec2(IM_FLOOR(cur.x + SCALE(4.f)), IM_FLOOR(cur.y + (h - f->FontSize) * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.85f), text);
			ImGui::Dummy(ImVec2(w, h));
		}

		inline auto render_left() -> void
		{
			ImFont* f_big = font->get(ui_font_bold_data, 30);
			ImFont* f_sub = font->get(ui_font_data, 12);
			if (!f_big || !f_sub) return;

			const float panel_w = ImGui::GetContentRegionAvail().x;
			ImDrawList* dl = gui->window_drawlist();

			{
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				const float  h   = SCALE(74.f);
				const float  r   = SCALE(10.f);
				dl->AddRectFilled(cur, ImVec2(cur.x + panel_w, cur.y + h), draw->get_clr(clr->accent, 0.10f), r);
				dl->AddRect(cur, ImVec2(cur.x + panel_w, cur.y + h), draw->get_clr(clr->accent, 0.35f), r, 0, SCALE(1.f));

				const float  tile = SCALE(44.f);
				const ImVec2 t_tl(cur.x + SCALE(14.f), cur.y + (h - tile) * 0.5f);
				dl->AddRectFilled(t_tl, ImVec2(t_tl.x + tile, t_tl.y + tile), draw->get_clr(clr->accent, 0.22f), SCALE(10.f));
				::ui::icon_draw(dl, ::ui::icon::users, ImVec2(t_tl.x + tile * 0.5f, t_tl.y + tile * 0.5f), SCALE(20.f), draw->get_clr(clr->accent), SCALE(1.6f));

				const size_t n = friends_data::snapshot().size();
				char num[16];
				snprintf(num, sizeof num, "%zu", n);
				const float tx = t_tl.x + tile + SCALE(14.f);
				dl->AddText(f_big, f_big->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(cur.y + SCALE(10.f))), draw->get_clr(clr->widgets.text), num);
				dl->AddText(f_sub, f_sub->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(cur.y + h - SCALE(12.f) - f_sub->FontSize)), draw->get_clr(clr->widgets.text_inactive), n == 1 ? "friend marked" : "friends marked");

				ImGui::Dummy(ImVec2(panel_w, h));
				ImGui::Dummy(ImVec2(panel_w, SCALE(8.f)));
			}

			caption_line("AIM TO ADD / REMOVE");
			widgets->checkbox("Friend Aim Bind##fh");

			{
				static constexpr const char* desc = "Press the bind while aiming at a player to add them as a friend, or to remove them if they already are. Friends are skipped by the aimbot, silent aim and triggerbot.";
				ImFont* f = font->get(ui_font_data, 12);
				const ImVec2 cur    = ImGui::GetCursorScreenPos();
				const float  wrap_w = panel_w - SCALE(8.f);
				float        h      = SCALE(34.f);
				if (f)
				{
					h = f->CalcTextSizeA(f->FontSize, FLT_MAX, wrap_w, desc).y + SCALE(4.f);
					dl->AddText(f, f->FontSize, ImVec2(IM_FLOOR(cur.x + SCALE(4.f)), IM_FLOOR(cur.y)), draw->get_clr(clr->widgets.text_inactive, 0.75f), desc, nullptr, wrap_w);
				}
				ImGui::Dummy(ImVec2(panel_w, h));
			}

			std::string status;
			uint64_t    status_ms = 0;
			if (auto fn = features::exploits::actions::friend_helper_get_status) fn(status, status_ms);
			const uint64_t now = (uint64_t)GetTickCount64();
			const bool fresh = !status.empty() && now - status_ms < 6000;

			ImGui::Dummy(ImVec2(panel_w, SCALE(6.f)));
			caption_line("LAST ACTION");
			{
				ImFont* f = font->get(ui_font_data, 12);
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				const float  h   = SCALE(34.f);
				dl->AddRectFilled(cur, ImVec2(cur.x + panel_w, cur.y + h), draw->get_clr(clr->widgets.background), SCALE(8.f));
				dl->AddCircleFilled(ImVec2(cur.x + SCALE(14.f), cur.y + h * 0.5f), SCALE(3.f), fresh ? draw->get_clr(clr->accent) : draw->get_clr(clr->widgets.text_inactive, 0.4f), 10);
				if (f)
					draw->text_clipped(dl, f, ImVec2(cur.x + SCALE(26.f), cur.y), ImVec2(cur.x + panel_w - SCALE(8.f), cur.y + h), draw->get_clr(fresh ? clr->widgets.text : clr->widgets.text_inactive, fresh ? 1.f : 0.6f), fresh ? status.c_str() : "Nothing yet", NULL, NULL, ImVec2(0.f, 0.5f));
				ImGui::Dummy(ImVec2(panel_w, h));
			}
		}

		inline auto render_right() -> void
		{
			const float panel_w = ImGui::GetContentRegionAvail().x;

			widgets->slider_float("Friend Proximity Radius##fh");
			widgets->checkbox   ("Friend Show 3D Circle##fh");
			widgets->color_edit ("Friend 3D Circle##fh_color");
			if (settings::friend_helper::show_circle())
				widgets->checkbox("Friend Show Targets##fh");

			ImGui::Dummy(ImVec2(panel_w, SCALE(10.f)));
			caption_line("BULK ACTIONS");

			const float gap    = SCALE(8.f);
			const float cell_w = IM_FLOOR((panel_w - gap) * 0.5f);
			const float cell_h = SCALE(56.f);

			if (lists::grid_button("fh_add_all", ::ui::icon::user_plus, "Add in radius", false, cell_w, cell_h))
				if (auto fn = features::exploits::actions::friend_add_by_proximity) fn();
			ImGui::SameLine(0.f, gap);
			if (lists::grid_button("fh_remove_all", ::ui::icon::user_minus, "Remove all", false, cell_w, cell_h))
				if (auto fn = features::exploits::actions::friend_remove_all) fn();
		}

		inline auto render_panels() -> void
		{
			gui->begin_group();
			widgets->begin_child("fh_bind_left");
			render_left();
			widgets->end_child();
			gui->end_group();

			gui->sameline(0.f, SCALE(elements->content.spacing.x));

			gui->begin_group();
			widgets->begin_child("fh_prox_right");
			render_right();
			widgets->end_child();
			gui->end_group();
		}
	}
}
