#pragma once

namespace stream_proof
{
	namespace defs
	{
		constexpr DWORD WDA_CLEAR   = 0x00;
		constexpr DWORD WDA_EXCLUDE = 0x11;
	}

	inline std::atomic<bool> applied{ false };
	inline std::atomic<bool> shutting_down{ false };
	inline std::atomic<HWND> applied_hwnd{ nullptr };
	inline std::atomic<ULONGLONG> last_verify_ms{ 0 };
	inline std::atomic<bool> failure_logged{ false };

	// Final teardown path. After this runs the render loop must never put the
	// affinity back on, even if it survives cleanup for another frame.
	inline auto force_off() -> void
	{
		shutting_down.store(true, std::memory_order_release);

		if (auto h = globals::def::overlay_window)
		{
			// The window is normally destroyed immediately after this, but
			// verify the clear anyway so a surviving render loop cannot leave
			// a WDA flag behind for a post-panic scan.
			for (int attempt = 0; attempt < 3; ++attempt)
			{
				import::call::set_window_display_affinity(h, defs::WDA_CLEAR);
				DWORD current = 0xFFFFFFFF;
				if (import::call::get_window_display_affinity(h, &current) && current == defs::WDA_CLEAR)
					break;
			}
		}

		applied.store(false, std::memory_order_release);
		applied_hwnd.store(nullptr, std::memory_order_release);
	}

	inline auto cleanup() -> void
	{
		force_off();
	}

	// Fresh overlay instance (first launch or a clean reinitialize). The
	// panic path keeps shutting_down set so a surviving render loop cannot
	// put the affinity back.
	inline auto reset() -> void
	{
		shutting_down.store(false, std::memory_order_release);
		applied.store(false, std::memory_order_release);
		applied_hwnd.store(nullptr, std::memory_order_release);
		last_verify_ms.store(0, std::memory_order_release);
		failure_logged.store(false, std::memory_order_release);
	}

	inline auto sync() -> void
	{
		if (shutting_down.load(std::memory_order_acquire))
			return;

		HWND hwnd = globals::def::overlay_window;
		if (!hwnd)
		{
			applied.store(false, std::memory_order_release);
			applied_hwnd.store(nullptr, std::memory_order_release);
			return;
		}

		bool want = settings::misc::stream_proof();

#ifdef CLIENT_DEV_LOCAL
		// Parsec/OBS capture honors WDA_EXCLUDE_FROM_CAPTURE, which makes the
		// dev menu invisible to the remote viewer. Dev builds default to off;
		// set TITAN_DEV_STREAMPROOF=1 before launch to exercise the real path.
		static const bool dev_force_off = []() -> bool
		{
			char value[8] = {};
			const DWORD len = GetEnvironmentVariableA("TITAN_DEV_STREAMPROOF", value, sizeof(value));
			return !(len == 1 && value[0] == '1');
		}();
		if (dev_force_off)
		{
			want = false;
			static bool logged = false;
			if (!logged)
			{
				logged = true;
				DEV_LOG("stream_proof: dev override off (set TITAN_DEV_STREAMPROOF=1 to test it)");
			}
		}
#endif

		const ULONGLONG now = GetTickCount64();
		const bool state_changed  = want != applied.load(std::memory_order_acquire);
		const bool window_changed = hwnd != applied_hwnd.load(std::memory_order_acquire);
		const bool verify_due     = now - last_verify_ms.load(std::memory_order_acquire) >= 2000;

		if (!state_changed && !window_changed && !verify_due)
			return;

		// Re-read the kernel-side state before writing. This catches a lost
		// affinity after hide/show, a DWM reset, or a driver reset without
		// hammering SetWindowDisplayAffinity every frame.
		const DWORD desired = want ? defs::WDA_EXCLUDE : defs::WDA_CLEAR;
		DWORD current = defs::WDA_CLEAR;
		if (import::call::get_window_display_affinity(hwnd, &current) && current == desired)
		{
			applied.store(want, std::memory_order_release);
			applied_hwnd.store(hwnd, std::memory_order_release);
			last_verify_ms.store(now, std::memory_order_release);
			failure_logged.store(false, std::memory_order_release);
			return;
		}

		if (import::call::set_window_display_affinity(hwnd, desired))
		{
			applied.store(want, std::memory_order_release);
			applied_hwnd.store(hwnd, std::memory_order_release);
			last_verify_ms.store(now, std::memory_order_release);
			failure_logged.store(false, std::memory_order_release);
			return;
		}

		// A failed write must stay retryable. Do not report stream-proofed.
		applied.store(false, std::memory_order_release);
		applied_hwnd.store(nullptr, std::memory_order_release);
		last_verify_ms.store(now - 1500, std::memory_order_release);

		if (!failure_logged.exchange(true, std::memory_order_acq_rel))
		{
#ifdef DEV_LOG
			DEV_LOG("stream_proof: SetWindowDisplayAffinity hwnd=%p desired=%lu failed gle=%lu",
				hwnd, (unsigned long)desired, (unsigned long)GetLastError());
#endif
		}
	}
}
