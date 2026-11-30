#include <windows.h>

#include <atomic>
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
	HANDLE g_thread = nullptr;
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

	void open_browser(const std::string& url)
	{
		if (url.empty()) return;
		// Resolved dynamically so the loader carries no shell32 import.
		HMODULE shell = LoadLibraryA("shell32.dll");
		if (!shell) return;
		typedef HINSTANCE(WINAPI* ShellExecuteAFn)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
		auto exec = (ShellExecuteAFn)(void*)GetProcAddress(shell, "ShellExecuteA");
		if (exec) exec(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
		FreeLibrary(shell);
	}

	DWORD WINAPI activation_prompt(LPVOID param)
	{
		ActivationNotice* notice = (ActivationNotice*)param;
		if (!notice) return 0;
		open_browser(notice->url);
		std::string message = "Sign-in code copied to clipboard:\n\n" + notice->code +
			"\n\nApprove at the browser activation page to continue.";
		MessageBoxA(nullptr, message.c_str(), "Activation",
			MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
		ytxw::crypto::SecureWipe(notice->code.data(), notice->code.size());
		delete notice;
		return 0;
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
		CreateThread(nullptr, 0, activation_prompt, notice, 0, nullptr);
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
