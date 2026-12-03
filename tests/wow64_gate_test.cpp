#include <windows.h>

#include <cstdio>
#include <cstring>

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

} // namespace

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    AddVectoredExceptionHandler(1, crash_logger);
    if (!ytxw::wow64::available()) {
        std::printf("[FAIL] wow64 helper unavailable\n");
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
            PROCESS_QUERY_INFORMATION,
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

    uint64_t remote = 0;
    ok &= check(ytxw::wow64::allocate(process, &remote, 0x1000,
                                      PAGE_READWRITE),
                "allocate in 64-bit target");
    std::printf("remote=%llx\n", (unsigned long long)remote);

    uint64_t pattern = 0x1122334455667788ull;
    ok &= check(ytxw::wow64::write(process, remote, &pattern,
                                   sizeof(pattern)),
                "write to 64-bit target");
    uint64_t readback = 0;
    ok &= check(ytxw::wow64::read(process, remote, &readback,
                                  sizeof(readback)),
                "read back from 64-bit target");
    ok &= check(readback == pattern, "readback matches");

    uint32_t old_protect = 0;
    bool protected_ok = ytxw::wow64::protect(
        process, remote, 0x1000, PAGE_READONLY, &old_protect);
    std::printf("protect=%d old=%x\n", protected_ok ? 1 : 0, old_protect);
    ok &= check(protected_ok && old_protect == PAGE_READWRITE,
                "protect via 0x33 gate");

    ytxw::wow64::MemoryBasicInformation64 mbi{};
    bool query_ok = ytxw::wow64::query(process, remote, &mbi);
    std::printf("query=%d state=%x protect=%x\n", query_ok ? 1 : 0,
                mbi.State, mbi.Protect);
    ok &= check(query_ok && mbi.State == MEM_COMMIT &&
                    mbi.Protect == PAGE_READONLY,
                "query via 0x33 gate");

    bool released = ytxw::wow64::release(process, remote, 0x1000);
    std::printf("release=%d\n", released ? 1 : 0);
    ok &= check(released, "release via 0x33 gate");

    TerminateProcess(target.hProcess, 0);
    CloseHandle(target.hProcess);
    CloseHandle(process);

    std::printf(ok ? "WOW64 GATE PASS\n" : "WOW64 GATE FAIL\n");
    return ok ? 0 : 1;
}
