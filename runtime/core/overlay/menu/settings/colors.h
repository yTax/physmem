#pragma once
#include "imgui.h"
#include <memory>

class c_colors
{
public:
    ImColor accent{ 128, 112, 248 };
    ImColor on_accent{ 255, 255, 255 };

    struct
    {
        ImColor background{ 21, 21, 24 };
        ImColor sub_background{ 21, 21, 24 };
        ImColor stroke{ 34, 34, 39 };
        ImColor section{ 28, 28, 32 };
    } window;

    struct
    {
        ImColor background{ 28, 28, 32 };
        ImColor sub_background{ 38, 38, 43 };
        ImColor text{ 238, 239, 243 };
        ImColor text_inactive{ 158, 160, 168 };
        ImColor stroke{ 40, 40, 45 };
        ImColor sub_stroke{ 56, 56, 62 };
    } widgets;
};

inline std::unique_ptr<c_colors> clr = std::make_unique<c_colors>();
