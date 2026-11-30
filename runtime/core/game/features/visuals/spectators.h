#pragma once

#include <core/overlay/menu/headers/includes.h>
#include <core/overlay/menu/helpers/image.h>
#include <core/overlay/menu/data/logo.h>
#include <core/overlay/hud.h>

namespace features
{
	namespace visuals
	{
		namespace spectators
		{
			namespace def
			{
				inline constexpr float observer_distance_max = 30.0f;
				inline constexpr float anchor_top_pct          = 0.04f;
			}

			namespace impl
			{
				inline overlay::hud::list_state_t state;

				inline auto render() -> void
				{
					if (!settings::esp::spectators())
						return;

					auto* local = game::entities::local_player();
					if (!local) return;

					game::vec3 local_pos = local->coordinates();

					struct entry { std::string name; float distance; };
					std::vector<entry> live;
					live.reserve(8);

					const auto& snapshots = skeleton::snapshots();
					for (const auto& snap : snapshots)
					{
						if (!snap.invisible_cheat) continue;
						if (!snap.cache_valid || !snap.bones_valid) continue;
						if (snap.is_npc || snap.ped == local) continue;

						const game::vec3& p = snap.bones_world[skeleton::BONE_PELVIS];
						float dx = p.x - local_pos.x, dy = p.y - local_pos.y, dz = p.z - local_pos.z;
						float distance = sqrtf(dx * dx + dy * dy + dz * dz);

						if (distance > def::observer_distance_max) continue;

						std::string name = snap.player_name;
						if (name.empty()) name = std::string(xor_a("..."));
						live.push_back({ std::move(name), distance });
					}

					std::sort(live.begin(), live.end(),
						[](const entry& a, const entry& b) { return a.distance < b.distance; });

					std::vector<overlay::hud::row_t> rows;
					rows.reserve(live.size());
					for (const auto& e : live)
					{
						char d[16]; snprintf(d, sizeof(d), "%.0fm", e.distance);
						rows.push_back({ e.name, d, e.distance < 15.f ? 2 : 0 });
					}

					const ImVec2 scr(overlay::utils::overlay_size.x, overlay::utils::overlay_size.y);
					overlay::hud::list_panel(state, "Spectators", ui::icon::eye, rows, ImVec2(SCALE(20.f), scr.y * 0.18f), false);
				}
			}
		}
	}
}
