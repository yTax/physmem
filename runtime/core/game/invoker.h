#pragma once

namespace invoker
{
	namespace impl
	{
		template <typename T>
		constexpr auto to_qword(T v) -> uint64_t
		{
			if constexpr (std::is_pointer_v<T>) return (uint64_t)v;
			else if constexpr (std::is_floating_point_v<T>)
			{
				if constexpr (sizeof(T) == 4) { float  f = (float)v;  uint32_t u; std::memcpy(&u, &f, 4); return u; }
				else                          { double d = (double)v; uint64_t u; std::memcpy(&u, &d, 8); return u; }
			}
			else if constexpr (std::is_signed_v<T>) return (uint64_t)(int64_t)v;
			else                                    return (uint64_t)v;
		}

		inline auto do_call_raw(uint64_t func, const uint64_t* args, const bool* is_float, size_t n) -> uint32_t
		{
			if (!func || n > 32) return 0;

			std::vector<uint8_t> sc;
			sc.reserve(256);
			auto pb   = [&](uint8_t b)   { sc.push_back(b); };
			auto pu32 = [&](uint32_t v)  { for (int i = 0; i < 4; i++) pb((uint8_t)(v >> (i * 8))); };
			auto pu64 = [&](uint64_t v)  { for (int i = 0; i < 8; i++) pb((uint8_t)(v >> (i * 8))); };

			size_t shadow = (n > 4 ? n : 4) * 8;
			size_t total  = ((shadow + 15) & ~size_t(15)) + 8;

			pb(0x48); pb(0x81); pb(0xEC); pu32((uint32_t)total);

			static const uint8_t reg_pre[4][2] = { {0x48,0xB9}, {0x48,0xBA}, {0x49,0xB8}, {0x49,0xB9} };
			static const uint8_t xmm_modrm[4]  = { 0xC0, 0xC8, 0xD0, 0xD8 };

			for (size_t i = 0; i < n; i++)
			{
				if (i < 4)
				{
					if (is_float[i])
					{
						pb(0x48); pb(0xB8); pu64(args[i]);
						pb(0x66); pb(0x48); pb(0x0F); pb(0x6E); pb(xmm_modrm[i]);
					}
					else
					{
						pb(reg_pre[i][0]); pb(reg_pre[i][1]); pu64(args[i]);
					}
				}
				else
				{
					pb(0x48); pb(0xB8); pu64(args[i]);
					pb(0x48); pb(0x89); pb(0x44); pb(0x24); pb((uint8_t)(0x20 + (i - 4) * 8));
				}
			}

			pb(0xFF); pb(0x15); pu32(2);
			pb(0xEB); pb(0x08);
			pu64(func);

			pb(0x48); pb(0x81); pb(0xC4); pu32((uint32_t)total);
			pb(0xC3);

			uint64_t cave = inject::shellcode::alloc_remote(sc.size(), PAGE_READWRITE);
			if (!cave) return 0;
			if (!inject::shellcode::write_bytes(cave, sc.data(), sc.size()) ||
				!inject::shellcode::make_executable(cave, sc.size()))
			{
				inject::shellcode::free_remote(cave);
				return 0;
			}

			HANDLE th = nullptr;
			if (!ytxw::wow64::create_thread(memory::def::process_handle, cave, 0, &th))
			{
				inject::shellcode::free_remote(cave);
				return 0;
			}

			DWORD wait = import::call::wait_for_single_object(th, 5000);
			DWORD ret = 0;
			import::call::get_exit_code_thread(th, &ret);

			if (wait == WAIT_OBJECT_0)
			{
				import::call::close_handle(th);
				inject::shellcode::free_remote(cave);
			}
			else
			{
				inject::deferred_free::push(cave, th);
			}
			return (uint32_t)ret;
		}
	}

	template <typename... Args>
	inline auto do_call(uint64_t func, Args... args) -> uint32_t
	{
		constexpr size_t N = sizeof...(Args);
		uint64_t qa[N == 0 ? 1 : N] {};
		bool     fa[N == 0 ? 1 : N] {};
		if constexpr (N > 0)
		{
			size_t i = 0;
			((qa[i] = impl::to_qword(args), fa[i] = std::is_floating_point_v<Args>, ++i), ...);
		}
		return impl::do_call_raw(func, qa, fa, N);
	}

}

namespace shellcode = invoker;

namespace invoker::natives
{
	// b3889 / client artifact 38386-38781. The DLL exports both the vector and
	// the resolver, so setup prefers those exports and only falls back to these
	// RVAs if a future build strips/moves the export names.
	constexpr uintptr_t RVA_GET_NATIVE_HANDLER = 0x66B90;
	constexpr uintptr_t RVA_NATIVE_HANDLER_VEC = 0x118ED8;
	constexpr uintptr_t ENTRY_FN_OFFSET        = 0x18;
	constexpr int       ANCHOR_INDEX           = 3;

	// The game module is always a 64-bit image, including the eventual
	// 32-bit RTSS build. Parse IMAGE_NT_HEADERS64 through remote reads; a
	// local cast of module_base dereferences an address that is not mapped
	// in the host process (the old SEH fallback only hid the fault).
	inline auto find_export(uint64_t module_base, const char* needle) -> uint64_t
	{
		if (!module_base || !needle || !needle[0]) return 0;

		const IMAGE_DOS_HEADER dos = memory::read<IMAGE_DOS_HEADER>(module_base);
		if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0 ||
			dos.e_lfanew > 0x100000)
			return 0;

		const uint64_t nt_base = module_base + (uint32_t)dos.e_lfanew;
		const IMAGE_NT_HEADERS64 nt = memory::read<IMAGE_NT_HEADERS64>(nt_base);
		if (nt.Signature != IMAGE_NT_SIGNATURE ||
			nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
			nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
			return 0;

		const IMAGE_DATA_DIRECTORY& dir =
			nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

		if (!dir.VirtualAddress || dir.Size < sizeof(IMAGE_EXPORT_DIRECTORY))
			return 0;

		const uint64_t exp_base = module_base + dir.VirtualAddress;
		const IMAGE_EXPORT_DIRECTORY exp =
			memory::read<IMAGE_EXPORT_DIRECTORY>(exp_base);
		if (!exp.NumberOfNames || exp.NumberOfNames > 65536 ||
			!exp.AddressOfNames || !exp.AddressOfNameOrdinals ||
			!exp.AddressOfFunctions)
			return 0;

		for (DWORD i = 0; i < exp.NumberOfNames; ++i)
		{
			const DWORD name_rva = memory::read<DWORD>(
				module_base + exp.AddressOfNames + i * sizeof(DWORD));
			if (!name_rva) continue;

			const std::string name = memory::read_string(
				module_base + name_rva, 512);
			if (name.empty() || name.find(needle) == std::string::npos)
				continue;

			const WORD ordinal = memory::read<WORD>(
				module_base + exp.AddressOfNameOrdinals + i * sizeof(WORD));
			if (ordinal >= exp.NumberOfFunctions) continue;

			const DWORD function_rva = memory::read<DWORD>(
				module_base + exp.AddressOfFunctions +
				(DWORD)ordinal * sizeof(DWORD));
			if (!function_rva) continue;
			return module_base + function_rva;
		}
		return 0;
	}

	constexpr uintptr_t Q_READY     = 0x00;
	constexpr uintptr_t Q_DONE      = 0x01;
	constexpr uintptr_t Q_HASH      = 0x10;
	constexpr uintptr_t Q_ARG_COUNT = 0x18;
	constexpr uintptr_t Q_ARGS      = 0x20;
	constexpr uintptr_t Q_RESULT    = 0xD0;
	constexpr uintptr_t Q_FN        = 0xF0;
	constexpr uintptr_t Q_HANDLER   = 0xE0;
	constexpr uintptr_t Q_SCRATCH   = 0x800;

	constexpr uintptr_t R_ENABLED    = 0x100;
	constexpr size_t    RAW_MAX_ARGS = 18;

	constexpr size_t SHELL_PATCH_SHARED   = 5;
	constexpr size_t SHELL_PATCH_FROMHASH = 81;
	constexpr size_t SHELL_PATCH_RESUME   = 414;

	constexpr size_t CAVE_SIZE  = 512;
	constexpr size_t QUEUE_SIZE = 0x1000;

	inline const uint8_t SHELLCODE_TEMPLATE[422] = {
		0x9C, 0x50, 0x51, 0x48, 0xBA, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x52, 0x48, 0x83,
		0x82, 0xC0, 0x00, 0x00, 0x00, 0x01, 0x0F, 0xB6, 0x02, 0x85, 0xC0, 0x0F, 0x84, 0xDB, 0x00, 0x00,
		0x00, 0xC6, 0x02, 0x00, 0x48, 0x83, 0x7A, 0x10, 0x00, 0x74, 0x70, 0x4C, 0x8D, 0x92, 0xA0, 0x00,
		0x00, 0x00, 0x4C, 0x8D, 0x9A, 0xC8, 0x00, 0x00, 0x00, 0x4D, 0x89, 0x1A, 0x8B, 0x4A, 0x18, 0x41,
		0x89, 0x4A, 0x08, 0x48, 0x8D, 0x42, 0x20, 0x49, 0x89, 0x42, 0x10, 0x48, 0x8B, 0x4A, 0x10, 0x48,
		0xB8, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x48, 0x83, 0xEC, 0x28, 0xFF, 0xD0, 0x48,
		0x83, 0xC4, 0x28, 0x48, 0x8B, 0x40, 0x18, 0x48, 0x8B, 0x14, 0x24, 0x48, 0x89, 0x82, 0xE0, 0x00,
		0x00, 0x00, 0x48, 0x8D, 0x8A, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x83, 0xEC, 0x28, 0xFF, 0xD0, 0x48,
		0x83, 0xC4, 0x28, 0x48, 0x8B, 0x14, 0x24, 0x48, 0x8B, 0x82, 0xC8, 0x00, 0x00, 0x00, 0x48, 0x89,
		0x82, 0xD0, 0x00, 0x00, 0x00, 0xC6, 0x42, 0x01, 0x01, 0xEB, 0x61, 0x48, 0x81, 0xEC, 0x98, 0x00,
		0x00, 0x00, 0x33, 0xC0, 0x4C, 0x8B, 0x44, 0x02, 0x40, 0x4C, 0x89, 0x44, 0x04, 0x20, 0x48, 0x83,
		0xC0, 0x08, 0x48, 0x83, 0xF8, 0x70, 0x72, 0xEC, 0x4C, 0x8B, 0x9A, 0xF0, 0x00, 0x00, 0x00, 0x48,
		0x8B, 0x4A, 0x20, 0x4C, 0x8B, 0x42, 0x30, 0x4C, 0x8B, 0x4A, 0x38, 0x48, 0x8B, 0x52, 0x28, 0x66,
		0x48, 0x0F, 0x6E, 0xC1, 0x66, 0x48, 0x0F, 0x6E, 0xCA, 0x66, 0x49, 0x0F, 0x6E, 0xD0, 0x66, 0x49,
		0x0F, 0x6E, 0xD9, 0x41, 0xFF, 0xD3, 0x48, 0x81, 0xC4, 0x98, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x14,
		0x24, 0x48, 0x89, 0x82, 0xD0, 0x00, 0x00, 0x00, 0xC6, 0x42, 0x01, 0x01, 0x48, 0x8B, 0x14, 0x24,
		0x80, 0xBA, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0F, 0x84, 0x87, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x82,
		0x18, 0x01, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x7B, 0x8B, 0x00, 0x3B, 0x82, 0x04, 0x01, 0x00,
		0x00, 0x74, 0x71, 0x89, 0x82, 0x04, 0x01, 0x00, 0x00, 0x48, 0x81, 0xEC, 0x98, 0x00, 0x00, 0x00,
		0x33, 0xC0, 0x4C, 0x8B, 0x84, 0x02, 0x40, 0x01, 0x00, 0x00, 0x4C, 0x89, 0x44, 0x04, 0x20, 0x48,
		0x83, 0xC0, 0x08, 0x48, 0x83, 0xF8, 0x70, 0x72, 0xE9, 0x4C, 0x8B, 0x9A, 0x10, 0x01, 0x00, 0x00,
		0x48, 0x8B, 0x8A, 0x20, 0x01, 0x00, 0x00, 0x4C, 0x8B, 0x82, 0x30, 0x01, 0x00, 0x00, 0x4C, 0x8B,
		0x8A, 0x38, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x92, 0x28, 0x01, 0x00, 0x00, 0x66, 0x48, 0x0F, 0x6E,
		0xC1, 0x66, 0x48, 0x0F, 0x6E, 0xCA, 0x66, 0x49, 0x0F, 0x6E, 0xD0, 0x66, 0x49, 0x0F, 0x6E, 0xD9,
		0x41, 0xFF, 0xD3, 0x48, 0x81, 0xC4, 0x98, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x14, 0x24, 0xFF, 0x82,
		0x08, 0x01, 0x00, 0x00, 0x5A, 0x59, 0x58, 0x9D, 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00, 0x33, 0x33,
		0x33, 0x33, 0x33, 0x33, 0x33, 0x33,
	};

	inline uint64_t  queue_addr = 0;
	inline uint64_t  cave_addr  = 0;
	inline uint64_t  slot_addr  = 0;
	inline uint64_t  orig_func  = 0;
	inline uint64_t  table_begin = 0;
	inline uint64_t  table_end   = 0;
	inline std::mutex call_mtx;
	// Set when a timed-out call left the remote queue in an unknown state.
	// Further writes would race a game thread that may still consume Q_ARGS.
	inline bool queue_wedged = false;

	inline auto note_timeout() -> void
	{
		if (!queue_addr) return;
		memory::write<uint8_t>(queue_addr + Q_READY, 0);
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
		if (!memory::read<uint8_t>(queue_addr + Q_DONE))
			queue_wedged = true;
	}

	inline auto setup() -> bool
	{
		if (queue_addr) return true;
		queue_wedged = false;

		auto core = memory::get_module_by_name("citizen-scripting-core.dll");
		DEV_LOG("invoker::natives::setup: citizen-scripting-core.dll base=%llx path=%s",
			(unsigned long long)core.base, core.path);
		if (!core.base) return false;

		uint64_t native_fn    = find_export(core.base, "FromHash@ScriptNativeHandler");
		uint64_t native_table = find_export(core.base, "s_cachedNativesArray@ScriptNativeHandler");
		if (!native_fn)
			native_fn = core.base + RVA_GET_NATIVE_HANDLER;
		if (!native_table)
			native_table = core.base + RVA_NATIVE_HANDLER_VEC;

		DEV_LOG("invoker::natives::setup: resolver=%llx table=%llx source=%s",
			(unsigned long long)native_fn, (unsigned long long)native_table,
			(native_fn == core.base + RVA_GET_NATIVE_HANDLER) ? "rva" : "export");

		uint64_t natives_begin = memory::read<uint64_t>(native_table + 0x0);
		uint64_t natives_end   = memory::read<uint64_t>(native_table + 0x8);

		if (!natives_begin || natives_end <= natives_begin)
		{
			DEV_LOG("invoker::natives::setup: native table invalid begin=%llx end=%llx",
				(unsigned long long)natives_begin, (unsigned long long)natives_end);
			return false;
		}

		table_begin = natives_begin;
		table_end   = natives_end;

		const size_t count = (size_t)((natives_end - natives_begin) / 8);
		const uint64_t main_lo = memory::def::module_base;
		const uint64_t main_hi = main_lo + memory::def::module_size;

		int passed = 0;
		for (size_t i = 0; i < count; i++)
		{
			uint64_t entry = memory::read<uint64_t>(natives_begin + i * 8);
			if (!entry) continue;
			uint64_t fn = memory::read<uint64_t>(entry + ENTRY_FN_OFFSET);
			if (fn < main_lo || fn > main_hi) continue;
			if (passed++ != ANCHOR_INDEX) continue;
			slot_addr = entry + ENTRY_FN_OFFSET;
			orig_func = fn;
			break;
		}
		if (!slot_addr)
		{
			DEV_LOG("invoker::natives::setup: anchor slot not found");
			return false;
		}

		queue_addr = inject::shellcode::alloc_remote(QUEUE_SIZE, PAGE_READWRITE);
		if (!queue_addr)
		{
			DEV_LOG("invoker::natives::setup: queue allocation failed");
			slot_addr = orig_func = 0;
			return false;
		}

		cave_addr = inject::shellcode::alloc_remote(CAVE_SIZE, PAGE_READWRITE);
		if (!cave_addr)
		{
			DEV_LOG("invoker::natives::setup: cave allocation failed");
			inject::shellcode::free_remote(queue_addr);
			queue_addr = 0; slot_addr = orig_func = 0;
			return false;
		}

		uint8_t buf[sizeof(SHELLCODE_TEMPLATE)];
		std::memcpy(buf, SHELLCODE_TEMPLATE, sizeof(SHELLCODE_TEMPLATE));
		std::memcpy(buf + SHELL_PATCH_SHARED,   &queue_addr, 8);
		std::memcpy(buf + SHELL_PATCH_FROMHASH, &native_fn,  8);
		std::memcpy(buf + SHELL_PATCH_RESUME,   &orig_func,  8);

		if (!inject::shellcode::write_bytes(cave_addr, buf, sizeof(buf)) ||
			!inject::shellcode::make_executable(cave_addr, sizeof(buf)) ||
			!memory::write<uint64_t>(slot_addr, cave_addr))
		{
			DEV_LOG("invoker::natives::setup: cave install failed");
			inject::shellcode::free_remote(cave_addr);
			inject::shellcode::free_remote(queue_addr);
			queue_addr = cave_addr = slot_addr = orig_func = 0;
			return false;
		}

		DEV_LOG("invoker::natives::setup: ok queue=%llx cave=%llx slot=%llx",
			(unsigned long long)queue_addr, (unsigned long long)cave_addr,
			(unsigned long long)slot_addr);
		return true;
	}

	// Attach can find grcWindow during FiveM's loading screen, before CitizenFX
	// has populated its native handler vector. Retry for a couple of minutes
	// without blocking the attach path.
	inline std::atomic<int>      retry_attempts{ 0 };
	inline std::atomic<uint64_t> retry_last_ms{ 0 };

	inline auto retry_setup() -> void
	{
		if (queue_addr) return;
		if (retry_attempts.load(std::memory_order_relaxed) >= 24) return;

		const uint64_t now = GetTickCount64();
		const uint64_t last = retry_last_ms.load(std::memory_order_relaxed);
		if (last && now - last < 5000) return;

		retry_last_ms.store(now, std::memory_order_relaxed);
		retry_attempts.fetch_add(1, std::memory_order_relaxed);

		// Do not let a worker observe a half-installed queue/cave.
		std::lock_guard<std::mutex> g(call_mtx);
		setup();
	}

	inline auto cleanup() -> void
	{
		const bool attached = queue_addr != 0 || slot_addr != 0;
		if (queue_addr)
			memory::write<uint8_t>(queue_addr + R_ENABLED, 0);
		if (slot_addr && orig_func)
			memory::write<uint64_t>(slot_addr, orig_func);
		// Give the game thread one frame to observe the disabled queue, but only
		// when a queue was ever installed. An unattached Panic stays < 15 ms.
		if (attached)
			std::this_thread::sleep_for(std::chrono::milliseconds(50));

		if (cave_addr)  inject::shellcode::free_remote(cave_addr);
		if (queue_addr) inject::shellcode::free_remote(queue_addr);

		queue_addr = cave_addr = slot_addr = orig_func = 0;
		table_begin = table_end = 0;
		queue_wedged = false;
	}

	inline auto invoke_raw(uint64_t hash, const uint64_t* args, size_t argc, int timeout_ms = 2000) -> uint64_t
	{
		if (!queue_addr || argc > 16) return 0;

		std::lock_guard g(call_mtx);
		if (queue_wedged) return 0;

		for (size_t i = 0; i < argc; i++)
			memory::write<uint64_t>(queue_addr + Q_ARGS + i * 8, args[i]);

		memory::write<uint8_t> (queue_addr + Q_DONE,      0);
		memory::write<uint64_t>(queue_addr + Q_HASH,      hash);
		memory::write<uint32_t>(queue_addr + Q_ARG_COUNT, (uint32_t)argc);
		memory::write<uint8_t> (queue_addr + Q_READY,     1);

		for (int i = 0; i < timeout_ms; i++)
		{
			if (runtime::should_stop()) break;
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
			if (memory::read<uint8_t>(queue_addr + Q_DONE))
				return memory::read<uint64_t>(queue_addr + Q_RESULT);
		}
		note_timeout();
		return 0;
	}

	inline auto handler_of(uint64_t hash, const uint64_t* args, size_t argc, int timeout_ms = 2000) -> uint64_t
	{
		if (!queue_addr || !hash || argc > 16) return 0;

		std::lock_guard g(call_mtx);
		if (queue_wedged) return 0;

		for (size_t i = 0; i < argc; i++)
			memory::write<uint64_t>(queue_addr + Q_ARGS + i * 8, args[i]);

		memory::write<uint64_t>(queue_addr + Q_HANDLER,   0ull);
		memory::write<uint8_t> (queue_addr + Q_DONE,      0);
		memory::write<uint64_t>(queue_addr + Q_HASH,      hash);
		memory::write<uint32_t>(queue_addr + Q_ARG_COUNT, (uint32_t)argc);
		memory::write<uint8_t> (queue_addr + Q_READY,     1);

		for (int i = 0; i < timeout_ms; i++)
		{
			if (runtime::should_stop()) break;
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
			if (memory::read<uint8_t>(queue_addr + Q_DONE))
				return memory::read<uint64_t>(queue_addr + Q_HANDLER);
		}
		note_timeout();
		return 0;
	}

	// Find the writeable function-pointer slot for an already-resolved native
	// handler. Swapping the table pointer avoids modifying the handler page
	// that adhesive guards/traps.
	inline auto slot_for_handler(uint64_t handler) -> uint64_t
	{
		if (!handler || !table_begin || table_end <= table_begin) return 0;
		for (uint64_t p = table_begin; p + sizeof(uint64_t) <= table_end; p += sizeof(uint64_t))
		{
			const uint64_t entry = memory::read<uint64_t>(p);
			if (!entry) continue;
			if (memory::read<uint64_t>(entry + ENTRY_FN_OFFSET) == handler)
				return entry + ENTRY_FN_OFFSET;
		}
		return 0;
	}

	template <typename... Args>
	inline auto invoke(uint64_t hash, Args... args) -> uint64_t
	{
		constexpr size_t N = sizeof...(Args);
		uint64_t qa[N == 0 ? 1 : N] {};
		if constexpr (N > 0)
		{
			size_t i = 0;
			((qa[i] = invoker::impl::to_qword(args), ++i), ...);
		}
		return invoke_raw(hash, qa, N);
	}

	inline auto call_raw_impl(uint64_t fn, const uint64_t* args, size_t argc, int timeout_ms) -> uint64_t
	{
		if (!queue_addr || !fn || argc > RAW_MAX_ARGS) return 0;

		std::lock_guard g(call_mtx);
		if (queue_wedged) return 0;

		for (size_t i = 0; i < argc; i++)
			memory::write<uint64_t>(queue_addr + Q_ARGS + i * 8, args[i]);

		memory::write<uint64_t>(queue_addr + Q_FN,   fn);
		memory::write<uint8_t> (queue_addr + Q_DONE, 0);
		memory::write<uint64_t>(queue_addr + Q_HASH, 0);
		memory::write<uint8_t> (queue_addr + Q_READY, 1);

		for (int i = 0; i < timeout_ms; i++)
		{
			if (runtime::should_stop()) break;
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
			if (memory::read<uint8_t>(queue_addr + Q_DONE))
				return memory::read<uint64_t>(queue_addr + Q_RESULT);
		}
		note_timeout();
		return 0;
	}

	template <typename... Args>
	inline auto call_raw(uint64_t fn, Args... args) -> uint64_t
	{
		constexpr size_t N = sizeof...(Args);
		static_assert(N <= RAW_MAX_ARGS, "call_raw supports up to 18 args");
		uint64_t qa[N == 0 ? 1 : N] {};
		if constexpr (N > 0)
		{
			size_t i = 0;
			((qa[i] = invoker::impl::to_qword(args), ++i), ...);
		}
		return call_raw_impl(fn, qa, N, 2000);
	}
}


namespace hook
{
	inline std::unordered_map<uint64_t, std::array<uint8_t, 16>> saved;
	inline std::mutex mtx;

	inline auto save_original(uint64_t func) -> bool
	{
		std::lock_guard g(mtx);
		if (saved.count(func)) return true;
		std::array<uint8_t, 16> buf {};
		if (import::call::nt_read_virtual_memory(memory::def::process_handle, func, buf.data(), 16, nullptr) != 0) return false;
		saved[func] = buf;
		return true;
	}

	inline auto native_return(uint64_t func) -> bool
	{
		if (!func || !save_original(func)) return false;
		uint8_t code[1] = { 0xC3 };
		return memory::patch::write_raw(func, code, 1);
	}

	template <typename T>
	inline auto native_return(uint64_t func, T value) -> bool
	{
		if (!func || !save_original(func)) return false;

		if constexpr (std::is_floating_point_v<T>)
		{
			if constexpr (sizeof(T) == 4)
			{
				float f = (float)value;
				uint32_t bits; std::memcpy(&bits, &f, 4);
				uint8_t code[10] = { 0xB8, 0,0,0,0, 0x66, 0x0F, 0x6E, 0xC0, 0xC3 };
				std::memcpy(code + 1, &bits, 4);
				return memory::patch::write_raw(func, code, 10);
			}
			else
			{
				double d = (double)value;
				uint64_t bits; std::memcpy(&bits, &d, 8);
				uint8_t code[16] = { 0x48, 0xB8, 0,0,0,0,0,0,0,0, 0x66, 0x48, 0x0F, 0x6E, 0xC0, 0xC3 };
				std::memcpy(code + 2, &bits, 8);
				return memory::patch::write_raw(func, code, 16);
			}
		}
		else if constexpr (sizeof(T) <= 4)
		{
			uint32_t v = (uint32_t)(uint64_t)value;
			uint8_t code[6] = { 0xB8, 0,0,0,0, 0xC3 };
			std::memcpy(code + 1, &v, 4);
			return memory::patch::write_raw(func, code, 6);
		}
		else
		{
			uint64_t v = (uint64_t)value;
			uint8_t code[11] = { 0x48, 0xB8, 0,0,0,0,0,0,0,0, 0xC3 };
			std::memcpy(code + 2, &v, 8);
			return memory::patch::write_raw(func, code, 11);
		}
	}

	inline auto native_bool(uint64_t func, bool value) -> bool
	{
		if (!func || !save_original(func)) return false;
		uint8_t code[11] = { 0x48, 0x8B, 0x01, 0x48, 0xC7, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC3 };
		code[6] = value ? 1 : 0;
		return memory::patch::write_raw(func, code, sizeof(code));
	}

	inline auto is_native_bool(uint64_t func) -> bool
	{
		uint8_t cur[6] = {};
		if (!memory::patch::safe_read(func, cur, sizeof(cur))) return false;
		static constexpr uint8_t HEAD[6] = { 0x48, 0x8B, 0x01, 0x48, 0xC7, 0x00 };
		return !memcmp(cur, HEAD, sizeof(HEAD));
	}

	inline auto restore(uint64_t func) -> bool
	{
		std::lock_guard g(mtx);
		auto it = saved.find(func);
		if (it == saved.end()) return false;
		bool ok = memory::patch::write_raw(func, it->second.data(), 16);
		if (ok) saved.erase(it);
		return ok;
	}

	inline auto restore_all() -> void
	{
		std::lock_guard g(mtx);
		for (auto& [addr, bytes] : saved)
			memory::patch::write_raw(addr, bytes.data(), 16);
		saved.clear();
	}
}
