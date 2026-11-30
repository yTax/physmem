#include "../headers/functions.h"
#include "../headers/widgets.h"
#include <wtypes.h>

static const ImColor col_hues[7] = { ImColor(255, 0, 0), ImColor(255, 255, 0), ImColor(0, 255, 0), ImColor(0, 255, 255), ImColor(0, 0, 255), ImColor(255, 0, 255), ImColor(255, 0, 0) };

struct color_preset_t { float r, g, b; };

static const color_preset_t color_presets[] = {
    { 1.00f, 1.00f, 1.00f },
    { 0.50f, 0.44f, 0.97f },
    { 1.00f, 0.32f, 0.32f },
    { 0.33f, 0.87f, 0.50f },
    { 0.33f, 0.68f, 1.00f },
    { 1.00f, 0.80f, 0.28f },
    { 0.80f, 0.42f, 1.00f },
};

static void draw_pipette(ImDrawList* dl, const ImVec2& c, float s, ImU32 col)
{
    const float u = s / 20.f;
    const ImVec2 tip (c.x - 6.f * u, c.y + 6.f * u);
    const ImVec2 neck(c.x + 2.5f * u, c.y - 2.5f * u);
    const ImVec2 bulb(c.x + 5.f * u, c.y - 5.f * u);

    dl->AddLine(tip, neck, col, 2.2f * u);
    dl->AddCircleFilled(bulb, 3.2f * u, col, 16);
    dl->AddLine(ImVec2(c.x - 0.5f * u, c.y - 4.f * u), ImVec2(c.x + 4.f * u, c.y + 0.5f * u), col, 1.6f * u);
    dl->AddCircleFilled(tip, 1.1f * u, col, 8);
}

static void bar_handle(ImDrawList* dl, const ImVec2& c, float r, ImU32 fill)
{
    dl->AddCircleFilled(c, r + SCALE(1.5f), draw->get_clr(ImVec4(0.f, 0.f, 0.f, 0.45f)), 24);
    dl->AddCircleFilled(c, r, draw->get_clr(ImVec4(1.f, 1.f, 1.f, 1.f)), 24);
    dl->AddCircleFilled(c, r - SCALE(2.5f), fill, 20);
}

bool input_hex(const char* label, float col[4], bool alpha, float width)
{
    char buf[9];

    if (alpha)
        snprintf(buf, sizeof(buf), "%02X%02X%02X%02X",
            (int)(col[0] * 255.0f),
            (int)(col[1] * 255.0f),
            (int)(col[2] * 255.0f),
            (int)(col[3] * 255.0f));
    else
        snprintf(buf, sizeof(buf), "%02X%02X%02X",
            (int)(col[0] * 255.0f),
            (int)(col[1] * 255.0f),
            (int)(col[2] * 255.0f));

    bool value_changed = widgets->hex_field(label, buf, sizeof(buf), width).value_changed;

    if (value_changed)
    {
        if (buf[0] == '#')
        {
            memmove(buf, buf + 1, strlen(buf) + 1);
        }

        for (int i = 0; i < (int)strlen(buf); ++i)
        {
            if (!isxdigit((unsigned char)buf[i]))
            {
                buf[i] = 'F';
            }
        }

        int expected_len = alpha ? 8 : 6;
        size_t current_len = strlen(buf);
        if (current_len < (size_t)expected_len)
        {
            for (size_t i = current_len; i < (size_t)expected_len; ++i)
                buf[i] = 'F';
            buf[expected_len] = '\0';
        }

        int r, g, b, a = 255;
        if (alpha)
            sscanf(buf, "%02X%02X%02X%02X", &r, &g, &b, &a);
        else
            sscanf(buf, "%02X%02X%02X", &r, &g, &b);

        col[0] = r / 255.0f;
        col[1] = g / 255.0f;
        col[2] = b / 255.0f;
        col[3] = a / 255.0f;
    }

    return value_changed;
}

void color_edit_ex(std::string_view name, float* color, bool alpha, const ImRect& rect, const ImRect& clickable_rect, bool* value_changed, int half = 0)
{
    struct anim_t
    {
        bool opened{ false };
        bool hovered{ false };
        float alpha{ 0.f };
        float offset{ 0 };
        float h{ -1 }, s{ -1 }, v{ -1 };
        float grab[4]{ 0.f };
        float seg{ 0.f };
        float swatch_hov{ 0.f };
        float pip_hov{ 0.f };
        bool pick_active{ false };
        int type{ 0 };
    };

    anim_t* anim = gui->anim_container<anim_t>(gui->get_window()->GetID(name.data()));

    ImDrawList* dl = gui->window_drawlist();

    const ImVec2 rc((rect.Min.x + rect.Max.x) * 0.5f, (rect.Min.y + rect.Max.y) * 0.5f);
    const float  sw_s   = SCALE(14.f);
    const float  shift  = half == 1 ? SCALE(4.f) : (half == 2 ? -SCALE(4.f) : 0.f);
    const ImVec2 sw_tl(IM_FLOOR(rc.x + shift - sw_s * 0.5f), IM_FLOOR(rc.y - sw_s * 0.5f));
    const ImVec2 sw_br(sw_tl.x + sw_s, sw_tl.y + sw_s);
    const ImRect sw_rect(sw_tl, sw_br);
    const bool   sw_hov = sw_rect.Contains(gui->mouse_pos()) || (half == 0 && clickable_rect.Contains(gui->mouse_pos()));

    if ((sw_hov && gui->mouse_clicked(mouse_button_left) && gui->is_window_hovered()) || (anim->opened && (gui->mouse_clicked(mouse_button_left) || gui->mouse_clicked(mouse_button_right)) && !anim->hovered && !anim->pick_active))
        anim->opened = !anim->opened;

    gui->easing(anim->alpha, anim->opened ? 1.f : 0.f, 8.f, static_easing);
    gui->easing(anim->offset, anim->opened ? elements->color_edit.window_padding : 0.f, 16.f, dynamic_easing);
    gui->easing(anim->swatch_hov, (sw_hov || anim->opened) ? 1.f : 0.f, 10.f, static_easing);

    {
        const float r = SCALE(4.f);
        dl->AddRectFilled(sw_tl, sw_br, draw->get_clr(ImVec4(0.f, 0.f, 0.f, 1.f)), r);
        dl->AddRectFilled(sw_tl, sw_br, draw->get_clr({ color[0], color[1], color[2], color[3] }), r);
        if (half == 1)
            dl->AddLine(ImVec2(sw_tl.x + SCALE(3.5f), sw_br.y - SCALE(3.5f)), ImVec2(sw_br.x - SCALE(3.5f), sw_tl.y + SCALE(3.5f)), draw->get_clr(clr->window.background, 0.9f), SCALE(1.6f));
        const ImVec4 brd = anim->opened ? clr->accent.Value : ImVec4(1.f, 1.f, 1.f, 1.f);
        dl->AddRect(sw_tl, sw_br, draw->get_clr(brd, anim->opened ? 0.85f : 0.16f + 0.30f * anim->swatch_hov), r, 0, SCALE(1.f));
    }

    gui->rgb_to_hsv(color[0], color[1], color[2], anim->h, anim->s, anim->v);

    if (anim->alpha >= 0.01f)
    {
        const float pw = SCALE(elements->color_edit.width);
        ui::popup_begin("coloredit_window" + std::string(name), ImVec2(rc.x - pw * 0.5f, rect.Max.y + SCALE(anim->offset)), pw, anim->alpha,
            SCALE(elements->color_edit.rounding), SCALE(elements->color_edit.padding), SCALE(elements->color_edit.spacing));
        {
            gui->set_window_focus();
            anim->hovered = gui->is_window_hovered();

            ImDrawList* wdl   = gui->window_drawlist();
            ImFont*     f_ttl = font->get(ui_font_bold_data, 13);
            ImFont*     f_sm  = font->get(ui_font_bold_data, 11);
            const float avail = gui->content_avail().x;

            float R, G, B;
            ColorConvertHSVtoRGB(anim->h, 1.f, 1.f, R, G, B);
            const ImU32 hue_col = draw->get_clr({ R, G, B, 1.f });
            const ImU32 cur_col = draw->get_clr({ color[0], color[1], color[2], 1.f });

            {
                gui->dummy(ImVec2(avail, SCALE(20.f)));
                const ImRect hr = GImGui->LastItemData.Rect;

                const float  pip = SCALE(20.f);
                const ImRect pr(ImVec2(hr.Max.x - pip, hr.Min.y), hr.Max);
                const bool   pip_h = pr.Contains(gui->mouse_pos()) && anim->hovered;

                gui->easing(anim->pip_hov, pip_h || anim->pick_active ? 1.f : 0.f, 10.f, static_easing);

                draw->text_clipped(wdl, f_ttl, hr.Min, ImVec2(pr.Min.x - SCALE(6.f), hr.Max.y), draw->get_clr(clr->widgets.text), name.data(), gui->text_end(name.data()), NULL, ImVec2(0.f, 0.5f));

                if (anim->pip_hov > 0.01f)
                    wdl->AddRectFilled(pr.Min, pr.Max, draw->get_clr(clr->widgets.sub_background, anim->pip_hov), SCALE(6.f));
                const ImVec4 pip_col = anim->pick_active ? clr->accent.Value : clr->widgets.text_inactive.Value;
                draw_pipette(wdl, pr.GetCenter(), SCALE(20.f), draw->get_clr(pip_h && !anim->pick_active ? clr->widgets.text.Value : pip_col));

                if (pip_h && gui->mouse_clicked(mouse_button_left) && !anim->pick_active)
                    anim->pick_active = true;
            }

            {
                gui->invisible_button("sv_rect", ImVec2(avail, SCALE(136.f)));
                const ImRect sv = GImGui->LastItemData.Rect;
                const float  cs = SCALE(elements->color_edit.circle_size);

                if (gui->is_item_active())
                {
                    anim->s = ImSaturate((gui->mouse_pos().x - sv.Min.x) / sv.GetWidth());
                    anim->v = 1.f - ImSaturate((gui->mouse_pos().y - sv.Min.y) / sv.GetHeight());
                    *value_changed = true;
                }

                gui->easing(anim->grab[0], anim->s * sv.GetWidth(), 20.f, dynamic_easing);
                gui->easing(anim->grab[1], (1.f - anim->v) * sv.GetHeight(), 20.f, dynamic_easing);

                const float rr = SCALE(elements->color_edit.content_rounding);
                draw->rect_filled_multi_color(wdl, sv.Min, sv.Max, draw->get_clr({ 1.f, 1.f, 1.f, 1.f }), hue_col, hue_col, draw->get_clr({ 1.f, 1.f, 1.f, 1.f }), rr);
                draw->rect_filled_multi_color(wdl, sv.Min, sv.Max, draw->get_clr({ 0.f, 0.f, 0.f, 0.f }), draw->get_clr({ 0.f, 0.f, 0.f, 0.f }), draw->get_clr({ 0.f, 0.f, 0.f, 1.f }), draw->get_clr({ 0.f, 0.f, 0.f, 1.f }), rr);
                wdl->AddRect(sv.Min, sv.Max, draw->get_clr(ImVec4(1.f, 1.f, 1.f, 0.06f)), rr, 0, SCALE(1.f));

                const ImVec2 gp(ImClamp(sv.Min.x + anim->grab[0], sv.Min.x + cs * 0.5f, sv.Max.x - cs * 0.5f), ImClamp(sv.Min.y + anim->grab[1], sv.Min.y + cs * 0.5f, sv.Max.y - cs * 0.5f));
                wdl->AddCircle(gp, cs * 0.5f + SCALE(1.f), draw->get_clr(ImVec4(0.f, 0.f, 0.f, 0.55f)), 24, SCALE(3.f));
                wdl->AddCircle(gp, cs * 0.5f, draw->get_clr(ImVec4(1.f, 1.f, 1.f, 1.f)), 24, SCALE(2.f));
                wdl->AddCircleFilled(gp, cs * 0.5f - SCALE(1.5f), cur_col, 20);
            }

            const float bar_h = SCALE(14.f);
            const float hr_r  = SCALE(7.f);

            {
                gui->invisible_button("hue_bar", ImVec2(avail, bar_h));
                const ImRect hb = GImGui->LastItemData.Rect;

                if (gui->is_item_active())
                {
                    anim->h = ImSaturate((gui->mouse_pos().x - (hb.Min.x + hr_r)) / (hb.GetWidth() - hr_r * 2.f));
                    *value_changed = true;
                }

                gui->easing(anim->grab[2], hr_r + anim->h * (hb.GetWidth() - hr_r * 2.f), 20.f, dynamic_easing);

                const float seg_w = hb.GetWidth() / 6.f;
                for (int i = 0; i < 6; ++i)
                    draw->rect_filled_multi_color(wdl, ImVec2(hb.Min.x + roundf(i * seg_w), hb.Min.y), ImVec2(hb.Min.x + roundf((i + 1) * seg_w), hb.Max.y), draw->get_clr(col_hues[i]), draw->get_clr(col_hues[i + 1]), draw->get_clr(col_hues[i + 1]), draw->get_clr(col_hues[i]), hr_r, i == 0 ? ImDrawFlags_RoundCornersLeft : i == 5 ? ImDrawFlags_RoundCornersRight : ImDrawFlags_RoundCornersNone);

                bar_handle(wdl, ImVec2(hb.Min.x + anim->grab[2], hb.GetCenter().y), hr_r, hue_col);
            }

            if (alpha)
            {
                gui->invisible_button("alpha_bar", ImVec2(avail, bar_h));
                const ImRect ab = GImGui->LastItemData.Rect;

                if (gui->is_item_active())
                    color[3] = ImSaturate((gui->mouse_pos().x - (ab.Min.x + hr_r)) / (ab.GetWidth() - hr_r * 2.f));

                gui->easing(anim->grab[3], hr_r + color[3] * (ab.GetWidth() - hr_r * 2.f), 20.f, dynamic_easing);

                wdl->AddRectFilled(ab.Min, ab.Max, draw->get_clr(clr->widgets.background), hr_r);
                draw->rect_filled_multi_color(wdl, ab.Min, ab.Max, draw->get_clr({ color[0], color[1], color[2], 0.f }), cur_col, cur_col, draw->get_clr({ color[0], color[1], color[2], 0.f }), hr_r);
                wdl->AddRect(ab.Min, ab.Max, draw->get_clr(ImVec4(1.f, 1.f, 1.f, 0.08f)), hr_r, 0, SCALE(1.f));

                bar_handle(wdl, ImVec2(ab.Min.x + anim->grab[3], ab.GetCenter().y), hr_r, draw->get_clr({ color[0], color[1], color[2], color[3] }));
            }

            {
                const float pr_r = SCALE(7.f);
                gui->dummy(ImVec2(avail, pr_r * 2.f));
                const ImRect prr = GImGui->LastItemData.Rect;
                const int    n   = IM_ARRAYSIZE(color_presets);
                const float  step = (prr.GetWidth() - pr_r * 2.f) / float(n - 1);

                for (int i = 0; i < n; ++i)
                {
                    const color_preset_t& p = color_presets[i];
                    const ImVec2 pc(prr.Min.x + pr_r + step * i, prr.GetCenter().y);
                    const bool   hov = ImLengthSqr(ImVec2(gui->mouse_pos().x - pc.x, gui->mouse_pos().y - pc.y)) <= (pr_r + SCALE(3.f)) * (pr_r + SCALE(3.f)) && anim->hovered;
                    const bool   sel = fabsf(color[0] - p.r) < 0.02f && fabsf(color[1] - p.g) < 0.02f && fabsf(color[2] - p.b) < 0.02f;

                    if (hov && gui->mouse_clicked(mouse_button_left))
                    {
                        color[0] = p.r; color[1] = p.g; color[2] = p.b;
                        gui->rgb_to_hsv(color[0], color[1], color[2], anim->h, anim->s, anim->v);
                    }

                    wdl->AddCircleFilled(pc, pr_r, draw->get_clr({ p.r, p.g, p.b, 1.f }), 20);
                    if (sel || hov)
                        wdl->AddCircle(pc, pr_r + SCALE(2.f), draw->get_clr(sel ? clr->accent.Value : ImVec4(1.f, 1.f, 1.f, 0.5f)), 20, SCALE(1.5f));
                }
            }

            {
                const float seg_w = SCALE(76.f);
                const float row_h = SCALE(elements->color_edit.button_height);

                gui->dummy(ImVec2(seg_w, row_h));
                const ImRect sg = GImGui->LastItemData.Rect;

                const bool sg_hov = sg.Contains(gui->mouse_pos()) && anim->hovered;
                if (sg_hov && gui->mouse_clicked(mouse_button_left))
                    anim->type = gui->mouse_pos().x < sg.GetCenter().x ? 0 : 1;

                gui->easing(anim->seg, anim->type == 0 ? 0.f : 1.f, 14.f, dynamic_easing);

                const float  rr   = SCALE(elements->color_edit.content_rounding);
                const float  in   = SCALE(2.f);
                const float  half = sg.GetWidth() * 0.5f;
                wdl->AddRectFilled(sg.Min, sg.Max, draw->get_clr(clr->widgets.background), rr);
                const ImVec2 p_tl(sg.Min.x + in + (half - in) * anim->seg, sg.Min.y + in);
                const ImVec2 p_br(p_tl.x + half - in, sg.Max.y - in);
                wdl->AddRectFilled(p_tl, p_br, draw->get_clr(clr->widgets.sub_background), rr - in);

                draw->text_clipped(wdl, f_sm, sg.Min, ImVec2(sg.Min.x + half, sg.Max.y), draw->get_clr(anim->type == 0 ? clr->widgets.text : clr->widgets.text_inactive), "RGB", NULL, NULL, ImVec2(0.5f, 0.5f));
                draw->text_clipped(wdl, f_sm, ImVec2(sg.Min.x + half, sg.Min.y), sg.Max, draw->get_clr(anim->type == 1 ? clr->widgets.text : clr->widgets.text_inactive), "HEX", NULL, NULL, ImVec2(0.5f, 0.5f));

                gui->sameline();

                const float  fw = gui->content_avail().x;
                const ImVec2 box_min = gui->get_screen_pos();
                const ImVec2 box_max(box_min.x + fw, box_min.y + row_h);

                if (anim->type == 0)
                {
                    wdl->AddRectFilled(box_min, box_max, draw->get_clr(clr->widgets.background), rr);

                    const int   n   = 3 + (alpha ? 1 : 0);
                    const float cw  = fw / float(n);
                    char buf[4][5];
                    for (int i = 0; i < n; ++i)
                    {
                        snprintf(buf[i], sizeof(buf[i]), "%d", (int)(ImClamp(color[i] * (i < 3 ? 255.0f : 100.0f), 0.f, (i < 3 ? 255.0f : 100.0f))));

                        const char* label = (i == 0) ? "r_col" : (i == 1) ? "g_col" : (i == 2) ? "b_col" : "a_col";
                        if (widgets->picker_field(label, buf[i], sizeof(buf[i]), IM_FLOOR(cw)).value_changed)
                        {
                            std::string str = buf[i];
                            if (!str.empty() && str.back() == '%')
                                str.pop_back();

                            if (!str.empty())
                                color[i] = std::stoi(str) / (i < 3 ? 255.0f : 100.0f);
                            else
                                color[i] = 0.f;
                        }

                        if (i + 1 < n)
                        {
                            const ImRect fr = GImGui->LastItemData.Rect;
                            wdl->AddLine(ImVec2(IM_FLOOR(fr.Max.x) + 0.5f, fr.GetCenter().y - SCALE(5.f)), ImVec2(IM_FLOOR(fr.Max.x) + 0.5f, fr.GetCenter().y + SCALE(5.f)), draw->get_clr(clr->widgets.stroke), SCALE(1.f));
                            gui->sameline(0, 0);
                        }
                    }

                    wdl->AddRect(box_min, box_max, draw->get_clr(clr->widgets.stroke), rr, 0, SCALE(1.f));
                }
                else
                {
                    input_hex("#HEX", color, alpha, fw);
                }
            }

            if (anim->pick_active && gui->mouse_clicked(mouse_button_left) && !ImRect(gui->window_pos(), gui->window_pos() + gui->window_size()).Contains(gui->mouse_pos()))
            {
                HDC hdcScreen = GetDC(NULL);
                COLORREF pick_color = GetPixel(hdcScreen, GetMousePos().x, GetMousePos().y);
                ReleaseDC(NULL, hdcScreen);

                color[0] = GetRValue(pick_color) / 255.0f;
                color[1] = GetGValue(pick_color) / 255.0f;
                color[2] = GetBValue(pick_color) / 255.0f;

                anim->pick_active = false;
            }
        }
        ui::popup_end();
    }

    anim->h = ImClamp(anim->h, 0.001f, 0.999f);
    anim->s = ImClamp(anim->s, 0.001f, 0.999f);
    anim->v = ImClamp(anim->v, 0.001f, 0.999f);

    if (*value_changed)
    {
        gui->hsv_to_rgb(anim->h, anim->s, anim->v, color[0], color[1], color[2]);
        *value_changed = false;
    }
}

static std::string build_color_title(const std::string& display_name, std::string_view key)
{
    std::string title = display_name;

    auto sep = title.find("##");
    if (sep != std::string::npos)
        title = title.substr(0, sep);

    const std::string enable_pfx = "Enable ";
    if (title.size() >= enable_pfx.size() && title.compare(0, enable_pfx.size(), enable_pfx) == 0)
        title = title.substr(enable_pfx.size());

    const std::string position_sfx = " Position";
    if (title.size() >= position_sfx.size() && title.compare(title.size() - position_sfx.size(), position_sfx.size(), position_sfx) == 0)
        title = title.substr(0, title.size() - position_sfx.size());

    if (key.find("##vis") != std::string_view::npos && key.find("##invis") == std::string_view::npos)
        title += " Visible Color";
    else if (key.find("##invis") != std::string_view::npos)
        title += " Invisible Color";
    else
        title += " Color";

    return title;
}

bool c_widgets::color_edit(std::string_view key)
{
    color_edit_t* data = cfg->fill<color_edit_t>(key.data());
    bool* value_changed = gui->anim_container<bool>(gui->get_window()->GetID((data->name.data() + std::string("_colorbox")).data()));

    const bool is_invis = key.find("##invis") != std::string_view::npos;
    const bool is_vis   = !is_invis && key.find("##vis") != std::string_view::npos;
    const int  half     = is_invis ? 1 : (is_vis ? 2 : 0);

    const ImRect slot  = var->gui.color_edit_rect;
    const ImVec2 sc    = slot.GetCenter();
    const float  sq    = SCALE(14.f);
    const float  shift = half == 1 ? SCALE(4.f) : (half == 2 ? -SCALE(4.f) : 0.f);
    const ImRect hover_rect(ImVec2(IM_FLOOR(sc.x + shift - sq * 0.5f), IM_FLOOR(sc.y - sq * 0.5f)), ImVec2(IM_FLOOR(sc.x + shift + sq * 0.5f), IM_FLOOR(sc.y + sq * 0.5f)));

    std::string title = build_color_title(data->name, key);

    color_edit_ex(title, data->color.data(), data->alpha, slot, slot, value_changed, half);

    if (half != 0)
    {
        float* tip = gui->anim_container<float>(gui->get_window()->GetID((data->name + "_tip").c_str()));
        const bool tip_hov = hover_rect.Contains(gui->mouse_pos()) && gui->is_window_hovered() && !gui->mouse_down(mouse_button_left);
        gui->easing(*tip, tip_hov ? 1.f : 0.f, 12.f, static_easing);

        if (*tip > 0.01f)
        {
            ImFont*     tf   = font->get(ui_font_bold_data, 11);
            const char* text = half == 2 ? "Visible" : "Invisible";
            if (tf)
            {
                const float  a    = *tip;
                const ImVec2 ts   = tf->CalcTextSizeA(tf->FontSize, FLT_MAX, 0.f, text);
                const float  pad_x = SCALE(9.f), pad_y = SCALE(5.f);
                const float  dot   = SCALE(6.f);
                const float  w     = ts.x + dot + SCALE(6.f) + pad_x * 2.f;
                const float  h     = ts.y + pad_y * 2.f;
                const float  caret = SCALE(4.f);
                const float  rise  = SCALE(3.f) * (1.f - a);
                const ImVec2 hc    = hover_rect.GetCenter();

                ImVec2 tl(IM_FLOOR(hc.x - w * 0.5f), IM_FLOOR(hover_rect.Min.y - caret - SCALE(5.f) - h + rise));
                const ImVec2 wmin = gui->window_pos();
                const ImVec2 wmax = wmin + gui->window_size();
                tl.x = ImClamp(tl.x, wmin.x + SCALE(4.f), wmax.x - w - SCALE(4.f));
                const ImVec2 br(tl.x + w, tl.y + h);

                ImDrawList* fg = ImGui::GetForegroundDrawList();
                const ImU32 bg  = draw->get_clr(clr->widgets.sub_background, a);
                const ImU32 brd = draw->get_clr(ImVec4(1.f, 1.f, 1.f, 0.10f), a);

                fg->AddRectFilled(ImVec2(tl.x + SCALE(1.f), tl.y + SCALE(2.f)), ImVec2(br.x + SCALE(1.f), br.y + SCALE(2.f)), draw->get_clr(ImVec4(0.f, 0.f, 0.f, 0.35f), a), SCALE(7.f));
                fg->AddRectFilled(tl, br, bg, SCALE(7.f));
                fg->AddRect(tl, br, brd, SCALE(7.f), 0, SCALE(1.f));

                const float cx = ImClamp(hc.x, tl.x + SCALE(10.f), br.x - SCALE(10.f));
                fg->AddTriangleFilled(ImVec2(cx - caret, br.y - 0.5f), ImVec2(cx + caret, br.y - 0.5f), ImVec2(cx, br.y + caret), bg);

                const ImVec2 dc(tl.x + pad_x + dot * 0.5f, (tl.y + br.y) * 0.5f);
                fg->AddCircleFilled(dc, dot * 0.5f, draw->get_clr({ data->color[0], data->color[1], data->color[2], 1.f }, a), 16);
                fg->AddCircle(dc, dot * 0.5f, draw->get_clr(ImVec4(1.f, 1.f, 1.f, 0.25f), a), 16, SCALE(1.f));

                fg->AddText(tf, tf->FontSize, ImVec2(IM_FLOOR(dc.x + dot * 0.5f + SCALE(6.f)), IM_FLOOR((tl.y + br.y - ts.y) * 0.5f)), draw->get_clr(clr->widgets.text, a), text);
            }
        }
    }

    var->gui.color_edit_rect = ImRect(var->gui.color_edit_rect.Min - SCALE(elements->checkbox.add_size * 2, 0), var->gui.color_edit_rect.GetBL() - SCALE(elements->checkbox.add_size, 0));

    return *value_changed;
}
