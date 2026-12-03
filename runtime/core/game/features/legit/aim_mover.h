#pragma once

namespace features::legit::aim_mover
{
	namespace skel = features::visuals::skeleton;

	inline auto follow_ped_cam() -> uint64_t
	{
		uint64_t global = game::offsets::funcs::cam_director_addr;
		if (!global) return 0;

		uint64_t director = memory::read<uint64_t>(global);
		if (!game::is_valid_ptr(director)) return 0;

		uint64_t fpc = memory::read<uint64_t>(director + game::offsets::cam::follow_ped_off);
		if (!game::is_valid_ptr(fpc)) return 0;

		return fpc;
	}

	inline auto local_in_vehicle(game::remote_ptr<game::c_ped> local) -> bool
	{
		if (!local) return false;
		uint32_t flags = memory::read<uint32_t>((uint64_t)local + 0x1448);
		return (flags & (1u << 30)) != 0;
	}

	inline auto unlock_vehicle_aim(uint64_t fpc) -> void
	{
		if (!fpc) return;
		uint64_t cam_follow_vehicle = memory::read<uint64_t>(fpc + 0x10);
		if (!game::is_valid_ptr(cam_follow_vehicle)) return;
		float marker = memory::read<float>(cam_follow_vehicle + 0x2AC);
		if (marker == -2.f)
		{
			memory::write<float>(cam_follow_vehicle + 0x2AC, 0.f);
			memory::write<float>(cam_follow_vehicle + 0x2C0, 111.f);
			memory::write<float>(cam_follow_vehicle + 0x2C4, 111.f);
		}
	}

	inline auto crosshair_position(uint64_t fpc) -> game::vec3
	{
		return memory::read<game::vec3>(fpc + 0x60);
	}

	inline auto crosshair_is_sane(game::remote_ptr<game::c_ped> local, const game::vec3& crosshair) -> bool
	{
		if (!local) return false;
		auto pp = local->coordinates();
		float dx = crosshair.x - pp.x;
		float dy = crosshair.y - pp.y;
		float dz = crosshair.z - pp.z;
		float dist_sq = dx * dx + dy * dy + dz * dz;
		return dist_sq >= 0.5f * 0.5f;
	}

	inline auto is_first_person(uint64_t fpc, game::remote_ptr<game::c_ped> local) -> bool
	{
		bool is_first_person = true;

		if (fpc && local)
		{
			auto cam_pos = memory::read<game::vec3>(fpc + game::offsets::cam::cam_pos_off);
			if (!(cam_pos.x == 0.f && cam_pos.y == 0.f && cam_pos.z == 0.f))
			{
				auto ped_pos = local->coordinates();
				float dx = cam_pos.x - ped_pos.x;
				float dy = cam_pos.y - ped_pos.y;
				float dz = cam_pos.z - ped_pos.z;
				float dist_sq = dx * dx + dy * dy + dz * dz;
				const float fp_on_foot_sq  = 2.35f * 2.35f;
				const float fp_vehicle_sq  = 4.25f * 4.25f;
				float threshold_sq = local_in_vehicle(local) ? fp_vehicle_sq : fp_on_foot_sq;
				is_first_person = dist_sq >= threshold_sq;
			}
		}

		return is_first_person;
	}

	inline auto write_view_dir(uint64_t fpc, const game::vec3& final_dir, const game::vec3& old_view, bool first_person) -> void
	{
		const uint64_t a = fpc + game::offsets::cam::view_angles_off;
		const uint64_t b = fpc + 0x3D0;

		memory::write<game::vec3>(a, final_dir);

		if (first_person) return;

		auto cur_tp = memory::read<game::vec3>(b);
		float fix_z = old_view.z - cur_tp.z;

		game::vec3 tp = final_dir;
		tp.z = final_dir.z - fix_z;

		memory::write<game::vec3>(b, tp);
	}

	inline auto direction_to(const game::vec3& from, const game::vec3& to) -> game::vec3
	{
		game::vec3 d{ to.x - from.x, to.y - from.y, to.z - from.z };
		float len = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
		if (len < 0.0001f) return { 0, 0, 0 };
		return { d.x / len, d.y / len, d.z / len };
	}

	inline auto dir_to_yaw_pitch(const game::vec3& d, float& yaw, float& pitch) -> void
	{
		const float horiz = sqrtf(d.x * d.x + d.y * d.y);
		yaw   = atan2f(-d.x, d.y);
		pitch = atan2f(d.z, horiz);
	}

	inline auto yaw_pitch_to_dir(float yaw, float pitch) -> game::vec3
	{
		float cp = cosf(pitch), sp = sinf(pitch);
		float cy = cosf(yaw),   sy = sinf(yaw);
		return { -sy * cp, cy * cp, sp };
	}

	inline auto wrap_pi(float a) -> float
	{
		const float pi = 3.14159265358979f;
		while (a >  pi) a -= 2.f * pi;
		while (a < -pi) a += 2.f * pi;
		return a;
	}

	inline auto smooth_rate(int smooth_val) -> float
	{
		float sv = (smooth_val < 1) ? 1.f : (smooth_val > 100 ? 100.f : (float)smooth_val);
		float user = (float)settings::aimbot::smooth_factor() * 0.01f;
		return (230.f / sv) * user;
	}

	inline game::remote_ptr<game::c_ped> style_track_ped = nullptr;
	inline float        style_initial_ang = 1.f;

	inline auto style_progress(game::remote_ptr<game::c_ped> tgt, float ang) -> float
	{
		if (!tgt) { style_track_ped = nullptr; return 0.f; }
		if (tgt != style_track_ped)
		{
			style_track_ped   = tgt;
			style_initial_ang = (ang > 0.005f) ? ang : 0.005f;
		}

		if (ang > style_initial_ang) style_initial_ang = ang;
		float p = 1.f - ang / style_initial_ang;
		if (p < 0.f) p = 0.f;
		if (p > 1.f) p = 1.f;
		return p;
	}

	inline auto smoothstep01(float u) -> float
	{
		if (u < 0.f) u = 0.f;
		if (u > 1.f) u = 1.f;
		return u * u * (3.f - 2.f * u);
	}

	inline auto style_modulate(int style, float rate, float ang, float progress) -> float
	{
		constexpr float MIN_MULT = 0.18f;
		constexpr float SPAN     = 1.f - MIN_MULT;
		constexpr float REF_ANG  = 0.35f;

		float close = (ang < REF_ANG) ? (1.f - ang / REF_ANG) : 0.f;
		if (close > 1.f) close = 1.f;

		switch (style)
		{
			case 0: return 1.0e9f;
			case 1: return rate;

			case 2:
				return rate * (MIN_MULT + SPAN * smoothstep01(1.f - close));

			case 3:
				return rate * (MIN_MULT + SPAN * smoothstep01(close));

			case 4:
			{
				float tent = (progress < 0.5f) ? (progress * 2.f) : ((1.f - progress) * 2.f);
				return rate * (MIN_MULT + SPAN * smoothstep01(tent));
			}

			default: return rate;
		}
	}

	inline auto exp_factor(float rate, float dt) -> float
	{
		float f = 1.0f - expf(-rate * dt);
		if (f < 0.f) f = 0.f;
		if (f > 1.f) f = 1.f;
		return f;
	}

	inline auto reset_style_state() -> void
	{
		style_track_ped = nullptr;
	}

	inline auto compute_smoothed_dir(uint64_t fpc, const game::vec3& target_dir, game::remote_ptr<game::c_ped> tgt_ped, float dt) -> game::vec3
	{
		auto current = memory::read<game::vec3>(fpc + game::offsets::cam::view_angles_off);
		float clen = sqrtf(current.x * current.x + current.y * current.y + current.z * current.z);
		if (clen < 0.0001f) return target_dir;
		current = { current.x / clen, current.y / clen, current.z / clen };

		float cur_yaw, cur_pitch, tgt_yaw, tgt_pitch;
		dir_to_yaw_pitch(current,    cur_yaw, cur_pitch);
		dir_to_yaw_pitch(target_dir, tgt_yaw, tgt_pitch);

		float dyaw   = wrap_pi(tgt_yaw   - cur_yaw);
		float dpitch = wrap_pi(tgt_pitch - cur_pitch);
		float ang    = sqrtf(dyaw * dyaw + dpitch * dpitch);

		const int   style    = settings::aimbot::aim_style();
		const float style_p  = style_progress(tgt_ped, ang);

		if (!settings::aimbot::smooth() || style == 0)
			return target_dir;

		float rate_h = style_modulate(style, smooth_rate(settings::aimbot::smooth_h()), ang, style_p);
		float rate_v = style_modulate(style, smooth_rate(settings::aimbot::smooth_v()), ang, style_p);

		if (settings::aimbot::roll_aim_boost() && tgt_ped && tgt_ped->is_combat_rolling())
		{
			const float mult = settings::aimbot::roll_aim_boost_mult();
			rate_h *= mult;
			rate_v *= mult;
		}

		float fh = exp_factor(rate_h, dt);
		float fv = exp_factor(rate_v, dt);

		float new_yaw   = cur_yaw   + dyaw   * fh;
		float new_pitch = cur_pitch + dpitch * fv;
		return yaw_pitch_to_dir(new_yaw, new_pitch);
	}

	struct target_t
	{
		game::vec3   hit;
		game::remote_ptr<game::c_ped> ped;
		bool         valid;
	};

	inline auto screen_center() -> ImVec2
	{
		return { overlay::utils::overlay_size.x * 0.5f, overlay::utils::overlay_size.y * 0.5f };
	}

	inline auto resolve_hitbox(const skel::snapshot& snap) -> game::vec3
	{
		if (!snap.bones_valid) return { 0, 0, 0 };
		const game::vec3* bones = snap.bones_world;

		{
			const game::vec3& head   = bones[skel::BONE_HEAD];
			const game::vec3& pelvis = bones[skel::BONE_PELVIS];
			bool head_zero   = head.x == 0.f && head.y == 0.f && head.z == 0.f;
			bool pelvis_zero = pelvis.x == 0.f && pelvis.y == 0.f && pelvis.z == 0.f;
			if (head_zero && pelvis_zero) return { 0, 0, 0 };
			if (!head_zero && !pelvis_zero)
			{
				float dx = head.x - pelvis.x;
				float dy = head.y - pelvis.y;
				float dz = head.z - pelvis.z;
				if (dx * dx + dy * dy + dz * dz > 100.f) return { 0, 0, 0 };
			}
		}

		const int hitbox = settings::aimbot::hitbox();
		if (hitbox >= 0 && hitbox <= 3)
		{
			static constexpr int map[] = { skel::BONE_HEAD, skel::BONE_NECK, skel::BONE_SPINE3, skel::BONE_PELVIS };
			return bones[map[hitbox]];
		}

		const auto& mask = settings::aimbot::closest_bones();
		auto c = screen_center();
		float best = 1e30f;
		game::vec3 r{ 0, 0, 0 };
		const int n = (int)((mask.size() < skel::BONE_COUNT) ? mask.size() : skel::BONE_COUNT);
		for (int b = 0; b < n; b++)
		{
			if (!mask[b]) continue;
			auto& bp = bones[b];
			if (bp.x == 0.f && bp.y == 0.f && bp.z == 0.f) continue;
			bool on = false;
			ImVec2 sp = game::c_view_port::world_to_screen_now(bp, on);
			if (!on) continue;
			float dx = sp.x - c.x, dy = sp.y - c.y;
			float d  = dx * dx + dy * dy;
			if (d < best) { best = d; r = bp; }
		}
		return best < 1e30f ? r : bones[skel::BONE_HEAD];
	}

	inline game::remote_ptr<game::c_ped> locked_target      = nullptr;
	inline uint64_t     sticky_lost_ms     = 0;
	inline game::vec3   sticky_last_hit    = { 0.f, 0.f, 0.f };

	static constexpr uint64_t STICKY_GRACE_MS = 100;

	inline game::remote_ptr<game::c_ped> dropped_target     = nullptr;

	inline auto is_down(game::remote_ptr<game::c_ped> p) -> bool
	{
		constexpr uint32_t RAGDOLL_PHYS_ACTIVATE = 4;

		constexpr uint32_t NOT_DAMAGED_BY_ANY    = 1u << 8;

		const uint32_t state = p->entity_type_dword();
		if (((state >> 11) & 7) != 0 || ((state >> 4) & 0xF) >= RAGDOLL_PHYS_ACTIVATE) return true;
		return (memory::read<uint32_t>((uint64_t)p + game::offsets::godmode::flags_off) & NOT_DAMAGED_BY_ANY) != 0;
	}

	inline auto reset_lock() -> void
	{
		locked_target   = nullptr;
		sticky_lost_ms  = 0;
		sticky_last_hit = { 0.f, 0.f, 0.f };
	}

	inline auto try_resolve_ped(game::remote_ptr<game::c_ped> local, game::remote_ptr<game::c_ped> p, const game::vec3& origin, float fov_x, float fov_y, float weapon_range, target_t& out) -> bool
	{
		if (!p || p == local) return false;

		const bool visible = settings::aimbot::visible_check();
		const bool npcs    = settings::aimbot::target_npcs();
		const bool admins  = settings::aimbot::target_admins();
		const bool dead    = settings::aimbot::target_dead();
		const bool friends = settings::aimbot::target_friend();

		const skel::snapshot* found = nullptr;
		for (auto& s : skel::snapshots())
			if (s.ped == p) { found = &s; break; }
		if (!found) return false;

		const bool have_cache = found->cache_valid;
		const bool is_npc     = have_cache ? found->is_npc : p->is_npc_by_type();
		if (!npcs   && is_npc) return false;

		const bool invis      = have_cache ? found->invisible_cheat : p->is_invisible_cheat();
		if (!admins && !is_npc && invis) return false;

		if (!dead && (have_cache ? skel::is_down(*found) : p->is_dead())) return false;

		if (!friends && !is_npc && friends_data::has_any())
		{
			const std::string& nm  = have_cache ? found->player_name : game::names::get_player_name(p);
			int                nid = have_cache ? found->netid       : game::names::netid_from_ped(p);
			if (friends_data::is_friend(nm, nid)) return false;
		}
		if (visible && !skel::is_visible(*found)) return false;

		game::vec3 pp = found->bones_valid ? found->bones_world[skel::BONE_PELVIS] : p->coordinates();
		float ddx = pp.x - origin.x, ddy = pp.y - origin.y, ddz = pp.z - origin.z;
		float world_dist = sqrtf(ddx * ddx + ddy * ddy + ddz * ddz);

		float max_dist = settings::aimbot::max_distance();
		if (settings::aimbot::respect_range() && weapon_range > 0.f && weapon_range < max_dist)
			max_dist = weapon_range;
		if (world_dist > max_dist) return false;

		game::vec3 hit = resolve_hitbox(*found);
		if (hit.x == 0.f && hit.y == 0.f && hit.z == 0.f) return false;

		bool on_screen = false;
		ImVec2 sp = game::c_view_port::world_to_screen_now(hit, on_screen);
		if (!on_screen) return false;

		ImVec2 c = screen_center();
		float sdx = sp.x - c.x, sdy = sp.y - c.y;
		float ellipse = (sdx * sdx) / (fov_x * fov_x) + (sdy * sdy) / (fov_y * fov_y);
		if (ellipse > 1.f) return false;

		out = { hit, p, true };
		return true;
	}

	inline auto find_target(game::remote_ptr<game::c_ped> local, const game::vec3& origin, float fov_x, float fov_y, float weapon_range) -> target_t
	{
		const bool     sticky_on = settings::aimbot::sticky();
		const uint64_t now_ms    = (uint64_t)GetTickCount64();

		if (settings::aimbot::target_dead())
		{
			dropped_target = nullptr;
		}
		else
		{
			if (locked_target && is_down(locked_target))
			{
				dropped_target = locked_target;
				reset_lock();
			}
			if (dropped_target && !is_down(dropped_target))
				dropped_target = nullptr;
		}

		target_t held;
		if (locked_target && try_resolve_ped(local, locked_target, origin, fov_x, fov_y, weapon_range, held))
		{
			sticky_lost_ms  = 0;
			sticky_last_hit = held.hit;
			return held;
		}

		if (sticky_on && locked_target)
		{
			if (sticky_lost_ms == 0) sticky_lost_ms = now_ms;

			const game::vec3 hit = sticky_last_hit;
			if (now_ms - sticky_lost_ms < STICKY_GRACE_MS && (hit.x != 0.f || hit.y != 0.f || hit.z != 0.f))
			{
				bool on_screen = false;
				const ImVec2 sp = game::c_view_port::world_to_screen_now(hit, on_screen);
				const ImVec2 c  = screen_center();
				const float sdx = sp.x - c.x, sdy = sp.y - c.y;
				if (on_screen && (sdx * sdx) / (fov_x * fov_x) + (sdy * sdy) / (fov_y * fov_y) <= 1.f)
					return { hit, locked_target, true };
			}
		}

		locked_target   = nullptr;
		sticky_lost_ms  = 0;
		sticky_last_hit = { 0.f, 0.f, 0.f };

		ImVec2 c = screen_center();

		float max_dist = settings::aimbot::max_distance();
		if (settings::aimbot::respect_range() && weapon_range > 0.f && weapon_range < max_dist)
			max_dist = weapon_range;

		const bool visible = settings::aimbot::visible_check();
		const bool npcs    = settings::aimbot::target_npcs();
		const bool admins  = settings::aimbot::target_admins();
		const bool dead    = settings::aimbot::target_dead();
		const bool friends = settings::aimbot::target_friend();
		const int  prio    = settings::aimbot::target_selection();

		target_t best{ {0,0,0}, nullptr, false };
		float best_score = 1e30f;

		for (auto& snap : skel::snapshots())
		{
			auto p = snap.ped;
			if (!p || p == local || p == dropped_target) continue;

			const bool have_cache = snap.cache_valid;
			const bool is_npc     = have_cache ? snap.is_npc : p->is_npc_by_type();
			if (!npcs   && is_npc) continue;

			const bool invis      = have_cache ? snap.invisible_cheat : p->is_invisible_cheat();
			if (!admins && !is_npc && invis) continue;

			if (!dead && (have_cache ? skel::is_down(snap) : p->is_dead())) continue;

			if (!friends && !is_npc && friends_data::has_any())
			{
				const std::string& nm  = have_cache ? snap.player_name : game::names::get_player_name(p);
				int                nid = have_cache ? snap.netid       : game::names::netid_from_ped(p);
				if (friends_data::is_friend(nm, nid)) continue;
			}
			if (visible && !skel::is_visible(snap)) continue;

			game::vec3 pp = snap.bones_valid ? snap.bones_world[skel::BONE_PELVIS] : p->coordinates();
			float ddx = pp.x - origin.x, ddy = pp.y - origin.y, ddz = pp.z - origin.z;
			float world_dist = sqrtf(ddx * ddx + ddy * ddy + ddz * ddz);
			if (world_dist > max_dist) continue;

			game::vec3 hit = resolve_hitbox(snap);
			if (hit.x == 0.f && hit.y == 0.f && hit.z == 0.f) continue;

			bool on_screen = false;
			ImVec2 sp = game::c_view_port::world_to_screen_now(hit, on_screen);
			if (!on_screen) continue;

			float sdx = sp.x - c.x, sdy = sp.y - c.y;
			float ellipse = (sdx * sdx) / (fov_x * fov_x) + (sdy * sdy) / (fov_y * fov_y);
			if (ellipse > 1.f) continue;

			float screen_dist = sqrtf(sdx * sdx + sdy * sdy);
			float score;
			switch (prio)
			{
				case 1:  score = world_dist; break;
				case 2:  score = have_cache ? snap.health : (float)p->health(); break;
				default: score = screen_dist; break;
			}

			if (score < best_score) { best_score = score; best = { hit, p, true }; }
		}
		if (best.valid)
		{
			locked_target   = best.ped;
			sticky_last_hit = best.hit;
		}
		return best;
	}

	inline std::mutex      shared_mtx;
	inline bool            shared_active   = false;
	inline game::vec3      shared_hit      { 0, 0, 0 };
	inline std::atomic<uint64_t> shared_target_ped { 0 };

	inline auto shared_hit_position() -> game::vec3
	{
		std::lock_guard g(shared_mtx);
		return shared_active ? shared_hit : game::vec3{ 0, 0, 0 };
	}

	inline auto snapshot() -> std::pair<bool, game::vec3>
	{
		std::lock_guard g(shared_mtx);
		return { shared_active, shared_hit };
	}

	inline std::atomic<uint64_t> tick_last_ms { 0 };
	inline std::chrono::steady_clock::time_point tick_last_tick   = std::chrono::steady_clock::now();
	inline std::chrono::steady_clock::time_point last_active_time = {};

	inline auto go_idle() -> void
	{
		reset_style_state();
		reset_lock();
		std::lock_guard g(shared_mtx);
		shared_active = false;
		shared_target_ped.store(0, std::memory_order_relaxed);
	}

	inline auto tick_impl() -> void
	{
		uint64_t now_ms = (uint64_t)GetTickCount64();
		if (now_ms - tick_last_ms.load(std::memory_order_relaxed) < 2) return;
		tick_last_ms.store(now_ms, std::memory_order_relaxed);

		auto now_t = std::chrono::steady_clock::now();
		float dt = std::chrono::duration<float>(now_t - tick_last_tick).count();
		tick_last_tick = now_t;
		if (dt > 0.1f) dt = 0.1f;

		do
		{
			if (!settings::aimbot::enabled())
			{
				go_idle();
				continue;
			}

			{
				HWND fg = globals::def::foreground_window.load(std::memory_order_relaxed);
				if (fg != globals::def::game_window && !overlay::utils::menu_opened)
				{
					go_idle();
					continue;
				}
			}

			uint64_t fpc = follow_ped_cam();
			if (!fpc) continue;

			auto local = game::entities::local_player();
			if (!local) continue;

			if (local_in_vehicle(local))
				unlock_vehicle_aim(fpc);

			game::vec3 crosshair = crosshair_position(fpc);
			if (crosshair.x == 0.f && crosshair.y == 0.f && crosshair.z == 0.f) continue;

			if (!crosshair_is_sane(local, crosshair))
			{
				go_idle();
				continue;
			}

			float    weapon_range = 0.f;
			uint32_t weapon_hash  = 0;
			if (auto mgr = local->weapon_manager())
				if (auto w = mgr->active_weapon())
					if (auto wi = w->weapon_info())
					{
						weapon_range = wi->weapon_range();
						weapon_hash  = wi->weapon_hash();
					}

			constexpr uint32_t WEAPON_UNARMED_HASH = 0xA2719263;
			if (weapon_hash == 0 || weapon_hash == WEAPON_UNARMED_HASH)
			{
				go_idle();
				continue;
			}

			float fx = settings::aimbot::fov_x();
			float fy = settings::aimbot::fov_y();
			target_t t = find_target(local, crosshair, fx, fy, weapon_range);
			if (!t.valid)
			{
				go_idle();
				continue;
			}

			float idle_ms = std::chrono::duration<float, std::milli>(now_t - last_active_time).count();
			if (last_active_time == std::chrono::steady_clock::time_point{} || idle_ms > 100.f)
				reset_style_state();
			last_active_time = now_t;

			game::vec3 hit = t.hit;

			game::vec3 dir = direction_to(crosshair, hit);
			if (dir.x == 0.f && dir.y == 0.f && dir.z == 0.f) continue;

			auto cur_dir = memory::read<game::vec3>(fpc + game::offsets::cam::view_angles_off);
			{
				float pdx = dir.x - cur_dir.x;
				float pdy = dir.y - cur_dir.y;
				float pdz = dir.z - cur_dir.z;
				float pmag = sqrtf(pdx * pdx + pdy * pdy + pdz * pdz);
				if (pmag < 0.0001f) continue;
			}

			game::vec3 final_dir = compute_smoothed_dir(fpc, dir, t.ped, dt);

			{
				float wdx = final_dir.x - cur_dir.x;
				float wdy = final_dir.y - cur_dir.y;
				float wdz = final_dir.z - cur_dir.z;
				float wmag = sqrtf(wdx * wdx + wdy * wdy + wdz * wdz);
				if (wmag < 0.00005f) continue;
			}

			bool fp = is_first_person(fpc, local);
			write_view_dir(fpc, final_dir, cur_dir, fp);

			shared_target_ped.store((uint64_t)t.ped, std::memory_order_relaxed);
			std::lock_guard g(shared_mtx);
			shared_active = true;
			shared_hit    = hit;
		} while (false);
	}

	inline auto tick() -> void
	{
		TITAN_SEH_TRY { tick_impl(); }
		TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) { }
	}

}
