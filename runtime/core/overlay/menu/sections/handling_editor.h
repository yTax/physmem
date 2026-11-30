#pragma once

namespace sections::handling_editor
{
	inline auto handling_row(ImDrawList* dl,
	                          const char* label, const char* fmt,
	                          float* value, float min, float max,
	                          float row_w) -> bool
	{
		ImVec2 origin = ImGui::GetCursorScreenPos();

		const float label_h = SCALE(15.f);
		const float track_h = SCALE(6.f);
		const float track_y = origin.y + label_h + SCALE(3.f);
		const float grab_r  = SCALE(5.f);

		const ImRect text_rect(origin, ImVec2(origin.x + row_w, origin.y + label_h));
		const ImRect track_rect(ImVec2(origin.x, track_y), ImVec2(origin.x + row_w, track_y + track_h));
		const ImRect hit_rect(ImVec2(origin.x, track_y - grab_r), ImVec2(origin.x + row_w, track_y + track_h + grab_r));

		ImFont* fnt_lbl = font->get(ui_font_data, 13);
		ImFont* fnt_val = font->get(ui_font_bold_data,   13);

		draw->text_clipped(dl, fnt_lbl, text_rect.Min, text_rect.Max,
			draw->get_clr(clr->widgets.text_inactive), label, NULL, NULL, ImVec2(0.f, 0.5f));

		char vbuf[64];
		snprintf(vbuf, sizeof(vbuf), fmt, *value);
		draw->text_clipped(dl, fnt_val, text_rect.Min, text_rect.Max,
			draw->get_clr(clr->widgets.text), vbuf, NULL, NULL, ImVec2(1.f, 0.5f));

		ImGui::SetCursorScreenPos(hit_rect.Min);
		ImGui::InvisibleButton(label, hit_rect.GetSize());
		const bool hovered = ImGui::IsItemHovered();
		const bool held    = ImGui::IsItemActive();
		bool changed = false;

		float h_, s_, v_;
		ImVec4 grad_end{ 1.f, 1.f, 1.f, 1.f };
		gui->rgb_to_hsv(clr->accent.Value.x, clr->accent.Value.y, clr->accent.Value.z, h_, s_, v_);
		v_ = (v_ > 0.55f) ? (v_ - 0.55f) : 0.f;
		gui->hsv_to_rgb(h_, s_, v_, grad_end.x, grad_end.y, grad_end.z);

		const float t_norm = (max > min) ? ImSaturate((*value - min) / (max - min)) : 0.f;
		const float grab_x = track_rect.Min.x + t_norm * row_w;

		draw->rect_filled(dl, track_rect.Min, track_rect.Max,
			draw->get_clr(clr->widgets.background), track_h / 2.f);
		draw->rect(dl, track_rect.Min, track_rect.Max,
			draw->get_clr(clr->widgets.stroke), track_h / 2.f, 0, SCALE(1.f));

		if (grab_x > track_rect.Min.x + 0.5f)
		{
			draw->rect_filled_multi_color(dl,
				track_rect.Min, ImVec2(grab_x, track_rect.Max.y),
				draw->get_clr(clr->accent), draw->get_clr(grad_end),
				draw->get_clr(grad_end),     draw->get_clr(clr->accent),
				track_h / 2.f);
		}

		ImVec2 grab_center(grab_x, track_rect.GetCenter().y);
		draw->circle_filled(dl, grab_center, grab_r + SCALE(1.f),
			draw->get_clr(clr->window.background), 24);
		draw->circle_filled(dl, grab_center, grab_r,
			draw->get_clr(hovered || held ? clr->accent.Value : clr->widgets.text.Value), 24);

		if (held)
		{
			float mx = ImGui::GetIO().MousePos.x;
			float t  = ImSaturate((mx - track_rect.Min.x) / row_w);
			float nv = min + t * (max - min);
			if (nv != *value)
			{
				*value  = nv;
				changed = true;
			}
		}

		ImGui::SetCursorScreenPos(ImVec2(origin.x, hit_rect.Max.y - SCALE(2.f)));
		ImGui::Dummy(ImVec2(row_w, 0.f));
		return changed;
	}

	inline float scroll_target_g = 0.f;
	inline float scroll_eased_g  = 0.f;
	inline float open_anim_g     = 0.f;

	inline auto render_popup(ImVec2 anchor_pos = ImVec2(FLT_MAX, FLT_MAX), ImVec2 anchor_size = ImVec2(0, 0)) -> void
	{
		using namespace features::exploits::actions;

		const float target = handling_popup_open ? 1.f : 0.f;
		gui->easing(open_anim_g, target, 12.f, dynamic_easing);
		if (fabsf(open_anim_g - target) < 0.002f) open_anim_g = target;

		if (!handling_popup_open)
		{
			scroll_target_g = 0.f;
			scroll_eased_g  = 0.f;
			if (open_anim_g <= 0.001f) { open_anim_g = 0.f; return; }
		}

		ImVec2 pop_anchor;
		ImVec2 pop_size_ref;
		if (anchor_pos.x < FLT_MAX)
		{
			pop_anchor   = anchor_pos;
			pop_size_ref = anchor_size;
		}
		else
		{
			ImGuiWindow* main = ImGui::FindWindowByName("##mv2_content");
			if (!main) main = ImGui::FindWindowByName("menu");
			if (!main) return;
			pop_anchor   = main->Pos;
			pop_size_ref = main->Size;
		}

		const ImVec2 popup_size(SCALE(400.f), SCALE(560.f));
		const float  gap   = SCALE(8.f);
		const float  anim  = open_anim_g;

		ImGui::SetNextWindowPos(ImVec2(pop_anchor.x + pop_size_ref.x + gap, pop_anchor.y));
		ImGui::SetNextWindowSize(popup_size);

		gui->push_var(style_var_alpha, anim);

		ImGui::PushStyleVar(ImGuiStyleVar_Alpha,            anim);
		ImGui::PushStyleColor(ImGuiCol_WindowBg, draw->get_clr(clr->window.background));
		ImGui::PushStyleColor(ImGuiCol_Border,   draw->get_clr(clr->window.stroke));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,   SCALE(8.f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, SCALE(1.f));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,    ImVec2(SCALE(18.f), SCALE(14.f)));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,      ImVec2(SCALE(10.f), SCALE(16.f)));
		ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,    SCALE(6.f));

		ImGui::Begin("##handling_popup", nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
			ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
			ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

		ImFont* fnt_title = font->get(ui_font_bold_data,   16);
		ImFont* fnt       = font->get(ui_font_data, 14);
		ImFont* fnt_small = font->get(ui_font_data, 11);
		ImFont* fnt_sec   = font->get(ui_font_bold_data,   12);
		ImDrawList* dl    = ImGui::GetWindowDrawList();
		const float w     = ImGui::GetContentRegionAvail().x;

		ImVec2 hdr = ImGui::GetCursorScreenPos();
		draw->text_clipped(dl, fnt_title, hdr, ImVec2(hdr.x + w * 0.65f, hdr.y + SCALE(22.f)),
			draw->get_clr(clr->widgets.text), "Vehicle Handling", NULL, NULL, ImVec2(0.f, 0.f));

		const float btn_w = SCALE(70.f), btn_h = SCALE(20.f);
		ImVec2 close_min(hdr.x + w - btn_w, hdr.y);
		ImVec2 close_max(close_min.x + btn_w, close_min.y + btn_h);
		ImGui::SetCursorScreenPos(close_min);
		ImGui::InvisibleButton("##close", ImVec2(btn_w, btn_h));
		bool close_hov = ImGui::IsItemHovered();
		bool close_clk = ImGui::IsItemClicked();
		draw->rect_filled(dl, close_min, close_max,
			close_hov ? draw->get_clr(clr->widgets.sub_background) : draw->get_clr(clr->widgets.background), SCALE(3.f));
		draw->rect       (dl, close_min, close_max, draw->get_clr(clr->widgets.stroke), SCALE(3.f), 0, SCALE(1.f));
		draw->text_clipped(dl, fnt_small, close_min, close_max,
			close_hov ? draw->get_clr(clr->widgets.text) : draw->get_clr(clr->widgets.text_inactive),
			"Close", NULL, NULL, ImVec2(0.5f, 0.5f));
		if (close_clk) handling_popup_open = false;

		bool ok = handling_available && handling_available();

		ImVec2 sub_pos(hdr.x, hdr.y + SCALE(24.f));
		draw->text_clipped(dl, fnt_small, sub_pos, ImVec2(sub_pos.x + w * 0.55f, sub_pos.y + SCALE(13.f)),
			draw->get_clr(clr->widgets.text_inactive),
			ok ? "Live edit - changes apply instantly" : "",
			NULL, NULL, ImVec2(0.f, 0.f));

		const float reset_w = SCALE(70.f);
		ImVec2 reset_min(hdr.x + w - btn_w - reset_w - SCALE(6.f), hdr.y);
		ImVec2 reset_max(reset_min.x + reset_w, reset_min.y + btn_h);
		ImGui::SetCursorScreenPos(reset_min);
		ImGui::InvisibleButton("##reset_handling", ImVec2(reset_w, btn_h));
		bool reset_hov = ImGui::IsItemHovered();
		bool reset_clk = ImGui::IsItemClicked();
		draw->rect_filled(dl, reset_min, reset_max,
			reset_hov ? draw->get_clr(clr->widgets.sub_background) : draw->get_clr(clr->widgets.background), SCALE(3.f));
		draw->rect       (dl, reset_min, reset_max, draw->get_clr(clr->widgets.stroke), SCALE(3.f), 0, SCALE(1.f));
		draw->text_clipped(dl, fnt_small, reset_min, reset_max,
			reset_hov ? draw->get_clr(clr->widgets.text) : draw->get_clr(clr->widgets.text_inactive),
			"Reset", NULL, NULL, ImVec2(0.5f, 0.5f));
		if (reset_clk && handling_reset_all) handling_reset_all();

		ImVec2 div(hdr.x, hdr.y + SCALE(46.f));
		dl->AddLine(div, ImVec2(div.x + w, div.y), draw->get_clr(clr->window.stroke, 0.6f), SCALE(1.f));
		ImGui::SetCursorScreenPos(ImVec2(hdr.x, div.y + SCALE(6.f)));

		float child_top = ImGui::GetCursorScreenPos().y;
		float child_h   = (pop_anchor.y + popup_size.y) - child_top - SCALE(18.f);

		if (!ok || !handling_field_count || !handling_field_meta || !handling_read || !handling_write)
		{
			ImFont* fnt_msg = font->get(ui_font_data, 13);
			ImVec2 box_min(hdr.x, child_top);
			ImVec2 box_max(hdr.x + w, child_top + child_h);
			draw->text_clipped(dl, fnt_msg, box_min, box_max,
				draw->get_clr(clr->widgets.text_inactive),
				"Enter a vehicle to edit handling", NULL, NULL, ImVec2(0.5f, 0.5f));

			ImGui::End();
			ImGui::PopStyleVar(6);
			ImGui::PopStyleColor(2);
			gui->pop_var(1);
			return;
		}

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(SCALE(4.f), SCALE(6.f)));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,   ImVec2(SCALE(0.f),  SCALE(8.f)));
		ImGui::BeginChild("##handling_scroll", ImVec2(w, child_h), false,
			ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_AlwaysUseWindowPadding | ImGuiWindowFlags_NoScrollWithMouse);

		bool child_hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
		float wheel = ImGui::GetIO().MouseWheel;
		if (child_hovered && wheel != 0.f)
			scroll_target_g -= wheel * SCALE(40.f);

		float max_y     = ImGui::GetScrollMaxY();
		scroll_target_g = ImClamp(scroll_target_g, 0.f, max_y);

		gui->easing(scroll_eased_g, scroll_target_g, 18.f, dynamic_easing);
		ImGui::SetScrollY(scroll_eased_g);

		const float scroll_pad = SCALE(14.f);
		const float inner_w    = ImGui::GetContentRegionAvail().x - scroll_pad;
		const int   count      = handling_field_count();
		const char* last_section = nullptr;
		ImDrawList* scroll_dl  = ImGui::GetWindowDrawList();

		for (int i = 0; i < count; i++)
		{
			const handling_field_meta_t* f = handling_field_meta(i);
			if (!f) continue;

			if (f->section != last_section)
			{
				if (last_section) ImGui::Dummy(ImVec2(inner_w, SCALE(2.f)));

				ImVec2 sec = ImGui::GetCursorScreenPos();
				const float bar_h = SCALE(14.f);

				scroll_dl->AddRectFilled(sec, ImVec2(sec.x + SCALE(3.f), sec.y + bar_h),
					draw->get_clr(clr->accent), SCALE(2.f));

				draw->text_clipped(scroll_dl, fnt_sec,
					ImVec2(sec.x + SCALE(10.f), sec.y),
					ImVec2(sec.x + inner_w, sec.y + bar_h),
					draw->get_clr(clr->widgets.text),
					f->section, NULL, NULL, ImVec2(0.f, 0.5f));

				ImGui::Dummy(ImVec2(inner_w, bar_h - SCALE(2.f)));
				last_section = f->section;
			}

			float val  = handling_read(i);
			float prev = val;
			if (handling_row(scroll_dl, f->label, f->format, &val, f->min, f->max, inner_w))
			{
				if (val != prev) handling_write(i, val);
			}
		}

		ImGui::Dummy(ImVec2(inner_w, SCALE(4.f)));
		ImGui::EndChild();
		ImGui::PopStyleVar(2);

		ImGui::End();
		ImGui::PopStyleVar(6);
		ImGui::PopStyleColor(2);
		gui->pop_var(1);
	}
}
