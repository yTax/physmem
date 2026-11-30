#pragma once
#include <string>
#include "imgui.h"

class c_elements
{
public:

    struct
    {
        float window_padding{ 15 };
        float line_padding{ 25 };
        float text_padding{ 10 };
        float rounding{ 4 };
        float image_size{ 30 };
    } topbar;

    struct
    {
        ImVec2 padding{ 10, 10 };
        ImVec2 spacing{ 10, 10 };
        float rounding{ 6 };
    } section;

    struct
    {
        ImVec2 padding{ 15, 15 };
        ImVec2 spacing{ 15, 20 };
        float rounding{ 4 };
        float top{ 25 };
        float bottom{ 25 };
        float item_spacing{ 17 };
    } sub_section;

    struct
    {
        ImVec2 padding{ 12, 12 };
        ImVec2 spacing{ 12, 12 };
    } content;

    struct
    {
        ImVec2 padding{ 10, 4 };
        ImVec2 spacing{ 10, 0 };
        float rounding{ 10 };
        float header{ 40 };
        float row_pad{ 8 };
    } child;

    struct
    {
        float height{ 38 };
        float size{ 18 };
        float radius{ 5 };
        float padding{ 3 };
        float add_size{ 13 };
        float zone{ 96 };
        float switch_w{ 32 };
        float switch_h{ 18 };
    } checkbox;

    struct
    {
        float height{ 50 };
        float size{ 12 };
        float track{ 4 };
        float padding{ 1 };
    } slider;

    struct
    {
        float height{ 38 };
        float size{ 28 };
        float padding{ 10 };
        float rounding{ 7 };
        float window_padding{ 6 };
        float scrollbar_content{ 6 };
        ImVec2 scrollbar_border{ 6, 6 };
        float field_min{ 128 };
        float field_max{ 186 };
        float field_ratio{ 0.5f };
    } dropdown;

    struct
    {
        float height{ 26 };
        float padding{ 10 };
    } selectable;

    struct
    {
        float height{ 40 };
        float inner{ 30 };
        float rounding{ 8 };
    } button;

    struct
    {
        float height{ 28 };
        float rounding{ 7 };
        float width{ 196 };
        float window_padding{ 8 };
        ImVec2 padding{ 10, 10 };
        ImVec2 spacing{ 8, 8 };
    } keybind;

    struct
    {
        float width{ 232 };
        float title{ 34 };
        float rounding{ 12 };
        float content_rounding{ 7 };
        float circle_size{ 12 };
        ImVec2 padding{ 12, 12 };
        ImVec2 spacing{ 10, 10 };
        ImVec2 bar_size{ 150, 8 };
        float grab_width{ 4 };
        float grab_padding{ 1 };
        float button_height{ 28 };
        float window_padding{ 8 };
        float swatch{ 16 };
    } color_edit;

    struct
    {
        float height{ 52 };
        float size{ 32 };
        float rounding{ 8 };
        float padding{ 12 };
        float line_padding{ 7 };
        float search_rounding{ 8 };
    } text_field;
};

inline std::unique_ptr<c_elements> elements = std::make_unique<c_elements>();
