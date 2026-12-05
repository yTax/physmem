#include "headers/includes.h"
#include <core/game/features/exploits/exploits_actions.h>
#include "sections/configs.h"

namespace
{
	struct config_autoload_binder
	{
		config_autoload_binder()
		{
			features::exploits::actions::config_autoload = []() {
				cfg->init_config();
				sections::configs::backend::autoload_if_set();
			};
			features::exploits::actions::config_shutdown = []() {
				sections::configs::backend::shutdown();
			};
			features::exploits::actions::config_tick = [](bool menu_closed_now) {
				sections::configs::backend::tick_autosave(menu_closed_now);
			};
		}
	};
	inline config_autoload_binder _config_autoload_binder{};
}
