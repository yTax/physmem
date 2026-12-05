#pragma once

#include <windows.h>

#include <mutex>

namespace memory
{
	// Serializes every remote game-code patch window. Features used to keep
	// separate locks, so two hooks on the same page could capture each other's
	// temporary PAGE_READWRITE as the "old" protection and restore it after the
	// write, leaving the page non-executable.
	inline auto patch_lock() -> std::mutex&
	{
		static std::mutex lock;
		return lock;
	}

	// A patch target is verified executable before the write, so the restore
	// must stay executable even if the captured protection was a transient RW.
	inline auto executable_protection(uint32_t saved) -> uint32_t
	{
		constexpr uint32_t exec_mask = PAGE_EXECUTE | PAGE_EXECUTE_READ |
			PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
		return (saved & exec_mask) ? saved : PAGE_EXECUTE_READ;
	}
}
