#pragma once
#include "includes.h"
#include "../sections/fonts_shared.h"
#include "icons.h"
#include <cmath>

namespace ui
{
	inline ImU32 with_alpha(ImU32 c, float a)
	{
		const float base = (float)((c >> 24) & 0xFF);
		return (c & 0x00FFFFFFu) | ((ImU32)ImClamp(base * a, 0.f, 255.f) << 24);
	}

	inline ImU32 col(const ImVec4& c, float a = 1.f)
	{
		return draw->get_clr(c, a);
	}

	inline ImU32 white(float a)
	{
		return draw->get_clr(ImVec4(1.f, 1.f, 1.f, 1.f), a);
	}

	inline ImU32 black(float a)
	{
		return draw->get_clr(ImVec4(0.f, 0.f, 0.f, 1.f), a);
	}

	inline void check_mark(ImDrawList* dl, const ImVec2& tl, float sz, float progress, ImU32 color, float thickness)
	{
		if (progress <= 0.001f) return;

		const ImVec2 p1(tl.x + sz * 0.26f, tl.y + sz * 0.52f);
		const ImVec2 p2(tl.x + sz * 0.43f, tl.y + sz * 0.68f);
		const ImVec2 p3(tl.x + sz * 0.75f, tl.y + sz * 0.34f);
		const float  seg1 = 0.38f;
		const float  cap  = thickness * 0.5f;

		ImVec2 tip;
		dl->PathClear();
		dl->PathLineTo(p1);
		if (progress <= seg1)
		{
			const float t = progress / seg1;
			tip = ImVec2(p1.x + (p2.x - p1.x) * t, p1.y + (p2.y - p1.y) * t);
			dl->PathLineTo(tip);
		}
		else
		{
			dl->PathLineTo(p2);
			const float t = (progress - seg1) / (1.f - seg1);
			tip = ImVec2(p2.x + (p3.x - p2.x) * t, p2.y + (p3.y - p2.y) * t);
			dl->PathLineTo(tip);
		}
		dl->PathStroke(color, 0, thickness);
		dl->AddCircleFilled(p1,  cap, color, 10);
		dl->AddCircleFilled(tip, cap, color, 10);
		if (progress > seg1) dl->AddCircleFilled(p2, cap, color, 10);
	}

	inline void chevron(ImDrawList* dl, const ImVec2& c, float half, float angle, ImU32 color, float thickness)
	{
		const float cs = std::cos(angle), sn = std::sin(angle);
		auto P = [&](float x, float y) { return ImVec2(c.x + x * cs - y * sn, c.y + x * sn + y * cs); };
		const ImVec2 a = P(-half, -half * 0.5f);
		const ImVec2 b = P(0.f,    half * 0.5f);
		const ImVec2 d = P( half, -half * 0.5f);
		dl->PathClear();
		dl->PathLineTo(a);
		dl->PathLineTo(b);
		dl->PathLineTo(d);
		dl->PathStroke(color, 0, thickness);
		dl->AddCircleFilled(a, thickness * 0.5f, color, 8);
		dl->AddCircleFilled(b, thickness * 0.5f, color, 8);
		dl->AddCircleFilled(d, thickness * 0.5f, color, 8);
	}

	inline void search_glyph(ImDrawList* dl, const ImVec2& c, float sz, ImU32 color, float thickness = 1.5f)
	{
		const float r  = sz * 0.34f;
		const ImVec2 lc(c.x - sz * 0.10f, c.y - sz * 0.10f);
		const float hx = r * 0.7071f;
		dl->AddCircle(lc, r, color, 20, thickness);
		dl->AddLine(ImVec2(lc.x + hx, lc.y + hx), ImVec2(c.x + sz * 0.42f, c.y + sz * 0.42f), color, thickness);
	}

	inline void close_glyph(ImDrawList* dl, const ImVec2& c, float half, ImU32 color, float thickness = 1.5f)
	{
		dl->AddLine(ImVec2(c.x - half, c.y - half), ImVec2(c.x + half, c.y + half), color, thickness);
		dl->AddLine(ImVec2(c.x + half, c.y - half), ImVec2(c.x - half, c.y + half), color, thickness);
	}

	inline void plus_glyph(ImDrawList* dl, const ImVec2& c, float half, ImU32 color, float thickness = 1.5f)
	{
		dl->AddLine(ImVec2(c.x - half, c.y), ImVec2(c.x + half, c.y), color, thickness);
		dl->AddLine(ImVec2(c.x, c.y - half), ImVec2(c.x, c.y + half), color, thickness);
	}

	inline void gear(ImDrawList* dl, const ImVec2& c, float r, ImU32 color)
	{
		icon_draw(dl, icon::gear, c, r * 2.f, color);
	}

	inline void gear_rect(ImDrawList* dl, const ImRect& rect, ImU32 color)
	{
		const ImVec2 c = rect.GetCenter();
		gear(dl, c, ImMin(rect.GetWidth(), rect.GetHeight()) * 0.5f, color);
	}

	inline float chip(ImDrawList* dl, ImFont* fnt, float right, float cy, const char* text, ImU32 bg, ImU32 border, ImU32 txt, float pad_x, float h, float rounding, float min_w = 0.f)
	{
		if (!fnt) return 0.f;
		const ImVec2 ts = fnt->CalcTextSizeA(fnt->FontSize, FLT_MAX, 0.f, text);
		const float  w  = ImMax(min_w, ts.x + pad_x * 2.f);
		const ImVec2 a(IM_FLOOR(right - w), IM_FLOOR(cy - h * 0.5f));
		const ImVec2 b(IM_FLOOR(right), IM_FLOOR(cy + h * 0.5f));
		dl->AddRectFilled(a, b, bg, rounding);
		if ((border >> 24) & 0xFF) dl->AddRect(a, b, border, rounding, 0, 1.f);
		dl->AddText(fnt, fnt->FontSize, ImVec2(IM_FLOOR((a.x + b.x - ts.x) * 0.5f), IM_FLOOR(cy - ts.y * 0.5f)), txt, text);
		return w;
	}

	inline void popup_begin(const std::string& id, const ImVec2& pos, float width, float alpha, float rounding, const ImVec2& padding, const ImVec2& spacing)
	{
		gui->push_var(style_var_alpha, alpha);
		gui->push_var(style_var_window_rounding, rounding);
		gui->push_var(style_var_popup_border_size, SCALE(1));
		gui->push_var(style_var_window_padding, padding);
		gui->push_var(style_var_item_spacing, spacing);
		gui->push_color(style_col_popup_bg, draw->get_clr(clr->window.background));
		gui->push_color(style_col_border, draw->get_clr(clr->window.stroke));
		gui->set_next_window_pos(pos);
		gui->set_next_window_size(ImVec2(width, 0.f));
		gui->begin(id, nullptr, window_flags_tooltip | window_flags_always_use_window_padding | window_flags_no_saved_settings | window_flags_no_focus_on_appearing | window_flags_always_auto_resize | window_flags_no_decoration | window_flags_no_scrollbar | window_flags_no_scroll_with_mouse);
	}

	inline void popup_end()
	{
		gui->end();
		gui->pop_color(2);
		gui->pop_var(5);
	}

	inline void row_hover(ImDrawList* dl, const ImRect& row, float k, float rounding)
	{
		if (k <= 0.01f) return;
		dl->AddRectFilled(row.Min, row.Max, white(0.03f * k), rounding);
	}

	inline bool first_row(const ImRect& row)
	{
		ImGuiWindow* w = GImGui->CurrentWindow;
		return row.Min.y <= w->Pos.y - w->Scroll.y + w->WindowPadding.y + 1.f;
	}

	inline void row_sep(ImDrawList* dl, const ImRect& row, float inset = 0.f)
	{
		if (first_row(row)) return;
		const float y = IM_FLOOR(row.Min.y) + 0.5f;
		dl->AddLine(ImVec2(row.Min.x + inset, y), ImVec2(row.Max.x - inset, y), white(0.05f), 1.f);
	}
}
