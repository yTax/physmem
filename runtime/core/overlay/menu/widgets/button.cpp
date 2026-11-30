#include "../headers/functions.h"
#include "../headers/widgets.h"

widget_t c_widgets::button(std::string_view name)
{
    struct anim_t
    {
        float alpha{ 0 };
        float press{ 0 };
        ImVec4 text{ clr->widgets.text_inactive };
    };

    widget_t data = gui->register_item(name, ImVec2(gui->content_avail().x, SCALE(elements->button.height)));
    anim_t* anim = gui->anim_container<anim_t>(data->id);

    const float  pad   = SCALE(elements->child.row_pad);
    const float  in_h  = SCALE(elements->button.inner);
    const float  cy    = data->rect.GetCenter().y;
    const ImRect btn(ImVec2(data->rect.Min.x + pad, IM_FLOOR(cy - in_h * 0.5f)), ImVec2(data->rect.Max.x - pad, IM_FLOOR(cy + in_h * 0.5f)));

    const bool disabled_scope = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
    const bool hovered        = !disabled_scope && btn.Contains(gui->mouse_pos()) && gui->is_window_hovered();
    const bool down           = hovered && gui->mouse_down(mouse_button_left);

    data->value_changed = hovered && gui->mouse_clicked(mouse_button_left);

    gui->easing(anim->alpha, hovered ? 1.f : 0.f, 10.f, static_easing);
    gui->easing(anim->press, down ? 1.f : 0.f, 16.f, static_easing);
    gui->easing(anim->text, hovered ? clr->widgets.text.Value : clr->widgets.text_inactive.Value, 16.f, dynamic_easing);

    ImDrawList* dl = gui->window_drawlist();
    const float r  = SCALE(elements->button.rounding);

    ui::row_sep(dl, data->rect, 0.f);

    draw->rect_filled(dl, btn.Min, btn.Max, draw->get_clr(ImLerp(clr->widgets.background.Value, clr->widgets.sub_background.Value, anim->alpha)), r);
    if (anim->press > 0.01f)
        draw->rect_filled(dl, btn.Min, btn.Max, draw->get_clr(clr->accent, 0.14f * anim->press), r);
    draw->rect(dl, btn.Min, btn.Max, draw->get_clr(ImLerp(clr->widgets.stroke.Value, clr->widgets.sub_stroke.Value, anim->alpha)), r, 0, SCALE(1));
    draw->text_clipped(dl, font->get(ui_font_data, 14), btn.Min, btn.Max, draw->get_clr(anim->text), name.data(), gui->text_end(name.data()), NULL, ImVec2(0.5f, 0.5f));

    return data;
}
