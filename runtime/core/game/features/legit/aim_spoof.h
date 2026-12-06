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
		uint64_t slot;
		uint64_t original;
		uint64_t thunk;
		bool     swapped;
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
		s.slot = invoker::natives::slot_for_handler(h);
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

	inline auto make_native_thunk(bool void_ret) -> uint64_t
	{
		static uint64_t bool_thunk = 0;
		static uint64_t void_thunk = 0;
		uint64_t& ref = void_ret ? void_thunk : bool_thunk;
		if (ref) return ref;

		static const uint8_t bool_code[11] = {
			0x48, 0x8B, 0x01, 0x48, 0xC7, 0x00, 0x01, 0x00, 0x00, 0x00, 0xC3
		};
		static const uint8_t void_code[1] = { 0xC3 };
		const uint8_t* code = void_ret ? void_code : bool_code;
		const size_t   len  = void_ret ? sizeof(void_code) : sizeof(bool_code);

		const uint64_t cave = inject::shellcode::alloc_remote(len, PAGE_READWRITE);
		if (!cave) return 0;
		if (!inject::shellcode::write_bytes(cave, code, len) ||
			!inject::shellcode::make_executable(cave, len))
		{
			inject::shellcode::free_remote(cave);
			return 0;
		}
		ref = cave;
		return ref;
	}

	inline auto set_patch(slot_t& s, bool on) -> void
	{
		if (!s.handler || on == s.swapped) return;

		if (!s.slot)
			s.slot = invoker::natives::slot_for_handler(s.handler);
		if (!s.slot) return;

		if (on)
		{
			if (!s.thunk)
				s.thunk = make_native_thunk(s.void_ret);
			if (!s.thunk) return;

			const uint64_t current = memory::read<uint64_t>(s.slot);
			if (!current) return;
			s.original = current;
			if (memory::write<uint64_t>(s.slot, s.thunk))
				s.swapped = true;
		}
		else if (s.original)
		{
			if (memory::write<uint64_t>(s.slot, s.original))
				s.swapped = false;
		}
	}

	inline auto set_live_patches(bool on) -> void
	{
		set_patch(slots[SLOT_BULLET], on);
		set_patch(slots[SLOT_LOS],    on);
		set_patch(slots[SLOT_LOS_2],  on);
		set_patch(slots[SLOT_SCREEN], on);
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
		for (auto& s : slots)
		{
			if (s.swapped && s.slot && s.original)
				memory::write<uint64_t>(s.slot, s.original);
			s.handler  = 0;
			s.patched  = false;
			s.slot     = 0;
			s.original = 0;
			s.thunk    = 0;
			s.swapped  = false;
		}
		cur_local = cur_target = resolve_ms = 0;
		written = false;
	}
}
