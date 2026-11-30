#include "../headers/includes.h"
#include "imgui_impl_dx11.h"

void c_font::update()
{
    if (var->gui.dpi_changed && !data.empty())
    {
        var->gui.dpi = var->gui.stored_dpi / 100.f;

        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;

        ImGuiIO& io = ImGui::GetIO();

        bool added = false;

        static const ImWchar custom_ranges[] = {
            0x0020, 0x00FF,
            0x0400, 0x052F,
            0x2DE0, 0x2DFF,
            0xA640, 0xA69F,
            0x2010, 0x205E,
            0x2600, 0x26FF,
            0x2700, 0x27BF,
            0,
        };

        for (auto& font_t : data)
        {
            if (!font_t.font)
            {
                font_t.font = io.Fonts->AddFontFromMemoryTTF(
                    const_cast<unsigned char*>(font_t.data_ptr),
                    (int)font_t.data_size,
                    SCALE(font_t.size), &cfg, custom_ranges);

                const bool ui_medium = font_t.data_ptr == dm_sans_medium_data.data();
                const bool ui_bold   = font_t.data_ptr == dm_sans_bold_data.data();
                if (font_t.font && (ui_medium || ui_bold))
                {
                    static const ImWchar fallback_ranges[] = {
                        0x0400, 0x052F,
                        0x2DE0, 0x2DFF,
                        0xA640, 0xA69F,
                        0x2600, 0x26FF,
                        0x2700, 0x27BF,
                        0,
                    };

                    ImFontConfig merge_cfg;
                    merge_cfg.FontDataOwnedByAtlas = false;
                    merge_cfg.MergeMode            = true;

                    const std::vector<unsigned char>& fallback = ui_bold ? onest_bold_data : onest_medium_data;
                    io.Fonts->AddFontFromMemoryTTF(
                        const_cast<unsigned char*>(fallback.data()),
                        (int)fallback.size(),
                        SCALE(font_t.size), &merge_cfg, fallback_ranges);
                }

                added = true;
            }
        }

        if (added)
        {
            io.Fonts->Build();
            ImGui_ImplDX11_CreateDeviceObjects();
        }

        var->gui.dpi_changed = false;
    }
}

ImFont* c_font::get(const std::vector<unsigned char>& font_data, float size)
{
    const unsigned char* key_ptr = font_data.data();
    const size_t         key_len = font_data.size();

    ImFont* nearest = nullptr;
    float   nearest_delta = 1e9f;

    for (auto& font : data)
    {
        if (font.data_ptr != key_ptr || font.data_size != key_len)
            continue;
        if (font.size == size && font.font)
            return font.font;
        if (font.font)
        {
            float d = font.size - size; if (d < 0) d = -d;
            if (d < nearest_delta) { nearest_delta = d; nearest = font.font; }
        }
    }

    add(font_data, size);
    var->gui.dpi_changed = true;

    return nearest;
}

void c_font::add(const std::vector<unsigned char>& font_data, float size)
{
    data.push_back({ font_data.data(), font_data.size(), size, nullptr });
}
