#pragma once

namespace game
{
	namespace names
	{
		namespace def
		{
			inline uint64_t net_id_to_names_ptr { 0 };
			inline bool     resolve_attempted   { false };
			inline std::chrono::steady_clock::time_point last_try { };

			inline std::unordered_map<int, std::string>          net_id_cache;
			inline std::mutex                                    net_id_mutex;

			inline std::unordered_map<game::remote_ptr<game::c_ped>, std::string> ped_cache;
			inline std::shared_mutex                             ped_mutex;
		}

		inline auto resolve_once() -> void
		{
			if (def::resolve_attempted)
				return;

			auto now = std::chrono::steady_clock::now();
			if (now - def::last_try < std::chrono::seconds(1))
				return;
			def::last_try = now;

			auto mod = memory::get_module_by_name(xor_a("citizen-playernames-five.dll"));
			if (!mod.base || !mod.size)
				return;

			def::resolve_attempted = true;

			uint64_t match = memory::impl::pattern_scan(mod.base, mod.size, xor_a("48 8B 15 ? ? ? ? 48 C1 E1"), 0);
			if (!match)
				return;

			int32_t disp = memory::read<int32_t>(match + 3);
			def::net_id_to_names_ptr = match + 7 + disp;
		}

		inline auto fnv1a_netid(uint32_t net_id) -> uint64_t
		{
			uint64_t h = 0xCBF29CE484222325ull;
			for (int i = 0; i < 4; i++)
			{
				uint8_t b = (uint8_t)(net_id >> (i * 8));
				h = (h ^ b) * 0x100000001B3ull;
			}
			return h;
		}

		inline auto compute_net_id(game::remote_ptr<game::c_player_info> info) -> int
		{
			uint64_t peer = info->peer_address();
			uint32_t local_ip = memory::read<uint32_t>(peer + 176);
			return (int)((local_ip & 0xFFFF) ^ 0xFEED);
		}

		inline auto netid_from_ped(game::remote_ptr<game::c_ped> ped) -> int
		{
			if (!ped) return 0;
			auto info = ped->player_info();
			if (!info) return 0;
			return compute_net_id(info);
		}

		inline auto resolve_name_by_net_id(int net_id) -> std::string
		{
			if (!def::net_id_to_names_ptr)
				return {};

			uint64_t end_addr   = memory::read<uint64_t>(def::net_id_to_names_ptr - 0x10);
			uint64_t table_base = memory::read<uint64_t>(def::net_id_to_names_ptr + 0x10);
			uint64_t hash_mask  = memory::read<uint64_t>(def::net_id_to_names_ptr + 0x28);

			if (!end_addr || !table_base)
				return {};

			uint64_t hash         = fnv1a_netid((uint32_t)net_id);
			uint64_t bucket       = table_base + 0x10 * (hash & hash_mask);
			uint64_t bucket_first = memory::read<uint64_t>(bucket);
			uint64_t node         = memory::read<uint64_t>(bucket + 0x8);

			if (!node || node == end_addr)
				return {};

			if ((int)memory::read<uint32_t>(node + 0x10) != net_id)
			{
				while (node != bucket_first)
				{
					node = memory::read<uint64_t>(node + 0x8);
					if (!node || node == end_addr) return {};
					if ((int)memory::read<uint32_t>(node + 0x10) == net_id)
						break;
				}
			}

			if (node == end_addr || (int)memory::read<uint32_t>(node + 0x10) != net_id)
				return {};

			uint64_t name_addr = node + 0x18;
			uint64_t name_cap  = memory::read<uint64_t>(node + 0x30);
			if (name_cap >= 0x10)
				name_addr = memory::read<uint64_t>(node + 0x18);

			if (!name_addr)
				return {};

			std::string result = memory::read_string(name_addr, 64);
			for (auto& c : result)
			{
				uint8_t u = (uint8_t)c;
				if (u != 0 && u < 32) c = ' ';
			}

			return result;
		}

		inline auto resolve_ped(game::remote_ptr<game::c_ped> ped, bool& out_resolved) -> std::string
		{
			out_resolved = false;
			if (!ped) return {};

			game::remote_ptr<game::c_player_info> info = ped->player_info();
			if (!info) return xor_a("NPC");

			resolve_once();
			if (!def::net_id_to_names_ptr) return {};

			int net_id = compute_net_id(info);

			{
				std::lock_guard<std::mutex> lk(def::net_id_mutex);
				auto it = def::net_id_cache.find(net_id);
				if (it != def::net_id_cache.end())
				{
					out_resolved = true;
					return it->second;
				}
			}

			std::string name = resolve_name_by_net_id(net_id);

			if (name.empty())
				return xor_a("Unknown");

			{
				std::lock_guard<std::mutex> lk(def::net_id_mutex);
				def::net_id_cache[net_id] = name;
			}

			out_resolved = true;
			return name;
		}

		inline auto get_player_name(game::remote_ptr<game::c_ped> ped) -> std::string
		{
			if (!ped) return {};

			std::shared_lock<std::shared_mutex> lk(def::ped_mutex);
			auto it = def::ped_cache.find(ped);
			if (it != def::ped_cache.end())
				return it->second;

			return {};
		}

		namespace impl
		{
			inline std::atomic<uint64_t> last_tick_ms { 0 };

			inline auto tick() -> void
			{
				uint64_t now = (uint64_t)GetTickCount64();
				if (now - last_tick_ms.load(std::memory_order_relaxed) < 200) return;
				last_tick_ms.store(now, std::memory_order_relaxed);

				const auto& peds = game::entities::peds();

				std::unordered_set<game::remote_ptr<game::c_ped>> seen;
				seen.reserve(peds.size());

				for (auto ped : peds)
				{
					if (!ped) continue;
					seen.insert(ped);

					bool already_resolved = false;
					{
						std::shared_lock<std::shared_mutex> lk(def::ped_mutex);
						auto it = def::ped_cache.find(ped);
						if (it != def::ped_cache.end())
						{
							const std::string& cur = it->second;
							if (cur != xor_a("NPC") && cur != xor_a("Unknown") && !cur.empty())
								already_resolved = true;
						}
					}
					if (already_resolved) continue;

					bool ok = false;
					std::string name = resolve_ped(ped, ok);

					{
						std::unique_lock<std::shared_mutex> lk(def::ped_mutex);
						if (ok)
							def::ped_cache[ped] = name;
						else if (def::ped_cache.find(ped) == def::ped_cache.end())
							def::ped_cache[ped] = name;
					}
				}

				{
					std::unique_lock<std::shared_mutex> lk(def::ped_mutex);
					for (auto it = def::ped_cache.begin(); it != def::ped_cache.end(); )
					{
						if (seen.find(it->first) == seen.end())
							it = def::ped_cache.erase(it);
						else
							++it;
					}
				}
			}

			inline auto update() -> void
			{
				while (true)
				{
					tick();
					std::this_thread::sleep_for(std::chrono::milliseconds(200));
				}
			}
		}
	}
}
