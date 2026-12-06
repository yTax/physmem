#pragma once

#include <windows.h>
#include <iostream>
#include <random>
#include <thread>
#include <mutex>
#include <shared_mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <type_traits>
#include <initializer_list>
#include <algorithm>
#include <iomanip>
#include <cstring>
#include <tlhelp32.h>
#include <cstdint>
#include <string>
#include <vector>
#include <stdexcept>
#include <winnt.h>
#include <excpt.h>
#include <dwmapi.h>
#include <d3d11.h>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <deque>
#include <csignal>
#include <cstdlib>
#include <cstdio>

#pragma comment(lib, "d3d11.lib" )
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "winmm.lib" )
#pragma comment(lib, "advapi32.lib")

#include <core/deps/imgui/imgui.h>
#include <core/deps/imgui/imgui_impl_dx11.h>
#include <core/deps/imgui/imgui_impl_win32.h>
#include <core/deps/imgui/imgui_internal.h>

#include <impl/security/string_crt/xor.h>
#include <impl/security/string_crt/xor_data.h>
#include <impl/security/string_crt/xor_value.h>

#include <ytxw/seed_xor.h>
#include <ytxw/wow64.h>

// A manually mapped x86 image cannot register stack-based SEH handlers:
// ntdll rejects any FS:[0] frame that points into MEM_PRIVATE mapped code and
// fast-fails the host process. Keep the x64 safety nets; compile the x86
// bodies as plain statements so no handler is ever installed.
#if defined(_M_X64)
#define TITAN_SEH_TRY __try
#define TITAN_SEH_EXCEPT(expr) __except (expr)
#else
#define TITAN_SEH_TRY if (true)
#define TITAN_SEH_EXCEPT(expr) else
#endif

#include <impl/security/call_stack/callstack.h>
#include <impl/security/call_stack/lazy.h>

#include <impl/security/print/print.h>

#include <impl/dev_diag.h>

#include <core/game/math.h>

#include <impl/security/import/import_hider.h>

#include <impl/security/uiaccess/uiaccess.h>

#include <core/overlay/defs/crt.h>
#include <core/overlay/helper/font_bytes.h>

#include <core/globals.h>

#include <core/overlay/defs/defs.h>
#include <core/overlay/helper/draw.h>

#include <impl/memory/memory.h>
#include <impl/memory/patch.h>

namespace mem = memory;

#include <impl/inject/shellcode.h>
#include <impl/inject/deferred_free.h>
#include <impl/inject/vtable.h>
#include <impl/inject/trampoline.h>

#include <core/game/engine/offsets.h>
#include <core/game/engine/classes.h>
#include <core/game/engine/entities/entities.h>
#include <core/game/engine/vis_stable.h>
#include <core/game/engine/interfaces/names.h>

namespace fivem
{
	namespace offsets  = game::offsets;
	namespace entities = game::entities;
	namespace names    = game::names;

	namespace cache
	{
		inline auto local_player() -> game::remote_ptr<game::c_ped> { return game::entities::local_player(); }
	}
}

#include <core/game/engine/patches/kinematics.h>
#include <core/game/engine/engine.h>
#include <core/game/engine/interfaces/input.h>
#include <core/game/invoker.h>
#include <core/game/natives.hpp>
#include <core/game/async_invoker.h>

#include <core/game/features/settings.h>
#include <core/game/engine/entities/skeleton.h>
#include <core/game/features/legit/prediction.h>
#include <core/game/engine/entities/wheels.h>
#include <core/overlay/menu/sections/friends_data.h>
#include <core/overlay/menu/sections/enemies_data.h>
#include <core/overlay/menu/data/custom_font_data.h>
#include <core/overlay/helper/esp_font.h>
#include <core/overlay/menu/sections/fonts_shared.h>
#include <core/overlay/menu/data/weapon_icons.h>
#include <core/overlay/menu/data/weapon_font_data.h>
#include <core/overlay/menu/data/weapon_glyphs.h>
#include <core/game/features/visuals/players/helpers.h>

#include <core/game/features/legit/silent_aim_data.h>
#include <core/game/features/legit/aim_mover.h>

#include <core/game/features/visuals/players/esp.h>
#include <core/game/features/visuals/vehicles/helpers.h>
#include <core/game/features/visuals/vehicles/esp.h>
#include <core/game/features/visuals/spectators.h>
#include <core/game/features/visuals/keybind_list.h>
#include <core/game/features/visuals/radar.h>
#include <core/game/features/visuals/vis_query.h>
#include <core/game/features/visuals/occlusion.h>

#include <core/game/features/legit/aim_spoof.h>
#include <core/game/features/legit/silent_aim.h>
#include <core/game/features/legit/trigger.h>

#include <core/game/features/exploits/exploits_actions.h>
#include <core/game/features/exploits/player_exploits.h>
#include <core/game/features/exploits/weapon_exploits.h>
#include <core/game/features/exploits/no_recoil_bypass.h>
#include <core/game/features/exploits/vehicle_exploits.h>

#include <core/game/features/friend_helper.h>

#include <core/game/features/exploits/exploits.h>

#include <core/overlay/monitors.h>
#include <core/overlay/stream_proof.h>
#include <core/overlay/nvidia_capture.h>
#include <core/overlay/projector.h>

#include <core/game/runtime_slots.h>
#include <core/game/thread_join.h>
#include <core/game/cleanup.h>

#include <impl/reinject.h>

#include <core/overlay/overlay.h>

#include <core/overlay/menu/sections/lists_feeder.h>

#include <core/game/game.h>
