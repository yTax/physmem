#include "../headers/functions.h"
#include "../headers/widgets.h"

bool c_widgets::head_circle_cog(std::string_view style_key, std::string_view size_key, std::string_view thickness_key)
{
    struct anim_t
    {
        bool   window_opened { false };
        bool   window_hovered{ false };
        float  window_alpha  { 0.f };
        float  window_offset { 0.f };
        ImVec4 icon          { clr->widgets.text_inactive };
    };

    ImRect cog_rect = var->gui.color_edit_rect;

    ImGuiID id = gui->get_window()->GetID(("cfg_" + std::string(style_key)).data());
    anim_t* anim = gui->anim_container<anim_t>(id);

    bool hovered_cog = cog_rect.Contains(gui->mouse_pos()) && gui->is_window_hovered();

    if ((hovered_cog && gui->mouse_clicked(mouse_button_left))
     || (anim->window_opened && gui->mouse_clicked(mouse_button_left) && !anim->window_hovered))
        anim->window_opened = !anim->window_opened;

    gui->easing(anim->icon, (hovered_cog || anim->window_alpha > 0.f) ? clr->widgets.text.Value : clr->widgets.text_inactive.Value, 16.f, dynamic_easing);
    gui->easing(anim->window_alpha,  anim->window_opened ? 1.f : 0.f, 8.f,  static_easing);
    gui->easing(anim->window_offset, anim->window_opened ? elements->keybind.window_padding : 0.f, 16.f, dynamic_easing);

    ui::gear_rect(gui->window_drawlist(), ImRect(ImVec2(cog_rect.GetCenter().x - SCALE(7.f), cog_rect.GetCenter().y - SCALE(7.f)), ImVec2(cog_rect.GetCenter().x + SCALE(7.f), cog_rect.GetCenter().y + SCALE(7.f))), draw->get_clr(anim->icon));

    var->gui.color_edit_rect = ImRect(cog_rect.Min - SCALE(elements->checkbox.add_size * 2, 0), cog_rect.GetBL() - SCALE(elements->checkbox.add_size, 0));

    if (anim->window_alpha >= 0.01f)
    {
        gui->push_var(style_var_alpha,              anim->window_alpha);
        gui->push_var(style_var_window_rounding,    SCALE(elements->keybind.rounding + 3.f));
        gui->push_var(style_var_popup_border_size,  SCALE(1));
        gui->push_var(style_var_window_padding,     SCALE(elements->keybind.padding));
        gui->push_var(style_var_item_spacing,       SCALE(elements->keybind.spacing));
        gui->push_color(style_col_popup_bg, draw->get_clr(clr->window.background));
        gui->push_color(style_col_border,   draw->get_clr(clr->window.stroke));

        gui->set_next_window_pos(ImVec2(cog_rect.GetCenter().x - SCALE(elements->keybind.width / 2), cog_rect.Max.y + anim->window_offset));
        gui->set_next_window_size(SCALE(elements->keybind.width, 0));

        gui->begin("cfg_window" + std::to_string(id), nullptr, window_flags_tooltip | window_flags_always_use_window_padding | window_flags_no_saved_settings | window_flags_no_focus_on_appearing | window_flags_always_auto_resize | window_flags_no_decoration | window_flags_no_scrollbar | window_flags_no_scroll_with_mouse);
        {
            if (GImGui->ActiveId == 0)
                gui->set_window_focus();

            anim->window_hovered = gui->is_window_hovered()
                || (GImGui->HoveredWindow && (
                    strstr(GImGui->HoveredWindow->Name, "coloredit_window") ||
                    strstr(GImGui->HoveredWindow->Name, "dropdown_window")));

            ImRect prev_rect = var->gui.color_edit_rect;

            widgets->dropdown(style_key);
            widgets->slider_float(size_key);
            widgets->slider_float(thickness_key);

            var->gui.color_edit_rect = prev_rect;
        }
        gui->end();

        gui->pop_color(2);
        gui->pop_var(5);
    }

    return false;
}
