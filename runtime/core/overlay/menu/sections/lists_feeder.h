#pragma once

#include <core/overlay/menu/sections/lists_data.h>

namespace lists_data
{
	namespace impl
	{
		inline std::atomic<uint64_t> last_tick_ms { 0 };

		inline auto tick() -> void
		{
			if (!overlay::utils::menu_opened) return;

			uint64_t now = (uint64_t)GetTickCount64();
			if (now - last_tick_ms.load(std::memory_order_relaxed) < 200) return;
			last_tick_ms.store(now, std::memory_order_relaxed);

			auto*       local      = game::entities::local_player();
				game::vec3  local_pos  = local ? local->coordinates() : game::vec3{ 0, 0, 0 };
				const bool  have_local = local != nullptr;

				std::vector<player_row_t> rows;
				rows.reserve(64);

				const auto& peds = game::entities::peds();
				for (auto* ped : peds)
				{
					if (!ped || ped == local) continue;
					if (ped->is_npc_by_type()) continue;

					const auto coords = ped->coordinates();
					const float dx = coords.x - local_pos.x;
					const float dy = coords.y - local_pos.y;
					const float dz = coords.z - local_pos.z;
					const float distance = have_local ? sqrtf(dx * dx + dy * dy + dz * dz) : 0.f;

					std::string name = game::names::get_player_name(ped);
					if (name.empty()) name = "...";

					rows.push_back({ std::move(name), distance, ped->is_invisible_cheat(), { coords.x, coords.y, coords.z }, game::names::netid_from_ped(ped), (uint64_t)ped });
				}

				{
					std::lock_guard<std::mutex> lk(players_mutex);
					players = std::move(rows);
				}

				std::vector<vehicle_row_t> v_rows;
				v_rows.reserve(64);

				const auto& v_snaps = features::visuals::wheels::snapshots();
				for (const auto& vs : v_snaps)
				{
					if (!vs.vehicle) continue;

					std::string vname;
					{
						char buf[17] = {};
						for (size_t i = 0; i < 16 && vs.name[i]; i++)
							buf[i] = vs.name[i];
						vname = buf;
					}
					if (vname.empty()) vname = std::string(xor_a("Vehicle"));

					std::string vplate;
					{
						char buf[13] = {};
						for (size_t i = 0; i < 12 && vs.plate[i]; i++)
							buf[i] = vs.plate[i];
						vplate = buf;
					}

					v_rows.push_back({ std::move(vname), std::move(vplate), vs.distance, vs.has_occupant, vs.has_driver, vs.driver_is_npc, { vs.center.x, vs.center.y, vs.center.z }, vs.lock_state });
				}

			{
				std::lock_guard<std::mutex> lk(vehicles_mutex);
				vehicles = std::move(v_rows);
			}
		}

		auto update() -> void
		{
			while (true)
			{
				tick();
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
			}
		}
	}
}
