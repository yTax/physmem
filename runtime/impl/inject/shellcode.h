#pragma once

namespace inject
{
	namespace shellcode
	{
		inline auto alloc_remote(size_t size, DWORD protect = PAGE_READWRITE) -> uint64_t
		{
			uint64_t base = 0;
			if (!ytxw::wow64::allocate(memory::def::process_handle, &base, size, protect))
				return 0;
			return base;
		}

		inline auto alloc_near(uint64_t near_addr, size_t size, DWORD protect = PAGE_READWRITE) -> uint64_t
		{
			constexpr uint64_t step      = 0x10000;
			constexpr uint64_t range     = 0x70000000;
			constexpr uint64_t low_limit  = 0x0000000000010000ull;
			constexpr uint64_t high_limit = 0x00007FFFFFFEFFFFull;

			uint64_t base = (near_addr / step) * step;

			for (int dir = -1; dir <= 1; dir += 2)
			{
				for (uint64_t off = step; off <= range; off += step)
				{
					uint64_t hint = (dir < 0) ? (base - off) : (base + off);
					if (hint < low_limit || hint + size > high_limit) continue;

					uint64_t got = hint;
					if (ytxw::wow64::allocate(memory::def::process_handle, &got, size, protect))
					{
						int64_t delta = static_cast<int64_t>(got) - static_cast<int64_t>(near_addr);
						if (delta > -0x80000000LL && delta < 0x80000000LL)
							return got;
						ytxw::wow64::release(memory::def::process_handle, got, 0);
					}
				}
			}
			return 0;
		}

		inline auto free_remote(uint64_t addr) -> void
		{
			if (!addr)
				return;

			ytxw::wow64::release(memory::def::process_handle, addr, 0);
		}

		inline auto write_bytes(uint64_t remote_addr, const void* local, size_t size) -> bool
		{
			return ytxw::wow64::write(memory::def::process_handle, remote_addr, local, size, nullptr);
		}

		inline auto protect_remote(uint64_t addr, size_t size, DWORD new_protect, DWORD& old_protect) -> bool
		{
			uint32_t old = 0;
			const bool ok = ytxw::wow64::protect(memory::def::process_handle, addr,
				size, new_protect, &old);
			old_protect = (DWORD)old;
			return ok;
		}

		// W^X: every remote cave is allocated PAGE_READWRITE, filled, then
		// flipped to PAGE_EXECUTE_READ before the first instruction runs.
		inline auto make_executable(uint64_t addr, size_t size) -> bool
		{
			if (!addr || !size) return false;
			DWORD old_protect = 0;
			if (!protect_remote(addr, size, PAGE_EXECUTE_READ, old_protect))
				return false;
#if !defined(_M_IX86)
			FlushInstructionCache(memory::def::process_handle,
				reinterpret_cast<LPCVOID>(addr), size);
#endif
			return true;
		}

		inline auto patch_rip_loads(uint8_t* local_code, size_t code_size, uint64_t remote_base, uint64_t local_data_symbol, uint64_t remote_data_addr, int skip_first_n = 0) -> int
		{
			int patched = 0;
			int matches = 0;

			for (size_t i = 0; i + 7 <= code_size; i++)
			{
				if (local_code[i] != 0x48 || local_code[i + 1] != 0x8B || local_code[i + 2] != 0x05)
					continue;

				uint64_t instr_local = (uint64_t)(local_code + i);
				int32_t  disp_local  = *(int32_t*)(local_code + i + 3);
				uint64_t ref_local   = instr_local + 7 + disp_local;

				if (ref_local != local_data_symbol)
					continue;

				matches++;
				if (matches <= skip_first_n)
					continue;

				uint64_t instr_remote = remote_base + i;
				int32_t  new_disp     = (int32_t)((int64_t)remote_data_addr - (int64_t)(instr_remote + 7));

				if (write_bytes(instr_remote + 3, &new_disp, sizeof(new_disp)))
					patched++;
			}

			return patched;
		}

		inline auto write_with_fixups(void* local_start, void* local_end, uint64_t remote_base, const std::vector<std::pair<uint64_t, uint64_t>>& rip_fixups) -> bool
		{
			size_t size = (uint8_t*)local_end - (uint8_t*)local_start;

			if (!write_bytes(remote_base, local_start, size))
				return false;

			for (const auto& [local_sym, remote_target] : rip_fixups)
			{
				if (patch_rip_loads((uint8_t*)local_start, size, remote_base, local_sym, remote_target) == 0)
					return false;
			}

			return true;
		}
	}
}
