#pragma once

#include <impl/memory/patch_lock.h>

namespace inject
{
	namespace trampoline
	{
		struct hook_state
		{
			uint64_t target          { 0 };
			size_t   patch_size      { 0 };
			uint8_t  saved_bytes[32] {};
			uint64_t trampoline_addr { 0 };
			uint64_t shellcode_addr  { 0 };
			bool     installed       { false };
		};

		inline constexpr uint64_t SELF_TRAMPOLINE = 0xDEADBEEFF00DCAFEull;

		struct fixup_t
		{
			size_t   where;
			uint64_t value;
		};

		struct rel32_t
		{
			size_t disp_offset;
			size_t instr_end;
		};

		inline auto install(
			hook_state& state,
			uint64_t target,
			size_t patch_size,
			const uint8_t* shellcode_local,
			size_t shellcode_size,
			std::initializer_list<fixup_t>  fixups   = {},
			std::initializer_list<rel32_t>  rel32s   = {}
		) -> bool
		{

			if (state.installed || patch_size < 12 || patch_size > sizeof(state.saved_bytes))
				return false;

			if (!ytxw::wow64::read(memory::def::process_handle, target,
					state.saved_bytes, patch_size, nullptr))
				return false;

			state.target     = target;
			state.patch_size = patch_size;

			const size_t trampoline_size = patch_size + 6 + 8;
			state.trampoline_addr = (rel32s.size() > 0)
				? shellcode::alloc_near(target, trampoline_size)
				: shellcode::alloc_remote(trampoline_size);
			if (!state.trampoline_addr)
				return false;

			std::vector<uint8_t> tramp(trampoline_size);
			memcpy(tramp.data(), state.saved_bytes, patch_size);

			for (const auto& r : rel32s)
			{
				if (r.disp_offset + 4 > patch_size || r.instr_end > patch_size)
					return false;
				int32_t old_disp     = *reinterpret_cast<int32_t*>(&tramp[r.disp_offset]);
				int64_t orig_target  = (int64_t)target + (int64_t)r.instr_end + old_disp;
				int64_t new_relative = orig_target - ((int64_t)state.trampoline_addr + (int64_t)r.instr_end);
				if (new_relative > INT32_MAX || new_relative < INT32_MIN)
					return false;
				*reinterpret_cast<int32_t*>(&tramp[r.disp_offset]) = (int32_t)new_relative;
			}

			tramp[patch_size + 0] = 0xFF;
			tramp[patch_size + 1] = 0x25;
			*reinterpret_cast<uint32_t*>(&tramp[patch_size + 2]) = 0;
			*reinterpret_cast<uint64_t*>(&tramp[patch_size + 6]) = target + patch_size;

			if (!shellcode::write_bytes(state.trampoline_addr, tramp.data(), trampoline_size))
				return false;
			if (!shellcode::make_executable(state.trampoline_addr, trampoline_size))
				return false;

			state.shellcode_addr = shellcode::alloc_remote(shellcode_size);
			if (!state.shellcode_addr)
				return false;

			std::vector<uint8_t> shell(shellcode_size);
			memcpy(shell.data(), shellcode_local, shellcode_size);

			for (const auto& fx : fixups)
			{
				if (fx.where + 8 > shellcode_size)
					return false;
				uint64_t v = (fx.value == SELF_TRAMPOLINE) ? state.trampoline_addr : fx.value;
				*reinterpret_cast<uint64_t*>(&shell[fx.where]) = v;
			}

			if (!shellcode::write_bytes(state.shellcode_addr, shell.data(), shellcode_size))
				return false;
			if (!shellcode::make_executable(state.shellcode_addr, shellcode_size))
				return false;

			std::vector<uint8_t> full_patch(patch_size, 0x90);
			if (patch_size >= 14)
			{
				full_patch[0] = 0xFF; full_patch[1] = 0x25;
				*reinterpret_cast<uint32_t*>(&full_patch[2]) = 0;
				*reinterpret_cast<uint64_t*>(&full_patch[6]) = state.shellcode_addr;
			}
			else
			{
				full_patch[0]  = 0x48; full_patch[1] = 0xB8;
				*reinterpret_cast<uint64_t*>(&full_patch[2]) = state.shellcode_addr;
				full_patch[10] = 0x50;
				full_patch[11] = 0xC3;
			}

			bool ok = false;
			{
				memory::patch_guard guard;
				DWORD old_protect = 0;
				if (!shellcode::protect_remote(target, patch_size,
						PAGE_EXECUTE_READWRITE, old_protect))
					return false;

				ok = shellcode::write_bytes(target, full_patch.data(),
					patch_size);

				DWORD restored = 0;
				if (!shellcode::protect_remote(target, patch_size,
						memory::executable_protection(old_protect), restored))
					shellcode::protect_remote(target, patch_size,
						PAGE_EXECUTE_READ, restored);
			}

			if (!ok)
				return false;

#if !defined(_M_IX86)
			FlushInstructionCache(memory::def::process_handle,
				reinterpret_cast<LPCVOID>(target), patch_size);
#endif
			state.installed = true;
			return true;
		}

		inline auto uninstall(hook_state& state, bool release = true) -> bool
		{
			if (!state.installed)
				return true;

			bool ok = false;
			{
				memory::patch_guard guard;
				DWORD old_protect = 0;
				if (!shellcode::protect_remote(state.target,
						state.patch_size, PAGE_EXECUTE_READWRITE, old_protect))
					return false;

				ok = shellcode::write_bytes(state.target, state.saved_bytes,
					state.patch_size);

				DWORD restored = 0;
				if (!shellcode::protect_remote(state.target, state.patch_size,
						memory::executable_protection(old_protect), restored))
					shellcode::protect_remote(state.target, state.patch_size,
						PAGE_EXECUTE_READ, restored);
			}

			if (ok)
			{
#if !defined(_M_IX86)
				FlushInstructionCache(memory::def::process_handle,
					reinterpret_cast<LPCVOID>(state.target), state.patch_size);
#endif
				if (release)
				{
					// Let any game thread whose RIP is already inside the
					// prologue trampoline return to target + patch_size before
					// the cave is released.
					std::this_thread::sleep_for(std::chrono::milliseconds(20));
					shellcode::free_remote(state.trampoline_addr);
					shellcode::free_remote(state.shellcode_addr);
				}
				state.installed = false;
			}

			return ok;
		}
	}
}
