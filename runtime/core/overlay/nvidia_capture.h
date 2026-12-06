#pragma once

#include <tlhelp32.h>
#include <memory>
#include <new>
#include <ytxw/wow64.h>

// NVIDIA App / ShadowPlay capture compatibility.
//
// WDA is enough for OBS/Discord/WGC, but ShadowPlay's NvFBC path treats a
// WDA_EXCLUDEFROMCAPTURE window as protected content. This module redirects
// the capcore FBC factory thunk to the DDA factory and hides the WDA query from
// the NVIDIA container. DDA still honors the WDA flag, so the overlay is
// omitted while NVIDIA keeps recording.
//
// No DLL injection and no global NVIDIA settings: the patches are installed
// only after capcore64.dll is already loaded in nvcontainer, and both code
// ranges are restored on stream-proof off, F10, or runtime teardown.
//
// The 64-bit nvcpl.dll NvCplApiSetSetting path used by some external
// streamproof implementations is intentionally not called here: the shipping
// runtime is x86 and cannot load the 64-bit control panel DLL. The FBC ->
// DDA redirect plus the logger thunk is the capture path that does not need
// a 64-bit helper process.

namespace nvidia_capture
{
	namespace defs
	{
		constexpr DWORD kPollMs = 100;
		constexpr DWORD kDiscoveryMs = 2000;
		constexpr DWORD kVerifyMs = 2000;
		constexpr uint32_t kProcessAccess =
			PROCESS_QUERY_INFORMATION | PROCESS_VM_READ |
			PROCESS_VM_WRITE | PROCESS_VM_OPERATION;
		constexpr char kCapcore[] = "capcore64.dll";
		constexpr char kNvspcaps[] = "_nvspcaps64.dll";
		constexpr char kUser32[] = "user32.dll";
		constexpr char kAffinityExport[] = "GetWindowDisplayAffinity";
		constexpr uint8_t kAffinityPatch[3] = { 0x31, 0xC0, 0xC3 }; // xor eax,eax; ret
		constexpr uint8_t kLoggerPatch[3] = { 0x31, 0xC0, 0xC3 };   // logger thunk -> false
		constexpr char kFbcPattern[] =
			"48 89 5C 24 ? 57 48 83 EC ? 49 8B D8 48 8B FA 83 E9";
		constexpr char kDdaPattern[] =
			"48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B FA 48 8B F1 "
			"B9 ? ? ? ? E8 ? ? ? ? 48 8B D8 48 89 44 24 ? 48 85 C0 74 ? "
			"4C 8B CF 4C 8B C6 BA ? ? ? ? 48 8B C8 E8 ? ? ? ? 48 8D 05 "
			"? ? ? ? 48 89 03 48 8D 05 ? ? ? ? 48 89 43 ? 33 C0";
		constexpr char kLoggerPattern[] =
			"48 89 5C 24 ? 57 48 83 EC ? 48 8B 05 ? ? ? ? 48 33 C4 "
			"48 89 44 24 ? 48 8B DA";
	}

	inline std::atomic_flag g_lock = ATOMIC_FLAG_INIT;
	inline std::atomic<bool> g_shutdown{ false };

	inline bool g_user32_patched = false;
	inline bool g_capcore_patched = false;
	inline DWORD g_pid = 0;
	inline FILETIME g_created{};
	inline uint64_t g_capcore_base = 0;
	inline uint64_t g_capcore_size = 0;
	inline uint64_t g_fbc_thunk = 0;
	inline uint8_t g_fbc_original[5] = {};
	inline uint8_t g_fbc_patch[5] = {};
	inline uint64_t g_logger_thunk = 0;
	inline uint8_t g_logger_original[3] = {};
	inline bool g_logger_patched = false;
	inline uint64_t g_user32_fn = 0;
	inline uint8_t g_user32_original[3] = {};
	inline ULONGLONG g_last_poll = 0;
	inline ULONGLONG g_last_discovery = 0;
	inline ULONGLONG g_last_verify = 0;
	inline ULONGLONG g_capcore_retry = 0;
	inline bool g_capcore_failed = false;

	struct lock_guard
	{
		lock_guard()
		{
			while (g_lock.test_and_set(std::memory_order_acquire))
				YieldProcessor();
		}
		~lock_guard()
		{
			g_lock.clear(std::memory_order_release);
		}
	};

	inline auto same_filetime(const FILETIME& a, const FILETIME& b) -> bool
	{
		return a.dwLowDateTime == b.dwLowDateTime && a.dwHighDateTime == b.dwHighDateTime;
	}

	inline auto find_pattern(const uint8_t* data, size_t size, const char* pattern) -> uint64_t
	{
		if (!data || !pattern || !*pattern || size == 0) return UINT64_MAX;

		for (size_t i = 0; i < size; ++i)
		{
			const char* p = pattern;
			size_t j = i;
			bool ok = true;

			while (*p)
			{
				while (*p == ' ') ++p;
				if (!*p) break;

				if (*p == '?')
				{
					++p;
					if (*p == '?') ++p;
					if (j >= size) { ok = false; break; }
					++j;
					continue;
				}

				if (j >= size || p[0] == 0 || p[1] == 0) { ok = false; break; }
				char hex[3] = { p[0], p[1], 0 };
				const uint8_t want = (uint8_t)strtoul(hex, nullptr, 16);
				if (data[j] != want) { ok = false; break; }
				++j;
				p += 2;
			}

			if (ok && !*p) return i;
		}
		return UINT64_MAX;
	}

	// Resolve an export RVA from the target module's own PE export table. The
	// shipping runtime is 32-bit; a local GetProcAddress would return the
	// SysWOW64 user32 RVA, which is a different binary from the 64-bit
	// System32 user32 in nvcontainer.
	inline auto resolve_export(HANDLE process, uint64_t base, uint64_t size, const char* name) -> uint64_t
	{
		if (!process || !base || !size || !name || !*name) return 0;

		IMAGE_DOS_HEADER dos{};
		if (!ytxw::wow64::read(process, base, &dos, sizeof(dos)) ||
			dos.e_magic != IMAGE_DOS_SIGNATURE)
			return 0;

		const int64_t nt_off = (int64_t)dos.e_lfanew;
		if (nt_off <= 0 || (uint64_t)nt_off + sizeof(IMAGE_NT_HEADERS64) > size)
			return 0;

		IMAGE_NT_HEADERS64 nt{};
		if (!ytxw::wow64::read(process, base + (uint64_t)nt_off, &nt, sizeof(nt)))
			return 0;
		if (nt.Signature != IMAGE_NT_SIGNATURE ||
			nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
			return 0;

		const auto& dir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
		if (!dir.VirtualAddress || dir.Size < sizeof(IMAGE_EXPORT_DIRECTORY))
			return 0;
		if ((uint64_t)dir.VirtualAddress + dir.Size > size)
			return 0;

		IMAGE_EXPORT_DIRECTORY exp{};
		if (!ytxw::wow64::read(process, base + dir.VirtualAddress, &exp, sizeof(exp)))
			return 0;
		if (!exp.NumberOfNames || !exp.NumberOfFunctions)
			return 0;
		if (!exp.AddressOfNames || !exp.AddressOfNameOrdinals || !exp.AddressOfFunctions)
			return 0;
		if ((uint64_t)exp.AddressOfNames + (uint64_t)exp.NumberOfNames * sizeof(uint32_t) > size ||
			(uint64_t)exp.AddressOfNameOrdinals + (uint64_t)exp.NumberOfNames * sizeof(uint16_t) > size ||
			(uint64_t)exp.AddressOfFunctions + (uint64_t)exp.NumberOfFunctions * sizeof(uint32_t) > size)
			return 0;

		for (DWORD i = 0; i < exp.NumberOfNames; ++i)
		{
			uint32_t name_rva = 0;
			if (!ytxw::wow64::read(process,
				base + exp.AddressOfNames + (uint64_t)i * sizeof(uint32_t),
				&name_rva, sizeof(name_rva)))
				return 0;
			if (!name_rva || name_rva >= size) continue;

			char entry[64] = {};
			if (!ytxw::wow64::read(process, base + name_rva, entry, sizeof(entry) - 1))
				continue;
			if (std::strcmp(entry, name) != 0) continue;

			uint16_t ordinal = 0;
			if (!ytxw::wow64::read(process,
				base + exp.AddressOfNameOrdinals + (uint64_t)i * sizeof(uint16_t),
				&ordinal, sizeof(ordinal)))
				return 0;
			if (ordinal >= exp.NumberOfFunctions) return 0;

			uint32_t fn_rva = 0;
			if (!ytxw::wow64::read(process,
				base + exp.AddressOfFunctions + (uint64_t)ordinal * sizeof(uint32_t),
				&fn_rva, sizeof(fn_rva)))
				return 0;
			if (!fn_rva || fn_rva >= size) return 0;
			// A forwarder is a string inside the export directory, not code.
			if (fn_rva >= dir.VirtualAddress && fn_rva < dir.VirtualAddress + dir.Size)
				return 0;
			return base + fn_rva;
		}
		return 0;
	}

	inline auto resolve_rel_in_image(const uint8_t* data, size_t size, uint64_t at) -> uint64_t
	{
		if (!data || at + 5 > size) return UINT64_MAX;
		if (data[at] != 0xE8 && data[at] != 0xE9) return UINT64_MAX;
		int32_t rel = 0;
		std::memcpy(&rel, data + at + 1, sizeof(rel));
		return at + 5 + (int64_t)rel;
	}

	inline auto patch_remote(HANDLE process, uint64_t address, const uint8_t* bytes,
		size_t size, uint8_t* original) -> bool
	{
		if (!process || !address || !bytes || !size) return false;

		if (original && !ytxw::wow64::read(process, address, original, size))
			return false;

		uint32_t old_protect = 0;
		if (!ytxw::wow64::protect(process, address, size,
			PAGE_EXECUTE_READWRITE, &old_protect))
			return false;

		const bool wrote = ytxw::wow64::write(process, address, bytes, size);
		ytxw::wow64::protect(process, address, size, old_protect, nullptr);

		if (!wrote) return false;
		FlushInstructionCache(process, (LPCVOID)address, size);

		uint8_t verify[8] = {};
		return ytxw::wow64::read(process, address, verify, size) &&
			std::memcmp(verify, bytes, size) == 0;
	}

	inline auto find_target(DWORD* pid, FILETIME* created, uint64_t* capcore_base,
		uint64_t* capcore_size, bool* has_capcore) -> bool
	{
		if (!pid || !created) return false;

		HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (snap == INVALID_HANDLE_VALUE) return false;

		PROCESSENTRY32W entry{};
		entry.dwSize = sizeof(entry);

		bool found = false;
		uint64_t fallback_marker = 0;
		bool fallback = false;

		if (Process32FirstW(snap, &entry))
		{
			do
			{
				if (_wcsicmp(entry.szExeFile, L"nvcontainer.exe") != 0)
					continue;

				HANDLE process = OpenProcess(defs::kProcessAccess, FALSE, entry.th32ProcessID);
				if (!process) continue;

				FILETIME creation{}, exit_time{}, kernel{}, user{};
				if (!GetProcessTimes(process, &creation, &exit_time, &kernel, &user))
				{
					CloseHandle(process);
					continue;
				}

				const uint64_t capcore = ytxw::wow64::module_base(process, defs::kCapcore);
				const uint64_t capcore_sz = capcore
					? ytxw::wow64::module_size(process, defs::kCapcore) : 0;

				if (capcore && capcore_sz)
				{
					*pid = entry.th32ProcessID;
					*created = creation;
					if (capcore_base) *capcore_base = capcore;
					if (capcore_size) *capcore_size = capcore_sz;
					if (has_capcore) *has_capcore = true;
					CloseHandle(process);
					found = true;
					break;
				}

				if (!fallback)
				{
					const uint64_t nvsp = ytxw::wow64::module_base(process, defs::kNvspcaps);
					if (nvsp)
					{
						fallback = true;
						fallback_marker = nvsp;
						*pid = entry.th32ProcessID;
						*created = creation;
					}
				}

				CloseHandle(process);
			} while (Process32NextW(snap, &entry));
		}

		CloseHandle(snap);

		if (found) return true;
		if (!fallback || !fallback_marker) return false;

		if (capcore_base) *capcore_base = 0;
		if (capcore_size) *capcore_size = 0;
		if (has_capcore) *has_capcore = false;
		return true;
	}

	inline auto install_user32(HANDLE process) -> bool
	{
		const uint64_t target_user32 = ytxw::wow64::module_base(process, defs::kUser32);
		const uint64_t target_size = ytxw::wow64::module_size(process, defs::kUser32);
		if (!target_user32 || !target_size) return false;

		const uint64_t target_fn = resolve_export(process, target_user32, target_size,
			defs::kAffinityExport);
		if (!target_fn) return false;
		if (target_fn < target_user32 ||
			target_fn + sizeof(defs::kAffinityPatch) > target_user32 + target_size)
			return false;

		if (!patch_remote(process, target_fn, defs::kAffinityPatch,
			sizeof(defs::kAffinityPatch), g_user32_original))
			return false;

		g_user32_fn = target_fn;
		g_user32_patched = true;
		return true;
	}

	inline auto install_capcore(HANDLE process, uint64_t base, uint64_t size) -> bool
	{
		if (!process || !base || size < 0x1000 || size > 64ull * 1024 * 1024)
			return false;

		const size_t image_size = (size_t)size;
		std::unique_ptr<uint8_t[]> image(new (std::nothrow) uint8_t[image_size]);
		if (!image) return false;
		if (!ytxw::wow64::read(process, base, image.get(), image_size))
			return false;

		const uint64_t fbc = find_pattern(image.get(), image_size, defs::kFbcPattern);
		const uint64_t dda = find_pattern(image.get(), image_size, defs::kDdaPattern);
		if (fbc == UINT64_MAX || dda == UINT64_MAX) return false;
		if (fbc + 0xCF + 5 > image_size || dda + 5 > image_size) return false;

		const uint8_t* site = image.get() + fbc + 0xCF;
		if (site[0] != 0xE8 && site[0] != 0xE9) return false;

		int32_t rel = 0;
		std::memcpy(&rel, site + 1, sizeof(rel));
		const uint64_t thunk = base + fbc + 0xCF + 5 + (int64_t)rel;
		const uint64_t dda_va = base + dda;
		if (thunk < base || thunk + 5 > base + size ||
			dda_va < base || dda_va + 5 > base + size)
			return false;

		const int64_t delta = (int64_t)dda_va - (int64_t)(thunk + 5);
		if (delta < INT32_MIN || delta > INT32_MAX) return false;

		uint8_t patch[5] = { 0xE9, 0, 0, 0, 0 };
		const int32_t rel32 = (int32_t)delta;
		std::memcpy(patch + 1, &rel32, sizeof(rel32));

		if (!patch_remote(process, thunk, patch, sizeof(patch), g_fbc_original))
			return false;

		// The logger thunk is the second half of the capture bridge: capcore
		// logs the protected-app state through it even after the factory is
		// redirected. Patch it after the factory so a failure here leaves the
		// primary redirect intact.
		const uint64_t logger = find_pattern(image.get(), image_size, defs::kLoggerPattern);
		if (logger != UINT64_MAX && logger + 0xCB + 5 <= image_size)
		{
			const uint64_t logger_rva = resolve_rel_in_image(image.get(), image_size, logger + 0xCB);
			if (logger_rva != UINT64_MAX)
			{
				const uint64_t logger_thunk = base + logger_rva;
				if (logger_thunk >= base && logger_thunk + sizeof(defs::kLoggerPatch) <= base + size)
				{
					if (patch_remote(process, logger_thunk, defs::kLoggerPatch,
						sizeof(defs::kLoggerPatch), g_logger_original))
					{
						g_logger_thunk = logger_thunk;
						g_logger_patched = true;
					}
				}
			}
		}

		g_fbc_thunk = thunk;
		std::memcpy(g_fbc_patch, patch, sizeof(patch));
		g_capcore_base = base;
		g_capcore_size = size;
		g_capcore_patched = true;
		g_capcore_failed = false;
		return true;
	}

	inline auto open_target(DWORD pid) -> HANDLE
	{
		return pid ? OpenProcess(defs::kProcessAccess, FALSE, pid) : nullptr;
	}

	inline auto restore_user32(HANDLE process) -> void
	{
		if (!g_user32_patched || !g_user32_fn) return;
		if (process)
		{
			uint8_t current[sizeof(defs::kAffinityPatch)] = {};
			if (ytxw::wow64::read(process, g_user32_fn, current, sizeof(current)) &&
				std::memcmp(current, defs::kAffinityPatch, sizeof(current)) == 0)
			{
				patch_remote(process, g_user32_fn, g_user32_original,
					sizeof(g_user32_original), nullptr);
			}
		}
		g_user32_patched = false;
		g_user32_fn = 0;
	}

	inline auto restore_capcore(HANDLE process) -> void
	{
		if (!g_capcore_patched && !g_logger_patched) return;

		const bool mapped = process && g_capcore_base &&
			ytxw::wow64::module_base(process, defs::kCapcore) == g_capcore_base;
		if (mapped)
		{
			if (g_logger_patched && g_logger_thunk)
			{
				uint8_t current[sizeof(defs::kLoggerPatch)] = {};
				if (ytxw::wow64::read(process, g_logger_thunk, current, sizeof(current)) &&
					std::memcmp(current, defs::kLoggerPatch, sizeof(current)) == 0)
				{
					patch_remote(process, g_logger_thunk, g_logger_original,
						sizeof(g_logger_original), nullptr);
				}
			}
			if (g_capcore_patched && g_fbc_thunk)
			{
				uint8_t current[sizeof(g_fbc_patch)] = {};
				if (ytxw::wow64::read(process, g_fbc_thunk, current, sizeof(current)) &&
					std::memcmp(current, g_fbc_patch, sizeof(current)) == 0)
				{
					patch_remote(process, g_fbc_thunk, g_fbc_original,
						sizeof(g_fbc_original), nullptr);
				}
			}
		}

		g_capcore_patched = false;
		g_fbc_thunk = 0;
		g_logger_patched = false;
		g_logger_thunk = 0;
		g_capcore_base = 0;
		g_capcore_size = 0;
	}

	inline auto clear_target() -> void
	{
		g_user32_patched = false;
		g_user32_fn = 0;
		g_user32_original[0] = g_user32_original[1] = g_user32_original[2] = 0;
		g_capcore_patched = false;
		g_fbc_thunk = 0;
		g_logger_patched = false;
		g_logger_thunk = 0;
		g_capcore_base = 0;
		g_capcore_size = 0;
		g_fbc_original[0] = g_fbc_original[1] = g_fbc_original[2] =
			g_fbc_original[3] = g_fbc_original[4] = 0;
		g_logger_original[0] = g_logger_original[1] = g_logger_original[2] = 0;
		g_pid = 0;
		g_created = {};
		g_capcore_failed = false;
		g_capcore_retry = 0;
	}

	inline auto restore_locked() -> void
	{
		if (!g_pid)
		{
			clear_target();
			return;
		}

		HANDLE process = open_target(g_pid);
		if (process)
		{
			FILETIME creation{}, exit_time{}, kernel{}, user{};
			const bool same = GetProcessTimes(process, &creation, &exit_time, &kernel, &user) &&
				same_filetime(creation, g_created);
			if (same)
			{
				restore_capcore(process);
				restore_user32(process);
			}
			CloseHandle(process);
		}

		clear_target();
	}

	inline auto verify_locked(HANDLE process) -> bool
	{
		if (!process) return false;

		if (g_capcore_patched)
		{
			uint8_t bytes[5] = {};
			if (!ytxw::wow64::read(process, g_fbc_thunk, bytes, sizeof(bytes)) ||
				std::memcmp(bytes, g_fbc_patch, sizeof(bytes)) != 0)
			{
				g_capcore_patched = false;
				g_fbc_thunk = 0;
			}
		}

		if (g_logger_patched)
		{
			uint8_t bytes[sizeof(defs::kLoggerPatch)] = {};
			if (!ytxw::wow64::read(process, g_logger_thunk, bytes, sizeof(bytes)) ||
				std::memcmp(bytes, defs::kLoggerPatch, sizeof(bytes)) != 0)
			{
				g_logger_patched = false;
				g_logger_thunk = 0;
			}
		}

		if (g_user32_patched)
		{
			uint8_t bytes[3] = {};
			if (!ytxw::wow64::read(process, g_user32_fn, bytes, sizeof(bytes)) ||
				std::memcmp(bytes, defs::kAffinityPatch, sizeof(bytes)) != 0)
			{
				g_user32_patched = false;
				g_user32_fn = 0;
			}
		}

		return g_capcore_patched || g_logger_patched || g_user32_patched;
	}

	inline auto sync(bool want) -> void
	{
		if (g_shutdown.load(std::memory_order_acquire)) return;

		lock_guard guard;
		// Shutdown() may have set the latch while this thread waited on the
		// spinlock; do not re-install a patch after teardown started.
		if (g_shutdown.load(std::memory_order_acquire)) return;
		const ULONGLONG now = GetTickCount64();

		if (!want)
		{
			if (g_pid || g_user32_patched || g_capcore_patched || g_logger_patched)
				restore_locked();
			g_last_poll = 0;
			g_last_discovery = 0;
			return;
		}

		if (g_pid)
		{
			if (g_capcore_patched && g_user32_patched)
			{
				if (now - g_last_verify < defs::kVerifyMs)
					return;
			}
			else if (now - g_last_poll < defs::kPollMs)
			{
				return;
			}
		}

		HANDLE process = nullptr;
		if (g_pid)
		{
			process = open_target(g_pid);
			if (process)
			{
				FILETIME creation{}, exit_time{}, kernel{}, user{};
				const bool same = GetProcessTimes(process, &creation, &exit_time, &kernel, &user) &&
					same_filetime(creation, g_created);
				if (!same)
				{
					CloseHandle(process);
					process = nullptr;
					clear_target();
				}
			}
			else
			{
				clear_target();
			}
		}

		if (!g_pid)
		{
			// Process discovery is expensive. Do not walk the process list
			// from the render thread every frame when nvcontainer is absent
			// (AMD/Intel, no ShadowPlay, or an elevated container).
			if (now - g_last_discovery < defs::kDiscoveryMs)
				return;
			g_last_discovery = now;
			g_last_poll = 0;

			DWORD pid = 0;
			FILETIME created{};
			uint64_t base = 0, size = 0;
			bool has_capcore = false;
			if (!find_target(&pid, &created, &base, &size, &has_capcore))
				return;

			g_pid = pid;
			g_created = created;
			g_capcore_base = has_capcore ? base : 0;
			g_capcore_size = has_capcore ? size : 0;
			g_capcore_patched = false;
			g_logger_patched = false;
			g_user32_patched = false;
			g_capcore_failed = false;
			g_capcore_retry = 0;

			process = open_target(g_pid);
			if (!process)
			{
				clear_target();
				return;
			}
		}

		if (!process)
			return;

		g_last_poll = now;

		// If the capcore redirect failed, keep NVIDIA's affinity query
		// intact until the retry window. Patching it without the DDA
		// redirect could let FBC capture the overlay. Check the backoff
		// before installing the affinity patch, otherwise the patch is
		// installed and immediately reverted every 100 ms.
		if (g_capcore_failed && now < g_capcore_retry)
		{
			if (g_user32_patched)
				restore_user32(process);
			CloseHandle(process);
			return;
		}

		// Install the affinity query patch immediately so the "protected app"
		// error cannot be shown while capcore is still loading.
		if (!g_user32_patched)
			install_user32(process);

		if (!g_capcore_patched)
		{
			const uint64_t base = ytxw::wow64::module_base(process, defs::kCapcore);
			const uint64_t size = base
				? ytxw::wow64::module_size(process, defs::kCapcore) : 0;

			if (!base || !size || now < g_capcore_retry)
			{
				// Keep the affinity query patch in place while capcore is
				// loading: this is what suppresses the "protected app"
				// desktop-capture error.
				CloseHandle(process);
				return;
			}

			if (install_capcore(process, base, size))
			{
				g_capcore_failed = false;
			}
			else
			{
				g_capcore_failed = true;
				g_capcore_retry = now + 5000;
				restore_user32(process);
				CloseHandle(process);
				return;
			}
		}

		if (!g_user32_patched)
			install_user32(process);

		if (g_capcore_patched && g_user32_patched && now - g_last_verify >= defs::kVerifyMs)
		{
			g_last_verify = now;
			if (!verify_locked(process))
			{
				// A lost patch is retried on the next poll. If capcore was
				// unloaded, drop the stale state; user32 is restored on the
				// next sync or teardown.
				if (!g_capcore_patched && !g_user32_patched)
					clear_target();
			}
		}

		CloseHandle(process);
	}

	inline auto shutdown() -> void
	{
		g_shutdown.store(true, std::memory_order_release);
		lock_guard guard;
		restore_locked();
	}

	inline auto reset() -> void
	{
		lock_guard guard;
		g_shutdown.store(false, std::memory_order_release);
		g_last_poll = 0;
		g_last_discovery = 0;
		g_last_verify = 0;
		g_capcore_retry = 0;
	}
}
