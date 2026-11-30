#pragma once

#include <core/overlay/menu/headers/config.h>

namespace settings
{
	namespace esp
	{
		inline float box_thickness      = 1.0f;

		inline auto skeleton_thickness() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Skeleton Thickness");
			return c ? c->callback : 1.5f;
		}

		inline auto enabled() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Visuals");
			return c && c->callback;
		}

		namespace impl_targets
		{
			inline auto get(size_t idx) -> bool
			{
				static multi_dropdown_t* c = nullptr; if (!c) c = cfg->fill<multi_dropdown_t>("Targets##esp");
				if (!c || idx >= c->callback.size()) return idx == 0 || idx == 3;
				return c->callback[idx];
			}
		}
		inline auto show_players() -> bool { return impl_targets::get(0); }
		inline auto show_peds()    -> bool { return impl_targets::get(1); }
		inline auto show_deads()   -> bool { return impl_targets::get(2); }
		inline auto show_friends() -> bool { return impl_targets::get(3); }

		inline auto visible_check() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Visible Check##esp");
			return c && c->callback;
		}

		inline auto target_rgb() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Target RGB");
			return c && c->callback;
		}

		inline auto render_distance() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Render Distance");
			return c ? c->callback : 250.0f;
		}

		inline auto skeleton() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Skeleton");
			return c && c->callback;
		}

		inline auto box() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Box");
			return c && c->callback;
		}

		inline auto friend_color() -> float*
		{
			static float fallback[4] = { 0.2f, 1.0f, 0.3f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Show Friends##color");
			return c ? c->color.data() : fallback;
		}

		inline auto enemy_color() -> float*
		{
			static float fallback[4] = { 1.0f, 0.85f, 0.15f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Show Enemies##color");
			return c ? c->color.data() : fallback;
		}

		inline auto font_choice() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("ESP Font");
			return c ? c->callback : 0;
		}
		inline auto font_size() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("ESP Font Size");
			return c ? c->callback : 14.f;
		}
		inline auto font_outline() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("ESP Font Outline");
			return c && c->callback;
		}
		inline auto font_outline_color() -> float*
		{
			static float fallback[4] = { 0.f, 0.f, 0.f, 0.85f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("ESP Font Outline##color");
			return c ? c->color.data() : fallback;
		}
		inline auto font_outline_thickness() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("ESP Font Outline Thickness");
			return c ? c->callback : 1.f;
		}

		inline auto health() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Health");
			return c && c->callback;
		}

		inline auto health_color() -> float*
		{
			static float fallback[4] = { 0.2f, 1.0f, 0.2f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Health Position##color");
			return c ? c->color.data() : fallback;
		}

		inline auto health_position() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Health Position##pos");
			return c ? c->callback : 1;
		}

		inline auto armor() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Armor");
			return c && c->callback;
		}

		inline auto armor_color() -> float*
		{
			static float fallback[4] = { 0.2f, 0.6f, 1.0f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Armor Position##color");
			return c ? c->color.data() : fallback;
		}

		inline auto armor_position() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Armor Position##pos");
			return c ? c->callback : 1;
		}

		inline constexpr float armor_max = 100.f;

		inline auto name() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Name");
			return c && c->callback;
		}

		inline auto name_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Name##vis");
			return c ? c->color.data() : fallback;
		}

		inline auto name_invisible_color() -> float*
		{
			static float fallback[4] = { 0.7f, 0.7f, 0.7f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Name##invis");
			return c ? c->color.data() : fallback;
		}

		inline auto name_position() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Enable Name##pos");
			return c ? c->callback : 0;
		}

		inline auto weapon() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Weapon");
			return c && c->callback;
		}

		inline auto weapon_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Weapon##vis");
			return c ? c->color.data() : fallback;
		}

		inline auto weapon_invisible_color() -> float*
		{
			static float fallback[4] = { 0.7f, 0.7f, 0.7f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Weapon##invis");
			return c ? c->color.data() : fallback;
		}

		inline auto weapon_position() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Enable Weapon##pos");
			return c ? c->callback : 0;
		}

		inline auto weapon_display() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Enable Weapon##display");
			return c ? c->callback : 0;
		}

		inline auto weapon_icon_size() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Weapon Icon Size");
			return c ? c->callback : 22.f;
		}

		inline auto weapon_hide_unarmed() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Hide Unarmed");
			return c && c->callback;
		}

		inline auto distance() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Distance");
			return c && c->callback;
		}

		inline auto distance_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Distance##vis");
			return c ? c->color.data() : fallback;
		}

		inline auto distance_invisible_color() -> float*
		{
			static float fallback[4] = { 0.7f, 0.7f, 0.7f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Distance##invis");
			return c ? c->color.data() : fallback;
		}

		inline auto distance_position() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Enable Distance##pos");
			return c ? c->callback : 0;
		}

		inline auto box_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 0.608f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Box##vis");
			return c ? c->color.data() : fallback;
		}

		inline auto box_invisible_color() -> float*
		{
			static float fallback[4] = { 0.62f, 0.63f, 0.68f, 0.608f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Box##invis");
			return c ? c->color.data() : fallback;
		}

		inline auto box_style() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Enable Box##style");
			return c ? c->callback : 0;
		}

		inline auto box_fill_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 0.30f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Box##fill");
			return c ? c->color.data() : fallback;
		}

		inline auto view_angle() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable View Angle");
			return c && c->callback;
		}

		inline auto view_angle_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 0.2f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable View Angle##color");
			return c ? c->color.data() : fallback;
		}

		inline auto skeleton_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 0.608f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Skeleton##vis");
			return c ? c->color.data() : fallback;
		}

		inline auto skeleton_invisible_color() -> float*
		{
			static float fallback[4] = { 0.62f, 0.63f, 0.68f, 0.608f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Skeleton##invis");
			return c ? c->color.data() : fallback;
		}

		inline auto head_circle() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Head Circle");
			return c && c->callback;
		}

		inline auto head_circle_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 0.85f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Head Circle##vis");
			return c ? c->color.data() : fallback;
		}

		inline auto head_circle_invisible_color() -> float*
		{
			static float fallback[4] = { 0.62f, 0.63f, 0.68f, 0.85f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Head Circle##invis");
			return c ? c->color.data() : fallback;
		}

		inline auto head_circle_size() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Head Circle Size");
			return c ? c->callback : 1.f;
		}

		inline auto head_circle_thickness() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Head Circle Thickness");
			return c ? c->callback : 1.5f;
		}

		inline auto head_circle_style() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Head Circle Style");
			return c ? c->callback : 0;
		}

		inline auto show_flags() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Show Flags");
			return c && c->callback;
		}

		inline auto show_flags_color() -> float*
		{
			static float fallback[4] = { 1.0f, 0.55f, 0.15f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Show Flags##color");
			return c ? c->color.data() : fallback;
		}

		inline auto spectators() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Spectator List");
			return c && c->callback;
		}

		inline auto keybind_list() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Keybind List");
			return c && c->callback;
		}
	}

	namespace vehicle_esp
	{
		inline float skeleton_thickness = 1.5f;
		inline float box_thickness      = 1.0f;

		inline auto enabled() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle ESP");
			return c && c->callback;
		}

		inline auto only_unoccupied() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Only Unoccupied");
			return c && c->callback;
		}

		inline auto render_distance() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Vehicle Render Distance");
			return c ? c->callback : 200.0f;
		}

		inline auto box() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Box");
			return c && c->callback;
		}

		inline auto box_color() -> float*
		{
			static float fallback[4] = { 0.0f, 1.0f, 1.0f, 0.608f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Vehicle Box##color");
			return c ? c->color.data() : fallback;
		}

		inline auto box_style() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Vehicle Box Style");
			return c ? c->callback : 1;
		}

		inline auto skeleton() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Skeleton");
			return c && c->callback;
		}

		inline auto skeleton_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 0.0f, 0.608f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Vehicle Skeleton##color");
			return c ? c->color.data() : fallback;
		}

		inline auto wheels() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Wheels");
			return c && c->callback;
		}

		inline auto wheels_radius() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Vehicle Wheels Radius");
			return c ? c->callback : 3.0f;
		}

		inline auto marker() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Marker");
			return c && c->callback;
		}

		inline auto marker_color() -> float*
		{
			static float fallback[4] = { 0.50f, 0.44f, 0.97f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Vehicle Marker##color");
			return c ? c->color.data() : fallback;
		}

		inline auto marker_size() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Vehicle Marker Size");
			return c ? c->callback : 3.0f;
		}

		inline auto plate() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Plate");
			return c && c->callback;
		}

		inline auto plate_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 0.6f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Vehicle Plate##color");
			return c ? c->color.data() : fallback;
		}

		inline auto name() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Name");
			return c && c->callback;
		}

		inline auto name_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Vehicle Name##color");
			return c ? c->color.data() : fallback;
		}

		inline auto lock_state_enabled() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Lock State");
			return c && c->callback;
		}

		inline auto driver() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Driver");
			return c && c->callback;
		}

		inline auto distance() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Distance");
			return c && c->callback;
		}

		inline auto distance_color() -> float*
		{
			static float fallback[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Vehicle Distance##color");
			return c ? c->color.data() : fallback;
		}

		inline auto speed() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Speed");
			return c && c->callback;
		}

		inline auto speed_color() -> float*
		{
			static float fallback[4] = { 0.6f, 1.0f, 0.6f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Vehicle Speed##color");
			return c ? c->color.data() : fallback;
		}

		inline auto health() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Enable Vehicle Health");
			return c && c->callback;
		}

		inline auto health_color() -> float*
		{
			static float fallback[4] = { 0.2f, 1.0f, 0.2f, 1.0f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Enable Vehicle Health##color");
			return c ? c->color.data() : fallback;
		}

		inline auto health_source() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Enable Vehicle Health##pos");
			return c ? c->callback : 0;
		}
	}

	namespace silent
	{
		inline auto checkbox_on() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Silent Aim");
			return c && c->callback;
		}

		inline auto enabled() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Silent Aim");
			if (!c) return false;

			if (!c->callback) return false;

			if (c->keybind && c->key_data.key != 0 && c->key_data.mode == 1)
				return c->is_active;

			return true;
		}

		inline auto key_active() -> bool
		{
			return true;
		}

		inline auto fov_x() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("FOV X");
			return c ? c->callback : 60.f;
		}

		inline auto fov_y() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("FOV Y");
			return c ? c->callback : 60.f;
		}

		inline auto max_distance() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Max Distance");
			return c ? c->callback : 300.f;
		}

		inline auto hitbox() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Hitbox");
			return c ? c->callback : 0;
		}

		namespace impl_targets
		{
			inline auto get(size_t idx) -> bool
			{
				static multi_dropdown_t* c = nullptr; if (!c) c = cfg->fill<multi_dropdown_t>("Targets##silent");
				if (!c || idx >= c->callback.size()) return false;
				return c->callback[idx];
			}
		}
		inline auto target_npcs()    -> bool { return impl_targets::get(0); }
		inline auto target_dead()    -> bool { return impl_targets::get(1); }
		inline auto target_friend()  -> bool { return impl_targets::get(2); }
		inline auto target_admins()  -> bool { return impl_targets::get(3); }
		inline auto visible_check()  -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Visible Check##silent");
			return c && c->callback;
		}

		inline auto prediction() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Prediction");
			return c && c->callback;
		}

		inline auto instant_hit() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Instant Hit##silent");
			return c && c->callback;
		}

		inline auto closest_bones() -> const std::vector<bool>&
		{
			static const std::vector<bool> fallback(18, true);
			static multi_dropdown_t* c = nullptr; if (!c) c = cfg->fill<multi_dropdown_t>("Closest Bones");
			return c ? c->callback : fallback;
		}

		inline auto respect_range() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Respect Weapon Range");
			return c && c->callback;
		}

		inline auto target_lock() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Target Lock");
			return c && c->callback;
		}

inline auto target_wheels() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Target Wheels");
			return c && c->callback;
		}

		inline auto target_wheels_mode() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Target Wheels##mode");
			return c ? c->callback : 1;
		}

		inline auto show_fov() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Show FOV");
			return c && c->callback;
		}

		inline auto fov_color() -> float*
		{
			static float fallback[4] = { 0.50f, 0.44f, 0.97f, 0.65f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Show FOV##color");
			return c ? c->color.data() : fallback;
		}

		inline auto miss_chance() -> int
		{
			static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Miss Chance");
			return c ? c->callback : 0;
		}

		inline auto magic_bullet() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Magic Bullet");
			return c && c->callback;
		}

		inline auto aim_line() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Aim Line");
			return c && c->callback;
		}

		inline auto aim_line_color() -> float*
		{
			static float fallback[4] = { 0.40f, 0.85f, 1.0f, 0.95f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Aim Line##color");
			return c ? c->color.data() : fallback;
		}
	}

	namespace trigger
	{
		inline auto enabled() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Triggerbot");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0 && c->key_data.mode == 1)
				return c->is_active;
			return true;
		}
		inline auto max_distance()  -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Max Distance##trig");   return c ? c->callback : 150.f; }
		inline auto delay()                -> int  { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Delay##trig");          return c ? c->callback : 35;  }
		inline auto random_delay_enabled() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Random Delay##trig");   return c && c->callback;      }
		inline auto delay_min()            -> int  { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Delay Min##trig");      return c ? c->callback : 20;  }
		inline auto delay_max()            -> int  { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Delay Max##trig");      return c ? c->callback : 120; }
		inline auto fire_mode()            -> int  { static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Fire Mode##trig");          return c ? c->callback : 0;   }
		inline auto shot_interval()        -> int  { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Shot Interval##trig");  return c ? c->callback : 120; }
		namespace impl_targets
		{
			inline auto get(size_t idx) -> bool
			{
				static multi_dropdown_t* c = nullptr; if (!c) c = cfg->fill<multi_dropdown_t>("Targets##trig");
				if (!c || idx >= c->callback.size()) return false;
				return c->callback[idx];
			}
		}
		inline auto visible_check() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Visible Check##trig");
			return c && c->callback;
		}
		inline auto respect_range() -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Respect Range##trig");  return c && c->callback;        }
		inline auto target_npcs()   -> bool  { return impl_targets::get(0); }
		inline auto target_dead()   -> bool  { return impl_targets::get(1); }
		inline auto target_friend() -> bool  { return impl_targets::get(2); }
		inline auto target_admins() -> bool  { return impl_targets::get(3); }
		inline auto skip_in_vehicle() -> bool{ static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Skip In Vehicle##trig"); return c && c->callback;       }
		inline auto head_only()     -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Head Only##trig");      return c && c->callback;        }
		inline auto max_target_speed() -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Max Target Speed##trig"); return c ? c->callback : 0.f; }
		inline auto shot_count()    -> int   { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Shot Count##trig");     return c ? c->callback : 0;     }
	}

	namespace aimbot
	{
		inline auto checkbox_on() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Aimbot");
			return c && c->callback;
		}
		inline auto enabled() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Aimbot");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0 && c->key_data.mode == 1)
				return c->is_active;
			return true;
		}
		inline auto fov_x()         -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("FOV X##ab");              return c ? c->callback : 40.f; }
		inline auto fov_y()         -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("FOV Y##ab");              return c ? c->callback : 40.f; }
		inline auto max_distance()  -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Max Distance##ab");       return c ? c->callback : 200.f; }
		inline auto hitbox()        -> int   { static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Hitbox##ab");                 return c ? c->callback : 0; }
		inline auto closest_bones() -> const std::vector<bool>&
		{
			static const std::vector<bool> fallback(18, true);
			static multi_dropdown_t* c = nullptr; if (!c) c = cfg->fill<multi_dropdown_t>("Closest Bones##ab");
			return c ? c->callback : fallback;
		}
		inline auto target_selection() -> int  { static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Target Selection##ab");      return c ? c->callback : 0; }
		namespace impl_targets
		{
			inline auto get(size_t idx) -> bool
			{
				static multi_dropdown_t* c = nullptr; if (!c) c = cfg->fill<multi_dropdown_t>("Targets##ab");
				if (!c || idx >= c->callback.size()) return false;
				return c->callback[idx];
			}
		}
		inline auto visible_check()    -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Visible Check##ab");
			return c && c->callback;
		}
		inline auto respect_range()    -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Respect Weapon Range##ab");  return c && c->callback; }
		inline auto target_npcs()      -> bool { return impl_targets::get(0); }
		inline auto target_dead()      -> bool { return impl_targets::get(1); }
		inline auto target_friend()    -> bool { return impl_targets::get(2); }
		inline auto target_admins()    -> bool { return impl_targets::get(3); }
		inline auto sticky()           -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Sticky Aim##ab");           return c && c->callback; }
		inline auto show_fov()         -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Show FOV##ab");              return c && c->callback; }
		inline auto fov_color() -> float*
		{
			static float fb[4] = { 1.0f, 1.0f, 1.0f, 0.6f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Show FOV##ab_color");
			return c ? c->color.data() : fb;
		}
		inline auto show_line() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Show Line##ab"); return c && c->callback; }
		inline auto line_color() -> float*
		{
			static float fb[4] = { 0.55f, 0.95f, 0.80f, 0.95f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Show Line##ab_color");
			return c ? c->color.data() : fb;
		}
		inline auto smooth()       -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Smooth##ab");           return c && c->callback; }
		inline auto first_person_support() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("First Person Support##ab"); return c ? c->callback : true; }
		inline auto aim_style()    -> int  { static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Aim Style##ab");        return c ? c->callback : 1; }
		inline auto smooth_h()     -> int  { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Smooth Horizontal##ab"); return c ? c->callback : 0; }
		inline auto smooth_v()     -> int  { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Smooth Vertical##ab");   return c ? c->callback : 0; }
		inline auto smooth_factor() -> int { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Aim Speed##ab");         return c ? c->callback : 100; }
		inline auto roll_aim_boost() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Roll Aim Boost##ab");   return c && c->callback; }
		inline auto roll_aim_boost_mult() -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Roll Boost Multiplier##ab"); return c ? c->callback : 2.f; }
		inline auto magic_bullet()   -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Magic Bullet");           return c && c->callback; }
	}

	namespace friend_helper
	{
		inline auto radius()          -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Friend Proximity Radius##fh"); return c ? c->callback : 15.f; }
		inline auto show_circle()     -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Friend Show 3D Circle##fh");   return c && c->callback; }
		inline auto show_targets()    -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Friend Show Targets##fh");     return c && c->callback; }
		inline auto circle_color()    -> float*
		{
			static float fb[4] = { 0.30f, 0.75f, 0.95f, 0.60f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Friend 3D Circle##fh_color");
			return c ? c->color.data() : fb;
		}
	}

	namespace radar
	{
		inline auto enabled()    -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Radar##radar");            return c && c->callback; }
		inline auto size()       -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Radar Size##radar");  return c ? c->callback : 190.f; }
		inline auto range()      -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Radar Range##radar"); return c && c->callback > 1.f ? c->callback : 150.f; }
		inline auto show_peds()  -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Radar Show Peds##radar");  return c && c->callback; }
		inline auto show_names() -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Radar Show Names##radar"); return c && c->callback; }
		inline auto rotate()     -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Radar Rotate##radar");     return !c || c->callback; }
	}

	namespace misc
	{
		inline auto stream_proof() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Stream Proof");
			return c && c->callback;
		}
		inline auto cursor_in_capture() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Show Cursor In Captures");
			return c && c->callback;
		}
		inline auto projector_enabled() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Projector");
			return c && c->callback;
		}
		inline auto projector_monitor() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("Projector Monitor");
			return c ? c->callback : 0;
		}
		inline auto projector_cursor() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Projector Cursor");
			return c && c->callback;
		}
		inline auto overlay_on_projector() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Overlay On Projector");
			return c && c->callback;
		}
		inline auto vsync() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("VSync");
			return c && c->callback;
		}
		inline auto max_fps() -> int
		{
			static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Max FPS");
			return c ? c->callback : 240;
		}

		inline auto menu_key_imgui() -> int
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Menu Key");
			return c ? c->key_data.key : 0;
		}

		inline auto menu_key_vk() -> int
		{
			int k = menu_key_imgui();
			if (k == 0) return 0x04;
			if (k >= ImGuiKey_A    && k <= ImGuiKey_Z)    return 'A' + (k - ImGuiKey_A);
			if (k >= ImGuiKey_0    && k <= ImGuiKey_9)    return '0' + (k - ImGuiKey_0);
			if (k >= ImGuiKey_F1   && k <= ImGuiKey_F12)  return 0x70 + (k - ImGuiKey_F1);
			if (k >= ImGuiKey_F13  && k <= ImGuiKey_F24)  return 0x7C + (k - ImGuiKey_F13);
			if (k >= ImGuiKey_Keypad0 && k <= ImGuiKey_Keypad9) return 0x60 + (k - ImGuiKey_Keypad0);
			switch (k)
			{
			case ImGuiKey_MouseLeft:    return 0x01;
			case ImGuiKey_MouseRight:   return 0x02;
			case ImGuiKey_MouseMiddle:  return 0x04;
			case ImGuiKey_MouseX1:      return 0x05;
			case ImGuiKey_MouseX2:      return 0x06;
			case ImGuiKey_Insert:       return 0x2D;
			case ImGuiKey_Delete:       return 0x2E;
			case ImGuiKey_Home:         return 0x24;
			case ImGuiKey_End:          return 0x23;
			case ImGuiKey_PageUp:       return 0x21;
			case ImGuiKey_PageDown:     return 0x22;
			case ImGuiKey_Tab:          return 0x09;
			case ImGuiKey_Space:        return 0x20;
			case ImGuiKey_Enter:        return 0x0D;
			case ImGuiKey_Backspace:    return 0x08;
			case ImGuiKey_LeftShift:    return 0xA0;
			case ImGuiKey_RightShift:   return 0xA1;
			case ImGuiKey_LeftCtrl:     return 0xA2;
			case ImGuiKey_RightCtrl:    return 0xA3;
			case ImGuiKey_LeftAlt:      return 0xA4;
			case ImGuiKey_RightAlt:     return 0xA5;
			case ImGuiKey_LeftArrow:    return 0x25;
			case ImGuiKey_RightArrow:   return 0x27;
			case ImGuiKey_UpArrow:      return 0x26;
			case ImGuiKey_DownArrow:    return 0x28;
			case ImGuiKey_CapsLock:     return 0x14;
			case ImGuiKey_PrintScreen:  return 0x2C;
			case ImGuiKey_GraveAccent:  return 0xC0;
			default: return 0x04;
			}
		}

		inline auto panic_key_imgui() -> int
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Panic Key");
			return c ? c->key_data.key : 0;
		}
	}

	namespace exploits
	{
		inline auto god_mode()       -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("God Mode##xp");       return c && c->callback; }

		inline std::atomic<bool> noclip_force_invisible { false };
		inline std::atomic<bool> noclip_force_desync    { false };

		inline auto invisible() -> bool
		{
			if (noclip_force_invisible.load(std::memory_order_relaxed)) return true;
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Invisible##xp");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0 && c->key_data.mode == 1)
				return c->is_active;
			return true;
		}
		inline auto desync() -> bool
		{
			if (noclip_force_desync.load(std::memory_order_relaxed)) return true;
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Desync##xp");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0 && c->key_data.mode == 1)
				return c->is_active;
			return true;
		}
		inline auto noclip_armed() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("NoClip##xp"); return c && c->callback; }
		inline auto noclip_active() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("NoClip##xp");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0) return c->is_active;
			return true;
		}
		inline auto noclip_speed()   -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("NoClip Speed##xp");   return c ? c->callback : 100.f; }
		inline auto noclip_mode()    -> int   { static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("NoClip Modifier##xp"); return c ? c->callback : 0; }
		inline auto no_collision() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("No Collision##xp");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0 && c->key_data.mode == 1)
				return c->is_active;
			return true;
		}
		inline auto infinite_combat_roll() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Infinite Combat Roll##xp"); return c && c->callback; }
		inline auto no_ragdoll() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("No Ragdoll##xp"); return c && c->callback; }
		inline auto infinite_stamina() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Infinite Stamina##xp"); return c && c->callback; }
		inline auto double_shot() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Double Shot##xp"); return c && c->callback; }
		inline auto double_damage() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Double Damage##xp"); return c && c->callback; }
		inline auto anti_hs() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Anti HS##xp"); return c && c->callback; }
		inline auto ghost() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Bubble##xp"); return c && c->callback; }
		inline auto anti_hs_clear_others() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Clear Others##antihs_xp"); return c && c->callback; }
		inline auto ghost_clear_others() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Clear Others##bubble_xp"); return c && c->callback; }
		inline auto friend_protect() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Friend Protect##xp"); return c && c->callback; }
		inline auto fast_run() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Fast Run##xp"); return c && c->callback; }
		inline auto fast_run_speed() -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Fast Run Speed##xp"); return c ? c->callback : 1.35f; }

		inline auto solo_session() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Solo Session##xp");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0 && c->key_data.mode == 1)
				return c->is_active;
			return true;
		}

		inline auto auto_tp_waypoint() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Auto TP to Waypoint##xp"); return c && c->callback; }

		inline auto anti_speedboost() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Anti Speedboost##xp");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0) return c->is_active;
			return true;
		}

		inline auto anti_speedboost_armed() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Anti Speedboost##xp");
			return c && c->callback;
		}

		inline auto anti_peek() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Anti Peek##xp");
			if (!c || !c->callback) return false;
			if (c->keybind && c->key_data.key != 0) return c->is_active;
			return true;
		}

		inline auto anti_peek_armed() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Anti Peek##xp");
			return c && c->callback;
		}

		inline auto anti_peek_range() -> float
		{
			static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Range##anti_peek");
			return c ? c->callback : 100.f;
		}

		inline auto anti_peek_mode() -> int
		{
			static dropdown_t* c = nullptr; if (!c) c = cfg->fill<dropdown_t>("##anti_peek_mode");
			return c ? c->callback : 0;
		}

		inline auto no_recoil()      -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("No Recoil##xp");      return c && c->callback; }
		inline auto no_spread()      -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("No Spread##xp");      return c && c->callback; }
		inline auto infinite_range() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Infinite Range##xp"); return c && c->callback; }
		inline auto rapid_fire()     -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Rapid Fire##xp");     return c && c->callback; }
		inline auto infinite_ammo()  -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Infinite Ammo##xp");  return c && c->callback; }
		inline auto unlock_actions()    -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Unlock Actions##xp");    return c && c->callback; }
		inline auto no_reload()         -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("No Reload##xp");         return c && c->callback; }
		inline auto edit_weapon_size()  -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Edit Weapon Size##xp");  return c && c->callback; }
		inline auto weapon_size()       -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Weapon Size##xp");   return c ? c->callback : 1.0f; }
		inline auto ammo_amount()       -> int   { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Ammo Amount##xp");     return c ? c->callback : 150; }


		inline auto fake_lag() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Fake Lag##xp");
			if (!c) return false;
			if (c->callback) return true;
			if (c->keybind && c->key_data.key != 0 && c->key_data.mode != 0)
				return c->is_active;
			return false;
		}
		inline auto fake_lag_armed() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Fake Lag##xp");
			if (!c) return false;
			return c->callback || (c->keybind && c->key_data.key != 0 && c->key_data.mode != 0);
		}
		inline auto fake_lag_ms() -> int  { static slider_int_t* c = nullptr; if (!c) c = cfg->fill<slider_int_t>("Fake Lag Ms##xp"); return c ? c->callback : 100; }

		inline auto vehicle_god_mode()  -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Vehicle God Mode##xp");  return c && c->callback; }

		inline auto horn_boost_armed() -> bool { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Horn Boost##xp"); return c && c->callback; }
		inline auto horn_boost_active() -> bool
		{
			static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Horn Boost##xp");
			if (!c || !c->callback) return false;
			if (!c->keybind || c->key_data.key == 0) return false;
			return c->is_active;
		}
		inline auto horn_boost_speed() -> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Horn Boost Speed##xp"); return c ? c->callback : 150.f; }

		inline auto seat_belt()         -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Seat Belt##xp");         return c && c->callback; }
		inline auto tyres_no_burst()    -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Tyres Don't Burst##xp"); return c && c->callback; }
		inline auto anti_eject()        -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Don't Fall Off##xp");    return c && c->callback; }
		inline auto super_handling()    -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Super Handling##xp");    return c && c->callback; }
		inline auto unlock_all_nearby() -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Unlock All Nearby##xp"); return c && c->callback; }
		inline auto lock_all_nearby()   -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Lock All Nearby##xp");   return c && c->callback; }

		inline auto vehicle_custom_color() -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Vehicle Custom Color##xp"); return c && c->callback; }
		inline auto vehicle_rainbow()      -> bool  { static checkbox_t* c = nullptr; if (!c) c = cfg->fill<checkbox_t>("Vehicle Rainbow##xp");      return c && c->callback; }
		inline auto vehicle_rainbow_speed()-> float { static slider_float_t* c = nullptr; if (!c) c = cfg->fill<slider_float_t>("Rainbow Speed##xp");    return c ? c->callback : 1.5f; }
		inline auto vehicle_primary_rgb() -> float*
		{
			static float fallback[4] = { 0.50f, 0.44f, 0.97f, 1.f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Primary Color##xp");
			return c ? c->color.data() : fallback;
		}
		inline auto vehicle_secondary_rgb() -> float*
		{
			static float fallback[4] = { 0.10f, 0.10f, 0.12f, 1.f };
			static color_edit_t* c = nullptr; if (!c) c = cfg->fill<color_edit_t>("Secondary Color##xp");
			return c ? c->color.data() : fallback;
		}

	}

	namespace visibility
	{
		inline auto need_occlusion() -> bool
		{
			return esp::visible_check()
				|| silent::visible_check()
				|| aimbot::visible_check()
				|| trigger::visible_check();
		}
	}
}
