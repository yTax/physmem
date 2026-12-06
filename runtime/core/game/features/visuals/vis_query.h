#pragma once

namespace features::visuals::vis_query
{
	// CPed::m_nFlags bit 29 - bUseOcclusionQuery. The game only fills the
	// occlusion-query array for entities carrying it, which is what
	// c_ped::is_visible() reads. Setting it is a data write, not a code
	// patch, so the +0x13BC handler-page trap is not touched.
	constexpr uint32_t USE_OCCLUSION_QUERY = 0x20000000;
	constexpr uint64_t TICK_MS             = 100;
	constexpr uint64_t RESTORE_GRACE_MS    = 2000;
	constexpr float    MAX_RANGE           = 1000.f;

	struct touched_t
	{
		uint64_t seen_ms;
	};

	inline std::mutex                               mtx;
	inline std::unordered_map<uint64_t, touched_t>  touched;
	inline uint64_t                                 last_tick_ms = 0;

	inline auto restore_addr(uint64_t addr, uint32_t off) -> void
	{
		const uint32_t flags = memory::read<uint32_t>(addr + off);
		if (flags & USE_OCCLUSION_QUERY)
			memory::write<uint32_t>(addr + off, flags & ~USE_OCCLUSION_QUERY);
	}

	inline auto restore_all_locked(uint32_t off) -> void
	{
		// Only write back to entities that still exist. A stale pointer can
		// be recycled by the game, and clearing the bit there would corrupt
		// an unrelated ped.
		std::unordered_set<uint64_t> live;
		for (const auto& ped : game::entities::peds())
			if (ped) live.insert((uint64_t)ped);

		for (const auto& kv : touched)
			if (live.count(kv.first)) restore_addr(kv.first, off);

		touched.clear();
	}

	inline auto restore_all() -> void
	{
		std::lock_guard g(mtx);
		const uint32_t off = game::offsets::is_vis::ped_flags_off;
		if (!off)
		{
			touched.clear();
			return;
		}
		restore_all_locked(off);
	}

	inline auto tick() -> void
	{
		const uint64_t now = (uint64_t)GetTickCount64();
		if (now - last_tick_ms < TICK_MS) return;
		last_tick_ms = now;

		const uint32_t off = game::offsets::is_vis::ped_flags_off;
		if (!off || !game::offsets::is_vis::query_branch) return;

		const bool want = settings::visibility::need_occlusion();

		std::lock_guard g(mtx);

		if (!want)
		{
			if (!touched.empty()) restore_all_locked(off);
			return;
		}

		auto lp = game::entities::local_player();
		game::vec3 lc {};
		const bool have_local = lp != nullptr;
		if (have_local) lc = lp->coordinates();

		std::unordered_set<uint64_t> live;
		std::vector<game::remote_ptr<game::c_ped>> peds = game::entities::peds();
		live.reserve(peds.size());

		const float max_sq = MAX_RANGE * MAX_RANGE;
		for (const auto& ped : peds)
		{
			if (!ped || ped == lp) continue;

			const uint64_t addr = (uint64_t)ped;
			if (!game::is_valid_ptr(addr)) continue;
			live.insert(addr);

			if (have_local)
			{
				const game::vec3 p = ped->coordinates();
				const float dx = p.x - lc.x, dy = p.y - lc.y, dz = p.z - lc.z;
				if (dx * dx + dy * dy + dz * dz > max_sq) continue;
			}

			const uint32_t flags = memory::read<uint32_t>(addr + off);
			auto it = touched.find(addr);
			if (it != touched.end())
			{
				it->second.seen_ms = now;
				// The game can clear the bit when it rebuilds the ped state;
				// keep the query alive while visibility is still requested.
				if (!(flags & USE_OCCLUSION_QUERY))
					memory::write<uint32_t>(addr + off, flags | USE_OCCLUSION_QUERY);
				continue;
			}

			if (flags & USE_OCCLUSION_QUERY) continue;
			if (memory::write<uint32_t>(addr + off, flags | USE_OCCLUSION_QUERY))
				touched.emplace(addr, touched_t{ now });
		}

		for (auto it = touched.begin(); it != touched.end();)
		{
			if (it->second.seen_ms == now)
			{
				++it;
				continue;
			}
			if (!live.count(it->first))
			{
				// Entity is gone; its memory is not ours to touch anymore.
				it = touched.erase(it);
				continue;
			}
			if (now - it->second.seen_ms < RESTORE_GRACE_MS)
			{
				++it;
				continue;
			}
			restore_addr(it->first, off);
			it = touched.erase(it);
		}

		static bool logged = false;
		if (!logged && !touched.empty())
		{
			DEV_LOG("vis_query: occlusion flags set on %u peds", (unsigned)touched.size());
			logged = true;
		}
		else if (logged && touched.empty())
		{
			logged = false;
		}
	}
}
