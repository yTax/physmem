#include "../headers/functions.h"
#include "../headers/widgets.h"

template <typename T>
widget_t range_ex(std::string_view name, T* callback, T* callback_two, T min, T max, T range, std::string_view format)
{
    struct anim_t
    {
        float offset[2]{ 0, 0 };
        bool grab_active[2]{ false, false };
        float hover{ 0 };
        T slow_value[2]{ 0, 0 };
    };

    widget_t data = gui->register_item(name, ImVec2(gui->content_avail().x, SCALE(elements->slider.height)));
    anim_t* anim = gui->anim_container<anim_t>(data->id);

    const float knob  = SCALE(elements->slider.size);
    const float track = SCALE(elements->slider.track);
    const float  pad = SCALE(elements->child.row_pad);
    const ImRect hit{ ImVec2(data->rect.Min.x + pad, data->rect.Max.y - SCALE(22.f)), ImVec2(data->rect.Max.x - pad, data->rect.Max.y - SCALE(2.f)) };
    const float  cy = data->rect.Max.y - SCALE(12.f);

    bool hovered, held;
    bool pressed = gui->button_behavior(hit, data->id, &hovered, &held);
    (void)pressed;

    const float x0 = hit.Min.x + knob * 0.5f;
    const float x1 = hit.Max.x - knob * 0.5f;
    const float span = ImMax(1.f, x1 - x0);

    const float grab_offset  = static_cast<float>((*callback - min))     / static_cast<float>(max - min) * span;
    const float grab_offset2 = static_cast<float>((*callback_two - min)) / static_cast<float>(max - min) * span;

    const float t = ImSaturate((gui->mouse_pos().x - x0) / span);

    data->value_changed = held;

    if (data->value_changed)
    {
        float dist_to_grab1 = std::abs(gui->mouse_pos().x - (x0 + anim->offset[0]));
        float dist_to_grab2 = std::abs(gui->mouse_pos().x - (x0 + anim->offset[1]));

        if (dist_to_grab1 < dist_to_grab2 && !anim->grab_active[1])
            anim->grab_active[0] = true;

        if (dist_to_grab2 < dist_to_grab1 && !anim->grab_active[0])
            anim->grab_active[1] = true;
    }
    else
    {
        anim->grab_active[0] = false;
        anim->grab_active[1] = false;
    }

    if (anim->grab_active[0])
    {
        T new_value = static_cast<T>(min + t * (max - min));
        *callback = ImClamp(new_value, min, *callback_two - range);
    }

    if (anim->grab_active[1])
    {
        T new_value = static_cast<T>(min + t * (max - min));
        *callback_two = ImClamp(new_value, *callback + range, max);
    }

    const bool row_hot = data->hovered && gui->is_window_hovered();

    gui->easing(anim->offset[0], grab_offset, 20.f, dynamic_easing);
    gui->easing(anim->offset[1], grab_offset2, 20.f, dynamic_easing);
    gui->easing(anim->hover, row_hot || held ? 1.f : 0.f, 10.f, static_easing);

    ImDrawList* dl = gui->window_drawlist();

    ui::row_sep(dl, data->rect, 0.f);
    ui::row_hover(dl, data->rect, anim->hover, SCALE(6.f));

    dl->AddRectFilled(ImVec2(hit.Min.x, cy - track * 0.5f), ImVec2(hit.Max.x, cy + track * 0.5f), draw->get_clr(clr->widgets.sub_background), track);

    const float kx0 = x0 + anim->offset[0];
    const float kx1 = x0 + anim->offset[1];
    dl->AddRectFilled(ImVec2(kx0, cy - track * 0.5f), ImVec2(ImMax(kx0, kx1), cy + track * 0.5f), draw->get_clr(clr->accent), track);

    for (int k = 0; k < 2; ++k)
    {
        const float kx = k == 0 ? kx0 : kx1;
        const float kr = knob * 0.5f * (anim->grab_active[k] ? 1.12f : 1.f);
        dl->AddCircleFilled(ImVec2(kx, cy), kr + SCALE(1.5f), draw->get_clr(clr->window.background), 24);
        dl->AddCircleFilled(ImVec2(kx, cy), kr, draw->get_clr(clr->widgets.text), 24);
    }

    T* data_ptr = static_cast<T*>(callback);
    T target_value = *data_ptr;

    if constexpr (std::is_arithmetic_v<T>) {

        T step = (target_value - anim->slow_value[0]) * gui->fixed_speed(15.f);
        if (step == 0 && anim->slow_value[0] != target_value) step = (target_value > anim->slow_value[0]) ? 1 : -1;
        anim->slow_value[0] += step;
    }

    char value_buf1[64];
    snprintf(value_buf1, sizeof(value_buf1), format.data(), anim->slow_value[0]);

    T* data_ptr_2 = static_cast<T*>(callback_two);
    T target_value_2 = *data_ptr_2;

    if constexpr (std::is_arithmetic_v<T>) {

        T step = (target_value_2 - anim->slow_value[1]) * gui->fixed_speed(15.f);
        if (step == 0 && anim->slow_value[1] != target_value_2) step = (target_value_2 > anim->slow_value[1]) ? 1 : -1;
        anim->slow_value[1] += step;
    }

    char value_buf2[64];
    snprintf(value_buf2, sizeof(value_buf2), format.data(), anim->slow_value[1]);

    const std::string both = std::string(value_buf1) + "  -  " + value_buf2;

    const ImVec2 top_min(data->rect.Min.x + pad, data->rect.Min.y + SCALE(4.f));
    const ImVec2 top_max(data->rect.Max.x - pad, hit.Min.y);
    ImFont* f_val = font->get(ui_font_bold_data, 12);
    const ImVec2 vs = f_val ? f_val->CalcTextSizeA(f_val->FontSize, FLT_MAX, 0.f, both.c_str()) : ImVec2(0, 0);
    const float  vw = vs.x + SCALE(12.f);
    const float  vh = SCALE(18.f);
    const ImVec2 va(IM_FLOOR(top_max.x - vw), IM_FLOOR((top_min.y + top_max.y) * 0.5f - vh * 0.5f));
    const ImVec2 vb(IM_FLOOR(top_max.x), va.y + vh);
    dl->AddRectFilled(va, vb, draw->get_clr(clr->widgets.background), SCALE(5.f));
    dl->AddRect(va, vb, draw->get_clr(clr->widgets.stroke), SCALE(5.f), 0, SCALE(1.f));
    if (f_val)
        dl->AddText(f_val, f_val->FontSize, ImVec2(IM_FLOOR((va.x + vb.x - vs.x) * 0.5f), IM_FLOOR((va.y + vb.y - vs.y) * 0.5f)), draw->get_clr(clr->widgets.text), both.c_str());

    draw->text_clipped(dl, font->get(ui_font_data, 14), top_min, ImVec2(va.x - SCALE(8.f), top_max.y),
        draw->get_clr(row_hot ? clr->widgets.text : clr->widgets.text_inactive), name.data(), gui->text_end(name.data()), NULL, ImVec2(0.f, 0.5f));

    if (var->gui.section_alpha == 0.f || var->gui.sub_section_alpha == 0.f)
    {
        anim->offset[0] = 0.f;
        anim->offset[1] = 0.f;
    }

    return data;
}

widget_t c_widgets::range_int(std::string_view key)
{
    range_int_t* data = cfg->fill<range_int_t>(key.data());

    return range_ex(data->name, &data->callback, &data->callback_two, data->min, data->max, data->range, data->format);
}

widget_t c_widgets::range_float(std::string_view key)
{
    range_float_t* data = cfg->fill<range_float_t>(key.data());

    return range_ex(data->name, &data->callback, &data->callback_two, data->min, data->max, data->range, data->format);
}
