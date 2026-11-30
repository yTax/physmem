#include "../headers/functions.h"
#include "../headers/widgets.h"

widget_t selectable(std::string_view name, bool active)
{
    struct anim_t
    {
        float alpha{ 0 };
        float hover{ 0 };
        ImVec4 text{ clr->widgets.text_inactive };
    };

    const float row_h = SCALE(elements->selectable.height);
    widget_t data = gui->register_item(name, ImVec2(gui->content_avail().x, row_h));
    anim_t* anim = gui->anim_container<anim_t>(data->id);
    const bool hov = data->hovered && gui->is_window_hovered();
    data->value_changed = hov && gui->mouse_clicked(mouse_button_left);

    gui->easing(anim->alpha, active ? 1.f : 0.f, 10.f, static_easing);
    gui->easing(anim->hover, hov ? 1.f : 0.f, 12.f, static_easing);
    gui->easing(anim->text, (active || hov) ? clr->widgets.text.Value : clr->widgets.text_inactive.Value, 16.f, dynamic_easing);

    ImDrawList* dl = gui->window_drawlist();

    if (anim->hover > 0.01f || anim->alpha > 0.01f)
        dl->AddRectFilled(data->rect.Min, data->rect.Max, ui::white(0.05f * ImMax(anim->hover, anim->alpha * 0.7f)), SCALE(5.f));

    const float pad_x  = SCALE(elements->selectable.padding);
    const float chk_sz = SCALE(12.f);

    draw->text_clipped(dl, font->get(ui_font_data, 14),
        ImVec2(data->rect.Min.x + pad_x, data->rect.Min.y),
        ImVec2(data->rect.Max.x - chk_sz - pad_x * 1.5f, data->rect.Max.y),
        draw->get_clr(anim->text),
        name.data(), gui->text_end(name.data()), NULL, ImVec2(0.f, 0.5f));

    if (anim->alpha > 0.01f)
    {
        const ImVec2 c(data->rect.Max.x - pad_x - chk_sz * 0.5f, data->rect.GetCenter().y);
        ui::check_mark(dl, ImVec2(c.x - chk_sz * 0.5f, c.y - chk_sz * 0.5f), chk_sz, anim->alpha, draw->get_clr(clr->accent, anim->alpha), SCALE(1.6f));
    }

    return data;
}

bool begin_dropdown(std::string_view name, std::string& preview, int val, widget_t& data, bool multi = false)
{
    struct anim_t
    {
        bool opened{ false };
        bool hovered{ false };
        int stored_val{ -1 };
        float alpha{ 0 };
        float rotate{ 0 };
        float offset{ 0 };
        float hover{ 0 };
        ImVec4 label_text{ clr->widgets.text_inactive };
        ImVec4 btn_bg    { clr->widgets.background };
    };

    const float avail_w   = gui->content_avail().x;
    const float row_h     = SCALE(elements->dropdown.height);
    const float btn_h     = SCALE(elements->dropdown.size);
    const float pad       = SCALE(elements->child.row_pad);
    const float pad_x     = SCALE(elements->dropdown.padding);
    const float arrow_sz  = SCALE(4.f);

    const bool  has_label = gui->text_end(name.data()) != name.data();
    const float field_w   = has_label
        ? ImClamp(IM_FLOOR(avail_w * elements->dropdown.field_ratio), SCALE(elements->dropdown.field_min), SCALE(elements->dropdown.field_max))
        : avail_w - pad * 2.f;

    data = gui->register_item(name, ImVec2(avail_w, row_h));
    anim_t* anim = gui->anim_container<anim_t>(data->id);

    anim->stored_val = val;
    const int visible = ImMin(val, 6);

    const ImRect row = data->rect;
    const ImRect btn(ImVec2(IM_FLOOR(row.Max.x - pad - field_w), IM_FLOOR(row.GetCenter().y - btn_h * 0.5f)), ImVec2(IM_FLOOR(row.Max.x - pad), IM_FLOOR(row.GetCenter().y + btn_h * 0.5f)));

    const bool row_hover = gui->is_window_hovered() && row.Contains(gui->mouse_pos());
    const bool btn_hover = gui->is_window_hovered() && btn.Contains(gui->mouse_pos());

    {
        const float slot_w = SCALE(elements->checkbox.add_size);
        var->gui.color_edit_rect = ImRect(ImVec2(btn.Min.x - SCALE(8.f) - slot_w, row.Min.y), ImVec2(btn.Min.x - SCALE(8.f), row.Max.y));
    }

    if (anim->opened)
    {
        if (gui->mouse_clicked(mouse_button_left))
            anim->opened = false;
    }
    else
    {
        if (btn_hover && gui->mouse_clicked(mouse_button_left))
            anim->opened = true;
    }

    const bool active_state = anim->opened;

    gui->easing(anim->alpha, anim->opened ? 1.f : 0.f, 8.f, static_easing);
    gui->easing(anim->rotate, anim->opened ? 1.f : 0.f, 16.f, dynamic_easing);
    gui->easing(anim->offset, anim->opened ? elements->dropdown.window_padding : 0.f, 16.f, dynamic_easing);
    gui->easing(anim->hover, row_hover ? 1.f : 0.f, 10.f, static_easing);

    ImVec4 label_target = active_state || row_hover ? clr->widgets.text.Value : clr->widgets.text_inactive.Value;
    ImVec4 bg_target = (active_state || btn_hover) ? clr->widgets.sub_background.Value : clr->widgets.background.Value;
    gui->easing(anim->label_text, label_target, 24.f, dynamic_easing);
    gui->easing(anim->btn_bg,     bg_target,    24.f, dynamic_easing);

    ImDrawList* dl = gui->window_drawlist();

    ui::row_sep(dl, row, 0.f);
    ui::row_hover(dl, row, anim->hover, SCALE(6.f));

    if (has_label)
        draw->text_clipped(dl, font->get(ui_font_data, 14),
            ImVec2(row.Min.x + pad, row.Min.y), ImVec2(btn.Min.x - SCALE(10.f), row.Max.y),
            draw->get_clr(anim->label_text),
            name.data(), gui->text_end(name.data()), NULL, ImVec2(0.f, 0.5f));

    const float btn_r = SCALE(elements->dropdown.rounding);
    draw->rect_filled(dl, btn.Min, btn.Max, draw->get_clr(anim->btn_bg), btn_r);
    draw->rect       (dl, btn.Min, btn.Max, draw->get_clr(active_state ? clr->accent.Value : ((btn_hover) ? clr->widgets.sub_stroke.Value : clr->widgets.stroke.Value), active_state ? 0.7f : 1.f), btn_r, 0, SCALE(1.f));

    const float arrow_gap = SCALE(12.f);
    draw->text_clipped(dl, font->get(ui_font_data, 14),
        ImVec2(btn.Min.x + pad_x, btn.Min.y),
        ImVec2(btn.Max.x - arrow_sz * 2.f - arrow_gap, btn.Max.y),
        draw->get_clr(clr->widgets.text),
        preview.data(), NULL, NULL, ImVec2(0.f, 0.5f));

    {
        const ImVec2 ac(btn.Max.x - pad_x - arrow_sz, btn.GetCenter().y + arrow_sz * 0.15f);
        ui::chevron(dl, ac, arrow_sz, anim->rotate * 3.14159265f, draw->get_clr(clr->accent), SCALE(1.6f));
    }

    if (anim->alpha <= 0.01f || !gui->is_rect_visible(ImRect{ btn.GetBL(), ImVec2(btn.Max.x, btn.Max.y + SCALE(2.f)) }))
    {
        anim->hovered = false;
        return false;
    }

    const float item_h  = SCALE(elements->selectable.height);
    const float pop_pad = SCALE(elements->dropdown.window_padding);
    const float gap_y   = SCALE(2.f);
    const float pop_h   = item_h * (float)visible + pop_pad * 2.f + gap_y * (float)(visible > 0 ? visible - 1 : 0);

    gui->push_var(style_var_alpha, anim->alpha);
    gui->push_var(style_var_window_rounding, SCALE(8.f));
    gui->push_var(style_var_popup_border_size, SCALE(1));
    gui->push_var(style_var_window_padding, ImVec2(pop_pad, pop_pad));
    gui->push_var(style_var_item_spacing, ImVec2(0, gap_y));
    gui->push_var(style_var_scrollbar_content_padding, SCALE(elements->dropdown.scrollbar_content));
    gui->push_var(style_var_scrollbar_border_padding, SCALE(elements->dropdown.scrollbar_border));
    gui->push_color(style_col_popup_bg, draw->get_clr(clr->window.background));
    gui->push_color(style_col_border, draw->get_clr(clr->window.stroke));
    gui->set_next_window_pos(ImVec2(btn.Min.x, btn.Max.y + SCALE(6.f) + SCALE(anim->offset)));
    gui->set_next_window_size(ImVec2(field_w, pop_h));
    gui->begin("dropdown_window" + std::to_string(data->id), nullptr, window_flags_tooltip | window_flags_always_use_window_padding | window_flags_no_saved_settings | window_flags_no_focus_on_appearing | window_flags_always_auto_resize | window_flags_no_title_bar | window_flags_no_resize | window_flags_no_collapse | (anim->stored_val <= 6 ? (window_flags_no_scrollbar | window_flags_no_scroll_with_mouse) : window_flags_always_vertical_scrollbar));

    gui->set_window_focus();
    anim->hovered = gui->is_window_hovered();

    return true;
}

void end_dropdown()
{
    gui->end();
    gui->pop_color(2);
    gui->pop_var(7);
}

widget_t c_widgets::dropdown(std::string_view key)
{
    dropdown_t* data = cfg->fill<dropdown_t>(key.data());
    widget_t item_data;

    if (data->items.empty())
        data->items.emplace_back();
    if (data->callback < 0 || data->callback >= (int)data->items.size())
        data->callback = 0;

    std::string preview{ data->items.at(data->callback) };

    if (begin_dropdown(data->name, preview, (int)data->items.size(), item_data))
    {
        for (int i = 0; i < (int)data->items.size(); ++i)
        {
            if (selectable(data->items.at(i), data->callback == i).value_changed)
            {
                data->callback = i;
                item_data->value_changed = gui->is_item_clicked(mouse_button_left);
            }
        }

        end_dropdown();
    }

    return item_data;
}

widget_t c_widgets::multi_dropdown(std::string_view key)
{
    multi_dropdown_t* data = cfg->fill<multi_dropdown_t>(key.data());
    widget_t item_data;

    std::string preview = "None";

    for (size_t i = 0; i < data->items.size(); ++i)
    {
        if (data->callback.at(i))
        {
            if (preview == "None")
                preview = data->items[i];
            else
                preview += (", ") + data->items[i];
        }
    }

    if (begin_dropdown(data->name, preview, (int)data->items.size(), item_data, true))
    {
        for (size_t i = 0; i < data->items.size(); ++i)
        {
            if (selectable(data->items.at(i), data->callback.at(i)).value_changed)
            {
                data->callback.at(i) = !data->callback.at(i);
                item_data->value_changed = gui->is_item_clicked(mouse_button_left);
            }
        }
        end_dropdown();
    }

    return item_data;
}
