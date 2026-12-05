#pragma once

namespace game
{
	namespace offsets
	{
		uint64_t world;
		uint64_t replay_interface;
		uint64_t viewport;
		uint64_t camera;
		uint64_t occluded_queries_array;

		uint32_t health;
		uint32_t max_health;
		uint32_t health_threshold;
		uint32_t armor;

		namespace veh
		{
			uint32_t engine_health = 0x910;
			uint32_t wheels_array  = 0xC20;
			uint32_t wheels_count  = 0xC28;
			uint32_t seats_count   = 0xC90;
			uint32_t seats_driver  = 0xC91;
			uint32_t seats_array   = 0xC98;
			uint32_t lock_state    = 0x13C0;
			uint32_t damage_off    = 0x420;
			uint32_t engine_state  = 0x972;
		}

		namespace mi
		{
			uint32_t archetype_byte = 0x9D;
			uint32_t game_name      = 0x298;
			uint32_t make_name      = 0x2A4;
			uint32_t health_max     = 0x494;
		}

		namespace ped
		{
			uint32_t state             = 0x1098;
			uint32_t inventory         = 0x10B0;
			uint32_t inventory_weapons = 0x18;
			uint32_t aim_target        = 0x400;
			uint32_t aim_ragdoll       = 0x410;
		}

		namespace tint
		{
			uint32_t weapon_tint       = 0x1EA;
			uint32_t weapon_drawable   = 0x58;
			uint32_t weapon_components = 0xC8;
			uint32_t component_count   = 0x128;
			uint32_t entity_flags      = 0xCC;
			uint32_t draw_handler      = 0x48;
			uint32_t weapon_info       = 0x40;
			uint32_t specs             = 0x918;
			uint32_t specs_count       = 0x10;
		}

		namespace wheel
		{
			uint32_t hierarchy_id = 0x108;
			uint32_t tire_health  = 0x1EC;
		}

		namespace ped_mi
		{
			uint32_t personality_idx = 0x14A;
		}

		namespace personality
		{
			uint64_t table_ptr_addr = 0;
			uint32_t entry_size     = 0xB8;
			uint32_t is_male        = 0x7C;
		}

		namespace is_vis
		{
			uint32_t extension_list_off = 0x10;
			uint64_t auto_id_addr       = 0;
			uint64_t get_ext_id_func    = 0;

			uint32_t netobj_ptr          = 0xD0;
			uint32_t netobj_override     = 0xD3;
			uint32_t netobj_visible_byte = 0xD6;
			uint32_t netobj_visible_shr  = 0x2;
			uint32_t netobj_remote_byte  = 0xD1;

			uint32_t ped_flags_off       = 0xC0;
			uint32_t frame_visible_off   = 0xDE;
			uint64_t frame_count_addr    = 0;
			uint64_t query_branch        = 0;
			uint8_t  query_branch_len    = 0;
			uint64_t pixel_count_fn      = 0;
			uint64_t is_visible_fn       = 0;
		}

		namespace ik
		{
			uint64_t arms_call = 0;
			uint64_t legs_call = 0;
		}

		namespace silent
		{
			uint64_t compute_bullet_bending = 0;
			uint64_t bullet_step            = 0;
			uint32_t weapon_clip            = 0x130;
		}

		namespace motion
		{
			uint32_t ped_reset_flags    = 0x14A0;
			uint32_t ped_lod_flags      = 0x1128;
			uint32_t ped_desired_vel    = 0x300;
			uint32_t ped_ground_vel     = 0x4D0;

			uint32_t veh_flags          = 0x978;
			uint32_t veh_owned_by       = 0xCB;
			uint32_t veh_parent_trailer = 0x12F8;
			uint32_t veh_lod_flags      = 0xC08;
			uint32_t veh_superdummy_vel = 0xBA0;
			uint32_t veh_playback_vel   = 0xBB0;
		}

		namespace godmode
		{
			constexpr uint32_t flags_off = 0x188;
			uint64_t node_sites[2] = {};
		}

		namespace aim_state
		{
			uint32_t tci_off = 0;
		}

		namespace funcs
		{
			uint64_t tci_set_aim_target = 0;
			uint64_t tci_clear          = 0;
			uint64_t give_weapon_component       = 0;
			uint64_t script_guid_pool            = 0;
			uint64_t clone_ped_to_target         = 0;
			uint64_t copy_variation              = 0;
			uint64_t attach_ped_to_physical      = 0;
			uint64_t ped_factory_instance_addr   = 0;
			uint64_t cam_holder                  = 0;
			uint64_t cam_target                  = 0;
			uint64_t pull_vehicle_finalize       = 0;
			uint64_t game_time_addr              = 0;
			uint64_t break_off_wheel             = 0;
			uint64_t set_forward_speed           = 0;
			uint64_t cam_director_addr           = 0;

			uint64_t vehicle_colors_array      = 0;
			uint64_t disable_control_action    = 0;
			uint64_t player_aiming_at          = 0;


			uint64_t invisible_call = 0;
			uint64_t can_combat_roll = 0;
			uint32_t ped_intelligence = 0x10A0;
			uint32_t ped_primary_task = 0xB08;
			uint64_t serialise_packed = 0;
			uint64_t get_ped_config_flag_setb = 0;
			uint64_t no_recoil_bypass = 0;
			uint64_t weapon_damage_process = 0;
			uint64_t ped_blender_prephysics = 0;
			uint64_t anti_hs_pend  = 0;
			uint64_t anti_hs_hs1   = 0;
			uint64_t anti_hs_hs2   = 0;
			uint64_t anti_hs_kill  = 0;
			uint64_t sector_call     = 0;
			uint64_t sector_pos_call = 0;
			uint64_t sector_coords   = 0;


			uint64_t solo_session_addr = 0;

			uint64_t blip_list_addr = 0;
			uint64_t flush_immediately = 0;

			uint64_t set_ped_weapon_tint_index = 0;

			uint64_t task_play_anim          = 0;
			uint64_t request_anim_dict       = 0;
			uint64_t has_anim_dict_loaded    = 0;

			uint64_t rage_at_hash_compute    = 0;
			uint64_t find_anim_dict_slot     = 0;
			uint64_t streaming_request_build = 0;
		}

		namespace cam
		{
			uint32_t follow_ped_off  = 0x3C0;
			uint32_t view_angles_off = 0x40;
			uint32_t cam_pos_off     = 0x3F0;
		}

	}
}
