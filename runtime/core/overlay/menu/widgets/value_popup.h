#pragma once

#include <functional>
#include <string>

namespace value_popup
{
	inline bool                                       request_open = false;
	inline bool                                       is_open      = false;
	inline char                                       buf[64]      = {};
	inline float                                      lo           = 0.f;
	inline float                                      hi           = 0.f;
	inline bool                                       is_int       = false;
	inline std::string                                title;
	inline std::string                                range_str;
	inline std::function<void(const std::string&)>    apply_fn;

	inline auto request(const std::string& name, const std::string& current_str,
	                    float min_val, float max_val, bool integer,
	                    std::function<void(const std::string&)> fn) -> void
	{
		title = name;
		{
			auto pos = title.find("##");
			if (pos != std::string::npos) title.erase(pos);
		}
		std::snprintf(buf, sizeof buf, "%s", current_str.c_str());
		lo = min_val; hi = max_val; is_int = integer;
		char rb[64];
		if (integer) std::snprintf(rb, sizeof rb, "Range: %d - %d", (int)min_val, (int)max_val);
		else          std::snprintf(rb, sizeof rb, "Range: %g - %g", min_val, max_val);
		range_str = rb;
		apply_fn  = std::move(fn);
		request_open = true;
	}

	inline auto styled_button(const char* label, const ImVec2& size, ImVec4 bg, ImVec4 text_col) -> bool
	{
		ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(bg.x, bg.y, bg.z, 0.90f));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(bg.x * 1.10f, bg.y * 1.10f, bg.z * 1.10f, 1.00f));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(bg.x * 0.80f, bg.y * 0.80f, bg.z * 0.80f, 1.00f));
		ImGui::PushStyleColor(ImGuiCol_Text,          text_col);
		ImGui::PushStyleVar  (ImGuiStyleVar_FrameRounding, SCALE(5.f));
		const bool r = ImGui::Button(label, size);
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(4);
		return r;
	}

	inline auto render() -> void
	{
		if (request_open)
		{
			ImGui::OpenPopup("##value_popup_modal");
			request_open = false;
			is_open      = true;
		}

		if (!is_open) return;

		const ImVec2 display = ImGui::GetIO().DisplaySize;

		ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0.f, 0.f, 0.f, 0.55f));
		ImGui::PushStyleColor(ImGuiCol_PopupBg,          ImVec4(clr->window.background.Value.x, clr->window.background.Value.y, clr->window.background.Value.z, 0.98f));
		ImGui::PushStyleColor(ImGuiCol_Border,           ImVec4(clr->window.stroke.Value.x,     clr->window.stroke.Value.y,     clr->window.stroke.Value.z,     0.85f));
		ImGui::PushStyleColor(ImGuiCol_FrameBg,          ImVec4(clr->widgets.background.Value.x, clr->widgets.background.Value.y, clr->widgets.background.Value.z, 1.f));
		ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,   ImVec4(clr->widgets.sub_background.Value.x, clr->widgets.sub_background.Value.y, clr->widgets.sub_background.Value.z, 1.f));
		ImGui::PushStyleColor(ImGuiCol_FrameBgActive,    ImVec4(clr->widgets.sub_background.Value.x, clr->widgets.sub_background.Value.y, clr->widgets.sub_background.Value.z, 1.f));
		ImGui::PushStyleColor(ImGuiCol_Text,             ImVec4(clr->widgets.text.Value.x, clr->widgets.text.Value.y, clr->widgets.text.Value.z, 1.f));
		ImGui::PushStyleColor(ImGuiCol_TextDisabled,     ImVec4(clr->widgets.text_inactive.Value.x, clr->widgets.text_inactive.Value.y, clr->widgets.text_inactive.Value.z, 1.f));
		ImGui::PushStyleVar  (ImGuiStyleVar_WindowPadding,     SCALE(ImVec2(18.f, 18.f)));
		ImGui::PushStyleVar  (ImGuiStyleVar_WindowRounding,    SCALE(8.f));
		ImGui::PushStyleVar  (ImGuiStyleVar_PopupRounding,     SCALE(8.f));
		ImGui::PushStyleVar  (ImGuiStyleVar_WindowBorderSize,  SCALE(1.f));
		ImGui::PushStyleVar  (ImGuiStyleVar_FramePadding,      SCALE(ImVec2(8.f, 6.f)));
		ImGui::PushStyleVar  (ImGuiStyleVar_ItemSpacing,       SCALE(ImVec2(6.f, 8.f)));

		ImGui::SetNextWindowPos (ImVec2(display.x * 0.5f, display.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(SCALE(320.f), 0.f), ImGuiCond_Always);

		bool p_open = true;
		if (ImGui::BeginPopupModal("##value_popup_modal", &p_open,
			ImGuiWindowFlags_NoTitleBar
			| ImGuiWindowFlags_NoResize
			| ImGuiWindowFlags_NoMove
			| ImGuiWindowFlags_NoSavedSettings
			| ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::PushFont(font->get(ui_font_data, 15.f));

			ImU32 title_col = ImGui::GetColorU32(ImVec4(0.94f, 0.94f, 0.96f, 1.f));
			ImVec2 cur = ImGui::GetCursorScreenPos();
			ImGui::GetWindowDrawList()->AddText(font->get(ui_font_data, 15.f), 15.f, cur, title_col, title.c_str());
			ImGui::Dummy(ImVec2(0.f, SCALE(16.f)));

			ImGui::PushFont(font->get(ui_font_data, 12.f));
			ImGui::TextDisabled("%s", range_str.c_str());
			ImGui::PopFont();

			ImGui::Dummy(ImVec2(0.f, SCALE(4.f)));

			ImGui::SetNextItemWidth(-1.f);
			if (ImGui::IsWindowAppearing())
				ImGui::SetKeyboardFocusHere();
			const bool submit = ImGui::InputText("##value_input", buf, sizeof(buf),
				ImGuiInputTextFlags_EnterReturnsTrue
				| ImGuiInputTextFlags_AutoSelectAll
				| ImGuiInputTextFlags_CharsScientific);

			ImGui::Dummy(ImVec2(0.f, SCALE(10.f)));

			const float btn_w = (SCALE(320.f) - SCALE(18.f) * 2.f - SCALE(8.f)) * 0.5f;
			const float btn_h = SCALE(28.f);

			bool do_apply  = false;
			bool do_cancel = false;

			if (submit) do_apply = true;

			ImVec4 apply_bg { 0.20f, 0.55f, 0.35f, 1.f };
			ImVec4 cancel_bg{
				clr->widgets.background.Value.x * 1.8f,
				clr->widgets.background.Value.y * 1.8f,
				clr->widgets.background.Value.z * 1.8f,
				1.f
			};
			ImVec4 white_text{ 1.f, 1.f, 1.f, 1.f };

			if (styled_button("Apply",  ImVec2(btn_w, btn_h), apply_bg,  white_text))
				do_apply = true;
			ImGui::SameLine(0.f, SCALE(8.f));
			if (styled_button("Cancel", ImVec2(btn_w, btn_h), cancel_bg, white_text))
				do_cancel = true;

			if (ImGui::IsKeyPressed(ImGuiKey_Escape)) do_cancel = true;

			if (do_apply && apply_fn)
			{
				apply_fn(std::string(buf));
				ImGui::CloseCurrentPopup();
				is_open = false;
			}
			else if (do_cancel)
			{
				ImGui::CloseCurrentPopup();
				is_open = false;
			}

			ImGui::PopFont();
			ImGui::EndPopup();
		}
		else
		{
			is_open = false;
		}

		ImGui::PopStyleVar (6);
		ImGui::PopStyleColor(8);
	}
}
