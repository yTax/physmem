#pragma once

namespace stream_proof
{
	namespace defs
	{
		constexpr DWORD WDA_EXCLUDE = 0x11;
	}

	inline std::atomic<bool> applied{ false };

	inline auto cleanup() -> void
	{
		if (auto h = globals::def::overlay_window)
			import::call::set_window_display_affinity(h, 0);
		applied.store(false);
	}

	inline auto sync() -> void
	{
		const bool want = settings::misc::stream_proof();
		if (want == applied.load()) return;

		HWND hwnd = globals::def::overlay_window;
		if (!hwnd) return;

		// Only record the state when Win32 accepted it. A failed WDA_EXCLUDE
		// must stay retried instead of being reported as stream-proofed.
		if (import::call::set_window_display_affinity(hwnd,
			want ? defs::WDA_EXCLUDE : 0))
			applied.store(want);
	}
}
