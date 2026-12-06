#pragma once

namespace game::cleanup
{
	inline auto kill_all_chrome() -> void
	{
		
	}

	inline auto restore_all() -> void
	{
		TITAN_SEH_TRY { features::legit::silent_aim::hook::uninstall(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::legit::silent_aim::aim_spoof::shutdown(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::visuals::vis_query::restore_all(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::visuals::occlusion::shutdown(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}

		TITAN_SEH_TRY { features::exploits::net_blender::shutdown();    } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::anti_hs::shutdown();  } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::fake_lag::shutdown();       } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::godmode::shutdown(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::friend_protect::restore_all(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::invisible::restore();       } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::desync::restore();          } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::no_collision::restore();    } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::infinite_combat_roll::restore(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}

		TITAN_SEH_TRY { features::exploits::weapon::restore_all_safe(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::weapon::apply_weapon_size_off(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { features::exploits::no_recoil_bypass::restore(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}

		TITAN_SEH_TRY { nvidia_capture::shutdown(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { stream_proof::cleanup(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}

		TITAN_SEH_TRY { async_invoker::stop(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}

		TITAN_SEH_TRY { invoker::natives::cleanup(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}

		// Every remote cave/patch is gone before the process handle closes:
		// deferred CreateRemoteThread caves are joined or forced down here.
		TITAN_SEH_TRY { inject::deferred_free::flush_all(700); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}

		TITAN_SEH_TRY
		{
			HANDLE h = memory::def::process_handle;
			memory::def::process_handle = nullptr;
			globals::def::pid = 0;
			globals::def::game_window = nullptr;
			memory::def::module_base = 0;
			memory::def::module_size = 0;
			if (h) CloseHandle(h);
		}
		TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
	}

	inline auto hide_overlay_windows() -> void
	{
		// Clear the capture affinity before hiding. A scanner that runs
		// between the hide and restore_all must not catch a live WDA flag.
		TITAN_SEH_TRY { nvidia_capture::shutdown(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		TITAN_SEH_TRY { stream_proof::force_off(); } TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}

		if (HWND h = globals::def::overlay_window)
		{
			TITAN_SEH_TRY
			{
				SetWindowLongPtrA(h, GWL_EXSTYLE,
					GetWindowLongPtrA(h, GWL_EXSTYLE) | WS_EX_TRANSPARENT);
				ShowWindow(h, SW_HIDE);
			}
			TITAN_SEH_EXCEPT(EXCEPTION_EXECUTE_HANDLER) {}
		}
	}

	namespace impl
	{
		struct hard_unload_binder
		{
			hard_unload_binder()
			{
				features::exploits::actions::hard_unload = +[]()
				{
					game::cleanup::hide_overlay_windows();
					game::cleanup::restore_all();
					game::cleanup::kill_all_chrome();
					runtime::request_stop();
				};
			}
		};
		inline hard_unload_binder _hard_unload_binder;
	}
}
