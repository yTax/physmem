#include "../headers/functions.h"
#include "../headers/widgets.h"

const char* get_key_name(ImGuiKey key);

widget_t checkbox_ex(std::string_view name, bool* callback, bool keybind, key_data_t* key, std::function<void()> extra_in_cog = nullptr)
{
    struct anim_t
    {
        float fill_alpha{ 0.f };
        float check_progress{ 0.f };
        float scale{ 1.f };
        float hover{ 0.f };
        float chip_hover{ 0.f };
        ImVec4 text{ clr->widgets.text_inactive };

        bool window_opened{ false };
        bool window_hovered{ false };
        float window_alpha{ 0 };
        float window_offset{ 0 };
    };

    const float row_h = SCALE(elements->checkbox.height);
    widget_t data = gui->register_item(name, ImVec2(gui->content_avail().x, row_h));
    anim_t* anim = gui->anim_container<anim_t>(data->id);

    ImDrawList* dl = gui->window_drawlist();
    const ImRect row = data->rect;
    const float  cy  = row.GetCenter().y;
    const float  pad = SCALE(elements->child.row_pad);

    const bool disabled_scope = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
    const bool row_hot        = !disabled_scope && data->hovered && gui->is_window_hovered();

    float  right_x = row.Max.x - pad;
    ImRect chip{ ImVec2(0, 0), ImVec2(0, 0) };
    ImFont* chip_fnt = font->get(ui_font_bold_data, 11);

    const char* key_name = nullptr;
    if (keybind)
    {
        key_name = (key && key->key != 0) ? get_key_name((ImGuiKey)key->key) : "none";
        const ImVec2 ts = chip_fnt ? chip_fnt->CalcTextSizeA(chip_fnt->FontSize, FLT_MAX, 0.f, key_name) : ImVec2(24.f, 10.f);
        const float chip_w = ImMax(SCALE(38.f), ts.x + SCALE(14.f));
        const float chip_h = SCALE(20.f);
        chip = ImRect(ImVec2(IM_FLOOR(right_x - chip_w), IM_FLOOR(cy - chip_h * 0.5f)), ImVec2(IM_FLOOR(right_x), IM_FLOOR(cy + chip_h * 0.5f)));
        right_x -= chip_w + SCALE(8.f);
    }

    const float  slot_w = SCALE(elements->checkbox.add_size);
    const ImRect slot{ ImVec2(right_x - slot_w - SCALE(3.f), row.Min.y), ImVec2(right_x - SCALE(3.f), row.Max.y) };
    const float  zone_x = ImMin(keybind ? chip.Min.x : row.Max.x, slot.Min.x - slot_w * 4.f) - SCALE(4.f);
    const ImRect zone{ ImVec2(zone_x, row.Min.y), row.Max };

    const bool in_zone = zone.Contains(gui->mouse_pos());
    data->value_changed = row_hot && gui->mouse_clicked(mouse_button_left) && !in_zone;

    if (data->value_changed && callback)
    {
        *callback = !*callback;
        anim->scale = 0.80f;
    }

    const bool on = callback && *callback;

    gui->easing(anim->fill_alpha,     on ? 1.f : 0.f, 14.f, static_easing);
    gui->easing(anim->check_progress, on ? 1.f : 0.f, 7.f,  dynamic_easing);
    gui->easing(anim->scale,          1.f,            8.f,  dynamic_easing);
    gui->easing(anim->hover,          row_hot ? 1.f : 0.f, 10.f, static_easing);
    gui->easing(anim->text, on || row_hot ? clr->widgets.text.Value : clr->widgets.text_inactive.Value, 16.f, dynamic_easing);

    ui::row_sep(dl, row, 0.f);
    ui::row_hover(dl, row, anim->hover, SCALE(6.f));

    const float  box_sz   = SCALE(elements->checkbox.size);
    const ImVec2 box_ctr(row.Min.x + pad + box_sz * 0.5f, cy);
    const float  half     = box_sz * 0.5f * anim->scale;
    const ImVec2 box_tl(box_ctr.x - half, box_ctr.y - half);
    const ImVec2 box_br(box_ctr.x + half, box_ctr.y + half);
    const float  sbox     = box_br.x - box_tl.x;
    const float  rounding = sbox * 0.30f;

    dl->AddRectFilled(box_tl, box_br, draw->get_clr(clr->widgets.background), rounding);

    if (anim->fill_alpha > 0.001f)
        dl->AddRectFilled(box_tl, box_br, draw->get_clr(clr->accent, anim->fill_alpha), rounding);

    if (anim->fill_alpha < 0.999f)
        dl->AddRect(box_tl, box_br, draw->get_clr(row_hot ? clr->widgets.sub_stroke : clr->widgets.stroke, 1.f - anim->fill_alpha), rounding, 0, SCALE(1.f));

    ui::check_mark(dl, box_tl, sbox, anim->check_progress, draw->get_clr(clr->on_accent, anim->fill_alpha), ImMax(sbox * 0.11f, SCALE(1.6f)));

    draw->text_clipped(dl, font->get(ui_font_data, 14),
        ImVec2(row.Min.x + pad + box_sz + SCALE(10.f), row.Min.y),
        ImVec2(zone_x - SCALE(2.f), row.Max.y),
        draw->get_clr(anim->text), name.data(), gui->text_end(name.data()), NULL, ImVec2(0.f, 0.5f));

    if (keybind)
    {
        const bool chip_hov = chip.Contains(gui->mouse_pos()) && gui->is_window_hovered() && !disabled_scope;
        gui->easing(anim->chip_hover, (chip_hov || anim->window_alpha > 0.f) ? 1.f : 0.f, 12.f, static_easing);
        gui->easing(anim->window_alpha, anim->window_opened ? 1.f : 0.f, 8.f, static_easing);
        gui->easing(anim->window_offset, anim->window_opened ? elements->keybind.window_padding : 0.f, 16.f, dynamic_easing);

        const bool  bound  = key && key->key != 0;
        const ImVec4 bg    = ImLerp(clr->widgets.background.Value, clr->widgets.sub_background.Value, anim->chip_hover);
        const ImVec4 brd   = ImLerp(clr->widgets.stroke.Value, clr->widgets.sub_stroke.Value, anim->chip_hover);
        const ImVec4 txt   = ImLerp(clr->widgets.text_inactive.Value, clr->widgets.text.Value, bound ? ImMax(anim->chip_hover, 0.6f) : anim->chip_hover * 0.6f);

        dl->AddRectFilled(chip.Min, chip.Max, draw->get_clr(bg), SCALE(5.f));
        dl->AddRect(chip.Min, chip.Max, draw->get_clr(anim->window_opened ? clr->accent.Value : brd, anim->window_opened ? 0.8f : 1.f), SCALE(5.f), 0, SCALE(1.f));
        if (chip_fnt)
        {
            const ImVec2 ts = chip_fnt->CalcTextSizeA(chip_fnt->FontSize, FLT_MAX, 0.f, key_name);
            dl->AddText(chip_fnt, chip_fnt->FontSize, ImVec2(IM_FLOOR((chip.Min.x + chip.Max.x - ts.x) * 0.5f), IM_FLOOR(cy - ts.y * 0.5f)), draw->get_clr(txt), key_name);
        }

        if ((chip_hov && gui->mouse_clicked(mouse_button_left)) || (anim->window_opened && gui->mouse_clicked(mouse_button_left) && !anim->window_hovered))
            anim->window_opened = !anim->window_opened;

        if (anim->window_alpha >= 0.01f)
        {
            const float pw = SCALE(elements->keybind.width);
            float px = chip.Max.x - pw;
            px = ImMax(px, row.Min.x);
            ui::popup_begin("keybind_window" + std::to_string(data->id), ImVec2(px, chip.Max.y + SCALE(6.f) + anim->window_offset), pw, anim->window_alpha,
                SCALE(elements->keybind.rounding + 3.f), SCALE(elements->keybind.padding), SCALE(elements->keybind.spacing));
            {
                gui->set_window_focus();
                anim->window_hovered = gui->is_window_hovered();

                widgets->key_select("key_select", &key->key);
                widgets->mode_select("mode_select", &key->mode);

                if (extra_in_cog) extra_in_cog();
            }
            ui::popup_end();
        }
    }

    var->gui.color_edit_rect = slot;

    if (var->gui.section_alpha == 0.f || var->gui.sub_section_alpha == 0.f)
    {
        anim->fill_alpha = 0.f;
        anim->check_progress = 0.f;
        anim->scale = 1.f;
        anim->text = clr->widgets.text_inactive;
    }

    return data;
}

widget_t c_widgets::checkbox(std::string_view key)
{
    checkbox_t* data = cfg->fill<checkbox_t>(key.data());

    return checkbox_ex(data->name, &data->callback, data->keybind, &data->key_data);
}

widget_t c_widgets::checkbox(std::string_view name, bool* value)
{
    return checkbox_ex(name, value, false, nullptr);
}

widget_t c_widgets::checkbox(std::string_view key, std::function<void()> extra_in_cog)
{
    checkbox_t* data = cfg->fill<checkbox_t>(key.data());
    return checkbox_ex(data->name, &data->callback, data->keybind, &data->key_data, std::move(extra_in_cog));
}
