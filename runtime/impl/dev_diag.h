#pragma once

// Developer diagnostic console + log file. The whole stack is compiled only
// for CLIENT_DEV_LOCAL; every other build sees DEV_LOG as a discarded
// expression, so no format strings or symbols reach a shipping artifact.

#ifdef CLIENT_DEV_LOCAL

#ifndef TITAN_DEV_DIAG
#define TITAN_DEV_DIAG 1
#endif

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace dev_diag
{
	namespace detail
	{
		inline SRWLOCK g_log_lock = SRWLOCK_INIT;
		inline FILE*   g_log_file = nullptr;
		inline HANDLE  g_console  = INVALID_HANDLE_VALUE;
		inline LONG    g_state    = 0; // 0 = uninitialized, 1 = initializing, 2 = ready, 3 = closed
		inline bool    g_console_owned = false;

		inline auto directory_of(const wchar_t* path) -> std::wstring
		{
			if (!path || !path[0]) return std::wstring();
			std::wstring value(path);
			const size_t split = value.find_last_of(L"\\/");
			if (split == std::wstring::npos) return std::wstring();
			value.resize(split + 1);
			return value;
		}

		inline auto module_path() -> std::wstring
		{
			wchar_t path[MAX_PATH] = {};
			HMODULE module = nullptr;
			if (GetModuleHandleExW(
				GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<LPCWSTR>(&detail::g_state), &module) && module)
			{
				if (GetModuleFileNameW(module, path, MAX_PATH))
					return std::wstring(path);
			}

			if (GetModuleFileNameW(nullptr, path, MAX_PATH))
				return std::wstring(path);
			return std::wstring();
		}
	}

	inline auto init() -> void
	{
		if (InterlockedCompareExchange(&detail::g_state, 1, 0) != 0)
			return;

		// A launcher or debugger may already own a console. Reuse it instead
		// of failing AllocConsole and losing the stream.
		if (!GetConsoleWindow())
		{
			if (AllocConsole())
				detail::g_console_owned = true;
		}
		if (GetConsoleWindow())
		{
			SetConsoleTitleW(L"titan-dev diag");
			detail::g_console = CreateFileW(L"CONOUT$",
				GENERIC_READ | GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE,
				nullptr, OPEN_EXISTING, 0, nullptr);
		}

		// Keep the standard streams usable for any library that prints
		// directly. Failure is harmless; the log below still runs.
		FILE* stream = nullptr;
		freopen_s(&stream, "CONOUT$", "w", stdout);
		freopen_s(&stream, "CONOUT$", "w", stderr);

		const std::wstring module = detail::module_path();
		std::wstring log_path = detail::directory_of(module.c_str()) + L"titan-dev.log";
		FILE* file = nullptr;
		if (_wfopen_s(&file, log_path.c_str(), L"ab") == 0)
			detail::g_log_file = file;

		detail::g_state = 2;
	}

	inline auto log(const char* fmt, ...) -> void
	{
		if (!fmt) return;

		char message[2048] = {};
		va_list args;
		va_start(args, fmt);
		vsnprintf(message, sizeof(message), fmt, args);
		va_end(args);

		SYSTEMTIME now{};
		GetLocalTime(&now);

		char line[2304] = {};
		_snprintf_s(line, sizeof(line), _TRUNCATE,
			"[%02u:%02u:%02u.%03u tid=%5lu] %s\r\n",
			(unsigned)now.wHour, (unsigned)now.wMinute, (unsigned)now.wSecond,
			(unsigned)now.wMilliseconds, (unsigned long)GetCurrentThreadId(), message);

		OutputDebugStringA(line);

		AcquireSRWLockExclusive(&detail::g_log_lock);
		if (detail::g_console != INVALID_HANDLE_VALUE)
		{
			DWORD written = 0;
			WriteConsoleA(detail::g_console, line, (DWORD)strlen(line), &written, nullptr);
		}
		if (detail::g_log_file)
		{
			fputs(line, detail::g_log_file);
			fflush(detail::g_log_file);
		}
		ReleaseSRWLockExclusive(&detail::g_log_lock);
	}

	inline auto shutdown() -> void
	{
		AcquireSRWLockExclusive(&detail::g_log_lock);
		if (detail::g_log_file)
		{
			fflush(detail::g_log_file);
			fclose(detail::g_log_file);
			detail::g_log_file = nullptr;
		}
		if (detail::g_console != INVALID_HANDLE_VALUE)
		{
			CloseHandle(detail::g_console);
			detail::g_console = INVALID_HANDLE_VALUE;
		}
		ReleaseSRWLockExclusive(&detail::g_log_lock);

		detail::g_state = 3;
		if (detail::g_console_owned)
		{
			FreeConsole();
			detail::g_console_owned = false;
		}
	}
}

#define DEV_LOG(...) ::dev_diag::log(__VA_ARGS__)

#else

// Zero string literals, zero formatting calls, zero symbols in every
// shipping build. The arguments are removed before compilation.
#define DEV_LOG(...) ((void)0)

#endif
