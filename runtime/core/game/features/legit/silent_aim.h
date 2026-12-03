#pragma once

namespace features::legit::silent_aim
{
	namespace ctx
	{
		constexpr size_t SIZE       = 0x38;
		constexpr size_t OFF_LOCAL  = 0x00;
		constexpr size_t OFF_TARGET = 0x08;
		constexpr size_t OFF_PARAMS = 0x10;

		constexpr uint64_t PED_MASK = 0x0000FFFFFFFFFFFFull;

		struct params_t
		{
			float    push;
			float    speed;
			float    vel[3];
			float    step_avg;
			uint64_t dt_ptr;
			float    margin_base;
			float    margin_step;
		};
		static_assert(sizeof(params_t) == SIZE - OFF_PARAMS);

		inline uint64_t addr        = 0;
		inline uint64_t sent_local  = 0;
		inline uint64_t sent_target = 0;
		inline params_t sent_params {};

		inline auto ensure_allocated() -> bool
		{
			if (addr) return true;
			addr = inject::shellcode::alloc_remote(SIZE, PAGE_READWRITE);
			if (!addr) return false;
			uint8_t zero[SIZE] = {};
			inject::shellcode::write_bytes(addr, zero, SIZE);
			sent_local  = 0;
			sent_target = 0;
			sent_params = {};
			return true;
		}

		inline auto pack(uint64_t ped, uint32_t bone_idx) -> uint64_t
		{
			return (ped & PED_MASK) | ((uint64_t)(bone_idx & 0xFFFFu) << 48);
		}

		inline auto set_local(uint64_t lp) -> void
		{
			if (!addr || lp == sent_local) return;
			if (memory::write<uint64_t>(addr + OFF_LOCAL, lp))
				sent_local = lp;
		}

		inline auto set_params(const params_t& p) -> void
		{
			if (!addr || memcmp(&p, &sent_params, sizeof(p)) == 0) return;
			if (memory::write<params_t>(addr + OFF_PARAMS, p))
				sent_params = p;
		}

		inline auto set_target(uint64_t packed) -> void
		{
			if (!addr || packed == sent_target) return;
			if (memory::write<uint64_t>(addr + OFF_TARGET, packed))
				sent_target = packed;
		}

		inline auto clear() -> void
		{
			set_target(0);
		}
	}

	namespace hook
	{
		constexpr size_t PATCH_SIZE  = 15;
		constexpr size_t TRAMP_FIXUP = 0x22;
		constexpr size_t CTX_FIXUP   = 0x41;

		inline uint8_t SHELL[] = {
			0x48, 0x83, 0xEC, 0x78, 0x4C, 0x89, 0x4C, 0x24, 0x30, 0x4C, 0x89, 0x44, 0x24, 0x38, 0x48, 0x89,
			0x54, 0x24, 0x40, 0x4C, 0x8B, 0x94, 0x24, 0xA0, 0x00, 0x00, 0x00, 0x4C, 0x89, 0x54, 0x24, 0x20,
			0x48, 0xB8, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0xFF, 0xD0, 0x88, 0x44, 0x24, 0x48,
			0x4C, 0x8B, 0x4C, 0x24, 0x30, 0x4C, 0x8B, 0x44, 0x24, 0x38, 0x48, 0x8B, 0x54, 0x24, 0x40, 0x48,
			0xB9, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x48, 0x3B, 0x11, 0x0F, 0x85, 0x9D, 0x03,
			0x00, 0x00, 0x4C, 0x8B, 0x51, 0x08, 0x4D, 0x85, 0xD2, 0x0F, 0x84, 0x90, 0x03, 0x00, 0x00, 0x49,
			0x8B, 0xC2, 0x48, 0xC1, 0xE8, 0x30, 0x0F, 0x84, 0x83, 0x03, 0x00, 0x00, 0x49, 0xC1, 0xE2, 0x10,
			0x49, 0xC1, 0xEA, 0x10, 0x4D, 0x8B, 0x9A, 0x30, 0x14, 0x00, 0x00, 0x4D, 0x85, 0xDB, 0x0F, 0x84,
			0x6B, 0x03, 0x00, 0x00, 0x4D, 0x8B, 0x5B, 0x68, 0x4D, 0x85, 0xDB, 0x0F, 0x84, 0x5E, 0x03, 0x00,
			0x00, 0x4D, 0x8B, 0x9B, 0x78, 0x01, 0x00, 0x00, 0x4D, 0x85, 0xDB, 0x0F, 0x84, 0x4E, 0x03, 0x00,
			0x00, 0x4D, 0x8B, 0x53, 0x08, 0x4D, 0x85, 0xD2, 0x0F, 0x84, 0x41, 0x03, 0x00, 0x00, 0x4D, 0x8B,
			0x5B, 0x18, 0x4D, 0x85, 0xDB, 0x0F, 0x84, 0x34, 0x03, 0x00, 0x00, 0x48, 0xC1, 0xE0, 0x06, 0x4C,
			0x03, 0xD8, 0xF3, 0x41, 0x0F, 0x10, 0x5B, 0x30, 0xF3, 0x41, 0x0F, 0x10, 0x63, 0x34, 0xF3, 0x41,
			0x0F, 0x10, 0x6B, 0x38, 0xF3, 0x41, 0x0F, 0x10, 0x02, 0xF3, 0x0F, 0x59, 0xC3, 0xF3, 0x41, 0x0F,
			0x10, 0x4A, 0x10, 0xF3, 0x0F, 0x59, 0xCC, 0xF3, 0x0F, 0x58, 0xC1, 0xF3, 0x41, 0x0F, 0x10, 0x4A,
			0x20, 0xF3, 0x0F, 0x59, 0xCD, 0xF3, 0x0F, 0x58, 0xC1, 0xF3, 0x41, 0x0F, 0x58, 0x42, 0x30, 0xF3,
			0x0F, 0x11, 0x44, 0x24, 0x50, 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x60, 0xF3, 0x41, 0x0F, 0x10, 0x42,
			0x04, 0xF3, 0x0F, 0x59, 0xC3, 0xF3, 0x41, 0x0F, 0x10, 0x4A, 0x14, 0xF3, 0x0F, 0x59, 0xCC, 0xF3,
			0x0F, 0x58, 0xC1, 0xF3, 0x41, 0x0F, 0x10, 0x4A, 0x24, 0xF3, 0x0F, 0x59, 0xCD, 0xF3, 0x0F, 0x58,
			0xC1, 0xF3, 0x41, 0x0F, 0x58, 0x42, 0x34, 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x54, 0xF3, 0x0F, 0x11,
			0x44, 0x24, 0x64, 0xF3, 0x41, 0x0F, 0x10, 0x42, 0x08, 0xF3, 0x0F, 0x59, 0xC3, 0xF3, 0x41, 0x0F,
			0x10, 0x4A, 0x18, 0xF3, 0x0F, 0x59, 0xCC, 0xF3, 0x0F, 0x58, 0xC1, 0xF3, 0x41, 0x0F, 0x10, 0x4A,
			0x28, 0xF3, 0x0F, 0x59, 0xCD, 0xF3, 0x0F, 0x58, 0xC1, 0xF3, 0x41, 0x0F, 0x58, 0x42, 0x38, 0xF3,
			0x0F, 0x11, 0x44, 0x24, 0x58, 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x68, 0xF3, 0x0F, 0x10, 0x51, 0x10,
			0x0F, 0x57, 0xC0, 0x0F, 0x2E, 0xD0, 0x0F, 0x85, 0xE3, 0x01, 0x00, 0x00, 0x0F, 0x8A, 0xDD, 0x01,
			0x00, 0x00, 0xF3, 0x0F, 0x10, 0x69, 0x14, 0x0F, 0x2F, 0xE8, 0x0F, 0x86, 0x38, 0x02, 0x00, 0x00,
			0x0F, 0x57, 0xDB, 0x48, 0x8B, 0x41, 0x28, 0x48, 0x85, 0xC0, 0x74, 0x23, 0xF3, 0x0F, 0x10, 0x18,
			0xB8, 0x6F, 0x12, 0x03, 0x3A, 0x66, 0x0F, 0x6E, 0xC8, 0x0F, 0x2F, 0xD9, 0x76, 0x0E, 0xB8, 0xCD,
			0xCC, 0x4C, 0x3E, 0x66, 0x0F, 0x6E, 0xC8, 0x0F, 0x2F, 0xD9, 0x72, 0x03, 0x0F, 0x57, 0xDB, 0xF3,
			0x0F, 0x10, 0x61, 0x24, 0xB8, 0x6F, 0x12, 0x03, 0x3A, 0x66, 0x0F, 0x6E, 0xC8, 0x0F, 0x2F, 0xE1,
			0x76, 0x0E, 0xB8, 0xCD, 0xCC, 0x4C, 0x3E, 0x66, 0x0F, 0x6E, 0xC8, 0x0F, 0x2F, 0xE1, 0x72, 0x03,
			0x0F, 0x28, 0xE3, 0x0F, 0x57, 0xC9, 0x0F, 0x2E, 0xD9, 0x75, 0x03, 0x0F, 0x28, 0xDC, 0xF3, 0x0F,
			0x11, 0x64, 0x24, 0x70, 0xF3, 0x0F, 0x11, 0x5C, 0x24, 0x74, 0x41, 0xBA, 0x03, 0x00, 0x00, 0x00,
			0xF3, 0x0F, 0x10, 0x44, 0x24, 0x60, 0xF3, 0x41, 0x0F, 0x5C, 0x00, 0xF3, 0x0F, 0x59, 0xC0, 0xF3,
			0x0F, 0x10, 0x4C, 0x24, 0x64, 0xF3, 0x41, 0x0F, 0x5C, 0x48, 0x04, 0xF3, 0x0F, 0x59, 0xC9, 0xF3,
			0x0F, 0x58, 0xC1, 0xF3, 0x0F, 0x10, 0x4C, 0x24, 0x68, 0xF3, 0x41, 0x0F, 0x5C, 0x48, 0x08, 0xF3,
			0x0F, 0x59, 0xC9, 0xF3, 0x0F, 0x58, 0xC1, 0xF3, 0x0F, 0x51, 0xC0, 0x0F, 0x28, 0xE0, 0xF3, 0x0F,
			0x5E, 0xE5, 0xF3, 0x0F, 0x10, 0x5C, 0x24, 0x74, 0x0F, 0x57, 0xC9, 0x0F, 0x2F, 0xD9, 0x0F, 0x86,
			0xAD, 0x00, 0x00, 0x00, 0x0F, 0x28, 0xCD, 0xF3, 0x0F, 0x59, 0xCB, 0x0F, 0x2F, 0xC1, 0x73, 0x06,
			0xF3, 0x0F, 0x5E, 0xC1, 0xEB, 0x1F, 0xF3, 0x0F, 0x5C, 0xC1, 0xF3, 0x0F, 0x10, 0x4C, 0x24, 0x70,
			0xF3, 0x0F, 0x59, 0xCD, 0xF3, 0x0F, 0x5E, 0xC1, 0xB8, 0x00, 0x00, 0x80, 0x3F, 0x66, 0x0F, 0x6E,
			0xC8, 0xF3, 0x0F, 0x58, 0xC1, 0xF3, 0x0F, 0x2C, 0xC0, 0xF3, 0x0F, 0x2A, 0xE0, 0xF3, 0x0F, 0x5C,
			0xC4, 0xF3, 0x0F, 0x10, 0x51, 0x34, 0x0F, 0x28, 0xCA, 0xF3, 0x0F, 0x59, 0xCC, 0xF3, 0x0F, 0x58,
			0x49, 0x30, 0x0F, 0x28, 0xD9, 0xF3, 0x0F, 0x5C, 0xDA, 0xF3, 0x0F, 0x5F, 0x59, 0x30, 0xB8, 0x00,
			0x00, 0x00, 0x3F, 0x66, 0x0F, 0x6E, 0xD0, 0xF3, 0x0F, 0x5D, 0xDA, 0xF3, 0x0F, 0x5D, 0xCA, 0x0F,
			0x2F, 0xC3, 0x73, 0x12, 0xF3, 0x0F, 0x5E, 0xC3, 0xF3, 0x0F, 0x59, 0xC2, 0xF3, 0x0F, 0x5C, 0xC2,
			0xF3, 0x0F, 0x58, 0xE0, 0xEB, 0x25, 0xF3, 0x0F, 0x58, 0xC1, 0xB8, 0x00, 0x00, 0x80, 0x3F, 0x66,
			0x0F, 0x6E, 0xD8, 0xF3, 0x0F, 0x5C, 0xC3, 0x0F, 0x57, 0xDB, 0x0F, 0x2F, 0xC3, 0x76, 0x0C, 0xF3,
			0x0F, 0x5E, 0xC1, 0xF3, 0x0F, 0x59, 0xC2, 0xF3, 0x0F, 0x58, 0xE0, 0xF3, 0x0F, 0x59, 0x64, 0x24,
			0x70, 0xB8, 0x00, 0x00, 0x00, 0x3F, 0x66, 0x0F, 0x6E, 0xC8, 0xF3, 0x0F, 0x5D, 0xE1, 0x0F, 0x57,
			0xC9, 0xF3, 0x0F, 0x5F, 0xE1, 0xF3, 0x0F, 0x10, 0x41, 0x18, 0xF3, 0x0F, 0x59, 0xC4, 0xF3, 0x0F,
			0x58, 0x44, 0x24, 0x50, 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x60, 0xF3, 0x0F, 0x10, 0x41, 0x1C, 0xF3,
			0x0F, 0x59, 0xC4, 0xF3, 0x0F, 0x58, 0x44, 0x24, 0x54, 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x64, 0xF3,
			0x0F, 0x10, 0x41, 0x20, 0xF3, 0x0F, 0x59, 0xC4, 0xF3, 0x0F, 0x58, 0x44, 0x24, 0x58, 0xF3, 0x0F,
			0x11, 0x44, 0x24, 0x68, 0x41, 0xFF, 0xCA, 0x0F, 0x85, 0xA3, 0xFE, 0xFF, 0xFF, 0xEB, 0x69, 0xF3,
			0x41, 0x0F, 0x10, 0x00, 0xF3, 0x0F, 0x10, 0x4C, 0x24, 0x50, 0xF3, 0x0F, 0x5C, 0xC8, 0xF3, 0x0F,
			0x59, 0xCA, 0xF3, 0x0F, 0x58, 0xC1, 0xF3, 0x41, 0x0F, 0x11, 0x00, 0xF3, 0x41, 0x0F, 0x10, 0x40,
			0x04, 0xF3, 0x0F, 0x10, 0x4C, 0x24, 0x54, 0xF3, 0x0F, 0x5C, 0xC8, 0xF3, 0x0F, 0x59, 0xCA, 0xF3,
			0x0F, 0x58, 0xC1, 0xB8, 0xCD, 0xCC, 0x4C, 0x3E, 0x66, 0x0F, 0x6E, 0xC8, 0xF3, 0x0F, 0x59, 0xCA,
			0xF3, 0x0F, 0x58, 0xC1, 0xF3, 0x41, 0x0F, 0x11, 0x40, 0x04, 0xF3, 0x41, 0x0F, 0x10, 0x40, 0x08,
			0xF3, 0x0F, 0x10, 0x4C, 0x24, 0x58, 0xF3, 0x0F, 0x5C, 0xC8, 0xF3, 0x0F, 0x59, 0xCA, 0xF3, 0x0F,
			0x58, 0xC1, 0xF3, 0x41, 0x0F, 0x11, 0x40, 0x08, 0x8B, 0x44, 0x24, 0x60, 0x41, 0x89, 0x01, 0x8B,
			0x44, 0x24, 0x64, 0x41, 0x89, 0x41, 0x04, 0x8B, 0x44, 0x24, 0x68, 0x41, 0x89, 0x41, 0x08, 0x8A,
			0x44, 0x24, 0x48, 0x48, 0x83, 0xC4, 0x78, 0xC3,
		};

		inline inject::trampoline::hook_state state {};
		inline std::mutex                     mtx;
		inline bool                           installed = false;

		inline auto install() -> bool
		{
			std::lock_guard g(mtx);
			if (installed) return true;

			uint64_t fn = game::offsets::silent::compute_bullet_bending;
			if (!fn || !ctx::ensure_allocated()) return false;

			if (inject::trampoline::install(
				state, fn, PATCH_SIZE,
				SHELL, sizeof(SHELL),
				{
					{ TRAMP_FIXUP, inject::trampoline::SELF_TRAMPOLINE },
					{ CTX_FIXUP,   ctx::addr                            }
				}))
			{
				installed = true;
				return true;
			}
			return false;
		}

		inline auto uninstall() -> void
		{
			std::lock_guard g(mtx);
			if (!installed) return;
			inject::trampoline::uninstall(state);
			installed = false;
		}

		inline auto restore() -> void { uninstall(); }
	}

namespace skel = features::visuals::skeleton;
	namespace whl  = features::visuals::wheels;
	namespace pred = features::legit::prediction;

	inline game::remote_ptr<game::c_ped> locked_target = nullptr;
	inline game::remote_ptr<game::c_ped> last_target_ped = nullptr;

	struct lead_t
	{
		game::vec3 vel {};
		float      speed    = 0.f;
		float      step_avg = 0.f;
		bool       blend    = false;
	};

	namespace engine
	{
		inline auto aimbot_on() -> bool { return settings::aimbot::enabled(); }
		inline auto silent_on() -> bool { return settings::silent::enabled(); }
		inline auto active()    -> bool { return silent_on(); }

		inline auto fov_x() -> float { return settings::silent::fov_x(); }
		inline auto fov_y() -> float { return settings::silent::fov_y(); }
		inline auto max_distance()       -> float { return settings::silent::max_distance(); }
		inline auto respect_range()      -> bool  { return settings::silent::respect_range(); }
		inline auto target_npcs()        -> bool  { return settings::silent::target_npcs(); }
		inline auto target_dead()        -> bool  { return settings::silent::target_dead(); }
		inline auto target_friend()      -> bool  { return settings::silent::target_friend(); }
		inline auto visible_check()      -> bool  { return settings::silent::visible_check(); }
		inline auto target_lock()        -> bool  { return settings::silent::target_lock(); }
		inline auto prediction()         -> bool  { return settings::silent::prediction(); }
		inline auto hitbox()             -> int   { return settings::silent::hitbox(); }
		inline auto target_wheels()      -> bool  { return settings::silent::target_wheels(); }
		inline auto target_wheels_mode() -> int   { return settings::silent::target_wheels_mode(); }
		inline auto miss_chance()        -> int   { return settings::silent::miss_chance(); }
	}

	inline auto screen_center() -> ImVec2
	{
		auto& io = ImGui::GetIO();
		return { io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f };
	}

	inline auto project(const game::vec3& w, ImVec2& out) -> bool
	{
		bool on = false;
		out = game::c_view_port::world_to_screen_now(w, on);
		return on;
	}

	inline auto bone_for_hitbox(const skel::snapshot& snap, int hitbox, int* out_slot = nullptr) -> game::vec3
	{
		if (out_slot) *out_slot = -1;
		if (!snap.bones_valid) return {};
		const game::vec3* bones = snap.bones_world;

		if (hitbox >= 0 && hitbox <= 3)
		{
			static constexpr int map[] = { skel::BONE_HEAD, skel::BONE_NECK, skel::BONE_SPINE3, skel::BONE_PELVIS };
			if (out_slot) *out_slot = map[hitbox];
			return bones[map[hitbox]];
		}

		const auto& mask = settings::silent::closest_bones();
		auto c = screen_center();
		float best = 1e30f; game::vec3 r {}; int best_slot = -1;
		int n = (std::min)((int)mask.size(), (int)skel::BONE_COUNT);
		bool any_enabled = false;
		for (int b = 0; b < n; b++)
		{
			if (!mask[b]) continue;
			any_enabled = true;
			auto& bp = bones[b];
			if (bp.x == 0.f && bp.y == 0.f && bp.z == 0.f) continue;
			ImVec2 sp; if (!project(bp, sp)) continue;
			float dx = sp.x - c.x, dy = sp.y - c.y;
			float d = dx * dx + dy * dy;
			if (d < best) { best = d; r = bp; best_slot = b; }
		}
		if (best < 1e30f) { if (out_slot) *out_slot = best_slot; return r; }
		if (!any_enabled) { if (out_slot) *out_slot = skel::BONE_HEAD; return bones[skel::BONE_HEAD]; }
		return game::vec3{ 0.f, 0.f, 0.f };
	}

	inline auto in_fov(const ImVec2& sp, const ImVec2& c, float fx, float fy, float& dist_sq) -> bool
	{
		float dx = sp.x - c.x, dy = sp.y - c.y;
		dist_sq = dx * dx + dy * dy;
		return (dx * dx) / (fx * fx) + (dy * dy) / (fy * fy) <= 1.f;
	}

	inline auto point_in_fov(const game::vec3& w, float& dist_sq) -> bool
	{
		dist_sq = 1e30f;
		if (w.x == 0.f && w.y == 0.f && w.z == 0.f) return false;
		ImVec2 sp; if (!project(w, sp)) return false;
		return in_fov(sp, screen_center(), engine::fov_x(), engine::fov_y(), dist_sq);
	}

	inline auto current_vehicle(game::remote_ptr<game::c_ped> ped) -> game::remote_ptr<game::c_vehicle>
	{
		if (!ped || !ped->get_ped_config_flag(pred::CONFIG_FLAG_IN_VEHICLE)) return nullptr;
		return ped->my_vehicle();
	}

	inline auto wheel_slot_health(game::remote_ptr<game::c_vehicle> veh, float out[whl::WHEEL_COUNT]) -> void
	{
		for (int i = 0; i < whl::WHEEL_COUNT; i++) out[i] = -1.f;
		uint32_t wn = veh->wheel_count();
		bool bike = (wn == 2);
		if (wn > 12) wn = 12;
		for (uint32_t i = 0; i < wn; i++)
		{
			auto w = veh->wheel(i); if (!w) continue;
			int slot;
			switch (w->hierarchy_id())
			{
				case 11: slot = bike ? whl::WHEEL_F : whl::WHEEL_LF; break;
				case 12: slot = whl::WHEEL_RF; break;
				case 13: slot = bike ? whl::WHEEL_R : whl::WHEEL_LR; break;
				case 14: slot = whl::WHEEL_RR;  break;
				case 15: slot = whl::WHEEL_LM1; break;
				case 16: slot = whl::WHEEL_RM1; break;
				case 17: slot = whl::WHEEL_LM2; break;
				case 18: slot = whl::WHEEL_RM2; break;
				case 19: slot = whl::WHEEL_LM3; break;
				case 20: slot = whl::WHEEL_RM3; break;
				default: continue;
			}
			out[slot] = w->tire_health();
		}
	}

	inline auto closest_wheel(game::remote_ptr<game::c_vehicle> veh, float& score) -> game::vec3
	{
		score = 1e30f;
		if (!veh) return {};

		const whl::snapshot* found = nullptr;
		for (auto& s : whl::snapshots()) if (s.vehicle == veh) { found = &s; break; }
		if (!found || !found->skel) return {};

		game::vec3 wpos[whl::WHEEL_COUNT] = {};
		bool       wpres[whl::WHEEL_COUNT] = {};
		if (!whl::impl::compute_wheels_world(found->skel, found->indices, wpos, wpres)) return {};

		float radius = 0.35f;
		if (auto mi = veh->model_info()) { float r = mi->wheel_radius(); if (r > 0.05f && r < 2.0f) radius = r; }
		float zoff = radius * 0.7f;

		float health[whl::WHEEL_COUNT];
		wheel_slot_health(veh, health);

		auto c = screen_center();
		float best = 1e30f; game::vec3 r {};
		for (int i = 0; i < whl::WHEEL_COUNT; i++)
		{
			if (!wpres[i] || health[i] <= 0.f) continue;
			auto wp = wpos[i];
			if (wp.x == 0.f && wp.y == 0.f && wp.z == 0.f) continue;
			wp.z -= zoff;
			ImVec2 sp; if (!project(wp, sp)) continue;
			float d; if (!in_fov(sp, c, engine::fov_x(), engine::fov_y(), d)) continue;
			if (d < best) { best = d; r = wp; }
		}
		if (best < 1e30f) { score = best; return r; }
		return {};
	}


	inline auto best_screen_dist(game::remote_ptr<game::c_ped> ped, const skel::snapshot& snap, int hitbox, const ImVec2& c, float fx, float fy, bool wheels) -> float
	{
		float best = 1e30f;

		auto bone = bone_for_hitbox(snap, hitbox);
		if (bone.x != 0.f || bone.y != 0.f || bone.z != 0.f)
		{
			ImVec2 sp;
			if (project(bone, sp))
			{
				float d; if (in_fov(sp, c, fx, fy, d)) best = sqrtf(d);
			}
		}

		if (!wheels) return best;
		auto veh = current_vehicle(ped); if (!veh) return best;

		const whl::snapshot* vs = nullptr;
		for (auto& s : whl::snapshots()) if (s.vehicle == veh) { vs = &s; break; }
		if (!vs || !vs->skel) return best;

		game::vec3 wpos[whl::WHEEL_COUNT] = {};
		bool       wpres[whl::WHEEL_COUNT] = {};
		if (!whl::impl::compute_wheels_world(vs->skel, vs->indices, wpos, wpres)) return best;

		for (int i = 0; i < whl::WHEEL_COUNT; i++)
		{
			if (!wpres[i]) continue;
			auto& wp = wpos[i];
			if (wp.x == 0.f && wp.y == 0.f && wp.z == 0.f) continue;
			ImVec2 wsp; if (!project(wp, wsp)) continue;
			float d; if (in_fov(wsp, c, fx, fy, d)) { float r = sqrtf(d); if (r < best) best = r; }
		}
		return best;
	}

	inline auto find_target(game::remote_ptr<game::c_ped> local, const game::vec3& lpos, float weapon_range) -> const skel::snapshot*
	{
		const float fx = engine::fov_x();
		const float fy = engine::fov_y();
		const float max_dist = engine::max_distance();

		float lim = max_dist;
		if (engine::respect_range() && weapon_range > 0.f && weapon_range < lim) lim = weapon_range;
		const float lim_sq = lim * lim;

		auto c = screen_center();
		const int hitbox = engine::hitbox();
		const bool need_friend  = !engine::target_friend() && friends_data::has_any();
		const bool need_visible = engine::visible_check();
		const skel::snapshot* best = nullptr;
		float best_score = 1e30f;

		for (auto& snap : skel::snapshots())
		{
			auto p = snap.ped;
			if (!p || p == local) continue;
			if (!snap.bones_valid) continue;

			const bool is_npc = snap.cache_valid ? snap.is_npc  : p->is_npc_by_type();
			if (!engine::target_npcs() && is_npc) continue;

			const bool is_dead = snap.cache_valid ? skel::is_down(snap) : p->is_dead();
			if (!engine::target_dead() && is_dead) continue;

			if (need_friend && !is_npc)
			{
				if (snap.cache_valid)
				{
					if (friends_data::is_friend(snap.player_name, snap.netid)) continue;
				}
				else
				{
					std::string nm = game::names::get_player_name(p);
					int         nid = game::names::netid_from_ped(p);
					if (friends_data::is_friend(nm, nid)) continue;
				}
			}

			const game::vec3& pp = snap.cache_valid ? snap.coordinates : snap.bones_world[skel::BONE_PELVIS];
			float dx = pp.x - lpos.x, dy = pp.y - lpos.y, dz = pp.z - lpos.z;
			float d_sq = dx * dx + dy * dy + dz * dz;
			if (d_sq > lim_sq) continue;
			if (need_visible && !skel::is_visible(snap)) continue;

			float s = best_screen_dist(p, snap, hitbox, c, fx, fy, engine::target_wheels());
			if (s >= 1e29f) continue;
			if (s < best_score) { best_score = s; best = &snap; }
		}
		return best;
	}

	inline auto locked_still_valid(game::remote_ptr<game::c_ped> lp, float weapon_range) -> const skel::snapshot*
	{
		if (!lp) return nullptr;

		const skel::snapshot* snap = nullptr;
		for (auto& s : skel::snapshots()) if (s.ped == lp) { snap = &s; break; }
		if (!snap || !snap->bones_valid) return nullptr;

		const bool is_dead = snap->cache_valid ? snap->is_dead : lp->is_dead();
		if (is_dead) return nullptr;
		if (!engine::target_dead() && snap->cache_valid && skel::is_down(*snap)) return nullptr;

		auto local = game::entities::local_player();
		if (!local) return nullptr;

		const game::vec3& pp = snap->cache_valid ? snap->coordinates : snap->bones_world[skel::BONE_PELVIS];
		auto lpos = local->coordinates();
		float dx = pp.x - lpos.x, dy = pp.y - lpos.y, dz = pp.z - lpos.z;
		float d_sq = dx * dx + dy * dy + dz * dz;
		float lim = engine::max_distance();
		if (engine::respect_range() && weapon_range > 0.f && weapon_range < lim) lim = weapon_range;
		float lim_ext = lim * 1.10f;
		if (d_sq > lim_ext * lim_ext) return nullptr;

		float s = best_screen_dist(lp, *snap, engine::hitbox(), screen_center(),
			engine::fov_x(), engine::fov_y(), engine::target_wheels());
		if (s >= 1e29f) return nullptr;

		if (engine::visible_check() && !skel::is_visible(*snap)) return nullptr;
		return snap;
	}

	inline auto compute_target(game::remote_ptr<game::c_ped> local, const game::vec3& lpos, game::vec3& out,
		game::remote_ptr<game::c_ped>* out_ped, uint32_t* out_bone_idx, lead_t* out_lead) -> bool
	{
		if (out_ped)      *out_ped      = nullptr;
		if (out_bone_idx) *out_bone_idx = 0;
		if (out_lead)     *out_lead     = {};

		static uint64_t     weapon_ms    = 0;
		static game::remote_ptr<game::c_ped> weapon_owner = nullptr;
		static float        cached_speed = 0.f;
		static float        cached_range = 0.f;

		const uint64_t weapon_now = (uint64_t)GetTickCount64();
		if (local != weapon_owner || weapon_now - weapon_ms >= 50)
		{
			weapon_ms    = weapon_now;
			weapon_owner = local;
			cached_speed = 0.f;
			cached_range = 0.f;
			if (auto mgr = local->weapon_manager())
				if (auto w = mgr->active_weapon())
					if (auto wi = w->weapon_info())
					{
						cached_range = wi->weapon_range();
						cached_speed = pred::bullet_speed(w, wi);
					}
		}

		float bullet_speed = cached_speed;
		float weapon_range = cached_range;

		const skel::snapshot* target = nullptr;
		if (engine::target_lock() && locked_target)
		{
			target = locked_still_valid(locked_target, weapon_range);
			if (!target) locked_target = nullptr;
		}
		if (!target)
		{
			target = find_target(local, lpos, weapon_range);
			if (target && engine::target_lock()) locked_target = target->ped;
		}
		if (!target) return false;

		bool wheels_on = engine::target_wheels();
		int  mode      = engine::target_wheels_mode();
		int  hitbox    = engine::hitbox();

		game::vec3 wheel_hit{}, hit{};
		float wheel_score = 1e30f;
		if (wheels_on)
			if (auto veh = current_vehicle(target->ped))
				wheel_hit = closest_wheel(veh, wheel_score);
		bool wheel_ok = wheel_hit.x != 0.f || wheel_hit.y != 0.f || wheel_hit.z != 0.f;

		int  bone_slot   = -1;
		bool picked_bone = false;

		if (wheels_on && mode == 0)
		{
			if (!wheel_ok) return false;
			hit = wheel_hit;
		}
		else if (wheels_on && mode == 1)
		{
			auto bone = bone_for_hitbox(*target, hitbox, &bone_slot);
			float bone_score = 1e30f;
			const bool bone_ok = point_in_fov(bone, bone_score);
			if (wheel_ok && wheel_score <= bone_score) hit = wheel_hit;
			else if (bone_ok)                          { hit = bone; picked_bone = true; }
			else if (wheel_ok)                         hit = wheel_hit;
			else return false;
		}
		else
		{
			hit = bone_for_hitbox(*target, hitbox, &bone_slot);
			picked_bone = (hit.x != 0.f || hit.y != 0.f || hit.z != 0.f);
		}

		if (hit.x == 0.f && hit.y == 0.f && hit.z == 0.f) return false;
		{
			float d;
			if (!point_in_fov(hit, d)) return false;
		}
		out = hit;

		if (engine::prediction() && !settings::silent::magic_bullet() && bullet_speed > 0.f)
		{
			static game::remote_ptr<game::c_ped>                          motion_ped = nullptr;
			static std::chrono::steady_clock::time_point motion_at {};
			static game::vec3                            motion_vel {};
			static pred::frame_t                         motion_frame {};

			const auto motion_now = std::chrono::steady_clock::now();
			if (target->ped != motion_ped || motion_now - motion_at >= std::chrono::milliseconds(4))
			{
				motion_ped   = target->ped;
				motion_at    = motion_now;
				motion_vel   = pred::target_velocity(target->ped);
				motion_frame = pred::frame();
			}

			const float radius = picked_bone ? pred::bone_radius(bone_slot) : 0.3f;
			const bool  blend  = pred::blend_allowed(lpos, hit, motion_vel, motion_frame.avg, radius);
			out = pred::lead_point(lpos, hit, motion_vel, bullet_speed, motion_frame, blend);

			if (out_lead)
			{
				out_lead->vel      = motion_vel;
				out_lead->speed    = bullet_speed;
				out_lead->step_avg = motion_frame.avg;
				out_lead->blend    = blend;
			}
		}

		if (picked_bone && bone_slot >= 0 && bone_slot < skel::BONE_COUNT)
		{
			if (out_ped)      *out_ped      = target->ped;
			if (out_bone_idx) *out_bone_idx = target->indices[bone_slot];
		}

		silent_aim_data::set(out.x, out.y, out.z, true, true, (uint64_t)target->ped);
		last_target_ped = target->ped;
		return true;
	}

	inline auto render() -> void
	{
		const bool silent_visible = settings::silent::checkbox_on();
		const bool aimbot_visible = settings::aimbot::checkbox_on();
		if (!silent_visible && !aimbot_visible) return;

		auto c  = screen_center();
		auto fg = ImGui::GetForegroundDrawList();

		if (silent_visible && settings::silent::show_fov())
		{
			float* fc = settings::silent::fov_color();
			fg->AddEllipse(c, { settings::silent::fov_x(), settings::silent::fov_y() },
				ImGui::GetColorU32({ fc[0], fc[1], fc[2], fc[3] }), 0.f, 96, 1.f);
		}

		if (aimbot_visible && settings::aimbot::show_fov())
		{
			float* ac = settings::aimbot::fov_color();
			fg->AddEllipse(c, { settings::aimbot::fov_x(), settings::aimbot::fov_y() },
				ImGui::GetColorU32({ ac[0], ac[1], ac[2], ac[3] }), 0.f, 96, 1.f);
		}

		if (aimbot_visible && settings::aimbot::show_line())
		{
			auto [act, hit] = features::legit::aim_mover::snapshot();
			if (act)
			{
				ImVec2 ep; if (project(hit, ep))
				{
					float* lc = settings::aimbot::line_color();
					const ImVec4 base { lc[0], lc[1], lc[2], lc[3] };
					const ImU32  col  = ImGui::GetColorU32(base);
					const ImU32  shd  = ImGui::GetColorU32({ 0.f, 0.f, 0.f, base.w * 0.5f });

					const float dx  = ep.x - c.x, dy = ep.y - c.y;
					const float len = sqrtf(dx * dx + dy * dy);
					if (len > 1.f)
					{
						const float  ux = dx / len, uy = dy / len;
						const float  gap = ImMin(18.f, len * 0.3f);
						const ImVec2 a { c.x + ux * gap, c.y + uy * gap };

						fg->AddLine(a, ep, shd, 3.4f);

						constexpr int segs = 24;
						for (int i = 0; i < segs; i++)
						{
							const float t0 = (float)i / segs, t1 = (float)(i + 1) / segs;
							const ImVec2 p0 { a.x + (ep.x - a.x) * t0, a.y + (ep.y - a.y) * t0 };
							const ImVec2 p1 { a.x + (ep.x - a.x) * t1, a.y + (ep.y - a.y) * t1 };
							fg->AddLine(p0, p1, ImGui::GetColorU32({ base.x, base.y, base.z, base.w * (0.3f + 0.7f * t1) }), 1.f + 1.4f * t1);
						}

						const float  d = 6.f;
						const ImVec2 dm[4] = { { ep.x, ep.y - d }, { ep.x + d, ep.y }, { ep.x, ep.y + d }, { ep.x - d, ep.y } };
						fg->AddPolyline(dm, 4, shd, ImDrawFlags_Closed, 3.2f);
						fg->AddPolyline(dm, 4, col, ImDrawFlags_Closed, 1.6f);
						fg->AddCircleFilled(ep, 1.8f, col, 12);
					}
				}
			}
		}

		if (!silent_visible || !settings::silent::aim_line()) return;
		auto snap = silent_aim_data::snapshot();
		if (!snap.has_target) return;

		ImVec2 sp; if (!project({ snap.target_x, snap.target_y, snap.target_z }, sp)) return;

		float* col = settings::silent::aim_line_color();
		ImVec4 base(col[0], col[1], col[2], col[3]);
		ImU32 c1     = ImGui::GetColorU32(base);
		ImU32 shadow = ImGui::GetColorU32({ 0.f, 0.f, 0.f, base.w * 0.55f });

		fg->AddLine(c, sp, shadow, 3.2f);
		constexpr int segs = 28;
		for (int i = 0; i < segs; i++)
		{
			float t0 = (float)i / segs, t1 = (float)(i + 1) / segs;
			ImVec2 a { c.x + (sp.x - c.x) * t0, c.y + (sp.y - c.y) * t0 };
			ImVec2 b { c.x + (sp.x - c.x) * t1, c.y + (sp.y - c.y) * t1 };
			fg->AddLine(a, b, ImGui::GetColorU32({ base.x, base.y, base.z, base.w * t1 }), 1.6f);
		}
		fg->AddCircle(sp, 7.f, ImGui::GetColorU32({ 0.f, 0.f, 0.f, base.w * 0.6f }), 32, 2.6f);
		fg->AddCircle(sp, 7.f, c1, 32, 1.4f);
		fg->AddCircleFilled(sp, 2.5f, c1, 16);
	}

	inline int      tick_miss_ctr    = 0;
	inline bool     tick_installed   = false;
	inline uint64_t install_retry_ms = 0;
	inline uint64_t last_ok_ms       = 0;
	inline uint64_t last_ok_target   = 0;

	constexpr uint64_t GRACE_MS = 80;

	inline uint64_t spoof_target_ped = 0;
	inline uint64_t spoof_seen_ms    = 0;
	inline bool     spoof_live       = false;
	constexpr uint64_t SPOOF_LINGER_MS      = 1500;
	constexpr uint64_t SPOOF_DEAD_LINGER_MS = 300;
	constexpr uint64_t FREE_AIM_PERIOD_MS   = 2000;
	constexpr uint64_t FREE_AIM_PULSE_MS    = 60;

	inline auto pulse_free_aiming(uint64_t now) -> void
	{
		if (!spoof_live) return;
		aim_spoof::set_free_aiming((now % FREE_AIM_PERIOD_MS) < FREE_AIM_PULSE_MS);
	}

	inline auto ped_down(uint64_t ped) -> bool
	{
		if (!ped) return true;
		for (auto& s : skel::snapshots())
			if ((uint64_t)s.ped == ped)
				return s.cache_valid && skel::is_down(s);
		return true;
	}

	inline auto push_spoof_target(game::remote_ptr<game::c_ped> local, game::remote_ptr<game::c_ped> ped, uint64_t now) -> void
	{
		aim_spoof::set_target((uint64_t)local, (uint64_t)ped, now);
		spoof_target_ped = (uint64_t)ped;
		spoof_seen_ms    = now;
		spoof_live       = true;
	}

	inline auto spoof_expire(uint64_t now, bool force) -> void
	{
		if (!spoof_live) return;
		if (!force)
		{
			const uint64_t limit = ped_down(spoof_target_ped) ? SPOOF_DEAD_LINGER_MS : SPOOF_LINGER_MS;
			if (now - spoof_seen_ms < limit) return;
		}
		spoof_live       = false;
		spoof_target_ped = 0;
		aim_spoof::clear();
	}

	inline auto drop_target() -> void
	{
		ctx::clear();
		silent_aim_data::clear();
		locked_target   = nullptr;
		last_target_ped = nullptr;
		last_ok_target  = 0;
	}

	inline auto grace_alive(uint64_t packed) -> bool
	{
		auto ped = (game::remote_ptr<game::c_ped>)(packed & ctx::PED_MASK);
		for (auto& s : skel::snapshots())
		{
			if (s.ped != ped) continue;
			if (!s.bones_valid) return false;
			if (!engine::target_dead() && s.cache_valid && skel::is_down(s)) return false;

			return best_screen_dist(ped, s, engine::hitbox(), screen_center(),
				engine::fov_x(), engine::fov_y(), engine::target_wheels()) < 1e29f;
		}
		return false;
	}

	inline auto tick() -> void
	{
		const bool box_on      = settings::silent::checkbox_on();
		const bool want_silent = box_on && engine::silent_on();

		if (!box_on)
		{
			spoof_expire(0, true);
			aim_spoof::uninstall();
			if (tick_installed || hook::installed)
			{
				drop_target();
				tick_installed = false;
				hook::uninstall();
			}
			return;
		}

		if (!hook::installed)
		{
			const uint64_t now = (uint64_t)GetTickCount64();
			if (install_retry_ms && now - install_retry_ms < 1000) return;
			install_retry_ms = now;
			if (!hook::install()) return;
		}

		aim_spoof::install();

		tick_installed = want_silent;

		if (!want_silent)
		{
			if (ctx::sent_target || last_ok_target || last_target_ped) drop_target();
			const uint64_t now_idle = (uint64_t)GetTickCount64();
			spoof_expire(now_idle, false);
			pulse_free_aiming(now_idle);
			return;
		}

		bool         active     = false;
		bool         miss       = false;
		game::vec3   fp{};
		lead_t       lead{};
		game::remote_ptr<game::c_ped> target_ped = nullptr;
		uint32_t     bone_idx   = 0;

		game::remote_ptr<game::c_ped> lp = game::entities::local_player();
		if (lp)
		{
			int mc = engine::miss_chance();
			if (mc > 0) { tick_miss_ctr = (tick_miss_ctr + 1) % 100; miss = tick_miss_ctr < mc; }
			if (!miss) active = compute_target(lp, lp->coordinates(), fp, &target_ped, &bone_idx, &lead);
		}

		const uint64_t now = (uint64_t)GetTickCount64();

		if (active)
		{
			if (target_ped && bone_idx)
			{
				ctx::params_t p{};
				p.push        = settings::silent::magic_bullet() ? 1.0f : 0.0f;
				p.speed       = lead.speed;
				p.vel[0]      = lead.vel.x;
				p.vel[1]      = lead.vel.y;
				p.vel[2]      = lead.vel.z;
				p.step_avg    = lead.step_avg;
				p.dt_ptr      = pred::step_ptr();
				p.margin_base = lead.blend ? pred::MARGIN_BASE : 0.f;
				p.margin_step = lead.blend ? pred::MARGIN_STEP : 0.f;

				const uint64_t packed = ctx::pack((uint64_t)target_ped, bone_idx);
				ctx::set_local((uint64_t)lp);
				ctx::set_params(p);
				ctx::set_target(packed);

				last_ok_ms     = now;
				last_ok_target = packed;

				if (!ped_down((uint64_t)target_ped))
				{
					push_spoof_target(lp, target_ped, now);
				}
			}
			else
			{
				ctx::clear();
				last_ok_target = 0;
			}
			spoof_expire(now, false);
			pulse_free_aiming(now);
			return;
		}

		spoof_expire(now, false);
		pulse_free_aiming(now);

		if (!miss && lp && last_ok_target && now - last_ok_ms < GRACE_MS && grace_alive(last_ok_target))
			return;

		drop_target();
	}

}
