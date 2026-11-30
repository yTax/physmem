#pragma once

namespace inject
{
	namespace vtable
	{
		struct hook_state
		{
			uint64_t vtable_entry_addr { 0 };
			uint64_t original_fn       { 0 };
			uint64_t shellcode_addr    { 0 };
			uint64_t data_addr         { 0 };
			bool     installed         { false };
		};

		inline auto read_entry(uint64_t vtable_addr, int index) -> uint64_t
		{
			return memory::read<uint64_t>(vtable_addr + index * 8);
		}

		inline auto patch_entry(uint64_t vtable_entry_addr, uint64_t new_fn) -> bool
		{
			DWORD old_protect = 0;
			if (!shellcode::protect_remote(vtable_entry_addr, 8, PAGE_READWRITE, old_protect))
				return false;

			bool ok = shellcode::write_bytes(vtable_entry_addr, &new_fn, sizeof(new_fn));

			DWORD restored = 0;
			shellcode::protect_remote(vtable_entry_addr, 8, old_protect, restored);

			return ok;
		}

		inline auto install(hook_state& state, uint64_t vtable_addr, int index, uint64_t shellcode_addr) -> bool
		{
			uint64_t entry_addr = vtable_addr + index * 8;
			uint64_t original   = read_entry(vtable_addr, index);

			if (!original || !shellcode_addr)
				return false;

			if (!patch_entry(entry_addr, shellcode_addr))
				return false;

			state.vtable_entry_addr = entry_addr;
			state.original_fn       = original;
			state.shellcode_addr    = shellcode_addr;
			state.installed         = true;

			return true;
		}

		inline auto uninstall(hook_state& state) -> bool
		{
			if (!state.installed)
				return true;

			bool ok = patch_entry(state.vtable_entry_addr, state.original_fn);

			if (ok)
				state.installed = false;

			return ok;
		}
	}
}
