#pragma once

#include <atomic>
#include <mutex>

namespace features::legit::silent_aim_data
{
	struct shared_t
	{
		float    target_x = 0.f, target_y = 0.f, target_z = 0.f;
		bool     has_target = false, is_locked = false;
		uint64_t locked_ped = 0;
	};

	inline shared_t   state;
	inline std::mutex mtx;

	inline auto snapshot() -> shared_t
	{
		std::lock_guard g(mtx);
		return state;
	}

	inline auto set(float x, float y, float z, bool has, bool locked, uint64_t ped) -> void
	{
		std::lock_guard g(mtx);
		state = { x, y, z, has, locked, ped };
	}

	inline auto clear() -> void
	{
		std::lock_guard g(mtx);
		state = {};
	}
}
