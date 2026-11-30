#include "tb/phys.h"

#include <windows.h>
#include <winternl.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" NTSTATUS NTAPI NtQuerySystemInformation(SYSTEM_INFORMATION_CLASS, PVOID, ULONG, PULONG);

namespace tb {
namespace {

struct SpfHeader {
    ULONG version;
    ULONG magic;
    ULONG info_class;
    void* data;
    ULONG length;
};

struct PfnRange {
    ULONG_PTR base_pfn;
    ULONG_PTR page_count;
};

struct PfnRanges {
    ULONG version;
    ULONG flags;
    ULONG range_count;
    PfnRange ranges[1];
};

struct PfnRangesV1 {
    ULONG version;
    ULONG range_count;
    PfnRange ranges[1];
};

struct MemoryList {
    SIZE_T unused, free, modified, modified_no_write, bad;
    SIZE_T by_priority[8];
    SIZE_T repurposed[8];
    SIZE_T modified_page_file;
};

struct PfnEntry {
    uint64_t reserved;
    SIZE_T page_frame_index;
    union {
        void* file_object;
        void* virtual_address;
    } u;
};

struct PfnRequest {
    ULONG version;
    ULONG flags;
    SIZE_T count;
    MemoryList mem;
    PfnEntry entries[1];
};

static_assert(offsetof(PfnRequest, entries) == 192);
static_assert(sizeof(PfnEntry) == 24);

NTSTATUS spf(ULONG info_class, void* data, ULONG length, PULONG returned) {
    SpfHeader header = {45, 0x6B756843, info_class, data, length};
    return NtQuerySystemInformation((SYSTEM_INFORMATION_CLASS)79, &header, sizeof(header), returned);
}

bool read_ranges(std::vector<PfnRange>& out) {
    std::vector<uint8_t> buffer(0x100);
    auto* ranges = reinterpret_cast<PfnRanges*>(buffer.data());
    ranges->version = 2;
    ranges->flags = 0;

    ULONG needed = 0;
    NTSTATUS status = spf(17, buffer.data(), (ULONG)buffer.size(), &needed);

    if (status == (NTSTATUS)0xC000000D) {
        std::vector<uint8_t> legacy(0x100);
        auto* v1 = reinterpret_cast<PfnRangesV1*>(legacy.data());
        v1->version = 1;
        status = spf(17, legacy.data(), (ULONG)legacy.size(), &needed);
        if (status == (NTSTATUS)0xC0000023 || status == (NTSTATUS)0xC0000004) {
            legacy.resize(needed);
            v1 = reinterpret_cast<PfnRangesV1*>(legacy.data());
            v1->version = 1;
            status = spf(17, legacy.data(), (ULONG)legacy.size(), &needed);
        }
        if (status < 0) return false;
        v1 = reinterpret_cast<PfnRangesV1*>(legacy.data());
        for (ULONG i = 0; i < v1->range_count; ++i) out.push_back(v1->ranges[i]);
        return !out.empty();
    }

    if (status == (NTSTATUS)0xC0000023 || status == (NTSTATUS)0xC0000004) {
        buffer.resize(needed);
        ranges = reinterpret_cast<PfnRanges*>(buffer.data());
        ranges->version = 2;
        ranges->flags = 0;
        status = spf(17, buffer.data(), (ULONG)buffer.size(), &needed);
        if (status < 0) return false;
    } else if (status < 0) {
        return false;
    }

    ranges = reinterpret_cast<PfnRanges*>(buffer.data());
    for (ULONG i = 0; i < ranges->range_count; ++i) out.push_back(ranges->ranges[i]);
    return !out.empty();
}

constexpr size_t kChunk = 4096;

bool query_chunk(ULONG_PTR base_pfn, uint32_t count, std::vector<uint8_t>& scratch) {
    size_t length = 192 + (size_t)count * 24;
    scratch.assign(length, 0);
    auto* request = reinterpret_cast<PfnRequest*>(scratch.data());
    request->version = 1;
    request->flags = 1;
    request->count = count;
    for (uint32_t i = 0; i < count; ++i) request->entries[i].page_frame_index = base_pfn + i;

    ULONG needed = 0;
    return spf(6, scratch.data(), (ULONG)scratch.size(), &needed) >= 0;
}

} // namespace

bool Phys::BuildMap() {
    std::vector<PfnRange> ranges;
    if (!read_ranges(ranges)) return false;

    size_t total = 0;
    for (const auto& range : ranges) total += range.page_count;

    map_.clear();
    map_.reserve(total);

    std::vector<uint8_t> scratch;
    for (const auto& range : ranges) {
        for (ULONG_PTR pfn = range.base_pfn; pfn < range.base_pfn + range.page_count; pfn += kChunk) {
            uint32_t count = (uint32_t)std::min<ULONG_PTR>(kChunk, range.base_pfn + range.page_count - pfn);
            if (!query_chunk(pfn, count, scratch)) continue;
            auto* request = reinterpret_cast<PfnRequest*>(scratch.data());
            for (uint32_t i = 0; i < count; ++i) {
                uint64_t va = (uint64_t)request->entries[i].u.virtual_address;
                // The union holds a FileObject pointer for file-backed pages.
                // Those keys must not be rounded down into a page VA: that is
                // what made stale entries shadow real ones. A real mapping is
                // page aligned and canonical.
                if (!va || (va & 0xFFF)) continue;
                if (va < 0x10000) continue;
                if (va > 0x00007FFFFFFFFFFFULL && va < 0xFFFF800000000000ULL) continue;
                uint64_t pa = (uint64_t)request->entries[i].page_frame_index << 12;
                map_.push_back({va, pa});
            }
        }
    }

    // Keep duplicates: equal VAs from different pages are the stale-vs-live
    // case, and the caller decides which one is real.
    std::sort(map_.begin(), map_.end(), [](const Entry& a, const Entry& b) { return a.va < b.va; });
    return !map_.empty();
}

bool Phys::Translate(uint64_t va, uint64_t& pa) const {
    uint64_t page = va & ~0xFFFull;
    auto it = std::lower_bound(map_.begin(), map_.end(), page,
                               [](const Entry& entry, uint64_t value) { return entry.va < value; });
    if (it == map_.end() || it->va != page) return false;
    pa = it->pa + (va & 0xFFF);
    return true;
}

size_t Phys::Candidates(uint64_t va, uint64_t* out, size_t max) const {
    uint64_t page = va & ~0xFFFull;
    auto it = std::lower_bound(map_.begin(), map_.end(), page,
                               [](const Entry& entry, uint64_t value) { return entry.va < value; });
    size_t count = 0;
    for (; it != map_.end() && it->va == page && count < max; ++it, ++count)
        out[count] = it->pa;
    return count;
}

void Phys::Prefer(uint64_t va, uint64_t pa) const {
    uint64_t page = va & ~0xFFFull;
    auto first = std::lower_bound(map_.begin(), map_.end(), page,
                                  [](const Entry& entry, uint64_t value) { return entry.va < value; });
    for (auto it = first; it != map_.end() && it->va == page; ++it) {
        if (it->pa != pa) continue;
        std::iter_swap(first, it);
        return;
    }
}

bool Phys::Read(uint64_t va, void* dst, size_t len) const {
    auto* out = static_cast<uint8_t*>(dst);
    while (len) {
        uint32_t offset = (uint32_t)(va & 0xFFF);
        uint32_t chunk = (uint32_t)(len > 0x1000 - offset ? 0x1000 - offset : len);
        uint64_t pa = 0;
        if (!Translate(va, pa)) return false;
        if (!drv_.ReadPhys(pa, out, chunk)) return false;
        va += chunk;
        out += chunk;
        len -= chunk;
    }
    return true;
}

bool Phys::Write(uint64_t va, const void* src, size_t len) const {
    auto* in = static_cast<const uint8_t*>(src);
    while (len) {
        uint32_t offset = (uint32_t)(va & 0xFFF);
        uint32_t chunk = (uint32_t)(len > 0x1000 - offset ? 0x1000 - offset : len);
        uint64_t pa = 0;
        if (!Translate(va, pa)) return false;
        if (!drv_.WritePhys(pa, in, chunk)) return false;
        va += chunk;
        in += chunk;
        len -= chunk;
    }
    return true;
}

} // namespace tb



