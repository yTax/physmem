#pragma once

namespace game::vis
{
	namespace impl
	{
		struct entry
		{
			bool     value;
			uint64_t stamp_ms;
		};

		inline std::unordered_map<remote_ptr<c_ped>, entry> cache;
		inline std::mutex mtx;

		static constexpr uint64_t TTL_MS      = 33;
		static constexpr size_t   MAX_ENTRIES = 128;
		static constexpr uint64_t STALE_MS    = 2000;
	}

	inline auto min_pixels_for(float dist_sq, int cap) -> int
	{
		if (dist_sq <= 625.f) return cap;
		int v = (int)(62500.f / dist_sq);
		if (v < 10)  v = 10;
		if (v > cap) v = cap;
		return v;
	}

	inline auto stable(remote_ptr<c_ped> ped, int min_pixels = 100) -> bool
	{
		if (!ped) return false;

		const uint64_t now_ms = (uint64_t)GetTickCount64();

		{
			std::lock_guard g(impl::mtx);
			auto it = impl::cache.find(ped);
			if (it != impl::cache.end() && (now_ms - it->second.stamp_ms) < impl::TTL_MS)
				return it->second.value;
		}

		int need = min_pixels;
		if (auto lp = game::entities::local_player(); lp && lp != ped)
		{
			const auto a = lp->coordinates();
			const auto b = ped->coordinates();
			const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
			need = min_pixels_for(dx * dx + dy * dy + dz * dz, min_pixels);
		}

		const bool v = ped->is_visible(need);

		{
			std::lock_guard g(impl::mtx);
			auto& e = impl::cache[ped];
			e.value    = v;
			e.stamp_ms = now_ms;

			if (impl::cache.size() > impl::MAX_ENTRIES)
			{
				remote_ptr<c_ped>   oldest_ped   = nullptr;
				uint64_t oldest_stamp = UINT64_MAX;

				for (auto it = impl::cache.begin(); it != impl::cache.end(); )
				{
					if ((now_ms - it->second.stamp_ms) > impl::STALE_MS)
					{
						it = impl::cache.erase(it);
						continue;
					}
					if (it->second.stamp_ms < oldest_stamp)
					{
						oldest_stamp = it->second.stamp_ms;
						oldest_ped   = it->first;
					}
					++it;
				}

				if (impl::cache.size() > impl::MAX_ENTRIES && oldest_ped && oldest_ped != ped)
					impl::cache.erase(oldest_ped);
			}
		}

		return v;
	}
}
