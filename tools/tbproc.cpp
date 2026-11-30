// Full translation chain against the mock:
//   low-stub CR3 -> EPROCESS -> process CR3 -> PEB -> module list -> state page
#include <windows.h>
#include <psapi.h>
#include <winternl.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "mock_game.h"
#include "tb/directio.h"
#include "tb/driver.h"

extern "C" NTSTATUS NTAPI NtQuerySystemInformation(SYSTEM_INFORMATION_CLASS, PVOID, ULONG, PULONG);

namespace {

constexpr uint64_t kPageMask = ~0xFFFull;

struct HandleEntry {
    void* object;
    ULONG_PTR pid;
    ULONG_PTR handle;
    ULONG access;
    USHORT creator;
    USHORT type;
    ULONG attributes;
    ULONG reserved;
};

struct HandleSnapshot {
    ULONG_PTR count;
    ULONG_PTR reserved;
    HandleEntry entries[1];
};

struct RemoteString {
    uint16_t length;
    uint16_t maximum;
    uint32_t padding;
    uint64_t buffer;
};

struct ProcessInfo {
    ULONG next;
    ULONG thread_count;
    LARGE_INTEGER working_set_private;
    ULONG hard_faults;
    ULONG thread_high_water;
    ULONGLONG cycle_time;
    LARGE_INTEGER create_time;
    LARGE_INTEGER user_time;
    LARGE_INTEGER kernel_time;
    UNICODE_STRING image_name;
    LONG base_priority;
    ULONG pad;
    ULONG_PTR unique_pid;
};

class Paging {
public:
    Paging(tb::DirectIo& io, uint64_t cr3) : io_(io), cr3_(cr3 & 0x000FFFFFFFFFF000ull) {}

    bool Read(uint64_t va, void* dst, size_t len) {
        auto* out = static_cast<uint8_t*>(dst);
        while (len) {
            uint64_t pa = 0;
            if (!Translate(va, pa)) return false;
            uint32_t chunk = (uint32_t)(len > 0x1000 - (va & 0xFFF) ? 0x1000 - (va & 0xFFF) : len);
            if (!io_.Read(pa, out, chunk)) return false;
            va += chunk;
            out += chunk;
            len -= chunk;
        }
        return true;
    }

    template <class T>
    bool Read(uint64_t va, T& value) {
        return Read(va, &value, sizeof(T));
    }

    bool Translate(uint64_t va, uint64_t& pa) {
        uint64_t table = cr3_;
        for (int level = 0; level < 3; ++level) {
            uint32_t index = (uint32_t)((va >> (39 - level * 9)) & 0x1FF);
            uint64_t entry = 0;
            if (!io_.Read(table + index * 8, &entry, 8)) return false;
            if (!(entry & 1)) return false;
            if (level == 1 && (entry & 0x80)) {
                pa = (entry & 0x000FFFFFC0000000ull) | (va & 0x3FFFFFFFull);
                return true;
            }
            if (level == 2 && (entry & 0x80)) {
                pa = (entry & 0x000FFFFFFFE00000ull) | (va & 0x1FFFFFull);
                return true;
            }
            table = entry & 0x000FFFFFFFFFF000ull;
        }
        uint32_t index = (uint32_t)((va >> 12) & 0x1FF);
        uint64_t entry = 0;
        if (!io_.Read(table + index * 8, &entry, 8)) return false;
        if (!(entry & 1)) return false;
        pa = (entry & 0x000FFFFFFFFFF000ull) | (va & 0xFFF);
        return true;
    }

private:
    tb::DirectIo& io_;
    uint64_t cr3_;
};

uint64_t kernel_base() {
    LPVOID bases[8] = {};
    DWORD needed = 0;
    if (!EnumDeviceDrivers(bases, sizeof(bases), &needed) || !bases[0]) return 0;
    return (uint64_t)bases[0];
}

uint64_t find_low_stub_cr3(tb::DirectIo& io) {
    std::vector<uint8_t> low(0x100000);
    if (!io.Read(0, low.data(), (uint32_t)low.size())) return 0;
    for (uint32_t o = 0; o < 0x100000; o += 0x1000) {
        uint64_t jmp = 0, target = 0, cr3 = 0;
        std::memcpy(&jmp, low.data() + o, 8);
        if ((jmp & 0xFFFFFFFFFFFF00FFull) != 0x00000001000600E9ull) continue;
        std::memcpy(&target, low.data() + o + 0x70, 8);
        if ((target & 0xFFFFF80000000003ull) != 0xFFFFF80000000000ull) continue;
        std::memcpy(&cr3, low.data() + o + 0xA0, 8);
        if (cr3 & 0xFFFFFF0000000FFFull) continue;
        return cr3;
    }
    return 0;
}

uint64_t object_for_handle(HANDLE handle) {
    ULONG size = 0x10000;
    std::vector<uint8_t> buffer;
    NTSTATUS status = (NTSTATUS)0xC0000004;
    for (int attempt = 0; attempt < 8; ++attempt) {
        buffer.resize(size);
        status = NtQuerySystemInformation((SYSTEM_INFORMATION_CLASS)64, buffer.data(),
                                          (ULONG)buffer.size(), &size);
        if (status != (NTSTATUS)0xC0000004 && status != (NTSTATUS)0xC0000023) break;
        size += 0x10000;
    }
    if (status < 0) return 0;
    auto* snapshot = reinterpret_cast<HandleSnapshot*>(buffer.data());
    for (ULONG_PTR i = 0; i < snapshot->count; ++i) {
        const auto& entry = snapshot->entries[i];
        if (entry.pid == (ULONG_PTR)GetCurrentProcessId() && entry.handle == (ULONG_PTR)handle)
            return (uint64_t)entry.object;
    }
    return 0;
}

bool tail_matches(const wchar_t* path, size_t length, const wchar_t* name) {
    size_t name_len = wcslen(name);
    if (length < name_len) return false;
    return _wcsnicmp(path + (length - name_len), name, name_len) == 0;
}

bool find_module(Paging& user, uint64_t peb, const wchar_t* name, uint64_t& base, uint32_t& size) {
    uint64_t ldr = 0;
    if (!user.Read(peb + 0x18, ldr) || !ldr) return false;
    uint64_t head = ldr + 0x20;
    uint64_t link = 0;
    if (!user.Read(head, link)) return false;

    for (int guard = 0; guard < 512 && link && link != head; ++guard) {
        uint64_t entry = link - 0x10;
        uint64_t module_base = 0;
        uint32_t module_size = 0;
        RemoteString module_name = {};
        user.Read(entry + 0x30, module_base);
        user.Read(entry + 0x40, module_size);
        user.Read(entry + 0x58, module_name);
        if (module_name.length && module_name.buffer && module_name.length < 260) {
            wchar_t local[160] = {};
            uint32_t chars = module_name.length / sizeof(wchar_t);
            if (chars < 160 && user.Read(module_name.buffer, local, chars * sizeof(wchar_t))) {
                local[chars] = 0;
                if (tail_matches(local, chars, name)) {
                    base = module_base;
                    size = module_size;
                    return module_base != 0;
                }
            }
        }
        uint64_t next = 0;
        if (!user.Read(link, next)) return false;
        link = next;
    }
    return false;
}

bool read_state(const std::wstring& dir, uint64_t& va) {
    FILE* file = nullptr;
    _wfopen_s(&file, (dir + L"mock_state.txt").c_str(), L"r");
    if (!file) return false;
    unsigned long long value = 0;
    unsigned long pid = 0;
    int count = fscanf_s(file, "%llx %lu", &value, &pid);
    fclose(file);
    va = value;
    return count >= 1 && va != 0;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    const wchar_t* image = L"DirectIo64.sys";
    for (int i = 1; i < argc; ++i)
        if (wcscmp(argv[i], L"--image") == 0 && i + 1 < argc) image = argv[++i];

    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe;
    size_t slash = dir.find_last_of(L'\\');
    if (slash == std::wstring::npos) return 2;
    dir.resize(slash + 1);

    std::wstring game_path = dir + L"mock_game.exe";
    DeleteFileW((dir + L"mock_state.txt").c_str());
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION child = {};
    std::wstring command = game_path;
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE,
                        nullptr, dir.c_str(), &si, &child)) {
        printf("spawn failed %lu\n", GetLastError());
        return 2;
    }
    printf("mock_game pid=%lu\n", child.dwProcessId);

    uint64_t state_va = 0;
    for (int i = 0; i < 60 && !read_state(dir, state_va); ++i) Sleep(100);
    printf("state va=%llx\n", (unsigned long long)state_va);

    tb::DirectIo io;
    if (!io.Load(image)) {
        printf("load failed\n");
        TerminateProcess(child.hProcess, 0);
        return 1;
    }

    uint64_t cr3 = find_low_stub_cr3(io);
    printf("system cr3=%llx\n", (unsigned long long)cr3);
    if (!cr3) {
        io.Stop();
        TerminateProcess(child.hProcess, 0);
        return 1;
    }

    Paging system(io, cr3);
    uint64_t nt = kernel_base();
    uint64_t nt_pa = 0;
    uint16_t mz = 0;
    system.Translate(nt, nt_pa);
    system.Read(nt, &mz, 2);
    printf("nt=%llx pa=%llx mz=%04x\n", (unsigned long long)nt, (unsigned long long)nt_pa, mz);

    uint64_t eprocess = object_for_handle(child.hProcess);
    printf("eprocess va=%llx\n", (unsigned long long)eprocess);
    uint64_t process_cr3 = 0;
    system.Read(eprocess + 0x28, process_cr3);
    process_cr3 &= 0x000FFFFFFFFFF000ull;
    printf("process cr3=%llx\n", (unsigned long long)process_cr3);

    Paging user(io, process_cr3);
    PROCESS_BASIC_INFORMATION pbi = {};
    ULONG needed = 0;
    NtQueryInformationProcess(child.hProcess, ProcessBasicInformation, &pbi, sizeof(pbi), &needed);
    uint64_t peb = (uint64_t)pbi.PebBaseAddress;
    uint64_t image_base = 0;
    user.Read(peb + 0x10, image_base);
    printf("peb=%llx image_base=%llx\n", (unsigned long long)peb, (unsigned long long)image_base);

    uint64_t module_base = 0;
    uint32_t module_size = 0;
    bool found = find_module(user, peb, L"mock_game.exe", module_base, module_size);
    printf("module base=%llx size=%x found=%d\n", (unsigned long long)module_base, module_size,
           (int)found);

    GameState state = {};
    bool state_ok = user.Read(state_va, state);
    printf("state read=%d magic=%08x health=%u\n", (int)state_ok, state.magic, state.health);

    uint64_t state_pa = 0;
    bool have_pa = user.Translate(state_va, state_pa);
    printf("state pa=%llx translated=%d\n", (unsigned long long)state_pa, (int)have_pa);

    tb::Driver writer;
    bool write_ok = false;
    if (have_pa && writer.Load() == tb::Driver::Status::Ok) {
        uint32_t value = 1337;
        write_ok = writer.WritePhys(state_pa + offsetof(GameState, health),
                                    &value, sizeof(value));
    }
    GameState after = {};
    bool after_ok = user.Read(state_va, after);
    printf("write=%d health=%u\n", (int)write_ok, after.health);
    state_ok = state_ok && after_ok && after.health == 1337;

    io.Stop();
    TerminateProcess(child.hProcess, 0);
    CloseHandle(child.hProcess);
    CloseHandle(child.hThread);
    return (found && state_ok && state.magic == GAME_MAGIC) ? 0 : 1;
}




