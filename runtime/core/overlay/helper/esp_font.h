#pragma once

#include <core/overlay/menu/headers/fonts.h>
#include <core/overlay/menu/data/fonts.h>
#include <core/overlay/menu/data/custom_font_data.h>

namespace overlay::esp_font
{
	inline auto quantize(float sz) -> int
	{
		int i = (int)(sz + 0.5f);
		if (i < 8)  i = 8;
		if (i > 32) i = 32;
		return i;
	}

	inline auto get(float size_hint = -1.f) -> ImFont*
	{
		const float raw = size_hint > 0.f ? size_hint : settings::esp::font_size();
		const int   sz  = quantize(raw);
		const int   ch  = settings::esp::font_choice();
		ImFont* f = nullptr;
		switch (ch)
		{
		case 1:  f = font->get(custom_font_data,  (float)sz); break;
		case 2:  f = ::overlay::utils::name_font;             break;
		default: f = font->get(onest_medium_data, (float)sz); break;
		}
		return f;
	}

	inline auto get_size(float scale = 1.f) -> float
	{
		return (float)quantize(settings::esp::font_size() * scale);
	}

	inline auto draw(ImVec2 pos, const std::string& txt, float* color, bool centered = false, float scale_hint = -1.f) -> void
	{
		const float sz = scale_hint > 0.f ? scale_hint : settings::esp::font_size();
		ImFont* f = get(sz);
		if (!f) return;
		const bool  outline_on = settings::esp::font_outline();
		float* const out_col   = settings::esp::font_outline_color();
		const float  thick     = settings::esp::font_outline_thickness();
		::overlay::draw::draw_text_font(f, pos, txt, color, outline_on, centered, sz,
			outline_on ? out_col : nullptr, thick);
	}
}
