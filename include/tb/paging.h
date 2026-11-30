// CR3 page walk. Reads physical memory through DirectIo (section map), writes
// through the optional ALSysIO backend.
#pragma once

#include <cstdint>

#include "tb/directio.h"
#include "tb/driver.h"

namespace tb {

class Paging {
public:
    Paging(DirectIo* io, Driver* writer, uint64_t cr3)
        : io_(io), writer_(writer), cr3_(cr3 & 0x000FFFFFFFFFF000ull) {}

    uint64_t cr3() const { return cr3_; }

    bool Translate(uint64_t va, uint64_t& pa);
    bool Read(uint64_t va, void* dst, size_t len);
    bool Write(uint64_t va, const void* src, size_t len);

    template <class T>
    bool Read(uint64_t va, T& value) {
        return Read(va, &value, sizeof(T));
    }

    template <class T>
    bool Write(uint64_t va, const T& value) {
        return Write(va, &value, sizeof(T));
    }

private:
    DirectIo* io_;
    Driver* writer_;
    uint64_t cr3_;
};

} // namespace tb
