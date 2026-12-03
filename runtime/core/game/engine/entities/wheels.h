#pragma once

namespace features
{
	namespace visuals
	{
		namespace wheels
		{
			enum wheel_slot : uint32_t
			{
				WHEEL_LF,
				WHEEL_RF,
				WHEEL_LR,
				WHEEL_RR,
				WHEEL_F,
				WHEEL_R,
				WHEEL_LM1,
				WHEEL_RM1,
				WHEEL_LM2,
				WHEEL_RM2,
				WHEEL_LM3,
				WHEEL_RM3,
				GEAR_F,
				GEAR_RL,
				GEAR_RR,
				GEAR_LM1,
				GEAR_RM1,
				WHEEL_COUNT
			};

			inline constexpr unsigned at_hash_str(const char* s)
			{
				unsigned h = 0, g;
				while (*s)
				{
					char c = *s++;
					if (c >= 'a' && c <= 'z')
						c -= 0x20;

					h = (h << 4) + c;
					if (((g = h & 0xf0000000)) != 0)
					{
						h = h ^ (g >> 24);
						h = h ^ g;
					}
				}
				return h;
			}

			inline constexpr unsigned short at_hash16(const char* s)
			{
				unsigned hash = at_hash_str(s);
				unsigned prime = 65167;
				return (unsigned short)((hash % prime) + (0xffff - prime));
			}

			inline constexpr uint16_t wheel_hash[WHEEL_COUNT] = {
				at_hash16("wheel_lf"),
				at_hash16("wheel_rf"),
				at_hash16("wheel_lr"),
				at_hash16("wheel_rr"),
				at_hash16("wheel_f"),
				at_hash16("wheel_r"),
				at_hash16("wheel_lm1"),
				at_hash16("wheel_rm1"),
				at_hash16("wheel_lm2"),
				at_hash16("wheel_rm2"),
				at_hash16("wheel_lm3"),
				at_hash16("wheel_rm3"),
				at_hash16("gear_f"),
				at_hash16("gear_rl"),
				at_hash16("gear_rr"),
				at_hash16("gear_lm1"),
				at_hash16("gear_rm1"),
			};

			struct connection { wheel_slot a, b; };

			inline constexpr connection connections[] = {
				{ WHEEL_LF,  WHEEL_RF  },
				{ WHEEL_LR,  WHEEL_RR  },
				{ WHEEL_LF,  WHEEL_LR  },
				{ WHEEL_RF,  WHEEL_RR  },
				{ WHEEL_F,   WHEEL_R   },
				{ WHEEL_LM1, WHEEL_RM1 },
				{ WHEEL_LM2, WHEEL_RM2 },
				{ WHEEL_LM3, WHEEL_RM3 },
				{ WHEEL_LM1, WHEEL_LM2 },
				{ WHEEL_RM1, WHEEL_RM2 },
				{ WHEEL_LM2, WHEEL_LM3 },
				{ WHEEL_RM2, WHEEL_RM3 },
				{ GEAR_F,    GEAR_RL   },
				{ GEAR_F,    GEAR_RR   },
				{ GEAR_RL,   GEAR_RR   },
				{ GEAR_LM1,  GEAR_RM1  },
			};
			inline constexpr int connection_count = sizeof(connections) / sizeof(connections[0]);

			constexpr float    DEFAULT_WHEEL_RADIUS = 0.34f;
			constexpr float    TIRE_HEALTH_RANGE    = 80.f;
			constexpr uint32_t MAX_BONE_INDEX       = 1023;
			constexpr uint32_t BLOCK_READ_BONES     = 128;
			constexpr uint64_t WHEEL_RESOLVE_MS     = 2000;

			struct snapshot
			{
				game::remote_ptr<game::c_vehicle> vehicle;
				uint64_t         skel;
				uint32_t         indices[WHEEL_COUNT];

				game::vec3       wheels_world[WHEEL_COUNT];
				game::vec3       wheels_fwd[WHEEL_COUNT];
				game::vec3       wheels_up[WHEEL_COUNT];
				float            wheel_radius[WHEEL_COUNT];
				bool             wheels_present[WHEEL_COUNT];
				float            tire_health[WHEEL_COUNT];

				game::vec3       obb_corners[8];
				bool             has_obb;

				game::vec3       center;
				float            distance;

				bool             has_occupant;
				bool             has_driver;
				bool             driver_is_npc;
				bool             is_local;
				uint32_t         lock_state;
				char             plate[12];

				float            health;
				float            health_max;
				float            health_frac;
				float            engine_health_frac;
				float            speed_kmh;

				char             name[16];
			};

			namespace def
			{
				constexpr int RING = 8;

				inline std::vector<snapshot> buffer[RING];
				inline std::atomic<int>      front { 0 };

				struct writer_cache
				{
					uint64_t   skel { 0 };
					uint32_t   indices[WHEEL_COUNT] { 0 };
					bool       resolved { false };

					uint64_t   wheels_arr { 0 };
					uint32_t   wheels_n { 0 };
					uint64_t   wheels_ms { 0 };
					uint64_t   wheel_ptr[WHEEL_COUNT] { 0 };
					float      wheel_radius[WHEEL_COUNT] { 0 };

					uint64_t   driver { 0 };
					bool       driver_is_npc { false };

					uint64_t   mi_ptr { 0 };
					bool       mi_valid { false };
					game::vec3 mi_bbox_min {};
					game::vec3 mi_bbox_max {};
					float      mi_health_max { 1000.f };
					char       mi_name[16] { 0 };
				};
				inline std::unordered_map<game::remote_ptr<game::c_vehicle>, writer_cache> cache;
			}

			inline auto snapshots() -> const std::vector<snapshot>&
			{
				return def::buffer[def::front.load(std::memory_order_acquire)];
			}

			namespace impl
			{
				inline auto valid_ptr(uint64_t p) -> bool
				{
					return p > 0x10000ull && p < 0x7FFFFFFFFFFFull;
				}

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
						for (int step = 0; step < 8; step++)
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

				inline auto rotate(const game::matrix4x4& m, float x, float y, float z) -> game::vec3
				{
					return {
						m._11 * x + m._21 * y + m._31 * z,
						m._12 * x + m._22 * y + m._32 * z,
						m._13 * x + m._23 * y + m._33 * z
					};
				}

				inline auto normalize(game::vec3& v) -> bool
				{
					const float len = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
					if (!(len > 0.05f) || len > 20.f) return false;
					v.x /= len; v.y /= len; v.z /= len;
					return true;
				}

				inline auto compute_wheels_world(uint64_t skel, const uint32_t indices[WHEEL_COUNT], game::vec3 out[WHEEL_COUNT], bool present[WHEEL_COUNT],
					game::vec3* out_fwd = nullptr, game::vec3* out_up = nullptr) -> bool
				{
					for (int w = 0; w < WHEEL_COUNT; w++)
					{
						present[w] = false;
						out[w]     = { 0, 0, 0 };
					}

					struct skel_ptrs_t { uint64_t parent; uint64_t locals; uint64_t objects; };
					const auto ptrs = memory::read<skel_ptrs_t>(skel + 0x8);
					if (!valid_ptr(ptrs.parent) || !valid_ptr(ptrs.objects)) return false;

					uint32_t lo = MAX_BONE_INDEX + 1, hi = 0;
					for (int w = 0; w < WHEEL_COUNT; w++)
					{
						const uint32_t idx = indices[w];
						if (idx == 0 || idx > MAX_BONE_INDEX) continue;
						if (idx < lo) lo = idx;
						if (idx > hi) hi = idx;
					}
					if (hi == 0) return false;

					const game::matrix4x4 trans = memory::read<game::matrix4x4>(ptrs.parent);

					const uint32_t span  = hi - lo + 1;
					const bool     block = span <= BLOCK_READ_BONES;

					static std::vector<uint8_t> buf;
					if (block)
					{
						buf.resize((size_t)span * 64);
						if (import::call::nt_read_virtual_memory(memory::def::process_handle, (ptrs.objects + (uint64_t)lo * 64), buf.data(), buf.size(), nullptr) != 0)
							return false;
					}

					game::vec3 veh_fwd = rotate(trans, 0.f, 1.f, 0.f);
					game::vec3 veh_up  = rotate(trans, 0.f, 0.f, 1.f);
					if (!normalize(veh_fwd)) veh_fwd = { 0.f, 1.f, 0.f };
					if (!normalize(veh_up))  veh_up  = { 0.f, 0.f, 1.f };

					bool any = false;
					for (int w = 0; w < WHEEL_COUNT; w++)
					{
						const uint32_t idx = indices[w];
						if (idx == 0 || idx > MAX_BONE_INDEX) continue;

						game::matrix4x4 bone;
						if (block)
							memcpy(&bone, buf.data() + (size_t)(idx - lo) * 64, sizeof(bone));
						else
							bone = memory::read<game::matrix4x4>(ptrs.objects + (uint64_t)idx * 64);

						const game::vec3 rel = rotate(trans, bone._41, bone._42, bone._43);
						out[w]     = { rel.x + trans._41, rel.y + trans._42, rel.z + trans._43 };
						present[w] = true;
						any        = true;

						if (out_fwd && out_up)
						{
							game::vec3 f = rotate(trans, bone._21, bone._22, bone._23);
							game::vec3 u = rotate(trans, bone._31, bone._32, bone._33);
							if (!normalize(f) || !normalize(u))
							{
								f = veh_fwd;
								u = veh_up;
							}
							out_fwd[w] = f;
							out_up[w]  = u;
						}
					}

					return any;
				}

				inline auto slot_for(uint16_t hierarchy_id, bool is_bike) -> int
				{
					switch (hierarchy_id)
					{
						case 11: return is_bike ? WHEEL_F : WHEEL_LF;
						case 12: return WHEEL_RF;
						case 13: return is_bike ? WHEEL_R : WHEEL_LR;
						case 14: return WHEEL_RR;
						case 15: return WHEEL_LM1;
						case 16: return WHEEL_RM1;
						case 17: return WHEEL_LM2;
						case 18: return WHEEL_RM2;
						case 19: return WHEEL_LM3;
						case 20: return WHEEL_RM3;
						default: return -1;
					}
				}

				inline auto resolve_wheels(def::writer_cache& entry, uint64_t warr, uint32_t wn, uint64_t now) -> void
				{
					entry.wheels_arr = warr;
					entry.wheels_n   = wn;
					entry.wheels_ms  = now;
					for (int w = 0; w < WHEEL_COUNT; w++)
					{
						entry.wheel_ptr[w]    = 0;
						entry.wheel_radius[w] = 0.f;
					}

					uint64_t wptrs[12] = {};
					if (import::call::nt_read_virtual_memory(memory::def::process_handle, warr, wptrs, (size_t)wn * 8, nullptr) != 0)
						return;

					const bool     is_bike  = (wn == 2);
					const uint32_t hier_off = game::offsets::wheel::hierarchy_id;

					for (uint32_t i = 0; i < wn; i++)
					{
						if (!valid_ptr(wptrs[i])) continue;

						struct wheel_head_t { uint16_t hierarchy_id; uint16_t pad; uint32_t frag; float radius; float rim_radius; };
						const auto head = memory::read<wheel_head_t>(wptrs[i] + hier_off);

						const int slot = slot_for(head.hierarchy_id, is_bike);
						if (slot < 0) continue;

						entry.wheel_ptr[slot]    = wptrs[i];
						entry.wheel_radius[slot] = (head.radius > 0.05f && head.radius < 3.f) ? head.radius : 0.f;
					}
				}

				inline auto build_snapshot(game::remote_ptr<game::c_vehicle> veh, const game::vec3& local_pos, snapshot& out) -> bool
				{
					uint64_t vehp = (uint64_t)veh;

					uint8_t vbuf[0x1500] = {};
					size_t need = (size_t)game::offsets::veh::seats_array + 17 * 8;
					if (need < (size_t)game::offsets::veh::engine_health + 8) need = (size_t)game::offsets::veh::engine_health + 8;
					if (need < (size_t)game::offsets::veh::lock_state + 8)    need = (size_t)game::offsets::veh::lock_state + 8;
					if (need < 0x1400) need = 0x1400;
					if (need > sizeof(vbuf)) need = sizeof(vbuf);

					if (import::call::nt_read_virtual_memory(memory::def::process_handle, vehp, vbuf, need, nullptr) != 0)
						return false;

					const uint8_t* vb = vbuf;

					auto vread_u64 = [&](size_t off) -> uint64_t { return *(uint64_t*)(vb + off); };
					auto vread_u32 = [&](size_t off) -> uint32_t { return *(uint32_t*)(vb + off); };
					auto vread_u8  = [&](size_t off) -> uint8_t  { return *(uint8_t*)(vb + off); };
					auto vread_f32 = [&](size_t off) -> float    { return *(float*)(vb + off); };

					uint64_t frag = vread_u64(0x30);
					if (!frag) return false;

					uint64_t frag68 = memory::read<uint64_t>(frag + 0x68);
					if (!frag68) return false;

					uint64_t skel = memory::read<uint64_t>(frag68 + 0x178);
					if (!skel) return false;

					auto& entry = def::cache[veh];
					if (entry.skel != skel)
					{
						entry.skel = skel;
						entry.resolved = false;
					}
					if (!entry.resolved)
					{
						bool any_ok = false;
						for (uint32_t w = 0; w < WHEEL_COUNT; w++)
						{
							entry.indices[w] = resolve_index(skel, wheel_hash[w]);
							if (entry.indices[w] != 0)
								any_ok = true;
						}
						if (any_ok)
							entry.resolved = true;
					}

					out.vehicle = veh;
					out.skel    = skel;
					for (int w = 0; w < WHEEL_COUNT; w++)
						out.indices[w] = entry.indices[w];

					game::vec3 pos = *(game::vec3*)(vb + 0x90);
					out.center = pos;

					float dx = pos.x - local_pos.x;
					float dy = pos.y - local_pos.y;
					float dz = pos.z - local_pos.z;
					out.distance = sqrtf(dx * dx + dy * dy + dz * dz);

					const bool want_wheels = settings::vehicle_esp::wheels();
					const bool want_skel   = settings::vehicle_esp::skeleton();
					const bool want_plate  = settings::vehicle_esp::plate();
					const bool want_speed  = settings::vehicle_esp::speed();

					out.speed_kmh = 0.f;
					if (want_speed)
					{
						const auto  vel = features::legit::prediction::vehicle_velocity(veh);
						const float kmh = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z) * 3.6f;
						out.speed_kmh = kmh < 0.5f ? 0.f : kmh;
					}

					for (int w = 0; w < WHEEL_COUNT; w++)
					{
						out.wheels_present[w] = false;
						out.tire_health[w]    = -1.f;
						out.wheel_radius[w]   = DEFAULT_WHEEL_RADIUS;
					}

					if (want_wheels || want_skel)
						compute_wheels_world(skel, out.indices, out.wheels_world, out.wheels_present, out.wheels_fwd, out.wheels_up);

					const uint64_t warr = vread_u64(game::offsets::veh::wheels_array);
					const uint32_t wn   = vread_u32(game::offsets::veh::wheels_count);
					if (want_wheels && valid_ptr(warr) && wn > 0 && wn <= 12)
					{
						const uint64_t now = (uint64_t)GetTickCount64();
						if (entry.wheels_arr != warr || entry.wheels_n != wn || now - entry.wheels_ms >= WHEEL_RESOLVE_MS)
							resolve_wheels(entry, warr, wn, now);

						const bool     near_enough = out.distance <= TIRE_HEALTH_RANGE;
						const uint32_t tire_off    = game::offsets::wheel::tire_health;

						for (int w = 0; w < WHEEL_COUNT; w++)
						{
							if (entry.wheel_radius[w] > 0.f) out.wheel_radius[w] = entry.wheel_radius[w];
							if (!near_enough || !entry.wheel_ptr[w] || !out.wheels_present[w]) continue;

							float frac = memory::read<float>(entry.wheel_ptr[w] + tire_off) / 1000.f;
							if (!(frac >= 0.f)) frac = 0.f;
							if (frac > 1.f) frac = 1.f;
							out.tire_health[w] = frac;
						}
					}

					out.has_obb = false;
					out.name[0] = 0;
					out.health_max = 1000.f;

					uint64_t mi = vread_u64(0x20);
					if (mi && mi < 0xCCCCCCCCCCCCull)
					{
						if (entry.mi_ptr != mi || !entry.mi_valid)
						{
							uint8_t mbuf[0x500] = {};
							size_t mi_need = (size_t)game::offsets::mi::health_max + 8;
							if (mi_need < (size_t)game::offsets::mi::make_name + 16) mi_need = (size_t)game::offsets::mi::make_name + 16;
							if (mi_need < 0x4A0) mi_need = 0x4A0;
							if (mi_need > sizeof(mbuf)) mi_need = sizeof(mbuf);

							if (import::call::nt_read_virtual_memory(memory::def::process_handle, mi, mbuf, mi_need, nullptr) == 0)
							{
								const uint8_t* mb = mbuf;

								uint8_t arch_byte = *(uint8_t*)(mb + game::offsets::mi::archetype_byte);
								if ((arch_byte & 0x1F) == 5)
								{
									entry.mi_ptr      = mi;
									entry.mi_valid    = true;
									entry.mi_bbox_min = *(game::vec3*)(mb + 0x30);
									entry.mi_bbox_max = *(game::vec3*)(mb + 0x40);

									float hmax = *(float*)(mb + game::offsets::mi::health_max);
									entry.mi_health_max = (hmax > 1.f && hmax < 1.0e7f) ? hmax : 1000.f;

									const char* nm = (const char*)(mb + game::offsets::mi::game_name);
									size_t i = 0;
									for (; i < 15; i++)
									{
										char c = nm[i];
										if (c == 0) break;
										if (c < 0x20 || c > 0x7E) break;
										entry.mi_name[i] = c;
									}
									entry.mi_name[i] = 0;
								}
							}
						}

						if (entry.mi_valid)
						{
							out.health_max = entry.mi_health_max;
							for (int i = 0; i < 16; i++) out.name[i] = entry.mi_name[i];

							game::vec3 mn = entry.mi_bbox_min;
							game::vec3 mx = entry.mi_bbox_max;

							if (mx.z > 2.0f)  mx.z = 2.0f;
							if (mn.z < -1.2f) mn.z = -1.2f;
							mn.x *= 0.92f; mx.x *= 0.92f;
							mn.y *= 0.96f; mx.y *= 0.96f;
							mn.z *= 0.95f; mx.z *= 0.90f;

							float bx = mx.x - mn.x, by = mx.y - mn.y, bz = mx.z - mn.z;
							if (bx >= 0.05f && by >= 0.05f && bz >= 0.05f && bx <= 60.f && by <= 60.f && bz <= 60.f)
							{
								game::matrix4x4 m = *(game::matrix4x4*)(vb + 0x60);
								if (!(m._41 == 0.f && m._42 == 0.f && m._43 == 0.f))
								{
									int idx = 0;
									for (int xi = 0; xi < 2; xi++)
									for (int yi = 0; yi < 2; yi++)
									for (int zi = 0; zi < 2; zi++)
									{
										const game::vec3 r = rotate(m, xi ? mx.x : mn.x, yi ? mx.y : mn.y, zi ? mx.z : mn.z);
										out.obb_corners[idx++] = { r.x + m._41, r.y + m._42, r.z + m._43 };
									}
									out.has_obb = true;
								}
							}
						}
					}

					out.health = vread_f32(game::offsets::health ? game::offsets::health : 0x280);
					float frac = out.health_max > 0.f ? (out.health / out.health_max) : 0.f;
					if (frac < 0.f) frac = 0.f;
					if (frac > 1.f) frac = 1.f;
					out.health_frac = frac;

					float eng = vread_f32(game::offsets::veh::engine_health);
					float efrac = eng / 1000.f;
					if (efrac < 0.f) efrac = 0.f;
					if (efrac > 1.f) efrac = 1.f;
					out.engine_health_frac = efrac;

					const uint8_t no   = vread_u8(game::offsets::veh::seats_count);
					const uint8_t didx = vread_u8(game::offsets::veh::seats_driver);
					const uint8_t scan = (no > 0 && no <= 16) ? no : 16;

					const size_t seats = (size_t)game::offsets::veh::seats_array;
					const auto seat_ped = [&](uint8_t idx) -> uint64_t
					{
						if (idx >= 16) return 0;
						const uint64_t p = vread_u64(seats + (size_t)idx * 8);
						return valid_ptr(p) ? p : 0;
					};

					const uint64_t driver = seat_ped(didx < scan ? didx : 0);

					out.has_driver   = driver != 0;
					out.has_occupant = out.has_driver;
					for (uint8_t i = 0; i < scan && !out.has_occupant; i++)
						out.has_occupant = seat_ped(i) != 0;

					if (entry.driver != driver)
					{
						entry.driver        = driver;
						entry.driver_is_npc = driver ? ((game::remote_ptr<game::c_ped>)driver)->is_npc_by_type() : false;
					}
					out.driver_is_npc = entry.driver_is_npc;

					out.lock_state = vread_u32(game::offsets::veh::lock_state);

					out.plate[0] = 0;
					uint64_t draw_handler = vread_u64(0x48);
					if (want_plate && draw_handler && draw_handler < 0xCCCCCCCCCCCCull)
					{
						uint64_t shader_effect = memory::read<uint64_t>(draw_handler + 0x20);
						if (shader_effect && shader_effect < 0xCCCCCCCCCCCCull)
						{
							uint8_t raw[8] = {};
							if (import::call::nt_read_virtual_memory(memory::def::process_handle, (shader_effect + 0x150), raw, 8, nullptr) == 0)
							{
								int n = 0;
								for (int i = 0; i < 8; i++)
								{
									uint8_t b = raw[i];
									if (b == 0) break;
									if (b >= 36)       out.plate[n++] = ' ';
									else if (b >= 10)  out.plate[n++] = (char)('A' + (b - 10));
									else               out.plate[n++] = (char)('0' + b);
								}
								while (n > 0 && out.plate[n - 1] == ' ') n--;
								out.plate[n] = 0;
							}
						}
					}

					return true;
				}

				inline std::atomic<uint64_t> last_tick_ms { 0 };

				inline auto tick() -> void
				{
					bool esp_on = settings::vehicle_esp::enabled();
					uint32_t interval = esp_on ? 33u : 500u;
					uint64_t now = (uint64_t)GetTickCount64();
					if (now - last_tick_ms.load(std::memory_order_relaxed) < interval) return;
					last_tick_ms.store(now, std::memory_order_relaxed);

					if (!esp_on && !overlay::utils::menu_opened && !settings::silent::target_wheels())
					{
						if (!snapshots().empty())
						{
							int back = (def::front.load(std::memory_order_relaxed) + 1) % def::RING;
							def::buffer[back].clear();
							def::front.store(back, std::memory_order_release);
						}
						return;
					}

					auto        local    = game::entities::local_player();
					const auto& vehicles = game::entities::vehicles();

					game::vec3       local_pos {};
					game::remote_ptr<game::c_vehicle> local_veh = nullptr;
					if (local)
					{
						local_pos = local->coordinates();
						if (local->get_ped_config_flag(62u))
							local_veh = local->my_vehicle();
					}

					float max_d    = settings::vehicle_esp::render_distance();
					float max_d_sq = max_d * max_d;
					bool  have_local = local != nullptr;

					int   back = (def::front.load(std::memory_order_relaxed) + 1) % def::RING;
					auto& out  = def::buffer[back];
					out.clear();
					out.reserve(vehicles.size());

					std::unordered_set<game::remote_ptr<game::c_vehicle>> seen;
					seen.reserve(vehicles.size());

					for (auto veh : vehicles)
					{
						if (!veh)
							continue;

						if (have_local)
						{
							game::vec3 p = veh->coordinates();
							float dx = p.x - local_pos.x, dy = p.y - local_pos.y, dz = p.z - local_pos.z;
							if (dx * dx + dy * dy + dz * dz > max_d_sq)
								continue;
						}

						seen.insert(veh);

						snapshot s {};
						if (build_snapshot(veh, local_pos, s))
						{
							s.is_local = (veh == local_veh);
							out.push_back(s);
						}
					}

					if (def::cache.size() > 256)
					{
						for (auto it = def::cache.begin(); it != def::cache.end(); )
						{
							if (seen.find(it->first) == seen.end())
								it = def::cache.erase(it);
							else
								++it;
						}
					}

					def::front.store(back, std::memory_order_release);
				}

				auto update() -> void
				{
					while (true)
					{
						tick();
						std::this_thread::sleep_for(std::chrono::milliseconds(settings::vehicle_esp::enabled() ? 33 : 200));
					}
				}
			}
		}
	}
}
