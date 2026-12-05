#pragma once

#include "../runtime_slots.h"

namespace engine
{
	namespace def
	{
		int gta_build;
	}

	namespace impl
	{
		inline auto build_from_module_name() -> int
		{
			const std::wstring module = memory::get_module_name();
			if (module.empty())
				return 0;

			// FiveM_b3258_GTAProcess.exe -> 3258. Require a _b/b- marker and
			// at least three digits so random letters in a path cannot match.
			for (size_t i = 1; i + 3 < module.size(); ++i)
			{
				if (module[i] != L'b' && module[i] != L'B')
					continue;
				if (module[i - 1] != L'_' && module[i - 1] != L'-')
					continue;

				int value = 0;
				size_t digits = 0;
				size_t j = i + 1;
				while (j < module.size() && module[j] >= L'0' && module[j] <= L'9' && digits < 6)
				{
					value = value * 10 + (int)(module[j] - L'0');
					++j;
					++digits;
				}

				if (digits >= 3 && value > 0)
					return value;
			}
			return 0;
		}

		auto get_gta_build() -> int
		{
			uint64_t addr = memory::impl::pattern_scan(xor_a("4C 8D 3D ? ? ? ? 80 38"), 0);
			if (addr)
			{
				std::string s = memory::read_string(memory::resolve_rip(addr, 7, 3), 64);
				if (!s.empty())
				{
					// strtol never throws; stoi on a changed signature could.
					char* end = nullptr;
					const long build = strtol(s.c_str(), &end, 10);
					if (end != s.c_str() && build > 0 && build < 100000)
						return (int)build;
					DEV_LOG("get_gta_build: non-numeric build string '%s'", s.c_str());
				}
			}
			else
			{
				DEV_LOG("get_gta_build: primary pattern missed");
			}

			const int fallback = build_from_module_name();
			if (fallback)
			{
				DEV_LOG("get_gta_build: module-name fallback b%d", fallback);
				return fallback;
			}

			DEV_LOG("get_gta_build: no build resolved");
			return 0;
		}

		auto fetch_offsets() -> void
		{
			memory::impl::image_scope image;

			const auto last_in = [](uint64_t base, size_t size, const char* sig) -> uint64_t
			{
				uint64_t last = 0;
				memory::impl::pattern_scan_find(base, size, sig, [&last](uint64_t a) { last = a; return false; });
				return last;
			};

#ifdef CLIENT_DEV_LOCAL
			// Local dev only: scan the four root pointers directly. Release
			// builds take them exclusively from the server-signed init_blob
			// through ytxw_slot(), so a stale or tampered local scan can never
			// revive ESP/Aimbot.
			game::offsets::world            = game::c_world::find();
			game::offsets::replay_interface = game::c_replay_interface::find();
			game::offsets::viewport         = game::c_view_port::find();
			game::offsets::camera           = game::c_camera::find();
#endif

			// The entry-base helper is a tail-call (E9) on older builds and a
			// normal call (E8) on b3889+. Both resolve to the same array base;
			// pixel_count() adds the 0x78 field offset itself.
			if (uint64_t occluded_queries = memory::impl::pattern_scan(xor_a("8D 41 FF 48 63 C8 48 8D 05 ? ? ? ? 48 C1 E1 07 48 03 C8 E9"), 0))
			{
				game::offsets::occluded_queries_array = memory::resolve_rip(occluded_queries + 6);
			}
			else if (uint64_t occluded_queries = memory::impl::pattern_scan(xor_a("8D 41 FF 48 63 C8 48 8D 05 ? ? ? ? 48 C1 E1 07 48 03 C8 E8"), 0))
			{
				game::offsets::occluded_queries_array = memory::resolve_rip(occluded_queries + 6);
			}
			else if (uint64_t occluded_queries = memory::impl::pattern_scan(xor_a("48 8D 05 ? ? ? ? 48 C1 E1 ? 48 03 C8 0F 29 4C 24"), 0))
			{
				game::offsets::occluded_queries_array = memory::resolve_rip(occluded_queries);
			}
			else
			{
				DEV_LOG("fetch_offsets: occluded queries pattern missed");
			}

			const auto set_query_branch = [](uint64_t occ_check, uint8_t branch_len)
			{
				uint32_t off = memory::read<uint32_t>(occ_check + 2);
				if (off > 0 && off < 0x2000)
					game::offsets::is_vis::ped_flags_off = off;

				game::offsets::is_vis::query_branch     = occ_check + 11;
				game::offsets::is_vis::query_branch_len = branch_len;
			};

			// Older builds use a short JE; b3889 emits a near JE and adds a
			// few bytes before the query-id load. Match both shapes.
			if (uint64_t occ_check = memory::impl::pattern_scan(xor_a("8B 87 ? ? ? ? C1 E8 1D A8 01 ? ? 44 0F B6 76"), 0))
			{
				set_query_branch(occ_check, 2);
			}
			else if (uint64_t occ_check = memory::impl::pattern_scan(xor_a("8B 87 C0 00 00 00 C1 E8 1D A8 01 0F 84 ? ? ? ? 44 0F B6 76 2B"), 0))
			{
				set_query_branch(occ_check, 6);
			}
			else
			{
				DEV_LOG("fetch_offsets: occlusion branch pattern missed");
			}

			auto resolve_occluded_from_call = [](uint64_t call_site) -> uint64_t
			{
				if (!call_site) return 0;
				uint8_t op = 0;
				if (!ytxw::wow64::read(memory::def::process_handle, call_site, &op, 1, nullptr) || op != 0xE8)
					return 0;

				const uint64_t mod_lo = memory::def::module_base;
				const uint64_t mod_hi = mod_lo + memory::def::module_size;
				uint64_t fn = memory::resolve_rip(call_site, 5, 1);

				for (int hop = 0; hop < 3 && fn >= mod_lo && fn + 16 < mod_hi; ++hop)
				{
					uint8_t code[128] = {};
					if (!ytxw::wow64::read(memory::def::process_handle, fn, code, sizeof(code), nullptr))
						break;

					// Follow leading tail-jump thunk.
					if (code[0] == 0xE9)
					{
						fn = memory::resolve_rip(fn, 5, 1);
						continue;
					}

					uint64_t first_candidate = 0;
					for (size_t i = 0; i + 7 <= sizeof(code); ++i)
					{
						// Stop at function boundary padding after a return/jump.
						if (i > 4 && code[i] == 0xCC && code[i + 1] == 0xCC)
							break;

						const bool is_lea = (code[i] == 0x48 || code[i] == 0x4C)
							&& code[i + 1] == 0x8D
							&& (code[i + 2] & 0xC7) == 0x05;
						if (!is_lea) continue;

						const uint64_t cand = memory::resolve_rip(fn + i, 7, 3);
						if (cand <= mod_lo || cand >= mod_hi) continue;
						if (!first_candidate) first_candidate = cand;

						// Prefer a RIP-relative LEA adjacent to `shl r64, 7` (* 0x80 stride).
						const size_t win_lo = (i > 24) ? (i - 24) : 0;
						const size_t win_hi = (i + 32 < sizeof(code)) ? (i + 32) : sizeof(code);
						for (size_t j = win_lo; j + 4 <= win_hi; ++j)
						{
							if ((code[j] == 0x48 || code[j] == 0x49)
								&& code[j + 1] == 0xC1
								&& (code[j + 2] & 0xF8) == 0xE0
								&& code[j + 3] == 0x07)
							{
								return cand;
							}
						}
					}
					if (first_candidate) return first_candidate;

					// Follow one internal call/tail-jump if the helper delegates.
					uint64_t next_fn = 0;
					for (size_t i = 0; i + 5 <= sizeof(code); ++i)
					{
						if (code[i] == 0xC3) break;
						if (code[i] == 0xE8 || code[i] == 0xE9)
						{
							const uint64_t tgt = memory::resolve_rip(fn + i, 5, 1);
							if (tgt > mod_lo && tgt + 16 < mod_hi)
							{
								next_fn = tgt;
								break;
							}
						}
					}
					if (!next_fn) break;
					fn = next_fn;
				}
				return 0;
			};

			if (uint64_t a = memory::impl::pattern_scan(xor_a("33 FF 48 8B D9 48 85 D2 74 0D 0F B6 4A 2B 85 C9 74 05 E8 ? ? ? ? 8A 8B ? ? 00 00 48 8B 5C 24 30 38 0D ? ? ? ? 0F 45 C7"), 0))
			{
				constexpr uint64_t BODY = 0x11;
				game::offsets::is_vis::pixel_count_fn = a - BODY;

				const uint32_t off = memory::read<uint32_t>(a + 25);
				if (off > 0 && off < 0x400)
				{
					game::offsets::is_vis::frame_visible_off = off;
					game::offsets::is_vis::frame_count_addr  = memory::resolve_rip(a + 34, 6, 2);
				}

				if (!game::offsets::occluded_queries_array)
				{
					// This call lands on the dword getter, whose LEA points at
					// the pixel-count field (entry base + 0x78).
					const uint64_t field = resolve_occluded_from_call(a + 18);
					if (field > 0x78)
						game::offsets::occluded_queries_array = field - 0x78;
				}
			}

			if (uint64_t a = memory::impl::pattern_scan(xor_a("74 27 0F B6 48 2B 85 C9 74 1F E8 ? ? ? ? 83 F8 FF 74 15 80 A3 ? ? 00 00 FE 83 F8 64"), 0))
			{
				constexpr uint64_t BODY = 0x10;
				game::offsets::is_vis::is_visible_fn = a - BODY;

				if (!game::offsets::occluded_queries_array)
				{
					const uint64_t field = resolve_occluded_from_call(a + 10);
					if (field > 0x78)
						game::offsets::occluded_queries_array = field - 0x78;
				}
			}

			{
				uint32_t health = 0, threshold = 0;
				bool     linked = false;

				if (uint64_t a = memory::impl::pattern_scan(xor_a("F3 0F 10 83 ? ? 00 00 0F 2F 83 ? ? 00 00 0F 87"), 0))
				{
					threshold = memory::read<uint32_t>(a + 4);
					health    = memory::read<uint32_t>(a + 11);
				}
				else
				{
					uint32_t t[3] = {};
					int      n    = 0;
					for (size_t i = 0; i < 3; ++i)
					{
						const uint64_t l = memory::impl::pattern_scan(xor_a("48 8D B9 ? ? 00 00 33 F6 48 8B E9 48 8B 5F 10 40 8A C6 EB ? F3 0F 10 03 0F 2E 07 74 ? 84 C0 75 ? F3 48 0F 2C 0F F3 48 0F 2C D0 E8 ? ? ? ? B0 01 8B 0F 89 0B 48 8B 5B 10 48 3B DF 75 ? F3 0F 10 07 48 8B 5C 24 ? 48 8B 74 24 ? 0F 2F 85 ? ? 00 00"), i);
						if (!l) break;
						health = memory::read<uint32_t>(l + 3);
						t[n++] = memory::read<uint32_t>(l + 0x51);
					}
					if (n == 3)
					{
						std::sort(t, t + 3);
						threshold = t[1];
						linked    = true;
					}
				}

				if (health >= 0x200 && health < 0x400)
				{
					game::offsets::health     = health;
					game::offsets::max_health = health + 0x4;

					for (size_t i = 0; i < 4; ++i)
					{
						const uint64_t m = memory::impl::pattern_scan(xor_a("48 8B 05 ? ? ? ? 48 85 C0 74 04 48 8B 40 08 48 85 C0 75 04 0F 57 C0 C3 F3 0F 10 80 ? ? 00 00 C3"), i);
						if (!m) break;
						const uint32_t v = memory::read<uint32_t>(m + 0x1D);
						if (v > health && v <= health + 0x40)
						{
							game::offsets::max_health = v;
							break;
						}
					}
				}

				if (threshold >= 0x1000 && threshold < 0x2000)
					game::offsets::health_threshold = threshold;

				uint32_t armor = 0;
				if (uint64_t a = memory::impl::pattern_scan(xor_a("F3 0F 10 8B ? ? 00 00 F3 0F 2C D1"), 0))
					armor = memory::read<uint32_t>(a + 4);
				else if (uint64_t a = memory::impl::pattern_scan(xor_a("E8 ? ? ? ? 48 85 C0 74 ? 48 8D 98 ? ? 00 00 32 C9 48 8B 7B 10"), 0))
					armor = memory::read<uint32_t>(a + 0xD);
				else if (game::offsets::health_threshold)
					armor = game::offsets::health_threshold - (linked ? 0x28 : 0xC);

				if (armor >= 0x1000 && armor < 0x2000)
					game::offsets::armor = armor;
			}

			if (uint64_t engine_health = memory::impl::pattern_scan(xor_a("48 8B 81 ? ? 00 00 F3 0F 10 80 ? ? 00 00 C3 48 8B 81 ? ? 00 00 F3 0F 10 80 ? ? 00 00 0F 2F 05"), 0))
			{
				uint32_t off = memory::read<uint32_t>(engine_health + 11);
				if (off > 0x300 && off < 0x2000)
					game::offsets::veh::engine_health = off;
			}

			if (uint64_t wheels = memory::impl::pattern_scan(xor_a("48 8B 81 08 04 00 00 3B 90 ? ? 00 00 7D ? 48 8B 80 ? ? 00 00"), 0))
			{
				uint32_t cnt = memory::read<uint32_t>(wheels + 9);
				uint32_t arr = memory::read<uint32_t>(wheels + 18);
				if (cnt > 0x100 && cnt < 0x4000) game::offsets::veh::wheels_count = cnt;
				if (arr > 0x100 && arr < 0x4000) game::offsets::veh::wheels_array = arr;
			}

			if (uint64_t seats = memory::impl::pattern_scan(xor_a("44 8A 89 ? ? 00 00 41 8A C1 44 3A 89 ? ? 00 00"), 0))
			{
				uint32_t drv = memory::read<uint32_t>(seats + 3);
				uint32_t cnt = memory::read<uint32_t>(seats + 13);
				if (cnt > 0x100 && cnt < 0x4000)
				{
					game::offsets::veh::seats_count  = cnt;
					game::offsets::veh::seats_driver = drv;
					game::offsets::veh::seats_array  = cnt + 0x8;
				}
			}

			if (uint64_t wheel_hierarchy = memory::impl::pattern_scan(xor_a("66 44 89 81 ? ? 00 00 88 81 ? ? 00 00"), 0))
			{
				uint32_t off = memory::read<uint32_t>(wheel_hierarchy + 4);
				if (off > 0x40 && off < 0x800)
					game::offsets::wheel::hierarchy_id = off;
			}

			{
				uint32_t getters[4] = {};
				int      count = 0;
				for (size_t occ = 0; occ < 4; occ++)
				{
					const uint64_t hit = memory::impl::pattern_scan(xor_a("F3 0F 10 82 ? ? 00 00 C3 0F 57 C0"), occ);
					if (!hit) break;
					const uint32_t off = memory::read<uint32_t>(hit + 4);
					if (off > 0x40 && off < 0x800) getters[count++] = off;
				}

				for (int i = 0; i < count; i++)
					for (int j = 0; j < count; j++)
						if (getters[j] + 4 == getters[i])
							game::offsets::wheel::tire_health = getters[i];
			}

			uint32_t game_name_off = 0, make_name_off = 0;
			for (size_t occ = 0; occ < 4; occ++)
			{
				uint64_t mi = memory::impl::pattern_scan(xor_a("8A 88 ? ? 00 00 80 E1 1F 80 F9 05 75 ? 48 05 ? ? 00 00 EB"), occ);
				if (!mi) break;

				uint32_t arch = memory::read<uint32_t>(mi + 2);
				uint32_t imm  = memory::read<uint32_t>(mi + 16);

				if (arch > 0x40 && arch < 0x200)
					game::offsets::mi::archetype_byte = arch;

				if (imm > 0x100 && imm < 0x600)
				{
					if (game_name_off == 0 || imm < game_name_off)
					{
						make_name_off = (game_name_off > imm) ? game_name_off : make_name_off;
						game_name_off = imm;
					}
					else if (imm > game_name_off)
					{
						make_name_off = imm;
					}
				}
			}
			if (game_name_off) game::offsets::mi::game_name = game_name_off;
			if (make_name_off) game::offsets::mi::make_name = make_name_off;

			if (uint64_t health_max = memory::impl::pattern_scan(xor_a("F3 0F 10 80 ? ? 00 00 C3 48 8B 81 08 04 00 00 F3 0F 10 0D"), 0))
			{
				uint32_t off = memory::read<uint32_t>(health_max + 4);
				if (off > 0x100 && off < 0x800)
					game::offsets::mi::health_max = off;
			}

			if (uint64_t lock_state = memory::impl::pattern_scan(xor_a("44 8B CA 83 FA 0B 75 ? 39 91 ? ? 00 00 74"), 0))
			{
				uint32_t off = memory::read<uint32_t>(lock_state + 10);
				if (off > 0x100 && off < 0x4000)
					game::offsets::veh::lock_state = off;
			}

			if (uint64_t auto_id = memory::impl::pattern_scan(xor_a("53 48 83 EC 20 8B DA 8B 15 ? ? ? ? 48 83 C1 10 E8 ? ? ? ? 48 85 C0"), 0))
			{
				uint64_t aid = memory::resolve_rip(auto_id + 7, 6, 2);
				if (aid)
				{
					game::offsets::is_vis::auto_id_addr = aid;

					uint64_t ext_id = memory::impl::pattern_scan_find(xor_a("8B 05 ? ? ? ? C3"),
						[aid](uint64_t cand) { return memory::resolve_rip(cand, 6, 2) == aid; });

					if (ext_id)
						game::offsets::is_vis::get_ext_id_func = ext_id;
				}
			}

			if (uint64_t personality = memory::impl::pattern_scan(xor_a("48 8B 41 20 0F BF 90 ? ? 00 00 48 8B 05 ? ? ? ? 48 69 D2 ? ? 00 00 8A 44 02 ? C3"), 0))
			{
				uint32_t pidx_off    = memory::read<uint32_t>(personality + 7);
				uint64_t table_addr  = memory::resolve_rip(personality + 11, 7, 3);
				uint32_t entry_sz    = memory::read<uint32_t>(personality + 21);
				uint8_t  ismale_off  = memory::read<uint8_t>(personality + 28);

				if (pidx_off > 0x40 && pidx_off < 0x800)
					game::offsets::ped_mi::personality_idx = pidx_off;
				if (table_addr)
					game::offsets::personality::table_ptr_addr = table_addr;
				if (entry_sz > 0x40 && entry_sz < 0x400)
					game::offsets::personality::entry_size = entry_sz;
				if (ismale_off > 0x10 && ismale_off < 0xF0)
					game::offsets::personality::is_male = ismale_off;
			}

			if (uint64_t netobj_visible = memory::impl::pattern_scan(xor_a("48 8B 01 48 8B D9 FF 90 ? ? ? ? B2 01 48 85 C0 74 ? 84 ? ? ? ? ? 74 ? 8A ? ? ? ? ?"), 0))
			{
				uint32_t override_off = memory::read<uint32_t>(netobj_visible + 0x15);
				uint32_t visible_off  = memory::read<uint32_t>(netobj_visible + 0x1D);
				uint8_t  shr_op       = memory::read<uint8_t>(netobj_visible + 0x21);
				uint8_t  shr_imm      = shr_op == 0xD0 ? 1 : (shr_op == 0xC0 ? memory::read<uint8_t>(netobj_visible + 0x23) : 0xFF);

				if (override_off > 0x40 && override_off < 0x400)
					game::offsets::is_vis::netobj_override = override_off;
				if (visible_off > 0x40 && visible_off < 0x400)
					game::offsets::is_vis::netobj_visible_byte = visible_off;
				if (shr_imm < 8)
					game::offsets::is_vis::netobj_visible_shr = shr_imm;
			}

			if (uint64_t netobj_remote = memory::impl::pattern_scan(xor_a("8A 8B ? ? ? ? F6 C1 01 74 ? D0 E9 80 E1 01 8A C1"), 0))
			{
				uint32_t remote_off = memory::read<uint32_t>(netobj_remote + 2);
				if (remote_off > 0x40 && remote_off < 0x400)
					game::offsets::is_vis::netobj_remote_byte = remote_off;
			}

			if (uint64_t arms_call = memory::impl::pattern_scan(xor_a("E8 ? ? ? ? 48 83 C3 60 48 FF CF 75 E6 48 8B 5C 24"), 0))
				game::offsets::ik::arms_call = arms_call;

			if (uint64_t legs_call = memory::impl::pattern_scan(xor_a("E8 ? ? ? ? 48 83 C3 60 48 FF CF 75 DF 48 8B 5C 24 ? 48 8B 6C 24 ? 48 8B 74 24"), 0))
				game::offsets::ik::legs_call = legs_call;

			if (uint64_t cbb_call = memory::impl::pattern_scan(
				xor_a("E8 ? ? ? ? 49 8B 4F ? 88 45"), 0))
			{
				int32_t disp = memory::read<int32_t>(cbb_call + 1);
				game::offsets::silent::compute_bullet_bending = cbb_call + 5 + (int64_t)disp;
			}

			if (uint64_t ppp = memory::impl::pattern_scan(xor_a("48 8D 6C 24 ? 48 81 EC ? ? ? ? 0F 29 70 ? 0F 29 78 ? 44 0F 29 40 ? 48 8B F9 48 8B 89 10 01 00 00"), 0))
				game::offsets::funcs::ped_blender_prephysics = ppp - 15;

			if (uint64_t step = memory::impl::pattern_scan(xor_a("F3 0F 10 1D ? ? ? ? F3 0F 10 41 40 48 8B D1 0F 2F C3 73 03 0F 28 D8"), 0))
				game::offsets::silent::bullet_step = memory::resolve_rip(step, 8, 4);

			if (uint64_t clip = memory::impl::pattern_scan(xor_a("49 8B 87 ? ? 00 00 48 85 C0 74 ? 48 8B 40 08 44 8B 50 58 45 85 D2 74"), 0))
			{
				const uint32_t off = memory::read<uint32_t>(clip + 3);
				if (off > 0x40 && off < 0x400)
					game::offsets::silent::weapon_clip = off;
			}

			if (uint64_t pv = memory::impl::pattern_scan(xor_a("48 8B 41 50 48 8B D9 48 85 C0 74 04 48 8B 40 ? 48 85 C0 74 0B 8B 40 ? 83 E0 0F 3C 0D 0F 94 C0 84 C0 75 ? 8B 81 ? ? 00 00 C1 E8 11 A8 01 74 ? E8 ? ? ? ? 48 85 C0 74 ? 8B 83 ? ? 00 00 C1 E8 02 A8 01 74 09 48 8D 83 ? ? 00 00 EB"), 0))
			{
				const uint32_t reset   = memory::read<uint32_t>(pv + 38);
				const uint32_t lod     = memory::read<uint32_t>(pv + 61);
				const uint32_t desired = memory::read<uint32_t>(pv + 75);
				const uint32_t ground  = memory::read<uint32_t>(pv + 97);
				const bool     lea_ok  = memory::read<uint16_t>(pv + 94) == 0x8D48;

				if (lea_ok && reset > 0x1000 && reset < 0x2000 && lod > 0x1000 && lod < 0x2000
					&& desired > 0x200 && desired < 0x800 && ground > 0x200 && ground < 0x800)
				{
					game::offsets::motion::ped_reset_flags = reset;
					game::offsets::motion::ped_lod_flags   = lod;
					game::offsets::motion::ped_desired_vel = desired;
					game::offsets::motion::ped_ground_vel  = ground;
				}
			}

			if (uint64_t vv = memory::impl::pattern_scan(xor_a("48 85 C0 74 06 48 83 C0 70 EB ? 8A 8B ? ? 00 00 F6 C1 01 74 09 F6 83 ? ? 00 00 04 75 ? 8A 83 ? ? 00 00 24 1F 3C 06 74 ? F6 C1 02 74 0A 48 83 BB ? ? 00 00 00 75 ? 80 3D ? ? ? ? 00 74 ? 48 8D 8B ? ? 00 00 E8 ? ? ? ? 83 F8 03 75 09 48 8D 83 ? ? 00 00 EB ? 48 8D 05 ? ? ? ? EB ? 48 8D 83"), 0))
			{
				const uint32_t flags    = memory::read<uint32_t>(vv + 13);
				const uint32_t flags_hi = memory::read<uint32_t>(vv + 24);
				const uint32_t owned    = memory::read<uint32_t>(vv + 33);
				const uint32_t trailer  = memory::read<uint32_t>(vv + 51);
				const uint32_t lod      = memory::read<uint32_t>(vv + 70);
				const uint32_t dummy    = memory::read<uint32_t>(vv + 87);
				const uint32_t playback = memory::read<uint32_t>(vv + 105);

				if (flags_hi == flags + 3 && flags > 0x400 && flags < 0x2000 && owned < 0x200
					&& trailer > 0x400 && trailer < 0x3000 && lod > 0x400 && lod < 0x2000
					&& dummy > 0x400 && dummy < 0x2000 && playback > 0x400 && playback < 0x2000)
				{
					game::offsets::motion::veh_flags          = flags;
					game::offsets::motion::veh_owned_by       = owned;
					game::offsets::motion::veh_parent_trailer = trailer;
					game::offsets::motion::veh_lod_flags      = lod;
					game::offsets::motion::veh_superdummy_vel = dummy;
					game::offsets::motion::veh_playback_vel   = playback;
				}
			}

			{
				namespace gm = game::offsets::godmode;
				int n = 0;
				memory::impl::pattern_scan_find(xor_a("8B ? 88 01 00 00 C1 E8 04 ? 22 ? 88 ? ? 00 00 00 8B ? 88 01 00 00 C1 E8 05"),
					[&](uint64_t a) { gm::node_sites[n++] = a; return n >= 2; });
				if (n < 2)
					memory::impl::pattern_scan_find(xor_a("33 C0 90 90 90 90 C1 E8 04 ? 22 ? 88 ? ? 00 00 00 33 C0 90 90 90 90 C1 E8 05"),
						[&](uint64_t a) { gm::node_sites[n++] = a; return n >= 2; });
			}

			{
				namespace as = game::offsets::aim_state;
				if (uint64_t w = memory::impl::pattern_scan(xor_a("48 8B C1 4C 8B C2 48 81 C1 ? ? 00 00 48 8B 50 50 E9"), 0))
				{
					const uint32_t off = memory::read<uint32_t>(w + 9);
					if (off > 0x100 && off < 0x2000) as::tci_off = off;
				}
				if (uint64_t fn = memory::impl::pattern_scan(xor_a("89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B F0 48 8B FA 48 8B D9 E8 ? ? ? ? 48 85 FF 0F 84 ? ? ? ? 48 8B 87 ? ? 00 00 48 85 C0 0F 84 ? ? ? ? 48 8B 48 68"), 0))
				{
					game::offsets::funcs::tci_set_aim_target = fn;
					const uint64_t call = fn + 0x17;
					if (memory::read<uint8_t>(call) == 0xE8)
						game::offsets::funcs::tci_clear = call + 5 + (int64_t)memory::read<int32_t>(call + 1);
				}
			}

			if (uint64_t clone_ped = memory::impl::pattern_scan(xor_a("49 8B D8 41 8A E9 48 8B FA 4C 8B F1"), 0))
				game::offsets::funcs::clone_ped_to_target = clone_ped - 0x22;

			if (uint64_t give_weapon_component = memory::impl::pattern_scan(xor_a("48 89 5C 24 ? 57 48 83 EC ? 41 8B D8 8B FA E8 ? ? ? ? 48 85 C0 74 ? 48 8B 88 ? ? ? ? 48 85 C9 74 ? 48 83 C1 ? 44 8B C3 8B D7 E8 ? ? ? ?"), 0))
				game::offsets::funcs::give_weapon_component = give_weapon_component;

			if (uint64_t guid_init = memory::impl::pattern_scan(xor_a("BA D7 A8 11 73 41 B8"), 0))
			{
				if (uint64_t st = memory::impl::pattern_scan(guid_init, 0x80, xor_a("48 89 1D ? ? ? ? EB ? 48 83 25"), 0))
				{
					const uint64_t pool = memory::resolve_rip(st, 7, 3);
					if (pool == memory::resolve_rip(st + 9, 8, 3))
						game::offsets::funcs::script_guid_pool = pool;
				}
			}
			if (!game::offsets::funcs::script_guid_pool)
			{
				if (uint64_t script_guid_pool = memory::impl::pattern_scan(xor_a("83 F9 FF 74 ? 4C 8B 0D ? ? ? ? 44 8B C1 49 8B 41 08"), 0))
					game::offsets::funcs::script_guid_pool = memory::resolve_rip(script_guid_pool + 5, 7, 3);
			}

			if (uint64_t copy_variation = memory::impl::pattern_scan(xor_a("45 33 F6 45 84 C9 41 8D 46 06 44 0F 45 F0 45 33 FF"), 0))
				game::offsets::funcs::copy_variation = copy_variation - 0x2B;

			if (uint64_t attach_ped = memory::impl::pattern_scan(xor_a("48 89 5C 24 ? 57 48 83 EC 40 F3 0F 10 44 24 ? F3 0F 10 8C 24 ? ? ? ? 4C 8B 11 83 C8 FF"), 0))
				game::offsets::funcs::attach_ped_to_physical = attach_ped;

			if (uint64_t task_play_anim = memory::impl::pattern_scan(xor_a("48 81 EC ? ? ? ? 44 8B 8C 24"), 0))
				game::offsets::funcs::task_play_anim = task_play_anim;

			if (uint64_t req_anim_dict = memory::impl::pattern_scan(xor_a("48 83 EC ? 48 8B D1 33 C9 E8 ? ? ? ? 48 8D 54 24 ? 48 8D 4C 24 ? 89 44 24 ? E8 ? ? ? ? 83 7C 24 ? ? 74 ? E8 ? ? ? ? 48 85 C0"), 0))
				game::offsets::funcs::request_anim_dict = req_anim_dict;

			if (uint64_t has_anim_dict_loaded = memory::impl::pattern_scan(xor_a("48 83 EC ? 48 8B D1 33 C9 E8 ? ? ? ? 48 8D 54 24 ? 48 8D 4C 24 ? 89 44 24 ? E8 ? ? ? ? 83 7C 24 ? ? 74 ? E8 ? ? ? ? E8"), 0))
				game::offsets::funcs::has_anim_dict_loaded = has_anim_dict_loaded;

			if (uint64_t at_hash = memory::impl::pattern_scan(xor_a("48 63 C1 48 8B CA 4C 8D 04 C0 48 8D 05 ? ? ? ? 4A FF 24 C0"), 0))
				game::offsets::funcs::rage_at_hash_compute = at_hash;

			if (uint64_t find_slot = memory::impl::pattern_scan(xor_a("40 53 48 83 EC 20 8B 02 48 8B D9 48 8B D1 48 8D 0D ? ? ? ? 4C 8D 44 24 ? 89 44 24 ?"), 0))
				game::offsets::funcs::find_anim_dict_slot = find_slot;

			if (uint64_t streaming_req = memory::impl::pattern_scan(xor_a("48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 41 8B D8 8B FA 48 8B F1 E8 ? ? ? ? BA 0D 00 00 00"), 0))
				game::offsets::funcs::streaming_request_build = streaming_req;

			if (uint64_t ped_factory = memory::impl::pattern_scan(xor_a("48 8B 05 ? ? ? ? 48 85 C0 74 04 48 8B 40 08 48 85 C0 75 04 0F 57 C0 C3"), 0))
				game::offsets::funcs::ped_factory_instance_addr = memory::resolve_rip(ped_factory, 7, 3);
			else
				game::offsets::funcs::ped_factory_instance_addr = game::offsets::world;

			if (uint64_t cam_holder = memory::impl::pattern_scan(xor_a("4C 89 2D ? ? ? ? E8 ? ? ? ? E8"), 0))
			{
				game::offsets::funcs::cam_holder = cam_holder;
				game::offsets::funcs::cam_target = memory::resolve_rip(cam_holder);
			}

			if (uint64_t pull_vehicle = memory::impl::pattern_scan(xor_a("48 8B C4 48 89 58 ? 48 89 68 ? 48 89 70 ? 48 89 78 ? 41 56 48 83 EC ? 48 8B 79 ? 44 8A F2"), 0))
				game::offsets::funcs::pull_vehicle_finalize = pull_vehicle;

			if (uint64_t game_time = memory::impl::pattern_scan(xor_a("8B 05 ? ? ? ? 83 A1 ? ? ? ? ? 89 81 ? ? ? ? C3"), 0))
				game::offsets::funcs::game_time_addr = memory::resolve_rip(game_time, 6, 2);

			if (uint64_t break_off_wheel = memory::impl::pattern_scan(xor_a("48 8B C4 48 89 58 08 48 89 68 10 48 89 70 18 57 41 56 41 57 48 83 EC 40 80 3D ? ? ? ? 00 0F 29 78 D8 44 0F 29 40 C8"), 0))
				game::offsets::funcs::break_off_wheel = break_off_wheel;

			if (uint64_t set_forward_speed = memory::impl::pattern_scan(xor_a("40 53 48 83 EC 40 0F 29 74 24 30 48 8B D9 0F 28 F1 E8 ? ? ? ? 48 8B 03 48 8D 54 24 20 0F 28 5B 70 48 8B CB 0F 28 D3"), 0))
				game::offsets::funcs::set_forward_speed = set_forward_speed;

			game::offsets::funcs::cam_director_addr = game::offsets::camera;

			if (uint64_t vehicle_colors = memory::impl::pattern_scan(xor_a("0F B7 05 ? ? ? ? C3 48 8D 05 ? ? ? ? C3"), 0))
				game::offsets::funcs::vehicle_colors_array = memory::resolve_rip(vehicle_colors + 8, 7, 3);

			if (uint64_t player_aiming_at = memory::impl::pattern_scan(xor_a("48 8B 0D ? ? ? ? 48 85 C9 74 ? 48 8D 15 ? ? ? ? E8 ? ? ? ? 48 89 1D ? ? ? ? 48 83 C4"), 0))
				game::offsets::funcs::player_aiming_at = memory::resolve_rip(player_aiming_at, 7, 3);

			if (uint64_t dca = memory::impl::pattern_scan(xor_a("4C 8D 05 ? ? ? ? 44 8A CE 8B D3 48 8B C8 E8 ? ? ? ? 83 FF 02"), 0))
			{
				if (uint64_t fn = last_in(dca - 0x80, 0x80, xor_a("48 89 5C 24 08")))
				{
					if (memory::impl::pattern_scan(fn, 0x28, xor_a("41 8A F0 8B DA 8B F9"), 0))
						game::offsets::funcs::disable_control_action = fn;
				}
			}

			if (uint64_t a = memory::impl::pattern_scan(xor_a("66 41 89 04 24 0F B7 45 14 66 41 89 07 0F B7 45 16"), 0))
				game::offsets::funcs::solo_session_addr = a;

			if (uint64_t a = memory::impl::pattern_scan(xor_a("85 C9 74 ? 4C 8D 05 ? ? ? ? 0F B7 C1 4D 8B 04 C0"), 0))
				game::offsets::funcs::blip_list_addr = memory::resolve_rip(a + 4, 7, 3);

			if (uint64_t a = memory::impl::pattern_scan(xor_a("48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 41 54 41 55 41 56 41 57 48 81 EC 90 00 00 00 48 8B 81 ? ? 00 00 45 8A F9 45 8A E0"), 0))
				game::offsets::funcs::flush_immediately = a;

			if (uint64_t a = memory::impl::pattern_scan(xor_a("81 A3 ? ? 00 00 FF C7 FF FF 83 E7 07 C1 E7 0B"), 0))
			{
				const uint32_t v = memory::read<uint32_t>(a + 2);
				if (v >= 0x800 && v < 0x2000) game::offsets::ped::state = v;
			}

			if (uint64_t a = memory::impl::pattern_scan(xor_a("48 8B 85 ? ? 00 00 49 8B 0E 48 39 88 ? ? 00 00 74 09 48 39 88 ? ? 00 00 75 05 BB 01 00 00 00"), 0))
			{
				const uint32_t target  = memory::read<uint32_t>(a + 13);
				const uint32_t ragdoll = memory::read<uint32_t>(a + 22);
				if (target >= 0x100 && ragdoll > target && ragdoll - target <= 0x18 && ragdoll < 0x1000)
				{
					game::offsets::ped::aim_target  = target;
					game::offsets::ped::aim_ragdoll = ragdoll;
				}
			}

			if (uint64_t a = memory::impl::pattern_scan(xor_a("48 8B D8 48 85 C0 74 ? 48 8B 88 ? ? 00 00 48 85 C9 74 ? 48 83 C1 ? 8B D6 E8 ? ? ? ? 48 85 C0 74 ? 40 8A D7"), 0))
			{
				const uint32_t v = memory::read<uint32_t>(a + 11);
				if (v >= 0x800 && v < 0x2000)
				{
					game::offsets::ped::inventory         = v;
					game::offsets::ped::inventory_weapons = memory::read<uint8_t>(a + 23);
				}

				constexpr uint64_t PROLOGUE = 0x19;
				if (memory::read<uint32_t>(a - PROLOGUE) == 0x245C8948)
					game::offsets::funcs::set_ped_weapon_tint_index = a - PROLOGUE;
			}
			else
			{
				game::offsets::ped::inventory = game::offsets::ped::state + 0x18;
			}

			if (uint64_t a = memory::impl::pattern_scan(xor_a("88 91 ? ? 00 00 44 8A C2 48 8B 51 ? 48 8B D9 E8 ? ? ? ? 33 F6 39 B3 ? ? 00 00 7E ? 48 8D BB ? ? 00 00"), 0))
			{
				const uint32_t tint  = memory::read<uint32_t>(a + 2);
				const uint32_t count = memory::read<uint32_t>(a + 25);
				const uint32_t comps = memory::read<uint32_t>(a + 34);
				if (tint < 0x1000 && count < 0x1000 && comps < 0x1000)
				{
					game::offsets::tint::weapon_tint       = tint;
					game::offsets::tint::weapon_drawable   = memory::read<uint8_t>(a + 12);
					game::offsets::tint::component_count   = count;
					game::offsets::tint::weapon_components = comps;
				}
			}

			if (uint64_t a = memory::impl::pattern_scan(xor_a("81 A2 ? ? 00 00 03 FF FF FF 48 8B 7A ? 41 0F B6 D8"), 0))
			{
				const uint32_t flags = memory::read<uint32_t>(a + 2);
				if (flags < 0x400)
				{
					game::offsets::tint::entity_flags = flags;
					game::offsets::tint::draw_handler = memory::read<uint8_t>(a + 13);
				}
			}

			if (uint64_t a = memory::impl::pattern_scan(xor_a("48 8B 41 ? 48 8B 90 ? ? 00 00 48 85 D2 74 ? 85 DB 78 ? 0F B7 42 ?"), 0))
			{
				const uint32_t specs = memory::read<uint32_t>(a + 7);
				if (specs >= 0x400 && specs < 0x2000)
				{
					game::offsets::tint::weapon_info = memory::read<uint8_t>(a + 3);
					game::offsets::tint::specs       = specs;
					game::offsets::tint::specs_count = memory::read<uint8_t>(a + 23);
				}
			}

			if (uint64_t inv = memory::impl::pattern_scan(xor_a("48 8B E8 33 C0 48 85 ED 0F 84"), 0))
				game::offsets::funcs::invisible_call = inv + 0x11;

			if (uint64_t ccr = memory::impl::pattern_scan(xor_a("F7 81 ? ? 00 00 00 03 00 00 0F 87 ? ? ? ? 8B 81 ? ? 00 00 D1 E8"), 0))
			{
				if (uint64_t fn = last_in(ccr - 0x40, 0x40, xor_a("48 89 5C 24 10")))
					game::offsets::funcs::can_combat_roll = fn;
			}

			if (uint64_t ta = memory::impl::pattern_scan(xor_a("40 53 48 83 EC ? 8B DA E8 ? ? ? ? 48 85 C0 74 ? 48 8B 80 ? ? ? ? 48 8B 88"), 0))
			{
				const uint32_t intel = memory::read<uint32_t>(ta + 21);
				const uint32_t task  = memory::read<uint32_t>(ta + 28);
				if (intel >= 0x1000 && intel < 0x2000 && task >= 0x400 && task < 0x2000)
				{
					game::offsets::funcs::ped_intelligence = intel;
					game::offsets::funcs::ped_primary_task = task;
				}
			}

			if (uint64_t sp = memory::impl::pattern_scan(xor_a("48 89 5C 24 08 57 48 83 EC 20 F3 0F 10 0A"), 0))
				game::offsets::funcs::serialise_packed = sp;

			{
				const uint64_t sa = memory::impl::pattern_scan(xor_a("48 8D 55 12 48 8B C8 E8 ? ? ? ? 0F B7 45 12"), 0);
				const uint64_t sb = memory::impl::pattern_scan(xor_a("48 8D 44 24 30 48 8D 94 24 80 00 00 00 48 89 44 24 20 E8 ? ? ? ? F3 0F 10 44 24 30"), 0);
				if (sa && sb)
				{
					const uint64_t mod_lo = memory::def::module_base;
					const uint64_t mod_hi = mod_lo + memory::def::module_size;
					const auto inside = [mod_lo, mod_hi](uint64_t t) { return t >= mod_lo && t < mod_hi; };

					uint64_t fn = memory::resolve_rip(sa + 7, 5, 1);
					if (!inside(fn)) fn = memory::resolve_rip(sb + 18, 5, 1);
					if (!inside(fn)) fn = memory::impl::pattern_scan(xor_a("40 53 48 83 EC 20 F3 0F 10 59 08 F3 0F 10 0D ? ? ? ? F3 0F 10 69 04 0F 29 74 24 10 4C 8B D2 BA 00 00 00 80"), 0);
					if (!inside(fn)) fn = memory::impl::pattern_scan(xor_a("48 8B C4 48 89 58 08 48 89 70 10 57 48 83 EC 50 48 8B F2 0F 29 70 E8 48 8D 50 C8"), 0);

					if (inside(fn))
					{
						game::offsets::funcs::sector_call     = sa + 7;
						game::offsets::funcs::sector_pos_call = sb + 18;
						game::offsets::funcs::sector_coords   = fn;
					}
				}
			}

			if (uint64_t wdp = memory::impl::pattern_scan(xor_a("E8 ? ? ? ? 44 8B 4B 54 44 3B 0D ? ? ? ? 48 8B F0 74 ? 44 3B 0D"), 0))
			{
				if (uint64_t fn = last_in(wdp - 0x80, 0x80, xor_a("48 8B C4 48 89 58")))
					game::offsets::funcs::weapon_damage_process = fn;
			}

			if (uint64_t ahp = memory::impl::pattern_scan(xor_a("41 0F B7 ? 72 04 00 00 66 0F 6E C0 0F 5B C0 F3 0F 11 46 08 66 41 89 ? 72 04 00 00"), 0))
				game::offsets::funcs::anti_hs_pend = ahp;
			if (uint64_t ah1 = memory::impl::pattern_scan(xor_a("41 80 4F 08 80 41 0F 2F F9 73 14 F3 41 0F 58 F2 F3 0F 59 77 08 F3 0F 11 77 08 E9"), 0))
				game::offsets::funcs::anti_hs_hs1 = ah1 + 11;
			if (uint64_t ah2 = memory::impl::pattern_scan(xor_a("F3 0F 59 C6 F3 41 0F 58 C2 E9 ? ? ? ? 41 80 4F 08 80"), 0))
				game::offsets::funcs::anti_hs_hs2 = ah2;
			if (uint64_t ahk = memory::impl::pattern_scan(xor_a("8B C2 C1 E8 08 41 84 ? 0F 85 ? ? ? ? 41 8B ? 14 39 05"), 0))
				game::offsets::funcs::anti_hs_kill = ahk;

			if (uint64_t nrb = memory::impl::pattern_scan(xor_a("E8 ? ? ? ? 0F 28 74 24 ? 0F 28 7C 24 ? 4C 8D 5C 24 ? 49 8B 5B ? 49 8B 73 ? 49 8B E3 41 5F"), 0))
				game::offsets::funcs::no_recoil_bypass = memory::resolve_rip(nrb, 5, 1);

			if (uint64_t gcf = memory::impl::pattern_scan(xor_a("8B 84 ? ? ? 00 00 0F A3 C8 40 0F 92 C7"), 0))
			{
				uint64_t setb_addr = gcf + 10;
				if (game::offsets::funcs::get_ped_config_flag_setb != setb_addr)
				{
					game::offsets::funcs::get_ped_config_flag_setb = setb_addr;
				}
			}

			if (uint64_t damage = memory::impl::pattern_scan(xor_a("48 8D 8F ? ? 00 00 41 0F 28 D9 41 8B D7 F3 44 0F 11 4C 24"), 0))
			{
				uint32_t off = memory::read<uint32_t>(damage + 3);
				if (off > 0x100 && off < 0x800)
					game::offsets::veh::damage_off = off;
			}

			if (uint64_t engine_state = memory::impl::pattern_scan(xor_a("8A 87 ? ? ? ? C0 E8 ? 41 22 C5 88 83 ? ? ? ? 8A 87 ? ? ? ? C0 E8 ? 88 83"), 0))
			{
				uint32_t off = memory::read<uint32_t>(engine_state + 2);
				if (off > 0x100 && off < 0x2000)
					game::offsets::veh::engine_state = off;
			}

			DEV_LOG("fetch_offsets: world=%llx replay=%llx viewport=%llx camera=%llx occluded=%llx health=%x",
				(unsigned long long)game::offsets::world,
				(unsigned long long)game::offsets::replay_interface,
				(unsigned long long)game::offsets::viewport,
				(unsigned long long)game::offsets::camera,
				(unsigned long long)game::offsets::occluded_queries_array,
				(unsigned)game::offsets::health);
		}

		inline std::atomic<bool> offsets_resolved { false };

		inline auto offsets_tick() -> void
		{
			if (offsets_resolved.load(std::memory_order_relaxed)) return;

			// Publish the current masked roots before resolving secondary
			// offsets: the ped-factory fallback below reads offsets::world.
			game::runtime_slots::refresh();
			fetch_offsets();

			if (game::offsets::world
				&& game::offsets::viewport
				&& game::offsets::camera
				&& game::offsets::silent::compute_bullet_bending
				&& game::offsets::funcs::cam_director_addr
				&& game::offsets::funcs::invisible_call
				&& game::offsets::funcs::get_ped_config_flag_setb)
				offsets_resolved.store(true, std::memory_order_relaxed);
		}

		auto update_offsets_thread() -> void
		{
			while (!offsets_resolved.load(std::memory_order_relaxed))
			{
				fetch_offsets();
				if (offsets_resolved.load(std::memory_order_relaxed)) break;
				std::this_thread::sleep_for(std::chrono::seconds(2));
			}
		}
	}
}
