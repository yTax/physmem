#pragma once

namespace features::legit::silent_aim::aim_spoof
{
	constexpr uint64_t IS_PLAYER_FREE_AIMING             = 0x2E397FD2ECD37C87;
	constexpr uint64_t IS_BULLET_IN_AREA                 = 0x3F2023999AD51C1F;
	constexpr uint64_t HAS_ENTITY_CLEAR_LOS_TO_ENTITY    = 0xFCDFF7B72D23A1AC;
	constexpr uint64_t HAS_ENTITY_CLEAR_LOS_TO_ENTITY_2  = 0x394BDE2A7BBA031E;
	constexpr uint64_t GET_SCREEN_COORD_FROM_WORLD_COORD = 0x34E82F05DF2974F5;

	constexpr uint64_t RESOLVE_MS  = 1000;

	enum slot_idx : size_t { SLOT_FREE_AIMING, SLOT_BULLET, SLOT_LOS, SLOT_LOS_2, SLOT_SCREEN, SLOT_COUNT };

	struct slot_t
	{
		uint64_t hash;
		bool     void_ret;
		uint64_t handler;
		bool     patched;
	};

	inline slot_t slots[SLOT_COUNT] = {
		{ IS_PLAYER_FREE_AIMING,             false, 0, false },
		{ IS_BULLET_IN_AREA,                 false, 0, false },
		{ HAS_ENTITY_CLEAR_LOS_TO_ENTITY,    false, 0, false },
		{ HAS_ENTITY_CLEAR_LOS_TO_ENTITY_2,  false, 0, false },
		{ GET_SCREEN_COORD_FROM_WORLD_COORD, true,  0, false },
	};

	inline std::mutex mtx;
	inline uint64_t   cur_local  = 0;
	inline uint64_t   cur_target = 0;
	inline uint64_t   resolve_ms = 0;
	inline bool       written    = false;

	inline auto scratch(size_t i) -> uint64_t
	{
		return invoker::natives::queue_addr + invoker::natives::Q_SCRATCH + i * 8;
	}

	inline auto resolve_one(slot_t& s) -> void
	{
		uint64_t args[6] = {};
		size_t   n       = 0;
		switch (s.hash)
		{
		case IS_PLAYER_FREE_AIMING:             n = 1; break;
		case IS_BULLET_IN_AREA:                 n = 5; break;
		case HAS_ENTITY_CLEAR_LOS_TO_ENTITY:
		case HAS_ENTITY_CLEAR_LOS_TO_ENTITY_2:  args[2] = 17; n = 3; break;
		case GET_SCREEN_COORD_FROM_WORLD_COORD: args[3] = scratch(0); args[4] = scratch(1); n = 5; break;
		}
		const uint64_t h = invoker::natives::handler_of(s.hash, args, n);
		if (!h || !game::is_valid_ptr(h)) return;
		s.handler = h;
		if (hook::is_native_bool(h) || (s.void_ret && memory::read<uint8_t>(h) == 0xC3))
			s.patched = true;
	}

	inline auto resolve(uint64_t now) -> void
	{
		if (!invoker::natives::queue_addr) return;
		bool missing = false;
		for (auto& s : slots) if (!s.handler) missing = true;
		if (!missing) return;
		if (resolve_ms && now - resolve_ms < RESOLVE_MS) return;
		resolve_ms = now;
		for (auto& s : slots) if (!s.handler) resolve_one(s);
	}

	inline auto set_patch(slot_t& s, bool on) -> void
	{
		if (!s.handler || s.patched == on) return;
		if (on)
		{
			if (s.void_ret ? hook::native_return(s.handler) : hook::native_bool(s.handler, true)) s.patched = true;
		}
		else if (hook::restore(s.handler))
			s.patched = false;
	}

	inline auto set_live_patches(bool) -> void
	{
		// 10527 canary: the four native handler patches are disabled after the
		// GTAProcess+0x13BC execute trap. The direct aim-target write and the
		// bullet-bending hook remain.
	}

	inline auto write_target(uint64_t local, uint64_t target) -> void
	{
		auto pi = ((game::remote_ptr<game::c_ped>)local)->player_info();
		if (!pi) return;
		const uint64_t addr = (uint64_t)pi + game::offsets::ped::aim_target;
		if (memory::read<uint64_t>(addr) != target) memory::write<uint64_t>(addr, target);
	}

	// The internal TCI aim-target setter/clearer is guarded by adhesive. Calling
	// it through the invoker from our own thread trips its early-exit trap at
	// GTAProcess+0x101C/+0x1028. Keep the aim spoof local; the direct
	// CPlayerInfo write above and the bullet-bending hook do not need it.

	inline auto install() -> bool
	{
		std::lock_guard g(mtx);
		resolve((uint64_t)GetTickCount64());
		return invoker::natives::queue_addr != 0;
	}

	inline auto set_target(uint64_t local, uint64_t target) -> void
	{
		std::lock_guard g(mtx);
		if (!local || !target) return;
		resolve((uint64_t)GetTickCount64());
		if (written && cur_local && cur_local != local)
			write_target(cur_local, 0);
		cur_local  = local;
		cur_target = target;
		write_target(local, target);
		written = true;
		set_live_patches(true);
	}

	inline auto set_free_aiming(bool on) -> void
	{
		std::lock_guard g(mtx);
		set_patch(slots[SLOT_FREE_AIMING], on);
	}

	inline auto clear() -> void
	{
		std::lock_guard g(mtx);
		set_live_patches(false);
		set_patch(slots[SLOT_FREE_AIMING], false);
		if (cur_local)
		{
			if (written) write_target(cur_local, 0);
		}
		written    = false;
		cur_target = 0;
	}

	inline auto uninstall() -> void { clear(); }
	inline auto shutdown()  -> void { clear(); }

	inline auto reset() -> void
	{
		std::lock_guard g(mtx);
		for (auto& s : slots) { s.handler = 0; s.patched = false; }
		cur_local = cur_target = resolve_ms = 0;
		written = false;
	}
}
