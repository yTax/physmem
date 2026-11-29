// VA -> PA translation and memory access on top of the driver.
//
// The map comes from the kernel PFN database (SystemSuperfetchInformation,
// class 6 over the ranges from class 17). Each PFN entry reports the VA
// currently mapped at that PFN, so one pass gives resident VA coverage for
// both user and kernel space. No CR3, no page-table reads, no offsets.
#pragma once

#include <cstdint>
#include <vector>

#include "tb/driver.h"

namespace tb {

class Phys {
public:
    explicit Phys(const Driver& drv) : drv_(drv) {}

    // ~4M entries / 60 MB on a 16 GB box, about a second. Call once.
    bool BuildMap();

    bool Translate(uint64_t va, uint64_t& pa) const;

    // Every physical page that reports this VA. The PFN database stores one VA
    // per page, so a stale entry can shadow the live one; callers that need
    // certainty walk the candidates and validate content.
    size_t Candidates(uint64_t va, uint64_t* out, size_t max) const;

    // Moves a validated physical page to the front of its VA's candidate list.
    // Swapping inside an equal range keeps the vector sorted.
    void Prefer(uint64_t va, uint64_t pa) const;
    bool Read(uint64_t va, void* dst, size_t len) const;
    bool Write(uint64_t va, const void* src, size_t len) const;

    template <class T>
    bool Read(uint64_t va, T& out) const {
        return Read(va, &out, sizeof(T));
    }

    bool ReadPhys(uint64_t pa, void* dst, size_t len) const { return drv_.ReadPhys(pa, dst, len); }
    bool WritePhys(uint64_t pa, const void* src, size_t len) const { return drv_.WritePhys(pa, src, len); }
    size_t Entries() const { return map_.size(); }

private:
    struct Entry {
        uint64_t va;
        uint64_t pa;
    };

    const Driver& drv_;
    // Mutable: ordering inside an equal range is a cache hint, not state.
    mutable std::vector<Entry> map_;
};

} // namespace tb



