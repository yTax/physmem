#pragma once

namespace overlay
{
	namespace draw
	{
		auto draw_box(float x, float y, float w, float h, float* color, float thickness = 1.5f) -> void
		{
			auto dl = ImGui::GetBackgroundDrawList();

			dl->AddRect(ImVec2(x - 1, y - 1), ImVec2(x + w + 1, y + h + 1), ImColor(0, 0, 0, 180), 0, 0, 1.0f);
			dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), overlay::ft_im(color), 0, 0, thickness);
			dl->AddRect(ImVec2(x + 1, y + 1), ImVec2(x + w - 1, y + h - 1), ImColor(0, 0, 0, 180), 0, 0, 1.0f);
		}

		auto draw_line(float x1, float y1, float x2, float y2, float* color, float thickness = 1.5f) -> void
		{
			auto dl = ImGui::GetBackgroundDrawList();

			dl->AddLine(ImVec2(x1, y1), ImVec2(x2, y2), overlay::ft_im(color), thickness);
		}

		auto draw_rect_filled(float x, float y, float w, float h, ImU32 color, float rounding = 0.f) -> void
		{
			ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), color, rounding);
		}

		auto draw_text(ImVec2 screen, std::string txt, float* color, bool outlined, bool centered, float font_scale = 14.0f) -> void
		{
			if (txt.empty()) return;

			ImVec2 font_size = ImGui::CalcTextSize(txt.c_str(), 0, false, -1.0f);
			ImVec2 position = !centered ? screen : ImVec2(screen.x - (font_size.x / 2), screen.y);

			const float screen_width = overlay::utils::overlay_size.x;
			const float screen_height = overlay::utils::overlay_size.y;

			if (position.x < 0 || position.y < 0 || position.x + font_size.x > screen_width || position.y + font_size.y > screen_height)
				return;

			if (outlined)
			{
				ImGui::GetBackgroundDrawList()->AddText(overlay::utils::overlay_font, font_scale, ImVec2(position.x + 1, position.y + 0), ImGui::GetColorU32(ImVec4(0, 0, 0, 0.4f)), txt.c_str());
				ImGui::GetBackgroundDrawList()->AddText(overlay::utils::overlay_font, font_scale, ImVec2(position.x + 0, position.y + 1), ImGui::GetColorU32(ImVec4(0, 0, 0, 0.4f)), txt.c_str());
				ImGui::GetBackgroundDrawList()->AddText(overlay::utils::overlay_font, font_scale, ImVec2(position.x - 1, position.y + 0), ImGui::GetColorU32(ImVec4(0, 0, 0, 0.4f)), txt.c_str());
				ImGui::GetBackgroundDrawList()->AddText(overlay::utils::overlay_font, font_scale, ImVec2(position.x + 0, position.y - 1), ImGui::GetColorU32(ImVec4(0, 0, 0, 0.4f)), txt.c_str());
			}

			ImGui::GetBackgroundDrawList()->AddText(overlay::utils::overlay_font, font_scale, position, overlay::ft_im(color), txt.c_str());
		}

		auto draw_text_font(ImFont* font, ImVec2 screen, const std::string& txt, float* color, bool outlined, bool centered, float font_scale = 14.0f, float* outline_rgba = nullptr, float outline_thick = 1.0f) -> void
		{
			if (txt.empty() || !font) return;

			ImVec2 font_size = font->CalcTextSizeA(font_scale, FLT_MAX, 0.f, txt.c_str());
			ImVec2 position  = !centered ? screen : ImVec2(screen.x - (font_size.x / 2), screen.y);

			const float screen_width  = overlay::utils::overlay_size.x;
			const float screen_height = overlay::utils::overlay_size.y;

			if (position.x < 0 || position.y < 0 || position.x + font_size.x > screen_width || position.y + font_size.y > screen_height)
				return;

			auto* dl = ImGui::GetBackgroundDrawList();

			if (outlined)
			{
				ImU32 shadow = outline_rgba
					? ImGui::ColorConvertFloat4ToU32(ImVec4(outline_rgba[0], outline_rgba[1], outline_rgba[2], outline_rgba[3]))
					: ImGui::GetColorU32(ImVec4(0, 0, 0, 0.85f));
				const float t = outline_thick;
				dl->AddText(font, font_scale, ImVec2(position.x + t, position.y + 0), shadow, txt.c_str());
				dl->AddText(font, font_scale, ImVec2(position.x - t, position.y + 0), shadow, txt.c_str());
				dl->AddText(font, font_scale, ImVec2(position.x + 0, position.y + t), shadow, txt.c_str());
				dl->AddText(font, font_scale, ImVec2(position.x + 0, position.y - t), shadow, txt.c_str());
				if (t >= 1.5f)
				{
					dl->AddText(font, font_scale, ImVec2(position.x + t, position.y + t), shadow, txt.c_str());
					dl->AddText(font, font_scale, ImVec2(position.x - t, position.y - t), shadow, txt.c_str());
					dl->AddText(font, font_scale, ImVec2(position.x + t, position.y - t), shadow, txt.c_str());
					dl->AddText(font, font_scale, ImVec2(position.x - t, position.y + t), shadow, txt.c_str());
				}
			}

			dl->AddText(font, font_scale, position, overlay::ft_im(color), txt.c_str());
		}
	}
}
