#pragma once

namespace features
{
	namespace visuals
	{
		namespace players
		{
			namespace impl
			{
				auto render() -> void
				{
					if (!settings::esp::enabled())
						return;

					helpers::refresh_ctx();

					const bool   want_skeleton          = settings::esp::skeleton();
					const bool   want_box               = settings::esp::box();
					const bool   want_health            = settings::esp::health();
					const bool   want_armor             = settings::esp::armor();
					const bool   want_name              = settings::esp::name();
					const bool   want_weapon            = settings::esp::weapon();
					const bool   want_distance          = settings::esp::distance();
					const bool   want_view_angle        = settings::esp::view_angle();
					const bool   want_head_circle       = settings::esp::head_circle();
					const bool   want_show_flags        = settings::esp::show_flags();
					const bool   want_visible_check     = settings::esp::visible_check();
					float* const show_flags_color      = want_show_flags ? settings::esp::show_flags_color() : nullptr;
					const bool   weapon_hide_unarmed   = want_weapon && settings::esp::weapon_hide_unarmed();
					static const std::string unarmed_name = xor_a("UNARMED");

					if (!want_skeleton && !want_box && !want_health && !want_armor && !want_name && !want_weapon && !want_distance && !want_view_angle && !want_head_circle)
						return;

					const auto& snapshots = skeleton::snapshots();

					const float screen_width  = overlay::utils::overlay_size.x;
					const float screen_height = overlay::utils::overlay_size.y;

					const bool show_players = settings::esp::show_players();
					const bool show_peds    = settings::esp::show_peds();
					const bool show_deads   = settings::esp::show_deads();

					game::vec3 local_coords { 0, 0, 0 };
					bool       have_local = false;
					if (auto* local = game::entities::local_player())
					{
						local_coords = local->coordinates();
						have_local   = true;
					}

					const bool   want_friend_color = settings::esp::show_friends();
					float* const friend_color      = settings::esp::friend_color();
					float* const enemy_color       = settings::esp::enemy_color();

					const bool want_target_rgb = settings::esp::target_rgb();
					const uint64_t aim_target    = features::legit::aim_mover::shared_target_ped.load(std::memory_order_relaxed);
					const uint64_t silent_target = features::legit::silent_aim_data::snapshot().locked_ped;
					float target_rgb_color[4] = { 1.f, 1.f, 1.f, 0.7f };
					if (want_target_rgb)
					{
						float t = (float)ImGui::GetTime() * 4.0f;
						float h = t - floorf(t);
						ImGui::ColorConvertHSVtoRGB(h, 0.25f, 1.0f, target_rgb_color[0], target_rgb_color[1], target_rgb_color[2]);
						target_rgb_color[3] = 0.7f;
					}

					for (const auto& snap : snapshots)
					{
						if (!snap.ped)
							continue;

						const bool have_cache = snap.cache_valid;
						const bool is_npc     = have_cache ? snap.is_npc  : snap.ped->is_npc_by_type();

						if (is_npc && !show_peds)
							continue;
						if (!is_npc && !show_players)
							continue;

						const bool is_dead = have_cache ? snap.is_dead : snap.ped->is_dead();
						if (!show_deads && is_dead)
							continue;

						std::string player_name_live;
						int         netid_live = 0;
						if (!is_npc && !have_cache)
						{
							player_name_live = game::names::get_player_name(snap.ped);
							netid_live       = game::names::netid_from_ped(snap.ped);
						}
						const std::string& pn_ref = have_cache ? snap.player_name : player_name_live;
						const int          nid    = have_cache ? snap.netid       : netid_live;

						bool is_friend = false;
						bool is_enemy  = false;
						if (!is_npc && !pn_ref.empty())
						{
							is_enemy = enemies_data::is_enemy(pn_ref, nid);
							if (!is_enemy && want_friend_color)
								is_friend = friends_data::is_friend(pn_ref, nid);
						}
						float* col_override = is_enemy ? enemy_color : (is_friend ? friend_color : nullptr);

						const uint64_t cur_ped = (uint64_t)snap.ped;
						const bool is_target = want_target_rgb && cur_ped != 0
						                    && (cur_ped == aim_target || cur_ped == silent_target);
						if (is_target) col_override = target_rgb_color;


						if (!snap.bones_valid)
							continue;

						game::vec3 bones_world[skeleton::BONE_COUNT];
						skeleton::impl::interpolate_bones(snap, bones_world);

						if (!helpers::has_valid_torso(bones_world))
							continue;

						helpers::projected_skeleton proj;
						helpers::project_skeleton(bones_world, screen_width, screen_height, proj);

						static skeleton::snapshot draw_snap_live;
						if (!have_cache)
						{
							draw_snap_live = snap;
							draw_snap_live.is_npc           = is_npc;
							draw_snap_live.is_dead          = is_dead;
							draw_snap_live.health           = snap.ped->health();
							draw_snap_live.max_health       = snap.ped->max_health();
							draw_snap_live.health_threshold = snap.ped->health_threshold();
							draw_snap_live.armor            = snap.ped->armor();
							draw_snap_live.forward_dir      = snap.ped->forward();
							draw_snap_live.has_anti_hs      = snap.ped->has_anti_hs();
							draw_snap_live.has_ghost        = snap.ped->has_ghost();
							draw_snap_live.weapon_hash      = 0;
							if (auto* mgr = snap.ped->weapon_manager())
								if (auto* w = mgr->active_weapon())
									if (auto* wi = w->weapon_info())
										draw_snap_live.weapon_hash = wi->weapon_hash();
							draw_snap_live.weapon_name = snap.ped->weapon_name();
							draw_snap_live.player_name = pn_ref;
							draw_snap_live.netid       = nid;
						}
						const skeleton::snapshot& draw_snap = have_cache ? snap : draw_snap_live;

						const bool ped_visible = want_visible_check ? snap.visible : true;
						if (want_skeleton)
							helpers::draw_skeleton(proj, ped_visible, false, col_override);

						if (want_head_circle)
							helpers::draw_head_circle(proj, ped_visible, false, col_override);

						if (want_view_angle)
							helpers::draw_view_angle(draw_snap, bones_world);

						if (!want_box && !want_health && !want_armor && !want_weapon && !want_distance && !want_name)
							continue;

						helpers::screen_bbox box;
						if (!helpers::compute_bbox(proj, box))
							continue;

						float bbox_width  = box.width();
						float bbox_height = box.height();

						if (bbox_width  > screen_width || bbox_height > screen_height)
							continue;

						helpers::pad_bbox(box);

						if (want_box)
							helpers::draw_box(box, ped_visible, false, col_override);

						helpers::bbox_pads pads;

						float distance = 0.f;
						if (have_local)
						{
							const auto& pelvis = bones_world[skeleton::BONE_PELVIS];
							float dx = pelvis.x - local_coords.x;
							float dy = pelvis.y - local_coords.y;
							float dz = pelvis.z - local_coords.z;
							distance = sqrtf(dx * dx + dy * dy + dz * dz);
						}

						if (want_health)
							helpers::draw_health_bar(box, draw_snap, pads);

						if (want_armor)
							helpers::draw_armor_bar(box, draw_snap, pads);

						if (want_name)
						{
							std::string ped_name = draw_snap.player_name;
							if (ped_name.empty())
								ped_name = game::names::get_player_name(snap.ped);

							std::string flag_tag = want_show_flags ? helpers::build_flag_tag(draw_snap) : std::string();
							float* flag_clr = flag_tag.empty() ? nullptr : show_flags_color;
							helpers::draw_name(box, ped_name, ped_visible, distance, pads, false, col_override, flag_tag, flag_clr);
						}

						if (want_weapon)
						{
							const std::string& weapon = draw_snap.weapon_name;
							const uint32_t wh = draw_snap.weapon_hash;
							const bool is_unarmed = (wh == 0xA2719263) || wh == 0 || weapon.empty();
							if (!(weapon_hide_unarmed && is_unarmed))
								helpers::draw_weapon(box, weapon, wh, ped_visible, distance, pads, col_override);
						}

						if (want_distance)
							helpers::draw_distance(box, distance, ped_visible, pads, col_override);
					}
				}
			}
		}
	}
}
