#include "tb/paging.h"

#include <cstring>

namespace tb {

bool Paging::Translate(uint64_t va, uint64_t& pa) {
    uint64_t table = cr3_;
    for (int level = 0; level < 3; ++level) {
        uint32_t index = (uint32_t)((va >> (39 - level * 9)) & 0x1FF);
        uint64_t entry = 0;
        if (!io_->Read(table + index * 8, &entry, 8)) return false;
        if (!(entry & 1)) return false;
        if (level == 1 && (entry & 0x80)) { // 1 GB page
            pa = (entry & 0x000FFFFFC0000000ull) | (va & 0x3FFFFFFFull);
            return true;
        }
        if (level == 2 && (entry & 0x80)) { // 2 MB page
            pa = (entry & 0x000FFFFFFFE00000ull) | (va & 0x1FFFFFull);
            return true;
        }
        table = entry & 0x000FFFFFFFFFF000ull;
    }
    uint32_t index = (uint32_t)((va >> 12) & 0x1FF);
    uint64_t entry = 0;
    if (!io_->Read(table + index * 8, &entry, 8)) return false;
    if (!(entry & 1)) return false;
    pa = (entry & 0x000FFFFFFFFFF000ull) | (va & 0xFFF);
    return true;
}

bool Paging::Read(uint64_t va, void* dst, size_t len) {
    auto* out = static_cast<uint8_t*>(dst);
    while (len) {
        uint64_t pa = 0;
        if (!Translate(va, pa)) return false;
        uint32_t offset = (uint32_t)(va & 0xFFF);
        uint32_t chunk = (uint32_t)(len > 0x1000 - offset ? 0x1000 - offset : len);
        if (!io_->Read(pa, out, chunk)) return false;
        va += chunk;
        out += chunk;
        len -= chunk;
    }
    return true;
}

bool Paging::Write(uint64_t va, const void* src, size_t len) {
    if (!writer_) return false;
    auto* in = static_cast<const uint8_t*>(src);
    while (len) {
        uint64_t pa = 0;
        if (!Translate(va, pa)) return false;
        uint32_t offset = (uint32_t)(va & 0xFFF);
        uint32_t chunk = (uint32_t)(len > 0x1000 - offset ? 0x1000 - offset : len);
        if (!writer_->WritePhys(pa, in, chunk)) return false;
        va += chunk;
        in += chunk;
        len -= chunk;
    }
    return true;
}

} // namespace tb
