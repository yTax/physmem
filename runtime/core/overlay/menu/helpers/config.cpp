#include "../headers/functions.h"
#include "../headers/widgets.h"
#include "../headers/config.h"
#include <utility>
#include <windows.h>
#include <imgui_internal.h>
#include "../settings/colors.h"

static std::string strip_imgui_suffix(const std::string& s)
{
    auto p = s.find("##");
    return p == std::string::npos ? s : s.substr(0, p);
}

static SRWLOCK g_config_init_lock = SRWLOCK_INIT;

void c_config::init_config()
{
    static bool init = false;
    AcquireSRWLockExclusive(&g_config_init_lock);
    struct UnlockGuard { ~UnlockGuard() { ReleaseSRWLockExclusive(&g_config_init_lock); } } unlock_guard;

    if (!init)
    {
        init = true;
        add_option<checkbox_t>("Enable Visuals",  true, true);
        add_option<multi_dropdown_t>("Targets##esp", bool_t{ true, false, false, true }, string_t{ "Players", "Peds", "Dead", "Friends" });
        add_option<checkbox_t>("Visible Check##esp",  true);
        add_option<checkbox_t>("Spectator List", true);
        add_option<checkbox_t>    ("Radar##radar",            false);
        add_option<slider_float_t>("Radar Size##radar",       190.f, 120.f, 360.f, "%.0f px");
        add_option<slider_float_t>("Radar Range##radar",      150.f, 25.f,  500.f, "%.0f m");
        add_option<checkbox_t>    ("Radar Show Peds##radar",  false);
        add_option<checkbox_t>    ("Radar Show Names##radar", false);
        add_option<checkbox_t>    ("Radar Rotate##radar",     true);
        add_option<checkbox_t>("Keybind List",   false);
        add_option<slider_float_t>("Render Distance", 250.0f, 50.0f, 500.0f, "%.0fm");
        add_option<checkbox_t>("Target RGB",      true);
        add_option<checkbox_t>("Enable Skeleton", true);
        add_option<color_edit_t>("Enable Skeleton##vis",   col_t{ 1.0f, 1.0f, 1.0f, 0.608f }, true);
        add_option<color_edit_t>("Enable Skeleton##invis", col_t{ 0.62f, 0.63f, 0.68f, 0.608f }, true);
        add_option<slider_float_t>("Skeleton Thickness",   1.5f, 0.5f, 4.0f, "%.1f");
        add_option<checkbox_t>("Enable Head Circle", false);
        add_option<color_edit_t>("Enable Head Circle##vis",   col_t{ 1.0f, 1.0f, 1.0f, 0.85f }, true);
        add_option<color_edit_t>("Enable Head Circle##invis", col_t{ 0.62f, 0.63f, 0.68f, 0.85f }, true);
        add_option<dropdown_t>    ("Head Circle Style", 0, string_t{ "Circle", "Dot", "Square", "Filled Circle" });
        add_option<slider_float_t>("Head Circle Size",      1.0f, 0.3f, 3.0f, "%.1fx");
        add_option<slider_float_t>("Head Circle Thickness", 1.5f, 0.5f, 4.0f, "%.1f");
        add_option<checkbox_t>("Show Flags", false);
        add_option<color_edit_t>("Show Flags##color", col_t{ 1.0f, 0.76f, 0.32f, 1.0f }, false);
        add_option<checkbox_t>("Enable Box", false);
        add_option<color_edit_t>("Enable Box##vis",   col_t{ 1.0f, 1.0f, 1.0f, 0.608f }, true);
        add_option<color_edit_t>("Enable Box##invis", col_t{ 0.62f, 0.63f, 0.68f, 0.608f }, true);
        add_option<dropdown_t>  ("Enable Box##style", 0, string_t{ "Normal", "Normal Filled", "Corned" });
        add_option<color_edit_t>("Enable Box##fill",  col_t{ 1.0f, 1.0f, 1.0f, 0.12f }, false);

        add_option<checkbox_t>     ("Enable View Angle", false);
        add_option<color_edit_t>   ("Enable View Angle##color", col_t{ 0.50f, 0.44f, 0.97f, 0.9f }, false);
        add_option<checkbox_t>("Enable Health", true);
        add_option<color_edit_t>("Health Position##color", col_t{ 0.45f, 0.90f, 0.60f, 1.0f }, false);
        add_option<dropdown_t>  ("Health Position##pos",   1, string_t{ "Top", "Bottom", "Left", "Right" });

        add_option<checkbox_t>("Enable Armor", false);
        add_option<color_edit_t>("Armor Position##color", col_t{ 0.50f, 0.72f, 1.0f, 1.0f }, false);
        add_option<dropdown_t>  ("Armor Position##pos",   1, string_t{ "Top", "Bottom", "Left", "Right" });

        add_option<checkbox_t>("Enable Name", true);
        add_option<color_edit_t>("Enable Name##vis",   col_t{ 1.0f, 1.0f, 1.0f, 1.0f }, true);
        add_option<color_edit_t>("Enable Name##invis", col_t{ 0.7f, 0.7f, 0.7f, 1.0f }, true);
        add_option<dropdown_t>  ("Enable Name##pos",   0, string_t{ "Top", "Bottom", "Left", "Right" });

        add_option<checkbox_t>("Enable Weapon", false);
        add_option<color_edit_t>("Enable Weapon##vis",   col_t{ 1.0f, 1.0f, 1.0f, 1.0f }, true);
        add_option<color_edit_t>("Enable Weapon##invis", col_t{ 0.7f, 0.7f, 0.7f, 1.0f }, true);
        add_option<dropdown_t>  ("Enable Weapon##pos",     1, string_t{ "Top", "Bottom", "Left", "Right" });
        add_option<dropdown_t>  ("Enable Weapon##display", 0, string_t{ "Icon", "Text" });
        add_option<slider_float_t>("Weapon Icon Size",     22.f, 12.f, 40.f, "%.0fpx");
        add_option<checkbox_t>  ("Hide Unarmed", true);

        add_option<checkbox_t>("Enable Distance", false);
        add_option<color_edit_t>("Enable Distance##vis",   col_t{ 1.0f, 1.0f, 1.0f, 1.0f }, true);
        add_option<color_edit_t>("Enable Distance##invis", col_t{ 0.7f, 0.7f, 0.7f, 1.0f }, true);
        add_option<dropdown_t>  ("Enable Distance##pos",   1, string_t{ "Top", "Bottom", "Left", "Right" });

        add_option<color_edit_t>("Show Friends##color", col_t{ 0.36f, 0.90f, 0.56f, 1.0f }, false);
        add_option<color_edit_t>("Show Enemies##color", col_t{ 1.0f, 0.62f, 0.30f, 1.0f }, false);

        add_option<checkbox_t>     ("Enable Vehicle ESP", false);
        add_option<checkbox_t>     ("Only Unoccupied", false);
        add_option<slider_float_t> ("Vehicle Render Distance", 200.0f, 50.0f, 500.0f, "%.0fm");

        add_option<checkbox_t>     ("Enable Vehicle Box", false);
        add_option<color_edit_t>   ("Enable Vehicle Box##color", col_t{ 1.0f, 1.0f, 1.0f, 0.55f }, false);
        add_option<dropdown_t>     ("Vehicle Box Style", 1, string_t{ "Full", "Corners", "3D" });

        add_option<checkbox_t>     ("Enable Vehicle Skeleton", false);
        add_option<color_edit_t>   ("Enable Vehicle Skeleton##color", col_t{ 0.80f, 0.82f, 0.88f, 0.6f }, false);

        add_option<checkbox_t>     ("Enable Vehicle Wheels", false);
        add_option<slider_float_t> ("Vehicle Wheels Radius", 3.0f, 1.0f, 8.0f, "%.1f");

        add_option<checkbox_t>     ("Enable Vehicle Marker", true);
        add_option<color_edit_t>   ("Enable Vehicle Marker##color", col_t{ 0.50f, 0.44f, 0.97f, 1.0f }, false);
        add_option<slider_float_t> ("Vehicle Marker Size", 3.0f, 1.0f, 12.0f, "%.1f");

        add_option<checkbox_t>     ("Enable Vehicle Plate", false);
        add_option<color_edit_t>   ("Enable Vehicle Plate##color", col_t{ 0.95f, 0.90f, 0.72f, 1.0f }, false);

        add_option<checkbox_t>     ("Enable Vehicle Name", true);
        add_option<color_edit_t>   ("Enable Vehicle Name##color", col_t{ 1.0f, 1.0f, 1.0f, 1.0f }, false);

        add_option<checkbox_t>     ("Enable Vehicle Lock State", false);
        add_option<checkbox_t>     ("Enable Vehicle Driver", true);

        add_option<checkbox_t>     ("Enable Vehicle Distance", true);
        add_option<color_edit_t>   ("Enable Vehicle Distance##color", col_t{ 1.0f, 1.0f, 1.0f, 1.0f }, false);

        add_option<checkbox_t>     ("Enable Vehicle Speed", false);
        add_option<color_edit_t>   ("Enable Vehicle Speed##color", col_t{ 0.60f, 0.88f, 1.0f, 1.0f }, false);

        add_option<checkbox_t>     ("Enable Vehicle Health", false);
        add_option<color_edit_t>   ("Enable Vehicle Health##color", col_t{ 0.45f, 0.90f, 0.60f, 1.0f }, false);
        add_option<dropdown_t>     ("Enable Vehicle Health##pos",   0, string_t{ "Body", "Engine" });

        add_option<checkbox_t>    ("Silent Aim",                false, true);
        add_option<slider_float_t>("FOV X",          60.f,  3.f,   500.f, "%.0f");
        add_option<slider_float_t>("FOV Y",          60.f,  3.f,   500.f, "%.0f");
        add_option<slider_float_t>("Max Distance",   300.f, 10.f,  2000.f, "%.0fm");
        add_option<dropdown_t>    ("Hitbox",         0, string_t{ "Head", "Neck", "Chest", "Pelvis", "Closest Bone (Crosshair)" });
        add_option<multi_dropdown_t>("Closest Bones", bool_t{ true, true, true, true, true, true, true, true, true, true, true, true, false, false, false, false, false, false }, string_t{ "Head", "Neck", "Spine3", "Pelvis", "L Clavicle", "R Clavicle", "L UpperArm", "R UpperArm", "L Forearm", "R Forearm", "L Hand", "R Hand", "L Thigh", "R Thigh", "L Calf", "R Calf", "L Foot", "R Foot" });
        add_option<checkbox_t>    ("Visible Check##silent",  true);
        add_option<multi_dropdown_t>("Targets##silent",
            bool_t{ false, false, false, false },
            string_t{ "Peds", "Dead", "Friends", "Admins" });
        add_option<checkbox_t>    ("Prediction",     true);
        add_option<checkbox_t>    ("Instant Hit##silent", true);
        add_option<checkbox_t>    ("Respect Weapon Range", false);
        add_option<checkbox_t>    ("Target Lock",    false);
        add_option<checkbox_t>    ("Target Wheels",  false);
        add_option<dropdown_t>    ("Target Wheels##mode", 1, string_t{ "Only Wheels", "Closest (Ped or Wheel)" });
        add_option<slider_int_t>  ("Miss Chance",    0,      0,     100,    "%d%%");
        add_option<checkbox_t>    ("Magic Bullet",   false, true);
        add_option<checkbox_t>    ("Show FOV",       true);
        add_option<color_edit_t>  ("Show FOV##color", col_t{ 0.50f, 0.44f, 0.97f, 0.65f }, true);
        add_option<checkbox_t>    ("Aim Line",       false, false);
        add_option<color_edit_t>  ("Aim Line##color", col_t{ 0.40f, 0.85f, 1.0f, 0.95f }, false);

        add_option<checkbox_t>    ("Triggerbot",            false, true);
        add_option<slider_float_t>("Max Distance##trig",   150.f, 10.f, 500.f, "%.0fm");
        add_option<slider_int_t>  ("Delay##trig",          35,   0,   500, "%dms");
        add_option<checkbox_t>    ("Random Delay##trig",  false);
        add_option<slider_int_t>  ("Delay Min##trig",     20,   0,   500, "%dms");
        add_option<slider_int_t>  ("Delay Max##trig",     120,  0,   500, "%dms");
        add_option<dropdown_t>    ("Fire Mode##trig",      0, string_t{ "Auto", "Tap" });
        add_option<slider_int_t>  ("Shot Interval##trig",  120,  40,  1000, "%dms");
        add_option<slider_int_t>  ("Shot Count##trig",     0,    0,   20,   "%d");
        add_option<checkbox_t>    ("Visible Check##trig",  true);
        add_option<checkbox_t>    ("Respect Range##trig",  true);
        add_option<multi_dropdown_t>("Targets##trig",
            bool_t{ true, false, false, false },
            string_t{ "Peds", "Dead", "Friends", "Admins" });
        add_option<checkbox_t>    ("Skip In Vehicle##trig", true);
        add_option<checkbox_t>    ("Head Only##trig",      false);
        add_option<slider_float_t>("Max Target Speed##trig", 0.f, 0.f, 30.f, "%.1fm/s");

        add_option<checkbox_t>    ("Aimbot",                false, true);
        add_option<slider_float_t>("FOV X##ab",             40.f, 3.f,  500.f, "%.0f");
        add_option<slider_float_t>("FOV Y##ab",             40.f, 3.f,  500.f, "%.0f");
        add_option<slider_float_t>("Max Distance##ab",      500.f, 10.f, 2000.f, "%.0fm");
        add_option<dropdown_t>    ("Hitbox##ab",            0, string_t{ "Head", "Neck", "Chest", "Pelvis", "Closest Bone (Crosshair)" });
        add_option<multi_dropdown_t>("Closest Bones##ab",   bool_t{ true, true, true, true, true, true, true, true, true, true, true, true, false, false, false, false, false, false }, string_t{ "Head", "Neck", "Spine3", "Pelvis", "L Clavicle", "R Clavicle", "L UpperArm", "R UpperArm", "L Forearm", "R Forearm", "L Hand", "R Hand", "L Thigh", "R Thigh", "L Calf", "R Calf", "L Foot", "R Foot" });
        add_option<dropdown_t>    ("Target Selection##ab",  0, string_t{ "Closest to Crosshair", "Closest to Me", "Lowest Health" });
        add_option<checkbox_t>    ("Visible Check##ab",     true);
        add_option<checkbox_t>    ("Respect Weapon Range##ab", false);
        add_option<multi_dropdown_t>("Targets##ab",
            bool_t{ false, false, false, false },
            string_t{ "Peds", "Dead", "Friends", "Admins" });
        add_option<checkbox_t>    ("Sticky Aim##ab",        false);
        add_option<checkbox_t>    ("Show FOV##ab",          true);
        add_option<color_edit_t>  ("Show FOV##ab_color",    col_t{ 1.0f, 1.0f, 1.0f, 0.6f }, true);
        add_option<checkbox_t>    ("Show Line##ab",         false);
        add_option<color_edit_t>  ("Show Line##ab_color",   col_t{ 0.55f, 0.95f, 0.80f, 0.95f }, true);
        add_option<checkbox_t>    ("Smooth##ab",            true);
        add_option<dropdown_t>    ("Aim Style##ab",         1, string_t{ "Snap", "Constant", "Settle", "Pull", "Glide" });
        add_option<slider_int_t>  ("Smooth Horizontal##ab", 0, 0, 100, "%d");
        add_option<slider_int_t>  ("Smooth Vertical##ab",   0, 0, 100, "%d");
        add_option<slider_int_t>  ("Aim Speed##ab",         100, 1, 300, "%d%%");
        add_option<checkbox_t>    ("Roll Aim Boost##ab",    false);
        add_option<slider_float_t>("Roll Boost Multiplier##ab", 2.f, 1.f, 5.f, "%.1fx");

        add_option<checkbox_t>    ("Stream Proof",                 true);
        add_option<checkbox_t>    ("Show Cursor In Captures",      true);

        add_option<checkbox_t>    ("Projector",                    false, true);
        add_option<dropdown_t>    ("Projector Monitor",            0, string_t{ "Default" });
        add_option<checkbox_t>    ("Projector Cursor",             true);
        add_option<checkbox_t>    ("Overlay On Projector",         false);

        add_option<checkbox_t>    ("VSync",                        false);

        add_option<slider_int_t>  ("Max FPS",                      240, 60, 300, "%d");

        add_option<checkbox_t>    ("Menu Key",                     false, false);
        if (auto c = std::get_if<checkbox_t>(&options["Menu Key"]))
            if (c->key_data.key == 0)
                c->key_data.key = ImGuiKey_H;

        add_option<checkbox_t>    ("Panic Key",                    false, false);

        add_option<color_edit_t>  ("Menu Accent Color##color",     col_t{ 0.502f, 0.439f, 0.973f, 1.0f }, false);

        add_option<dropdown_t>    ("ESP Font",                     0, string_t{ "Default (Onest)", "Custom (Font.ttf)" });
        add_option<slider_float_t>("ESP Font Size",                14.f, 8.f, 24.f, "%.0f px");
        add_option<checkbox_t>    ("ESP Font Outline",             true);
        add_option<color_edit_t>  ("ESP Font Outline##color",      col_t{ 0.f, 0.f, 0.f, 0.85f }, false);
        add_option<slider_float_t>("ESP Font Outline Thickness",   1.f, 0.5f, 2.f, "%.1f");

        add_option<checkbox_t>    ("God Mode##xp",                 false, true);
        add_option<checkbox_t>    ("Invisible##xp",                false, true);
        add_option<checkbox_t>    ("Desync##xp",                   false, true);
        add_option<checkbox_t>    ("Fake Lag##xp",                 false, true);
        add_option<slider_int_t>  ("Fake Lag Ms##xp",              100, 1, 150,  "%dms");
        add_option<checkbox_t>    ("No Collision##xp",             false, true);
        add_option<checkbox_t>    ("Infinite Combat Roll##xp",     false);
        add_option<checkbox_t>    ("No Ragdoll##xp",               false);
        add_option<checkbox_t>    ("Infinite Stamina##xp",         false);
        add_option<checkbox_t>    ("Double Shot##xp",              false);
        add_option<checkbox_t>    ("Double Damage##xp",            false);
        add_option<checkbox_t>    ("Anti HS##xp",                    false, true);
        add_option<checkbox_t>    ("Clear Others##antihs_xp",        false);
        add_option<checkbox_t>    ("Bubble##xp",                     false, true);
        add_option<checkbox_t>    ("Clear Others##bubble_xp",        false);
        add_option<checkbox_t>    ("Friend Protect##xp",             false);
        add_option<checkbox_t>    ("Fast Run##xp",                 false);
        add_option<slider_float_t>("Fast Run Speed##xp",           1.35f, 0.5f, 3.0f, "%.2fx");

        add_option<checkbox_t>    ("Solo Session##xp",             false, true);

        add_option<checkbox_t>    ("Auto TP to Waypoint##xp",      false);
        add_option<checkbox_t>    ("NoClip##xp",                   false, true);
        add_option<slider_float_t>("NoClip Speed##xp",             100.f, 10.f, 500.f, "%.0f");
        add_option<dropdown_t>    ("NoClip Modifier##xp",          0, string_t{ "Normal", "Invisible", "Desync" });

        add_option<checkbox_t>    ("Friend Aim Bind##fh",          false, true);
        add_option<slider_float_t>("Friend Proximity Radius##fh",  15.f, 3.f, 100.f, "%.0f m");
        add_option<checkbox_t>    ("Friend Show 3D Circle##fh",    false);
        add_option<color_edit_t>  ("Friend 3D Circle##fh_color",   col_t{ 0.30f, 0.75f, 0.95f, 1.00f }, false);
        add_option<checkbox_t>    ("Friend Show Targets##fh",      true);

        add_option<checkbox_t>    ("Anti Speedboost##xp",          false, true);
        add_option<checkbox_t>    ("Anti Peek##xp",                false, true);
        add_option<slider_float_t>("Range##anti_peek",             100.f, 40.f, 400.f, "%.0fm");
        add_option<dropdown_t>    ("##anti_peek_mode",             0, string_t{ "Smooth", "Instant" });

        add_option<checkbox_t>    ("No Recoil##xp",                false);
        add_option<checkbox_t>    ("No Spread##xp",                false);
        add_option<checkbox_t>    ("Infinite Range##xp",           false);
        add_option<checkbox_t>    ("Rapid Fire##xp",               false);
        add_option<checkbox_t>    ("Infinite Ammo##xp",            false);

        add_option<checkbox_t>    ("Unlock Actions##xp",           false);
        add_option<checkbox_t>    ("No Reload##xp",                false);
        add_option<checkbox_t>    ("Edit Weapon Size##xp",         false);
        add_option<slider_float_t>("Weapon Size##xp",              1.0f, 0.1f, 5.0f, "%.2fx");
        add_option<slider_int_t>  ("Ammo Amount##xp",              150, 1, 300, "%d");

        add_option<checkbox_t>    ("Vehicle God Mode##xp",         false, true);
        add_option<checkbox_t>    ("Unlock All Nearby##xp",        false, true);
        add_option<checkbox_t>    ("Lock All Nearby##xp",          false, true);
        add_option<checkbox_t>    ("Vehicle Custom Color##xp",     false);
        add_option<color_edit_t>  ("Primary Color##xp",            col_t{ 0.50f, 0.44f, 0.97f, 1.0f }, false);
        add_option<color_edit_t>  ("Secondary Color##xp",          col_t{ 0.10f, 0.10f, 0.12f, 1.0f }, false);
        add_option<checkbox_t>    ("Vehicle Rainbow##xp",          false);
        add_option<slider_float_t>("Rainbow Speed##xp",            1.5f, 0.1f, 5.0f, "%.1fx");
        add_option<checkbox_t>    ("Jumping Car##xp",              false);
        add_option<checkbox_t>    ("Rocket Boost##xp",             false);
        add_option<checkbox_t>    ("Parachute##xp",                false);
        add_option<checkbox_t>    ("Ramp Car##xp",                 false);
        add_option<dropdown_t>    ("Vehicle Flag##xp",             0, string_t{ "Jumping Car", "Rocket Boost", "Parachute", "Ramp Car" });
        add_option<checkbox_t>    ("Fix Vehicle Bind##xp",         false, true);
        add_option<checkbox_t>    ("Seat Belt##xp",                false, true);
        add_option<checkbox_t>    ("Tyres Don't Burst##xp",        false);
        add_option<checkbox_t>    ("Don't Fall Off##xp",           false);
        add_option<checkbox_t>    ("Super Handling##xp",           false);
        add_option<checkbox_t>    ("Horn Boost##xp",               false, true);
        add_option<slider_float_t>("Horn Boost Speed##xp",         150.f, 10.f, 300.f, "%.0f km/h");

    }
}

void process_checkbox_keybind(checkbox_t& widget)
{
    if (!widget.keybind || widget.key_data.key == 0)
        return;

    const bool is_toggle_mode = widget.key_data.mode == 0;

    if (is_toggle_mode)
    {
        if (ImGui::IsKeyPressed((ImGuiKey)widget.key_data.key, false))
        {
            if (widget.is_active)
            {
                widget.callback = widget.stored_value;
                widget.is_active = false;
            }
            else
            {
                widget.stored_value = widget.callback;
                widget.callback = !widget.callback;
                widget.is_active = true;
            }
        }
    }
    else
    {

        widget.is_active = ImGui::IsKeyDown((ImGuiKey)widget.key_data.key);
    }
}

void c_config::process_keybinds()
{
    for (auto cb : keybound_boxes)
    {
        if (!cb || !cb->keybind) continue;

        bool is_action = false;
        for (const auto& a : action_keybinds)
            if (a.config_key == cb->name) { is_action = true; break; }
        if (is_action) continue;

        process_checkbox_keybind(*cb);
    }

    for (const auto& a : action_keybinds)
    {
        if (!a.fire) continue;
        auto c = cfg->fill<checkbox_t>(a.config_key);
        if (!c || c->key_data.key == 0) continue;
        if (ImGui::IsKeyPressed((ImGuiKey)c->key_data.key, false))
            a.fire();
    }
}
