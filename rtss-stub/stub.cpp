#include <windows.h>

#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include <ytxw/crypto.h>
#include <ytxw/mapper.h>
#include <ytxw/net.h>
#include <ytxw/seed_xor.h>

#include "../host/product_config.h"

namespace
{
	std::atomic<bool> g_active{ false };
	std::atomic<bool> g_loading{ false };
	std::atomic<DWORD> g_hotkey_tid{ 0 };
	std::mutex g_thread_mu;
	HANDLE g_hotkey_thread = nullptr;
	HANDLE g_loader_thread = nullptr;
	ytxw::mapper::MappedImage g_stage1{};

	// Decodes the credential path onto the stack so the literal is not in
	// .rdata (scan-clean gate).
	void bootstrap_relative_path(wchar_t* out, size_t cap)
	{
		char narrow[64] = {};
		YTXW_XOR_LABEL(narrow, "Microsoft\\Windows\\INetCache\\bootstrap.dat");
		size_t n = strlen(narrow);
		if (n >= cap) n = cap - 1;
		for (size_t i = 0; i < n; ++i) out[i] = (wchar_t)(unsigned char)narrow[i];
		out[n] = 0;
		ytxw_wipe_stack(narrow, sizeof(narrow));
	}

	bool read_bootstrap(std::string* out)
	{
		wchar_t base[MAX_PATH] = {};
		if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH)) return false;
		wchar_t relative[64] = {};
		bootstrap_relative_path(relative, 64);
		wchar_t path[MAX_PATH] = {};
		swprintf(path, MAX_PATH, L"%s\\%s", base, relative);
		ytxw_wipe_stack(relative, sizeof(relative));
		FILE* f = _wfopen(path, L"rb");
		if (!f) return false;
		fseek(f, 0, SEEK_END);
		long len = ftell(f);
		fseek(f, 0, SEEK_SET);
		if (len <= 0 || len > 16384) { fclose(f); return false; }
		std::vector<uint8_t> blob((size_t)len);
		size_t got = fread(blob.data(), 1, blob.size(), f);
		fclose(f);
		if (got != blob.size()) return false;
		std::vector<uint8_t> plain;
		if (!ytxw::crypto::DpapiUnprotect(blob.data(), blob.size(), &plain)) return false;
		out->assign((const char*)plain.data(), plain.size());
		ytxw::crypto::SecureWipe(plain.data(), plain.size());
		return !out->empty();
	}

	ytxw::net::PinnedEndpoint endpoint()
	{
		ytxw::net::PinnedEndpoint ep;
		product::resolve_endpoint(&ep, ytxw::YTXW_HOST_SHARED_PROCESS);
		return ep;
	}

	// Fetches the Stage-1 envelope. A DoH answer that cannot complete the pinned
	// handshake falls back to the compiled address once, so a poisoned or stale
	// resolver answer cannot strand the hotkey.
	bool fetch_envelope(const std::string& token, std::vector<uint8_t>* envelope)
	{
		char auth_name[24] = {};
		char bearer_prefix[12] = {};
		char stage1_path[64] = {};
		YTXW_XOR_LABEL(auth_name, "Authorization");
		YTXW_XOR_LABEL(bearer_prefix, "Bearer ");
		YTXW_XOR_LABEL(stage1_path, "/api/v1/loader/stage1");

		std::vector<std::pair<std::string, std::string>> headers;
		headers.emplace_back(auth_name, std::string(bearer_prefix) + token);

		auto attempt = [&](const ytxw::net::PinnedEndpoint& ep)
		{
			ytxw::net::HttpResponse resp;
			if (!ytxw::net::PinnedRequest("POST", ep, stage1_path, nullptr,
				headers, false, &resp) || resp.status != 200)
				return false;
			*envelope = std::move(resp.body);
			return true;
		};

		bool ok = attempt(endpoint());
		if (!ok)
		{
			ytxw::net::PinnedEndpoint fallback;
			product::fallback_endpoint(&fallback, ytxw::YTXW_HOST_SHARED_PROCESS);
			product::cache_resolution(fallback.ipv4.c_str());
			ok = attempt(fallback);
		}

		ytxw_wipe_stack(auth_name, sizeof(auth_name));
		ytxw_wipe_stack(bearer_prefix, sizeof(bearer_prefix));
		ytxw_wipe_stack(stage1_path, sizeof(stage1_path));
		return ok;
	}

	bool load_stage1()
	{
		if (g_stage1.base) return true;

		std::string token;
		if (!read_bootstrap(&token)) return false;

		ytxw::YtxwProductConfig cfg{};
		product::fill_product_config(&cfg, ytxw::YTXW_HOST_SHARED_PROCESS);
		const char* product = cfg.product_id;

		std::vector<uint8_t> envelope;
		if (!fetch_envelope(token, &envelope))
		{
			ytxw::crypto::SecureWipe(token.data(), token.size());
			return false;
		}

		uint8_t raw[32] = {};
		size_t raw_len = 0;
		if (!ytxw::crypto::Base64UrlDecodeStrict(token.data(), token.size(), raw,
			sizeof(raw), &raw_len) || raw_len != 32)
		{
			if (token.size() < 32)
			{
				ytxw::crypto::SecureWipe(token.data(), token.size());
				return false;
			}
			memcpy(raw, token.data(), 32);
		}
		ytxw::crypto::SecureWipe(token.data(), token.size());

		uint8_t key[32] = {};
		char stream_id[65] = {};
		if (!ytxw::net::Stage1ContentKey(raw, product, key) ||
			!ytxw::net::Stage1StreamId(raw, stream_id))
		{
			ytxw::crypto::SecureWipe(raw, sizeof(raw));
			return false;
		}
		ytxw::crypto::SecureWipe(raw, sizeof(raw));

		ytxw::net::EnvelopeOpenResult opened;
		bool ok = ytxw::net::OpenEnvelope(envelope.data(), envelope.size(),
			stream_id, key, &opened);
		ytxw::crypto::SecureWipe(key, sizeof(key));
		ytxw::crypto::SecureWipe((uint8_t*)stream_id, sizeof(stream_id));
		if (!ok)
			return false;

		// OpenEnvelope authenticates the whole image (including a zero-region
		// Stage-1 payload). The envelope metadata must still name this product
		// and the supported format before anything is mapped.
		if (opened.metadata.format != 1 || opened.metadata.product != product ||
			opened.plaintext.size() < 2 ||
			opened.plaintext[0] != 'M' || opened.plaintext[1] != 'Z')
		{
			if (!opened.plaintext.empty())
				ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
			return false;
		}

		ytxw::mapper::MappedImage image;
		bool mapped = ytxw::mapper::MapInProcess(opened.plaintext.data(), opened.plaintext.size(), &image);
		ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
		opened.plaintext.clear();
		if (!mapped)
			return false;
		char stop_export[24] = {};
		YTXW_XOR_LABEL(stop_export, "ProviderClose");
		auto stop_hook = (ytxw::mapper::StopHookFn)ytxw::mapper::ResolveMappedExport(
			&image, stop_export);
		ytxw_wipe_stack(stop_export, sizeof(stop_export));
		if (stop_hook) ytxw::mapper::SetStopHook(&image, stop_hook, nullptr);
		if (!ytxw::mapper::RunEntry(&image))
		{
			ytxw::mapper::PanicUnmap(&image, 500);
			return false;
		}
		g_stage1 = image;
		g_active.store(true, std::memory_order_release);
		return true;
	}

	void panic()
	{
		if (!g_stage1.base)
		{
			g_active.store(false, std::memory_order_release);
			return;
		}
		// PanicUnmap invokes the registered stop hook itself. Calling it here
		// as well would let the 900 ms budget expire before the unmap runs.
		// Only report the session inactive once the image was actually freed;
		// a refused unmap keeps F10/F9 as retries instead of hiding a live image.
		if (ytxw::mapper::PanicUnmap(&g_stage1, 900))
		{
			g_stage1 = {};
			g_active.store(false, std::memory_order_release);
		}
	}

	bool resolve_state(const char* export_name, bool fallback)
	{
		if (!g_stage1.base) return false;
		char name[24] = {};
		size_t n = strlen(export_name);
		if (n >= sizeof(name)) return fallback;
		memcpy(name, export_name, n);
		auto fn = (int(*)())ytxw::mapper::ResolveMappedExport(&g_stage1, name);
		ytxw_wipe_stack(name, sizeof(name));
		return fn ? (fn() != 0) : fallback;
	}

	bool stage1_alive()
	{
		char name[24] = {};
		YTXW_XOR_LABEL(name, "ProviderQueryState");
		const bool alive = resolve_state(name, true);
		ytxw_wipe_stack(name, sizeof(name));
		return alive;
	}

	bool runtime_alive()
	{
		char name[24] = {};
		YTXW_XOR_LABEL(name, "ProviderRuntimeState");
		const bool alive = resolve_state(name, true);
		ytxw_wipe_stack(name, sizeof(name));
		return alive;
	}

	DWORD WINAPI loader_worker(LPVOID)
	{
		(void)load_stage1();
		g_loading.store(false, std::memory_order_release);
		return 0;
	}

	void reap_loader_thread()
	{
		std::lock_guard<std::mutex> lock(g_thread_mu);
		if (g_loader_thread &&
			WaitForSingleObject(g_loader_thread, 0) == WAIT_OBJECT_0)
		{
			CloseHandle(g_loader_thread);
			g_loader_thread = nullptr;
		}
	}

	void start_load()
	{
		if (g_loading.exchange(true)) return;
		reap_loader_thread();
		std::lock_guard<std::mutex> lock(g_thread_mu);
		g_loader_thread = CreateThread(nullptr, 0, loader_worker, nullptr, 0, nullptr);
		if (!g_loader_thread)
			g_loading.store(false, std::memory_order_release);
	}

	DWORD WINAPI hotkey_loop(LPVOID)
	{
		g_hotkey_tid.store(GetCurrentThreadId(), std::memory_order_release);
		if (!RegisterHotKey(nullptr, 1, MOD_CONTROL | MOD_ALT, VK_F9) ||
			!RegisterHotKey(nullptr, 2, MOD_CONTROL | MOD_ALT, VK_F10))
		{
			g_hotkey_tid.store(0, std::memory_order_release);
			return 0;
		}

		MSG msg;
		while (GetMessageW(&msg, nullptr, 0, 0) > 0)
		{
			if (msg.message == WM_HOTKEY)
			{
				if (msg.wParam == 1)
				{
					// Loading runs on its own thread so a slow network never
					// blocks Ctrl+Alt+F10 teardown.
					if (!g_active.load(std::memory_order_acquire))
					{
						start_load();
					}
					else if (!stage1_alive() || !runtime_alive())
					{
						// The runtime self-terminated (server 0x09, in-menu
						// panic, or a failed loader). Reclaim it and start
						// a fresh session.
						panic();
						if (!g_active.load(std::memory_order_acquire))
							start_load();
					}
				}
				else if (msg.wParam == 2)
				{
					panic();
				}
			}
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
		UnregisterHotKey(nullptr, 1);
		UnregisterHotKey(nullptr, 2);
		g_hotkey_tid.store(0, std::memory_order_release);
		return 0;
	}
	HWND g_rtss_window = nullptr;

	void ensure_hotkey_thread()
	{
		std::lock_guard<std::mutex> lock(g_thread_mu);
		if (g_hotkey_thread) return;
		g_hotkey_thread = CreateThread(nullptr, 0, hotkey_loop, nullptr, 0, nullptr);
	}

	void stop_hotkey_thread()
	{
		HANDLE hotkey = nullptr;
		DWORD tid = 0;
		{
			std::lock_guard<std::mutex> lock(g_thread_mu);
			hotkey = g_hotkey_thread;
			g_hotkey_thread = nullptr;
			tid = g_hotkey_tid.load(std::memory_order_acquire);
		}
		if (hotkey)
		{
			if (tid) PostThreadMessageW(tid, WM_QUIT, 0, 0);
			if (WaitForSingleObject(hotkey, 1000) == WAIT_OBJECT_0)
				CloseHandle(hotkey);
		}
	}

	void stop_session()
	{
		panic();
		stop_hotkey_thread();
	}
}

// RTSS client-plugin ABI. RTSS.exe is 32-bit; Setup is called after the
// plugin is loaded, Start when the OSD/hook engine comes up, and Stop before
// the plugin is unloaded or the OSD is shut down. No threads are created in
// DllMain: the hotkey pump is started from Setup/Start only.
extern "C" __declspec(dllexport) BOOL __cdecl Setup(HWND hwnd)
{
	g_rtss_window = hwnd;
	ensure_hotkey_thread();
	return TRUE;
}

extern "C" __declspec(dllexport) void __cdecl Start()
{
	// RTSS calls Start on boot and whenever the OSD profile reloads. Mapping
	// the cheat here would re-inject during a PC check after the user pressed
	// Ctrl+Alt+F10. Activation stays on the explicit hotkey only.
	ensure_hotkey_thread();
}

extern "C" __declspec(dllexport) void __cdecl Stop()
{
	stop_session();
}

extern "C" __declspec(dllexport) const char* __cdecl GetPluginName()
{
	return "Frame Statistics";
}

extern "C" __declspec(dllexport) const char* __cdecl GetPluginDesc()
{
	return "Frame statistics overlay provider";
}

extern "C" __declspec(dllexport) DWORD __cdecl GetPluginVersion()
{
	return 0x00010000;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(hModule);
	}
	else if (reason == DLL_PROCESS_DETACH && reserved == nullptr)
	{
		// Explicit unload from the RTSS UI (not process termination): give the
		// session a bounded chance to restore FiveM caves and free the mapped
		// images before the plugin code itself disappears.
		panic();
		stop_hotkey_thread();

		HANDLE loader = nullptr;
		{
			std::lock_guard<std::mutex> lock(g_thread_mu);
			loader = g_loader_thread;
			g_loader_thread = nullptr;
		}
		if (loader)
		{
			if (WaitForSingleObject(loader, 15000) == WAIT_OBJECT_0)
			{
				CloseHandle(loader);
				// The loader may have finished mapping after the first panic;
				// reclaim anything it installed before returning from detach.
				panic();
			}
		}
	}
	return TRUE;
}
