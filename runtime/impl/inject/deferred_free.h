#pragma once

namespace inject::deferred_free
{
	struct pending
	{
		uint64_t cave_addr;
		HANDLE   thread;
	};

	inline std::mutex           mtx;
	inline std::vector<pending> queue;
	inline std::atomic<uint64_t> tick_last_ms{ 0 };

	inline auto push(uint64_t cave, HANDLE th) -> void
	{
		if (!cave || !th) return;
		std::lock_guard g(mtx);
		queue.push_back({ cave, th });
	}

	inline auto tick() -> void
	{
		uint64_t now = (uint64_t)GetTickCount64();
		if (now - tick_last_ms.load(std::memory_order_relaxed) < 500) return;
		tick_last_ms.store(now, std::memory_order_relaxed);

		std::lock_guard g(mtx);
		auto it = queue.begin();
		while (it != queue.end())
		{
			DWORD ec = 0;
			if (import::call::get_exit_code_thread(it->thread, &ec) && ec != STILL_ACTIVE)
			{
				import::call::close_handle(it->thread);
				inject::shellcode::free_remote(it->cave_addr);
				it = queue.erase(it);
			}
			else
			{
				++it;
			}
		}
	}

	// Panic path: take ownership of every queued cave, wait a bounded slice
	// for its thread, then force the thread down before release. Called before
	// the game process handle is closed so no cave outlives the runtime.
	inline auto flush_all(uint32_t wait_ms = 700) -> void
	{
		std::vector<pending> local;
		{
			std::lock_guard g(mtx);
			local.swap(queue);
		}
		if (local.empty()) return;

		const uint64_t deadline = (uint64_t)GetTickCount64() + wait_ms;
		for (auto& p : local)
		{
			uint64_t now = (uint64_t)GetTickCount64();
			DWORD slice = now < deadline ? (DWORD)(deadline - now) : 0;
			DWORD w = import::call::wait_for_single_object(p.thread, slice);
			if (w != WAIT_OBJECT_0)
			{
				// Our own remote call thread: stopping it here is safer than
				// freeing code underneath a running instruction pointer.
				TerminateThread(p.thread, 0);
				import::call::wait_for_single_object(p.thread, 50);
			}
			import::call::close_handle(p.thread);
			inject::shellcode::free_remote(p.cave_addr);
		}
	}
}
