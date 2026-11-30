#include <windows.h>

#include <atomic>
#include <string>

#include <ytxw/config.h>
#include <ytxw/mapper.h>
#include <ytxw/runtime_api.h>

#include "loader_flow.h"

namespace
{
	std::atomic<bool> g_cancel{ false };
	std::atomic<bool> g_started{ false };
	HANDLE g_thread = nullptr;
	host::Delivery g_delivery{};
	std::string g_last_error;

	void notify(const std::string&) {}

	DWORD WINAPI run_loader(LPVOID)
	{
		host::Delivery delivery;
		std::string error;
		if (!host::RunDelivery(ytxw::YTXW_HOST_SHARED_PROCESS, &g_cancel, &notify, &delivery, &error))
		{
			g_last_error = error;
			return 0;
		}
		g_delivery = delivery;
		while (!g_cancel.load(std::memory_order_acquire))
			Sleep(200);
		host::StopDelivery(&g_delivery);
		return 0;
	}

	void start_once()
	{
		bool expected = false;
		if (!g_started.compare_exchange_strong(expected, true)) return;
		g_thread = CreateThread(nullptr, 0, run_loader, nullptr, 0, nullptr);
	}
}

extern "C" __declspec(dllexport) bool ytxw_stage1_stop_hook(void*)
{
	g_cancel.store(true, std::memory_order_release);
	if (!g_thread) return true;
	DWORD wait = WaitForSingleObject(g_thread, 900);
	bool exited = wait == WAIT_OBJECT_0;
	if (exited)
	{
		CloseHandle(g_thread);
		g_thread = nullptr;
	}
	return exited;
}

extern "C" __declspec(dllexport) void ytxw_stage1_stop()
{
	ytxw_stage1_stop_hook(nullptr);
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
