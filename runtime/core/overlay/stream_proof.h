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
