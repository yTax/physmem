#pragma once

namespace features
{
	namespace visuals
	{
		namespace skeleton
		{
			enum bone_slot : uint32_t
			{
				BONE_HEAD,
				BONE_NECK,
				BONE_SPINE3,
				BONE_PELVIS,
				BONE_L_CLAVICLE,
				BONE_R_CLAVICLE,
				BONE_L_UPPERARM,
				BONE_R_UPPERARM,
				BONE_L_FOREARM,
				BONE_R_FOREARM,
				BONE_L_HAND,
				BONE_R_HAND,
				BONE_L_THIGH,
				BONE_R_THIGH,
				BONE_L_CALF,
				BONE_R_CALF,
				BONE_L_FOOT,
				BONE_R_FOOT,
				BONE_COUNT
			};

			inline constexpr uint32_t bone_hash[BONE_COUNT] = {
				0x796e, 0x9995, 0x60f2, 0x2e28,
				0xfcd9, 0x29d2, 0xb1c5, 0x9d4d,
				0xeeeb, 0x6e5c, 0x49d9, 0xdead,
				0xe39f, 0xca72, 0xf9bb, 0x9000,
				0x3779, 0xcc4d,
			};

			struct connection { bone_slot a, b; };

			inline constexpr connection connections[] = {
				{ BONE_HEAD,       BONE_NECK        },
				{ BONE_NECK,       BONE_SPINE3      },
				{ BONE_SPINE3,     BONE_PELVIS      },
				{ BONE_NECK,       BONE_L_CLAVICLE  },
				{ BONE_NECK,       BONE_R_CLAVICLE  },
				{ BONE_L_CLAVICLE, BONE_L_UPPERARM  },
				{ BONE_L_UPPERARM, BONE_L_FOREARM   },
				{ BONE_L_FOREARM,  BONE_L_HAND      },
				{ BONE_R_CLAVICLE, BONE_R_UPPERARM  },
				{ BONE_R_UPPERARM, BONE_R_FOREARM   },
				{ BONE_R_FOREARM,  BONE_R_HAND      },
				{ BONE_PELVIS,     BONE_L_THIGH     },
				{ BONE_L_THIGH,    BONE_L_CALF      },
				{ BONE_L_CALF,     BONE_L_FOOT      },
				{ BONE_PELVIS,     BONE_R_THIGH     },
				{ BONE_R_THIGH,    BONE_R_CALF      },
				{ BONE_R_CALF,     BONE_R_FOOT      },
			};
			inline constexpr int connection_count = sizeof(connections) / sizeof(connections[0]);

			struct snapshot
			{
				game::remote_ptr<game::c_ped> ped;
				uint64_t     skel;
				uint32_t     indices[BONE_COUNT];
				bool         invisible_cheat;

				game::vec3   bones_world[BONE_COUNT];
				bool         bones_valid;

				bool         cache_valid;
				bool         is_npc;
				bool         is_dead;
				bool         is_ragdoll;
				bool         is_invincible;
				float        health;
				float        max_health;
				float        health_threshold;
				float        armor;
				uint32_t     weapon_hash;
				std::string  weapon_name;
				std::string  player_name;
				int          netid;
				bool         has_anti_hs;
				bool         has_ghost;
				game::vec3   forward_dir;
				game::vec3   coordinates;
				bool         visible;
			};

			inline auto is_down(const snapshot& s) -> bool
			{
				return s.is_dead || s.is_ragdoll || s.is_invincible;
			}

			inline auto is_visible(const snapshot& s) -> bool
			{
				return game::vis::stable(s.ped, 100);
			}

			namespace def
			{
				constexpr int RING = 8;

				inline std::vector<snapshot> buffer[RING];
				inline std::atomic<int>      front { 0 };
				inline std::atomic<uint32_t> generation { 0 };

				struct writer_cache
				{
					uint64_t skel      { 0 };
					uint64_t trans_ptr { 0 };
					uint64_t bones_ptr { 0 };
					uint32_t indices[BONE_COUNT] { 0 };
					uint32_t idx_min   { 0 };
					uint32_t idx_max   { 0 };
					bool     resolved  { false };
					uint64_t resolve_ms { 0 };

					uint8_t  invis_streak { 0 };
					uint64_t invis_ms     { 0 };

					bool     have_last { false };
					snapshot last_snap {};
					uint8_t  miss_count { 0 };

					uint32_t seen_gen { 0 };
					float    dist_sq  { 0.f };

					uint64_t    nob           { 0 };
					bool        nob_is_player { false };
					uint64_t    w_info        { 0 };
					uint64_t    w_obj         { 0 };
					uint64_t    weapon_ms     { 0 };
					uint32_t    weapon_hash   { 0 };
					std::string weapon_name;
					uint64_t    pinfo         { 0 };
					uint64_t    netid_ms      { 0 };
					int         netid         { 0 };
				};
				inline std::unordered_map<game::remote_ptr<game::c_ped>, writer_cache> cache;

				struct active_ped
				{
					game::remote_ptr<game::c_ped> ped;
					float        dist_sq;
				};
				inline std::vector<active_ped> active;
				inline uint32_t                gen { 0 };

				inline std::unordered_map<uint64_t, std::string> weapon_names;
			}

			inline auto snapshots() -> const std::vector<snapshot>&
			{
				return def::buffer[def::front.load(std::memory_order_acquire)];
			}

			namespace impl
			{
				struct ped_view
				{
					struct span
					{
						uint32_t lo;
						uint32_t hi;
						bool     ok;
						uint8_t  buf[0x200];
					};

					uint64_t base;
					int      count;
					span     spans[4];

					auto add(uint32_t lo, uint32_t hi) -> void
					{
						if (count >= 4 || hi <= lo || hi - lo > sizeof(span::buf)) return;
						span& s = spans[count++];
						s.lo = lo;
						s.hi = hi;
						s.ok = import::call::nt_read_virtual_memory(memory::def::process_handle, (base + lo), s.buf, hi - lo, nullptr) == 0;
					}

					template <typename T>
					auto get(uint32_t off) const -> T
					{
						for (int i = 0; i < count; i++)
						{
							const span& s = spans[i];
							if (off >= s.lo && off + sizeof(T) <= s.hi)
							{
								T v{};
								if (s.ok) memcpy(&v, s.buf + (off - s.lo), sizeof(T));
								return v;
							}
						}
						return memory::read<T>(base + off);
					}
				};

				inline auto resolve_index(uint64_t skel, uint32_t mask) -> uint32_t
				{
					uint64_t hash_struct = memory::read<uint64_t>(skel);
					if (!hash_struct)
						return 0;

					if (memory::read<int16_t>(hash_struct + 0x1A))
					{
						uint16_t buckets = memory::read<uint16_t>(hash_struct + 0x18);
						if (!buckets)
							return 0;

						int64_t table = memory::read<int64_t>(hash_struct + 0x10);
						if (!table)
							return 0;

						int64_t i = memory::read<int64_t>(table + 8 * (mask % buckets));
						for (int step = 0; step < 4; step++)
						{
							if (!i || (uint64_t)i >= 0xCCCCCCCCCCCCCCLL)
								return 0;

							uint32_t cur = memory::read<uint32_t>(i);
							if (cur == mask)
								return memory::read<uint32_t>(i + 4);

							i = memory::read<int64_t>(i + 8);
						}
						return 0;
					}

					uint64_t max_id = memory::read<uint64_t>(hash_struct + 0x5E);
					return (mask < max_id) ? mask : 0;
				}

				inline auto resolve_chain(game::remote_ptr<game::c_ped> ped, def::writer_cache& entry, uint64_t now_ms) -> bool
				{
					const uint64_t pedp = (uint64_t)ped;

					const uint64_t frag = memory::read<uint64_t>(pedp + 0x1430);
					if (!game::is_valid_ptr(frag)) return false;

					const uint64_t frag68 = memory::read<uint64_t>(frag + 0x68);
					if (!game::is_valid_ptr(frag68)) return false;

					const uint64_t skel = memory::read<uint64_t>(frag68 + 0x178);
					if (!game::is_valid_ptr(skel)) return false;

					if (entry.skel != skel)
					{
						entry.skel       = skel;
						entry.resolved   = false;
						entry.resolve_ms = 0;
					}

					if (!entry.resolved && (!entry.resolve_ms || now_ms - entry.resolve_ms >= 500))
					{
						entry.resolve_ms = now_ms;
						bool all_ok = true;
						entry.idx_min = 0xFFFFFFFF;
						entry.idx_max = 0;
						for (uint32_t b = 0; b < BONE_COUNT; b++)
						{
							entry.indices[b] = resolve_index(skel, bone_hash[b]);
							if (entry.indices[b] == 0)
							{
								all_ok = false;
								continue;
							}
							entry.idx_min = (std::min)(entry.idx_min, entry.indices[b]);
							entry.idx_max = (std::max)(entry.idx_max, entry.indices[b]);
						}
						if (all_ok)
							entry.resolved = true;
					}

					uint64_t ptrs[3] = {};
					if (import::call::nt_read_virtual_memory(memory::def::process_handle, (skel + 0x8), ptrs, sizeof(ptrs), nullptr) != 0)
						return false;

					entry.trans_ptr = ptrs[0];
					entry.bones_ptr = ptrs[2];
					return true;
				}

				inline auto interpolate_bones(const snapshot& s, game::vec3 out[BONE_COUNT]) -> void
				{
					if (!s.bones_valid)
					{
						for (int i = 0; i < BONE_COUNT; i++) out[i] = { 0, 0, 0 };
						return;
					}
					memcpy(out, s.bones_world, sizeof(s.bones_world));
				}

				inline auto compute_bones(const def::writer_cache& e, game::vec3 out[BONE_COUNT], game::vec3& origin) -> bool
				{
					if (!game::is_valid_ptr(e.trans_ptr) || !game::is_valid_ptr(e.bones_ptr)) return false;
					if (e.idx_max == 0 || e.idx_max > 200 || e.idx_min > e.idx_max) return false;

					game::matrix4x4 trans;
					if (import::call::nt_read_virtual_memory(memory::def::process_handle, e.trans_ptr, &trans, sizeof(trans), nullptr) != 0)
						return false;

					uint8_t buf[201 * 64];
					const size_t bytes = (size_t)(e.idx_max - e.idx_min + 1) * 64;

					if (import::call::nt_read_virtual_memory(memory::def::process_handle, (e.bones_ptr + (uint64_t)e.idx_min * 64), buf, bytes, nullptr) != 0)
						return false;

					for (int b = 0; b < BONE_COUNT; b++)
					{
						const uint32_t idx = e.indices[b];
						if (idx == 0)
						{
							out[b] = { 0, 0, 0 };
							continue;
						}

						const game::matrix4x4* bm = (const game::matrix4x4*)(buf + (size_t)(idx - e.idx_min) * 64);
						const float v5x = bm->_41, v5y = bm->_42, v5z = bm->_43;

						out[b].x = trans._11 * v5x + trans._41 + trans._21 * v5y + trans._31 * v5z;
						out[b].y = trans._12 * v5x + trans._42 + trans._22 * v5y + trans._32 * v5z;
						out[b].z = trans._13 * v5x + trans._43 + trans._23 * v5y + trans._33 * v5z;
					}

					origin = { trans._41, trans._42, trans._43 };
					return true;
				}

				inline auto weapon_name_for(uint64_t info) -> const std::string&
				{
					auto it = def::weapon_names.find(info);
					if (it != def::weapon_names.end())
						return it->second;

					if (def::weapon_names.size() > 512)
						def::weapon_names.clear();

					return def::weapon_names.emplace(info, ((game::remote_ptr<game::c_weapon_info>)info)->name()).first->second;
				}

				inline auto read_game_state(game::remote_ptr<game::c_ped> ped, def::writer_cache& entry, snapshot& s, uint64_t now_ms) -> void
				{
					namespace go = game::offsets;
					constexpr uint32_t FLAGS      = 0x1444;
					constexpr uint32_t FLAGS_END  = FLAGS + 14 * 4;

					ped_view v;
					v.base  = (uint64_t)ped;
					v.count = 0;

					const uint32_t nob_off = go::is_vis::netobj_ptr;
					constexpr uint32_t PHYS_FLAGS          = game::offsets::godmode::flags_off;
					constexpr uint32_t NOT_DAMAGED_BY_ANY  = 1u << 8;
					v.add(0x60, (std::max)(PHYS_FLAGS + 4, nob_off + 8));
					const uint32_t state_off = go::ped::state;
					v.add(state_off, state_off + 0x28);

					if (go::health && go::max_health)
						v.add((std::min)(go::health, go::max_health), (std::max)(go::health, go::max_health) + 4);

					uint32_t tail_hi = FLAGS_END;
					if (go::armor >= FLAGS && go::armor + 4 <= FLAGS + sizeof(ped_view::span::buf))
						tail_hi = (std::max)(tail_hi, go::armor + 4);
					if (go::health_threshold >= FLAGS && go::health_threshold + 4 <= FLAGS + sizeof(ped_view::span::buf))
						tail_hi = (std::max)(tail_hi, go::health_threshold + 4);
					v.add(FLAGS, tail_hi);

					const uint64_t pinfo = v.get<uint64_t>(state_off + 0x10);
					const uint64_t nob   = v.get<uint64_t>(nob_off);
					const uint32_t type  = v.get<uint32_t>(state_off);
					const bool     has_pinfo = game::is_valid_ptr(pinfo);

					if (nob != entry.nob)
					{
						entry.nob           = nob;
						entry.nob_is_player = game::is_valid_ptr(nob) && ((game::remote_ptr<game::c_net_object>)nob)->is_player();
					}

					bool is_npc;
					if (has_pinfo)                 is_npc = false;
					else if (entry.nob_is_player)  is_npc = false;
					else if (!type)                is_npc = false;
					else                           is_npc = ((type << 11) >> 25) != 2;

					const float health    = go::health           ? v.get<float>(go::health)           : 0.f;
					const float max_hp    = go::max_health       ? v.get<float>(go::max_health)       : 0.f;
					const float threshold = go::health_threshold ? v.get<float>(go::health_threshold) : 0.f;
					const float armor     = go::armor            ? v.get<float>(go::armor)            : 0.f;

					const bool is_dead = ((type >> 11) & 7) != 0;

					const auto flag = [&v](uint32_t idx) -> bool
					{
						return (v.get<uint32_t>(FLAGS + (idx >> 5) * 4u) & (1u << (idx & 31u))) != 0;
					};

					s.is_npc           = is_npc;
					s.is_dead          = is_dead;
					s.is_ragdoll       = ((type >> 4) & 0xF) >= 4;
					s.is_invincible    = (v.get<uint32_t>(PHYS_FLAGS) & NOT_DAMAGED_BY_ANY) != 0;
					s.health           = health;
					s.max_health       = max_hp;
					s.health_threshold = threshold;
					s.armor            = armor;
					s.forward_dir      = { v.get<float>(0x70), v.get<float>(0x74), v.get<float>(0x78) };
					s.has_anti_hs      = flag(2u);
					s.has_ghost        = flag(43u) || flag(266u) || flag(423u) || flag(424u);

					const uint64_t mgr = v.get<uint64_t>(state_off + 0x20);
					if (game::is_valid_ptr(mgr))
					{
						uint64_t w[3] = {};
						import::call::nt_read_virtual_memory(memory::def::process_handle, (mgr + 0x68), w, sizeof(w), nullptr);
						const uint64_t info = game::is_valid_ptr(w[0]) ? w[0] : 0;
						const uint64_t obj  = game::is_valid_ptr(w[2]) ? memory::read<uint64_t>(w[2] + 0x320) : 0;

						if (info != entry.w_info || obj != entry.w_obj || now_ms - entry.weapon_ms >= 1000)
						{
							entry.w_info      = info;
							entry.w_obj       = obj;
							entry.weapon_ms   = now_ms;
							entry.weapon_hash = 0;
							if (game::is_valid_ptr(obj))
								if (auto wi = ((game::remote_ptr<game::c_cweapon>)obj)->weapon_info())
									entry.weapon_hash = wi->weapon_hash();
							if (info) entry.weapon_name = weapon_name_for(info);
							else      entry.weapon_name.clear();
						}
					}
					else
					{
						entry.w_info = entry.w_obj = 0;
						entry.weapon_hash = 0;
						entry.weapon_name.clear();
					}
					s.weapon_hash = entry.weapon_hash;
					s.weapon_name = entry.weapon_name;

					if (!is_npc)
					{
						if (pinfo != entry.pinfo || now_ms - entry.netid_ms >= 1000)
						{
							entry.pinfo    = pinfo;
							entry.netid_ms = now_ms;
							entry.netid    = has_pinfo ? game::names::compute_net_id((game::remote_ptr<game::c_player_info>)pinfo) : 0;
						}

						s.player_name = game::names::get_player_name(ped);
						s.netid       = entry.netid;
					}
					else
					{
						s.player_name.clear();
						s.netid = 0;
					}

					s.cache_valid = true;
				}

				inline std::chrono::steady_clock::time_point last_tick_t {};
				inline std::chrono::steady_clock::time_point last_gs_t   {};
				inline uint32_t                              last_frame  = 0;

				inline auto tick() -> void
				{
					auto now_t = std::chrono::steady_clock::now();
					const bool first = last_tick_t.time_since_epoch().count() == 0;
					const auto dt_us = first ? INT64_MAX : (int64_t)std::chrono::duration_cast<std::chrono::microseconds>(now_t - last_tick_t).count();

					if (const uint64_t clock = game::offsets::funcs::game_time_addr)
					{
						const uint32_t frame = memory::read<uint32_t>(clock + 4);
						if (frame == last_frame && dt_us < 33000) return;
						last_frame = frame;
					}
					else if (dt_us < 4000)
					{
						return;
					}
					last_tick_t = now_t;

					bool slow = false;
					{
						auto gs_dt = std::chrono::duration_cast<std::chrono::milliseconds>(now_t - last_gs_t).count();
						if (last_gs_t.time_since_epoch().count() == 0 || gs_dt >= 16)
						{
							slow = true;
							last_gs_t = now_t;
						}
					}

					const bool need_bones =
						settings::esp::enabled()
						|| settings::silent::enabled()
						|| settings::aimbot::enabled()
						|| settings::trigger::enabled()
						|| settings::esp::spectators();

					if (!need_bones)
					{
						if (!def::cache.empty() || !def::active.empty() || !snapshots().empty())
						{
							int back = (def::front.load(std::memory_order_relaxed) + 1) % def::RING;
							def::buffer[back].clear();
							def::front.store(back, std::memory_order_release);
							def::generation.fetch_add(1, std::memory_order_release);
							def::cache.clear();
							def::active.clear();
						}
						return;
					}

					const uint64_t now_ms = (uint64_t)GetTickCount64();

					const bool need_visibility = settings::visibility::need_occlusion();

					if (slow)
					{
						auto        local = game::entities::local_player();
						const auto& peds  = game::entities::peds();

						game::vec3 local_pos {};
						if (local)
							local_pos = local->coordinates();

						const float max_d      = settings::esp::render_distance();
						const float max_d_sq   = max_d * max_d;
						const bool  have_local = local != nullptr;

						def::gen++;
						def::active.clear();
						for (auto ped : peds)
						{
							if (!ped || ped == local)
								continue;

							float dist_sq = 0.f;
							if (have_local)
							{
								const game::vec3 p = ped->coordinates();
								const float dx = p.x - local_pos.x, dy = p.y - local_pos.y, dz = p.z - local_pos.z;
								dist_sq = dx * dx + dy * dy + dz * dz;
								if (dist_sq > max_d_sq)
									continue;
							}
							def::active.push_back({ ped, dist_sq });
						}
					}

					int   back = (def::front.load(std::memory_order_relaxed) + 1) % def::RING;
					auto& out  = def::buffer[back];
					out.clear();
					out.reserve(def::active.size());

					constexpr uint8_t miss_threshold = 15;

					for (const auto& a : def::active)
					{
						game::remote_ptr<game::c_ped> ped   = a.ped;
						auto&        entry = def::cache[ped];
						entry.seen_gen = def::gen;

						bool ok = entry.skel != 0;
						if (slow)
						{
							entry.dist_sq = a.dist_sq;
							ok = resolve_chain(ped, entry, now_ms);
							if (!ok) entry.skel = 0;

							if (ok && now_ms - entry.invis_ms >= 100)
							{
								entry.invis_ms = now_ms;
								const bool inv_now = (a.dist_sq < 300.f * 300.f && game::is_valid_ptr(memory::read<uint64_t>((uint64_t)ped + game::offsets::ped::state + 0x10))) ? ped->is_invisible_cheat() : false;
								if (inv_now)
								{
									if (entry.invis_streak < 255)
										entry.invis_streak++;
								}
								else
								{
									entry.invis_streak = 0;
								}
							}
						}

						if (ok)
						{
							snapshot s{};
							s.ped             = ped;
							s.skel            = entry.skel;
							s.invisible_cheat = entry.invis_streak >= 2;
							for (int b = 0; b < BONE_COUNT; b++)
								s.indices[b] = entry.indices[b];

							game::vec3 origin {};
							s.bones_valid = compute_bones(entry, s.bones_world, origin);
							s.coordinates = s.bones_valid ? origin : (entry.have_last ? entry.last_snap.coordinates : game::vec3{});

							s.visible = need_visibility ? game::vis::stable(ped, 100) : true;

							if (slow)
							{
								read_game_state(ped, entry, s, now_ms);
							}
							else if (entry.have_last && entry.last_snap.cache_valid)
							{
								const snapshot& l = entry.last_snap;
								s.cache_valid      = true;
								s.is_npc           = l.is_npc;
								s.is_dead          = l.is_dead;
								s.is_ragdoll       = l.is_ragdoll;
								s.is_invincible    = l.is_invincible;
								s.health           = l.health;
								s.max_health       = l.max_health;
								s.health_threshold = l.health_threshold;
								s.armor            = l.armor;
								s.weapon_hash      = l.weapon_hash;
								s.weapon_name      = l.weapon_name;
								s.player_name      = l.player_name;
								s.netid            = l.netid;
								s.has_anti_hs      = l.has_anti_hs;
								s.has_ghost        = l.has_ghost;
								s.forward_dir      = l.forward_dir;
							}

							entry.have_last  = true;
							entry.last_snap  = s;
							entry.miss_count = 0;
							out.push_back(std::move(s));
						}
						else if (entry.have_last && entry.miss_count < miss_threshold)
						{
							entry.miss_count++;
							out.push_back(entry.last_snap);
						}
					}

					if (slow)
					{
						for (auto it = def::cache.begin(); it != def::cache.end(); )
						{
							if (it->second.seen_gen != def::gen)
								it = def::cache.erase(it);
							else
								++it;
						}
					}

					def::front.store(back, std::memory_order_release);
					def::generation.fetch_add(1, std::memory_order_release);
				}

				auto update() -> void
				{
					while (true)
					{
						tick();
						std::this_thread::sleep_for(std::chrono::milliseconds(16));
					}
				}
			}
		}
	}
}
