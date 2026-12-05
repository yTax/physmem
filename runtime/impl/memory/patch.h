#pragma once

#include "patch_lock.h"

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

			ytxw::wow64::MemoryBasicInformation64 mbi{};
			if (!ytxw::wow64::query(def::process_handle, addr, &mbi))
				return false;
			if (mbi.State != MEM_COMMIT) return false;

			constexpr DWORD exec_mask = PAGE_EXECUTE | PAGE_EXECUTE_READ
			                          | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
			if ((mbi.Protect & exec_mask) == 0) return false;

			uint64_t region_end = mbi.BaseAddress + mbi.RegionSize;
			if (addr + length > region_end) return false;
			return true;
		}

		inline auto safe_read(uint64_t addr, uint8_t* out, size_t length) -> bool
		{
			return ytxw::wow64::read(def::process_handle, addr, out, length, nullptr);
		}

		inline auto write_raw(uint64_t addr, const uint8_t* bytes, size_t length) -> bool
		{
			if (!bytes || !length) return false;

			patch_guard guard;
			if (!is_valid_code(addr, length)) return false;

			// Keep execute permission across the write: a live game thread may
			// fetch this page while the bytes are being replaced. The page is
			// restored to RX immediately afterwards, so no RWX stays at rest.
			uint32_t old_protect = 0;
			if (!ytxw::wow64::protect(def::process_handle, addr, length,
					PAGE_EXECUTE_READWRITE, &old_protect))
				return false;

			bool ok = ytxw::wow64::write(def::process_handle, addr, bytes,
				length, nullptr);

			const uint32_t restore = executable_protection(old_protect);
			if (!ytxw::wow64::protect(def::process_handle, addr, length,
					restore, nullptr))
				ytxw::wow64::protect(def::process_handle, addr, length,
					PAGE_EXECUTE_READ, nullptr);

			if (ok)
			{
				uint8_t check[max_length];
				if (!safe_read(addr, check, length)) ok = false;
				else if (memcmp(check, bytes, length) != 0) ok = false;
			}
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
