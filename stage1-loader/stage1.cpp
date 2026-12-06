#include <windows.h>

#include <atomic>
#include <mutex>
#include <string>

#include <ytxw/config.h>
#include <ytxw/crypto.h>
#include <ytxw/mapper.h>
#include <ytxw/runtime_api.h>
#include <ytxw/seed_xor.h>

#include "loader_flow.h"

namespace
{
	std::atomic<bool> g_cancel{ false };
	std::atomic<bool> g_started{ false };
	std::atomic<bool> g_notice_shown{ false };
	std::atomic<bool> g_delivery_active{ false };
	std::atomic<bool> g_delivery_stopped{ true };
	std::mutex g_thread_mu;
	std::mutex g_delivery_mu;
	HANDLE g_thread = nullptr;
	HANDLE g_stop_event = nullptr;
	host::Delivery g_delivery{};
	std::string g_last_error;

	// Force NVIDIA App/ShadowPlay onto DXGI duplication. The provider is
	// mapped into the elevated RTSS process, so this is the right place for
	// the HKLM write; the game-side runtime cannot write the 64-bit view.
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

		HKEY key = nullptr;
		DWORD disposition = 0;
		if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, kFtsKey, 0, nullptr, 0,
			KEY_READ | KEY_WRITE | KEY_WOW64_64KEY, nullptr, &key, &disposition) != ERROR_SUCCESS)
			return;
		if (disposition == REG_CREATED_NEW_KEY) g_fts_key_created = true;

		DWORD type = 0;
		DWORD size = sizeof(DWORD);
		DWORD value = 0;
		if (RegQueryValueExW(key, kFtsValue, nullptr, &type,
			reinterpret_cast<BYTE*>(&value), &size) == ERROR_SUCCESS &&
			type == REG_DWORD && size == sizeof(DWORD) && value != kFtsDxgi)
		{
			g_fts_value_existed = true;
			g_fts_original = value;
		}

		if (RegSetValueExW(key, kFtsValue, 0, REG_DWORD,
			reinterpret_cast<const BYTE*>(&kFtsDxgi), sizeof(DWORD)) == ERROR_SUCCESS)
			g_fts_applied = true;

		RegCloseKey(key);
	}

	void restore_nvidia_dxgi_capture()
	{
		if (!g_fts_applied && !g_fts_key_created) return;

		HKEY key = nullptr;
		if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kFtsKey, 0,
			KEY_SET_VALUE | KEY_WOW64_64KEY, &key) == ERROR_SUCCESS)
		{
			if (g_fts_value_existed)
				RegSetValueExW(key, kFtsValue, 0, REG_DWORD,
					reinterpret_cast<const BYTE*>(&g_fts_original), sizeof(DWORD));
			else
				RegDeleteValueW(key, kFtsValue);
			RegCloseKey(key);
		}

		if (g_fts_key_created)
			RegDeleteKeyExW(HKEY_LOCAL_MACHINE, kFtsKey, KEY_WOW64_64KEY, 0);

		g_fts_applied = false;
		g_fts_value_existed = false;
		g_fts_key_created = false;
		g_fts_original = 0;
	}

	void copy_to_clipboard(const std::string& text)
	{
		if (text.empty()) return;
		if (!OpenClipboard(nullptr)) return;
		EmptyClipboard();
		HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
		if (mem)
		{
			void* dst = GlobalLock(mem);
			if (dst)
			{
				memcpy(dst, text.c_str(), text.size() + 1);
				GlobalUnlock(mem);
				if (!SetClipboardData(CF_TEXT, mem)) GlobalFree(mem);
			}
			else
			{
				GlobalFree(mem);
			}
		}
		CloseClipboard();
	}

	void append_code_query(std::string* url, const std::string& code)
	{
		if (!url || code.empty()) return;
		url->push_back(url->find('?') == std::string::npos ? '?' : '&');
		*url += "code=";
		*url += code;
	}

	// Called by the delivery flow when a device-code sign-in is required. The
	// code lands on the clipboard and the approval page opens pre-filled; no
	// dialog is ever created inside RTSS.exe.
	void notify(const std::string& text)
	{
		const std::string marker = "Code: ";
		size_t code_pos = text.find(marker);
		if (code_pos == std::string::npos) return;

		bool expected = false;
		if (!g_notice_shown.compare_exchange_strong(expected, true)) return;

		std::string code = text.substr(code_pos + marker.size());
		const size_t end = code.find('\n');
		if (end != std::string::npos) code.resize(end);
		while (!code.empty() && (code.back() == ' ' || code.back() == '\r'))
			code.pop_back();

		std::string url;
		const std::string open_marker = "Open ";
		if (text.rfind(open_marker, 0) == 0)
		{
			const size_t url_end = text.find('\n', open_marker.size());
			url = text.substr(open_marker.size(),
				url_end == std::string::npos ? std::string::npos : url_end - open_marker.size());
			while (!url.empty() && (url.back() == ' ' || url.back() == '\r'))
				url.pop_back();
			append_code_query(&url, code);
			if (host::SafeHttpsUrl(url))
				host::OpenApprovalUrl(url);
		}

		copy_to_clipboard(code);
		ytxw::crypto::SecureWipe(code.data(), code.size());
		ytxw::crypto::SecureWipe(url.data(), url.size());
	}

	DWORD WINAPI run_loader(LPVOID)
	{
		apply_nvidia_dxgi_capture();
		host::Delivery delivery;
		std::string error;
		if (!host::RunDelivery(ytxw::YTXW_HOST_SHARED_PROCESS, &g_cancel, &notify,
			&delivery, &error))
		{
			restore_nvidia_dxgi_capture();
			g_last_error = error;
			const bool snaps_done = host::JoinSessionSnapshots(900);
			g_delivery_stopped.store(snaps_done, std::memory_order_release);
			return 0;
		}

		{
			std::lock_guard<std::mutex> lock(g_delivery_mu);
			g_delivery = delivery;
		}
		g_delivery_active.store(true, std::memory_order_release);
		g_delivery_stopped.store(false, std::memory_order_release);

		while (!g_cancel.load(std::memory_order_acquire))
		{
			// The stop hook sets the event, so teardown starts immediately
			// instead of after the 200 ms poll slice.
			if (g_stop_event)
			{
				if (WaitForSingleObject(g_stop_event, 200) == WAIT_OBJECT_0)
					break;
			}
			else
			{
				Sleep(200);
			}
		}

		bool stopped = false;
		{
			std::lock_guard<std::mutex> lock(g_delivery_mu);
			stopped = host::StopDelivery(&g_delivery);
			if (stopped) g_delivery_active.store(false, std::memory_order_release);
		}
		g_delivery_stopped.store(stopped, std::memory_order_release);
		restore_nvidia_dxgi_capture();
		return 0;
	}

	void start_once()
	{
		bool expected = false;
		if (!g_started.compare_exchange_strong(expected, true)) return;
		std::lock_guard<std::mutex> lock(g_thread_mu);
		g_stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		g_thread = CreateThread(nullptr, 0, run_loader, nullptr, 0, nullptr);
	}

	bool loader_alive()
	{
		HANDLE h = nullptr;
		{
			std::lock_guard<std::mutex> lock(g_thread_mu);
			h = g_thread;
		}
		return h && WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
	}
}

extern "C" __declspec(dllexport) bool ProviderClose(void*)
{
	restore_nvidia_dxgi_capture();
	g_cancel.store(true, std::memory_order_release);

	HANDLE stop = nullptr;
	HANDLE loader = nullptr;
	{
		std::lock_guard<std::mutex> lock(g_thread_mu);
		stop = g_stop_event;
		loader = g_thread;
		if (stop) SetEvent(stop);
	}

	// Cancel any in-flight provider WinHTTP call (Stage-1 delivery or the
	// session snapshot) before waiting on either worker.
	ytxw::mapper::ClosePanicHandles();

	if (!loader)
	{
		// A previous return refused because a worker was still live. The
		// loader thread may have exited after that failed StopDelivery, so
		// retry the unmap here instead of reporting a permanently stuck state.
		if (g_delivery_stopped.load(std::memory_order_acquire))
			return host::JoinSessionSnapshots(900);
		std::lock_guard<std::mutex> lock(g_delivery_mu);
		if (!host::JoinSessionSnapshots(900))
			return false;
		if (!g_delivery.active)
		{
			g_delivery_stopped.store(true, std::memory_order_release);
			return true;
		}
		const bool stopped = host::StopDelivery(&g_delivery);
		if (stopped)
		{
			g_delivery_active.store(false, std::memory_order_release);
			g_delivery_stopped.store(true, std::memory_order_release);
		}
		return stopped;
	}

	// 1.5 s covers the runtime's own join plus overlay teardown. A refused
	// delivery stop must fail the hook so PanicUnmap keeps the image mapped.
	const DWORD wait = WaitForSingleObject(loader, 1500);
	const bool exited = wait == WAIT_OBJECT_0;
	if (exited)
	{
		std::lock_guard<std::mutex> lock(g_thread_mu);
		if (g_thread == loader)
		{
			CloseHandle(g_thread);
			g_thread = nullptr;
		}
		if (g_stop_event == stop && g_stop_event)
		{
			CloseHandle(g_stop_event);
			g_stop_event = nullptr;
		}
	}
	if (!exited) return false;
	// Never report a clean close while a provider snapshot can still return
	// into the image, even when the loader thread already marked delivery
	// stopped.
	return host::JoinSessionSnapshots(900) &&
		g_delivery_stopped.load(std::memory_order_acquire);
}

// ProviderQueryState reports whether this loader thread itself is alive.
extern "C" __declspec(dllexport) int ProviderQueryState()
{
	return loader_alive() ? 1 : 0;
}

// ProviderRuntimeState reports whether the mapped runtime still owns the
// session. During auth it answers 1 so F9 does not reclaim a loader that is
// still working; once the runtime self-terminates it answers 0.
extern "C" __declspec(dllexport) int ProviderRuntimeState()
{
	if (!loader_alive()) return 0;
	if (!g_delivery_active.load(std::memory_order_acquire)) return 1;

	ytxw::mapper::MappedImage image{};
	// Hold the delivery lock across the export call. ProviderClose() frees
	// g_delivery.runtime under this same lock, so dropping it before fn()
	// lets teardown unmap the image while it is executing.
	std::lock_guard<std::mutex> lock(g_delivery_mu);
	image = g_delivery.runtime;
	if (!image.base) return 0;

	char export_name[24] = {};
	YTXW_XOR_LABEL(export_name, "PluginQueryState");
	auto fn = (int(*)())ytxw::mapper::ResolveMappedExport(&image, export_name);
	ytxw_wipe_stack(export_name, sizeof(export_name));
	return fn ? (fn() ? 1 : 0) : 1;
}

extern "C" __declspec(dllexport) void ProviderUnload()
{
	ProviderClose(nullptr);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(hModule);
		start_once();
	}
	else if (reason == DLL_PROCESS_DETACH && reserved == nullptr)
	{
		// Fallback for a host that unmaps the provider without calling the
		// stop hook. ProviderClose is the normal path and restores first.
		restore_nvidia_dxgi_capture();
	}
	return TRUE;
}
