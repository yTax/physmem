#pragma once

#include <core/overlay/menu/headers/includes.h>
#include <core/overlay/menu_v2/themes.h>

namespace overlay::hud
{
	struct style_t
	{
		ImU32 bg;
		ImU32 border;
		ImU32 text;
		ImU32 sub;
		ImU32 accent;
		ImU32 on_accent;
		ImU32 chip;
		ImU32 chip_border;
		ImU32 row_hover;
	};

	inline auto with_a(ImU32 c, float a) -> ImU32
	{
		const float base = (float)((c >> 24) & 0xFF);
		return (c & 0x00FFFFFFu) | ((ImU32)ImClamp(base * a, 0.f, 255.f) << 24);
	}

	inline auto style() -> style_t
	{
		style_t s {};
		s.bg          = IM_COL32( 16,  16,  19, 238);
		s.border      = IM_COL32(255, 255, 255,  18);
		s.text        = IM_COL32(238, 239, 243, 255);
		s.sub         = IM_COL32(150, 152, 160, 255);
		s.accent      = ImGui::ColorConvertFloat4ToU32(ImVec4(clr->accent.Value.x, clr->accent.Value.y, clr->accent.Value.z, 1.f));
		s.on_accent   = ImGui::ColorConvertFloat4ToU32(ImVec4(clr->on_accent.Value.x, clr->on_accent.Value.y, clr->on_accent.Value.z, 1.f));
		s.chip        = IM_COL32( 30,  30,  34, 255);
		s.chip_border = IM_COL32(255, 255, 255,  18);
		s.row_hover   = IM_COL32(255, 255, 255,   9);
		return s;
	}

	inline auto card(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, const style_t& s, float, bool highlight = false) -> void
	{
		dl->AddRectFilled(a, b, s.bg, r);
		dl->AddRect(a, b, highlight ? with_a(s.accent, 0.8f) : s.border, r, 0, 1.f);
	}

	inline auto badge(ImDrawList* dl, ImVec2 c, float sz, ui::icon ic, const style_t& s, float) -> void
	{
		const ImVec2 a(c.x - sz * 0.5f, c.y - sz * 0.5f), b(c.x + sz * 0.5f, c.y + sz * 0.5f);
		dl->AddRectFilled(a, b, with_a(s.accent, 0.16f), sz * 0.3f);
		ui::icon_draw(dl, ic, c, sz * 0.58f, s.accent, 1.4f);
	}

	inline auto count_pill(ImDrawList* dl, ImFont* f, float right, float cy, int n, const style_t& s) -> float
	{
		if (!f) return 0.f;
		char buf[16]; snprintf(buf, sizeof(buf), "%d", n);
		const ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, buf);
		const float  h  = ts.y + 4.f;
		const float  w  = ImMax(h, ts.x + 12.f);
		const ImVec2 a(right - w, cy - h * 0.5f), b(right, cy + h * 0.5f);
		dl->AddRectFilled(a, b, n > 0 ? with_a(s.accent, 0.18f) : s.chip, h * 0.5f);
		dl->AddRect(a, b, n > 0 ? with_a(s.accent, 0.45f) : s.chip_border, h * 0.5f);
		dl->AddText(f, f->FontSize, ImVec2(IM_FLOOR((a.x + b.x - ts.x) * 0.5f), IM_FLOOR(cy - ts.y * 0.5f)), n > 0 ? s.accent : s.sub, buf);
		return w;
	}

	struct drag_t
	{
		ImVec2 pos      { -1.f, -1.f };
		bool   dragging = false;
		ImVec2 offset   { 0.f, 0.f };
	};

	inline auto handle_drag(drag_t& d, ImVec2 size) -> void
	{
		const ImVec2 scr(overlay::utils::overlay_size.x, overlay::utils::overlay_size.y);
		if (overlay::utils::menu_opened)
		{
			const ImVec2 mp = ImGui::GetIO().MousePos;
			const bool in = mp.x >= d.pos.x && mp.x <= d.pos.x + size.x && mp.y >= d.pos.y && mp.y <= d.pos.y + size.y;
			if (d.dragging)
			{
				if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) d.dragging = false;
				else d.pos = ImVec2(mp.x - d.offset.x, mp.y - d.offset.y);
			}
			else if (in && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
			{
				d.dragging = true;
				d.offset   = ImVec2(mp.x - d.pos.x, mp.y - d.pos.y);
			}
		}
		else d.dragging = false;

		d.pos.x = ImClamp(d.pos.x, 0.f, ImMax(0.f, scr.x - size.x));
		d.pos.y = ImClamp(d.pos.y, 0.f, ImMax(0.f, scr.y - size.y));
	}

	struct row_t
	{
		std::string name;
		std::string value;
		int         tone = 0;
	};

	struct row_anim_t
	{
		float y     = 0.f;
		float alpha = 0.f;
		bool  alive = false;
		row_t data;
	};

	struct list_state_t
	{
		drag_t drag;
		float  w = 0.f;
		float  h = 0.f;
		std::unordered_map<std::string, row_anim_t> rows;
	};

	inline auto list_panel(list_state_t& st, const char* title, ui::icon ic, const std::vector<row_t>& live, ImVec2 default_pos, bool hide_empty) -> void
	{
		const style_t s  = style();
		const float   t  = (float)ImGui::GetTime();
		const float   dt = ImGui::GetIO().DeltaTime;
		ImDrawList*   dl = ImGui::GetForegroundDrawList();

		ImFont* f_title = font->get(ui_font_bold_data, 14);
		ImFont* f_row   = font->get(ui_font_data, 13);
		ImFont* f_chip  = font->get(ui_font_bold_data, 11);
		if (!f_title || !f_row || !f_chip) return;

		const float pad    = SCALE(10.f);
		const float head_h = SCALE(36.f);
		const float row_h  = SCALE(24.f);
		const float gap    = SCALE(3.f);
		const float r      = SCALE(10.f);

		for (auto& [k, v] : st.rows) v.alive = false;
		for (const auto& l : live)
		{
			auto& v = st.rows[l.name];
			v.alive = true;
			v.data  = l;
		}

		float content_w = SCALE(190.f);
		{
			const float tw = f_title->CalcTextSizeA(f_title->FontSize, FLT_MAX, 0.f, title).x + SCALE(28.f) + SCALE(40.f);
			content_w = ImMax(content_w, tw);
		}
		for (const auto& [k, v] : st.rows)
		{
			const float nw = f_row->CalcTextSizeA(f_row->FontSize, FLT_MAX, 0.f, v.data.name.c_str()).x;
			const float vw = f_chip->CalcTextSizeA(f_chip->FontSize, FLT_MAX, 0.f, v.data.value.c_str()).x + SCALE(16.f);
			content_w = ImMax(content_w, nw + vw + SCALE(32.f));
		}

		const int   n        = (int)live.size();
		const float target_w = content_w + pad * 2.f;
		const float target_h = head_h + (n > 0 ? SCALE(4.f) + n * row_h + (n - 1) * gap + pad : 0.f);

		if (hide_empty && n == 0 && !overlay::utils::menu_opened) return;

		if (st.w <= 0.f) st.w = target_w;
		if (st.h <= 0.f) st.h = target_h;
		st.w += (target_w - st.w) * (1.f - std::exp(-dt * 14.f));
		st.h += (target_h - st.h) * (1.f - std::exp(-dt * 14.f));

		if (st.drag.pos.x < 0.f) st.drag.pos = default_pos;
		handle_drag(st.drag, ImVec2(st.w, st.h));

		const ImVec2 a = st.drag.pos, b(a.x + st.w, a.y + st.h);
		card(dl, a, b, r, s, t, st.drag.dragging);

		const float hc = a.y + head_h * 0.5f;
		badge(dl, ImVec2(a.x + pad + SCALE(11.f), hc), SCALE(22.f), ic, s, t);
		dl->AddText(f_title, f_title->FontSize, ImVec2(a.x + pad + SCALE(30.f), IM_FLOOR(hc - f_title->FontSize * 0.5f)), s.text, title);
		count_pill(dl, f_chip, b.x - pad, hc, n, s);

		if (st.h > head_h + 1.f)
			dl->AddLine(ImVec2(a.x + pad, a.y + head_h), ImVec2(b.x - pad, a.y + head_h), with_a(s.border, 0.8f));

		dl->PushClipRect(ImVec2(a.x, a.y + head_h), b, true);

		std::vector<std::pair<std::string, row_anim_t*>> order;
		order.reserve(st.rows.size());
		int idx = 0;
		for (const auto& l : live) order.push_back({ l.name, &st.rows[l.name] });
		for (auto& [k, v] : st.rows) if (!v.alive) order.push_back({ k, &v });

		const float base_y = a.y + head_h + SCALE(4.f);
		for (auto& [name, v] : order)
		{
			const float ty = v->alive ? (float)idx * (row_h + gap) : v->y;
			if (v->alive) idx++;
			v->y     += (ty - v->y) * (1.f - std::exp(-dt * 16.f));
			v->alpha += ((v->alive ? 1.f : 0.f) - v->alpha) * (1.f - std::exp(-dt * 12.f));
			if (v->alpha < 0.01f) continue;

			const float al = v->alpha;
			const float ry = base_y + v->y;
			const float sl = (1.f - al) * SCALE(10.f);
			const ImVec2 ra(a.x + pad * 0.5f, ry), rb(b.x - pad * 0.5f, ry + row_h);
			const float  cy = (ra.y + rb.y) * 0.5f;

			const ImU32 tone = v->data.tone == 1 ? s.accent : (v->data.tone == 2 ? IM_COL32(255, 92, 100, 255) : s.sub);
			dl->AddCircleFilled(ImVec2(ra.x + SCALE(8.f) + sl, cy), SCALE(2.8f), with_a(tone, al), 12);
			dl->AddText(f_row, f_row->FontSize, ImVec2(IM_FLOOR(ra.x + SCALE(18.f) + sl), IM_FLOOR(cy - f_row->FontSize * 0.5f)), with_a(s.text, al), v->data.name.c_str());

			const ImVec2 vs = f_chip->CalcTextSizeA(f_chip->FontSize, FLT_MAX, 0.f, v->data.value.c_str());
			const float  cw = vs.x + SCALE(14.f), ch = vs.y + SCALE(6.f);
			const ImVec2 ca(rb.x - cw + sl, cy - ch * 0.5f), cb(rb.x + sl, cy + ch * 0.5f);
			dl->AddRectFilled(ca, cb, with_a(v->data.tone == 1 ? with_a(s.accent, 0.18f) : s.chip, al), SCALE(5.f));
			dl->AddRect(ca, cb, with_a(v->data.tone == 1 ? with_a(s.accent, 0.5f) : s.chip_border, al), SCALE(5.f));
			dl->AddText(f_chip, f_chip->FontSize, ImVec2(IM_FLOOR(ca.x + SCALE(7.f)), IM_FLOOR(cy - vs.y * 0.5f)), with_a(v->data.tone == 1 ? s.accent : s.text, al), v->data.value.c_str());
		}

		dl->PopClipRect();

		for (auto it = st.rows.begin(); it != st.rows.end();)
		{
			if (!it->second.alive && it->second.alpha < 0.01f) it = st.rows.erase(it);
			else ++it;
		}
	}
}
