#pragma once

namespace game::threads
{
#define SAFE_TICK(fn) __try { fn(); } __except (EXCEPTION_EXECUTE_HANDLER) {}

	inline std::vector<HANDLE> handles;
	inline std::mutex         handles_mtx;

	inline auto wait_or_stop(DWORD ms) -> bool
	{
		return runtime::wait_stop(ms) == WAIT_OBJECT_0;
	}

	inline auto wait_timer_or_stop(HANDLE timer) -> bool
	{
		HANDLE waits[2] = { timer, runtime::stop_event_handle() };
		DWORD r = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
		return r == WAIT_OBJECT_0 + 1;
	}

	inline DWORD WINAPI worker_entities(LPVOID)
	{
		while (!runtime::should_stop())
		{
			if (wait_or_stop(16)) break;
			game::runtime_slots::refresh();
			SAFE_TICK(game::entities::impl::tick_local_player);
			SAFE_TICK(game::entities::impl::tick_entities);
			SAFE_TICK(game::entities::impl::tick_vehicles);
			SAFE_TICK(game::names::impl::tick);
			SAFE_TICK(lists_data::impl::tick);
		}
		return 0;
	}

	inline DWORD WINAPI worker_occlusion(LPVOID)
	{
		while (!runtime::should_stop())
		{
			if (wait_or_stop(8)) break;
			SAFE_TICK(features::visuals::occlusion::tick);
		}
		return 0;
	}

	inline DWORD WINAPI worker_skeleton(LPVOID)
	{
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
		HANDLE hr_timer = CreateWaitableTimerExW(nullptr, nullptr,
			CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
		if (!hr_timer)
			hr_timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);

		while (!runtime::should_stop())
		{
			LARGE_INTEGER due;
			due.QuadPart = -10000LL;
			if (!hr_timer || !SetWaitableTimer(hr_timer, &due, 0, nullptr, nullptr, FALSE))
			{
				if (wait_or_stop(1)) break;
			}
			else if (wait_timer_or_stop(hr_timer))
			{
				break;
			}

			SAFE_TICK(features::visuals::skeleton::impl::tick);
		}
		if (hr_timer) CloseHandle(hr_timer);
		return 0;
	}

	inline DWORD WINAPI worker_visuals(LPVOID)
	{
		HANDLE hr_timer = CreateWaitableTimerExW(nullptr, nullptr,
			CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
		if (!hr_timer)
			hr_timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);

		while (!runtime::should_stop())
		{
			if (hr_timer)
			{
				LARGE_INTEGER due;
				due.QuadPart = -40000LL;
				if (SetWaitableTimer(hr_timer, &due, 0, nullptr, nullptr, FALSE))
				{
					if (wait_timer_or_stop(hr_timer)) break;
				}
				else if (wait_or_stop(4)) break;
			}
			else if (wait_or_stop(4)) break;

			SAFE_TICK(features::visuals::wheels::impl::tick);
		}
		if (hr_timer) CloseHandle(hr_timer);
		return 0;
	}

	inline DWORD WINAPI worker_legit(LPVOID)
	{
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
		HANDLE hr_timer = CreateWaitableTimerExW(nullptr, nullptr,
			CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
		if (!hr_timer)
			hr_timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);

		while (!runtime::should_stop())
		{
			if (hr_timer)
			{
				LARGE_INTEGER due;
				due.QuadPart = -10000LL;
				if (SetWaitableTimer(hr_timer, &due, 0, nullptr, nullptr, FALSE))
				{
					if (wait_timer_or_stop(hr_timer)) break;
				}
				else if (wait_or_stop(1)) break;
			}
			else if (wait_or_stop(1)) break;

			SAFE_TICK(features::legit::silent_aim::tick);
			SAFE_TICK(features::legit::aim_mover::tick);
			SAFE_TICK(features::legit::trigger::tick);
			SAFE_TICK(features::exploits::fake_lag::tick);
			SAFE_TICK(features::exploits::anti_peek::tick);
		}
		if (hr_timer) CloseHandle(hr_timer);
		return 0;
	}

	inline DWORD WINAPI worker_exploits(LPVOID)
	{
		while (!runtime::should_stop())
		{
			if (wait_or_stop(16)) break;
			SAFE_TICK(features::exploits::tick);
			SAFE_TICK(features::exploits::godmode::tick);
			SAFE_TICK(features::exploits::invisible::tick);
			SAFE_TICK(features::exploits::desync::tick);
			SAFE_TICK(features::exploits::no_collision::tick);
			SAFE_TICK(features::exploits::infinite_combat_roll::tick);
			SAFE_TICK(features::exploits::no_ragdoll::tick);
			SAFE_TICK(features::exploits::infinite_stamina::tick);
			SAFE_TICK(features::exploits::double_shot::tick);
			SAFE_TICK(features::exploits::anti_hs::tick);
			SAFE_TICK(features::exploits::ghost::tick);
			SAFE_TICK(features::exploits::friend_protect::tick);
			SAFE_TICK(features::exploits::gpcf_bypass_driver::tick);
			SAFE_TICK(features::exploits::fast_run::tick);
			SAFE_TICK(features::exploits::net_blender::tick);
			SAFE_TICK(features::exploits::anti_speedboost::tick);
			SAFE_TICK(features::exploits::unlock_actions::tick);
			SAFE_TICK(features::exploits::solo_session::tick);
			SAFE_TICK(features::exploits::noclip::tick);
			SAFE_TICK(features::exploits::auto_tp_waypoint::tick);
			SAFE_TICK(features::exploits::weapon::tick);
			SAFE_TICK(features::exploits::no_recoil_bypass::tick);
		}
		return 0;
	}

	inline DWORD WINAPI worker_vehicles(LPVOID)
	{
		while (!runtime::should_stop())
		{
			if (wait_or_stop(16)) break;
			SAFE_TICK(features::exploits::vehicle::godmode::tick);
			SAFE_TICK(features::exploits::vehicle::lock_state::tick);
			SAFE_TICK(features::exploits::vehicle::color::tick);
			SAFE_TICK(features::exploits::vehicle::flags::tick);
			SAFE_TICK(features::exploits::vehicle::seat_belt::tick);
			SAFE_TICK(features::exploits::vehicle::tyres::tick);
			SAFE_TICK(features::exploits::vehicle::anti_eject::tick);
			SAFE_TICK(features::exploits::vehicle::super_handling::tick);
			SAFE_TICK(features::exploits::vehicle::horn_boost::tick);
		}
		return 0;
	}

	inline DWORD WINAPI worker_offsets(LPVOID)
	{
		while (!runtime::should_stop())
		{
			if (wait_or_stop(500)) break;
			SAFE_TICK(engine::impl::offsets_tick);
			SAFE_TICK(inject::deferred_free::tick);
			globals::def::foreground_window.store(import::call::get_foreground_window(), std::memory_order_relaxed);
		}
		return 0;
	}

	inline DWORD WINAPI worker_overlay(LPVOID)
	{
		SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
		overlay::initialize();
		return 0;
	}

	inline auto start_all() -> void
	{
		runtime::reset_stop();
		globals::def::foreground_window.store(import::call::get_foreground_window(), std::memory_order_relaxed);

		auto spawn = [](LPTHREAD_START_ROUTINE entry)
		{
			HANDLE h = CreateThread(nullptr, 0, entry, nullptr, 0, nullptr);
			if (h)
			{
				std::lock_guard g(handles_mtx);
				handles.push_back(h);
			}
		};

		spawn(worker_entities);
		spawn(worker_occlusion);
		spawn(worker_skeleton);
		spawn(worker_visuals);
		spawn(worker_legit);
		spawn(worker_exploits);
		spawn(worker_vehicles);
		spawn(worker_offsets);
		spawn(worker_overlay);
	}

	// Joins every worker. Caller must not be one of the workers.
	inline auto stop_all(DWORD budget_ms) -> bool
	{
		runtime::request_stop();

		std::vector<HANDLE> local;
		{
			std::lock_guard g(handles_mtx);
			local.swap(handles);
		}
		if (local.empty()) return true;

		bool joined = true;
		for (size_t i = 0; i < local.size(); i += MAXIMUM_WAIT_OBJECTS)
		{
			DWORD count = (DWORD)((std::min)(local.size() - i, (size_t)MAXIMUM_WAIT_OBJECTS));
			DWORD r = WaitForMultipleObjects(count, local.data() + i, TRUE, budget_ms);
			if (r != WAIT_OBJECT_0) joined = false;
		}
		for (HANDLE h : local) CloseHandle(h);
		return joined;
	}

#undef SAFE_TICK
}
