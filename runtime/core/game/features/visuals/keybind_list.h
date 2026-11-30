#pragma once

#include <core/overlay/menu/headers/includes.h>
#include <core/overlay/menu/helpers/image.h>
#include <core/overlay/menu/data/logo.h>
#include <core/overlay/hud.h>

const char* get_key_name(ImGuiKey key);

namespace features
{
	namespace visuals
	{
		namespace keybind_list
		{
			namespace impl
			{
				using hud_state_t = overlay::hud::list_state_t;

				inline auto display_name(const std::string& s) -> std::string
				{
					auto p = s.find("##");
					return (p == std::string::npos) ? s : s.substr(0, p);
				}

				inline auto key_display(int key) -> std::string
				{
					if (key <= 0) return std::string("...");
					return std::string(get_key_name((ImGuiKey)key));
				}

				struct entry { std::string name; int key; int mode; };

				inline auto collect() -> std::vector<entry>
				{
					std::vector<entry> out;
					out.reserve(8);
					for (auto& [name, var] : cfg->all_options())
					{
						auto* cb = std::get_if<checkbox_t>(&var);
						if (!cb) continue;
						if (!cb->keybind) continue;
						if (cb->key_data.key == 0) continue;

						const bool toggle_mode = (cb->key_data.mode == 0);
						const bool active = toggle_mode ? cb->callback : cb->is_active;
						if (!active) continue;

						out.push_back({ display_name(name), cb->key_data.key, cb->key_data.mode });
					}
					return out;
				}

				inline hud_state_t state;

				inline auto render() -> void
				{
					if (!settings::esp::keybind_list()) return;

					auto live = collect();
					std::sort(live.begin(), live.end(),
						[](const entry& a, const entry& b) { return a.name < b.name; });

					std::vector<overlay::hud::row_t> rows;
					rows.reserve(live.size());
					for (const auto& e : live)
						rows.push_back({ e.name, key_display(e.key) + (e.mode == 1 ? std::string("  hold") : std::string()), 1 });

					const ImVec2 scr(overlay::utils::overlay_size.x, overlay::utils::overlay_size.y);
					overlay::hud::list_panel(state, "Keybinds", ui::icon::keyboard, rows, ImVec2(scr.x - SCALE(250.f), scr.y * 0.18f), false);
				}
			}
		}
	}
}
