#pragma once

namespace features::visuals::occlusion
{
	constexpr size_t   PIXELS_PATCH  = 14;
	constexpr size_t   VISIBLE_PATCH = 16;
	constexpr size_t   SHELL_HEAD    = 32;
	constexpr size_t   FLAGS_FIXUP   = 7;
	constexpr size_t   TRAMP_FIXUP   = 24;
	constexpr uint64_t VERIFY_MS     = 500;
	constexpr uint64_t FREE_DELAY_MS = 2000;

	inline const uint8_t PIXELS_PROLOGUE[PIXELS_PATCH] = {
		0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x51, 0x48
	};

	inline const uint8_t VISIBLE_PROLOGUE[VISIBLE_PATCH] = {
		0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x48, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC0
	};

	inline const uint8_t SHELL[SHELL_HEAD] = {
		0x48, 0x85, 0xC9,
		0x74, 0x1B,
		0x8B, 0x81, 0x00, 0x00, 0x00, 0x00,
		0xA9, 0x00, 0x00, 0x00, 0x20,
		0x74, 0x0E,
		0xFF, 0x25, 0x00, 0x00, 0x00, 0x00,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	};

	inline const uint8_t PIXELS_TAIL[]  = { 0x83, 0xC8, 0xFF, 0xC3 };
	inline const uint8_t VISIBLE_TAIL[] = { 0x32, 0xC0, 0xC3 };

	struct pending_t
	{
		uint64_t addr;
		uint64_t at;
	};

	inline std::mutex                     mtx;
	inline inject::trampoline::hook_state hook_pixels {};
	inline inject::trampoline::hook_state hook_visible {};
	inline uint8_t                        branch_saved[6] = {};
	inline uint8_t                        branch_len = 0;
	inline bool                           branch_ours = false;
	inline bool                           armed       = false;
	inline uint64_t                       verify_ms   = 0;
	inline std::vector<pending_t>         pending;

	inline auto wanted() -> bool
	{
		// Original titan-external visibility path: patch the game's own
		// visibility helpers and query branch. No CPed state is written, so
		// nothing can be picked up by a server-side entity check.
		return settings::visibility::need_occlusion();
	}

	inline auto patch_branch() -> bool
	{
		const uint64_t at = game::offsets::is_vis::query_branch;
		if (!at) return false;

		uint8_t cur[6] = {};
		if (!memory::patch::safe_read(at, cur, sizeof(cur))) return false;

		uint8_t len = game::offsets::is_vis::query_branch_len;
		if (len != 2 && len != 6)
		{
			if (cur[0] == 0x74 || cur[0] == 0x75) len = 2;
			else if (cur[0] == 0x0F && (cur[1] == 0x84 || cur[1] == 0x85)) len = 6;
			else return false;
		}

		bool already = true;
		for (uint8_t i = 0; i < len; ++i)
		{
			if (cur[i] != 0x90)
			{
				already = false;
				break;
			}
		}
		if (already)
		{
			branch_len = len;
			return true;
		}

		if (len == 2)
		{
			if (cur[0] != 0x74) return false;
			static constexpr uint8_t NOPS[2] = { 0x90, 0x90 };
			if (!memory::patch::write_raw(at, NOPS, sizeof(NOPS))) return false;
		}
		else
		{
			if (cur[0] != 0x0F || cur[1] != 0x84) return false;
			static constexpr uint8_t NOPS[6] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
			if (!memory::patch::write_raw(at, NOPS, sizeof(NOPS))) return false;
		}

		memcpy(branch_saved, cur, len);
		branch_len = len;
		branch_ours = true;
		DEV_LOG("occlusion: branch patched len=%u", (unsigned)len);
		return true;
	}

	inline auto restore_branch() -> void
	{
		if (!branch_ours) return;
		branch_ours = false;

		const uint64_t at = game::offsets::is_vis::query_branch;
		if (!at) return;

		const uint8_t len = branch_len ? branch_len : 2;
		uint8_t cur[6] = {};
		if (!memory::patch::safe_read(at, cur, len)) return;
		for (uint8_t i = 0; i < len; ++i)
			if (cur[i] != 0x90) return;

		memory::patch::write_raw(at, branch_saved, len);
		branch_len = 0;
	}

	inline auto prepare(uint64_t fn, const uint8_t* clean, size_t length) -> bool
	{
		uint8_t head[VISIBLE_PATCH] = {};
		if (!memory::patch::safe_read(fn, head, length)) return false;
		if (memcmp(head, clean, length) == 0) return true;

		const bool stale = head[0] == 0xFF && head[1] == 0x25 && head[2] == 0 && head[3] == 0 && head[4] == 0 && head[5] == 0;
		if (!stale) return false;

		memory::patch_guard g;
		DWORD old_protect = 0, restored = 0;
		if (!inject::shellcode::protect_remote(fn, length, PAGE_EXECUTE_READWRITE, old_protect)) return false;
		const bool ok = inject::shellcode::write_bytes(fn, clean, length);
		inject::shellcode::protect_remote(fn, length, memory::executable_protection(old_protect), restored);
		return ok;
	}

	inline auto install(inject::trampoline::hook_state& state, uint64_t fn, const uint8_t* clean, size_t length, const uint8_t* tail, size_t tail_size) -> bool
	{
		if (state.installed) return true;
		if (!fn || !prepare(fn, clean, length)) return false;

		uint8_t shell[SHELL_HEAD + sizeof(PIXELS_TAIL)] = {};
		memcpy(shell, SHELL, SHELL_HEAD);
		memcpy(shell + SHELL_HEAD, tail, tail_size);

		const uint32_t flags = game::offsets::is_vis::ped_flags_off;
		memcpy(shell + FLAGS_FIXUP, &flags, sizeof(flags));

		state = {};
		return inject::trampoline::install(state, fn, length, shell, SHELL_HEAD + tail_size,
			{ { TRAMP_FIXUP, inject::trampoline::SELF_TRAMPOLINE } });
	}

	inline auto remove(inject::trampoline::hook_state& state) -> void
	{
		if (!state.installed) return;
		if (!inject::trampoline::uninstall(state, false)) return;

		const uint64_t now = (uint64_t)GetTickCount64();
		pending.push_back({ state.trampoline_addr, now });
		pending.push_back({ state.shellcode_addr,  now });
		state = {};
	}

	inline auto collect(bool force) -> void
	{
		const uint64_t now = (uint64_t)GetTickCount64();
		for (auto it = pending.begin(); it != pending.end();)
		{
			if (force || now - it->at >= FREE_DELAY_MS)
			{
				inject::shellcode::free_remote(it->addr);
				it = pending.erase(it);
			}
			else ++it;
		}
	}

	inline auto shutdown() -> void
	{
		std::lock_guard g(mtx);

		const bool hooked = hook_pixels.installed || hook_visible.installed;
		remove(hook_pixels);
		remove(hook_visible);
		restore_branch();

		if (hook_pixels.installed || hook_visible.installed) return;
		// Free both remote caves synchronously: no delayed-free leak survives
		// Panic and the game process is clean before the handle closes.
		collect(true);
		(void)hooked;
	}

	inline auto reset() -> void
	{
		std::lock_guard g(mtx);
		hook_pixels  = {};
		hook_visible = {};
		branch_ours  = false;
		branch_len   = 0;
		armed        = false;
		verify_ms    = 0;
		pending.clear();
	}

	inline auto tick() -> void
	{
		std::lock_guard g(mtx);
		collect(false);

		if (!armed)
		{
			if (!wanted()) return;
			armed = true;
		}

		const uint64_t now = (uint64_t)GetTickCount64();
		if (verify_ms && now - verify_ms < VERIFY_MS) return;
		verify_ms = now;

		namespace iv = game::offsets::is_vis;

		// The pixel/visible shells key off CPed flag 0x20000000. The game does
		// not set that flag on remote players, so the shells force every one
		// of them to "not visible". Only the branch patch is installed: it
		// makes the game run its own query path for every ped without writing
		// any entity state.
		const bool branch = patch_branch();
		vis_diag::tick(iv::pixel_count_fn, iv::is_visible_fn,
			hook_pixels.installed, hook_visible.installed, branch);
		if (!branch)
			DEV_LOG("occlusion: branch patch failed len=%u", (unsigned)iv::query_branch_len);
	}
}
