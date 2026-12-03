#pragma once

namespace features::legit::trigger
{
	namespace skel = features::visuals::skeleton;
	using steady = std::chrono::steady_clock;

	constexpr int      HOLD_MS           = 34;
	constexpr int      GAP_MS            = 18;
	constexpr int      LOSE_GRACE_MS     = 30;
	constexpr int      WEAPON_REFRESH_MS = 250;

	constexpr uint32_t ENTITY_TYPE             = 0x28;
	constexpr uint8_t  ENTITY_TYPE_PED         = 4;
	constexpr uint32_t TIME_BETWEEN_SHOTS      = 0x13C;
	constexpr uint32_t FLAGS_BEFORE_SPECS      = 0x18;
	constexpr uint32_t FLAG_ONE_SHOT_PER_PRESS = 37;

	constexpr float HEAD_RADIUS  = 0.10f;
	constexpr float TORSO_RADIUS = 0.16f;
	constexpr float LIMB_RADIUS  = 0.065f;
	constexpr float POINT_RADIUS = 0.09f;
	constexpr float MIN_PIXELS   = 1.5f;

	constexpr float LATENCY_FRAMES = 2.f;
	constexpr float DEFAULT_STEP   = 1.f / 60.f;
	constexpr int   VEL_SAMPLE_MS  = 8;
	constexpr int   VEL_RESET_MS   = 120;
	constexpr float VEL_SMOOTH     = 0.5f;

	struct aim_t
	{
		game::remote_ptr<game::c_ped> ped   = nullptr;
		bool         exact = false;
	};

	inline std::atomic<bool>  g_pressed { false };
	inline bool               g_holding = false;
	inline game::remote_ptr<game::c_ped>       g_target  = nullptr;
	inline steady::time_point g_acquired_at;
	inline steady::time_point g_press_at;
	inline steady::time_point g_release_at;
	inline steady::time_point g_seen_at;
	inline steady::time_point g_weapon_at;
	inline int                g_active_delay_ms = 0;
	inline int                g_shots_fired     = 0;
	inline bool               g_one_shot        = false;
	inline float              g_shot_time       = 0.f;
	inline uint64_t           g_typed_entity    = 0;
	inline bool               g_typed_is_ped    = false;

	struct motion_t
	{
		game::remote_ptr<game::c_ped>       ped  = nullptr;
		ImVec2             last {};
		ImVec2             vel  {};
		steady::time_point at   {};
		bool               have = false;
	};
	inline motion_t g_motion;

	struct proj_t
	{
		ImVec2 screen[skel::BONE_COUNT];
		bool   valid[skel::BONE_COUNT] = {};
		float  ppm = 0.f;
	};

	inline auto elapsed_ms(steady::time_point now, steady::time_point since) -> long long
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(now - since).count();
	}

	inline auto random_delay(int lo, int hi) -> int
	{
		if (lo > hi) std::swap(lo, hi);
		if (lo == hi) return lo;
		static std::mt19937 rng{ std::random_device{}() };
		return std::uniform_int_distribution<int>(lo, hi)(rng);
	}

	inline auto roll_delay() -> int
	{
		if (settings::trigger::random_delay_enabled())
			return random_delay(settings::trigger::delay_min(), settings::trigger::delay_max());
		return settings::trigger::delay();
	}

	inline auto send_left(bool down) -> bool
	{
		if (down && (import::call::get_async_key_state(VK_LBUTTON) & 0x8000) != 0)
			return false;

		INPUT in{};
		in.type = INPUT_MOUSE;
		in.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
		import::call::send_input(1, &in, sizeof(INPUT));
		return true;
	}

	inline auto do_release(steady::time_point now) -> void
	{
		if (g_pressed.exchange(false))
		{
			send_left(false);
			g_release_at = now;
		}
	}

	inline auto reset_all(steady::time_point now) -> void
	{
		do_release(now);
		g_target      = nullptr;
		g_shots_fired = 0;
	}

	inline auto is_ped(uint64_t entity) -> bool
	{
		if (entity != g_typed_entity)
		{
			g_typed_entity = entity;
			g_typed_is_ped = memory::read<uint8_t>(entity + ENTITY_TYPE) == ENTITY_TYPE_PED;
		}
		return g_typed_is_ped;
	}

	inline auto read_aim(game::remote_ptr<game::c_ped> local) -> aim_t
	{
		const uint32_t first  = game::offsets::ped::aim_target;
		const uint32_t second = game::offsets::ped::aim_ragdoll;

		uint64_t slots[4] = {};
		if (second < first || second - first > sizeof(slots) - sizeof(uint64_t)) return {};

		auto info = local->player_info();
		if (!info) return {};

		const size_t span = (size_t)(second - first) + sizeof(uint64_t);
		if (!memory::patch::safe_read((uint64_t)info + first, (uint8_t*)slots, span)) return {};

		uint64_t ragdoll = 0;
		memcpy(&ragdoll, (uint8_t*)slots + (second - first), sizeof(ragdoll));
		const uint64_t target = slots[0];

		if (game::is_valid_ptr(ragdoll) && is_ped(ragdoll)) return { (game::remote_ptr<game::c_ped>)ragdoll, true };
		if (game::is_valid_ptr(target)  && is_ped(target))  return { (game::remote_ptr<game::c_ped>)target, false };
		return {};
	}

	inline auto find_snap(game::remote_ptr<game::c_ped> target) -> const skel::snapshot*
	{
		for (auto& s : skel::snapshots())
			if (s.ped == target) return &s;
		return nullptr;
	}

	inline auto local_in_vehicle(game::remote_ptr<game::c_ped> local) -> bool
	{
		uint32_t dw = memory::read<uint32_t>((uint64_t)local + 0x1448);
		return (dw & (1u << 30)) != 0;
	}

	inline auto is_zero(const game::vec3& v) -> bool
	{
		return v.x == 0.f && v.y == 0.f && v.z == 0.f;
	}

	inline auto segment_distance(const ImVec2& a, const ImVec2& b, const ImVec2& p) -> float
	{
		const float lx = b.x - a.x, ly = b.y - a.y;
		const float len_sq = lx * lx + ly * ly;

		float t = 0.f;
		if (len_sq > 0.001f)
		{
			t = ((p.x - a.x) * lx + (p.y - a.y) * ly) / len_sq;
			if (t < 0.f) t = 0.f;
			if (t > 1.f) t = 1.f;
		}

		const float dx = p.x - (a.x + lx * t), dy = p.y - (a.y + ly * t);
		return sqrtf(dx * dx + dy * dy);
	}

	inline auto bone_radius(int a, int b) -> float
	{
		if (a == skel::BONE_NECK   && b == skel::BONE_SPINE3) return TORSO_RADIUS;
		if (a == skel::BONE_SPINE3 && b == skel::BONE_PELVIS) return TORSO_RADIUS;
		return LIMB_RADIUS;
	}

	inline auto project(const skel::snapshot* snap, proj_t& out) -> bool
	{
		if (!snap || !snap->bones_valid) return false;

		for (int i = 0; i < skel::BONE_COUNT; i++)
		{
			const game::vec3& w = snap->bones_world[i];
			if (is_zero(w)) continue;
			bool ok = false;
			out.screen[i] = game::c_view_port::world_to_screen_now(w, ok);
			out.valid[i]  = ok;
		}

		if (!out.valid[skel::BONE_HEAD]) return false;

		out.ppm = 0.f;
		for (int i = 0; i < skel::connection_count; i++)
		{
			const int a = skel::connections[i].a, b = skel::connections[i].b;
			if (!out.valid[a] || !out.valid[b]) continue;

			const game::vec3& wa = snap->bones_world[a];
			const game::vec3& wb = snap->bones_world[b];
			const float wx = wb.x - wa.x, wy = wb.y - wa.y, wz = wb.z - wa.z;
			const float world = sqrtf(wx * wx + wy * wy + wz * wz);
			if (world < 0.05f) continue;

			const float sx = out.screen[b].x - out.screen[a].x, sy = out.screen[b].y - out.screen[a].y;
			const float ratio = sqrtf(sx * sx + sy * sy) / world;
			if (ratio > out.ppm) out.ppm = ratio;
		}
		return out.ppm > 0.f;
	}

	inline auto reach(const proj_t& p, float radius) -> float
	{
		const float px = radius * p.ppm;
		return px < MIN_PIXELS ? MIN_PIXELS : px;
	}

	inline auto point_on_bones(const proj_t& p, const ImVec2& at, bool head_only) -> bool
	{
		ImVec2 crown = p.screen[skel::BONE_HEAD];
		if (p.valid[skel::BONE_NECK])
		{
			crown.x += p.screen[skel::BONE_HEAD].x - p.screen[skel::BONE_NECK].x;
			crown.y += p.screen[skel::BONE_HEAD].y - p.screen[skel::BONE_NECK].y;
		}
		if (segment_distance(p.screen[skel::BONE_HEAD], crown, at) <= reach(p, HEAD_RADIUS)) return true;
		if (head_only) return false;

		for (int i = 0; i < skel::connection_count; i++)
		{
			const int a = skel::connections[i].a, b = skel::connections[i].b;
			if (!p.valid[a] || !p.valid[b]) continue;
			if (segment_distance(p.screen[a], p.screen[b], at) <= reach(p, bone_radius(a, b))) return true;
		}
		return false;
	}

	inline auto update_motion(game::remote_ptr<game::c_ped> ped, const proj_t& p, steady::time_point now) -> void
	{
		const ImVec2 ref = p.valid[skel::BONE_SPINE3] ? p.screen[skel::BONE_SPINE3] : p.screen[skel::BONE_HEAD];

		if (g_motion.ped != ped || !g_motion.have || elapsed_ms(now, g_motion.at) > VEL_RESET_MS)
		{
			g_motion      = {};
			g_motion.ped  = ped;
			g_motion.last = ref;
			g_motion.at   = now;
			g_motion.have = true;
			return;
		}

		const long long ms = elapsed_ms(now, g_motion.at);
		if (ms < VEL_SAMPLE_MS) return;

		const float  dt   = (float)ms * 0.001f;
		const ImVec2 inst { (ref.x - g_motion.last.x) / dt, (ref.y - g_motion.last.y) / dt };
		g_motion.vel.x += (inst.x - g_motion.vel.x) * VEL_SMOOTH;
		g_motion.vel.y += (inst.y - g_motion.vel.y) * VEL_SMOOTH;
		g_motion.last  = ref;
		g_motion.at    = now;
	}

	inline auto shot_latency() -> float
	{
		const auto f    = prediction::frame();
		const float step = f.avg > 0.f ? f.avg : DEFAULT_STEP;
		return step * LATENCY_FRAMES;
	}

	inline auto aimbot_point(game::remote_ptr<game::c_ped> ped, ImVec2& out) -> int
	{
		if (!settings::aimbot::enabled()) return 0;

		const auto [active, hit] = aim_mover::snapshot();
		if (!active || is_zero(hit)) return 0;
		if (aim_mover::shared_target_ped.load(std::memory_order_relaxed) != (uint64_t)ped) return 1;

		bool on = false;
		out = game::c_view_port::world_to_screen_now(hit, on);
		return on ? 2 : 1;
	}

	inline auto crosshair_on_target(game::remote_ptr<game::c_ped> ped, const skel::snapshot* snap, bool exact, bool head_only, steady::time_point now) -> bool
	{
		ImVec2 aim_at {};
		const int ab = aimbot_point(ped, aim_at);
		if (ab == 1) return false;

		proj_t p;
		if (!project(snap, p)) return exact && !head_only && ab == 0 && !snap;

		update_motion(ped, p, now);

		const ImVec2 center { overlay::utils::overlay_size.x * 0.5f, overlay::utils::overlay_size.y * 0.5f };
		const float  lat    = shot_latency();
		const ImVec2 ahead  { center.x - g_motion.vel.x * lat, center.y - g_motion.vel.y * lat };

		if (ab == 2)
		{
			const float r = reach(p, POINT_RADIUS);
			const float dx = center.x - aim_at.x, dy = center.y - aim_at.y;
			const float ax = ahead.x  - aim_at.x, ay = ahead.y  - aim_at.y;
			return dx * dx + dy * dy <= r * r && ax * ax + ay * ay <= r * r;
		}

		return point_on_bones(p, center, head_only) && point_on_bones(p, ahead, head_only);
	}

	inline auto passes_filters(game::remote_ptr<game::c_ped> local, game::remote_ptr<game::c_ped> target, const skel::snapshot* snap, bool exact) -> bool
	{
		if (!target || target == local) return false;

		const bool have_cache = snap && snap->cache_valid;

		if (!settings::trigger::target_dead() && (have_cache ? skel::is_down(*snap) : target->is_dead())) return false;

		const bool is_npc = have_cache ? snap->is_npc : target->is_npc_by_type();
		if (!settings::trigger::target_npcs() && is_npc) return false;

		const bool invis = have_cache ? snap->invisible_cheat : target->is_invisible_cheat();
		if (!settings::trigger::target_admins() && !is_npc && invis) return false;

		if (!exact && settings::trigger::visible_check())
		{
			const bool visible = snap ? snap->visible : game::vis::stable(target, 100);
			if (!visible) return false;
		}

		if (!settings::trigger::target_friend() && !is_npc && friends_data::has_any())
		{
			const std::string& nm  = have_cache ? snap->player_name : game::names::get_player_name(target);
			int                nid = have_cache ? snap->netid       : game::names::netid_from_ped(target);
			if (friends_data::is_friend(nm, nid)) return false;
		}

		float max_dist = settings::trigger::max_distance();
		auto lp = local->coordinates();
		game::vec3 tp;
		if (have_cache)                     tp = snap->coordinates;
		else if (snap && snap->bones_valid) tp = snap->bones_world[skel::BONE_PELVIS];
		else                                tp = target->coordinates();
		float dx = tp.x - lp.x, dy = tp.y - lp.y, dz = tp.z - lp.z;
		float d_sq = dx * dx + dy * dy + dz * dz;
		if (d_sq > max_dist * max_dist) return false;

		if (settings::trigger::respect_range())
		{
			float weapon_range = 0.f;
			if (auto mgr = local->weapon_manager())
				if (auto w = mgr->active_weapon())
					if (auto wi = w->weapon_info())
						weapon_range = wi->weapon_range();
			if (weapon_range > 0.f && d_sq > weapon_range * weapon_range) return false;
		}

		float speed_cap = settings::trigger::max_target_speed();
		if (speed_cap > 0.f)
		{
			auto v = target->velocity();
			float vsq = v.x * v.x + v.y * v.y + v.z * v.z;
			if (vsq > speed_cap * speed_cap) return false;
		}

		return true;
	}

	inline auto refresh_weapon(game::remote_ptr<game::c_ped> local, steady::time_point now) -> void
	{
		if (elapsed_ms(now, g_weapon_at) < WEAPON_REFRESH_MS) return;
		g_weapon_at = now;

		g_one_shot  = false;
		g_shot_time = 0.f;

		auto mgr = local->weapon_manager();
		if (!mgr) return;
		auto weapon = mgr->active_weapon();
		if (!weapon) return;
		auto info = weapon->weapon_info();
		if (!info) return;

		const float shot_time = memory::read<float>((uint64_t)info + TIME_BETWEEN_SHOTS);
		if (shot_time > 0.f && shot_time < 5.f) g_shot_time = shot_time;

		const uint64_t flags = (uint64_t)info + game::offsets::tint::specs - FLAGS_BEFORE_SPECS;
		const uint32_t word  = memory::read<uint32_t>(flags + (FLAG_ONE_SHOT_PER_PRESS >> 5) * 4u);
		g_one_shot = (word & (1u << (FLAG_ONE_SHOT_PER_PRESS & 31u))) != 0;
	}

	inline auto crosshair_sane(game::remote_ptr<game::c_ped> local) -> bool
	{
		const uint64_t fpc = aim_mover::follow_ped_cam();
		if (!fpc) return true;
		return aim_mover::crosshair_is_sane(local, aim_mover::crosshair_position(fpc));
	}

	inline auto tick_impl() -> void
	{
		const auto now = steady::now();

		if (g_pressed.load() && !g_holding && elapsed_ms(now, g_press_at) >= HOLD_MS)
			do_release(now);

		if (!settings::trigger::enabled())                                                                { reset_all(now); return; }
		if (overlay::utils::menu_opened)                                                                  { reset_all(now); return; }
		if (globals::def::foreground_window.load(std::memory_order_relaxed) != globals::def::game_window) { reset_all(now); return; }

		auto local = game::entities::local_player();
		if (!local)                                                          { reset_all(now); return; }
		if (settings::trigger::skip_in_vehicle() && local_in_vehicle(local)) { reset_all(now); return; }

		refresh_weapon(local, now);

		const bool  head_only = settings::trigger::head_only();
		const aim_t aim       = read_aim(local);
		const auto snap      = aim.ped ? find_snap(aim.ped) : nullptr;

		bool eligible = aim.ped && passes_filters(local, aim.ped, snap, aim.exact);
		if (eligible)
			eligible = crosshair_on_target(aim.ped, snap, aim.exact, head_only, now);

		if (!eligible)
		{
			if (elapsed_ms(now, g_seen_at) < LOSE_GRACE_MS) return;

			if (g_pressed.load())
			{
				if (elapsed_ms(now, g_press_at) >= HOLD_MS) do_release(now);
				return;
			}

			g_target      = nullptr;
			g_shots_fired = 0;
			return;
		}

		g_seen_at = now;

		if (aim.ped != g_target)
		{
			g_target          = aim.ped;
			g_acquired_at     = now;
			g_active_delay_ms = roll_delay();
			g_shots_fired     = 0;
			if (g_active_delay_ms > 0) do_release(now);
		}

		if (g_active_delay_ms > 0 && elapsed_ms(now, g_acquired_at) < (long long)g_active_delay_ms) return;

		const bool tap  = settings::trigger::fire_mode() == 1;
		const bool hold = !tap && !g_one_shot;
		const int  cap  = settings::trigger::shot_count();

		if (g_pressed.load())
		{
			if (g_holding && cap > 0 && g_shot_time > 0.f)
			{
				const float held  = (float)elapsed_ms(now, g_press_at) * 0.001f;
				const int   shots = 1 + (int)(held / g_shot_time);
				if (shots >= cap && elapsed_ms(now, g_press_at) >= HOLD_MS)
				{
					do_release(now);
					g_shots_fired = cap;
				}
			}
			return;
		}

		if (cap > 0 && g_shots_fired >= cap) return;

		if (g_shots_fired > 0 && !hold)
		{
			const int cycle = tap ? settings::trigger::shot_interval() : (int)(g_shot_time * 1000.f);
			int gap = cycle - HOLD_MS;
			if (gap < GAP_MS) gap = GAP_MS;
			if (elapsed_ms(now, g_release_at) < (long long)gap) return;
		}

		if (!crosshair_sane(local)) return;

		if (send_left(true))
		{
			g_pressed.store(true);
			g_holding  = hold;
			g_press_at = now;
			g_shots_fired++;
		}
	}

	inline auto tick() -> void
	{
		TITAN_SEH_TRY { tick_impl(); }
		TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) { }
	}
}
