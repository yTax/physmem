#include <windows.h>

#include <atomic>
#include <mutex>
#include <string>

#include <ytxw/config.h>
#include <ytxw/crypto.h>
#include <ytxw/mapper.h>
#include <ytxw/runtime_api.h>

#include "loader_flow.h"

namespace
{
	std::atomic<bool> g_cancel{ false };
	std::atomic<bool> g_started{ false };
	std::atomic<bool> g_notice_shown{ false };
	std::atomic<DWORD> g_prompt_thread_id{ 0 };
	std::mutex g_thread_mu;
	HANDLE g_thread = nullptr;
	HANDLE g_prompt_thread = nullptr;
	HANDLE g_stop_event = nullptr;
	host::Delivery g_delivery{};
	std::string g_last_error;

	struct ActivationNotice
	{
		std::string code;
		std::string url;
	};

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

	DWORD WINAPI activation_prompt(LPVOID param)
	{
		ActivationNotice* notice = (ActivationNotice*)param;
		if (!notice) return 0;
		host::OpenApprovalUrl(notice->url);
		std::string message = "Sign-in code copied to clipboard:\n\n" + notice->code +
			"\n\nApprove at the browser activation page to continue.";
		g_prompt_thread_id.store(GetCurrentThreadId(), std::memory_order_release);
		MessageBoxA(nullptr, message.c_str(), "Activation",
			MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
		g_prompt_thread_id.store(0, std::memory_order_release);
		ytxw::crypto::SecureWipe(message.data(), message.size());
		ytxw::crypto::SecureWipe(notice->code.data(), notice->code.size());
		delete notice;
		return 0;
	}

	// Posts WM_CLOSE to the prompt owned by `param` (a thread id) so the modal
	// box returns and its thread can be joined before the image is freed.
	BOOL CALLBACK close_prompt_window(HWND hwnd, LPARAM param)
	{
		DWORD pid = 0;
		const DWORD tid = GetWindowThreadProcessId(hwnd, &pid);
		if (pid == GetCurrentProcessId() && tid == (DWORD)param)
		{
			PostMessageA(hwnd, WM_CLOSE, 0, 0);
			return FALSE;
		}
		return TRUE;
	}

	// Called by the delivery flow when a device-code sign-in is required. The
	// code lands on the clipboard and the browser opens while the poll keeps
	// running; the dialog never blocks the worker.
	void notify(const std::string& text)
	{
		const std::string marker = "Code: ";
		size_t code_pos = text.find(marker);
		if (code_pos == std::string::npos) return;

		bool expected = false;
		if (!g_notice_shown.compare_exchange_strong(expected, true)) return;

		ActivationNotice* notice = new ActivationNotice();
		size_t start = code_pos + marker.size();
		size_t end = text.find('\n', start);
		notice->code = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
		while (!notice->code.empty() &&
			(notice->code.back() == ' ' || notice->code.back() == '\r'))
			notice->code.pop_back();

		const std::string open_marker = "Open ";
		if (text.rfind(open_marker, 0) == 0)
		{
			size_t url_end = text.find('\n', open_marker.size());
			notice->url = text.substr(open_marker.size(), url_end - open_marker.size());
		}

		copy_to_clipboard(notice->code);
		std::lock_guard<std::mutex> lock(g_thread_mu);
		if (g_prompt_thread)
		{
			CloseHandle(g_prompt_thread);
			g_prompt_thread = nullptr;
		}
		g_prompt_thread = CreateThread(nullptr, 0, activation_prompt, notice, 0, nullptr);
		if (!g_prompt_thread)
		{
			ytxw::crypto::SecureWipe(notice->code.data(), notice->code.size());
			delete notice;
		}
	}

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
		host::StopDelivery(&g_delivery);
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
}

extern "C" __declspec(dllexport) bool Stage1StopHook(void*)
{
	g_cancel.store(true, std::memory_order_release);

	HANDLE stop = nullptr;
	HANDLE prompt = nullptr;
	HANDLE loader = nullptr;
	{
		std::lock_guard<std::mutex> lock(g_thread_mu);
		stop = g_stop_event;
		prompt = g_prompt_thread;
		loader = g_thread;
		if (stop) SetEvent(stop);
	}

	const DWORD prompt_tid = g_prompt_thread_id.load(std::memory_order_acquire);
	if (prompt_tid)
		EnumWindows(close_prompt_window, (LPARAM)prompt_tid);

	bool prompt_done = true;
	if (prompt)
	{
		if (WaitForSingleObject(prompt, 700) == WAIT_OBJECT_0)
		{
			std::lock_guard<std::mutex> lock(g_thread_mu);
			if (g_prompt_thread == prompt)
			{
				CloseHandle(g_prompt_thread);
				g_prompt_thread = nullptr;
			}
		}
		else
		{
			// The modal box is still alive; freeing the mapped image now
			// would make it return into unmapped memory.
			prompt_done = false;
		}
	}

	if (!loader) return prompt_done;
	// 1.5 s covers the runtime's own 900 ms worker join plus the overlay
	// teardown; the old 900 ms budget expired while StopDelivery was still
	// running, leaving the image mapped after a "successful" panic.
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
	return exited && prompt_done;
}

extern "C" __declspec(dllexport) void Stage1Stop()
{
	Stage1StopHook(nullptr);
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
