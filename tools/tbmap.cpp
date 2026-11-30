// DirectIo64 smoke test:
//   tbmap --image <sys> [--pa 0]     map + read one page
//   tbmap --image <sys> --cr3        find the low-stub CR3 and translate ntoskrnl
#include <windows.h>
#include <psapi.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "tb/directio.h"

namespace {

constexpr uint64_t kPageMask = ~0xFFFull;

bool read_phys(tb::DirectIo& io, uint64_t pa, void* dst, uint32_t len) {
    return io.Read(pa, dst, len);
}

bool read_u64(tb::DirectIo& io, uint64_t pa, uint64_t& value) {
    return read_phys(io, pa, &value, sizeof(value));
}

uint64_t find_low_stub_cr3(tb::DirectIo& io) {
    std::vector<uint8_t> low(0x100000);
    if (!read_phys(io, 0, low.data(), (uint32_t)low.size())) {
        printf("low read failed\n");
        return 0;
    }
    size_t nonzero = 0;
    for (uint8_t b : low) if (b) ++nonzero;
    printf("low1m nonzero bytes=%zu\n", nonzero);

    int jmp_hits = 0;
    for (uint32_t o = 0; o < 0x100000; o += 0x1000) {
        uint64_t jmp = 0, target = 0, cr3 = 0;
        std::memcpy(&jmp, low.data() + o, 8);
        if ((jmp & 0xFFFFFFFFFFFF00FFull) != 0x00000001000600E9ull) continue;
        ++jmp_hits;
        std::memcpy(&target, low.data() + o + 0x70, 8);
        std::memcpy(&cr3, low.data() + o + 0xA0, 8);
        printf("stub at %x jmp=%llx target=%llx cr3=%llx\n", o, (unsigned long long)jmp,
               (unsigned long long)target, (unsigned long long)cr3);
        if ((target & 0xFFFFF80000000003ull) != 0xFFFFF80000000000ull) continue;
        if (cr3 & 0xFFFFFF0000000FFFull) continue;
        return cr3;
    }
    printf("jmp hits=%d\n", jmp_hits);
    return 0;
}

bool translate(tb::DirectIo& io, uint64_t cr3, uint64_t va, int levels, uint64_t& pa) {
    uint64_t table = cr3 & kPageMask;
    int start = 39 + (levels - 4) * 9;
    for (int level = 0; level < levels - 1; ++level) {
        uint32_t index = (uint32_t)((va >> (start - level * 9)) & 0x1FF);
        uint64_t entry = 0;
        if (!read_u64(io, table + index * 8, entry)) return false;
        if (!(entry & 1)) return false;
        if (level == levels - 3 && (entry & 0x80)) { // 1 GB page
            pa = (entry & 0x000FFFFFC0000000ull) | (va & 0x3FFFFFFFull);
            return true;
        }
        if (level == levels - 2 && (entry & 0x80)) { // 2 MB page
            pa = (entry & 0x000FFFFFFFE00000ull) | (va & 0x1FFFFFull);
            return true;
        }
        table = entry & 0x000FFFFFFFFFF000ull;
    }
    uint32_t index = (uint32_t)((va >> 12) & 0x1FF);
    uint64_t entry = 0;
    if (!read_u64(io, table + index * 8, entry)) return false;
    if (!(entry & 1)) return false;
    pa = (entry & 0x000FFFFFFFFFF000ull) | (va & 0xFFF);
    return true;
}

uint64_t kernel_base() {
    LPVOID bases[8] = {};
    DWORD needed = 0;
    if (!EnumDeviceDrivers(bases, sizeof(bases), &needed) || !bases[0]) return 0;
    return (uint64_t)bases[0];
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    const wchar_t* image = L"DirectIo64.sys";
    uint64_t physical = 0;
    bool do_cr3 = false;
    for (int i = 1; i < argc; ++i) {
        if (wcscmp(argv[i], L"--image") == 0 && i + 1 < argc) image = argv[++i];
        else if (wcscmp(argv[i], L"--pa") == 0 && i + 1 < argc) physical = wcstoull(argv[++i], nullptr, 0);
        else if (wcscmp(argv[i], L"--cr3") == 0) do_cr3 = true;
    }

    tb::DirectIo io;
    if (!io.Load(image)) {
        printf("load failed (%lu)\n", GetLastError());
        return 1;
    }
    printf("service=%ls\n", io.service().c_str());

    int rc = 0;
    if (do_cr3) {
        uint64_t cr3 = find_low_stub_cr3(io);
        printf("cr3=%llx\n", (unsigned long long)cr3);
        uint64_t nt = kernel_base();
        printf("ntoskrnl va=%llx\n", (unsigned long long)nt);
        if (cr3 && nt) {
            for (int levels = 4; levels <= 5; ++levels) {
                uint64_t pa = 0;
                if (!translate(io, cr3, nt, levels, pa)) continue;
                uint16_t mz = 0;
                read_phys(io, pa, &mz, sizeof(mz));
                printf("levels=%d pa=%llx mz=%04x\n", levels, (unsigned long long)pa, mz);
                if (mz == 0x5A4D) rc = 0;
            }
        }
    } else {
        tb::DirectIo::Request request = {};
        void* view = io.Map(physical, request);
        printf("map pa=%llx va=%p\n", (unsigned long long)physical, view);
        if (view) {
            const uint32_t* words = static_cast<const uint32_t*>(view);
            printf("data: %08x %08x %08x %08x\n", words[0], words[1], words[2], words[3]);
            tb::DirectIo::Request copy = request;
            printf("unmap=%d\n", (int)io.Unmap(copy));
        } else {
            rc = 1;
        }
    }

    io.Stop();
    return rc;
}

