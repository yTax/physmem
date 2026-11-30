#include "tb/engine.h"

#include <winternl.h>
#include <psapi.h>

#include <cstring>
#include <vector>

extern "C" NTSTATUS NTAPI NtQuerySystemInformation(SYSTEM_INFORMATION_CLASS, PVOID, ULONG, PULONG);

namespace tb {
namespace {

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

bool tail_matches(const wchar_t* path, size_t length, const wchar_t* name) {
    size_t name_len = wcslen(name);
    if (length < name_len) return false;
    return _wcsnicmp(path + (length - name_len), name, name_len) == 0;
}

uint32_t find_pid(const wchar_t* image_name) {
    ULONG size = 0x10000;
    std::vector<uint8_t> buffer;
    NTSTATUS status = (NTSTATUS)0xC0000004;
    for (int attempt = 0; attempt < 8; ++attempt) {
        buffer.resize(size);
        status = NtQuerySystemInformation((SYSTEM_INFORMATION_CLASS)5, buffer.data(),
                                          (ULONG)buffer.size(), &size);
        if (status != (NTSTATUS)0xC0000004 && status != (NTSTATUS)0xC0000023) break;
        size += 0x10000;
    }
    if (status < 0) return 0;

    uint8_t* cursor = buffer.data();
    for (;;) {
        auto* info = reinterpret_cast<ProcessInfo*>(cursor);
        if (info->image_name.Buffer && info->image_name.Length) {
            const wchar_t* name = info->image_name.Buffer;
            size_t chars = info->image_name.Length / sizeof(wchar_t);
            if (tail_matches(name, chars, image_name)) return (uint32_t)info->unique_pid;
        }
        if (!info->next) break;
        cursor += info->next;
    }
    return 0;
}

uint64_t eprocess_for_handle(HANDLE handle) {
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

uint64_t low_stub_cr3(DirectIo& io) {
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

uint64_t DriverBase(const wchar_t* name) {
    LPVOID bases[256] = {};
    DWORD needed = 0;
    if (!EnumDeviceDrivers(bases, sizeof(bases), &needed)) return 0;
    size_t count = needed / sizeof(LPVOID);
    if (count > 256) count = 256;
    for (size_t i = 0; i < count; ++i) {
        wchar_t base_name[MAX_PATH] = {};
        if (!GetDeviceDriverBaseNameW(bases[i], base_name, MAX_PATH)) continue;
        if (_wcsicmp(base_name, name) == 0) return (uint64_t)bases[i];
    }
    return 0;
}

bool read_module(Paging& paging, uint64_t peb, const wchar_t* name, ModuleInfo& out) {    uint64_t ldr = 0;
    if (!paging.Read(peb + 0x18, ldr) || !ldr) return false;

    uint64_t head = ldr + 0x20;
    uint64_t link = 0;
    if (!paging.Read(head, link)) return false;

    for (int guard = 0; guard < 512 && link && link != head; ++guard) {
        uint64_t entry = link - 0x10;
        uint64_t base = 0;
        uint32_t size = 0;
        RemoteString module_name = {};
        paging.Read(entry + 0x30, base);
        paging.Read(entry + 0x40, size);
        paging.Read(entry + 0x58, module_name);
        if (module_name.length && module_name.buffer && module_name.length < 260) {
            wchar_t local[160] = {};
            uint32_t chars = module_name.length / sizeof(wchar_t);
            if (chars < 160 && paging.Read(module_name.buffer, local, chars * sizeof(wchar_t))) {
                local[chars] = 0;
                if (tail_matches(local, chars, name)) {
                    out.base = base;
                    out.size = size;
                    return base != 0;
                }
            }
        }
        uint64_t next = 0;
        if (!paging.Read(link, next)) return false;
        link = next;
    }
    return false;
}

} // namespace

Engine::~Engine() {
    Detach();
}

void Engine::Detach() {
    user_.reset();
    system_.reset();
    if (process_) {
        CloseHandle(process_);
        process_ = nullptr;
    }
    io_.Stop();
    pid_ = 0;
    system_cr3_ = 0;
    process_cr3_ = 0;
    peb_ = 0;
}

bool Engine::Attach(const wchar_t* process_name, const wchar_t* directio_path) {
    uint32_t pid = find_pid(process_name);
    if (!pid) return false;
    return Connect(pid, directio_path);
}

bool Engine::AttachPid(uint32_t pid, const wchar_t* directio_path) {
    return Connect(pid, directio_path);
}

bool Engine::Connect(uint32_t pid, const wchar_t* directio_path) {
    Detach();
    if (!io_.Load(directio_path)) return false;

    system_cr3_ = low_stub_cr3(io_);
    if (!system_cr3_) return false;
    system_ = std::make_unique<Paging>(&io_, system_cr3_);

    process_ = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process_) return false;

    uint64_t eprocess = eprocess_for_handle(process_);
    if (!eprocess) return false;

    uint64_t cr3 = 0;
    if (!system_->Read(eprocess + 0x28, cr3) || !cr3) return false;
    process_cr3_ = cr3 & 0x000FFFFFFFFFF000ull;

    PROCESS_BASIC_INFORMATION pbi = {};
    ULONG needed = 0;
    if (NtQueryInformationProcess(process_, ProcessBasicInformation, &pbi, sizeof(pbi), &needed) < 0)
        return false;
    peb_ = (uint64_t)pbi.PebBaseAddress;

    user_ = std::make_unique<Paging>(&io_, process_cr3_);
    pid_ = pid;
    return true;
}

bool Engine::Module(const wchar_t* name, ModuleInfo& out) {
    if (!user_) return false;
    return read_module(*user_, peb_, name, out);
}

bool Engine::Read(uint64_t va, void* dst, size_t len) {
    return user_ && user_->Read(va, dst, len);
}

bool Engine::EnableWrites() {
    if (!system_) return false;
    uint64_t base = DriverBase(io_.module_name().c_str());
    if (!base) return false;

    // cmp byte ptr [rcx+0x2C], sil at RVA 0x35FE. If the bytes don't match,
    // this isn't the build the patch was written for.
    uint8_t signature[4] = {};
    if (!system_->Read(base + 0x35FE, signature, sizeof(signature))) return false;
    const uint8_t expected[4] = {0x40, 0x38, 0x71, 0x2C};
    if (std::memcmp(signature, expected, sizeof(expected)) != 0) return false;

    // Clear bit 2 of the displacement at 0x3601 so the gate reads 0x28
    // instead of 0x2C and skips the tag and vendor checks.
    uint64_t pa = 0;
    if (!system_->Translate(base + 0x3601, pa)) return false;
    if (!io_.BitClear(pa, 2)) return false;

    DirectIo::Request request = {};
    void* view = io_.Map(0x1000, request, true);
    if (!view) return false;
    io_.Unmap(request);
    writes_ = true;
    return true;
}

bool Engine::Write(uint64_t va, const void* src, size_t len) {
    if (!user_ || !writes_) return false;
    auto* in = static_cast<const uint8_t*>(src);
    while (len) {
        uint64_t pa = 0;
        if (!user_->Translate(va, pa)) return false;
        uint32_t offset = (uint32_t)(va & 0xFFF);
        uint32_t chunk = (uint32_t)(len > 0x1000 - offset ? 0x1000 - offset : len);
        if (!io_.Write(pa, in, chunk)) return false;
        va += chunk;
        in += chunk;
        len -= chunk;
    }
    return true;
}

bool Engine::Scan(const ModuleInfo& module, const char* pattern, const char* mask, uint64_t& hit) {
    if (!user_ || !module.base || !module.size || !pattern || !mask) return false;
    size_t length = strlen(mask);
    if (!length || length > 0x1000) return false;

    std::vector<uint8_t> page(0x1000);
    for (uint64_t offset = 0; offset < module.size; offset += 0x1000) {
        uint64_t va = module.base + offset;
        if (!user_->Read(va, page.data(), 0x1000)) continue;
        for (uint32_t i = 0; i + length <= 0x1000; ++i) {
            bool match = true;
            for (size_t j = 0; j < length; ++j) {
                if (mask[j] == 'x' && page[i + j] != (uint8_t)pattern[j]) {
                    match = false;
                    break;
                }
            }
            if (match) {
                hit = va + i;
                return true;
            }
        }
    }
    return false;
}

} // namespace tb







