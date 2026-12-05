#include <windows.h>

#include <cstdio>
#include <cstring>
#include <cwchar>

#include "ytxw/wow64.h"

namespace {

LONG CALLBACK crash_logger(PEXCEPTION_POINTERS info) {
    if (info && info->ExceptionRecord) {
        const EXCEPTION_RECORD *er = info->ExceptionRecord;
        const CONTEXT *ctx = info->ContextRecord;
        std::fprintf(stderr,
                     "EXC code=%lx at %p info0=%llx info1=%llx eip=%x "
                     "esp=%x eax=%x ecx=%x edx=%x ebx=%x esi=%x edi=%x\n",
                     (unsigned long)er->ExceptionCode, er->ExceptionAddress,
                     (unsigned long long)er->ExceptionInformation[0],
                     (unsigned long long)er->ExceptionInformation[1],
                     (unsigned)ctx->Eip, (unsigned)ctx->Esp,
                     (unsigned)ctx->Eax, (unsigned)ctx->Ecx,
                     (unsigned)ctx->Edx, (unsigned)ctx->Ebx,
                     (unsigned)ctx->Esi, (unsigned)ctx->Edi);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

bool check(bool ok, const char *what) {
    if (!ok) {
        std::printf("[FAIL] %s\n", what);
        return false;
    }
    std::printf("[ ok ] %s\n", what);
    return true;
}

// Stack-parity probes. MSVC x86 only guarantees 4-byte stack alignment, so a
// wrapper that keeps 64-bit out-parameters in plain locals fails whenever the
// call site lands on the wrong parity. These thunks run a probe with ESP
// shifted by 0 or 4 bytes; both variants must succeed.
using ProbeFn = bool (*)(void *);

extern "C" __declspec(naked) void call_probe_aligned(ProbeFn, void *) {
    __asm {
        push ebp
        mov ebp, esp
        push dword ptr [ebp + 12]
        mov eax, dword ptr [ebp + 8]
        call eax
        add esp, 4
        mov esp, ebp
        pop ebp
        ret
    }
}

extern "C" __declspec(naked) void call_probe_shifted(ProbeFn, void *) {
    __asm {
        push ebp
        mov ebp, esp
        sub esp, 4
        push dword ptr [ebp + 12]
        mov eax, dword ptr [ebp + 8]
        call eax
        add esp, 4
        mov esp, ebp
        pop ebp
        ret
    }
}

template <typename Args>
bool run_probe(bool shifted, ProbeFn probe, Args *args) {
    if (shifted)
        call_probe_shifted(probe, args);
    else
        call_probe_aligned(probe, args);
    return args->ok;
}

struct AllocArgs {
    HANDLE process;
    uint64_t *address;
    size_t size;
    uint32_t protect;
    bool ok;
};

struct RwArgs {
    HANDLE process;
    uint64_t address;
    void *buffer;
    size_t size;
    bool ok;
};

struct ProtectArgs {
    HANDLE process;
    uint64_t address;
    size_t size;
    uint32_t protect;
    uint32_t *old_protect;
    bool ok;
};

struct ReleaseArgs {
    HANDLE process;
    uint64_t address;
    size_t size;
    bool ok;
};

struct QueryArgs {
    HANDLE process;
    uint64_t address;
    ytxw::wow64::MemoryBasicInformation64 *out;
    bool ok;
};

struct ThreadArgs {
    HANDLE process;
    uint64_t start;
    uint64_t parameter;
    HANDLE *thread;
    bool ok;
};

struct InfoArgs {
    HANDLE process;
    uint32_t info_class;
    void *info;
    size_t size;
    bool ok;
};

struct ModuleArgs {
    HANDLE process;
    const char *name;
    uint64_t base;
    bool ok;
};

bool probe_allocate(void *raw) {
    AllocArgs *a = (AllocArgs *)raw;
    a->ok = ytxw::wow64::allocate(a->process, a->address, a->size, a->protect);
    return a->ok;
}

bool probe_read(void *raw) {
    RwArgs *a = (RwArgs *)raw;
    a->ok = ytxw::wow64::read(a->process, a->address, a->buffer, a->size);
    return a->ok;
}

bool probe_write(void *raw) {
    RwArgs *a = (RwArgs *)raw;
    a->ok = ytxw::wow64::write(a->process, a->address, a->buffer, a->size);
    return a->ok;
}

bool probe_protect(void *raw) {
    ProtectArgs *a = (ProtectArgs *)raw;
    a->ok = ytxw::wow64::protect(a->process, a->address, a->size, a->protect,
                                 a->old_protect);
    return a->ok;
}

bool probe_release(void *raw) {
    ReleaseArgs *a = (ReleaseArgs *)raw;
    a->ok = ytxw::wow64::release(a->process, a->address, a->size);
    return a->ok;
}

bool probe_query(void *raw) {
    QueryArgs *a = (QueryArgs *)raw;
    a->ok = ytxw::wow64::query(a->process, a->address, a->out);
    return a->ok;
}

bool probe_create_thread(void *raw) {
    ThreadArgs *a = (ThreadArgs *)raw;
    a->ok = ytxw::wow64::create_thread(a->process, a->start, a->parameter,
                                       a->thread);
    return a->ok;
}

bool probe_query_information(void *raw) {
    InfoArgs *a = (InfoArgs *)raw;
    a->ok = ytxw::wow64::query_information(a->process, a->info_class, a->info,
                                           a->size);
    return a->ok;
}

bool probe_module_base(void *raw) {
    ModuleArgs *a = (ModuleArgs *)raw;
    a->base = ytxw::wow64::module_base(a->process, a->name);
    a->ok = a->base != 0;
    return a->ok;
}

} // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    AddVectoredExceptionHandler(1, crash_logger);
    if (!ytxw::wow64::available()) {
        std::printf("[FAIL] wow64 helper unavailable\n");
        return 1;
    }

    // Pseudo-handle self I/O must work without OpenProcess(self), otherwise a
    // mapped runtime leaks one handle per F9/F10 cycle.
    volatile uint32_t self_marker = 0x5A17C0DEu;
    uint32_t self_readback = 0;
    size_t self_got = 0;
    if (!check(ytxw::wow64::read(
                   GetCurrentProcess(),
                   (uint64_t)(uintptr_t)&self_marker, &self_readback,
                   sizeof(self_readback), &self_got) &&
                   self_got == sizeof(self_readback) &&
                   self_readback == 0x5A17C0DEu,
               "read self via pseudo-handle")) {
        return 1;
    }

    wchar_t command[] =
        L"C:\\Windows\\Sysnative\\cmd.exe /c timeout /t 30 >nul";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION target{};
    if (!CreateProcessW(nullptr, command, nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &startup,
                        &target)) {
        std::printf("[FAIL] spawn 64-bit target (%lu)\n", GetLastError());
        return 1;
    }
    CloseHandle(target.hThread);
    Sleep(700);

    HANDLE process = OpenProcess(
        PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION |
            PROCESS_QUERY_INFORMATION | PROCESS_CREATE_THREAD,
        FALSE, target.dwProcessId);
    if (!process) {
        std::printf("[FAIL] OpenProcess (%lu)\n", GetLastError());
        TerminateProcess(target.hProcess, 0);
        CloseHandle(target.hProcess);
        return 1;
    }

    bool ok = true;
    uint64_t base = ytxw::wow64::module_base(process, "cmd.exe");
    uint64_t size = ytxw::wow64::module_size(process, "cmd.exe");
    std::printf("cmd.exe base=%llx size=%llx\n",
                (unsigned long long)base, (unsigned long long)size);
    ok &= check(base != 0 && size != 0, "PEB64 module walk");

    uint64_t primary_base = 0;
    uint64_t primary_size = 0;
    wchar_t primary_name[128] = {};
    bool primary_ok = ytxw::wow64::primary_module(
        process, &primary_base, &primary_size, primary_name, 128);
    std::wprintf(L"primary=%llx size=%llx name=%s\n",
                 (unsigned long long)primary_base,
                 (unsigned long long)primary_size, primary_name);
    ok &= check(primary_ok && primary_base == base && primary_size == size &&
                    _wcsicmp(primary_name, L"cmd.exe") == 0,
                "primary module base/size/name");

    IMAGE_DOS_HEADER dos{};
    ok &= check(ytxw::wow64::read(process, base, &dos, sizeof(dos)),
                "read IMAGE_DOS_HEADER");
    ok &= check(dos.e_magic == IMAGE_DOS_SIGNATURE, "MZ signature");

    IMAGE_NT_HEADERS64 nt{};
    ok &= check(ytxw::wow64::read(process, base + dos.e_lfanew, &nt,
                                  sizeof(nt)),
                "read IMAGE_NT_HEADERS64");
    std::printf("machine=%x magic=%x\n", nt.FileHeader.Machine,
                nt.OptionalHeader.Magic);
    ok &= check(nt.Signature == IMAGE_NT_SIGNATURE &&
                    nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
                    nt.OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC,
                "PE32+ headers");

    for (int parity = 0; parity <= 1; parity++) {
        const bool shifted = parity != 0;
        const char *tag = shifted ? "shifted ESP" : "aligned ESP";
        std::printf("--- stack parity: %s ---\n", tag);

        uint64_t remote = 0;
        AllocArgs alloc{process, &remote, 0x1000, PAGE_READWRITE, false};
        bool alloc_ok = run_probe(shifted, probe_allocate, &alloc) &&
                        remote != 0;
        ok &= check(alloc_ok, shifted ? "allocate, shifted ESP"
                                      : "allocate, aligned ESP");
        if (!alloc_ok) continue;
        std::printf("remote=%llx\n", (unsigned long long)remote);

        uint64_t pattern = 0x1122334455667788ull;
        RwArgs write_args{process, remote, &pattern, sizeof(pattern), false};
        run_probe(shifted, probe_write, &write_args);
        ok &= check(write_args.ok, shifted ? "write, shifted ESP"
                                           : "write, aligned ESP");

        uint64_t readback = 0;
        RwArgs read_args{process, remote, &readback, sizeof(readback), false};
        run_probe(shifted, probe_read, &read_args);
        ok &= check(read_args.ok && readback == pattern,
                    shifted ? "read, shifted ESP" : "read, aligned ESP");

        uint32_t old_protect = 0;
        ProtectArgs protect_args{process, remote, 0x1000, PAGE_READONLY,
                                 &old_protect, false};
        run_probe(shifted, probe_protect, &protect_args);
        ok &= check(protect_args.ok && old_protect == PAGE_READWRITE,
                    shifted ? "protect, shifted ESP"
                            : "protect, aligned ESP");

        alignas(16) ytxw::wow64::MemoryBasicInformation64 mbi{};
        QueryArgs query_args{process, remote, &mbi, false};
        run_probe(shifted, probe_query, &query_args);
        std::printf("query state=%x protect=%x\n", mbi.State, mbi.Protect);
        ok &= check(query_args.ok && mbi.State == MEM_COMMIT &&
                        mbi.Protect == PAGE_READONLY,
                    shifted ? "query, shifted ESP" : "query, aligned ESP");

        uint64_t stub = 0;
        AllocArgs stub_alloc{process, &stub, 0x1000, PAGE_EXECUTE_READWRITE,
                             false};
        run_probe(shifted, probe_allocate, &stub_alloc);
        ok &= check(stub_alloc.ok && stub != 0,
                    shifted ? "allocate thread stub, shifted ESP"
                            : "allocate thread stub, aligned ESP");

        const uint8_t thread_code[3] = {0x33, 0xC0, 0xC3}; // xor eax,eax; ret
        RwArgs stub_write{process, stub, (void *)thread_code,
                          sizeof(thread_code), false};
        run_probe(shifted, probe_write, &stub_write);

        HANDLE thread = nullptr;
        ThreadArgs thread_args{process, stub, 0, &thread, false};
        run_probe(shifted, probe_create_thread, &thread_args);
        bool thread_exit_ok = false;
        if (thread_args.ok && thread) {
            thread_exit_ok =
                WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0;
            DWORD exit_code = 1;
            GetExitCodeThread(thread, &exit_code);
            thread_exit_ok = thread_exit_ok && exit_code == 0;
            CloseHandle(thread);
        }
        ok &= check(thread_exit_ok, shifted ? "create remote thread, shifted ESP"
                                            : "create remote thread, aligned ESP");
        ReleaseArgs stub_release{process, stub, 0x1000, false};
        run_probe(shifted, probe_release, &stub_release);

        // Deliberately 4 mod 8: the wrapper must bounce an unaligned caller
        // buffer instead of handing it straight to the WOW64 query.
        alignas(16) uint8_t pbi_storage
            [sizeof(ytxw::wow64::ProcessBasicInformation64) + 8] = {};
        ytxw::wow64::ProcessBasicInformation64 *pbi =
            (ytxw::wow64::ProcessBasicInformation64 *)(pbi_storage + 4);
        InfoArgs info_args{process, 0, pbi, sizeof(*pbi), false};
        run_probe(shifted, probe_query_information, &info_args);
        ok &= check(info_args.ok && pbi->PebBaseAddress != 0,
                    shifted ? "query unaligned PBI, shifted ESP"
                            : "query unaligned PBI, aligned ESP");

        // The PEB64 walk also stores 64-bit locals; run it after a known
        // parity shift to cover module_base/module_size end to end.
        ModuleArgs module_args{process, "cmd.exe", 0, false};
        run_probe(shifted, probe_module_base, &module_args);
        ok &= check(module_args.ok && module_args.base == base,
                    shifted ? "PEB64 walk, shifted ESP"
                            : "PEB64 walk, aligned ESP");

        ReleaseArgs release_args{process, remote, 0x1000, false};
        run_probe(shifted, probe_release, &release_args);
        std::printf("release=%d\n", release_args.ok ? 1 : 0);
        ok &= check(release_args.ok, shifted ? "release, shifted ESP"
                                             : "release, aligned ESP");
    }

    TerminateProcess(target.hProcess, 0);
    CloseHandle(target.hProcess);
    CloseHandle(process);

    std::printf(ok ? "WOW64 GATE PASS\n" : "WOW64 GATE FAIL\n");
    return ok ? 0 : 1;
}
