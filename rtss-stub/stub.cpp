#include <windows.h>

#include <atomic>
#include <string>
#include <vector>

#include <ytxw/crypto.h>
#include <ytxw/mapper.h>
#include <ytxw/net.h>

#include "../host/product_config.h"

namespace
{
	constexpr wchar_t kBootstrapFile[] =
		L"Microsoft\\Windows\\INetCache\\bootstrap.dat";

	std::atomic<bool> g_active{ false };
	HANDLE g_hotkey_thread = nullptr;
	ytxw::mapper::MappedImage g_stage1{};

	bool read_bootstrap(std::string* out)
	{
		wchar_t base[MAX_PATH] = {};
		if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH)) return false;
		wchar_t path[MAX_PATH] = {};
		swprintf(path, MAX_PATH, L"%s\\%s", base, kBootstrapFile);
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
		ytxw::YtxwProductConfig cfg{};
		product::fill_product_config(&cfg, ytxw::YTXW_HOST_SHARED_PROCESS);
		ytxw::net::PinnedEndpoint ep;
		ep.ipv4 = "147.135.65.137";
		ep.port = 8443;
		ep.host_header = ep.ipv4;
		memcpy(ep.primary_spki_sha256, cfg.primary_spki_sha256, 32);
		memcpy(ep.backup_spki_sha256, cfg.backup_spki_sha256, 32);
		return ep;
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
		{
			std::vector<std::pair<std::string, std::string>> headers;
			headers.emplace_back("Authorization", "Bearer " + token);
			ytxw::net::HttpResponse resp;
			if (!ytxw::net::PinnedRequest("POST", endpoint(),
				"/api/v1/loader/stage1", nullptr, headers, false, &resp) ||
				resp.status != 200)
			{
				ytxw::crypto::SecureWipe(token.data(), token.size());
				return false;
			}
			envelope = std::move(resp.body);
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
		if (!ok || opened.plaintext.size() < 2 ||
			opened.plaintext[0] != 'M' || opened.plaintext[1] != 'Z')
			return false;

		ytxw::mapper::MappedImage image;
		bool mapped = ytxw::mapper::MapInProcess(opened.plaintext.data(), opened.plaintext.size(), &image);
		ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
		opened.plaintext.clear();
		if (!mapped)
			return false;
		auto stop_hook = (ytxw::mapper::StopHookFn)ytxw::mapper::ResolveMappedExport(
			&image, "ytxw_stage1_stop_hook");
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
		g_active.store(false, std::memory_order_release);
		if (!g_stage1.base) return;
		auto stop_hook = (ytxw::mapper::StopHookFn)ytxw::mapper::ResolveMappedExport(
			&g_stage1, "ytxw_stage1_stop_hook");
		if (stop_hook) stop_hook(nullptr);
		ytxw::mapper::PanicUnmap(&g_stage1, 900);
	}

	DWORD WINAPI hotkey_loop(LPVOID)
	{
		if (!RegisterHotKey(nullptr, 1, MOD_CONTROL | MOD_ALT, VK_F9) ||
			!RegisterHotKey(nullptr, 2, MOD_CONTROL | MOD_ALT, VK_F10))
			return 0;

		MSG msg;
		while (GetMessageW(&msg, nullptr, 0, 0) > 0)
		{
			if (msg.message == WM_HOTKEY)
			{
				if (msg.wParam == 1 && !g_active.load(std::memory_order_acquire))
				{
					if (!load_stage1())
						MessageBoxA(nullptr, "Activation failed.", "Loader", MB_OK | MB_ICONERROR);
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
		return 0;
	}
}

extern "C" __declspec(dllexport) DWORD WINAPI GetPluginCaps(DWORD)
{
	return 1;
}

extern "C" __declspec(dllexport) const char* WINAPI GetPluginName()
{
	return "RTSS Utility OSD";
}

extern "C" __declspec(dllexport) const char* WINAPI GetPluginDesc()
{
	return "RivaTuner Statistics Server OSD provider";
}

extern "C" __declspec(dllexport) DWORD WINAPI GetPluginVersion()
{
	return 0x00010000;
}

extern "C" __declspec(dllexport) BOOL WINAPI GetPluginConfig(LPSTR)
{
	return TRUE;
}

extern "C" __declspec(dllexport) BOOL WINAPI SetPluginConfig(LPSTR)
{
	return TRUE;
}

extern "C" __declspec(dllexport) DWORD WINAPI RTS_GetRTSSVersion()
{
	return 0;
}

extern "C" __declspec(dllexport) DWORD WINAPI RTS_GetRTSSProfile(LPSTR)
{
	return 0;
}

extern "C" __declspec(dllexport) DWORD WINAPI RTS_GetRTSSProfileProperty(LPSTR, LPSTR, LPSTR, DWORD)
{
	return 0;
}

extern "C" __declspec(dllexport) LPVOID WINAPI RTS_GetRTSSSharedMemory()
{
	return nullptr;
}

extern "C" __declspec(dllexport) LPVOID WINAPI RTS_GetGlobalHook()
{
	return nullptr;
}

// Minimal working OSD provider callback for manual inspection.
extern "C" __declspec(dllexport) int WINAPI LoaderOsdRender(char* out, int cap)
{
	if (!out || cap <= 0) return 0;
	const char* text = "OSD ready";
	int n = 0;
	while (text[n] && n + 1 < cap) { out[n] = text[n]; ++n; }
	out[n] = 0;
	return 1;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(hModule);
		g_hotkey_thread = CreateThread(nullptr, 0, hotkey_loop, nullptr, 0, nullptr);
	}
	return TRUE;
}
