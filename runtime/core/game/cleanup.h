#pragma once

namespace game::cleanup
{
	inline auto kill_all_chrome() -> void
	{
		
	}

	inline auto restore_all() -> void
	{
		__try { features::legit::silent_aim::hook::uninstall(); } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::legit::silent_aim::aim_spoof::shutdown(); } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::visuals::occlusion::shutdown(); } __except (EXCEPTION_EXECUTE_HANDLER) {}

		__try { features::exploits::net_blender::shutdown();    } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::anti_hs::shutdown();  } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::fake_lag::shutdown();       } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::godmode::shutdown(); } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::friend_protect::restore_all(); } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::invisible::restore();       } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::desync::restore();          } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::no_collision::restore();    } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::infinite_combat_roll::restore(); } __except (EXCEPTION_EXECUTE_HANDLER) {}

		__try { features::exploits::weapon::restore_all_safe(); } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::weapon::apply_weapon_size_off(); } __except (EXCEPTION_EXECUTE_HANDLER) {}
		__try { features::exploits::no_recoil_bypass::restore(); } __except (EXCEPTION_EXECUTE_HANDLER) {}

		__try { stream_proof::cleanup(); } __except (EXCEPTION_EXECUTE_HANDLER) {}

		__try { async_invoker::stop(); } __except (EXCEPTION_EXECUTE_HANDLER) {}

		__try { invoker::natives::cleanup(); } __except (EXCEPTION_EXECUTE_HANDLER) {}

		// Every remote cave/patch is gone before the process handle closes:
		// deferred CreateRemoteThread caves are joined or forced down here.
		__try { inject::deferred_free::flush_all(700); } __except (EXCEPTION_EXECUTE_HANDLER) {}

		__try
		{
			HANDLE h = memory::def::process_handle;
			memory::def::process_handle = nullptr;
			globals::def::pid = 0;
			globals::def::game_window = nullptr;
			memory::def::module_base = 0;
			memory::def::module_size = 0;
			if (h) CloseHandle(h);
		}
		__except (EXCEPTION_EXECUTE_HANDLER) {}
	}

	inline auto hide_overlay_windows() -> void
	{
		if (HWND h = globals::def::overlay_window)
		{
			__try
			{
				SetWindowLongPtrA(h, GWL_EXSTYLE,
					GetWindowLongPtrA(h, GWL_EXSTYLE) | WS_EX_TRANSPARENT);
				ShowWindow(h, SW_HIDE);
			}
			__except (EXCEPTION_EXECUTE_HANDLER) {}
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
				};
			}
		};
		inline hard_unload_binder _hard_unload_binder;
	}
}
