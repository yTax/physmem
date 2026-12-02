#pragma once

// Root engine pointers published by the server init_blob. Read exactly once
// per tick/frame; inner loops continue to use the cached offsets struct.
#include <ytxw/runtime_api.h>

namespace game::runtime_slots
{
	inline auto refresh() -> void
	{
		const uint64_t world = ytxw_slot(0);
		const uint64_t replay = ytxw_slot(1);
		const uint64_t viewport = ytxw_slot(2);
		const uint64_t camera = ytxw_slot(3);

#ifndef CLIENT_DEV_LOCAL
		// Release policy: the masked table is authoritative. When WSS dies, the
		// 60s pulse expires, or tamper trips, every slot decodes to zero and
		// the four roots go dark. Never keep a stale pointer alive.
		game::offsets::world = world;
		game::offsets::replay_interface = replay;
		game::offsets::viewport = viewport;
		game::offsets::camera = camera;
#else
		if (world)    game::offsets::world = world;
		if (replay)   game::offsets::replay_interface = replay;
		if (viewport) game::offsets::viewport = viewport;
		if (camera)   game::offsets::camera = camera;
#endif
	}
}
