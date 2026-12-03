#pragma once

namespace features::legit::prediction
{
	namespace mo = game::offsets::motion;

	constexpr float STEP_MIN    = 0.0005f;
	constexpr float STEP_MAX    = 0.2f;
	constexpr float LEAD_MAX    = 0.5f;
	constexpr float MARGIN_BASE = 0.01f;
	constexpr float MARGIN_STEP = 0.08f;

	constexpr uint32_t CONFIG_FLAG_IN_VEHICLE = 62;
	constexpr uint32_t ATTACH_STATE_ON_GROUND = 13;
	constexpr uint32_t AMMO_SHOTGUN_EXPLOSIVE = 0xED906955;
	constexpr float    EXPLOSIVE_SLUG_SPEED   = 550.f;

	struct frame_t
	{
		float step = 0.f;
		float avg  = 0.f;
	};

	inline auto sane(const game::vec3& v) -> game::vec3
	{
		const float sq = v.x * v.x + v.y * v.y + v.z * v.z;
		return (sq == sq && sq < 250.f * 250.f) ? v : game::vec3{};
	}

	inline auto components(uint64_t entity, uint64_t& attach, uint64_t& collider) -> void
	{
		attach   = 0;
		collider = 0;

		const uint64_t dc = memory::read<uint64_t>(entity + 0x50);
		if (!game::is_valid_ptr(dc)) return;

		struct pair_t { uint64_t attach; uint64_t collider; };
		const auto pair = memory::read<pair_t>(dc + 0x48);
		if (game::is_valid_ptr(pair.attach))   attach   = pair.attach;
		if (game::is_valid_ptr(pair.collider)) collider = pair.collider;
	}

	inline auto physical_velocity(uint64_t entity, uint64_t collider) -> game::vec3
	{
		if (collider) return sane(memory::read<game::vec3>(collider + 0x70));
		if (memory::read<uint8_t>(entity + 0x278) & 1)
			return sane(memory::read<game::vec3>(entity + 0x210));
		return {};
	}

	inline auto ped_velocity(game::remote_ptr<game::c_ped> ped) -> game::vec3
	{
		const uint64_t p = (uint64_t)ped;

		uint64_t attach = 0, collider = 0;
		components(p, attach, collider);

		bool grounded = attach && (memory::read<uint32_t>(attach + 0x5C) & 0xF) == ATTACH_STATE_ON_GROUND;
		if (!grounded && !collider)
			grounded = ((memory::read<uint32_t>(p + mo::ped_reset_flags) >> 17) & 1) != 0;
		if (grounded) return sane(memory::read<game::vec3>(p + mo::ped_ground_vel));

		if ((memory::read<uint32_t>(p + mo::ped_lod_flags) >> 2) & 1)
			return sane(memory::read<game::vec3>(p + mo::ped_desired_vel));

		return physical_velocity(p, collider);
	}

	inline auto vehicle_velocity(game::remote_ptr<game::c_vehicle> veh) -> game::vec3
	{
		const uint64_t v = (uint64_t)veh;

		uint64_t attach = 0, collider = 0;
		components(v, attach, collider);
		if (collider) return sane(memory::read<game::vec3>(collider + 0x70));

		const uint32_t flags = memory::read<uint32_t>(v + mo::veh_flags);
		bool playback = ((flags & 1u) && (flags & (4u << 24)))
			|| (memory::read<uint8_t>(v + mo::veh_owned_by) & 0x1F) == 6;
		if (!playback && (flags & 2u))
			playback = memory::read<uint64_t>(v + mo::veh_parent_trailer) != 0;
		if (playback) return sane(memory::read<game::vec3>(v + mo::veh_playback_vel));

		if ((memory::read<uint32_t>(v + mo::veh_lod_flags) & 6u) == 4u)
			return sane(memory::read<game::vec3>(v + mo::veh_superdummy_vel));

		return {};
	}

	inline auto target_velocity(game::remote_ptr<game::c_ped> ped) -> game::vec3
	{
		if (!ped) return {};
		if (ped->get_ped_config_flag(CONFIG_FLAG_IN_VEHICLE))
			if (auto veh = ped->my_vehicle())
				return vehicle_velocity(veh);
		return ped_velocity(ped);
	}

	inline auto bullet_speed(game::remote_ptr<game::c_cweapon> weapon, game::remote_ptr<game::c_cweapon_info> info) -> float
	{
		if (!weapon || !info) return 0.f;

		const uint64_t clip = memory::read<uint64_t>((uint64_t)weapon + game::offsets::silent::weapon_clip);
		if (game::is_valid_ptr(clip))
		{
			const uint64_t clip_info = memory::read<uint64_t>(clip + 0x8);
			if (game::is_valid_ptr(clip_info) && memory::read<uint32_t>(clip_info + 0x58) == AMMO_SHOTGUN_EXPLOSIVE)
				return EXPLOSIVE_SLUG_SPEED;
		}

		const float speed = info->bullet_speed();
		return (speed == speed && speed >= 1.f) ? speed : 0.f;
	}

	inline auto step_ptr() -> uint64_t
	{
		if (const uint64_t p = game::offsets::silent::bullet_step) return p;
		const uint64_t t = game::offsets::funcs::game_time_addr;
		return t ? t + 0xC : 0;
	}

	inline auto frame() -> frame_t
	{
		struct time_set_t { uint32_t time; uint32_t count; uint32_t previous; float step; };
		struct state_t    { uint64_t ptr = 0; uint64_t at = 0; uint32_t time = 0; uint32_t count = 0; float avg = 0.f; };
		static state_t    st;
		static std::mutex st_mtx;

		frame_t out{};
		const uint64_t ptr = step_ptr();
		if (!ptr) return out;

		const auto raw = memory::read<time_set_t>(ptr - 0xC);
		if (raw.step > STEP_MIN && raw.step < STEP_MAX) out.step = raw.step;

		std::lock_guard st_lock(st_mtx);

		if (ptr != st.ptr) { st = {}; st.ptr = ptr; }

		const uint64_t now = (uint64_t)GetTickCount64();
		if (!st.at)
		{
			st.at = now; st.time = raw.time; st.count = raw.count;
		}
		else if (now - st.at >= 200)
		{
			const uint32_t frames = raw.count - st.count;
			const uint32_t ms     = raw.time  - st.time;
			float avg = 0.f;
			if (frames >= 2 && frames < 4000 && ms > 0 && ms < 2000)
				avg = (float)ms * 0.001f / (float)frames;
			st.avg = (avg > STEP_MIN && avg < STEP_MAX) ? avg : 0.f;
			st.at = now; st.time = raw.time; st.count = raw.count;
		}

		out.avg = st.avg > 0.f ? st.avg : out.step;
		if (out.step <= 0.f) out.step = out.avg;
		return out;
	}

	inline auto bone_radius(int slot) -> float
	{
		namespace skel = features::visuals::skeleton;
		switch (slot)
		{
			case skel::BONE_HEAD:   return 0.09f;
			case skel::BONE_NECK:   return 0.07f;
			case skel::BONE_SPINE3: return 0.18f;
			case skel::BONE_PELVIS: return 0.16f;
			default:                return 0.06f;
		}
	}

	inline auto blend_allowed(const game::vec3& from, const game::vec3& to, const game::vec3& vel, float avg, float radius) -> bool
	{
		if (avg <= 0.f) return false;

		float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
		const float len = sqrtf(dx * dx + dy * dy + dz * dz);
		if (len < 0.001f) return true;
		dx /= len; dy /= len; dz /= len;

		const float along = vel.x * dx + vel.y * dy + vel.z * dz;
		const float px = vel.x - dx * along, py = vel.y - dy * along, pz = vel.z - dz * along;
		const float perp = sqrtf(px * px + py * py + pz * pz);
		return perp * avg * 0.5f <= radius;
	}

	inline auto lead_time(float dist, float speed, const frame_t& f, bool blend) -> float
	{
		if (speed <= 0.f) return 0.f;

		float t = dist / speed;
		if (f.step > 0.f && f.avg > 0.f)
		{
			const float first  = speed * f.step;
			const float frames = dist < first ? dist / first : 1.f + (dist - first) / (speed * f.avg);

			float k = floorf(frames);
			if (blend)
			{
				const float frac = frames - k;
				const float raw  = MARGIN_STEP * k + MARGIN_BASE;
				const float lo   = (std::min)(0.5f, (std::max)(MARGIN_BASE, raw - MARGIN_STEP));
				const float hi   = (std::min)(0.5f, raw);

				if (frac < lo)                 k += frac / lo * 0.5f - 0.5f;
				else if (frac + hi - 1.f > 0.f) k += (frac + hi - 1.f) / hi * 0.5f;
			}
			t = k * f.avg;
		}
		return (std::max)(0.f, (std::min)(LEAD_MAX, t));
	}

	inline auto lead_point(const game::vec3& from, const game::vec3& bone, const game::vec3& vel, float speed, const frame_t& f, bool blend) -> game::vec3
	{
		game::vec3 aim = bone;
		for (int i = 0; i < 3; ++i)
		{
			const float dx = aim.x - from.x, dy = aim.y - from.y, dz = aim.z - from.z;
			const float t = lead_time(sqrtf(dx * dx + dy * dy + dz * dz), speed, f, blend);
			aim = { bone.x + vel.x * t, bone.y + vel.y * t, bone.z + vel.z * t };
		}
		return aim;
	}
}
