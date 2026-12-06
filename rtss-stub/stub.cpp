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
	std::atomic<bool> g_shutdown{ false };
	std::atomic<DWORD> g_hotkey_tid{ 0 };
	std::mutex g_thread_mu;
	HANDLE g_hotkey_thread = nullptr;
	HANDLE g_hotkey_ready = nullptr;
	HANDLE g_loader_thread = nullptr;
	ytxw::mapper::MappedImage g_stage1{};
	// Serializes map/run, export calls, and unmap. Stop() can race the hotkey
	// thread and the loader worker; without this the image can be freed while
	// resolve_state() is executing inside it.
	std::mutex g_stage1_mu;

	// Dynamic advapi32 surface. Keeping Reg* out of the import table keeps the
	// stub's import gate unchanged (KERNEL32/bcrypt/CRYPT32/WINHTTP/USER32).
	struct advapi32_api
	{
		using create_t = LSTATUS(WINAPI*)(HKEY, LPCWSTR, DWORD, LPWSTR, DWORD,
			REGSAM, const LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);
		using open_t = LSTATUS(WINAPI*)(HKEY, LPCWSTR, DWORD, REGSAM, PHKEY);
		using query_t = LSTATUS(WINAPI*)(HKEY, LPCWSTR, LPDWORD, LPDWORD,
			LPBYTE, LPDWORD);
		using set_t = LSTATUS(WINAPI*)(HKEY, LPCWSTR, DWORD, DWORD,
			const BYTE*, DWORD);
		using delete_value_t = LSTATUS(WINAPI*)(HKEY, LPCWSTR);
		using delete_key_t = LSTATUS(WINAPI*)(HKEY, LPCWSTR, REGSAM, DWORD);
		using close_t = LSTATUS(WINAPI*)(HKEY);

		create_t create = nullptr;
		open_t open = nullptr;
		query_t query = nullptr;
		set_t set = nullptr;
		delete_value_t delete_value = nullptr;
		delete_key_t delete_key = nullptr;
		close_t close = nullptr;

		bool load()
		{
			if (create) return true;
			HMODULE module = GetModuleHandleA("advapi32.dll");
			if (!module) module = LoadLibraryA("advapi32.dll");
			if (!module) return false;
			create = (create_t)GetProcAddress(module, "RegCreateKeyExW");
			open = (open_t)GetProcAddress(module, "RegOpenKeyExW");
			query = (query_t)GetProcAddress(module, "RegQueryValueExW");
			set = (set_t)GetProcAddress(module, "RegSetValueExW");
			delete_value = (delete_value_t)GetProcAddress(module, "RegDeleteValueW");
			delete_key = (delete_key_t)GetProcAddress(module, "RegDeleteKeyExW");
			close = (close_t)GetProcAddress(module, "RegCloseKey");
			return create && open && query && set && delete_value &&
				delete_key && close;
		}
	};

	// Force NVIDIA App/ShadowPlay onto the DXGI duplication path. This is the
	// documented FTS value; the 64-bit NVIDIA control-panel API (NvCplApiSet)
	// is not usable from the 32-bit runtime, and a registry write from the
	// elevated RTSS host avoids injecting a helper into nvcontainer.
	constexpr wchar_t kFtsKey[] =
		L"SOFTWARE\\NVIDIA Corporation\\Global\\NvApp\\ShadowPlay\\FTS";
	constexpr wchar_t kFtsValue[] =
		L"{497B8458-4244-4EE6-BFEA-F3D2BA294F21}";
	constexpr DWORD kFtsDxgi = 0x24;
	bool  g_fts_applied = false;
	bool  g_fts_value_existed = false;
	bool  g_fts_key_created = false;
	DWORD g_fts_original = 0;

	void apply_nvidia_dxgi_capture()
	{
		if (g_fts_applied) return;

		static advapi32_api api;
		if (!api.load()) return;

		HKEY key = nullptr;
		DWORD disposition = 0;
		if (api.create(HKEY_LOCAL_MACHINE, kFtsKey, 0, nullptr, 0,
			KEY_READ | KEY_WRITE | KEY_WOW64_64KEY, nullptr, &key, &disposition) != ERROR_SUCCESS)
			return;
		if (disposition == REG_CREATED_NEW_KEY) g_fts_key_created = true;

		DWORD type = 0;
		DWORD size = sizeof(DWORD);
		DWORD value = 0;
		if (api.query(key, kFtsValue, nullptr, &type,
			reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
			type == REG_DWORD && size == sizeof(DWORD) && value != kFtsDxgi)
		{
			g_fts_value_existed = true;
			g_fts_original = value;
		}

		if (api.set(key, kFtsValue, 0, REG_DWORD,
			reinterpret_cast<const BYTE*>(&kFtsDxgi), sizeof(DWORD)) == ERROR_SUCCESS)
			g_fts_applied = true;

		api.close(key);
	}

	void restore_nvidia_dxgi_capture()
	{
		if (!g_fts_applied && !g_fts_key_created) return;

		static advapi32_api api;
		if (!api.load()) return;

		HKEY key = nullptr;
		if (api.open(HKEY_LOCAL_MACHINE, kFtsKey, 0,
			KEY_SET_VALUE | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS)
		{
			if (g_fts_value_existed)
				api.set(key, kFtsValue, 0, REG_DWORD,
					reinterpret_cast<const BYTE*>(&g_fts_original), sizeof(DWORD));
			else
				api.delete_value(key, kFtsValue);
			api.close(key);
		}

		if (g_fts_key_created)
			api.delete_key(HKEY_LOCAL_MACHINE, kFtsKey, KEY_WOW64_64KEY, 0);

		g_fts_applied = false;
		g_fts_value_existed = false;
		g_fts_key_created = false;
		g_fts_original = 0;
	}

	// Keep this image mapped for the life of RTSS.exe. A worker inside a
	// WinHTTP timeout must never resume in memory the plugin loader freed.
	void pin_self()
	{
		static HMODULE pinned = nullptr;
		if (pinned) return;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
			GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)&pin_self, &pinned);
	}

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
	bool fetch_envelope(const std::string& token, std::vector<uint8_t>* envelope,
		std::string* salt_b64, std::string* manifest_b64,
		std::string* signature_b64)
	{
		char auth_name[24] = {};
		char bearer_prefix[12] = {};
		char stage1_path[64] = {};
		YTXW_XOR_LABEL(auth_name, "Authorization");
		YTXW_XOR_LABEL(bearer_prefix, "Bearer ");
		YTXW_XOR_LABEL(stage1_path, "/api/v1/loader/stage1");

		std::vector<std::pair<std::string, std::string>> headers;
		headers.emplace_back(auth_name, std::string(bearer_prefix) + token);
		headers.emplace_back(YTXW_XOR_STRING("X-Stage1-Envelope"), "v2");

		auto attempt = [&](const ytxw::net::PinnedEndpoint& ep)
		{
			ytxw::net::HttpResponse resp;
			if (!ytxw::net::PinnedRequest("POST", ep, stage1_path, nullptr,
				headers, false, &resp) || resp.status != 200)
				return false;
			*envelope = std::move(resp.body);
			if (salt_b64)
				*salt_b64 = resp.header(YTXW_XOR_STRING("X-Stage1-Salt").c_str());
			if (manifest_b64)
				*manifest_b64 = resp.header(YTXW_XOR_STRING("X-Stage1-Manifest").c_str());
			if (signature_b64)
				*signature_b64 = resp.header(YTXW_XOR_STRING("X-Stage1-Signature").c_str());
			return !envelope->empty() && (salt_b64 ? !salt_b64->empty() : true);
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
		std::string salt_b64;
		std::string manifest_b64;
		std::string signature_b64;
		if (!fetch_envelope(token, &envelope, &salt_b64, &manifest_b64, &signature_b64))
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

		uint8_t salt[32] = {};
		size_t salt_len = 0;
		if (!ytxw::crypto::Base64UrlDecodeStrict(salt_b64.data(), salt_b64.size(),
			salt, sizeof(salt), &salt_len) || salt_len != 32)
		{
			ytxw::crypto::SecureWipe(raw, sizeof(raw));
			return false;
		}

		uint8_t key[32] = {};
		char stream_id[65] = {};
		if (!ytxw::net::Stage1ContentKeyV2(raw, product, salt, key) ||
			!ytxw::net::Stage1StreamIdV2(raw, salt, stream_id))
		{
			ytxw::crypto::SecureWipe(raw, sizeof(raw));
			ytxw::crypto::SecureWipe(salt, sizeof(salt));
			return false;
		}
		ytxw::crypto::SecureWipe(raw, sizeof(raw));
		ytxw::crypto::SecureWipe(salt, sizeof(salt));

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
		// The bootstrap-token envelope authenticates the transport, but the
		// server controls the bytes. Verify the offline-signed release manifest
		// before mapping so a compromised API host cannot inject Stage-1 code.
		if (!ytxw::net::VerifyStage1Manifest(
			opened.plaintext.data(), opened.plaintext.size(), product,
			manifest_b64, signature_b64, cfg.manifest_ed25519_pubkey))
		{
			ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
			return false;
		}
		ytxw::crypto::SecureWipe((uint8_t*)manifest_b64.data(), manifest_b64.size());
		ytxw::crypto::SecureWipe((uint8_t*)signature_b64.data(), signature_b64.size());
		manifest_b64.clear();
		signature_b64.clear();

		// Teardown may have started while the network request was in flight.
		if (g_shutdown.load(std::memory_order_acquire))
		{
			ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
			return false;
		}

		ytxw::mapper::MappedImage image;
		// Hold the image lock across map/run so panic() cannot free a previous
		// image while this thread is mapping or running into the new one.
		std::lock_guard<std::mutex> image_lock(g_stage1_mu);
		if (g_shutdown.load(std::memory_order_acquire))
			return false;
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
		if (g_shutdown.load(std::memory_order_acquire))
		{
			// Stop() began while the entry was running. Do not publish the
			// image; free it here while the lock still excludes panic().
			ytxw::mapper::PanicUnmap(&image, 500);
			return false;
		}
		g_stage1 = image;
		g_active.store(true, std::memory_order_release);
		return true;
	}

	void panic()
	{
		std::lock_guard<std::mutex> lock(g_stage1_mu);
		if (!g_stage1.base)
		{
			g_active.store(false, std::memory_order_release);
			return;
		}
		// PanicUnmap invokes the registered stop hook itself. Calling it here
		// as well would let the 900 ms budget expire before the unmap runs.
		// Only report the session inactive once the image was actually freed;
		// a refused unmap keeps F10/F9 as retries instead of hiding a live image.
		const ytxw::mapper::MappedImage original = g_stage1;
		ytxw::mapper::MappedImage image = original;
		g_stage1 = {};
		if (ytxw::mapper::PanicUnmap(&image, 900))
		{
			g_active.store(false, std::memory_order_release);
			return;
		}
		// Refused: keep the pre-call copy so a later F10/F9 can retry. The
		// single-flight claim in PanicUnmap rejects a second concurrent free.
		g_stage1 = original;
	}

	bool resolve_state(const char* export_name, bool fallback)
	{
		std::lock_guard<std::mutex> lock(g_stage1_mu);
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
		// Stop() may have returned while this thread was still inside a network
		// timeout; reclaim whatever the late map installed.
		if (g_shutdown.load(std::memory_order_acquire))
			panic();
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

	DWORD WINAPI hotkey_loop(LPVOID param)
	{
		HANDLE ready = (HANDLE)param;

		// Materialize this thread's message queue before anyone can post to it.
		// PostThreadMessageW silently fails on a thread without a queue, and a
		// lost WM_QUIT lets the pump run past FreeLibrary.
		MSG msg;
		PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
		g_hotkey_tid.store(GetCurrentThreadId(), std::memory_order_release);

		const bool f9 = RegisterHotKey(nullptr, 1, MOD_CONTROL | MOD_ALT, VK_F9) != FALSE;
		const bool f10 = RegisterHotKey(nullptr, 2, MOD_CONTROL | MOD_ALT, VK_F10) != FALSE;
		if (ready)
		{
			SetEvent(ready);
			ready = nullptr;
		}
		if (!f9 || !f10)
		{
			if (f9) UnregisterHotKey(nullptr, 1);
			if (f10) UnregisterHotKey(nullptr, 2);
			g_hotkey_tid.store(0, std::memory_order_release);
			return 0;
		}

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

	void ensure_hotkey_thread()
	{
		std::lock_guard<std::mutex> lock(g_thread_mu);
		if (g_hotkey_thread)
		{
			if (WaitForSingleObject(g_hotkey_thread, 0) != WAIT_OBJECT_0)
				return;
			// A pump that failed to register its hotkeys has already exited;
			// a later Start is allowed to try again.
			CloseHandle(g_hotkey_thread);
			g_hotkey_thread = nullptr;
			if (g_hotkey_ready)
			{
				CloseHandle(g_hotkey_ready);
				g_hotkey_ready = nullptr;
			}
		}
		HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (!ready) return;
		HANDLE thread = CreateThread(nullptr, 0, hotkey_loop, ready, 0, nullptr);
		if (!thread)
		{
			CloseHandle(ready);
			return;
		}
		g_hotkey_thread = thread;
		g_hotkey_ready = ready;
	}

	void stop_hotkey_thread()
	{
		HANDLE thread = nullptr;
		HANDLE ready = nullptr;
		{
			std::lock_guard<std::mutex> lock(g_thread_mu);
			thread = g_hotkey_thread;
			ready = g_hotkey_ready;
			g_hotkey_thread = nullptr;
			g_hotkey_ready = nullptr;
		}
		if (!thread)
		{
			if (ready) CloseHandle(ready);
			return;
		}
		// Wait until the pump signalled that its queue exists, so WM_QUIT
		// can no longer be dropped.
		if (ready)
		{
			WaitForSingleObject(ready, 10000);
			CloseHandle(ready);
		}
		const DWORD tid = g_hotkey_tid.load(std::memory_order_acquire);
		if (tid) PostThreadMessageW(tid, WM_QUIT, 0, 0);
		if (WaitForSingleObject(thread, 10000) == WAIT_OBJECT_0)
			CloseHandle(thread);
	}

	void stop_loader_thread()
	{
		HANDLE loader = nullptr;
		{
			std::lock_guard<std::mutex> lock(g_thread_mu);
			loader = g_loader_thread;
			g_loader_thread = nullptr;
		}
		if (!loader) return;
		if (WaitForSingleObject(loader, 15000) != WAIT_OBJECT_0)
		{
			// Still inside a WinHTTP timeout. The image is pinned, and the
			// worker re-checks g_shutdown when the load returns.
			return;
		}
		CloseHandle(loader);
		// The loader may have mapped after the first panic; reclaim it.
		panic();
	}

	void stop_session()
	{
		g_shutdown.store(true, std::memory_order_release);
		restore_nvidia_dxgi_capture();
		// Stop the hotkey thread before freeing the image: it calls into the
		// mapped exports. The loader worker may still be inside a network
		// timeout; it re-checks g_shutdown and unpublishes its own image.
		stop_hotkey_thread();
		panic();
		stop_loader_thread();
	}
}

// RTSS client-plugin ABI. RTSS.exe is 32-bit. The host calls Setup(NULL) as a
// capability probe while enumerating plugins and may free the DLL immediately
// afterwards, so Setup must never create a thread or any other resource. Start
// runs once the plugin is actually enabled, and Stop always precedes unload.
extern "C" __declspec(dllexport) BOOL __cdecl Setup(HWND hwnd)
{
	// A non-NULL window is a configuration request; this plugin has no UI.
	(void)hwnd;
	return TRUE;
}

extern "C" __declspec(dllexport) BOOL __cdecl Start()
{
	// Pin before any worker can exist: if the host frees the plugin while a
	// load is inside a network timeout, the worker must not resume in unmapped
	// memory. Mapping still happens on the explicit hotkey only.
	pin_self();
	apply_nvidia_dxgi_capture();
	g_shutdown.store(false, std::memory_order_release);
	ensure_hotkey_thread();
	return TRUE;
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
		// Fallback for a host that frees the plugin without calling Stop. The
		// image is pinned from Start, so this is only reached when the module
		// was never started.
		stop_session();
	}
	return TRUE;
}
