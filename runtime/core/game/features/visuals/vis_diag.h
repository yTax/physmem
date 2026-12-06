#pragma once

namespace features::visuals::vis_diag
{
	inline bool     started     = false;
	inline bool     written     = false;
	inline uint64_t started_ms  = 0;

	inline auto hex_bytes(uint64_t addr, size_t len) -> std::string
	{
		std::string out;
		char buf[4] = {};
		for (size_t i = 0; i < len; ++i)
		{
			snprintf(buf, sizeof(buf), "%02X", memory::read<uint8_t>(addr + i));
			if (i) out += ' ';
			out += buf;
		}
		return out;
	}

	inline auto write_file(const std::string& text) -> void
	{
		wchar_t temp[MAX_PATH] = {};
		if (!GetTempPathW(MAX_PATH, temp)) return;

		std::wstring path = temp;
		path += L"vd-vis.txt";

		HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
			nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE) return;

		DWORD written_bytes = 0;
		WriteFile(file, text.data(), (DWORD)text.size(), &written_bytes, nullptr);
		CloseHandle(file);
	}

	inline auto sample_ped(const game::remote_ptr<game::c_ped>& ped, std::string& out) -> void
	{
		if (!ped || !game::is_valid_ptr((uint64_t)ped))
			return;

		auto draw = ped->draw_handler();
		const int query_id = draw ? (int)draw->occlusion_query_id() : -1;
		const int pixels   = ped->pixel_count();
		const bool drawn   = ped->drawn_this_frame();
		const bool visible = ped->is_visible(100);

		char line[320] = {};
		snprintf(line, sizeof(line),
			"ped=0x%llX flags=0x%08X qid=%d px=%d drawn=%d visible=%d\n",
			(unsigned long long)(uint64_t)ped,
			(unsigned)ped->occlusion_flags(), query_id, pixels,
			drawn ? 1 : 0, visible ? 1 : 0);
		out += line;
	}

	inline auto tick(uint64_t pixel_fn, uint64_t visible_fn,
		bool pixels_installed, bool visible_installed, bool branch_ok) -> void
	{
		if (written) return;

		const uint64_t now = GetTickCount64();
		const bool need = settings::visibility::need_occlusion();
		if (!need)
		{
			started = false;
			return;
		}
		if (!started)
		{
			started = true;
			started_ms = now;
			return;
		}
		if (now - started_ms < 4000) return;
		written = true;

		namespace iv = game::offsets::is_vis;

		std::string out;
		out.reserve(4096);

		char line[512] = {};
		snprintf(line, sizeof(line),
			"vd visdiag\n"
			"need=1 armed=1 pixel_fn=0x%llX visible_fn=0x%llX\n"
			"pixels_installed=%d visible_installed=%d branch=%d len=%u\n"
			"ped_flags_off=0x%X frame_visible_off=0x%X frame_count=0x%llX occ_base=0x%llX\n"
			"pixel_bytes=%s\nvisible_bytes=%s\n",
			(unsigned long long)pixel_fn, (unsigned long long)visible_fn,
			pixels_installed ? 1 : 0, visible_installed ? 1 : 0,
			branch_ok ? 1 : 0, (unsigned)iv::query_branch_len,
			(unsigned)iv::ped_flags_off, (unsigned)iv::frame_visible_off,
			(unsigned long long)iv::frame_count_addr,
			(unsigned long long)game::offsets::occluded_queries_array,
			pixel_fn ? hex_bytes(pixel_fn, 16).c_str() : "-",
			visible_fn ? hex_bytes(visible_fn, 16).c_str() : "-");
		out += line;

		if (auto local = game::entities::local_player())
		{
			out += "local:\n";
			sample_ped(local, out);
		}

		out += "peds:\n";
		int count = 0;
		for (const auto& ped : game::entities::peds())
		{
			if (!ped) continue;
			sample_ped(ped, out);
			if (++count >= 8) break;
		}

		write_file(out);
	}

	inline auto reset() -> void
	{
		started = false;
		written = false;
		started_ms = 0;
	}
}
