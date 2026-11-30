#pragma once

namespace features
{
	namespace visuals
	{
		namespace players
		{
			namespace helpers
			{
				struct esp_ctx
				{
					float* skeleton_color;
					float* skeleton_invisible_color;
					float  skeleton_thickness;

					float* head_circle_color;
					float* head_circle_invisible_color;
					float  head_circle_size;
					float  head_circle_thickness;
					int    head_circle_style;

					float* view_angle_color;

					float* box_color;
					float* box_invisible_color;
					int    box_style;
					float  box_thickness;
					float* box_fill_color;

					float* name_color;
					float* name_invisible_color;
					int    name_position;

					float* weapon_color;
					float* weapon_invisible_color;
					int    weapon_position;
					int    weapon_display;
					float  weapon_icon_size;

					float* distance_color;
					float* distance_invisible_color;
					int    distance_position;

					float* health_color;
					int    health_position;

					float* armor_color;
					int    armor_position;

					float  font_size;
					bool   font_outline;
					float* font_outline_color;
					float  font_outline_thickness;

					bool   valid;
				};
				inline esp_ctx g_ctx {};

				inline auto refresh_ctx() -> void
				{
					g_ctx.skeleton_color              = settings::esp::skeleton_color();
					g_ctx.skeleton_invisible_color    = settings::esp::skeleton_invisible_color();
					g_ctx.skeleton_thickness          = settings::esp::skeleton_thickness();

					g_ctx.head_circle_color           = settings::esp::head_circle_color();
					g_ctx.head_circle_invisible_color = settings::esp::head_circle_invisible_color();
					g_ctx.head_circle_size            = settings::esp::head_circle_size();
					g_ctx.head_circle_thickness       = settings::esp::head_circle_thickness();
					g_ctx.head_circle_style           = settings::esp::head_circle_style();

					g_ctx.view_angle_color            = settings::esp::view_angle_color();

					g_ctx.box_color                   = settings::esp::box_color();
					g_ctx.box_invisible_color         = settings::esp::box_invisible_color();
					g_ctx.box_style                   = settings::esp::box_style();
					g_ctx.box_thickness               = settings::esp::box_thickness;
					g_ctx.box_fill_color              = settings::esp::box_fill_color();

					g_ctx.name_color                  = settings::esp::name_color();
					g_ctx.name_invisible_color        = settings::esp::name_invisible_color();
					g_ctx.name_position               = settings::esp::name_position();

					g_ctx.weapon_color                = settings::esp::weapon_color();
					g_ctx.weapon_invisible_color      = settings::esp::weapon_invisible_color();
					g_ctx.weapon_position             = settings::esp::weapon_position();
					g_ctx.weapon_display              = settings::esp::weapon_display();
					g_ctx.weapon_icon_size            = settings::esp::weapon_icon_size();

					g_ctx.distance_color              = settings::esp::distance_color();
					g_ctx.distance_invisible_color    = settings::esp::distance_invisible_color();
					g_ctx.distance_position           = settings::esp::distance_position();

					g_ctx.health_color                = settings::esp::health_color();
					g_ctx.health_position             = settings::esp::health_position();

					g_ctx.armor_color                 = settings::esp::armor_color();
					g_ctx.armor_position              = settings::esp::armor_position();

					g_ctx.font_size                   = settings::esp::font_size();
					g_ctx.font_outline                = settings::esp::font_outline();
					g_ctx.font_outline_color          = settings::esp::font_outline_color();
					g_ctx.font_outline_thickness      = settings::esp::font_outline_thickness();


					g_ctx.valid = true;
				}

				struct projected_skeleton
				{
					ImVec2 points[skeleton::BONE_COUNT];
					bool   on_screen[skeleton::BONE_COUNT];
				};

				struct screen_bbox
				{
					float left, top, right, bottom;
					float width()  const { return right - left; }
					float height() const { return bottom - top; }
				};

				inline auto project_skeleton(const game::vec3 bones_world[skeleton::BONE_COUNT], float screen_width, float screen_height, projected_skeleton& out) -> void
				{
					for (int bone = 0; bone < skeleton::BONE_COUNT; bone++)
					{
						const auto& bw = bones_world[bone];
						if (bw.x == 0.f && bw.y == 0.f && bw.z == 0.f)
						{
							out.on_screen[bone] = false;
							continue;
						}

						out.points[bone] = game::c_view_port::world_to_screen(bw, out.on_screen[bone]);

						if (out.on_screen[bone])
						{
							float x = out.points[bone].x;
							float y = out.points[bone].y;

							if (x < -screen_width || x > screen_width * 2.f || y < -screen_height || y > screen_height * 2.f)
								out.on_screen[bone] = false;
						}
					}
				}

				inline auto has_valid_torso(const game::vec3 bones_world[skeleton::BONE_COUNT]) -> bool
				{
					const game::vec3& head   = bones_world[skeleton::BONE_HEAD];
					const game::vec3& pelvis = bones_world[skeleton::BONE_PELVIS];

					if (head.x == 0.f && head.y == 0.f && head.z == 0.f &&
					    pelvis.x == 0.f && pelvis.y == 0.f && pelvis.z == 0.f)
						return false;

					float dx = head.x - pelvis.x;
					float dy = head.y - pelvis.y;
					float dz = head.z - pelvis.z;

					float torso_length_sq = dx * dx + dy * dy + dz * dz;

					return torso_length_sq <= 100.f;
				}

				inline auto compute_bbox(const projected_skeleton& proj, screen_bbox& out) -> bool
				{
					out.left   =  1e9f;
					out.top    =  1e9f;
					out.right  = -1e9f;
					out.bottom = -1e9f;

					bool any = false;

					for (int bone = 0; bone < skeleton::BONE_COUNT; bone++)
					{
						if (!proj.on_screen[bone])
							continue;

						float x = proj.points[bone].x;
						float y = proj.points[bone].y;

						if (x < out.left)   out.left   = x;
						if (y < out.top)    out.top    = y;
						if (x > out.right)  out.right  = x;
						if (y > out.bottom) out.bottom = y;

						any = true;
					}

					if (!any)
						return false;

					bool head_ok   = proj.on_screen[skeleton::BONE_HEAD];
					bool pelvis_ok = proj.on_screen[skeleton::BONE_PELVIS];

					if (head_ok && pelvis_ok)
					{
						float hp_h = fabsf(proj.points[skeleton::BONE_HEAD].y - proj.points[skeleton::BONE_PELVIS].y);
						if (hp_h < 4.f) hp_h = 4.f;

						float height = out.bottom - out.top;
						if (height < hp_h)
						{
							float cy = (out.top + out.bottom) * 0.5f;
							out.top    = cy - hp_h * 0.5f;
							out.bottom = cy + hp_h * 0.5f;
							height     = hp_h;
						}

						float width = out.right - out.left;
						if (width < height * 0.3f)
						{
							float cx = (out.left + out.right) * 0.5f;
							out.left  = cx - height * 0.15f;
							out.right = cx + height * 0.15f;
						}
					}

					return true;
				}

				inline auto pad_bbox(screen_bbox& box) -> void
				{
					float width  = box.width();
					float height = box.height();

					float pad_x      = width  * 0.10f;
					float pad_top    = height * 0.12f;
					float pad_bottom = height * 0.02f;

					box.left   -= pad_x;
					box.right  += pad_x;
					box.top    -= pad_top;
					box.bottom += pad_bottom;
				}

				inline auto rgb_rainbow_color(float speed = 1.0f) -> ImU32
				{
					float t = (float)ImGui::GetTime() * speed;
					float h = t - floorf(t);
					float r = 0.f, g = 0.f, b = 0.f;
					ImGui::ColorConvertHSVtoRGB(h, 1.0f, 1.0f, r, g, b);
					return IM_COL32((int)(r * 255), (int)(g * 255), (int)(b * 255), 255);
				}

				inline auto rgb_rainbow_float(float out[4], float speed = 1.0f) -> void
				{
					float t = (float)ImGui::GetTime() * speed;
					float h = t - floorf(t);
					ImGui::ColorConvertHSVtoRGB(h, 1.0f, 1.0f, out[0], out[1], out[2]);
					out[3] = 1.0f;
				}

				inline auto draw_skeleton(const projected_skeleton& proj, bool ped_visible, bool rgb_override = false, float* color_override = nullptr) -> void
				{
					float  rainbow[4];
					float* color;
					if (color_override)
					{
						color = color_override;
					}
					else if (rgb_override)
					{
						rgb_rainbow_float(rainbow);
						color = rainbow;
					}
					else
					{
						color = ped_visible ? g_ctx.skeleton_color : g_ctx.skeleton_invisible_color;
					}

					for (int i = 0; i < skeleton::connection_count; i++)
					{
						const auto& link = skeleton::connections[i];

						if (!proj.on_screen[link.a] || !proj.on_screen[link.b])
							continue;

						overlay::draw::draw_line(proj.points[link.a].x, proj.points[link.a].y, proj.points[link.b].x, proj.points[link.b].y, color, g_ctx.skeleton_thickness);
					}
				}

				inline auto draw_head_circle(const projected_skeleton& proj, bool ped_visible, bool rgb_override = false, float* color_override = nullptr) -> void
				{
					if (!proj.on_screen[skeleton::BONE_HEAD])
						return;

					const ImVec2& head = proj.points[skeleton::BONE_HEAD];

					float radius = 8.f;
					if (proj.on_screen[skeleton::BONE_NECK])
					{
						const ImVec2& neck = proj.points[skeleton::BONE_NECK];
						radius = fabsf(head.y - neck.y) + 2.f;
					}

					float size_mul = g_ctx.head_circle_size;
					if (size_mul < 0.3f) size_mul = 0.3f;
					radius *= size_mul;

					float thick = g_ctx.head_circle_thickness;
					if (thick < 0.5f) thick = 0.5f;

					float  rainbow[4];
					float* color;
					if (color_override)
					{
						color = color_override;
					}
					else if (rgb_override)
					{
						rgb_rainbow_float(rainbow);
						color = rainbow;
					}
					else
					{
						color = ped_visible ? g_ctx.head_circle_color : g_ctx.head_circle_invisible_color;
					}

					ImU32 col = ImColor(color[0], color[1], color[2], color[3]);
					auto* dl  = ImGui::GetBackgroundDrawList();

					int style = g_ctx.head_circle_style;

					switch (style)
					{
					case 1:
					{
						float dot_r = 3.f * size_mul;
						if (dot_r < 1.5f) dot_r = 1.5f;
						dl->AddCircleFilled(head, dot_r, col);
						break;
					}
					case 2:
					{
						float h = radius * 0.7f;
						dl->AddRect(ImVec2(head.x - h, head.y - h), ImVec2(head.x + h, head.y + h), col, 0.f, 0, thick);
						break;
					}
					case 3:
					{
						ImU32 fill = ImColor(color[0], color[1], color[2], color[3] * 0.3f);
						dl->AddCircleFilled(head, radius, fill);
						dl->AddCircle(head, radius, col, 0, thick);
						break;
					}
					default:
						dl->AddCircle(head, radius, col, 0, thick);
						break;
					}
				}

				inline auto build_flag_tag(const skeleton::snapshot& snap) -> std::string
				{
					if (!snap.has_anti_hs && !snap.has_ghost) return std::string();

					std::string s;
					if (snap.has_anti_hs) s += xor_a(" [HS]");
					if (snap.has_ghost)   s += xor_a(" [BB]");
					return s;
				}

				inline auto draw_view_angle(const skeleton::snapshot& snap, const game::vec3 bones_world[skeleton::BONE_COUNT]) -> void
				{
					game::vec3 fwd = snap.forward_dir;
					float fl = sqrtf(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z);
					if (fl < 0.1f || fl > 1.5f) return;

					constexpr float length = 0.85f;
					const game::vec3& head = bones_world[skeleton::BONE_HEAD];

					game::vec3 end{ head.x + fwd.x * length, head.y + fwd.y * length, head.z + fwd.z * length };

					bool s1 = false, s2 = false;
					ImVec2 p1 = game::c_view_port::world_to_screen(head, s1);
					ImVec2 p2 = game::c_view_port::world_to_screen(end,  s2);
					if (!s1 || !s2) return;

					float* color = g_ctx.view_angle_color;
					ImU32 base   = ImColor(color[0], color[1], color[2], color[3]);
					ImU32 fade   = ImColor(color[0], color[1], color[2], color[3] * 0.f);
					ImU32 shadow = ImColor(0.f, 0.f, 0.f, color[3] * 0.45f);

					auto* dl = ImGui::GetBackgroundDrawList();

					dl->AddLine(p1, p2, shadow, 2.6f);
					dl->AddLine(p1, p2, base,   1.0f);

					float dx = p2.x - p1.x;
					float dy = p2.y - p1.y;
					float len2d = sqrtf(dx * dx + dy * dy);
					if (len2d > 1.f)
					{
						float nx = dx / len2d, ny = dy / len2d;
						float fade_start_t = 0.7f;
						ImVec2 fade_start{ p1.x + nx * (len2d * fade_start_t), p1.y + ny * (len2d * fade_start_t) };
						dl->AddLine(fade_start, p2, fade, 1.0f);
					}
				}

				inline auto draw_corned_box(float x, float y, float w, float h, float* color, float thickness) -> void
				{
					auto* dl = ImGui::GetBackgroundDrawList();
					ImU32 c = overlay::ft_im(color);
					ImU32 shadow = ImColor(0, 0, 0, 180);

					float corner_len = (std::min)(w, h) * 0.25f;

					struct line { float x1, y1, x2, y2; };
					line lines[8] = {
						{ x,     y,     x + corner_len, y     },
						{ x,     y,     x,              y + corner_len },
						{ x + w, y,     x + w - corner_len, y },
						{ x + w, y,     x + w,          y + corner_len },
						{ x,     y + h, x + corner_len, y + h },
						{ x,     y + h, x,              y + h - corner_len },
						{ x + w, y + h, x + w - corner_len, y + h },
						{ x + w, y + h, x + w,          y + h - corner_len },
					};

					for (auto& l : lines)
					{
						dl->AddLine(ImVec2(l.x1, l.y1), ImVec2(l.x2, l.y2), shadow, thickness + 1.5f);
						dl->AddLine(ImVec2(l.x1, l.y1), ImVec2(l.x2, l.y2), c,      thickness);
					}
				}

				inline auto draw_box(const screen_bbox& box, bool ped_visible, bool rgb_override = false, float* color_override = nullptr) -> void
				{
					float  rainbow[4];
					float* color;
					if (color_override)
					{
						color = color_override;
					}
					else if (rgb_override)
					{
						rgb_rainbow_float(rainbow);
						color = rainbow;
					}
					else
					{
						color = ped_visible ? g_ctx.box_color : g_ctx.box_invisible_color;
					}

					const int   style     = g_ctx.box_style;
					const float thickness = g_ctx.box_thickness;
					const float w         = box.width();
					const float h         = box.height();

					if (style == 2)
					{
						draw_corned_box(box.left, box.top, w, h, color, thickness);
						return;
					}

					if (style == 1)
					{
						float* fc = g_ctx.box_fill_color;
						ImU32 fill_col = ImColor(fc[0], fc[1], fc[2], fc[3]);
						overlay::draw::draw_rect_filled(box.left, box.top, w, h, fill_col);
					}

					overlay::draw::draw_box(box.left, box.top, w, h, color, thickness);
				}

				struct bbox_pads
				{
					float top    { 0.f };
					float bottom { 0.f };
					float left   { 0.f };
					float right  { 0.f };
					float left_y { 0.f };
					float right_y{ 0.f };
				};

				struct bar_layout
				{
					float bg_x, bg_y, bg_w, bg_h;
					bool  vertical;
				};

				enum side : int
				{
					SIDE_TOP    = 0,
					SIDE_BOTTOM = 1,
					SIDE_LEFT   = 2,
					SIDE_RIGHT  = 3,
				};

				inline auto reserve_side(const screen_bbox& box, int position, float thickness, float gap, bbox_pads& pads, float& out_x, float& out_y, float& out_w, float& out_h) -> void
				{
					switch (position)
					{
					case SIDE_TOP:
						out_x = box.left;
						out_y = box.top - pads.top - gap - thickness;
						out_w = box.width();
						out_h = thickness;
						pads.top += gap + thickness;
						break;
					case SIDE_BOTTOM:
						out_x = box.left;
						out_y = box.bottom + pads.bottom + gap;
						out_w = box.width();
						out_h = thickness;
						pads.bottom += gap + thickness;
						break;
					case SIDE_RIGHT:
						out_x = box.right + pads.right + gap;
						out_y = box.top;
						out_w = thickness;
						out_h = box.height();
						pads.right += gap + thickness;
						break;
					default:
						out_x = box.left - pads.left - gap - thickness;
						out_y = box.top;
						out_w = thickness;
						out_h = box.height();
						pads.left += gap + thickness;
						break;
					}
				}

				inline auto place_text(const screen_bbox& box, int position, float w, float h, bbox_pads& pads, float& out_x, float& out_y) -> void
				{
					constexpr float side_gap = 4.f;
					switch (position)
					{
					case SIDE_BOTTOM:
						out_x = box.left + box.width() * 0.5f - w * 0.5f;
						out_y = box.bottom + pads.bottom;
						pads.bottom += h;
						break;
					case SIDE_LEFT:
						out_x = box.left - pads.left - side_gap - w;
						out_y = box.top + pads.left_y;
						pads.left_y += h;
						break;
					case SIDE_RIGHT:
						out_x = box.right + pads.right + side_gap;
						out_y = box.top + pads.right_y;
						pads.right_y += h;
						break;
					default:
						out_x = box.left + box.width() * 0.5f - w * 0.5f;
						out_y = box.top - pads.top - h;
						pads.top += h;
						break;
					}
				}

				inline auto layout_bar(const screen_bbox& box, int position, float bg_thickness, float gap, bbox_pads& pads) -> bar_layout
				{
					bar_layout out {};
					out.vertical = (position == SIDE_LEFT || position == SIDE_RIGHT);

					reserve_side(box, position, bg_thickness, gap, pads, out.bg_x, out.bg_y, out.bg_w, out.bg_h);

					return out;
				}

				inline auto draw_stat_bar(const screen_bbox& box, int position, float fraction, float* rgba, bbox_pads& pads) -> void
				{
					if (fraction < 0.f) fraction = 0.f;
					if (fraction > 1.f) fraction = 1.f;

					ImU32 fill_col = IM_COL32((uint8_t)(rgba[0] * 255), (uint8_t)(rgba[1] * 255), (uint8_t)(rgba[2] * 255), (uint8_t)(rgba[3] * 255));
					ImU32 bg_col   = IM_COL32(0, 0, 0, 200);

					constexpr float fill_thickness = 2.f;
					constexpr float inner_padding  = 1.f;
					constexpr float gap_to_box     = 2.f;
					constexpr float rounding       = 1.f;

					float bg_thickness = fill_thickness + inner_padding * 2.f;

					bar_layout layout = layout_bar(box, position, bg_thickness, gap_to_box, pads);

					overlay::draw::draw_rect_filled(layout.bg_x, layout.bg_y, layout.bg_w, layout.bg_h, bg_col, rounding);

					float fill_x, fill_y, fill_w, fill_h;

					if (layout.vertical)
					{
						float inner_h = layout.bg_h - inner_padding * 2.f;
						fill_x = layout.bg_x + inner_padding;
						fill_w = fill_thickness;
						fill_h = inner_h * fraction;
						fill_y = layout.bg_y + inner_padding + (inner_h - fill_h);
					}
					else
					{
						float inner_w = layout.bg_w - inner_padding * 2.f;
						fill_x = layout.bg_x + inner_padding;
						fill_y = layout.bg_y + inner_padding;
						fill_w = inner_w * fraction;
						fill_h = fill_thickness;
					}

					overlay::draw::draw_rect_filled(fill_x, fill_y, fill_w, fill_h, fill_col, rounding);
				}

				inline auto draw_name(const screen_bbox& box, const std::string& name, bool ped_visible, float distance, bbox_pads& pads, bool rgb_override = false, float* color_override = nullptr, const std::string& flag_suffix = std::string(), float* flag_color = nullptr) -> void
				{
					if (name.empty())
						return;

					float  rainbow[4];
					float* rgba;
					if (color_override)
					{
						rgba = color_override;
					}
					else if (rgb_override)
					{
						rgb_rainbow_float(rainbow);
						rgba = rainbow;
					}
					else
					{
						rgba = ped_visible ? g_ctx.name_color : g_ctx.name_invisible_color;
					}

					const float base_sz = g_ctx.font_size;
					float scale = base_sz - distance * 0.025f;
					if (scale < base_sz - 2.f) scale = base_sz - 2.f;
					if (scale > base_sz)       scale = base_sz;

					ImFont* font = ::overlay::esp_font::get(scale);
					if (!font) font = overlay::utils::name_font;
					ImVec2  name_size = font->CalcTextSizeA(scale, FLT_MAX, 0.f, name.c_str());

					ImVec2 flag_size{ 0.f, 0.f };
					const bool has_flag = !flag_suffix.empty() && flag_color;
					if (has_flag)
						flag_size = font->CalcTextSizeA(scale, FLT_MAX, 0.f, flag_suffix.c_str());

					const bool   fo_on     = g_ctx.font_outline;
					float* const fo_col    = g_ctx.font_outline_color;
					const float  fo_thick  = g_ctx.font_outline_thickness;

					float total_w   = name_size.x + flag_size.x;
					float row_h     = name_size.y;

					float x, y;
					place_text(box, g_ctx.name_position, total_w, row_h, pads, x, y);

					overlay::draw::draw_text_font(font, ImVec2(x, y), name, rgba, fo_on, false, scale, fo_col, fo_thick);
					x += name_size.x;
					if (has_flag)
					{
						overlay::draw::draw_text_font(font, ImVec2(x, y), flag_suffix, flag_color, fo_on, false, scale, fo_col, fo_thick);
						x += flag_size.x;
					}
				}

				inline auto draw_weapon(const screen_bbox& box, const std::string& weapon, uint32_t weapon_hash, bool ped_visible, float distance, bbox_pads& pads, float* color_override = nullptr) -> void
				{
					if (weapon.empty() && weapon_hash == 0)
						return;

					float* rgba = color_override ? color_override : (ped_visible ? g_ctx.weapon_color : g_ctx.weapon_invisible_color);

					const int position = g_ctx.weapon_position;
					const int display  = g_ctx.weapon_display;

					weapon_glyphs::icon_t icon{ nullptr, nullptr };
					if (display == 0)
					{
						if (weapon_hash != 0)
							icon = weapon_glyphs::get(weapon_hash);
						if (!icon.font && !weapon.empty())
							icon = weapon_glyphs::by_name_cached(weapon_hash, weapon);
					}

					if (icon.font && icon.glyph)
					{
						float ic = g_ctx.weapon_icon_size;
						float dist_scale = 1.0f - distance * 0.0015f;
						if (dist_scale < 0.65f) dist_scale = 0.65f;
						if (dist_scale > 1.0f)  dist_scale = 1.0f;
						ic *= dist_scale;

						ImVec2 size = icon.font->CalcTextSizeA(ic, FLT_MAX, 0.f, icon.glyph);

						float cx, y;
						constexpr float nudge = 4.f;
						if (position == SIDE_LEFT || position == SIDE_RIGHT)
						{
							place_text(box, position, size.x, size.y, pads, cx, y);
						}
						else
						{
							cx = box.left + box.width() * 0.5f - size.x * 0.5f;
							if (position == SIDE_BOTTOM)
							{
								y = box.bottom + pads.bottom + nudge;
								pads.bottom += nudge + size.y;
							}
							else
							{
								y = box.top - pads.top - size.y + nudge;
								pads.top += size.y;
							}
						}

						overlay::draw::draw_text_font(icon.font, ImVec2(cx, y), icon.glyph, rgba, true, false, ic);
						return;
					}

					if (weapon.empty()) return;

					const float base_sz = g_ctx.font_size;
					float scale = base_sz - distance * 0.025f;
					if (scale < base_sz - 3.f) scale = base_sz - 3.f;
					if (scale > base_sz)       scale = base_sz;

					ImFont* font = ::overlay::esp_font::get(scale);
					if (!font) font = overlay::utils::name_font;
					ImVec2  size = font->CalcTextSizeA(scale, FLT_MAX, 0.f, weapon.c_str());

					float cx, y;
					place_text(box, position, size.x, size.y, pads, cx, y);

					overlay::draw::draw_text_font(font, ImVec2(cx, y), weapon, rgba,
						g_ctx.font_outline, false, scale,
						g_ctx.font_outline_color, g_ctx.font_outline_thickness);
				}

				inline auto draw_distance(const screen_bbox& box, float distance, bool ped_visible, bbox_pads& pads, float* color_override = nullptr) -> void
				{
					float* rgba = color_override ? color_override : (ped_visible ? g_ctx.distance_color : g_ctx.distance_invisible_color);

					const float base_sz = g_ctx.font_size;
					float scale = base_sz - distance * 0.025f;
					if (scale < base_sz - 3.f) scale = base_sz - 3.f;
					if (scale > base_sz)       scale = base_sz;

					char buf[16];
					snprintf(buf, sizeof(buf), "%dm", (int)distance);

					ImFont* font = ::overlay::esp_font::get(scale);
					if (!font) font = overlay::utils::name_font;
					ImVec2  size = font->CalcTextSizeA(scale, FLT_MAX, 0.f, buf);

					float cx, y;
					place_text(box, g_ctx.distance_position, size.x, size.y, pads, cx, y);

					overlay::draw::draw_text_font(font, ImVec2(cx, y), buf, rgba,
						g_ctx.font_outline, false, scale,
						g_ctx.font_outline_color, g_ctx.font_outline_thickness);
				}

				inline auto draw_health_bar(const screen_bbox& box, const skeleton::snapshot& snap, bbox_pads& pads) -> void
				{
					if (box.width() > 300.f || box.height() > 600.f) return;

					float current_health = snap.health;
					float maximum_health = snap.max_health;
					float threshold      = snap.health_threshold;

					if (threshold < 1.f && maximum_health > 150.f)
						threshold = 100.f;

					float alive_range = maximum_health - threshold;
					float fraction;
					if (alive_range > 0.f)
					{
						fraction = (current_health - threshold) / alive_range;
						if (fraction < 0.f) fraction = 0.f;
						if (fraction > 1.f) fraction = 1.f;
					}
					else
						fraction = 0.f;

					draw_stat_bar(box, g_ctx.health_position, fraction, g_ctx.health_color, pads);
				}

				inline auto draw_armor_bar(const screen_bbox& box, const skeleton::snapshot& snap, bbox_pads& pads) -> void
				{
					float current_armor = snap.armor;
					if (current_armor <= 0.f)
						return;

					float fraction = current_armor / settings::esp::armor_max;

					draw_stat_bar(box, g_ctx.armor_position, fraction, g_ctx.armor_color, pads);
				}
			}
		}
	}
}
