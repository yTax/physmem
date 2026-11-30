#include <impl/stdafx.h>

#include <ytxw/mapper.h>
#include <ytxw/runtime_api.h>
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
	YtxwSessionHandoff g_handoff{};
	HANDLE g_cheat_thread = nullptr;
	std::atomic<int> g_selftest_state{ 0 };
	std::atomic<bool> g_selftest_stop{ false };
	HANDLE g_selftest_thread = nullptr;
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

	DWORD WINAPI selftest_worker(LPVOID)
	{
		while (!g_selftest_stop.load(std::memory_order_acquire))
			Sleep(5);
		return 0;
	}

	void ensure_selftest_worker()
	{
		if (!g_selftest_thread)
		{
			g_selftest_stop.store(false, std::memory_order_release);
			g_selftest_state.store(0, std::memory_order_release);
			g_selftest_thread = CreateThread(nullptr, 0, selftest_worker, nullptr, 0, nullptr);
		}
	}

	auto wait_for_game_ready() -> void
	{
		for (int i = 0; i < 600 && !runtime::should_stop(); ++i)
		{
			if (reinject::find_game_window())
			{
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
		if (auto fn = features::exploits::actions::config_shutdown) fn();
		game::cleanup::restore_all();
		bool joined = game::threads::stop_all(700);
		overlay::shutdown();
		ytxw_runtime_stop();
		disarm_snapshot();
		runtime_session::State& session = runtime_session::get();
		if (!session.config_token.empty())
		{
			SecureZeroMemory(session.config_token.data(), session.config_token.size());
			session.config_token.clear();
		}
		SecureZeroMemory(&g_handoff, sizeof(g_handoff));
		return joined;
	}

	auto cheat_run(const YtxwSessionHandoff* handoff) -> void
	{
		runtime::init_stop();
		import::hider::setup_hider();

		YtxwRuntimeConfig cfg{};
#ifndef CLIENT_DEV_LOCAL
		product::fill_runtime_config(&cfg, handoff
			? (ytxw::YtxwHostMode)handoff->host_mode
			: ytxw::YTXW_HOST_SHARED_PROCESS);
#endif
		if (!ytxw_runtime_configure(&cfg))
		{
			if (handoff == &g_handoff) SecureZeroMemory(&g_handoff, sizeof(g_handoff));
			runtime::request_stop();
			return;
		}
		arm_snapshot(handoff, cfg);
		if (!ytxw_runtime_start(handoff, on_terminate))
		{
			disarm_snapshot();
			if (handoff == &g_handoff) SecureZeroMemory(&g_handoff, sizeof(g_handoff));
			runtime::request_stop();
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
		reinject::attach();
		if (runtime::should_stop())
		{
			restore_and_join();
			return;
		}

		async_invoker::start();
		features::exploits::bind_actions();
		game::threads::start_all();

		if (auto fn = features::exploits::actions::config_autoload) fn();

		reinject::supervisor();
		restore_and_join();
	}

	DWORD WINAPI cheat_thread(LPVOID param)
	{
		const YtxwSessionHandoff* handoff = reinterpret_cast<const YtxwSessionHandoff*>(param);
		__try
		{
			cheat_run(handoff);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			runtime::request_stop();
			restore_and_join();
		}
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
		return g_cheat_thread != nullptr;
	}
}

#ifdef CLIENT_DEV_LOCAL
int titan_dev_run()
{
	// Offline: no server, WSS, RTSS, DPAPI, or Amice. Root pointers come from
	// the local dev table when one is compiled in; feature offsets still come
	// from fetch_offsets() against the running FiveM build.
	cheat_run(nullptr);
	return 0;
}
#endif

extern "C" __declspec(dllexport) int ytxw_module_start(const YtxwSessionHandoff* handoff)
{
	return start_once(handoff) ? 1 : 0;
}

// Manual-map gate exports. They are inert in normal operation; the map smoke
// test calls them to prove header-wiped execution, SEH/EH, and worker join.
extern "C" __declspec(dllexport) int __cdecl ytxw_smoke_integrity(void*, unsigned long long)
{
	ensure_selftest_worker();
	return 1;
}

extern "C" __declspec(dllexport) int __cdecl ytxw_smoke_seh()
{
	__try
	{
		*(volatile int*)nullptr = 1;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return 1;
	}
	return 0;
}

extern "C" __declspec(dllexport) int __cdecl ytxw_smoke_cpp_throw()
{
	try
	{
		throw 1;
	}
	catch (...)
	{
		return 1;
	}
}

extern "C" __declspec(dllexport) int __cdecl ytxw_smoke_worker_state()
{
	return g_selftest_state.load(std::memory_order_acquire);
}

extern "C" __declspec(dllexport) int __cdecl ytxw_smoke_worker_running()
{
	ensure_selftest_worker();
	return g_selftest_thread && g_selftest_state.load(std::memory_order_acquire) == 0 ? 1 : 0;
}

extern "C" __declspec(dllexport) int __cdecl ytxw_smoke_slot(int)
{
	return 1;
}

extern "C" __declspec(dllexport) int __cdecl ytxw_smoke_join_worker(unsigned long ms)
{
	g_selftest_stop.store(true, std::memory_order_release);
	if (!g_selftest_thread) return 1;
	DWORD w = WaitForSingleObject(g_selftest_thread, ms);
	if (w != WAIT_OBJECT_0) return 0;
	CloseHandle(g_selftest_thread);
	g_selftest_thread = nullptr;
	g_selftest_state.store(-1, std::memory_order_release);
	return 1;
}

extern "C" __declspec(dllexport) int __cdecl ytxw_smoke_heap()
{
	void* p = malloc(64);
	if (!p) return 0;
	free(p);
	return 1;
}

extern "C" __declspec(dllexport) void __cdecl ytxw_smoke_gate_load(const unsigned long long*, int)
{
}

// StopHookFn: PanicUnmap calls this from outside the mapped image. The cheat
// thread owns restore + worker join; this hook waits for it and guarantees the
// overlay/D3D/DComp surfaces are gone before VirtualFree.
extern "C" __declspec(dllexport) bool ytxw_module_stop(void*)
{
	g_user_panic.store(true, std::memory_order_release);
	runtime::request_stop();

	if (g_cheat_thread)
	{
		WaitForSingleObject(g_cheat_thread, 900);
		bool exited = WaitForSingleObject(g_cheat_thread, 0) == WAIT_OBJECT_0;
		if (exited)
		{
			CloseHandle(g_cheat_thread);
			g_cheat_thread = nullptr;
		}
		overlay::shutdown();
		return exited;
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
		CreateThread(nullptr, 0, [](LPVOID) -> DWORD
		{
			titan_dev_run();
			return 0;
		}, nullptr, 0, nullptr);
#endif
	}
	return TRUE;
}
