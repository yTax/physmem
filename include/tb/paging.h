// CR3 page walk over DirectIo's physical reads.
#pragma once

#include <cstdint>

#include "tb/directio.h"

namespace tb {

class Paging {
public:
    Paging(DirectIo* io, uint64_t cr3) : io_(io), cr3_(cr3 & 0x000FFFFFFFFFF000ull) {}

    uint64_t cr3() const { return cr3_; }

    bool Translate(uint64_t va, uint64_t& pa);
    bool Read(uint64_t va, void* dst, size_t len);

    template <class T>
    bool Read(uint64_t va, T& value) {
        return Read(va, &value, sizeof(T));
    }

private:
    DirectIo* io_;
    uint64_t cr3_;
};

} // namespace tb
