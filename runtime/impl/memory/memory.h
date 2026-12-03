#pragma once

namespace memory
{
	namespace def
	{
		HANDLE process_handle = nullptr;
		uint64_t module_base = 0;
		size_t module_size = 0;
	}

	template<typename T>
	T read(uint64_t address)
	{
		T value = T{};
		ytxw::wow64::read(def::process_handle, address, &value, sizeof(T), nullptr);
		return value;
	}

	template<typename T>
	bool write(uint64_t address, const T& value)
	{
		return ytxw::wow64::write(def::process_handle, address, &value, sizeof(T), nullptr);
	}

	inline auto resolve_rip(uint64_t instruction_address, size_t instruction_size = 7, size_t disp_offset = 3) -> uint64_t
	{
		return instruction_address + instruction_size + read<int32_t>(instruction_address + disp_offset);
	}

	inline auto read_string(uint64_t address, size_t max_length = 4096) -> std::string
	{
		std::vector<char> buffer(max_length);

		size_t got = 0;
		ytxw::wow64::read(def::process_handle, address, buffer.data(), max_length, &got);
		if (!got)
			return std::string();
		max_length = (std::min)(max_length, got);

		for (size_t i = 0; i < max_length; ++i)
		{
			if (buffer[i] == '\0')
				return std::string(buffer.data(), i);
		}
		return std::string(buffer.data(), max_length);
	}

	inline auto get_module_base() -> uint64_t
	{
		uint64_t base = 0, size = 0;
		if (ytxw::wow64::primary_module(def::process_handle, &base, &size,
				nullptr, 0))
		{
			def::module_base = base;
			def::module_size = (size_t)size;
			return def::module_base;
		}

		// Fallback for a 32-bit target hosted by the x86 build.
		HANDLE snapshot = import::call::create_toolhelp32_snapshot(TH32CS_SNAPMODULE, globals::def::pid);
		if (snapshot == INVALID_HANDLE_VALUE)
			return 0;

		// Explicit wide struct: UNICODE/MBCS defines can never change dwSize
		// or select the ANSI Toolhelp export here.
		MODULEENTRY32W me = {};
		me.dwSize = sizeof(me);

		if (!import::call::module32_first_w(snapshot, &me))
		{
			import::call::close_handle(snapshot);
			return 0;
		}

		def::module_base = reinterpret_cast<uint64_t>(me.modBaseAddr);
		def::module_size = me.modBaseSize;
		import::call::close_handle(snapshot);
		return def::module_base;
	}

	inline auto get_module_name() -> std::wstring
	{
		uint64_t base = 0, size = 0;
		wchar_t name[MAX_PATH] = {};
		if (ytxw::wow64::primary_module(def::process_handle, &base, &size,
				name, MAX_PATH))
			return std::wstring(name);

		HANDLE snapshot = import::call::create_toolhelp32_snapshot(TH32CS_SNAPMODULE, globals::def::pid);
		if (snapshot == INVALID_HANDLE_VALUE)
			return std::wstring();

		MODULEENTRY32W me = {};
		me.dwSize = sizeof(me);

		std::wstring result;
		if (import::call::module32_first_w(snapshot, &me))
			result.assign(me.szModule);

		import::call::close_handle(snapshot);
		return result;
	}

	inline auto get_module_size() -> size_t
	{
		if (def::module_size == 0)
			get_module_base();

		return def::module_size;
	}

	struct module_info
	{
		uint64_t base;
		size_t   size;
		char     path[MAX_PATH];
	};

	inline auto get_module_by_name(const char* name) -> module_info
	{
		module_info found{};
		if (name && name[0])
		{
			found.base = ytxw::wow64::module_base(def::process_handle, name);
			if (found.base)
			{
				found.size = (size_t)ytxw::wow64::module_size(def::process_handle, name);
				return found;
			}
		}

		HANDLE snapshot = import::call::create_toolhelp32_snapshot(TH32CS_SNAPMODULE, globals::def::pid);

		if (snapshot == INVALID_HANDLE_VALUE)
			return { 0, 0, {} };

		wchar_t wanted[MAX_PATH] = {};
		if (!name || !name[0] ||
			!MultiByteToWideChar(CP_UTF8, 0, name, -1, wanted, MAX_PATH))
		{
			import::call::close_handle(snapshot);
			return { 0, 0, {} };
		}
		_wcslwr_s(wanted, wcslen(wanted) + 1);

		MODULEENTRY32W me = {};
		me.dwSize = sizeof(me);

		if (!import::call::module32_first_w(snapshot, &me))
		{
			import::call::close_handle(snapshot);
			return { 0, 0, {} };
		}

		do
		{
			wchar_t module_name[MAX_PATH] = {};
			wcsncpy_s(module_name, me.szModule, _TRUNCATE);
			_wcslwr_s(module_name, wcslen(module_name) + 1);

			if (wcsstr(module_name, wanted))
			{
				module_info info = { reinterpret_cast<uint64_t>(me.modBaseAddr), me.modBaseSize, {} };
				WideCharToMultiByte(CP_UTF8, 0, me.szExePath, -1, info.path, MAX_PATH, nullptr, nullptr);
				import::call::close_handle(snapshot);
				return info;
			}

		} while (import::call::module32_next_w(snapshot, &me));

		import::call::close_handle(snapshot);
		return { 0, 0, {} };
	}

	namespace impl
	{
		using signature_t = std::vector<std::pair<uint8_t, bool>>;

		inline auto parse_signature(const char* pattern) -> signature_t
		{
			signature_t signature;
			const char* p = pattern;

			auto nibble = [](char c) -> int
			{
				if (c >= '0' && c <= '9') return c - '0';
				if (c >= 'A' && c <= 'F') return c - 'A' + 10;
				if (c >= 'a' && c <= 'f') return c - 'a' + 10;
				return 0;
			};

			while (*p)
			{
				while (*p == ' ') ++p;
				if (!*p) break;

				if (p[0] == '?')
				{
					signature.push_back({ 0, true });
					p += (p[1] == '?') ? 2 : 1;
					continue;
				}

				signature.push_back({ (uint8_t)((nibble(p[0]) << 4) | nibble(p[1])), false });
				p += p[1] ? 2 : 1;
			}
			return signature;
		}

		template <typename on_match_t>
		inline auto scan_buffer(const uint8_t* data, size_t len, const signature_t& sig, on_match_t&& on_match) -> bool
		{
			if (sig.empty() || len < sig.size()) return false;

			size_t anchor = 0;
			while (anchor < sig.size() && sig[anchor].second) ++anchor;

			const size_t last = len - sig.size();
			if (anchor == sig.size())
			{
				for (size_t i = 0; i <= last; ++i)
					if (on_match(i)) return true;
				return false;
			}

			const uint8_t first = sig[anchor].first;
			size_t i = 0;
			while (i <= last)
			{
				const uint8_t* hit = (const uint8_t*)memchr(data + i + anchor, first, last - i + 1);
				if (!hit) break;
				i = (size_t)(hit - data) - anchor;

				bool match = true;
				for (size_t j = 0; j < sig.size(); ++j)
				{
					if (!sig[j].second && data[i + j] != sig[j].first)
					{
						match = false;
						break;
					}
				}
				if (match && on_match(i)) return true;
				++i;
			}
			return false;
		}

		namespace image
		{
			inline std::vector<uint8_t> bytes;
			inline uint64_t             base  = 0;
			inline int                  depth = 0;
			inline std::atomic<DWORD>   owner { 0 };

			inline auto owned() -> bool
			{
				return owner.load(std::memory_order_acquire) == GetCurrentThreadId();
			}
		}

		inline auto read_range(uint64_t base, size_t size, std::vector<uint8_t>& out) -> bool
		{
			out.assign(size, 0);
			bool any = false;
			uint64_t current = base;
			const uint64_t end = base + size;

			while (current < end)
			{
				ytxw::wow64::MemoryBasicInformation64 mbi = {};
				if (!ytxw::wow64::query(def::process_handle, current, &mbi))
					break;

				uint64_t region_start = mbi.BaseAddress;
				uint64_t region_end   = region_start + mbi.RegionSize;
				if (region_end <= current) break;

				if (mbi.State == MEM_COMMIT && !(mbi.Protect & PAGE_GUARD) && mbi.Protect != PAGE_NOACCESS)
				{
					if (region_start < base) region_start = base;
					if (region_end > end)    region_end   = end;
					size_t read_len = 0;
					if (ytxw::wow64::read(def::process_handle, region_start, out.data() + (region_start - base), (size_t)(region_end - region_start), &read_len) && read_len)
						any = true;
				}
				current = region_end;
			}
			return any;
		}

		inline auto image_begin() -> void
		{
			if (image::owned()) { image::depth++; return; }

			DWORD expected = 0;
			if (!image::owner.compare_exchange_strong(expected, GetCurrentThreadId(), std::memory_order_acq_rel)) return;

			image::depth = 1;
			if (def::module_base == 0) get_module_base();
			image::base = def::module_base;
			if (!image::base || !def::module_size || !read_range(image::base, def::module_size, image::bytes))
			{
				image::bytes.clear();
				image::bytes.shrink_to_fit();
				image::base = 0;
			}
		}

		inline auto image_end() -> void
		{
			if (!image::owned()) return;
			if (--image::depth > 0) return;
			image::bytes.clear();
			image::bytes.shrink_to_fit();
			image::base  = 0;
			image::depth = 0;
			image::owner.store(0, std::memory_order_release);
		}

		struct image_scope
		{
			image_scope()  { image_begin(); }
			~image_scope() { image_end(); }
			image_scope(const image_scope&) = delete;
			image_scope& operator=(const image_scope&) = delete;
		};

		inline auto image_view(uint64_t base, size_t size, const uint8_t*& data, size_t& len) -> bool
		{
			if (!image::owned() || !image::base || image::bytes.empty()) return false;
			const uint64_t img_end = image::base + image::bytes.size();
			if (base < image::base || base >= img_end) return false;
			data = image::bytes.data() + (base - image::base);
			len  = (size_t)((std::min)(base + size, img_end) - base);
			return true;
		}

		template <typename pred_t>
		inline auto scan_range(uint64_t base, size_t size, const signature_t& sig, pred_t&& pred) -> uint64_t
		{
			const uint8_t* data = nullptr;
			size_t         len  = 0;
			uint64_t       found = 0;

			if (image_view(base, size, data, len))
			{
				scan_buffer(data, len, sig, [&](size_t i) { if (pred(base + i)) { found = base + i; return true; } return false; });
				return found;
			}

			std::vector<uint8_t> buffer;
			if (!read_range(base, size, buffer)) return 0;
			scan_buffer(buffer.data(), buffer.size(), sig, [&](size_t i) { if (pred(base + i)) { found = base + i; return true; } return false; });
			return found;
		}

		inline auto pattern_scan(uint64_t base, size_t size, const char* pattern, size_t occurrence) -> uint64_t
		{
			const signature_t sig = parse_signature(pattern);
			size_t n = 0;
			return scan_range(base, size, sig, [&](uint64_t) { return n++ == occurrence; });
		}

		template <typename pred_t>
		inline auto pattern_scan_find(uint64_t base, size_t size, const char* pattern, pred_t&& pred) -> uint64_t
		{
			const signature_t sig = parse_signature(pattern);
			return scan_range(base, size, sig, pred);
		}

		template <typename pred_t>
		inline auto pattern_scan_find(const char* pattern, pred_t&& pred) -> uint64_t
		{
			if (def::module_base == 0) get_module_base();
			if (def::module_base == 0 || def::module_size == 0) return 0;
			return pattern_scan_find(def::module_base, def::module_size, pattern, pred);
		}

		inline auto pattern_scan(const char* pattern, size_t occurrence = 0) -> uint64_t
		{
			if (def::module_base == 0)
				get_module_base();

			if (def::module_base == 0 || def::module_size == 0)
				return 0;

			return pattern_scan(def::module_base, def::module_size, pattern, occurrence);
		}

		inline auto pattern_count(const char* pattern, size_t limit = 8) -> size_t
		{
			if (def::module_base == 0) get_module_base();
			if (def::module_base == 0 || def::module_size == 0) return 0;
			const signature_t sig = parse_signature(pattern);
			size_t n = 0;
			scan_range(def::module_base, def::module_size, sig, [&](uint64_t) { return ++n >= limit; });
			return n;
		}
	}
}
