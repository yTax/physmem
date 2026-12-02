// Manual-map teardown fixture: a worker that stays inside the mapped image
// until the host releases it. PluginShutdown refuses to report a clean stop
// while that worker is alive, so PanicUnmap must keep the image mapped.
#include <windows.h>

#include <atomic>

namespace
{
	std::atomic<bool> g_blocked{ true };
	HANDLE g_release_event = nullptr;
	HANDLE g_worker = nullptr;

	DWORD WINAPI worker_loop(LPVOID)
	{
		if (g_release_event)
			WaitForSingleObject(g_release_event, INFINITE);
		g_blocked.store(false, std::memory_order_release);
		return 0;
	}
}

extern "C" __declspec(dllexport) bool PluginShutdown(void*)
{
	if (!g_blocked.load(std::memory_order_acquire))
	{
		if (g_worker && WaitForSingleObject(g_worker, 1000) == WAIT_OBJECT_0)
		{
			CloseHandle(g_worker);
			g_worker = nullptr;
		}
		return true;
	}

	// Still blocked: the host must not free this image.
	return false;
}

extern "C" __declspec(dllexport) void ReleaseWorker()
{
	if (g_release_event) SetEvent(g_release_event);
}

extern "C" __declspec(dllexport) int PluginQueryState()
{
	return g_blocked.load(std::memory_order_acquire) ? 1 : 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(hModule);
		g_release_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (g_release_event)
			g_worker = CreateThread(nullptr, 0, worker_loop, nullptr, 0, nullptr);
	}
	return TRUE;
}
