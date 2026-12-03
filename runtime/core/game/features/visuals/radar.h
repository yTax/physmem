#pragma once

#include <core/overlay/menu/headers/includes.h>
#include <core/overlay/hud.h>

namespace features
{
	namespace visuals
	{
		namespace radar
		{
			namespace def
			{
				constexpr float    TAU          = 6.28318530718f;
				constexpr uint64_t COLLECT_MS   = 33;
				constexpr float    SWEEP_PERIOD = 2.6f;
				constexpr float    SWEEP_TRAIL  = 1.1f;
				constexpr int      TRAIL_SLICES = 22;
				constexpr float    HEIGHT_DIFF  = 2.5f;
				constexpr float    FOV_HALF     = 0.62f;
			}

			namespace cache
			{
				enum kind_t : uint8_t
				{
					KIND_PLAYER = 0,
					KIND_FRIEND = 1,
					KIND_ENEMY  = 2,
					KIND_PED    = 3,
				};

				struct blip_t
				{
					float       dx;
					float       dy;
					float       dz;
					kind_t      kind;
					std::string name;
				};

				inline std::vector<blip_t> blips;
				inline uint64_t            collect_ms = 0;
				inline float               cam_yaw    = 0.f;
				inline float               anim_yaw   = 0.f;
				inline bool                yaw_init   = false;
			}

			namespace impl
			{
				inline overlay::hud::drag_t drag;

				inline auto refresh_camera() -> void
				{
					uint64_t global = game::offsets::funcs::cam_director_addr;
					if (!global) return;
					uint64_t director = memory::read<uint64_t>(global);
					if (!game::is_valid_ptr(director)) return;
					uint64_t fpc = memory::read<uint64_t>(director + game::offsets::cam::follow_ped_off);
					if (!game::is_valid_ptr(fpc)) return;
					game::vec3 d = memory::read<game::vec3>(fpc + game::offsets::cam::view_angles_off);
					if (!std::isfinite(d.x) || !std::isfinite(d.y)) return;
					if (d.x * d.x + d.y * d.y < 0.0001f) return;
					cache::cam_yaw = atan2f(d.x, d.y);
				}

				inline auto collect(game::remote_ptr<game::c_ped> local) -> void
				{
					const uint64_t now = (uint64_t)GetTickCount64();
					if (now - cache::collect_ms < def::COLLECT_MS) return;
					cache::collect_ms = now;

					refresh_camera();

					const game::vec3 lp        = local->coordinates();
					const bool       want_peds = settings::radar::show_peds();
					const bool       want_name = settings::radar::show_names();
					const bool       lists_on  = friends_data::has_any() || enemies_data::has_any();
					const float      range     = settings::radar::range();
					const float      max_sq    = (range * 2.f) * (range * 2.f);

					cache::blips.clear();
					for (auto p : game::entities::peds())
					{
						if (!p || p == local) continue;

						const bool npc = p->is_npc_by_type();
						if (npc && !want_peds) continue;
						if (p->is_dead()) continue;

						const game::vec3 pp = p->coordinates();
						const float dx = pp.x - lp.x, dy = pp.y - lp.y, dz = pp.z - lp.z;
						if (!std::isfinite(dx) || !std::isfinite(dy)) continue;
						if (dx * dx + dy * dy > max_sq) continue;

						cache::blip_t b { dx, dy, dz, npc ? cache::KIND_PED : cache::KIND_PLAYER, {} };

						if (!npc && (want_name || lists_on))
						{
							std::string name = game::names::get_player_name(p);
							if (lists_on && !name.empty())
							{
								const int nid = game::names::netid_from_ped(p);
								if (enemies_data::is_enemy(name, nid))       b.kind = cache::KIND_ENEMY;
								else if (friends_data::is_friend(name, nid)) b.kind = cache::KIND_FRIEND;
							}
							if (want_name) b.name = std::move(name);
						}

						cache::blips.push_back(std::move(b));
					}
				}

				inline auto lerp_angle(float a, float b, float t) -> float
				{
					float d = std::fmod(b - a + def::TAU * 1.5f, def::TAU) - def::TAU * 0.5f;
					return a + d * t;
				}

				inline auto angle_diff(float a, float b) -> float
				{
					float d = std::fmod(a - b + def::TAU * 2.f, def::TAU);
					return d;
				}

				inline auto blip_color(cache::kind_t k, const overlay::hud::style_t& s) -> ImU32
				{
					switch (k)
					{
					case cache::KIND_FRIEND:
					{
						const float* c = settings::esp::friend_color();
						return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], 1.f));
					}
					case cache::KIND_ENEMY:
					{
						const float* c = settings::esp::enemy_color();
						return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], 1.f));
					}
					case cache::KIND_PED:
						return IM_COL32(170, 172, 180, 255);
					default:
						return IM_COL32(255, 92, 100, 255);
					}
				}

				inline auto render() -> void
				{
					if (!settings::radar::enabled()) return;

					auto local = game::entities::local_player();
					if (!local) return;

					collect(local);

					using namespace overlay::hud;
					const style_t s   = style();
					const float   t   = (float)ImGui::GetTime();
					const float   dt  = ImGui::GetIO().DeltaTime;
					ImDrawList*   dl  = ImGui::GetForegroundDrawList();
					ImFont*       f_s = font->get(ui_font_data, 11);
					ImFont*       f_b = font->get(ui_font_bold_data, 11);

					const float size  = SCALE(settings::radar::size());
					const float range = settings::radar::range();
					const ImVec2 scr(overlay::utils::overlay_size.x, overlay::utils::overlay_size.y);

					if (drag.pos.x < 0.f) drag.pos = ImVec2(scr.x - size - SCALE(24.f), SCALE(24.f));
					handle_drag(drag, ImVec2(size, size));

					const float  rad = size * 0.5f;
					const ImVec2 c(drag.pos.x + rad, drag.pos.y + rad);
					const float  in  = rad - SCALE(6.f);
					const float  px_per_m = in / range;

					const bool rotate = settings::radar::rotate();
					if (!cache::yaw_init) { cache::anim_yaw = cache::cam_yaw; cache::yaw_init = true; }
					cache::anim_yaw = lerp_angle(cache::anim_yaw, cache::cam_yaw, 1.f - std::exp(-dt * 18.f));
					const float yaw     = rotate ? cache::anim_yaw : 0.f;
					const float heading = rotate ? 0.f : cache::anim_yaw;

					dl->AddCircleFilled(c, rad, s.bg, 64);
					dl->AddCircle(c, rad, drag.dragging ? with_a(s.accent, 0.8f) : s.border, 64, 1.f);

					const ImU32 grid = with_a(s.accent, 0.10f);
					for (int i = 1; i <= 3; ++i)
						dl->AddCircle(c, in * (float)i / 3.f, grid, 48, 1.f);
					dl->AddLine(ImVec2(c.x - in, c.y), ImVec2(c.x + in, c.y), grid, 1.f);
					dl->AddLine(ImVec2(c.x, c.y - in), ImVec2(c.x, c.y + in), grid, 1.f);

					for (int k = 0; k < 24; ++k)
					{
						const float a  = (float)k / 24.f * def::TAU;
						const float r0 = in - (k % 6 == 0 ? SCALE(6.f) : SCALE(3.f));
						dl->AddLine(ImVec2(c.x + sinf(a) * r0, c.y - cosf(a) * r0), ImVec2(c.x + sinf(a) * in, c.y - cosf(a) * in), with_a(s.accent, k % 6 == 0 ? 0.35f : 0.18f), 1.f);
					}

					{
						const float a0 = heading - def::FOV_HALF, a1 = heading + def::FOV_HALF;
						constexpr int N = 16;
						for (int i = 0; i < N; ++i)
						{
							const float u0 = a0 + (a1 - a0) * (float)i / N;
							const float u1 = a0 + (a1 - a0) * (float)(i + 1) / N;
							dl->AddTriangleFilled(c, ImVec2(c.x + sinf(u0) * in, c.y - cosf(u0) * in), ImVec2(c.x + sinf(u1) * in, c.y - cosf(u1) * in), with_a(s.accent, 0.06f));
						}
					}

					const float sweep = std::fmod(t / def::SWEEP_PERIOD, 1.f) * def::TAU;
					{
						const float step = def::SWEEP_TRAIL / def::TRAIL_SLICES;
						for (int i = 0; i < def::TRAIL_SLICES; ++i)
						{
							const float u0 = sweep - step * (float)i;
							const float u1 = u0 - step;
							const float a  = 0.22f * (1.f - (float)i / def::TRAIL_SLICES);
							dl->AddTriangleFilled(c, ImVec2(c.x + sinf(u0) * in, c.y - cosf(u0) * in), ImVec2(c.x + sinf(u1) * in, c.y - cosf(u1) * in), with_a(s.accent, a));
						}
						dl->AddLine(c, ImVec2(c.x + sinf(sweep) * in, c.y - cosf(sweep) * in), with_a(s.accent, 0.85f), 1.5f);
					}

					if (f_b)
					{
						const float  na = -yaw;
						const float  nr = in - SCALE(14.f);
						const ImVec2 np(c.x + sinf(na) * nr, c.y - cosf(na) * nr);
						const ImVec2 ts = f_b->CalcTextSizeA(f_b->FontSize, FLT_MAX, 0.f, "N");
						dl->AddText(f_b, f_b->FontSize, ImVec2(IM_FLOOR(np.x - ts.x * 0.5f), IM_FLOOR(np.y - ts.y * 0.5f)), with_a(s.text, 0.75f), "N");
					}

					const float sy = sinf(yaw), cy = cosf(yaw);
					for (const auto& b : cache::blips)
					{
						const float rx = b.dx * cy - b.dy * sy;
						const float fy = b.dx * sy + b.dy * cy;

						float ox = rx * px_per_m, oy = -fy * px_per_m;
						const float od = sqrtf(ox * ox + oy * oy);
						const bool  outside = od > in - SCALE(4.f);
						if (outside && od > 0.001f)
						{
							const float k = (in - SCALE(4.f)) / od;
							ox *= k; oy *= k;
						}

						const ImVec2 p(c.x + ox, c.y + oy);
						const float  ang  = atan2f(ox, -oy);
						const float  ping = 1.f - ImClamp(angle_diff(sweep, ang) / def::TAU, 0.f, 1.f);
						const float  al   = (outside ? 0.45f : 0.75f) + 0.25f * ping * ping;
						const ImU32  col  = with_a(blip_color(b.kind, s), al);
						const float  br   = b.kind == cache::KIND_PED ? SCALE(2.5f) : SCALE(3.5f);

						if (!outside && ping > 0.92f)
							dl->AddCircle(p, br + SCALE(4.f) * (1.f - (ping - 0.92f) / 0.08f), with_a(col, 0.5f), 16, 1.f);

						dl->AddCircleFilled(p, br + SCALE(1.f), IM_COL32(0, 0, 0, (int)(160 * al)), 16);
						dl->AddCircleFilled(p, br, col, 16);

						if (b.dz > def::HEIGHT_DIFF)
							dl->AddTriangleFilled(ImVec2(p.x, p.y - br - SCALE(5.f)), ImVec2(p.x - SCALE(3.f), p.y - br - SCALE(1.5f)), ImVec2(p.x + SCALE(3.f), p.y - br - SCALE(1.5f)), col);
						else if (b.dz < -def::HEIGHT_DIFF)
							dl->AddTriangleFilled(ImVec2(p.x, p.y + br + SCALE(5.f)), ImVec2(p.x + SCALE(3.f), p.y + br + SCALE(1.5f)), ImVec2(p.x - SCALE(3.f), p.y + br + SCALE(1.5f)), col);

						if (f_s && !b.name.empty() && !outside)
						{
							const ImVec2 ts = f_s->CalcTextSizeA(f_s->FontSize, FLT_MAX, 0.f, b.name.c_str());
							dl->AddText(f_s, f_s->FontSize, ImVec2(IM_FLOOR(p.x - ts.x * 0.5f), IM_FLOOR(p.y + br + SCALE(5.f))), with_a(s.text, 0.85f), b.name.c_str());
						}
					}

					{
						const float ah = SCALE(7.f), aw = SCALE(5.f);
						const float hs = sinf(heading), hc = cosf(heading);
						auto rot = [&](float x, float y) -> ImVec2 { return ImVec2(c.x + x * hc - y * hs, c.y + x * hs + y * hc); };
						const ImVec2 tip = rot(0.f, -ah), mid = rot(0.f, ah * 0.25f);
						dl->AddTriangleFilled(tip, rot(-aw, ah * 0.7f), mid, s.text);
						dl->AddTriangleFilled(tip, mid, rot(aw, ah * 0.7f), with_a(s.text, 0.7f));
					}

					if (f_s)
					{
						char buf[16]; snprintf(buf, sizeof buf, "%.0fm", range);
						const ImVec2 ts = f_s->CalcTextSizeA(f_s->FontSize, FLT_MAX, 0.f, buf);
						const ImVec2 lp(IM_FLOOR(c.x - ts.x * 0.5f), IM_FLOOR(c.y + in - ts.y - SCALE(6.f)));
						dl->AddText(f_s, f_s->FontSize, lp, with_a(s.sub, 0.9f), buf);
					}
				}
			}
		}
	}
}
