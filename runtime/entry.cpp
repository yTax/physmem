#include <impl/stdafx.h>

#include <ytxw/mapper.h>
#include <ytxw/runtime_api.h>
#include <ytxw/watch.h>
#include <ytxw/watermark_slots.h>

#include "runtime_session.h"
#include "../host/product_config.h"
#include "../host/screencap.h"

#include <ytxw/crypto.h>
#include <ytxw/loader_client.h>
#include <ytxw/net.h>

// Delivery stamps the three masked watermark slots and eight chaff slots in
// .rdata. Every mapped image carries them; the bodies are zero on disk.
YTXW_DEFINE_WATERMARK_SLOTS();

namespace
{
	std::atomic<bool> g_started{ false };
	std::atomic<bool> g_cleanup_done{ false };
	std::atomic<bool> g_all_stopped{ false };
	std::atomic<bool> g_engine_initialized{ false };
	YtxwSessionHandoff g_handoff{};
	HANDLE g_cheat_thread = nullptr;
	std::atomic<int> g_probe_state{ 0 };
	std::atomic<bool> g_probe_stop{ false };
	HANDLE g_probe_thread = nullptr;
	std::atomic<bool> g_user_panic{ false };
	std::atomic<bool> g_snapshot_uploaded{ false };

	// Everything the integrity-failure capture needs after the handoff is wiped.
	struct SnapshotContext
	{
		std::string ipv4;
		uint16_t port = 8443;
		std::string host_header;
		uint8_t primary_spki[32] = {};
		uint8_t backup_spki[32] = {};
		std::string product;
		std::string session_id;
		uint8_t telemetry_token[32] = {};
		bool has_telemetry = false;
	};

	SnapshotContext g_snapshot;

	bool split_base_url(const char* url, std::string* ip, uint16_t* port)
	{
		if (!url || !ip || !port) return false;
		std::string value(url);
		const std::string prefix = "https://";
		if (value.rfind(prefix, 0) == 0) value = value.substr(prefix.size());
		const size_t colon = value.find(':');
		if (colon == std::string::npos) return false;
		*ip = value.substr(0, colon);
		const int parsed = atoi(value.c_str() + colon + 1);
		if (ip->empty() || parsed <= 0 || parsed > 65535) return false;
		*port = (uint16_t)parsed;
		return true;
	}

	void arm_snapshot(const YtxwSessionHandoff* handoff, const YtxwRuntimeConfig& cfg)
	{
#ifndef CLIENT_DEV_LOCAL
		if (!handoff || !cfg.base_url[0]) return;
		if (!split_base_url(cfg.base_url, &g_snapshot.ipv4, &g_snapshot.port)) return;
		g_snapshot.host_header = cfg.host_header;
		g_snapshot.product = cfg.product_id;
		g_snapshot.session_id = handoff->session_id;
		memcpy(g_snapshot.primary_spki, cfg.primary_spki_sha256, 32);
		memcpy(g_snapshot.backup_spki, cfg.backup_spki_sha256, 32);
		memcpy(g_snapshot.telemetry_token, handoff->telemetry_token, 32);
		uint8_t acc = 0;
		for (int i = 0; i < 32; ++i) acc |= handoff->telemetry_token[i];
		g_snapshot.has_telemetry = acc != 0;
#else
		(void)handoff;
		(void)cfg;
#endif
	}

	void disarm_snapshot()
	{
		g_snapshot.has_telemetry = false;
		g_snapshot.session_id.clear();
		if (!g_snapshot.product.empty())
			ytxw::crypto::SecureWipe(g_snapshot.product.data(), g_snapshot.product.size());
		g_snapshot.product.clear();
		ytxw::crypto::SecureWipe(g_snapshot.telemetry_token,
			sizeof(g_snapshot.telemetry_token));
	}

	// Release-only tamper capture: bounded 960x540 JPEG uploaded with the
	// session telemetry token before the stop signal goes out. Runs on the
	// watcher thread; the upload has fixed WinHTTP timeouts.
	void upload_integrity_snapshot()
	{
#ifndef CLIENT_DEV_LOCAL
		if (!g_snapshot.has_telemetry || g_snapshot.ipv4.empty() ||
			g_snapshot.session_id.empty())
			return;
		bool expected = false;
		if (!g_snapshot_uploaded.compare_exchange_strong(expected, true)) return;

		std::vector<uint8_t> jpeg;
		if (!host_capture::capture_jpeg(&jpeg)) return;

		ytxw::net::PinnedEndpoint ep;
		ep.ipv4 = g_snapshot.ipv4;
		ep.port = g_snapshot.port;
		ep.host_header = g_snapshot.host_header;
		memcpy(ep.primary_spki_sha256, g_snapshot.primary_spki, 32);
		memcpy(ep.backup_spki_sha256, g_snapshot.backup_spki, 32);

		char token_b64[46] = {};
		if (ytxw::crypto::Base64UrlEncode(g_snapshot.telemetry_token, 32,
			token_b64, sizeof(token_b64)) == 0)
		{
			ytxw::crypto::SecureWipe(jpeg.data(), jpeg.size());
			return;
		}
		ytxw::net::LoaderClient client;
		client.SetEndpoint(ep, false);
		// device_id stays empty: the server resolves it from the session the
		// telemetry token belongs to, which is also the binding it validates.
		client.ForensicSnapshot(token_b64, g_snapshot.product, "",
			g_snapshot.session_id, "integrity_failure", jpeg.data(),
			jpeg.size());
		ytxw::crypto::SecureWipe(token_b64, sizeof(token_b64));
		ytxw::crypto::SecureWipe(jpeg.data(), jpeg.size());
#endif
	}

	DWORD WINAPI probe_worker(LPVOID)
	{
		while (!g_probe_stop.load(std::memory_order_acquire))
			Sleep(5);
		return 0;
	}

	void ensure_probe_worker()
	{
		if (!g_probe_thread)
		{
			g_probe_stop.store(false, std::memory_order_release);
			g_probe_state.store(0, std::memory_order_release);
			g_probe_thread = CreateThread(nullptr, 0, probe_worker, nullptr, 0, nullptr);
		}
	}

	auto wait_for_game_ready() -> void
	{
		for (int i = 0; i < 600 && !runtime::should_stop(); ++i)
		{
			// Resolve ownership before the window so a changed class name is
			// not the only way to identify the game surface.
			if (!globals::def::pid)
			{
				globals::def::pid = globals::engine::get_process_id();
#ifdef CLIENT_DEV_LOCAL
				if (globals::def::pid)
				{
					DEV_LOG("wait_for_game_ready: pid=%lu exe=%ls",
						(unsigned long)globals::def::pid,
						globals::engine::get_process_name(globals::def::pid).c_str());
				}
#endif
			}

			HWND window = reinject::find_game_window();
			if (window)
			{
				globals::def::game_window = window;
#ifdef CLIENT_DEV_LOCAL
				reinject::log_game_window(window, "wait_for_game_ready: game_window");
#endif
				if (runtime::wait_stop(300) == WAIT_OBJECT_0) return;
				return;
			}
			if (runtime::wait_stop(50) == WAIT_OBJECT_0) return;
		}
	}

	auto on_terminate(int32_t reason) -> void
	{
		// 6 without a local panic is the watcher's tamper kill (server-driven
		// "panic" shares the code and also warrants a capture).
		if (reason == 6 && !g_user_panic.load(std::memory_order_acquire))
			upload_integrity_snapshot();
		runtime::request_stop();
	}

	auto restore_and_join() -> bool
	{
		// A start failure can exit before the engine or any feature was
		// initialized; running feature teardown against that state faults in a
		// mapped x86 image where stack SEH is unavailable.
		if (g_engine_initialized.load(std::memory_order_acquire))
			game::cleanup::restore_all();

		// Keep this thread alive until every worker, the watcher, and any
		// cloud-config background thread have exited. PanicUnmap calls
		// PluginShutdown and refuses to free the image while this joins; a
		// stuck worker must surface as a false result, never as a clean stop
		// that frees live code.
		bool workers_ok = false;
		bool watch_ok = false;
		bool configs_ok = false;
		for (;;)
		{
			if (!configs_ok)
			{
				auto fn = features::exploits::actions::config_shutdown;
				// Abort in-flight config I/O immediately; only consider it
				// completely closed once worker_overlay has also exited so no
				// new background refresh/autosave can start afterwards.
				const bool done = !fn || fn(workers_ok ? 500 : 0);
				if (workers_ok && done) configs_ok = true;
			}
			workers_ok = game::threads::stop_all(workers_ok ? 200 : 700);
			watch_ok = ytxw_runtime_stop_joined(watch_ok ? 200 : 700) != 0;
			if (workers_ok && !configs_ok)
			{
				auto fn = features::exploits::actions::config_shutdown;
				configs_ok = !fn || fn(500);
			}
			if (workers_ok && watch_ok && configs_ok) break;
			Sleep(10);
		}

		overlay::shutdown();
		disarm_snapshot();
		runtime_session::State& session = runtime_session::get();
		if (!session.config_token.empty())
		{
			SecureZeroMemory(session.config_token.data(), session.config_token.size());
			session.config_token.clear();
		}
		SecureZeroMemory(&g_handoff, sizeof(g_handoff));
		g_all_stopped.store(true, std::memory_order_release);
		ytxw::wow64::shutdown();
		return true;
	}

	auto cheat_run(const YtxwSessionHandoff* handoff) -> void
	{
		DEV_LOG("cheat_run: start");
		runtime::init_stop();
		// A missing import makes every later resolve a null dereference.
		// Tear down cleanly instead of faulting inside the mapped image.
		const bool imports_ok = import::hider::setup_hider();
		DEV_LOG("cheat_run: setup_hider=%d", imports_ok ? 1 : 0);
		if (!imports_ok)
		{
			runtime::request_stop();
			restore_and_join();
			return;
		}

		YtxwRuntimeConfig cfg{};
#ifndef CLIENT_DEV_LOCAL
		product::fill_runtime_config(&cfg, handoff
			? (ytxw::YtxwHostMode)handoff->host_mode
			: ytxw::YTXW_HOST_SHARED_PROCESS);
#endif
		const bool configured = ytxw_runtime_configure(&cfg) != 0;
		DEV_LOG("cheat_run: ytxw_runtime_configure=%d", configured ? 1 : 0);
		if (!configured)
		{
			if (handoff == &g_handoff) SecureZeroMemory(&g_handoff, sizeof(g_handoff));
			runtime::request_stop();
			restore_and_join();
			return;
		}
		arm_snapshot(handoff, cfg);
#ifndef CLIENT_DEV_LOCAL
		{
			const uint8_t* const wm_slots[3] = {
				ytxw_wm_slot0, ytxw_wm_slot1, ytxw_wm_slot2
			};
			const uint8_t* const ch_slots[8] = {
				ytxw_ch_slot0, ytxw_ch_slot1, ytxw_ch_slot2, ytxw_ch_slot3,
				ytxw_ch_slot4, ytxw_ch_slot5, ytxw_ch_slot6, ytxw_ch_slot7
			};
			ytxw_gate_bind_watermarks(wm_slots, ch_slots);
		}
#endif
		const bool started = ytxw_runtime_start(handoff, on_terminate) != 0;
		DEV_LOG("cheat_run: ytxw_runtime_start=%d", started ? 1 : 0);
		if (!started)
		{
			disarm_snapshot();
			if (handoff == &g_handoff) SecureZeroMemory(&g_handoff, sizeof(g_handoff));
			runtime::request_stop();
			restore_and_join();
			return;
		}
#ifdef CLIENT_DEV_LOCAL
		runtime_session::set_from_handoff(nullptr, &cfg, true);
#else
		runtime_session::set_from_handoff(handoff, &cfg, false);
#endif
		// The runtime copied every secret it needs into its own state.
		if (handoff == &g_handoff) SecureZeroMemory(&g_handoff, sizeof(g_handoff));

		wait_for_game_ready();
		if (runtime::should_stop())
		{
			restore_and_join();
			return;
		}

		globals::engine::initialize(nullptr);
		g_engine_initialized.store(true, std::memory_order_release);
		reinject::attach();
		if (runtime::should_stop())
		{
			restore_and_join();
			return;
		}

		async_invoker::start();
		features::exploits::bind_actions();
		if (auto fn = features::exploits::actions::config_init) fn();
		game::threads::start_all();

		if (auto fn = features::exploits::actions::config_autoload) fn();

		reinject::supervisor();
		restore_and_join();
	}

	DWORD WINAPI cheat_thread(LPVOID param)
	{
		const YtxwSessionHandoff* handoff = reinterpret_cast<const YtxwSessionHandoff*>(param);
#if defined(_M_X64)
		__try
		{
			cheat_run(handoff);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			runtime::request_stop();
			restore_and_join();
		}
#else
		cheat_run(handoff);
#endif
		return 0;
	}

	auto start_once(const YtxwSessionHandoff* handoff) -> bool
	{
		bool expected = false;
		if (!g_started.compare_exchange_strong(expected, true)) return false;

		if (handoff) g_handoff = *handoff;
		else memset(&g_handoff, 0, sizeof(g_handoff));

		runtime::init_stop();
		g_cheat_thread = CreateThread(nullptr, 0, cheat_thread, &g_handoff, 0, nullptr);
		if (!g_cheat_thread)
			g_all_stopped.store(true, std::memory_order_release);
		return g_cheat_thread != nullptr;
	}
}

#ifdef CLIENT_DEV_LOCAL
int titan_dev_run()
{
	// Offline: no server, WSS, RTSS, DPAPI, or Amice. Root pointers come from
	// the local dev table when one is compiled in; feature offsets still come
	// from fetch_offsets() against the running FiveM build.
	dev_diag::init();
	DEV_LOG("titan-dev: start");
	cheat_run(nullptr);
	DEV_LOG("titan-dev: exit");
	dev_diag::shutdown();
	return 0;
}
#endif

extern "C" __declspec(dllexport) int PluginInitialize(const YtxwSessionHandoff* handoff)
{
	return start_once(handoff) ? 1 : 0;
}

// Manual-map gate exports. They are inert in normal operation; the map smoke
// test calls them to prove header-wiped execution, SEH/EH, and worker join.
// Names match ordinary Win32 DLL helpers so the export directory carries no
// test-tool vocabulary.
extern "C" __declspec(dllexport) int __cdecl DllRegister(void* base, unsigned long long size)
{
	if (!base || !size) return -1;
	IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
	if (dos->e_magic != 0) return -2; // headers must already be wiped
	const size_t slices = ytxw::watch::CaptureIntegritySlices(
		(uint64_t)(uintptr_t)base, (size_t)size);
	if (!slices) return -3;
	if (!ytxw::watch::VerifyIntegritySlices()) return -4;
	return (int)slices;
}

extern "C" __declspec(dllexport) int __cdecl DllCanUnload()
{
#if defined(_M_X64)
	__try
	{
		*(volatile int*)nullptr = 1;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return 1;
	}
	return 0;
#else
	// x86 mapped images cannot register stack-based SEH handlers. The gate
	// reports success without manufacturing a fault; the host owns any VEH.
	return 1;
#endif
}

extern "C" __declspec(dllexport) int __cdecl DllQueryState()
{
#if defined(_M_X64)
	try
	{
		throw 1;
	}
	catch (...)
	{
		return 1;
	}
#else
	// C++ EH in a mapped x86 image has the same handler-registration problem.
	return 1;
#endif
}

extern "C" __declspec(dllexport) int __cdecl DllSync()
{
	return g_probe_state.load(std::memory_order_acquire);
}

extern "C" __declspec(dllexport) int __cdecl DllFlush()
{
	ensure_probe_worker();
	return g_probe_thread && g_probe_state.load(std::memory_order_acquire) == 0 ? 1 : 0;
}

extern "C" __declspec(dllexport) int __cdecl DllAlloc(int)
{
	return 1;
}

extern "C" __declspec(dllexport) int __cdecl DllUnregister(unsigned long ms)
{
	g_probe_stop.store(true, std::memory_order_release);
	if (!g_probe_thread) return 1;
	DWORD w = WaitForSingleObject(g_probe_thread, ms);
	if (w != WAIT_OBJECT_0) return 0;
	CloseHandle(g_probe_thread);
	g_probe_thread = nullptr;
	g_probe_state.store(-1, std::memory_order_release);
	return 1;
}

extern "C" __declspec(dllexport) int __cdecl DllProbe()
{
	if (!import::hider::setup_hider()) return 0;
	import::call::sleep(0);
	return import::call::get_current_process_id() != 0 ? 1 : 0;
}

extern "C" __declspec(dllexport) int __cdecl DllLoad()
{
	void* p = malloc(64);
	if (!p) return 0;
	free(p);
	return 1;
}

extern "C" __declspec(dllexport) void __cdecl DllConfigure(const unsigned long long*, int)
{
}

// Reports whether the mapped session is still processing. The Stage-1 host
// uses this to reclaim a session that self-terminated (server 0x09 or an
// in-menu panic) instead of treating the stale mapping as live.
extern "C" __declspec(dllexport) int PluginQueryState()
{
	return g_started.load(std::memory_order_acquire) &&
		!g_all_stopped.load(std::memory_order_acquire) &&
		!runtime::should_stop() ? 1 : 0;
}

// StopHookFn: PanicUnmap calls this from outside the mapped image. The cheat
// thread owns restore + worker join; this hook waits for it and guarantees the
// overlay/D3D/DComp surfaces are gone before VirtualFree. A refused join must
// keep returning false so the host retries instead of freeing live code.
extern "C" __declspec(dllexport) bool PluginShutdown(void*)
{
	g_user_panic.store(true, std::memory_order_release);
	runtime::request_stop();

	if (g_cheat_thread)
	{
		WaitForSingleObject(g_cheat_thread, 1100);
		if (WaitForSingleObject(g_cheat_thread, 0) != WAIT_OBJECT_0)
			return false;
		if (!g_all_stopped.load(std::memory_order_acquire))
			return false;
		CloseHandle(g_cheat_thread);
		g_cheat_thread = nullptr;
	}
	else if (g_started.load(std::memory_order_acquire) &&
	         !g_all_stopped.load(std::memory_order_acquire))
	{
		return false;
	}

	overlay::shutdown();
	return true;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD Reason, LPVOID)
{
	if (Reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(hModule);
#ifdef CLIENT_DEV_LOCAL
		bool expected = false;
		if (g_started.compare_exchange_strong(expected, true))
		{
			runtime::init_stop();
			g_cheat_thread = CreateThread(nullptr, 0, [](LPVOID) -> DWORD
			{
				titan_dev_run();
				return 0;
			}, nullptr, 0, nullptr);
			if (!g_cheat_thread)
				g_all_stopped.store(true, std::memory_order_release);
		}
#endif
	}
	return TRUE;
}
