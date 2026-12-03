#pragma once

namespace reinject
{
	// Hidden CEF/NUI helper windows are smaller than the game surface. A
	// candidate must be visible and larger than 320x240; when a target PID is
	// known, ownership wins over the class name so a loading FiveM build whose
	// window class changed slightly still attaches.
	inline auto is_game_window_class(HWND h) -> bool
	{
		char cls[64] = {};
		if (!GetClassNameA(h, cls, sizeof(cls))) return false;
		return strcmp(cls, GAME_WINDOW_CLASS) == 0;
	}

	inline auto is_candidate_game_window(HWND h, DWORD owner_pid, bool require_class) -> bool
	{
		if (!h || !IsWindow(h) || !IsWindowVisible(h)) return false;

		RECT rc{};
		if (!GetClientRect(h, &rc)) return false;
		int width  = rc.right - rc.left;
		int height = rc.bottom - rc.top;

		// During loading the client rect can lag the window rect. Fall back
		// to the outer size before rejecting the window as a CEF helper.
		if (width <= 320 || height <= 240)
		{
			RECT wr{};
			if (GetWindowRect(h, &wr))
			{
				width  = wr.right - wr.left;
				height = wr.bottom - wr.top;
			}
		}
		if (width <= 320 || height <= 240) return false;

		if (owner_pid)
		{
			DWORD window_pid = 0;
			GetWindowThreadProcessId(h, &window_pid);
			if (window_pid != owner_pid) return false;
			return require_class ? is_game_window_class(h) : true;
		}

		return is_game_window_class(h);
	}

	struct window_search
	{
		HWND  found;
		DWORD owner_pid;
		bool  require_class;
	};

	inline BOOL CALLBACK enum_game_window(HWND h, LPARAM out)
	{
		auto* search = reinterpret_cast<window_search*>(out);
		if (!search || !is_candidate_game_window(h, search->owner_pid, search->require_class)) return TRUE;
		search->found = h;
		return FALSE;
	}

	inline auto find_game_window() -> HWND
	{
		// Prefer the known class inside the GTA process, then any visible
		// top-level window owned by that process (loading builds can rename
		// the class), then the historical class-only scan.
		if (globals::def::pid)
		{
			window_search owned_class{ nullptr, globals::def::pid, true };
			EnumWindows(&enum_game_window, reinterpret_cast<LPARAM>(&owned_class));
			if (owned_class.found) return owned_class.found;

			window_search owned{ nullptr, globals::def::pid, false };
			EnumWindows(&enum_game_window, reinterpret_cast<LPARAM>(&owned));
			if (owned.found) return owned.found;
		}

		window_search by_class{ nullptr, 0, true };
		EnumWindows(&enum_game_window, reinterpret_cast<LPARAM>(&by_class));
		return by_class.found;
	}

#ifdef CLIENT_DEV_LOCAL
	inline auto log_game_window(HWND h, const char* tag) -> void
	{
		char cls[128] = {};
		RECT rc{};
		DWORD pid = 0;
		if (h) GetClassNameA(h, cls, sizeof(cls));
		if (h) GetClientRect(h, &rc);
		if (h) GetWindowThreadProcessId(h, &pid);
		DEV_LOG("%s: hwnd=%p pid=%lu class=%s client=%ldx%ld",
			tag, h, (unsigned long)pid, cls,
			(long)(rc.right - rc.left), (long)(rc.bottom - rc.top));
	}
#endif

	inline auto is_game_alive() -> bool
	{
		HANDLE h = memory::def::process_handle;
		if (!h) return false;
		DWORD exit_code = 0;
		if (!GetExitCodeProcess(h, &exit_code)) return false;
		return exit_code == STILL_ACTIVE;
	}

	inline auto reset_offsets() -> void
	{
		using namespace game::offsets;
		funcs::give_weapon_component       = 0;
		funcs::script_guid_pool            = 0;
		funcs::clone_ped_to_target         = 0;
		funcs::copy_variation              = 0;
		funcs::attach_ped_to_physical      = 0;
		funcs::ped_factory_instance_addr   = 0;
		funcs::cam_holder                  = 0;
		funcs::cam_target                  = 0;
		funcs::pull_vehicle_finalize       = 0;
		funcs::game_time_addr              = 0;
		funcs::break_off_wheel             = 0;
		funcs::set_forward_speed           = 0;
		funcs::cam_director_addr           = 0;
		funcs::vehicle_colors_array        = 0;
		funcs::disable_control_action      = 0;
		funcs::player_aiming_at            = 0;
		funcs::invisible_call              = 0;
		funcs::can_combat_roll             = 0;
		funcs::serialise_packed            = 0;
		funcs::get_ped_config_flag_setb    = 0;
		funcs::ped_blender_prephysics      = 0;
		funcs::sector_call                 = 0;
		funcs::sector_pos_call             = 0;
		funcs::sector_coords               = 0;
		funcs::no_recoil_bypass            = 0;
		funcs::solo_session_addr           = 0;
		funcs::blip_list_addr              = 0;
		funcs::flush_immediately           = 0;
		funcs::set_ped_weapon_tint_index   = 0;
		funcs::task_play_anim              = 0;
		funcs::request_anim_dict           = 0;
		funcs::has_anim_dict_loaded        = 0;
		funcs::rage_at_hash_compute        = 0;
		funcs::find_anim_dict_slot         = 0;
		funcs::streaming_request_build     = 0;

		silent::compute_bullet_bending = 0;
		godmode::node_sites[0]    = 0;
		godmode::node_sites[1]    = 0;
		aim_state::tci_off         = 0;
		funcs::tci_set_aim_target  = 0;
		funcs::tci_clear           = 0;
		ik::arms_call             = 0;
		ik::legs_call             = 0;
	}

	inline auto reset_feature_state() -> void
	{
		features::legit::silent_aim::ctx::addr       = 0;
		features::legit::silent_aim::hook::state     = {};
		features::legit::silent_aim::hook::installed = false;
		features::legit::silent_aim::tick_installed  = false;
		features::legit::silent_aim::install_retry_ms = 0;
		features::legit::silent_aim::last_ok_target   = 0;
		features::legit::silent_aim::locked_target   = nullptr;
		features::legit::silent_aim::spoof_live       = false;
		features::legit::silent_aim::spoof_target_ped = 0;
		features::legit::silent_aim::aim_spoof::reset();

		features::visuals::occlusion::reset();

		features::legit::aim_mover::go_idle();

		features::exploits::unlock_actions::patched     = false;
		features::exploits::unlock_actions::tick_was_on = false;

		features::exploits::net_blender::reset();
		features::exploits::anti_peek::target = nullptr;
		features::exploits::anti_hs::reset();

		features::exploits::invisible::patched     = false;
		features::exploits::invisible::tick_was_on = false;

		features::exploits::desync::patched     = false;
		features::exploits::desync::tick_was_on = false;

		features::exploits::noclip::patched_mi = 0;
		features::exploits::noclip::mi_patched = false;
		features::exploits::noclip::was_active = false;

		features::exploits::gpcf_hook::hooked    = false;
		features::exploits::gpcf_hook::cave      = nullptr;
		features::exploits::gpcf_hook::flag_off  = 0;
		features::exploits::gpcf_hook::last_bits = 0xFF;

		features::exploits::ghost::tick_was_on   = false;
		features::exploits::friend_protect::tick_was_on = false;
		features::exploits::friend_protect::tagged.clear();
		features::exploits::fast_run::tick_was_on             = false;
		features::exploits::no_ragdoll::tick_was_on           = false;
		features::exploits::no_collision::tick_was_on         = false;
		features::exploits::infinite_combat_roll::patched     = false;
		features::exploits::infinite_combat_roll::tick_was_on = false;

		features::exploits::godmode::reset();

		features::exploits::solo_session::patched     = false;
		features::exploits::solo_session::tick_was_on = false;

		features::exploits::no_recoil_bypass::applied = false;
		features::exploits::no_recoil_bypass::entry   = {};

		features::exploits::weapon::snap       = {};
		features::exploits::weapon::rf_save    = {};
		features::exploits::weapon::ws_eq_ptr  = 0;
		features::exploits::weapon::ws_orig_a  = 0.f;
		features::exploits::weapon::ws_orig_b  = 0.f;
		features::exploits::weapon::ws_applied = false;
		for (auto& e : features::exploits::weapon::exploits) e.applied = false;

		features::exploits::fake_lag::reset();

		features::exploits::vehicle::color::tick_was_on          = false;
		features::exploits::vehicle::color::tick_last_synced_veh = 0;
		features::exploits::vehicle::color::snap                 = {};

		for (auto& b : features::exploits::vehicle::flags::tick_was_on) b = false;

		features::exploits::vehicle::handling::snapshot_handling = 0;

		features::exploits::vehicle::super_handling::patched       = false;
		features::exploits::vehicle::super_handling::patched_veh   = 0;
		features::exploits::vehicle::super_handling::saved_gravity = 0.f;

		features::visuals::skeleton::def::cache.clear();
		features::visuals::skeleton::def::active.clear();
		for (auto& snapshots : features::visuals::skeleton::def::buffer) snapshots.clear();
		features::visuals::skeleton::def::front.store(0, std::memory_order_release);
		features::visuals::skeleton::impl::last_tick_t = {};
		features::visuals::skeleton::impl::last_gs_t   = {};

		features::exploits::spec_active.store(false);
		features::exploits::spec_target  = nullptr;
		features::exploits::spec_orig_ok = false;

		features::exploits::attach_active.store(false);
		features::exploits::attach_target        = nullptr;
		features::exploits::attach_offset_remote = 0;

		invoker::natives::queue_addr = 0;
		invoker::natives::cave_addr  = 0;
		invoker::natives::slot_addr  = 0;
		invoker::natives::orig_func  = 0;
		invoker::natives::retry_attempts.store(0, std::memory_order_relaxed);
		invoker::natives::retry_last_ms.store(0, std::memory_order_relaxed);

		game::names::def::net_id_to_names_ptr = 0;
		game::names::def::resolve_attempted   = false;
		game::names::def::last_try            = {};
		{
			std::lock_guard<std::mutex> lk(game::names::def::net_id_mutex);
			game::names::def::net_id_cache.clear();
		}
		{
			std::unique_lock<std::shared_mutex> lk(game::names::def::ped_mutex);
			game::names::def::ped_cache.clear();
		}
	}

	inline auto reset_connection() -> void
	{
		HANDLE h = memory::def::process_handle;
		memory::def::process_handle = nullptr;
		globals::def::pid           = 0;
		globals::def::game_window   = nullptr;
		memory::def::module_base    = 0;
		memory::def::module_size    = 0;
		engine::def::gta_build      = 0;
		if (h) CloseHandle(h);
	}

	inline auto attach() -> void
	{
		// Resolve the PID and process handle first: find_game_window() then
		// prefers a visible top-level window owned by that exact process.
		while ((!globals::def::pid || !memory::def::process_handle) && !runtime::should_stop())
		{
			if (!globals::def::pid)
				globals::def::pid = globals::engine::get_process_id();
			if (globals::def::pid)
			{
				memory::def::process_handle = import::call::open_process(
					PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_LIMITED_INFORMATION,
					FALSE, globals::def::pid);
				if (memory::def::process_handle)
				{
					DEV_LOG("attach: OpenProcess pid=%lu handle=%p ok",
						(unsigned long)globals::def::pid, memory::def::process_handle);
				}
				else
				{
					DEV_LOG("attach: OpenProcess pid=%lu failed gle=%lu",
						(unsigned long)globals::def::pid,
						(unsigned long)import::call::get_last_error());
				}
			}
			if (memory::def::process_handle) break;
			if (runtime::wait_stop(1000) == WAIT_OBJECT_0) return;
		}
		if (runtime::should_stop()) return;

		while (!globals::def::game_window && !runtime::should_stop())
		{
			globals::def::game_window = find_game_window();
			if (globals::def::game_window)
			{
#ifdef CLIENT_DEV_LOCAL
				log_game_window(globals::def::game_window, "attach: game_window");
#endif
				break;
			}
			if (runtime::wait_stop(1000) == WAIT_OBJECT_0) return;
		}
		if (runtime::should_stop()) return;

		while ((!memory::def::module_base || !memory::def::module_size) && !runtime::should_stop())
		{
			memory::def::module_base = memory::get_module_base();
			memory::def::module_size = memory::get_module_size();
			if (memory::def::module_base && memory::def::module_size)
			{
				DEV_LOG("attach: module base=%llx size=%llx name=%ls",
					(unsigned long long)memory::def::module_base,
					(unsigned long long)memory::def::module_size,
					memory::get_module_name().c_str());
				break;
			}
			if (runtime::wait_stop(1000) == WAIT_OBJECT_0) return;
		}
		if (runtime::should_stop()) return;

		// A changed build signature must not block the overlay forever. Try
		// the pattern, then the module-name build, then settle on 3258.
		int build_attempts = 0;
		while (!engine::def::gta_build && !runtime::should_stop())
		{
			const int build = engine::impl::get_gta_build();
			if (build > 0)
			{
				engine::def::gta_build = build;
				DEV_LOG("attach: gta_build=%d", build);
				break;
			}
			if (++build_attempts >= 5)
			{
				engine::def::gta_build = 3258;
				DEV_LOG("attach: gta_build defaulted to 3258 after %d retries", build_attempts);
				break;
			}
			if (runtime::wait_stop(200) == WAIT_OBJECT_0) return;
		}
		if (runtime::should_stop()) return;

		// Resolve the retained sealed init_blob against the live game's ASLR
		// base before any slot is read. Handles both a pre-game launch (the
		// runtime started with target_pid == 0) and a mid-session FiveM restart.
		ytxw_runtime_attach_target(globals::def::pid,
			memory::def::module_base);

		game::runtime_slots::refresh();
		engine::impl::fetch_offsets();

		const uint16_t mz = mem::read<uint16_t>(memory::def::module_base);
		if (mz != 0x5A4D)
		{
			DEV_LOG("attach: main module MZ mismatch (%04x)", (unsigned)mz);
			return;
		}

		invoker::natives::setup();
	}

	// x86 manual-mapped images cannot use stack-based SEH: the loader
	// validates handlers against loaded-module tables and rejects frames in
	// the mapped image. The x64 build keeps the SEH safety net; x86 relies on
	// the status-returning NtReadVirtualMemory/NtWriteVirtualMemory paths.
	inline auto reset_feature_state_seh() -> void
	{
#if defined(_M_X64)
		__try { reset_feature_state(); }
		__except (EXCEPTION_EXECUTE_HANDLER) { }
#else
		reset_feature_state();
#endif
	}

	inline auto attach_seh() -> void
	{
#if defined(_M_X64)
		__try { attach(); }
		__except (EXCEPTION_EXECUTE_HANDLER) { }
#else
		attach();
#endif
	}

	inline auto supervisor() -> void
	{
		while (!runtime::should_stop())
		{
			if (runtime::wait_stop(1000) == WAIT_OBJECT_0) break;
			if (is_game_alive()) continue;

			reset_connection();
			reset_offsets();
			reset_feature_state_seh();
			if (runtime::should_stop()) break;
			attach_seh();
		}
	}
}
