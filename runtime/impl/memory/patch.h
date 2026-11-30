#pragma once

namespace memory
{

	namespace patch
	{
		constexpr uint8_t nop_byte   = 0x90;
		constexpr size_t  max_length = 32;

		struct entry_t
		{
			uint64_t addr                     = 0;
			size_t   length                   = 0;
			uint8_t  original [max_length]    = {};
			uint8_t  expected [max_length]    = {};
			bool     original_valid           = false;
			bool     applied                  = false;
		};

		inline auto is_valid_code(uint64_t addr, size_t length) -> bool
		{
			if (!addr || !length || length > max_length) return false;
			if (addr < 0x10000ull || addr >= 0x00007FFFFFFEFFFFull) return false;

			MEMORY_BASIC_INFORMATION mbi{};
			SIZE_T ret_len = 0;
			if (import::call::nt_query_virtual_memory(def::process_handle, (PVOID)addr, 0, &mbi, sizeof(mbi), &ret_len) != 0)
				return false;
			if (mbi.State != MEM_COMMIT) return false;

			constexpr DWORD exec_mask = PAGE_EXECUTE | PAGE_EXECUTE_READ
			                          | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
			if ((mbi.Protect & exec_mask) == 0) return false;

			uint64_t region_end = (uint64_t)mbi.BaseAddress + mbi.RegionSize;
			if (addr + length > region_end) return false;
			return true;
		}

		inline auto safe_read(uint64_t addr, uint8_t* out, size_t length) -> bool
		{
			SIZE_T got = 0;
			if (import::call::nt_read_virtual_memory(def::process_handle, (PVOID)addr, out, length, &got) != 0)
				return false;

			return got == length;
		}

		inline auto write_raw(uint64_t addr, const uint8_t* bytes, size_t length) -> bool
		{
			if (!bytes || !length) return false;
			if (!is_valid_code(addr, length)) return false;

			PVOID  base     = (PVOID)addr;
			SIZE_T reg_size = length;
			ULONG  old_protect = 0;
			if (import::call::nt_protect_virtual_memory(def::process_handle, &base, &reg_size, PAGE_READWRITE, &old_protect) != 0)
				return false;

			bool ok = import::call::nt_write_virtual_memory(def::process_handle, (PVOID)addr, (PVOID)bytes, length, nullptr) == 0;

			if (ok)
			{
				uint8_t check[max_length];
				if (!safe_read(addr, check, length)) ok = false;
				else if (memcmp(check, bytes, length) != 0) ok = false;
			}

			ULONG tmp = 0;
			import::call::nt_protect_virtual_memory(def::process_handle, &base, &reg_size, old_protect, &tmp);
			return ok;
		}

		inline auto is_all_zero(const uint8_t* p, size_t n) -> bool
		{
			for (size_t i = 0; i < n; ++i) if (p[i] != 0) return false;
			return true;
		}

		inline auto capture(entry_t& e, uint64_t addr, size_t length) -> bool
		{
			e = {};
			if (!is_valid_code(addr, length)) return false;

			uint8_t buf[max_length];
			if (!safe_read(addr, buf, length))            return false;
			if (is_all_zero(buf, length))                 return false;

			memcpy(e.original, buf, length);
			e.addr           = addr;
			e.length         = length;
			e.original_valid = true;
			e.applied        = false;
			return true;
		}

		inline auto apply(entry_t& e, const uint8_t* bytes) -> bool
		{
			if (!e.original_valid || !bytes) return false;
			if (e.applied) return true;
			if (!is_valid_code(e.addr, e.length)) return false;

			uint8_t live[max_length];
			if (!safe_read(e.addr, live, e.length)) return false;
			if (memcmp(live, e.original, e.length) != 0) return false;

			if (!write_raw(e.addr, bytes, e.length)) return false;
			memcpy(e.expected, bytes, e.length);
			e.applied = true;
			return true;
		}

		inline auto nop(entry_t& e) -> bool
		{
			uint8_t buf[max_length];
			for (size_t i = 0; i < e.length; ++i) buf[i] = nop_byte;
			return apply(e, buf);
		}

		inline auto restore(entry_t& e) -> bool
		{
			if (!e.applied)        return true;
			if (!e.original_valid) return false;
			if (!is_valid_code(e.addr, e.length)) return false;

			uint8_t live[max_length];
			if (!safe_read(e.addr, live, e.length)) return false;
			if (memcmp(live, e.expected, e.length) != 0) return false;

			if (!write_raw(e.addr, e.original, e.length)) return false;
			e.applied = false;
			return true;
		}

		inline auto force_restore(entry_t& e) -> bool
		{
			if (!e.applied)        return true;
			if (!e.original_valid) return false;
			if (!is_valid_code(e.addr, e.length)) return false;
			if (!write_raw(e.addr, e.original, e.length)) return false;
			e.applied = false;
			return true;
		}
	}
}
