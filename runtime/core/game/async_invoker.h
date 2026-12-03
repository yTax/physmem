#pragma once

namespace async_invoker
{
	namespace impl
	{
		enum class kind : uint8_t { do_call, native };

		struct job_t
		{
			kind      k;
			uint64_t  target;                
			uint8_t   n;
			uint64_t  args[16];
			bool      is_float[16];
		};

		constexpr size_t MAX_QUEUE = 256;

		inline std::deque<job_t>       queue;
		inline std::mutex              mtx;
		inline std::condition_variable cv;
		inline std::atomic<bool>       running { false };
		inline std::thread             worker;

		inline auto exec_job(const job_t& j) -> void
		{
			if (runtime::should_stop()) return;
			TITAN_SEH_TRY
			{
				if (j.k == kind::do_call)
				{
					// Prefer the existing game-thread native queue over a fresh
					// CreateRemoteThread per call while the queue is live.
					if (invoker::natives::queue_addr != 0)
						invoker::natives::call_raw_impl(j.target, j.args, j.n, 200);
					else
						invoker::impl::do_call_raw(j.target, j.args, j.is_float, j.n);
				}
				else
				{
					invoker::natives::invoke_raw(j.target, j.args, j.n, 200);
				}
			}
			TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) { }
		}

		inline auto run() -> void
		{
			while (running.load(std::memory_order_acquire))
			{
				job_t job;
				{
					std::unique_lock lk(mtx);
					cv.wait(lk, [] { return !running.load(std::memory_order_acquire) || !queue.empty(); });
					if (!running.load(std::memory_order_acquire) && queue.empty()) return;
					if (queue.empty()) continue;
					job = std::move(queue.front());
					queue.pop_front();
				}

				exec_job(job);
			}
		}

		inline auto enqueue(job_t&& j) -> bool
		{
			{
				std::lock_guard g(mtx);
				if (!running.load(std::memory_order_acquire)) return false;
				if (queue.size() >= MAX_QUEUE) return false;
				queue.push_back(std::move(j));
			}
			cv.notify_one();
			return true;
		}

		template <typename... Args>
		inline auto build_job(kind k, uint64_t target, Args... args) -> job_t
		{
			job_t j{};
			j.k      = k;
			j.target = target;
			constexpr size_t N = sizeof...(Args);
			static_assert(N <= 16, "async_invoker supports up to 16 args");
			j.n      = (uint8_t)N;
			if constexpr (N > 0)
			{
				size_t i = 0;
				((j.args[i] = invoker::impl::to_qword(args),
				  j.is_float[i] = std::is_floating_point_v<Args>,
				  ++i), ...);
			}
			return j;
		}
	}

	inline auto start() -> void
	{
		bool expected = false;
		if (!impl::running.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
			return;
		impl::worker = std::thread(impl::run);
	}

	inline auto stop() -> void
	{
		{
			std::lock_guard g(impl::mtx);
			impl::running.store(false, std::memory_order_release);
		}
		impl::cv.notify_all();
		if (impl::worker.joinable()) impl::worker.join();
		std::lock_guard g(impl::mtx);
		impl::queue.clear();
	}

	template <typename... Args>
	inline auto fire(uint64_t fn, Args... args) -> bool
	{
		if (!fn) return false;
		return impl::enqueue(impl::build_job(impl::kind::do_call, fn, args...));
	}

	template <typename... Args>
	inline auto fire_native(uint64_t hash, Args... args) -> bool
	{
		if (!hash) return false;
		return impl::enqueue(impl::build_job(impl::kind::native, hash, args...));
	}
}
