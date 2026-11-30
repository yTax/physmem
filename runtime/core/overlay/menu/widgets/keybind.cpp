#include "../headers/functions.h"
#include "../headers/widgets.h"

const char* const keys[] = { "Tab", "Left", "Right", "Up", "Down", "Page Up", "Page Down", "Home", "End", "Insert", "Delete", "Backspace", "Space", "Enter", "Escape", "Ctrl", "Shift", "Alt", "Super", "Ctrl", "Shift", "Alt", "Super", "Menu", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "F13", "F14", "F15", "F16", "F17", "F18", "F19", "F20", "F21", "F22", "F23", "F24", "Apostrophe", "Comma", "Minus", "Period", "Slash", "Semicolon", "Equal", "Left Bracket", "Backslash", "Right Bracket", "Grave Accent", "Caps Lock", "Scroll Lock", "Num Lock", "Print Screen", "Pause", "Keypad 0", "Keypad 1", "Keypad 2", "Keypad 3", "Keypad 4", "Keypad 5", "Keypad 6", "Keypad 7", "Keypad 8", "Keypad 9", "Keypad .", "Keypad /", "Keypad *", "Keypad -", "Keypad +", "Keypad Enter", "Keypad =", "App Back", "App Forward", "Gamepad Start", "Gamepad Back", "Gamepad Face Left", "Gamepad Face Right", "Gamepad Face Up", "Gamepad Face Down", "Gamepad Dpad Left", "Gamepad Dpad Right", "Gamepad Dpad Up", "Gamepad Dpad Down", "Gamepad L1", "Gamepad R1", "Gamepad L2", "Gamepad R2", "Gamepad L3", "Gamepad R3", "Gamepad L Stick Left", "Gamepad L Stick Right", "Gamepad L Stick Up", "Gamepad L Stick Down", "Gamepad R Stick Left", "Gamepad R Stick Right", "Gamepad R Stick Up", "Gamepad R Stick Down", "M1", "M2", "M3", "M4", "M5", "Wheel X", "Wheel Y", "Ctrl", "Shift", "Alt", "Super" };

const char* get_key_name(ImGuiKey key)
{
    if (key == ImGuiKey_None)
        return "...";

    constexpr int names_count = (int)(sizeof(keys) / sizeof(keys[0]));
    const int idx = (int)key - (int)ImGuiKey_NamedKey_BEGIN;
    if (idx < 0 || idx >= names_count)
        return "...";

    return keys[idx];
}

widget_t c_widgets::key_select(std::string_view name, int* key)
{
    struct anim_t
    {
        bool active{ false };
        bool armed{ false };
        float alpha{ 0 };
        float hover{ 0 };
    };

    widget_t data = gui->register_item(name, ImVec2(gui->content_avail().x, SCALE(elements->keybind.height)));
    anim_t* anim = gui->anim_container<anim_t>(data->id);
    std::string buf_display = anim->active ? "Press a key..." : get_key_name((ImGuiKey)*key);

    const bool hovered = data->hovered && gui->is_window_hovered();

    if (hovered && gui->mouse_released(mouse_button_left))
    {
        anim->active = true;
        anim->armed  = false;
    }

    if (anim->active)
    {
        if (!anim->armed)
        {
            bool any_down = false;
            constexpr int names_count = (int)(sizeof(keys) / sizeof(keys[0]));
            const int lo = (int)ImGuiKey_NamedKey_BEGIN;
            const int hi = lo + names_count;
            for (int i = lo; i < hi && i < ImGuiKey_COUNT; ++i)
            {
                if (IsKeyDown((ImGuiKey)i)) { any_down = true; break; }
            }
            if (!any_down) anim->armed = true;
        }
        else if (IsKeyPressed(ImGuiKey_Escape))
        {
            *key = 0;
            anim->active = false;
            anim->armed  = false;
        }
        else
        {
            constexpr int names_count = (int)(sizeof(keys) / sizeof(keys[0]));
            const int lo = (int)ImGuiKey_NamedKey_BEGIN;
            const int hi = lo + names_count;
            for (int i = lo; i < hi && i < ImGuiKey_COUNT; ++i)
            {
                if (i == ImGuiKey_Escape) continue;
                if (IsKeyPressed((ImGuiKey)i))
                {
                    *key = i;
                    anim->active = false;
                    anim->armed  = false;
                    break;
                }
            }
        }
    }

    gui->easing(anim->alpha, anim->active ? 1.f : 0.f, 8.f, static_easing);
    gui->easing(anim->hover, hovered ? 1.f : 0.f, 10.f, static_easing);

    ImDrawList* dl = gui->window_drawlist();
    const float r  = SCALE(elements->keybind.rounding);

    draw->rect_filled(dl, data->rect.Min, data->rect.Max, draw->get_clr(ImLerp(clr->widgets.background.Value, clr->widgets.sub_background.Value, anim->hover)), r);
    draw->rect_filled(dl, data->rect.Min, data->rect.Max, draw->get_clr(clr->accent, 0.16f * anim->alpha), r);
    draw->rect(dl, data->rect.Min, data->rect.Max, draw->get_clr(ImLerp(clr->widgets.stroke.Value, clr->accent.Value, anim->alpha * 0.8f)), r, 0, SCALE(1));

    draw->text_clipped(dl, font->get(ui_font_data, 13), data->rect.Min, data->rect.Max, draw->get_clr(anim->active ? clr->widgets.text_inactive : clr->widgets.text), buf_display.data(), NULL, NULL, ImVec2(0.5f, 0.5f));

    return data;
}

widget_t c_widgets::mode_select(std::string_view name, int* mode)
{
    struct anim_t
    {
        float pos{ 0 };
        ImVec4 text[2]{ clr->widgets.text, clr->widgets.text };
    };

    widget_t data = gui->register_item(name, ImVec2(gui->content_avail().x, SCALE(elements->keybind.height)));
    anim_t* anim = gui->anim_container<anim_t>(data->id);

    const float  inset = SCALE(2.f);
    const float  half  = (data->rect.GetWidth() - inset * 2.f) * 0.5f;
    const ImRect toggle{ ImVec2(data->rect.Min.x + inset, data->rect.Min.y + inset), ImVec2(data->rect.Min.x + inset + half, data->rect.Max.y - inset) };
    const ImRect hold  { ImVec2(data->rect.Min.x + inset + half, data->rect.Min.y + inset), ImVec2(data->rect.Max.x - inset, data->rect.Max.y - inset) };

    if (toggle.Contains(gui->mouse_pos()) && gui->mouse_clicked(mouse_button_left) && gui->is_window_hovered())
        *mode = 0;
    if (hold.Contains(gui->mouse_pos()) && gui->mouse_clicked(mouse_button_left) && gui->is_window_hovered())
        *mode = 1;

    gui->easing(anim->pos, *mode == 1 ? 1.f : 0.f, 18.f, dynamic_easing);
    gui->easing(anim->text[0], *mode == 0 ? clr->on_accent.Value : clr->widgets.text_inactive.Value, 14.f, dynamic_easing);
    gui->easing(anim->text[1], *mode == 1 ? clr->on_accent.Value : clr->widgets.text_inactive.Value, 14.f, dynamic_easing);

    ImDrawList* dl = gui->window_drawlist();
    const float r  = SCALE(elements->keybind.rounding);

    draw->rect_filled(dl, data->rect.Min, data->rect.Max, draw->get_clr(clr->widgets.background), r);
    draw->rect(dl, data->rect.Min, data->rect.Max, draw->get_clr(clr->widgets.stroke), r, 0, SCALE(1));

    const float kx = toggle.Min.x + half * anim->pos;
    draw->rect_filled(dl, ImVec2(kx, toggle.Min.y), ImVec2(kx + half, toggle.Max.y), draw->get_clr(clr->accent), r - inset);

    draw->text_clipped(dl, font->get(ui_font_data, 13), toggle.Min, toggle.Max, draw->get_clr(anim->text[0]), "Toggle", NULL, NULL, ImVec2(0.5f, 0.5f));
    draw->text_clipped(dl, font->get(ui_font_data, 13), hold.Min, hold.Max, draw->get_clr(anim->text[1]), "Hold", NULL, NULL, ImVec2(0.5f, 0.5f));

    return data;
}
