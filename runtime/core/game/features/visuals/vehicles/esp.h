#pragma once

namespace features
{
	namespace visuals
	{
		namespace vehicles
		{
			namespace impl
			{
				inline auto render() -> void
				{
					if (!settings::vehicle_esp::enabled())
						return;

					const bool want_box      = settings::vehicle_esp::box();
					const bool want_skel     = settings::vehicle_esp::skeleton();
					const bool want_wheels   = settings::vehicle_esp::wheels();
					const bool want_name     = settings::vehicle_esp::name();
					const bool want_driver   = settings::vehicle_esp::driver();
					const bool want_lock     = settings::vehicle_esp::lock_state_enabled();
					const bool want_distance = settings::vehicle_esp::distance();
					const bool want_speed    = settings::vehicle_esp::speed();
					const bool want_health   = settings::vehicle_esp::health();
					const bool want_marker   = settings::vehicle_esp::marker();
					const bool want_plate    = settings::vehicle_esp::plate();

					const bool want_title = want_name || want_driver || want_lock;
					const bool want_info  = want_title || want_distance || want_speed || want_plate || want_health || want_marker;

					if (!want_box && !want_skel && !want_wheels && !want_info)
						return;

					const int    box_style       = settings::vehicle_esp::box_style();
					const int    health_source   = settings::vehicle_esp::health_source();
					const bool   only_unoccupied = settings::vehicle_esp::only_unoccupied();
					const float  marker_size     = settings::vehicle_esp::marker_size();
					float* const marker_clr      = settings::vehicle_esp::marker_color();
					float* const speed_clr       = settings::vehicle_esp::speed_color();
					float* const distance_clr    = settings::vehicle_esp::distance_color();
					float* const plate_clr       = settings::vehicle_esp::plate_color();
					float* const name_clr        = settings::vehicle_esp::name_color();

					players::helpers::refresh_ctx();

					const float screen_width  = overlay::utils::overlay_size.x;
					const float screen_height = overlay::utils::overlay_size.y;

					for (const auto& snap : wheels::snapshots())
					{
						if (!snap.vehicle || snap.is_local) continue;
						if (only_unoccupied && snap.has_occupant) continue;

						{
							bool on = false;
							const ImVec2 cs = game::c_view_port::world_to_screen(snap.center, on);
							if (!on || !helpers::in_view(cs, screen_width, screen_height))
								continue;
						}

						game::vec3 live_center = snap.vehicle->coordinates();
						if (live_center.x == 0.f && live_center.y == 0.f && live_center.z == 0.f)
							live_center = snap.center;

						const game::vec3 delta { live_center.x - snap.center.x, live_center.y - snap.center.y, live_center.z - snap.center.z };

						if (want_skel || want_wheels)
						{
							helpers::projected_wheels pw;
							helpers::project_wheels(snap, delta, screen_width, screen_height, pw);

							if (want_skel)   helpers::draw_skeleton(pw);
							if (want_wheels) helpers::draw_wheels(snap, delta, pw);
						}

						helpers::projected_obb obb {};
						helpers::screen_bbox   box {};
						bool boxed = false;
						if (want_box)
						{
							helpers::project_obb(snap, delta, screen_width, screen_height, obb);
							boxed = helpers::compute_bbox(obb, screen_width, screen_height, box);
							if (boxed) helpers::draw_box(box, obb, box_style);
						}

						if (!want_info)
							continue;

						bool center_on = false;
						const ImVec2 center = game::c_view_port::world_to_screen(live_center, center_on);
						if (!center_on) continue;

						float marker_radius = marker_size * helpers::font_scale_for(snap.distance);
						if (marker_radius < marker_size * 0.6f) marker_radius = marker_size * 0.6f;

						helpers::layout l {};
						l.distance = snap.distance;
						if (boxed)
						{
							l.cx     = (box.left + box.right) * 0.5f;
							l.top    = box.top - helpers::BOX_GAP;
							l.bottom = box.bottom + helpers::BOX_GAP;
						}
						else
						{
							const float r = want_marker ? marker_radius + 1.5f : 0.f;
							l.cx     = center.x;
							l.top    = center.y - r - helpers::BOX_GAP;
							l.bottom = center.y + r + helpers::BOX_GAP;
						}

						if (want_marker)
							helpers::draw_marker(center, marker_radius, marker_clr);

						if (want_health)
						{
							const float frac = (health_source == 1) ? snap.engine_health_frac : snap.health_frac;
							if (boxed)
							{
								players::helpers::bbox_pads pads {};
								helpers::draw_health_boxed(box, frac, pads);
							}
							else
							{
								helpers::draw_health_inline(l, frac);
							}
						}

						if (want_title)
						{
							char name[16] = {};
							if (want_name)
							{
								for (size_t i = 0; i < 15 && snap.name[i]; i++)
								{
									const char c = snap.name[i];
									name[i] = (c >= 'a' && c <= 'z') ? (char)(c - 0x20) : c;
								}
							}

							helpers::draw_title(l, name, want_driver && snap.has_driver, snap.driver_is_npc, snap.lock_state, want_lock, name_clr);
						}

						if (want_distance)
						{
							char buf[16];
							overlay::crt::sprintf(buf, xor_a("%.0fm"), snap.distance);
							helpers::draw_line(l, buf, distance_clr);
						}

						if (want_speed)
						{
							if (snap.speed_kmh < 1.f)
							{
								helpers::draw_line(l, std::string(xor_a("Stopped")), speed_clr);
							}
							else
							{
								char buf[16];
								overlay::crt::sprintf(buf, xor_a("%.0f km/h"), snap.speed_kmh);
								helpers::draw_line(l, buf, speed_clr);
							}
						}

						if (want_plate && snap.plate[0])
							helpers::draw_plate(l, snap.plate, plate_clr);
					}
				}
			}
		}
	}
}
