#include <windows.h>

#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

#include <ytxw/config.h>
#include <ytxw/crypto.h>
#include <ytxw/mapper.h>
#include <ytxw/runtime_api.h>
#include <ytxw/seed_xor.h>

#include "loader_flow.h"
#include "nvcp_helper_blob.h"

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

	std::atomic<bool> g_nvcp_enabled{ false };
	std::mutex g_nvcp_mu;

	bool run_nvcp_helper(int value)
	{
		wchar_t temp[MAX_PATH] = {};
		if (!GetTempPathW(MAX_PATH, temp)) return false;

		wchar_t path[MAX_PATH] = {};
		swprintf(path, MAX_PATH, L"%snvcp-%lu-%llx.exe", temp,
			(unsigned long)GetCurrentProcessId(),
			(unsigned long long)GetTickCount64());

		std::vector<uint8_t> image(nvcp_helper::kSize);
		for (size_t i = 0; i < nvcp_helper::kSize; ++i)
			image[i] = (uint8_t)(nvcp_helper::kData[i] ^ nvcp_helper::kKey[i % 16]);

		HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
			FILE_ATTRIBUTE_TEMPORARY, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			SecureZeroMemory(image.data(), image.size());
			return false;
		}
		DWORD written = 0;
		const bool wrote = WriteFile(file, image.data(), (DWORD)image.size(), &written, nullptr) &&
			written == (DWORD)image.size();
		CloseHandle(file);
		SecureZeroMemory(image.data(), image.size());

		bool launched = false;
		if (wrote)
		{
			wchar_t cmd[MAX_PATH + 16] = {};
			swprintf(cmd, MAX_PATH + 16, L"\"%s\" %d", path, value);
			STARTUPINFOW si{};
			si.cb = sizeof(si);
			PROCESS_INFORMATION pi{};
			if (CreateProcessW(path, cmd, nullptr, nullptr, FALSE,
				CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
			{
				const DWORD wait = WaitForSingleObject(pi.hProcess, 1000);
				if (wait == WAIT_TIMEOUT)
					TerminateProcess(pi.hProcess, 1);
				DWORD exit_code = 1;
				if (wait == WAIT_OBJECT_0)
					GetExitCodeProcess(pi.hProcess, &exit_code);
				CloseHandle(pi.hThread);
				CloseHandle(pi.hProcess);
				launched = (wait == WAIT_OBJECT_0 && exit_code == 0);
			}
		}
		DeleteFileW(path);
		return launched;
	}

	void set_nvcp_capture(bool enable)
	{
		std::lock_guard<std::mutex> lock(g_nvcp_mu);
		if (enable == g_nvcp_enabled.load(std::memory_order_acquire)) return;
		if (run_nvcp_helper(enable ? 0 : 1))
			g_nvcp_enabled.store(enable, std::memory_order_release);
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
		set_nvcp_capture(true);
		host::Delivery delivery;
		std::string error;
		if (!host::RunDelivery(ytxw::YTXW_HOST_SHARED_PROCESS, &g_cancel, &notify,
			&delivery, &error))
		{
			set_nvcp_capture(false);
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
		set_nvcp_capture(false);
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
	set_nvcp_capture(false);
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

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(hModule);
		start_once();
	}
	return TRUE;
}
