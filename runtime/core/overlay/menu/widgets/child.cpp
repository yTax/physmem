#include "../headers/functions.h"
#include "../headers/widgets.h"
#include <cstring>

struct child_header_t
{
    const char* id;
    const char* title;
    ui::icon    ic;
};

static const child_header_t child_headers[] = {
    { "legit_aimbot_left",          "Aimbot",         ui::icon::target     },
    { "legit_aimbot_right",         "Targeting",      ui::icon::sliders    },
    { "legit_silent_left",          "Silent Aim",     ui::icon::pointer    },
    { "legit_silent_right",         "Targeting",      ui::icon::sliders    },
    { "legit_trigger_left",         "Triggerbot",     ui::icon::zap        },
    { "legit_trigger_right",        "Filters",        ui::icon::sliders    },
    { "esp_peds_left",              "Players",        ui::icon::users      },
    { "esp_peds_right",             "Elements",       ui::icon::layers     },
    { "esp_vehicles_left",          "Vehicles",       ui::icon::car        },
    { "esp_vehicles_right",         "Information",    ui::icon::info       },
    { "exploits_player_left",       "Player",         ui::icon::user       },
    { "exploits_player_right",      "Misc",           ui::icon::sliders    },
    { "exploits_vehicle_left",      "Vehicle",        ui::icon::car        },
    { "exploits_vehicle_right",     "Appearance",     ui::icon::palette    },
    { "exploits_weapon_left",       "Weapon",         ui::icon::gun        },
    { "exploits_weapon_right",      "Appearance",     ui::icon::palette    },
    { "configs_left",               "Profiles",       ui::icon::folder     },
    { "configs_right",              "Details",        ui::icon::sliders    },
    { "lists_players_left",         "Players",        ui::icon::users      },
    { "lists_players_right",        "Actions",        ui::icon::zap        },
    { "lists_vehicles_left",        "Vehicles",       ui::icon::car        },
    { "lists_vehicles_right",       "Actions",        ui::icon::wrench     },
    { "config_general_left",        "General",        ui::icon::gear       },
    { "config_general_right",       "Interface",      ui::icon::monitor    },
    { "config_esp_font_left",       "ESP Font",       ui::icon::type       },
    { "fh_bind_left",               "Friend Helper",  ui::icon::user_plus  },
    { "fh_prox_right",              "Proximity",      ui::icon::radar      },
};

static const child_header_t* find_child_header(std::string_view name)
{
    for (const child_header_t& h : child_headers)
        if (name == h.id)
            return &h;
    return nullptr;
}

void c_widgets::begin_child(std::string_view name)
{
    ImGuiWindow* window = gui->get_window();
    const ImVec2 pos = window->DC.CursorPos;

    const float gap     = SCALE(elements->content.spacing.x);
    const float inner_w = gui->content_max().x - window->WindowPadding.x;
    const float width   = IM_FLOOR((inner_w - gap) * 0.5f);
    const float height  = ImGui::GetContentRegionAvail().y;

    const child_header_t* hdr = find_child_header(name);

    ImDrawList* dl = gui->window_drawlist();
    const float  r = SCALE(elements->child.rounding);
    const ImVec2 b_tl(pos.x, pos.y);
    const ImVec2 b_br(pos.x + width, pos.y + height);

    draw->rect_filled(dl, b_tl, b_br, draw->get_clr(clr->window.background), r);

    float header_h = SCALE(4.f);
    if (hdr)
    {
        ImFont* fnt = font->get(ui_font_bold_data, 13);

        header_h = SCALE(elements->child.header);
        const float pad_x = SCALE(elements->child.padding.x + elements->child.row_pad);
        const float ic_sz = SCALE(13.f);
        const float cy    = pos.y + header_h * 0.5f;

        float tx = pos.x + pad_x;
        ui::icon_draw(dl, hdr->ic, ImVec2(tx + ic_sz * 0.5f, cy), ic_sz, draw->get_clr(clr->accent));
        tx += ic_sz + SCALE(9.f);
        if (fnt)
        {
            const ImVec2 ts = fnt->CalcTextSizeA(fnt->FontSize, FLT_MAX, 0.f, hdr->title);
            dl->AddText(fnt, fnt->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(cy - ts.y * 0.5f)), draw->get_clr(clr->widgets.text), hdr->title);
        }

        const float ly = IM_FLOOR(pos.y + header_h) + 0.5f;
        dl->AddLine(ImVec2(pos.x, ly), ImVec2(b_br.x, ly), draw->get_clr(clr->window.stroke), SCALE(1));
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + header_h));

    gui->push_var(style_var_window_padding, SCALE(elements->child.padding));
    gui->begin_def_child(name.data() + std::string("content_child"), ImVec2(width, height - header_h), 0, window_flags_always_use_window_padding | window_flags_no_move | window_flags_no_saved_settings);
    gui->push_var(style_var_item_spacing, SCALE(elements->child.spacing));
}

void c_widgets::end_child()
{
    gui->pop_var();
    gui->end_def_child();
    gui->pop_var();
}
