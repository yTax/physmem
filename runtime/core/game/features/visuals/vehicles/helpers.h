#pragma once

namespace features
{
	namespace visuals
	{
		namespace vehicles
		{
			namespace helpers
			{
				using screen_bbox = players::helpers::screen_bbox;

				constexpr float BOX_GAP       = 3.f;
				constexpr float LINE_GAP      = 1.f;
				constexpr float ICON_GAP      = 3.f;
				constexpr float PLATE_PAD_X   = 4.f;
				constexpr float PLATE_PAD_Y   = 1.f;
				constexpr float BAR_THICKNESS = 4.f;
				constexpr float RING_MIN_PX   = 3.5f;
				constexpr float RING_RANGE    = 150.f;
				constexpr int   RING_SEGMENTS = 20;

				constexpr const char* ICON_DRIVER = "\xEE\x9F\xBD";

				enum box_style : int
				{
					BOX_FULL,
					BOX_CORNERS,
					BOX_3D
				};

				struct projected_wheels
				{
					ImVec2 points[wheels::WHEEL_COUNT];
					bool   on_screen[wheels::WHEEL_COUNT];
				};

				struct projected_obb
				{
					ImVec2 points[8];
					bool   valid;
				};

				struct layout
				{
					float cx;
					float top;
					float bottom;
					float distance;
				};

				inline auto in_view(const ImVec2& p, float screen_w, float screen_h) -> bool
				{
					return p.x >= -screen_w && p.x <= screen_w * 2.f && p.y >= -screen_h && p.y <= screen_h * 2.f;
				}

				inline auto shifted(const game::vec3& p, const game::vec3& delta) -> game::vec3
				{
					return { p.x + delta.x, p.y + delta.y, p.z + delta.z };
				}

				inline auto project_wheels(const wheels::snapshot& s, const game::vec3& delta, float screen_w, float screen_h, projected_wheels& out) -> void
				{
					for (int w = 0; w < wheels::WHEEL_COUNT; w++)
					{
						out.on_screen[w] = false;
						if (!s.wheels_present[w]) continue;

						out.points[w] = game::c_view_port::world_to_screen(shifted(s.wheels_world[w], delta), out.on_screen[w]);
						if (out.on_screen[w] && !in_view(out.points[w], screen_w, screen_h))
							out.on_screen[w] = false;
					}
				}

				inline auto project_obb(const wheels::snapshot& s, const game::vec3& delta, float screen_w, float screen_h, projected_obb& out) -> void
				{
					out.valid = false;
					if (!s.has_obb) return;

					for (int i = 0; i < 8; i++)
					{
						bool on = false;
						out.points[i] = game::c_view_port::world_to_screen(shifted(s.obb_corners[i], delta), on);
						if (!on || !in_view(out.points[i], screen_w, screen_h)) return;
					}
					out.valid = true;
				}

				inline auto compute_bbox(const projected_obb& obb, float screen_w, float screen_h, screen_bbox& out) -> bool
				{
					if (!obb.valid) return false;

					out.left = 1e9f; out.top = 1e9f; out.right = -1e9f; out.bottom = -1e9f;
					for (int i = 0; i < 8; i++)
					{
						const ImVec2& p = obb.points[i];
						if (p.x < out.left)   out.left   = p.x;
						if (p.y < out.top)    out.top    = p.y;
						if (p.x > out.right)  out.right  = p.x;
						if (p.y > out.bottom) out.bottom = p.y;
					}

					if (out.width() < 4.f)
					{
						const float cx = (out.left + out.right) * 0.5f;
						out.left = cx - 2.f; out.right = cx + 2.f;
					}
					if (out.height() < 4.f)
					{
						const float cy = (out.top + out.bottom) * 0.5f;
						out.top = cy - 2.f; out.bottom = cy + 2.f;
					}

					if (out.width() > screen_w || out.height() > screen_h) return false;
					if (out.right < 0.f || out.bottom < 0.f || out.left > screen_w || out.top > screen_h) return false;

					out.left   = floorf(out.left);
					out.top    = floorf(out.top);
					out.right  = ceilf(out.right);
					out.bottom = ceilf(out.bottom);
					return true;
				}

				inline auto font_scale_for(float distance) -> float
				{
					if (distance < 50.f) return 1.0f;
					if (distance > 200.f) return 0.75f;
					return 1.0f - (distance - 50.f) / 150.f * 0.25f;
				}

				inline auto text_size_for(float base, float distance) -> float
				{
					const float size = base * font_scale_for(distance) * (players::helpers::g_ctx.font_size / 14.f);
					return size < 9.f ? 9.f : size;
				}

				inline auto text_font(float size) -> ImFont*
				{
					ImFont* font = ::overlay::esp_font::get(size);
					return font ? font : overlay::utils::name_font;
				}

				inline auto put_text(ImFont* font, float size, const ImVec2& pos, const std::string& text, float* rgba, bool outlined = true) -> void
				{
					const auto& ctx = players::helpers::g_ctx;
					overlay::draw::draw_text_font(font, ImVec2(floorf(pos.x), floorf(pos.y)), text, rgba,
						outlined && ctx.font_outline, false, size,
						ctx.font_outline_color, ctx.font_outline_thickness);
				}

				inline auto put_icon(float size, const ImVec2& pos, const char* glyph, ImU32 col) -> void
				{
					ImFont* font = fonts_shared::material_icons_font;
					if (!font) return;

					const ImVec2 p(floorf(pos.x), floorf(pos.y));
					const ImU32  shadow = IM_COL32(0, 0, 0, 200);

					auto* dl = ImGui::GetBackgroundDrawList();
					dl->AddText(font, size, ImVec2(p.x + 1.f, p.y), shadow, glyph);
					dl->AddText(font, size, ImVec2(p.x - 1.f, p.y), shadow, glyph);
					dl->AddText(font, size, ImVec2(p.x, p.y + 1.f), shadow, glyph);
					dl->AddText(font, size, ImVec2(p.x, p.y - 1.f), shadow, glyph);
					dl->AddText(font, size, p, col, glyph);
				}

				inline auto icon_width(float size, const char* glyph) -> float
				{
					ImFont* font = fonts_shared::material_icons_font;
					return font ? font->CalcTextSizeA(size, FLT_MAX, 0.f, glyph).x : 0.f;
				}

				inline auto take_above(layout& l, float height) -> float
				{
					l.top -= height;
					const float y = l.top;
					l.top -= LINE_GAP;
					return y;
				}

				inline auto take_below(layout& l, float height) -> float
				{
					const float y = l.bottom;
					l.bottom += height + LINE_GAP;
					return y;
				}

				inline auto draw_skeleton(const projected_wheels& proj) -> void
				{
					float* color = settings::vehicle_esp::skeleton_color();

					const float thickness = settings::vehicle_esp::skeleton_thickness;
					const ImU32 shadow    = IM_COL32(0, 0, 0, (int)(color[3] * 200.f));
					const ImU32 bright    = overlay::ft_im(color);

					auto* dl = ImGui::GetBackgroundDrawList();

					for (int i = 0; i < wheels::connection_count; i++)
					{
						const auto& link = wheels::connections[i];
						if (!proj.on_screen[link.a] || !proj.on_screen[link.b])
							continue;

						dl->AddLine(proj.points[link.a], proj.points[link.b], shadow, thickness + 1.5f);
						dl->AddLine(proj.points[link.a], proj.points[link.b], bright, thickness);
					}
				}

				inline auto tire_color(float frac) -> ImU32
				{
					if (frac < 0.f)
						return IM_COL32(225, 228, 235, 235);
					if (frac < 0.05f)
						return IM_COL32(230, 50, 50, 240);

					float r, g, b;
					if (frac < 0.5f)
					{
						const float t = frac / 0.5f;
						r = 1.0f;
						g = 0.4f + 0.6f * t;
						b = 0.0f;
					}
					else
					{
						const float t = (frac - 0.5f) / 0.5f;
						r = 1.0f - 0.7f * t;
						g = 1.0f;
						b = 0.2f * t;
					}
					return IM_COL32((int)(r * 255), (int)(g * 255), (int)(b * 255), 235);
				}

				inline auto draw_wheels(const wheels::snapshot& s, const game::vec3& delta, const projected_wheels& proj) -> void
				{
					const float user_radius = settings::vehicle_esp::wheels_radius();

					float scale = 50.f / (s.distance < 5.f ? 5.f : s.distance);
					if (scale > 1.0f)  scale = 1.0f;
					if (scale < 0.25f) scale = 0.25f;

					float dot_radius = user_radius * scale;
					if (dot_radius < 1.5f) dot_radius = 1.5f;

					const ImU32 shadow = IM_COL32(0, 0, 0, 210);
					const bool  rings  = s.distance <= RING_RANGE;

					auto* dl = ImGui::GetBackgroundDrawList();

					for (int w = 0; w < wheels::WHEEL_COUNT; w++)
					{
						if (!proj.on_screen[w]) continue;

						const ImVec2& center = proj.points[w];
						const ImU32   col    = tire_color(s.tire_health[w]);

						bool drawn = false;
						if (rings)
						{
							const game::vec3  c = shifted(s.wheels_world[w], delta);
							const game::vec3& f = s.wheels_fwd[w];
							const game::vec3& u = s.wheels_up[w];
							const float       r = s.wheel_radius[w];

							ImVec2 pts[RING_SEGMENTS];
							float  reach = 0.f;
							bool   ok    = true;

							for (int i = 0; i < RING_SEGMENTS && ok; i++)
							{
								const float a  = (float)i * (6.2831853f / (float)RING_SEGMENTS);
								const float ca = cosf(a) * r, sa = sinf(a) * r;

								bool on = false;
								pts[i] = game::c_view_port::world_to_screen({ c.x + f.x * ca + u.x * sa, c.y + f.y * ca + u.y * sa, c.z + f.z * ca + u.z * sa }, on);
								if (!on) { ok = false; break; }

								const float dx = pts[i].x - center.x, dy = pts[i].y - center.y;
								const float d  = dx * dx + dy * dy;
								if (d > reach) reach = d;
							}

							reach = sqrtf(reach);
							if (ok && reach >= RING_MIN_PX)
							{
								dl->AddPolyline(pts, RING_SEGMENTS, shadow, ImDrawFlags_Closed, 3.0f);
								dl->AddPolyline(pts, RING_SEGMENTS, col,    ImDrawFlags_Closed, 1.5f);

								float hub = reach * 0.16f;
								if (hub > user_radius) hub = user_radius;
								if (hub < 1.2f)        hub = 1.2f;
								dl->AddCircleFilled(center, hub + 1.f, shadow, 12);
								dl->AddCircleFilled(center, hub, col, 12);
								drawn = true;
							}
						}

						if (!drawn)
						{
							dl->AddCircleFilled(center, dot_radius + 1.f, shadow, 16);
							dl->AddCircleFilled(center, dot_radius, col, 16);
						}
					}
				}

				inline auto draw_box(const screen_bbox& box, const projected_obb& obb, int style) -> void
				{
					float* const color     = settings::vehicle_esp::box_color();
					const float  thickness = settings::vehicle_esp::box_thickness;

					if (style == BOX_3D && obb.valid)
					{
						const ImU32 shadow = IM_COL32(0, 0, 0, 180);
						const ImU32 bright = overlay::ft_im(color);

						auto* dl = ImGui::GetBackgroundDrawList();
						for (int pass = 0; pass < 2; pass++)
						{
							for (int i = 0; i < 8; i++)
							{
								for (int bit = 1; bit <= 4; bit <<= 1)
								{
									if (i & bit) continue;
									const ImVec2& a = obb.points[i];
									const ImVec2& b = obb.points[i | bit];
									if (pass == 0) dl->AddLine(a, b, shadow, thickness + 1.5f);
									else           dl->AddLine(a, b, bright, thickness);
								}
							}
						}
						return;
					}

					if (style == BOX_CORNERS)
					{
						players::helpers::draw_corned_box(box.left, box.top, box.width(), box.height(), color, thickness);
						return;
					}

					overlay::draw::draw_box(box.left, box.top, box.width(), box.height(), color, thickness);
				}

				inline auto draw_marker(const ImVec2& at, float radius, float* rgba) -> void
				{
					auto* dl = ImGui::GetBackgroundDrawList();
					dl->AddCircleFilled(at, radius + 1.5f, IM_COL32(0, 0, 0, 200), 20);
					dl->AddCircleFilled(at, radius, overlay::ft_im(rgba), 20);
				}

				inline auto draw_health_boxed(const screen_bbox& box, float frac, players::helpers::bbox_pads& pads) -> void
				{
					players::helpers::draw_stat_bar(box, players::helpers::SIDE_LEFT, frac, settings::vehicle_esp::health_color(), pads);
				}

				inline auto draw_health_inline(layout& l, float frac) -> void
				{
					if (frac < 0.f) frac = 0.f;
					if (frac > 1.f) frac = 1.f;

					const float width = floorf(38.f * font_scale_for(l.distance));
					const float x     = floorf(l.cx - width * 0.5f);
					const float y     = floorf(take_below(l, BAR_THICKNESS + 1.f));

					overlay::draw::draw_rect_filled(x, y, width, BAR_THICKNESS, IM_COL32(0, 0, 0, 200), 1.f);
					overlay::draw::draw_rect_filled(x + 1.f, y + 1.f, (width - 2.f) * frac, BAR_THICKNESS - 2.f, overlay::ft_im(settings::vehicle_esp::health_color()), 1.f);
				}

				inline auto draw_title(layout& l, const char* name, bool driver, bool driver_is_npc, uint32_t lock_state, bool show_lock, float* name_rgba) -> void
				{
					const float  size = text_size_for(13.f, l.distance);
					ImFont*      font = text_font(size);
					const float  icon = size * 1.05f;

					const bool has_name = name && name[0];
					const bool locked   = show_lock && lock_state >= 2 && lock_state <= 32;
					const bool unlocked = show_lock && lock_state == 1;
					const char* lock_glyph = locked ? MICON_LOCK : (unlocked ? MICON_LOCK_OPEN : nullptr);

					const std::string text = has_name ? std::string(name) : std::string();
					const ImVec2 name_size = has_name ? font->CalcTextSizeA(size, FLT_MAX, 0.f, text.c_str()) : ImVec2(0.f, size);

					const float driver_w = driver     ? icon_width(icon, ICON_DRIVER) : 0.f;
					const float lock_w   = lock_glyph ? icon_width(icon, lock_glyph)  : 0.f;

					float total = name_size.x;
					if (driver_w > 0.f) total += driver_w + (has_name ? ICON_GAP : 0.f);
					if (lock_w > 0.f)   total += lock_w + ((has_name || driver_w > 0.f) ? ICON_GAP : 0.f);
					if (total <= 0.f) return;

					const float row_h = name_size.y > icon ? name_size.y : icon;
					const float y     = take_above(l, row_h);
					float       x     = l.cx - total * 0.5f;

					if (driver_w > 0.f)
					{
						const ImU32 col = driver_is_npc ? IM_COL32(170, 174, 186, 235) : overlay::ft_im(name_rgba);
						put_icon(icon, ImVec2(x, y + (row_h - icon) * 0.5f), ICON_DRIVER, col);
						x += driver_w + ICON_GAP;
					}

					if (has_name)
					{
						put_text(font, size, ImVec2(x, y + (row_h - name_size.y) * 0.5f), text, name_rgba);
						x += name_size.x + ICON_GAP;
					}

					if (lock_glyph)
					{
						const ImU32 col = locked ? IM_COL32(255, 112, 112, 240) : IM_COL32(120, 230, 140, 240);
						put_icon(icon, ImVec2(x, y + (row_h - icon) * 0.5f), lock_glyph, col);
					}
				}

				inline auto draw_line(layout& l, const std::string& text, float* rgba) -> void
				{
					if (text.empty()) return;

					const float  size = text_size_for(12.f, l.distance);
					ImFont*      font = text_font(size);
					const ImVec2 ts   = font->CalcTextSizeA(size, FLT_MAX, 0.f, text.c_str());

					const float y = take_below(l, ts.y);
					put_text(font, size, ImVec2(l.cx - ts.x * 0.5f, y), text, rgba);
				}

				inline auto draw_plate(layout& l, const std::string& text, float* rgba) -> void
				{
					if (text.empty()) return;

					const float  size = text_size_for(11.f, l.distance);
					ImFont*      font = text_font(size);
					const ImVec2 ts   = font->CalcTextSizeA(size, FLT_MAX, 0.f, text.c_str());

					const float w = floorf(ts.x + PLATE_PAD_X * 2.f);
					const float h = floorf(ts.y + PLATE_PAD_Y * 2.f);
					const float x = floorf(l.cx - w * 0.5f);
					const float y = floorf(take_below(l, h + 1.f) + 1.f);

					auto* dl = ImGui::GetBackgroundDrawList();
					dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(10, 11, 16, 205), 2.f);
					dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), ImGui::ColorConvertFloat4ToU32(ImVec4(rgba[0], rgba[1], rgba[2], rgba[3] * 0.55f)), 2.f, 0, 1.f);

					put_text(font, size, ImVec2(x + PLATE_PAD_X, y + PLATE_PAD_Y), text, rgba, false);
				}
			}
		}
	}
}
