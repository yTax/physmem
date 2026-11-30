#include "../headers/functions.h"
#include "../headers/widgets.h"

const char* get_key_name(ImGuiKey key);

widget_t c_widgets::button_keybind(std::string_view label, std::string_view bind_key)
{
    struct anim_t
    {
        float  alpha{ 0 };
        float  press{ 0 };
        float  chip_hover{ 0 };
        ImVec4 text{ clr->widgets.text_inactive };

        bool   window_opened{ false };
        bool   window_hovered{ false };
        float  window_alpha{ 0 };
        float  window_offset{ 0 };
    };

    checkbox_t* bind = cfg->fill<checkbox_t>(bind_key.data());

    widget_t data = gui->register_item(label, ImVec2(gui->content_avail().x, SCALE(elements->button.height)));
    anim_t* anim  = gui->anim_container<anim_t>(data->id);

    ImDrawList* dl = gui->window_drawlist();
    const float  pad  = SCALE(elements->child.row_pad);
    const float  in_h = SCALE(elements->button.inner);
    const float  cy   = data->rect.GetCenter().y;
    const float  r    = SCALE(elements->button.rounding);
    const ImRect btn(ImVec2(data->rect.Min.x + pad, IM_FLOOR(cy - in_h * 0.5f)), ImVec2(data->rect.Max.x - pad, IM_FLOOR(cy + in_h * 0.5f)));

    ImFont* chip_fnt = font->get(ui_font_bold_data, 11);
    const char* key_name = (bind && bind->key_data.key != 0) ? get_key_name((ImGuiKey)bind->key_data.key) : "none";
    const ImVec2 kts = chip_fnt ? chip_fnt->CalcTextSizeA(chip_fnt->FontSize, FLT_MAX, 0.f, key_name) : ImVec2(24.f, 10.f);
    const float  chip_w = bind ? ImMax(SCALE(38.f), kts.x + SCALE(14.f)) : 0.f;
    const float  chip_h = SCALE(20.f);
    const ImRect chip{ ImVec2(IM_FLOOR(btn.Max.x - SCALE(5.f) - chip_w), IM_FLOOR(cy - chip_h * 0.5f)), ImVec2(IM_FLOOR(btn.Max.x - SCALE(5.f)), IM_FLOOR(cy + chip_h * 0.5f)) };
    const ImRect lbl_rect{ btn.Min, ImVec2(bind ? chip.Min.x - SCALE(6.f) : btn.Max.x, btn.Max.y) };

    const bool chip_hovered = bind && chip.Contains(gui->mouse_pos()) && gui->is_window_hovered();
    const bool btn_hovered  = btn.Contains(gui->mouse_pos()) && gui->is_window_hovered() && !chip_hovered;
    const bool down         = btn_hovered && gui->mouse_down(mouse_button_left);
    const bool clicked      = btn_hovered && gui->mouse_clicked(mouse_button_left);

    data->value_changed = clicked;

    gui->easing(anim->alpha, btn_hovered ? 1.f : 0.f, 10.f, static_easing);
    gui->easing(anim->press, down ? 1.f : 0.f, 16.f, static_easing);
    gui->easing(anim->text,  btn_hovered ? clr->widgets.text.Value : clr->widgets.text_inactive.Value, 16.f, dynamic_easing);

    ui::row_sep(dl, data->rect, 0.f);

    draw->rect_filled(dl, btn.Min, btn.Max, draw->get_clr(ImLerp(clr->widgets.background.Value, clr->widgets.sub_background.Value, anim->alpha)), r);
    if (anim->press > 0.01f)
        draw->rect_filled(dl, btn.Min, btn.Max, draw->get_clr(clr->accent, 0.14f * anim->press), r);
    draw->rect(dl, btn.Min, btn.Max, draw->get_clr(ImLerp(clr->widgets.stroke.Value, clr->widgets.sub_stroke.Value, anim->alpha)), r, 0, SCALE(1));

    draw->text_clipped(dl, font->get(ui_font_data, 14), lbl_rect.Min, lbl_rect.Max, draw->get_clr(anim->text), label.data(), gui->text_end(label.data()), NULL, ImVec2(0.5f, 0.5f));

    if (!bind) return data;

    gui->easing(anim->chip_hover, (chip_hovered || anim->window_alpha > 0.f) ? 1.f : 0.f, 12.f, static_easing);
    gui->easing(anim->window_alpha,  anim->window_opened ? 1.f : 0.f, 8.f, static_easing);
    gui->easing(anim->window_offset, anim->window_opened ? elements->keybind.window_padding : 0.f, 16.f, dynamic_easing);

    {
        const bool   bound = bind->key_data.key != 0;
        const ImVec4 bg    = ImLerp(clr->window.background.Value, clr->widgets.sub_background.Value, anim->chip_hover);
        const ImVec4 brd   = ImLerp(clr->widgets.stroke.Value, clr->widgets.sub_stroke.Value, anim->chip_hover);
        const ImVec4 txt   = ImLerp(clr->widgets.text_inactive.Value, clr->widgets.text.Value, bound ? ImMax(anim->chip_hover, 0.6f) : anim->chip_hover * 0.6f);
        dl->AddRectFilled(chip.Min, chip.Max, draw->get_clr(bg), SCALE(5.f));
        dl->AddRect(chip.Min, chip.Max, draw->get_clr(anim->window_opened ? clr->accent.Value : brd, anim->window_opened ? 0.8f : 1.f), SCALE(5.f), 0, SCALE(1.f));
        if (chip_fnt)
            dl->AddText(chip_fnt, chip_fnt->FontSize, ImVec2(IM_FLOOR((chip.Min.x + chip.Max.x - kts.x) * 0.5f), IM_FLOOR(cy - kts.y * 0.5f)), draw->get_clr(txt), key_name);
    }

    if ((chip_hovered && gui->mouse_clicked(mouse_button_left)) ||
        (anim->window_opened && gui->mouse_clicked(mouse_button_left) && !anim->window_hovered))
    {
        anim->window_opened = !anim->window_opened;
    }

    if (anim->window_alpha >= 0.01f)
    {
        const float pw = SCALE(elements->keybind.width);
        const float px = ImMax(data->rect.Min.x, chip.Max.x - pw);
        ui::popup_begin("keybind_window" + std::to_string(data->id), ImVec2(px, chip.Max.y + SCALE(6.f) + anim->window_offset), pw, anim->window_alpha,
            SCALE(elements->keybind.rounding + 3.f), SCALE(elements->keybind.padding), SCALE(elements->keybind.spacing));
        {
            gui->set_window_focus();
            anim->window_hovered = gui->is_window_hovered();

            widgets->key_select("key_select",   &bind->key_data.key);
            widgets->mode_select("mode_select", &bind->key_data.mode);
        }
        ui::popup_end();
    }

    return data;
}
