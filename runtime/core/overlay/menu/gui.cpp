#include "headers/includes.h"
#include <core/game/features/exploits/exploits_actions.h>
#include "sections/configs.h"

namespace
{
	struct config_autoload_binder
	{
		config_autoload_binder()
		{
			features::exploits::actions::config_init = []() {
				cfg->init_config();
			};
			features::exploits::actions::config_autoload = []() {
				sections::configs::backend::autoload_if_set();
			};
			features::exploits::actions::config_shutdown = [](uint32_t timeout_ms) -> bool {
				return sections::configs::backend::shutdown(timeout_ms);
			};
			features::exploits::actions::config_tick = [](bool menu_closed_now) {
				sections::configs::backend::tick_autosave(menu_closed_now);
			};
		}
	};
	inline config_autoload_binder _config_autoload_binder{};
}
