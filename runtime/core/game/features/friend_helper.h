#pragma once

namespace features::friend_helper
{
	struct add_result_t
	{
		int added   = 0;
		int already = 0;
		int skipped = 0;
	};

	inline std::mutex                                     burst_mtx;
	inline std::vector<std::pair<game::remote_ptr<game::c_ped>, uint64_t>> recent;

	inline std::string last_action;
	inline uint64_t    last_action_ms = 0;
	inline std::mutex  status_mtx;

	inline auto set_status(const std::string& msg) -> void
	{
		std::lock_guard<std::mutex> lk(status_mtx);
		last_action    = msg;
		last_action_ms = (uint64_t)GetTickCount64();
	}

	inline auto snapshot_status(std::string& out, uint64_t& out_ms) -> void
	{
		std::lock_guard<std::mutex> lk(status_mtx);
		out    = last_action;
		out_ms = last_action_ms;
	}

	inline auto add_ped(game::remote_ptr<game::c_ped> p, add_result_t& r) -> void
	{
		if (!p) { r.skipped++; return; }
		if (p->is_npc_by_type()) { r.skipped++; return; }

		std::string name = game::names::get_player_name(p);
		if (name.empty()) { r.skipped++; return; }

		int netid = game::names::netid_from_ped(p);

		if (friends_data::is_friend(name, netid)) { r.already++; return; }

		friends_data::add(name, netid);
		r.added++;

		std::lock_guard<std::mutex> lk(burst_mtx);
		recent.emplace_back(p, (uint64_t)GetTickCount64());
	}

	inline auto toggle_by_aim() -> void
	{
		auto local = game::entities::local_player();
		if (!local) { set_status("No local player"); return; }

		game::remote_ptr<game::c_ped> target = nullptr;

		uint64_t addr = game::offsets::funcs::player_aiming_at;
		if (addr)
		{
			uint64_t p = memory::read<uint64_t>(addr);
			if (game::is_valid_ptr(p)) target = (game::remote_ptr<game::c_ped>)p;
		}

		if (!target)
		{
			uint64_t p = features::legit::aim_mover::shared_target_ped.load(std::memory_order_relaxed);
			if (game::is_valid_ptr(p)) target = (game::remote_ptr<game::c_ped>)p;
		}

		if (!target)
		{
			auto& io = ImGui::GetIO();
			ImVec2 center{ io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f };

			float best_score = 60.f * 60.f;
			for (auto p : game::entities::peds())
			{
				if (!p || p == local) continue;
				if (p->is_npc_by_type()) continue;
				if (p->is_dead()) continue;

				auto pos = p->coordinates();
				pos.z += 0.65f;

				bool on = false;
				ImVec2 sp = game::c_view_port::world_to_screen(pos, on);
				if (!on) continue;

				float dx = sp.x - center.x, dy = sp.y - center.y;
				float s = dx * dx + dy * dy;
				if (s < best_score) { best_score = s; target = p; }
			}
		}

		if (!target) { set_status("No target under crosshair"); return; }

		if (target->is_npc_by_type()) { set_status("Skipped (NPC/invalid)"); return; }

		const std::string name = game::names::get_player_name(target);
		if (name.empty()) { set_status("Skipped (NPC/invalid)"); return; }

		char buf[128];
		if (friends_data::is_friend(name, game::names::netid_from_ped(target)))
		{
			friends_data::remove_all_by_name(name);
			std::snprintf(buf, sizeof buf, "Removed: %s", name.c_str());
			set_status(buf);
			return;
		}

		add_result_t r;
		add_ped(target, r);

		if (r.added)
			std::snprintf(buf, sizeof buf, "Added: %s", name.c_str());
		else
			std::snprintf(buf, sizeof buf, "Skipped (NPC/invalid)");
		set_status(buf);
	}

	inline auto remove_all_friends() -> void
	{
		int count = 0;
		{
			std::lock_guard<std::mutex> lk(friends_data::mu);
			count = (int)friends_data::entries.size();
			friends_data::entries.clear();
			friends_data::any_friend.store(false, std::memory_order_relaxed);
		}
		char buf[64];
		std::snprintf(buf, sizeof buf, "Cleared %d friend(s)", count);
		set_status(buf);
	}

	inline auto add_by_proximity() -> void
	{
		auto local = game::entities::local_player();
		if (!local) { set_status("No local player"); return; }

		float radius = settings::friend_helper::radius();
		float r_sq   = radius * radius;
		auto  lp_pos = local->coordinates();

		add_result_t r;
		for (auto p : game::entities::peds())
		{
			if (!p || p == local) continue;
			if (p->is_npc_by_type()) continue;

			auto pp = p->coordinates();
			float dx = pp.x - lp_pos.x, dy = pp.y - lp_pos.y, dz = pp.z - lp_pos.z;
			if (dx * dx + dy * dy + dz * dz > r_sq) continue;

			add_ped(p, r);
		}

		char buf[160];
		std::snprintf(buf, sizeof buf, "Added %d  |  Already %d  |  Skipped %d",
			r.added, r.already, r.skipped);
		set_status(buf);
	}

	namespace fx
	{
		constexpr float    TAU       = 6.28318530718f;
		constexpr int      RING_SEGS = 64;
		constexpr int      DASHES    = 48;
		constexpr float    FEET      = 0.98f;
		constexpr uint64_t SCAN_MS   = 60;
		constexpr uint64_t FADE_MS   = 220;
		constexpr uint64_t BURST_MS  = 900;

		struct target_t
		{
			game::remote_ptr<game::c_ped> ped;
			game::vec3   pos;
			std::string  name;
			bool         is_friend;
		};

		inline std::vector<target_t>                      targets;
		inline std::unordered_map<game::remote_ptr<game::c_ped>, uint64_t> since;
		inline uint64_t                                   scan_ms = 0;

		inline auto col(const ImVec4& c, float a) -> ImU32
		{
			return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, ImClamp(c.w * a, 0.f, 1.f)));
		}

		inline auto w2s(const game::vec3& p, ImVec2& out) -> bool
		{
			bool on = false;
			out = game::c_view_port::world_to_screen(p, on);
			return on;
		}

		inline auto ring(ImDrawList* dl, const game::vec3& c, float r, float z, ImU32 color, float thick, int segs = RING_SEGS) -> void
		{
			ImVec2 prev; bool prev_ok = false;
			for (int i = 0; i <= segs; ++i)
			{
				const float a = float(i) / float(segs) * TAU;
				ImVec2 p;
				const bool ok = w2s({ c.x + std::cos(a) * r, c.y + std::sin(a) * r, z }, p);
				if (ok && prev_ok) dl->AddLine(prev, p, color, thick);
				prev = p; prev_ok = ok;
			}
		}

		inline auto check(ImDrawList* dl, ImVec2 c, float s, ImU32 color, float th) -> void
		{
			dl->AddLine(ImVec2(c.x - s * 0.45f, c.y + s * 0.02f), ImVec2(c.x - s * 0.1f, c.y + s * 0.35f), color, th);
			dl->AddLine(ImVec2(c.x - s * 0.1f, c.y + s * 0.35f), ImVec2(c.x + s * 0.48f, c.y - s * 0.32f), color, th);
		}

		inline auto plus(ImDrawList* dl, ImVec2 c, float s, ImU32 color, float th) -> void
		{
			dl->AddLine(ImVec2(c.x - s * 0.4f, c.y), ImVec2(c.x + s * 0.4f, c.y), color, th);
			dl->AddLine(ImVec2(c.x, c.y - s * 0.4f), ImVec2(c.x, c.y + s * 0.4f), color, th);
		}

		inline auto scan(game::remote_ptr<game::c_ped> local, const game::vec3& lp, float radius) -> void
		{
			const uint64_t now = (uint64_t)GetTickCount64();
			if (now - scan_ms < SCAN_MS) return;
			scan_ms = now;

			targets.clear();
			const float r_sq = radius * radius;
			for (auto p : game::entities::peds())
			{
				if (!p || p == local) continue;

				const auto pp = p->coordinates();
				const float dx = pp.x - lp.x, dy = pp.y - lp.y, dz = pp.z - lp.z;
				if (dx * dx + dy * dy + dz * dz > r_sq) continue;
				if (p->is_npc_by_type()) continue;

				std::string name = game::names::get_player_name(p);
				if (name.empty()) continue;

				const bool fr = friends_data::is_friend(name, game::names::netid_from_ped(p));
				targets.push_back({ p, pp, std::move(name), fr });
				since.try_emplace(p, now);
			}

			for (auto it = since.begin(); it != since.end();)
			{
				bool alive = false;
				for (const auto& t : targets) if (t.ped == it->first) { alive = true; break; }
				if (!alive) it = since.erase(it); else ++it;
			}
		}
	}

	inline auto render_3d() -> void
	{
		if (!settings::friend_helper::show_circle()) return;

		auto local = game::entities::local_player();
		if (!local) return;

		const float      radius = settings::friend_helper::radius();
		const game::vec3 lp     = local->coordinates();
		const float      gz     = lp.z - fx::FEET;
		const float      t      = (float)ImGui::GetTime();
		const uint64_t   now    = (uint64_t)GetTickCount64();

		const float* cc = settings::friend_helper::circle_color();
		const ImVec4 base(cc[0], cc[1], cc[2], cc[3] > 0.05f ? cc[3] : 1.f);
		const float* fc = settings::esp::friend_color();
		const ImVec4 ok_c(fc[0], fc[1], fc[2], 1.f);
		const ImVec4 white(1.f, 1.f, 1.f, 1.f);
		const ImVec4 dark(0.06f, 0.06f, 0.08f, 1.f);

		ImDrawList* dl = ImGui::GetBackgroundDrawList();

		{
			const float spin = t * 0.12f;
			const float span = fx::TAU / float(fx::DASHES);
			for (int k = 0; k < fx::DASHES; ++k)
			{
				const float a0 = spin + span * float(k);
				const float a1 = a0 + span * 0.55f;
				ImVec2 s0, s1;
				if (fx::w2s({ lp.x + std::cos(a0) * radius, lp.y + std::sin(a0) * radius, gz }, s0) &&
					fx::w2s({ lp.x + std::cos(a1) * radius, lp.y + std::sin(a1) * radius, gz }, s1))
				{
					dl->AddLine(s0, s1, fx::col(base, 0.25f), 4.f);
					dl->AddLine(s0, s1, fx::col(base, 0.95f), 1.6f);
				}
			}
			fx::ring(dl, lp, radius * 0.985f, gz, fx::col(base, 0.18f), 1.f);
		}

		if (!settings::friend_helper::show_targets()) return;

		fx::scan(local, lp, radius);

		ImFont*     fnt = overlay::esp_font::get(13.f);
		ImDrawList* fg  = ImGui::GetForegroundDrawList();

		std::vector<std::pair<game::remote_ptr<game::c_ped>, uint64_t>> bursts;
		{
			std::lock_guard<std::mutex> lk(burst_mtx);
			for (auto it = recent.begin(); it != recent.end();)
			{
				if (now - it->second > fx::BURST_MS) it = recent.erase(it);
				else { bursts.push_back(*it); ++it; }
			}
		}

		for (const auto& tg : fx::targets)
		{
			const auto  it_s = fx::since.find(tg.ped);
			const float al   = ImClamp(float(now - (it_s != fx::since.end() ? it_s->second : now)) / float(fx::FADE_MS), 0.f, 1.f);

			const ImVec4& c  = tg.is_friend ? ok_c : base;
			const float   fz = tg.pos.z - fx::FEET;

			fx::ring(dl, tg.pos, 0.45f, fz, fx::col(c, 0.85f * al), 1.8f, 32);

			ImVec2 head;
			if (!fx::w2s({ tg.pos.x, tg.pos.y, tg.pos.z + 1.05f }, head) || !fnt) continue;

			const float  fs  = 13.f;
			const ImVec2 ns  = fnt->CalcTextSizeA(fs, FLT_MAX, 0.f, tg.name.c_str());
			const float  dot = 14.f;
			const float  pad = 6.f;
			const float  w   = pad + dot + 6.f + ns.x + pad + 2.f;
			const float  h   = ImMax(ns.y, dot) + 6.f;
			const ImVec2 b0(IM_FLOOR(head.x - w * 0.5f), IM_FLOOR(head.y - 14.f - h));
			const ImVec2 b1(b0.x + w, b0.y + h);

			fg->AddRectFilled(b0, b1, fx::col(dark, 0.85f * al), 6.f);
			fg->AddRectFilled(b0, ImVec2(b0.x + 2.f, b1.y), fx::col(c, al), 6.f, ImDrawFlags_RoundCornersLeft);

			const ImVec2 dc(b0.x + pad + dot * 0.5f, (b0.y + b1.y) * 0.5f);
			if (tg.is_friend)
			{
				fg->AddCircleFilled(dc, dot * 0.5f, fx::col(c, al), 20);
				fx::check(fg, dc, dot * 0.55f, fx::col(dark, al), 1.8f);
			}
			else
			{
				fg->AddCircle(dc, dot * 0.5f - 0.5f, fx::col(c, al), 20, 1.4f);
				fx::plus(fg, dc, dot * 0.6f, fx::col(c, al), 1.4f);
			}

			fg->AddText(fnt, fs, ImVec2(IM_FLOOR(dc.x + dot * 0.5f + 6.f), IM_FLOOR((b0.y + b1.y - ns.y) * 0.5f)), fx::col(white, 0.95f * al), tg.name.c_str());
		}

		for (const auto& b : bursts)
		{
			const float bk = float(now - b.second) / float(fx::BURST_MS);
			const float e  = 1.f - (1.f - bk) * (1.f - bk);
			const game::vec3 bp = b.first->coordinates();

			fx::ring(dl, bp, 0.45f + e * 1.1f, bp.z - fx::FEET, fx::col(ok_c, (1.f - bk) * 0.9f), 2.f, 40);

			ImVec2 head;
			if (!fnt || !fx::w2s({ bp.x, bp.y, bp.z + 1.05f }, head)) continue;

			const char*  txt = "FRIEND ADDED";
			const float  fs  = 13.f;
			const ImVec2 ts  = fnt->CalcTextSizeA(fs, FLT_MAX, 0.f, txt);
			const ImVec2 tp(IM_FLOOR(head.x - ts.x * 0.5f), IM_FLOOR(head.y - 50.f - e * 14.f));
			fg->AddText(fnt, fs, ImVec2(tp.x + 1.f, tp.y + 1.f), fx::col(ImVec4(0, 0, 0, 1), 0.7f * (1.f - bk)), txt);
			fg->AddText(fnt, fs, tp, fx::col(ok_c, 1.f - bk * bk), txt);
		}
	}
}
