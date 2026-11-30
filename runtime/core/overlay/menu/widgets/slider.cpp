#include "../headers/functions.h"
#include "../headers/widgets.h"
#include "value_popup.h"
#include <cstdlib>

template <typename T>
widget_t slider_ex(std::string_view name, T* callback, T min, T max, std::string_view format, float width = 0.f)
{
    struct anim_t
    {
        float offset{ 0 };
        float hover{ 0 };
        float grab{ 0 };
        T slow_value = 0;
    };

    float final_w = width > 0.f ? width : gui->content_avail().x;
    widget_t data = gui->register_item(name, ImVec2(final_w, SCALE(elements->slider.height)));
    anim_t* anim = gui->anim_container<anim_t>(data->id);

    const float knob   = SCALE(elements->slider.size);
    const float track  = SCALE(elements->slider.track);
    const float  pad = SCALE(elements->child.row_pad);
    const ImRect hit{ ImVec2(data->rect.Min.x + pad, data->rect.Max.y - SCALE(22.f)), ImVec2(data->rect.Max.x - pad, data->rect.Max.y - SCALE(2.f)) };
    const float  cy = data->rect.Max.y - SCALE(12.f);

    bool hovered, held;
    bool pressed = gui->button_behavior(hit, data->id, &hovered, &held);
    (void)pressed;

    const bool disabled_scope = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;

    const float x0 = hit.Min.x + knob * 0.5f;
    const float x1 = hit.Max.x - knob * 0.5f;
    const float span = ImMax(1.f, x1 - x0);
    const float grab_offset = static_cast<float>((*callback - min)) / static_cast<float>(max - min) * span;

    const float t = ImSaturate((gui->mouse_pos().x - x0) / span);
    data->value_changed = held && !disabled_scope;

    if (data->value_changed)
    {
        T new_value = static_cast<T>(min + t * (max - min));
        *callback = ImClamp(new_value, min, max);
    }

    const bool row_hot = !disabled_scope && data->hovered && gui->is_window_hovered();

    gui->easing(anim->offset, grab_offset, 20.f, dynamic_easing);
    gui->easing(anim->hover, row_hot || held ? 1.f : 0.f, 10.f, static_easing);
    gui->easing(anim->grab, held ? 1.f : 0.f, 14.f, static_easing);

    ImDrawList* dl = gui->window_drawlist();

    ui::row_sep(dl, data->rect, 0.f);
    ui::row_hover(dl, data->rect, anim->hover, SCALE(6.f));

    const ImVec2 tr_a(x0, cy - track * 0.5f);
    const ImVec2 tr_b(x1, cy + track * 0.5f);
    dl->AddRectFilled(ImVec2(hit.Min.x, tr_a.y), ImVec2(hit.Max.x, tr_b.y), draw->get_clr(clr->widgets.sub_background), track);

    const float knob_x = x0 + anim->offset;
    dl->AddRectFilled(ImVec2(hit.Min.x, tr_a.y), ImVec2(ImMax(hit.Min.x, knob_x), tr_b.y), draw->get_clr(clr->accent), track);

    const float kr = knob * 0.5f * (1.f + 0.12f * anim->grab);
    dl->AddCircleFilled(ImVec2(knob_x, cy), kr + SCALE(1.5f), draw->get_clr(clr->window.background), 24);
    dl->AddCircleFilled(ImVec2(knob_x, cy), kr, draw->get_clr(clr->widgets.text), 24);
    if (anim->grab > 0.01f)
        dl->AddCircle(ImVec2(knob_x, cy), kr + SCALE(3.f), draw->get_clr(clr->accent, 0.35f * anim->grab), 24, SCALE(2.f));

    T* data_ptr = static_cast<T*>(callback);
    T target_value = *data_ptr;

    if constexpr (std::is_arithmetic_v<T>) {

        T step = (target_value - anim->slow_value) * gui->fixed_speed(15.f);
        if (step == 0 && anim->slow_value != target_value) step = (target_value > anim->slow_value) ? 1 : -1;
        anim->slow_value += step;

        if constexpr (std::is_floating_point_v<T>) {
            if (std::fabs(anim->slow_value - target_value) < (T)0.001) anim->slow_value = target_value;
            if (anim->slow_value == (T)0) anim->slow_value = (T)0;
        }
    }

    char value_buf[64];
    snprintf(value_buf, sizeof(value_buf), format.data(), anim->slow_value);

    const ImVec2 top_min(data->rect.Min.x + pad, data->rect.Min.y + SCALE(4.f));
    const ImVec2 top_max(data->rect.Max.x - pad, hit.Min.y);
    ImFont* f_val = font->get(ui_font_bold_data, 12);
    const ImVec2 vs = f_val ? f_val->CalcTextSizeA(f_val->FontSize, FLT_MAX, 0.f, value_buf) : ImVec2(0, 0);
    const float  vw = vs.x + SCALE(12.f);
    const float  vh = SCALE(18.f);
    const ImVec2 va(IM_FLOOR(top_max.x - vw), IM_FLOOR((top_min.y + top_max.y) * 0.5f - vh * 0.5f));
    const ImVec2 vb(IM_FLOOR(top_max.x), va.y + vh);
    dl->AddRectFilled(va, vb, draw->get_clr(clr->widgets.background), SCALE(5.f));
    dl->AddRect(va, vb, draw->get_clr(clr->widgets.stroke), SCALE(5.f), 0, SCALE(1.f));
    if (f_val)
        dl->AddText(f_val, f_val->FontSize, ImVec2(IM_FLOOR((va.x + vb.x - vs.x) * 0.5f), IM_FLOOR((va.y + vb.y - vs.y) * 0.5f)), draw->get_clr(clr->widgets.text), value_buf);

    draw->text_clipped(dl, font->get(ui_font_data, 14), top_min, ImVec2(va.x - SCALE(8.f), top_max.y),
        draw->get_clr(row_hot ? clr->widgets.text : clr->widgets.text_inactive), name.data(), gui->text_end(name.data()), NULL, ImVec2(0.f, 0.5f));

    {
        const ImRect value_rect{ top_min, top_max };
        if (value_rect.Contains(gui->mouse_pos())
            && gui->is_window_hovered()
            && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            char cur[64];
            const char* end = gui->get_fmt(cur, callback, format);
            std::string cur_str(cur, end - cur);
            const std::string display_name(name);
            const bool integer_kind = std::is_integral_v<T>;
            const float lo = (float)min;
            const float hi = (float)max;
            T* target = callback;
            value_popup::request(display_name, cur_str, lo, hi, integer_kind,
                [target, lo, hi](const std::string& s) {
                    if constexpr (std::is_integral_v<T>) {
                        long long v = std::atoll(s.c_str());
                        if (v < (long long)lo) v = (long long)lo;
                        if (v > (long long)hi) v = (long long)hi;
                        *target = (T)v;
                    } else {
                        double v = std::atof(s.c_str());
                        if (v < (double)lo) v = (double)lo;
                        if (v > (double)hi) v = (double)hi;
                        *target = (T)v;
                    }
                });
        }
    }

    if (var->gui.section_alpha == 0.f || var->gui.sub_section_alpha == 0.f)
    {
        anim->offset = 0.f;
    }

    return data;
}

widget_t c_widgets::slider_int(std::string_view key)
{
    slider_int_t* data = cfg->fill<slider_int_t>(key.data());

    return slider_ex(data->name, &data->callback, data->min, data->max, data->format);
}

widget_t c_widgets::slider_float(std::string_view key)
{
    slider_float_t* data = cfg->fill<slider_float_t>(key.data());

    return slider_ex(data->name, &data->callback, data->min, data->max, data->format);
}

widget_t c_widgets::slider_float_raw(std::string_view name, float* value, float min, float max, std::string_view format, float width)
{
    return slider_ex<float>(name, value, min, max, format, width);
}
