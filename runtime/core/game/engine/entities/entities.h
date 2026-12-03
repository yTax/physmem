#pragma once

namespace game
{
	namespace entities
	{
		namespace def
		{
			constexpr int RING = 4;

			inline std::vector<remote_ptr<c_ped>>     peds_buffer[RING];
			inline std::vector<remote_ptr<c_vehicle>> vehicles_buffer[RING];

			inline std::atomic<int>    peds_front     { 0 };
			inline std::atomic<int>    vehicles_front { 0 };
			inline std::atomic<remote_ptr<c_ped>> local_player   { nullptr };
		}

		inline auto peds()         -> const std::vector<remote_ptr<c_ped>>&     { return def::peds_buffer[def::peds_front.load(std::memory_order_acquire)]; }
		inline auto vehicles()     -> const std::vector<remote_ptr<c_vehicle>>& { return def::vehicles_buffer[def::vehicles_front.load(std::memory_order_acquire)]; }
		inline auto local_player() -> remote_ptr<c_ped>                         { return def::local_player.load(std::memory_order_acquire); }

		namespace impl
		{
			inline std::atomic<uint64_t> entities_last_tick_ms { 0 };
			inline std::atomic<uint64_t> vehicles_last_tick_ms { 0 };

			inline auto tick_local_player() -> void
			{
				auto world = (remote_ptr<c_world>)memory::read<uint64_t>(game::offsets::world);
				if (!world)
					return;

				def::local_player.store(world->local_player(), std::memory_order_release);
			}

			inline auto tick_entities() -> void
			{
				uint64_t now = (uint64_t)GetTickCount64();
				if (now - entities_last_tick_ms.load(std::memory_order_relaxed) < 33)
					return;

				entities_last_tick_ms.store(now, std::memory_order_relaxed);

				auto replay = (remote_ptr<c_replay_interface>)memory::read<uint64_t>(game::offsets::replay_interface);
				if (!replay)
					return;

				auto ped_if = replay->ped_interface();
				if (!ped_if)
					return;

				uint32_t max  = ped_if->ped_maximum();
				auto     list = ped_if->ped_list();
				if (!list || max == 0 || max >= 4096)
					return;

				int back = (def::peds_front.load(std::memory_order_relaxed) + 1) % def::RING;
				list->read_all(max, def::peds_buffer[back]);
				def::peds_front.store(back, std::memory_order_release);
			}

			inline auto tick_occlusion_flag_gated(bool /*need_occlusion*/, float /*max_distance_sq*/) -> void
			{
			}

			inline auto tick_occlusion_flag() -> void
			{
			}

			inline auto tick_vehicles() -> void
			{
				uint64_t now = (uint64_t)GetTickCount64();
				if (now - vehicles_last_tick_ms.load(std::memory_order_relaxed) < 33)
					return;

				vehicles_last_tick_ms.store(now, std::memory_order_relaxed);

				auto replay = (remote_ptr<c_replay_interface>)memory::read<uint64_t>(game::offsets::replay_interface);
				if (!replay)
					return;

				auto veh_if = replay->vehicle_interface();
				if (!veh_if)
					return;

				uint32_t max  = veh_if->vehicle_maximum();
				auto     list = veh_if->vehicle_list();
				if (!list || max == 0 || max >= 4096)
					return;

				int back = (def::vehicles_front.load(std::memory_order_relaxed) + 1) % def::RING;
				list->read_all(max, def::vehicles_buffer[back]);
				def::vehicles_front.store(back, std::memory_order_release);
			}

			auto update_local_player() -> void
			{
				while (true)
				{
					tick_local_player();
					std::this_thread::sleep_for(std::chrono::milliseconds(16));
				}
			}

			auto update_entities() -> void
			{
				while (true)
				{
					tick_entities();
					std::this_thread::sleep_for(std::chrono::milliseconds(33));
				}
			}

			auto update_occlusion_flag() -> void
			{
				while (true)
				{
					tick_occlusion_flag();
					std::this_thread::sleep_for(std::chrono::milliseconds(8));
				}
			}

			auto update_vehicles() -> void
			{
				while (true)
				{
					tick_vehicles();
					std::this_thread::sleep_for(std::chrono::milliseconds(33));
				}
			}
		}
	}
}
