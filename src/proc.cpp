#include "tb/proc.h"

#include <windows.h>
#include <winternl.h>

#include <cstring>
#include <vector>

extern "C" NTSTATUS NTAPI NtQuerySystemInformation(SYSTEM_INFORMATION_CLASS, PVOID, ULONG, PULONG);

namespace tb {
namespace {

struct RemoteString {
    uint16_t length;
    uint16_t maximum;
    uint32_t padding;
    uint64_t buffer;
};
static_assert(sizeof(RemoteString) == 16);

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
static_assert(offsetof(ProcessInfo, image_name) == 0x38);
static_assert(offsetof(ProcessInfo, unique_pid) == 0x50);

// Stable x64 layout since 1607.
constexpr uint64_t kPebLdr = 0x18;
constexpr uint64_t kLdrMemoryOrder = 0x20;
constexpr uint64_t kEntryLinks = 0x10;
constexpr uint64_t kEntryDllBase = 0x30;
constexpr uint64_t kEntrySize = 0x40;
constexpr uint64_t kEntryBaseName = 0x58;

bool tail_matches(const wchar_t* path, size_t length, const wchar_t* name) {
    size_t name_len = wcslen(name);
    if (length < name_len) return false;
    return _wcsnicmp(path + (length - name_len), name, name_len) == 0;
}

} // namespace

uint32_t FindPid(const wchar_t* image_name) {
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

Proc::~Proc() {
    if (handle_) CloseHandle(handle_);
}

bool Proc::Open() {
    if (handle_) return true;
    handle_ = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid_);
    return handle_ != nullptr;
}

bool Proc::Peb(uint64_t& out) const {
    if (!handle_) return false;
    PROCESS_BASIC_INFORMATION pbi = {};
    ULONG needed = 0;
    if (NtQueryInformationProcess(handle_, ProcessBasicInformation, &pbi, sizeof(pbi), &needed) < 0) return false;
    out = (uint64_t)pbi.PebBaseAddress;
    return out != 0;
}

bool Proc::FindModule(const Phys& phys, const wchar_t* name, Module& out) const {
    uint64_t peb = 0;
    if (!Peb(peb)) return false;

    uint64_t ldr = 0;
    if (!phys.Read(peb + kPebLdr, ldr) || !ldr) return false;

    uint64_t list_head = ldr + kLdrMemoryOrder;
    uint64_t link = 0;
    if (!phys.Read(list_head, link)) return false;

    for (int guard = 0; guard < 512 && link && link != list_head; ++guard) {
        uint64_t entry = link - kEntryLinks;

        uint64_t base = 0;
        uint32_t image_size = 0;
        RemoteString module_name = {};
        phys.Read(entry + kEntryDllBase, base);
        phys.Read(entry + kEntrySize, image_size);
        phys.Read(entry + kEntryBaseName, module_name);

        if (module_name.length && module_name.buffer) {
            wchar_t local[160] = {};
            uint32_t chars = module_name.length / sizeof(wchar_t);
            if (chars && chars < 160 &&
                phys.Read(module_name.buffer, local, chars * sizeof(wchar_t))) {
                local[chars] = 0;
                if (tail_matches(local, chars, name)) {
                    out.base = base;
                    out.size = image_size;
                    return base != 0;
                }
            }
        }

        uint64_t next = 0;
        if (!phys.Read(link, next)) return false;
        link = next;
    }
    return false;
}

} // namespace tb






