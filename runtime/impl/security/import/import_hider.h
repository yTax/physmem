#pragma once

namespace import
{
	namespace defines
	{
		BOOL(WINAPI *f_set_menu)(HWND hWnd, HMENU hmenu) = nullptr;
		BOOL(WINAPI *f_lookup_privilege_value)(LPCSTR lpSystemName, LPCSTR lpName, PLUID lpLuid) = nullptr;
		BOOL(WINAPI *f_adjust_token_privileges)(HANDLE TokenHandle, BOOL DisableAllPrivileges, PTOKEN_PRIVILEGES NewState, DWORD BufferLength, PTOKEN_PRIVILEGES PreviousState, PDWORD ReturnLength) = nullptr;
		BOOL(WINAPI *f_open_process_token)(HANDLE ProcessHandle, DWORD DesiredAccess, PHANDLE TokenHandle) = nullptr;
		BOOL(WINAPI *f_get_token_information)(HANDLE TokenHandle, TOKEN_INFORMATION_CLASS TokenInformationClass, LPVOID TokenInformation, DWORD TokenInformationLength, PDWORD ReturnLength) = nullptr;
		HANDLE(WINAPI *f_get_current_process)() = nullptr;
		BOOL(WINAPI *f_process32_first_w)(HANDLE hSnapshot, LPPROCESSENTRY32W lppe) = nullptr;
		BOOL(WINAPI *f_process32_next_w)(HANDLE hSnapshot, LPPROCESSENTRY32W lppe) = nullptr;
		BOOL(WINAPI *f_get_exit_code_process)(HANDLE hProcess, LPDWORD lpExitCode) = nullptr;
		DWORD(WINAPI *f_wait_for_single_object)(HANDLE hHandle, DWORD dwMilliseconds) = nullptr;
		int(WINAPI *f_multi_byte_to_wide_char)(UINT CodePage, DWORD dwFlags, LPCCH lpMultiByteStr, int cbMultiByte, LPWSTR lpWideCharStr, int cchWideChar) = nullptr;
		DWORD(WINAPI *f_get_process_id)(HANDLE Process) = nullptr;
		HANDLE(WINAPI *f_open_process)(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwProcessId) = nullptr;
		BOOL(WINAPI *f_thread32_first)(HANDLE hSnapshot, LPTHREADENTRY32 lpte) = nullptr;
		BOOL(WINAPI *f_thread32_next)(HANDLE hSnapshot, LPTHREADENTRY32 lpte) = nullptr;
		HANDLE(WINAPI *f_open_thread)(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwThreadId) = nullptr;
		DWORD(WINAPI *f_suspend_thread)(HANDLE hThread) = nullptr;
		DWORD(WINAPI *f_resume_thread)(HANDLE hThread) = nullptr;
		VOID(WINAPI *f_sleep)(DWORD dwMilliseconds) = nullptr;
		DWORD(WINAPI *f_get_last_error)() = nullptr;
		BOOL(WINAPI *f_get_exit_code_thread)(HANDLE hThread, LPDWORD lpExitCode) = nullptr;
		BOOL(WINAPI *f_show_window)(HWND hWnd, int nCmdShow) = nullptr;
		BOOL(WINAPI *f_beep)(DWORD dwFreq, DWORD dwDuration) = nullptr;
		HANDLE(WINAPI *f_create_toolhelp32_snapshot)(DWORD dwFlags, DWORD th32ProcessID) = nullptr;
		BOOL(WINAPI *f_get_cursor_pos)(LPPOINT lpPoint) = nullptr;
		LONG(WINAPI *f_get_window_long_a)(HWND hWnd, int nIndex) = nullptr;
		HWND(WINAPI *f_find_window_a)(LPCSTR lpClassName, LPCSTR lpWindowName) = nullptr;
		HWND(WINAPI *f_get_foreground_window)() = nullptr;
		SHORT(WINAPI *f_get_async_key_state)(int vKey) = nullptr;
		HANDLE(WINAPI *f_create_file_a)(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile) = nullptr;
		LONG(NTAPI *f_nt_read_virtual_memory)(HANDLE ProcessHandle, PVOID BaseAddress, PVOID Buffer, SIZE_T NumberOfBytesToRead, PSIZE_T NumberOfBytesRead) = nullptr;
		LONG(NTAPI *f_nt_write_virtual_memory)(HANDLE ProcessHandle, PVOID BaseAddress, PVOID Buffer, SIZE_T NumberOfBytesToWrite, PSIZE_T NumberOfBytesWritten) = nullptr;
		LONG(NTAPI *f_nt_protect_virtual_memory)(HANDLE ProcessHandle, PVOID* BaseAddress, PSIZE_T NumberOfBytesToProtect, ULONG NewAccessProtection, PULONG OldAccessProtection) = nullptr;
		LONG(NTAPI *f_nt_query_virtual_memory)(HANDLE ProcessHandle, PVOID BaseAddress, ULONG MemoryInformationClass, PVOID MemoryInformation, SIZE_T MemoryInformationLength, PSIZE_T ReturnLength) = nullptr;
		LONG(NTAPI *f_nt_allocate_virtual_memory)(HANDLE ProcessHandle, PVOID* BaseAddress, ULONG_PTR ZeroBits, PSIZE_T RegionSize, ULONG AllocationType, ULONG Protect) = nullptr;
		LONG(NTAPI *f_nt_free_virtual_memory)(HANDLE ProcessHandle, PVOID* BaseAddress, PSIZE_T RegionSize, ULONG FreeType) = nullptr;
		BOOL(WINAPI *f_module32_first_w)(HANDLE hSnapshot, LPMODULEENTRY32W lpme) = nullptr;
		BOOL(WINAPI *f_module32_next_w)(HANDLE hSnapshot, LPMODULEENTRY32W lpme) = nullptr;
		BOOL(WINAPI *f_close_handle)(HANDLE hObject) = nullptr;
		SIZE_T(WINAPI *f_virtual_query_ex)(HANDLE hProcess, LPCVOID lpAddress, PMEMORY_BASIC_INFORMATION lpBuffer, SIZE_T dwLength) = nullptr;
		HWND(WINAPI *f_get_console_window)() = nullptr;
		BOOL(WINAPI *f_set_console_title_a)(LPCSTR lpConsoleTitle) = nullptr;
		BOOL(WINAPI *f_get_client_rect)(HWND hWnd, LPRECT lpRect) = nullptr;
		BOOL(WINAPI *f_move_window)(HWND hWnd, int X, int Y, int nWidth, int nHeight, BOOL bRepaint) = nullptr;
		BOOL(WINAPI *f_set_layered_window_attributes)(HWND hwnd, COLORREF crKey, BYTE bAlpha, DWORD dwFlags) = nullptr;
		LONG_PTR(WINAPI *f_set_window_long_a)(HWND hWnd, int nIndex, LONG_PTR dwNewLong) = nullptr;
		ATOM(WINAPI *f_register_class_ex_a)(const WNDCLASSEXA* lpwcx) = nullptr;
		HWND(WINAPI *f_create_window_ex_a)(DWORD dwExStyle, LPCSTR lpClassName, LPCSTR lpWindowName, DWORD dwStyle, int X, int Y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam) = nullptr;
		LRESULT(WINAPI *f_def_window_proc_a)(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam) = nullptr;
		BOOL(WINAPI *f_set_window_pos)(HWND hWnd, HWND hWndInsertAfter, int X, int Y, int cx, int cy, UINT uFlags) = nullptr;
		BOOL(WINAPI *f_set_token_information)(HANDLE TokenHandle, TOKEN_INFORMATION_CLASS TokenInformationClass, LPVOID TokenInformation, DWORD TokenInformationLength) = nullptr;
		BOOL(WINAPI *f_duplicate_token_ex)(HANDLE hExistingToken, DWORD dwDesiredAccess, LPSECURITY_ATTRIBUTES lpTokenAttributes, SECURITY_IMPERSONATION_LEVEL ImpersonationLevel, TOKEN_TYPE TokenType, PHANDLE phNewToken) = nullptr;
		BOOL(WINAPI *f_create_process_as_user_a)(HANDLE hToken, LPCSTR lpApplicationName, LPSTR lpCommandLine, LPSECURITY_ATTRIBUTES lpProcessAttributes, LPSECURITY_ATTRIBUTES lpThreadAttributes, BOOL bInheritHandles, DWORD dwCreationFlags, LPVOID lpEnvironment, LPCSTR lpCurrentDirectory, LPSTARTUPINFOA lpStartupInfo, LPPROCESS_INFORMATION lpProcessInformation) = nullptr;
		BOOL(WINAPI *f_get_module_file_name_a)(HMODULE hModule, LPSTR lpFilename, DWORD nSize) = nullptr;
		DWORD(WINAPI *f_get_current_process_id)() = nullptr;
		BOOL(WINAPI *f_peek_message_a)(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg) = nullptr;
		BOOL(WINAPI *f_translate_message)(const MSG* lpMsg) = nullptr;
		LRESULT(WINAPI *f_dispatch_message_a)(const MSG* lpMsg) = nullptr;
		LPVOID(WINAPI *f_virtual_alloc_ex)(HANDLE hProcess, LPVOID lpAddress, SIZE_T dwSize, DWORD flAllocationType, DWORD flProtect) = nullptr;
		BOOL(WINAPI *f_virtual_free_ex)(HANDLE hProcess, LPVOID lpAddress, SIZE_T dwSize, DWORD dwFreeType) = nullptr;
		BOOL(WINAPI *f_virtual_protect_ex)(HANDLE hProcess, LPVOID lpAddress, SIZE_T dwSize, DWORD flNewProtect, PDWORD lpflOldProtect) = nullptr;
		HANDLE(WINAPI *f_create_remote_thread)(HANDLE hProcess, LPSECURITY_ATTRIBUTES lpThreadAttributes, SIZE_T dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress, LPVOID lpParameter, DWORD dwCreationFlags, LPDWORD lpThreadId) = nullptr;
		BOOL(WINAPI *f_set_window_display_affinity)(HWND hWnd, DWORD dwAffinity) = nullptr;
		BOOL(WINAPI *f_get_window_display_affinity)(HWND hWnd, LPDWORD pdwAffinity) = nullptr;
		HRESULT(WINAPI *f_dwm_register_thumbnail)(HWND hwndDestination, HWND hwndSource, PHTHUMBNAIL phThumbnailId) = nullptr;
		HRESULT(WINAPI *f_dwm_update_thumbnail_properties)(HTHUMBNAIL hThumbnailId, const DWM_THUMBNAIL_PROPERTIES* ptnProperties) = nullptr;
		HRESULT(WINAPI *f_dwm_unregister_thumbnail)(HTHUMBNAIL hThumbnailId) = nullptr;
		BOOL(WINAPI *f_destroy_window)(HWND hWnd) = nullptr;
		BOOL(WINAPI *f_is_window)(HWND hWnd) = nullptr;
		HMODULE(WINAPI *f_get_module_handle_a)(LPCSTR lpModuleName) = nullptr;
		HMODULE(WINAPI *f_load_library_a)(LPCSTR lpLibFileName) = nullptr;
		FARPROC(WINAPI *f_get_proc_address)(HMODULE hModule, LPCSTR lpProcName) = nullptr;
		HCURSOR(WINAPI *f_load_cursor_a)(HINSTANCE hInstance, LPCSTR lpCursorName) = nullptr;
		UINT(WINAPI *f_send_input)(UINT cInputs, LPINPUT pInputs, int cbSize) = nullptr;
	}

	namespace hider
	{
		bool setup_hider()
		{
			spoof_func;

			auto load_library = c_importer(LoadLibraryA).get();
			auto get_proc_address_ptr = c_importer(GetProcAddress).get();
			if (!load_library || !get_proc_address_ptr)
			{
				DEV_LOG("setup_hider: missing loader exports LoadLibraryA=%p GetProcAddress=%p",
					(void*)load_library, (void*)get_proc_address_ptr);
				return false;
			}

			HMODULE user_32 = load_library(xor_a("user32.dll"));
			HMODULE kernel_32 = load_library(xor_a("Kernel32.dll"));
			HMODULE ntdll = load_library(xor_a("ntdll.dll"));
			HMODULE win32u = load_library(xor_a("win32u.dll"));
			HMODULE dwmapi = load_library(xor_a("dwmapi.dll"));
			HMODULE advapi_32 = load_library(xor_a("advapi32.dll"));

			if (!user_32 || !kernel_32 || !ntdll || !win32u || !dwmapi || !advapi_32)
			{
				DEV_LOG("setup_hider: missing system module user32=%p kernel32=%p ntdll=%p win32u=%p dwmapi=%p advapi32=%p",
					(void*)user_32, (void*)kernel_32, (void*)ntdll, (void*)win32u,
					(void*)dwmapi, (void*)advapi_32);
				return false;
			}

			void* v_set_menu = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("SetMenu"));
			void* v_lookup_privilege_value = (void*)c_importer(GetProcAddress).get()(advapi_32, xor_a("LookupPrivilegeValueA"));
			void* v_adjust_token_privileges = (void*)c_importer(GetProcAddress).get()(advapi_32, xor_a("AdjustTokenPrivileges"));
			void* v_open_process_token = (void*)c_importer(GetProcAddress).get()(advapi_32, xor_a("OpenProcessToken"));
			void* v_get_token_information = (void*)c_importer(GetProcAddress).get()(advapi_32, xor_a("GetTokenInformation"));
			void* v_get_current_process = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetCurrentProcess"));
			void* v_process32_first_w = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("Process32FirstW"));
			void* v_process32_next_w = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("Process32NextW"));
			void* v_get_exit_code_process = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetExitCodeProcess"));
			void* v_wait_for_single_object = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("WaitForSingleObject"));
			void* v_multi_byte_to_wide_char = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("MultiByteToWideChar"));
			void* v_get_process_id = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetProcessId"));
			void* v_open_process = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("OpenProcess"));
			void* v_thread32_first = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("Thread32First"));
			void* v_thread32_next = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("Thread32Next"));
			void* v_open_thread = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("OpenThread"));
			void* v_suspend_thread = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("SuspendThread"));
			void* v_resume_thread = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("ResumeThread"));
			void* v_sleep = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("Sleep"));
			void* v_get_last_error = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetLastError"));
			void* v_get_exit_code_thread = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetExitCodeThread"));
			void* v_show_window = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("ShowWindow"));
			void* v_beep = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("Beep"));
			void* v_create_toolhelp32_snapshot = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("CreateToolhelp32Snapshot"));
			void* v_get_cursor_pos = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("GetCursorPos"));
			void* v_get_window_long_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("GetWindowLongA"));
			void* v_find_window_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("FindWindowA"));
			void* v_get_foreground_window = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("GetForegroundWindow"));
			void* v_get_async_key_state = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("GetAsyncKeyState"));
			void* v_create_file_a = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("CreateFileA"));
			void* v_nt_read_virtual_memory = (void*)c_importer(GetProcAddress).get()(ntdll, xor_a("NtReadVirtualMemory"));
			void* v_nt_write_virtual_memory = (void*)c_importer(GetProcAddress).get()(ntdll, xor_a("NtWriteVirtualMemory"));
			void* v_nt_protect_virtual_memory    = (void*)c_importer(GetProcAddress).get()(ntdll, xor_a("NtProtectVirtualMemory"));
			void* v_nt_query_virtual_memory      = (void*)c_importer(GetProcAddress).get()(ntdll, xor_a("NtQueryVirtualMemory"));
			void* v_nt_allocate_virtual_memory   = (void*)c_importer(GetProcAddress).get()(ntdll, xor_a("NtAllocateVirtualMemory"));
			void* v_nt_free_virtual_memory       = (void*)c_importer(GetProcAddress).get()(ntdll, xor_a("NtFreeVirtualMemory"));
			void* v_module32_first = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("Module32FirstW"));
			void* v_module32_next = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("Module32NextW"));
			void* v_close_handle = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("CloseHandle"));
			void* v_virtual_query_ex = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("VirtualQueryEx"));
			void* v_get_console_window = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetConsoleWindow"));
			void* v_set_console_title_a = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("SetConsoleTitleA"));
			void* v_get_client_rect = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("GetClientRect"));
			void* v_move_window = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("MoveWindow"));
			void* v_set_layered_window_attributes = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("SetLayeredWindowAttributes"));
			void* v_set_window_long_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("SetWindowLongA"));
			void* v_register_class_ex_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("RegisterClassExA"));
			void* v_create_window_ex_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("CreateWindowExA"));
			void* v_def_window_proc_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("DefWindowProcA"));
			void* v_set_window_pos = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("SetWindowPos"));
			void* v_set_token_information = (void*)c_importer(GetProcAddress).get()(advapi_32, xor_a("SetTokenInformation"));
			void* v_duplicate_token_ex = (void*)c_importer(GetProcAddress).get()(advapi_32, xor_a("DuplicateTokenEx"));
			void* v_create_process_as_user_a = (void*)c_importer(GetProcAddress).get()(advapi_32, xor_a("CreateProcessAsUserA"));
			void* v_get_module_file_name_a = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetModuleFileNameA"));
			void* v_get_current_process_id = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetCurrentProcessId"));
			void* v_peek_message_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("PeekMessageA"));
			void* v_translate_message = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("TranslateMessage"));
			void* v_dispatch_message_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("DispatchMessageA"));
			void* v_virtual_alloc_ex = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("VirtualAllocEx"));
			void* v_virtual_free_ex = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("VirtualFreeEx"));
			void* v_virtual_protect_ex = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("VirtualProtectEx"));
			void* v_create_remote_thread = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("CreateRemoteThread"));
			void* v_set_window_display_affinity = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("SetWindowDisplayAffinity"));
			void* v_get_window_display_affinity = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("GetWindowDisplayAffinity"));
			void* v_dwm_register_thumbnail = (void*)c_importer(GetProcAddress).get()(dwmapi, xor_a("DwmRegisterThumbnail"));
			void* v_dwm_update_thumbnail_properties = (void*)c_importer(GetProcAddress).get()(dwmapi, xor_a("DwmUpdateThumbnailProperties"));
			void* v_dwm_unregister_thumbnail = (void*)c_importer(GetProcAddress).get()(dwmapi, xor_a("DwmUnregisterThumbnail"));
			void* v_destroy_window = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("DestroyWindow"));
			void* v_is_window = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("IsWindow"));
			void* v_get_module_handle_a = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetModuleHandleA"));
			void* v_load_library_a = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("LoadLibraryA"));
			void* v_get_proc_address = (void*)c_importer(GetProcAddress).get()(kernel_32, xor_a("GetProcAddress"));
			void* v_load_cursor_a = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("LoadCursorA"));
			void* v_send_input = (void*)c_importer(GetProcAddress).get()(user_32, xor_a("SendInput"));

			// Every pointer is dereferenced later without a null check. A
			// single missing export (forwarder drift, stripped host, newer
			// Windows build) must fail setup instead of faulting inside the
			// mapped image.
#ifdef CLIENT_DEV_LOCAL
#define TITAN_IMPORT_NAME(export_name) #export_name
#else
#define TITAN_IMPORT_NAME(export_name) nullptr
#endif
#define TITAN_IMPORT_CHECK(export_name, value) { TITAN_IMPORT_NAME(export_name), (void*)(value) }
			const struct { const char* name; void* value; } resolved[] =
			{
				TITAN_IMPORT_CHECK(SetMenu, v_set_menu),
				TITAN_IMPORT_CHECK(LookupPrivilegeValueA, v_lookup_privilege_value),
				TITAN_IMPORT_CHECK(AdjustTokenPrivileges, v_adjust_token_privileges),
				TITAN_IMPORT_CHECK(OpenProcessToken, v_open_process_token),
				TITAN_IMPORT_CHECK(GetTokenInformation, v_get_token_information),
				TITAN_IMPORT_CHECK(GetCurrentProcess, v_get_current_process),
				TITAN_IMPORT_CHECK(Process32FirstW, v_process32_first_w),
				TITAN_IMPORT_CHECK(Process32NextW, v_process32_next_w),
				TITAN_IMPORT_CHECK(GetExitCodeProcess, v_get_exit_code_process),
				TITAN_IMPORT_CHECK(WaitForSingleObject, v_wait_for_single_object),
				TITAN_IMPORT_CHECK(MultiByteToWideChar, v_multi_byte_to_wide_char),
				TITAN_IMPORT_CHECK(GetProcessId, v_get_process_id),
				TITAN_IMPORT_CHECK(OpenProcess, v_open_process),
				TITAN_IMPORT_CHECK(Thread32First, v_thread32_first),
				TITAN_IMPORT_CHECK(Thread32Next, v_thread32_next),
				TITAN_IMPORT_CHECK(OpenThread, v_open_thread),
				TITAN_IMPORT_CHECK(SuspendThread, v_suspend_thread),
				TITAN_IMPORT_CHECK(ResumeThread, v_resume_thread),
				TITAN_IMPORT_CHECK(Sleep, v_sleep),
				TITAN_IMPORT_CHECK(GetLastError, v_get_last_error),
				TITAN_IMPORT_CHECK(GetExitCodeThread, v_get_exit_code_thread),
				TITAN_IMPORT_CHECK(ShowWindow, v_show_window),
				TITAN_IMPORT_CHECK(Beep, v_beep),
				TITAN_IMPORT_CHECK(CreateToolhelp32Snapshot, v_create_toolhelp32_snapshot),
				TITAN_IMPORT_CHECK(GetCursorPos, v_get_cursor_pos),
				TITAN_IMPORT_CHECK(GetWindowLongA, v_get_window_long_a),
				TITAN_IMPORT_CHECK(FindWindowA, v_find_window_a),
				TITAN_IMPORT_CHECK(GetForegroundWindow, v_get_foreground_window),
				TITAN_IMPORT_CHECK(GetAsyncKeyState, v_get_async_key_state),
				TITAN_IMPORT_CHECK(CreateFileA, v_create_file_a),
				TITAN_IMPORT_CHECK(NtReadVirtualMemory, v_nt_read_virtual_memory),
				TITAN_IMPORT_CHECK(NtWriteVirtualMemory, v_nt_write_virtual_memory),
				TITAN_IMPORT_CHECK(NtProtectVirtualMemory, v_nt_protect_virtual_memory),
				TITAN_IMPORT_CHECK(NtQueryVirtualMemory, v_nt_query_virtual_memory),
				TITAN_IMPORT_CHECK(NtAllocateVirtualMemory, v_nt_allocate_virtual_memory),
				TITAN_IMPORT_CHECK(NtFreeVirtualMemory, v_nt_free_virtual_memory),
				TITAN_IMPORT_CHECK(Module32FirstW, v_module32_first),
				TITAN_IMPORT_CHECK(Module32NextW, v_module32_next),
				TITAN_IMPORT_CHECK(CloseHandle, v_close_handle),
				TITAN_IMPORT_CHECK(VirtualQueryEx, v_virtual_query_ex),
				TITAN_IMPORT_CHECK(GetConsoleWindow, v_get_console_window),
				TITAN_IMPORT_CHECK(SetConsoleTitleA, v_set_console_title_a),
				TITAN_IMPORT_CHECK(GetClientRect, v_get_client_rect),
				TITAN_IMPORT_CHECK(MoveWindow, v_move_window),
				TITAN_IMPORT_CHECK(SetLayeredWindowAttributes, v_set_layered_window_attributes),
				TITAN_IMPORT_CHECK(SetWindowLongA, v_set_window_long_a),
				TITAN_IMPORT_CHECK(RegisterClassExA, v_register_class_ex_a),
				TITAN_IMPORT_CHECK(CreateWindowExA, v_create_window_ex_a),
				TITAN_IMPORT_CHECK(DefWindowProcA, v_def_window_proc_a),
				TITAN_IMPORT_CHECK(SetWindowPos, v_set_window_pos),
				TITAN_IMPORT_CHECK(SetTokenInformation, v_set_token_information),
				TITAN_IMPORT_CHECK(DuplicateTokenEx, v_duplicate_token_ex),
				TITAN_IMPORT_CHECK(CreateProcessAsUserA, v_create_process_as_user_a),
				TITAN_IMPORT_CHECK(GetModuleFileNameA, v_get_module_file_name_a),
				TITAN_IMPORT_CHECK(GetCurrentProcessId, v_get_current_process_id),
				TITAN_IMPORT_CHECK(PeekMessageA, v_peek_message_a),
				TITAN_IMPORT_CHECK(TranslateMessage, v_translate_message),
				TITAN_IMPORT_CHECK(DispatchMessageA, v_dispatch_message_a),
				TITAN_IMPORT_CHECK(VirtualAllocEx, v_virtual_alloc_ex),
				TITAN_IMPORT_CHECK(VirtualFreeEx, v_virtual_free_ex),
				TITAN_IMPORT_CHECK(VirtualProtectEx, v_virtual_protect_ex),
				TITAN_IMPORT_CHECK(CreateRemoteThread, v_create_remote_thread),
				TITAN_IMPORT_CHECK(SetWindowDisplayAffinity, v_set_window_display_affinity),
				TITAN_IMPORT_CHECK(GetWindowDisplayAffinity, v_get_window_display_affinity),
				TITAN_IMPORT_CHECK(DwmRegisterThumbnail, v_dwm_register_thumbnail),
				TITAN_IMPORT_CHECK(DwmUpdateThumbnailProperties, v_dwm_update_thumbnail_properties),
				TITAN_IMPORT_CHECK(DwmUnregisterThumbnail, v_dwm_unregister_thumbnail),
				TITAN_IMPORT_CHECK(DestroyWindow, v_destroy_window),
				TITAN_IMPORT_CHECK(IsWindow, v_is_window),
				TITAN_IMPORT_CHECK(GetModuleHandleA, v_get_module_handle_a),
				TITAN_IMPORT_CHECK(LoadLibraryA, v_load_library_a),
				TITAN_IMPORT_CHECK(GetProcAddress, v_get_proc_address),
				TITAN_IMPORT_CHECK(LoadCursorA, v_load_cursor_a),
				TITAN_IMPORT_CHECK(SendInput, v_send_input),
			};
#undef TITAN_IMPORT_CHECK
#undef TITAN_IMPORT_NAME

			bool missing = false;
			for (const auto& entry : resolved)
			{
				if (!entry.value)
				{
					DEV_LOG("setup_hider: missing export %s", entry.name);
					missing = true;
				}
			}
			if (missing)
				return false;

			*(void**)&defines::f_set_menu = v_set_menu;
			*(void**)&defines::f_lookup_privilege_value = v_lookup_privilege_value;
			*(void**)&defines::f_adjust_token_privileges = v_adjust_token_privileges;
			*(void**)&defines::f_open_process_token = v_open_process_token;
			*(void**)&defines::f_get_token_information = v_get_token_information;
			*(void**)&defines::f_get_current_process = v_get_current_process;
			*(void**)&defines::f_process32_first_w = v_process32_first_w;
			*(void**)&defines::f_process32_next_w = v_process32_next_w;
			*(void**)&defines::f_get_exit_code_process = v_get_exit_code_process;
			*(void**)&defines::f_wait_for_single_object = v_wait_for_single_object;
			*(void**)&defines::f_multi_byte_to_wide_char = v_multi_byte_to_wide_char;
			*(void**)&defines::f_get_process_id = v_get_process_id;
			*(void**)&defines::f_open_process = v_open_process;
			*(void**)&defines::f_thread32_first = v_thread32_first;
			*(void**)&defines::f_thread32_next = v_thread32_next;
			*(void**)&defines::f_open_thread = v_open_thread;
			*(void**)&defines::f_suspend_thread = v_suspend_thread;
			*(void**)&defines::f_resume_thread = v_resume_thread;
			*(void**)&defines::f_sleep = v_sleep;
			*(void**)&defines::f_get_last_error = v_get_last_error;
			*(void**)&defines::f_get_exit_code_thread = v_get_exit_code_thread;
			*(void**)&defines::f_show_window = v_show_window;
			*(void**)&defines::f_beep = v_beep;
			*(void**)&defines::f_create_toolhelp32_snapshot = v_create_toolhelp32_snapshot;
			*(void**)&defines::f_get_cursor_pos = v_get_cursor_pos;
			*(void**)&defines::f_get_window_long_a = v_get_window_long_a;
			*(void**)&defines::f_find_window_a = v_find_window_a;
			*(void**)&defines::f_get_foreground_window = v_get_foreground_window;
			*(void**)&defines::f_get_async_key_state = v_get_async_key_state;
			*(void**)&defines::f_create_file_a = v_create_file_a;
			*(void**)&defines::f_nt_read_virtual_memory = v_nt_read_virtual_memory;
			*(void**)&defines::f_nt_write_virtual_memory = v_nt_write_virtual_memory;
			*(void**)&defines::f_nt_protect_virtual_memory    = v_nt_protect_virtual_memory;
			*(void**)&defines::f_nt_query_virtual_memory      = v_nt_query_virtual_memory;
			*(void**)&defines::f_nt_allocate_virtual_memory   = v_nt_allocate_virtual_memory;
			*(void**)&defines::f_nt_free_virtual_memory       = v_nt_free_virtual_memory;
			*(void**)&defines::f_module32_first_w = v_module32_first;
			*(void**)&defines::f_module32_next_w = v_module32_next;
			*(void**)&defines::f_close_handle = v_close_handle;
			*(void**)&defines::f_virtual_query_ex = v_virtual_query_ex;
			*(void**)&defines::f_get_console_window = v_get_console_window;
			*(void**)&defines::f_set_console_title_a = v_set_console_title_a;
			*(void**)&defines::f_get_client_rect = v_get_client_rect;
			*(void**)&defines::f_move_window = v_move_window;
			*(void**)&defines::f_set_layered_window_attributes = v_set_layered_window_attributes;
			*(void**)&defines::f_set_window_long_a = v_set_window_long_a;
			*(void**)&defines::f_register_class_ex_a = v_register_class_ex_a;
			*(void**)&defines::f_create_window_ex_a = v_create_window_ex_a;
			*(void**)&defines::f_def_window_proc_a = v_def_window_proc_a;
			*(void**)&defines::f_set_window_pos = v_set_window_pos;
			*(void**)&defines::f_set_token_information = v_set_token_information;
			*(void**)&defines::f_duplicate_token_ex = v_duplicate_token_ex;
			*(void**)&defines::f_create_process_as_user_a = v_create_process_as_user_a;
			*(void**)&defines::f_get_module_file_name_a = v_get_module_file_name_a;
			*(void**)&defines::f_get_current_process_id = v_get_current_process_id;
			*(void**)&defines::f_peek_message_a = v_peek_message_a;
			*(void**)&defines::f_translate_message = v_translate_message;
			*(void**)&defines::f_dispatch_message_a = v_dispatch_message_a;
			*(void**)&defines::f_virtual_alloc_ex = v_virtual_alloc_ex;
			*(void**)&defines::f_virtual_free_ex = v_virtual_free_ex;
			*(void**)&defines::f_virtual_protect_ex = v_virtual_protect_ex;
			*(void**)&defines::f_create_remote_thread = v_create_remote_thread;
			*(void**)&defines::f_set_window_display_affinity = v_set_window_display_affinity;
			*(void**)&defines::f_get_window_display_affinity = v_get_window_display_affinity;
			*(void**)&defines::f_dwm_register_thumbnail = v_dwm_register_thumbnail;
			*(void**)&defines::f_dwm_update_thumbnail_properties = v_dwm_update_thumbnail_properties;
			*(void**)&defines::f_dwm_unregister_thumbnail = v_dwm_unregister_thumbnail;
			*(void**)&defines::f_destroy_window = v_destroy_window;
			*(void**)&defines::f_is_window = v_is_window;
			*(void**)&defines::f_get_module_handle_a = v_get_module_handle_a;
			*(void**)&defines::f_load_library_a = v_load_library_a;
			*(void**)&defines::f_get_proc_address = v_get_proc_address;
			*(void**)&defines::f_load_cursor_a = v_load_cursor_a;
			*(void**)&defines::f_send_input = v_send_input;

			return true;
		}
	}

	namespace call
	{
		BOOL set_menu(HWND hWnd, HMENU hMenu)
		{
			spoof_func;

			return defines::f_set_menu(hWnd, hMenu);
		}

		BOOL lookup_privilege_value(LPCSTR lpSystemName, LPCSTR lpName, PLUID lpLuid)
		{
			spoof_func;

			return defines::f_lookup_privilege_value(lpSystemName, lpName, lpLuid);
		}

		BOOL adjust_token_privileges(HANDLE TokenHandle, BOOL DisableAllPrivileges, PTOKEN_PRIVILEGES NewState, DWORD BufferLength, PTOKEN_PRIVILEGES PreviousState, PDWORD ReturnLength)
		{
			spoof_func;

			return defines::f_adjust_token_privileges(TokenHandle, DisableAllPrivileges, NewState, BufferLength, PreviousState, ReturnLength);
		}

		BOOL open_process_token(HANDLE ProcessHandle, DWORD DesiredAccess, PHANDLE TokenHandle)
		{
			spoof_func;

			return defines::f_open_process_token(ProcessHandle, DesiredAccess, TokenHandle);
		}

		BOOL get_token_information(HANDLE TokenHandle, TOKEN_INFORMATION_CLASS TokenInformationClass, LPVOID TokenInformation, DWORD TokenInformationLength, PDWORD ReturnLength)
		{
			spoof_func;

			return defines::f_get_token_information(TokenHandle, TokenInformationClass, TokenInformation, TokenInformationLength, ReturnLength);
		}

		HANDLE get_current_process()
		{
			spoof_func;

			return defines::f_get_current_process();
		}

		BOOL process32_first_w(HANDLE hSnapshot, LPPROCESSENTRY32W lppe)
		{
			spoof_func;

			return defines::f_process32_first_w(hSnapshot, lppe);
		}

		BOOL process32_next_w(HANDLE hSnapshot, LPPROCESSENTRY32W lppe)
		{
			spoof_func;

			return defines::f_process32_next_w(hSnapshot, lppe);
		}

		BOOL get_exit_code_process(HANDLE hProcess, LPDWORD lpExitCode)
		{
			spoof_func;

			return defines::f_get_exit_code_process(hProcess, lpExitCode);
		}

		DWORD wait_for_single_object(HANDLE hHandle, DWORD dwMilliseconds)
		{
			spoof_func;

			return defines::f_wait_for_single_object(hHandle, dwMilliseconds);
		}

		int multi_byte_to_wide_char(UINT CodePage, DWORD dwFlags, LPCCH lpMultiByteStr, int cbMultiByte, LPWSTR lpWideCharStr, int cchWideChar)
		{
			spoof_func;

			return defines::f_multi_byte_to_wide_char(CodePage, dwFlags, lpMultiByteStr, cbMultiByte, lpWideCharStr, cchWideChar);
		}

		DWORD get_process_id(HANDLE Process)
		{
			spoof_func;

			return defines::f_get_process_id(Process);
		}

		HANDLE open_process(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwProcessId)
		{
			spoof_func;

			return defines::f_open_process(dwDesiredAccess, bInheritHandle, dwProcessId);
		}

		BOOL thread32_first(HANDLE hSnapshot, LPTHREADENTRY32 lpte)
		{
			spoof_func;

			return defines::f_thread32_first(hSnapshot, lpte);
		}

		BOOL thread32_next(HANDLE hSnapshot, LPTHREADENTRY32 lpte)
		{
			spoof_func;

			return defines::f_thread32_next(hSnapshot, lpte);
		}

		HANDLE open_thread(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwThreadId)
		{
			spoof_func;

			return defines::f_open_thread(dwDesiredAccess, bInheritHandle, dwThreadId);
		}

		DWORD suspend_thread(HANDLE hThread)
		{
			spoof_func;

			return defines::f_suspend_thread(hThread);
		}

		DWORD resume_thread(HANDLE hThread)
		{
			spoof_func;

			return defines::f_resume_thread(hThread);
		}

		VOID sleep(DWORD dwMilliseconds)
		{
			spoof_func;

			defines::f_sleep(dwMilliseconds);
		}

		DWORD get_last_error()
		{
			spoof_func;

			return defines::f_get_last_error();
		}

		BOOL get_exit_code_thread(HANDLE hThread, LPDWORD lpExitCode)
		{
			spoof_func;

			return defines::f_get_exit_code_thread(hThread, lpExitCode);
		}

		BOOL show_window(HWND hWnd, int nCmdShow)
		{
			spoof_func;

			return defines::f_show_window(hWnd, nCmdShow);
		}

		BOOL beep(DWORD dwFreq, DWORD dwDuration)
		{
			spoof_func;

			return defines::f_beep(dwFreq, dwDuration);
		}

		HANDLE create_toolhelp32_snapshot(DWORD dwFlags, DWORD th32ProcessID)
		{
			spoof_func;

			return defines::f_create_toolhelp32_snapshot(dwFlags, th32ProcessID);
		}

		BOOL get_cursor_pos(LPPOINT lpPoint)
		{
			spoof_func;

			return defines::f_get_cursor_pos(lpPoint);
		}

		LONG get_window_long_a(HWND hWnd, int nIndex)
		{
			spoof_func;

			return defines::f_get_window_long_a(hWnd, nIndex);
		}

		HWND find_window_a(LPCSTR lpClassName, LPCSTR lpWindowName)
		{
			spoof_func;

			return defines::f_find_window_a(lpClassName, lpWindowName);
		}

		HWND get_foreground_window()
		{
			spoof_func;

			return defines::f_get_foreground_window();
		}

		SHORT get_async_key_state(int vKey)
		{
			spoof_func;

			return defines::f_get_async_key_state(vKey);
		}

		HANDLE create_file_a(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile)
		{
			spoof_func;

			return defines::f_create_file_a(lpFileName, dwDesiredAccess, dwShareMode, lpSecurityAttributes, dwCreationDisposition, dwFlagsAndAttributes, hTemplateFile);
		}

		LONG nt_read_virtual_memory(HANDLE ProcessHandle, uint64_t BaseAddress, PVOID Buffer, SIZE_T NumberOfBytesToRead, PSIZE_T NumberOfBytesRead)
		{
			spoof_func;

			size_t got = 0;
			const bool ok = ytxw::wow64::read(ProcessHandle, BaseAddress, Buffer,
				NumberOfBytesToRead, &got);
			if (NumberOfBytesRead) *NumberOfBytesRead = got;
			return ok ? 0 : (LONG)0xC0000001;
		}

		LONG nt_write_virtual_memory(HANDLE ProcessHandle, uint64_t BaseAddress, const void* Buffer, SIZE_T NumberOfBytesToWrite, PSIZE_T NumberOfBytesWritten)
		{
			spoof_func;

			size_t put = 0;
			const bool ok = ytxw::wow64::write(ProcessHandle, BaseAddress, Buffer,
				NumberOfBytesToWrite, &put);
			if (NumberOfBytesWritten) *NumberOfBytesWritten = put;
			return ok ? 0 : (LONG)0xC0000001;
		}

		LONG nt_protect_virtual_memory(HANDLE ProcessHandle, uint64_t BaseAddress, SIZE_T NumberOfBytesToProtect, ULONG NewAccessProtection, PULONG OldAccessProtection)
		{
			spoof_func;

			uint32_t old = 0;
			const bool ok = ytxw::wow64::protect(ProcessHandle, BaseAddress,
				NumberOfBytesToProtect, NewAccessProtection, &old);
			if (OldAccessProtection) *OldAccessProtection = old;
			return ok ? 0 : (LONG)0xC0000001;
		}

		LONG nt_query_virtual_memory(HANDLE ProcessHandle, uint64_t BaseAddress, ULONG MemoryInformationClass, PVOID MemoryInformation, SIZE_T MemoryInformationLength, PSIZE_T ReturnLength)
		{
			spoof_func;

			if (MemoryInformationClass == 0 &&
				MemoryInformationLength >= sizeof(ytxw::wow64::MemoryBasicInformation64))
			{
				ytxw::wow64::MemoryBasicInformation64 info{};
				if (!ytxw::wow64::query(ProcessHandle, BaseAddress, &info))
					return (LONG)0xC0000001;
				memcpy(MemoryInformation, &info, sizeof(info));
				if (ReturnLength) *ReturnLength = sizeof(info);
				return 0;
			}

			size_t ret = 0;
			const bool ok = ytxw::wow64::query_information(ProcessHandle,
				MemoryInformationClass, MemoryInformation, MemoryInformationLength,
				&ret);
			if (ReturnLength) *ReturnLength = ret;
			return ok ? 0 : (LONG)0xC0000001;
		}

		LONG nt_allocate_virtual_memory(HANDLE ProcessHandle, uint64_t* BaseAddress, ULONG_PTR ZeroBits, PSIZE_T RegionSize, ULONG AllocationType, ULONG Protect)
		{
			spoof_func;

			(void)ZeroBits;
			(void)AllocationType;
			uint64_t base = BaseAddress ? *BaseAddress : 0;
			if (!ytxw::wow64::allocate(ProcessHandle, &base, *RegionSize, Protect))
				return (LONG)0xC0000001;
			if (BaseAddress) *BaseAddress = base;
			return 0;
		}

		LONG nt_free_virtual_memory(HANDLE ProcessHandle, uint64_t* BaseAddress, PSIZE_T RegionSize, ULONG FreeType)
		{
			spoof_func;

			if (!BaseAddress) return (LONG)0xC0000001;
			const bool ok = ytxw::wow64::release(ProcessHandle, *BaseAddress,
				RegionSize ? *RegionSize : 0);
			return ok ? 0 : (LONG)0xC0000001;
		}

		BOOL module32_first_w(HANDLE hSnapshot, LPMODULEENTRY32W lpme)
		{
			spoof_func;

			return defines::f_module32_first_w(hSnapshot, lpme);
		}

		BOOL module32_next_w(HANDLE hSnapshot, LPMODULEENTRY32W lpme)
		{
			spoof_func;

			return defines::f_module32_next_w(hSnapshot, lpme);
		}

		BOOL close_handle(HANDLE hObject)
		{
			spoof_func;

			return defines::f_close_handle(hObject);
		}

		SIZE_T virtual_query_ex(HANDLE hProcess, LPCVOID lpAddress, PMEMORY_BASIC_INFORMATION lpBuffer, SIZE_T dwLength)
		{
			spoof_func;

			return defines::f_virtual_query_ex(hProcess, lpAddress, lpBuffer, dwLength);
		}

		HWND get_console_window()
		{
			spoof_func;

			return defines::f_get_console_window();
		}

		BOOL set_console_title_a(LPCSTR lpConsoleTitle)
		{
			spoof_func;

			return defines::f_set_console_title_a(lpConsoleTitle);
		}

		BOOL get_client_rect(HWND hWnd, LPRECT lpRect)
		{
			spoof_func;

			return defines::f_get_client_rect(hWnd, lpRect);
		}

		BOOL move_window(HWND hWnd, int X, int Y, int nWidth, int nHeight, BOOL bRepaint)
		{
			spoof_func;

			return defines::f_move_window(hWnd, X, Y, nWidth, nHeight, bRepaint);
		}

		BOOL set_layered_window_attributes(HWND hwnd, COLORREF crKey, BYTE bAlpha, DWORD dwFlags)
		{
			spoof_func;

			return defines::f_set_layered_window_attributes(hwnd, crKey, bAlpha, dwFlags);
		}

		LONG_PTR set_window_long_a(HWND hWnd, int nIndex, LONG_PTR dwNewLong)
		{
			spoof_func;

			return defines::f_set_window_long_a(hWnd, nIndex, dwNewLong);
		}

		ATOM register_class_ex_a(const WNDCLASSEXA* lpwcx)
		{
			spoof_func;

			return defines::f_register_class_ex_a(lpwcx);
		}

		HWND create_window_ex_a(DWORD dwExStyle, LPCSTR lpClassName, LPCSTR lpWindowName, DWORD dwStyle, int X, int Y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu, HINSTANCE hInstance, LPVOID lpParam)
		{
			spoof_func;

			return defines::f_create_window_ex_a(dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam);
		}

		LRESULT def_window_proc_a(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam)
		{
			spoof_func;

			return defines::f_def_window_proc_a(hWnd, Msg, wParam, lParam);
		}

		BOOL set_window_pos(HWND hWnd, HWND hWndInsertAfter, int X, int Y, int cx, int cy, UINT uFlags)
		{
			spoof_func;

			return defines::f_set_window_pos(hWnd, hWndInsertAfter, X, Y, cx, cy, uFlags);
		}

		BOOL set_token_information(HANDLE TokenHandle, TOKEN_INFORMATION_CLASS TokenInformationClass, LPVOID TokenInformation, DWORD TokenInformationLength)
		{
			spoof_func;

			return defines::f_set_token_information(TokenHandle, TokenInformationClass, TokenInformation, TokenInformationLength);
		}

		BOOL duplicate_token_ex(HANDLE hExistingToken, DWORD dwDesiredAccess, LPSECURITY_ATTRIBUTES lpTokenAttributes, SECURITY_IMPERSONATION_LEVEL ImpersonationLevel, TOKEN_TYPE TokenType, PHANDLE phNewToken)
		{
			spoof_func;

			return defines::f_duplicate_token_ex(hExistingToken, dwDesiredAccess, lpTokenAttributes, ImpersonationLevel, TokenType, phNewToken);
		}

		BOOL create_process_as_user_a(HANDLE hToken, LPCSTR lpApplicationName, LPSTR lpCommandLine, LPSECURITY_ATTRIBUTES lpProcessAttributes, LPSECURITY_ATTRIBUTES lpThreadAttributes, BOOL bInheritHandles, DWORD dwCreationFlags, LPVOID lpEnvironment, LPCSTR lpCurrentDirectory, LPSTARTUPINFOA lpStartupInfo, LPPROCESS_INFORMATION lpProcessInformation)
		{
			spoof_func;

			return defines::f_create_process_as_user_a(hToken, lpApplicationName, lpCommandLine, lpProcessAttributes, lpThreadAttributes, bInheritHandles, dwCreationFlags, lpEnvironment, lpCurrentDirectory, lpStartupInfo, lpProcessInformation);
		}

		BOOL get_module_file_name_a(HMODULE hModule, LPSTR lpFilename, DWORD nSize)
		{
			spoof_func;

			return defines::f_get_module_file_name_a(hModule, lpFilename, nSize);
		}

		DWORD get_current_process_id()
		{
			spoof_func;

			return defines::f_get_current_process_id();
		}

		BOOL peek_message_a(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg)
		{
			spoof_func;

			return defines::f_peek_message_a(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax, wRemoveMsg);
		}

		BOOL translate_message(const MSG* lpMsg)
		{
			spoof_func;

			return defines::f_translate_message(lpMsg);
		}

		LRESULT dispatch_message_a(const MSG* lpMsg)
		{
			spoof_func;

			return defines::f_dispatch_message_a(lpMsg);
		}

		LPVOID virtual_alloc_ex(HANDLE hProcess, LPVOID lpAddress, SIZE_T dwSize, DWORD flAllocationType, DWORD flProtect)
		{
			spoof_func;

			return defines::f_virtual_alloc_ex(hProcess, lpAddress, dwSize, flAllocationType, flProtect);
		}

		BOOL virtual_protect_ex(HANDLE hProcess, LPVOID lpAddress, SIZE_T dwSize, DWORD flNewProtect, PDWORD lpflOldProtect)
		{
			spoof_func;

			return defines::f_virtual_protect_ex(hProcess, lpAddress, dwSize, flNewProtect, lpflOldProtect);
		}

		BOOL virtual_free_ex(HANDLE hProcess, LPVOID lpAddress, SIZE_T dwSize, DWORD dwFreeType)
		{
			spoof_func;

			return defines::f_virtual_free_ex(hProcess, lpAddress, dwSize, dwFreeType);
		}

		HANDLE create_remote_thread(HANDLE hProcess, LPSECURITY_ATTRIBUTES lpThreadAttributes, SIZE_T dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress, LPVOID lpParameter, DWORD dwCreationFlags, LPDWORD lpThreadId)
		{
			spoof_func;

			return defines::f_create_remote_thread(hProcess, lpThreadAttributes, dwStackSize, lpStartAddress, lpParameter, dwCreationFlags, lpThreadId);
		}

		BOOL set_window_display_affinity(HWND hWnd, DWORD dwAffinity)
		{
			spoof_func;
			return defines::f_set_window_display_affinity(hWnd, dwAffinity);
		}

		BOOL get_window_display_affinity(HWND hWnd, LPDWORD pdwAffinity)
		{
			spoof_func;
			return defines::f_get_window_display_affinity(hWnd, pdwAffinity);
		}

		HRESULT dwm_register_thumbnail(HWND hwndDestination, HWND hwndSource, PHTHUMBNAIL phThumbnailId)
		{
			spoof_func;
			return defines::f_dwm_register_thumbnail(hwndDestination, hwndSource, phThumbnailId);
		}

		HRESULT dwm_update_thumbnail_properties(HTHUMBNAIL hThumbnailId, const DWM_THUMBNAIL_PROPERTIES* ptnProperties)
		{
			spoof_func;
			return defines::f_dwm_update_thumbnail_properties(hThumbnailId, ptnProperties);
		}

		HRESULT dwm_unregister_thumbnail(HTHUMBNAIL hThumbnailId)
		{
			spoof_func;
			return defines::f_dwm_unregister_thumbnail(hThumbnailId);
		}

		BOOL destroy_window(HWND hWnd)
		{
			spoof_func;
			return defines::f_destroy_window(hWnd);
		}

		BOOL is_window(HWND hWnd)
		{
			spoof_func;
			return defines::f_is_window(hWnd);
		}

		HMODULE get_module_handle_a(LPCSTR lpModuleName)
		{
			spoof_func;
			return defines::f_get_module_handle_a(lpModuleName);
		}

		HMODULE load_library_a(LPCSTR lpLibFileName)
		{
			spoof_func;
			return defines::f_load_library_a(lpLibFileName);
		}

		FARPROC get_proc_address(HMODULE hModule, LPCSTR lpProcName)
		{
			spoof_func;
			return defines::f_get_proc_address(hModule, lpProcName);
		}

		HCURSOR load_cursor_a(HINSTANCE hInstance, LPCSTR lpCursorName)
		{
			spoof_func;
			return defines::f_load_cursor_a(hInstance, lpCursorName);
		}

		UINT send_input(UINT cInputs, LPINPUT pInputs, int cbSize)
		{
			spoof_func;
			return defines::f_send_input(cInputs, pInputs, cbSize);
		}

	}
}
