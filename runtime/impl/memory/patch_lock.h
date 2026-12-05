#pragma once

#include <windows.h>

namespace memory
{
	// One process-wide lock for every remote game-code patch window. A plain
	// SRWLOCK avoids the CRT static-initialization guard because the runtime is
	// built with /Zc:threadSafeInit- and registers no atexit destructor.
	inline SRWLOCK g_patch_lock{};

	class patch_guard
	{
	public:
		patch_guard() { AcquireSRWLockExclusive(&g_patch_lock); }
		~patch_guard() { ReleaseSRWLockExclusive(&g_patch_lock); }

		patch_guard(const patch_guard&) = delete;
		patch_guard& operator=(const patch_guard&) = delete;
	};

	// A patch target is verified executable before the write, so the restore
	// must stay executable even if the captured protection was a transient RW.
	inline auto executable_protection(uint32_t saved) -> uint32_t
	{
		constexpr uint32_t exec_mask = PAGE_EXECUTE | PAGE_EXECUTE_READ |
			PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
		return (saved & exec_mask) ? saved : PAGE_EXECUTE_READ;
	}
}
