// DirectIo64 client: section-mapped physical memory, the primitive ALSysIO
// cannot offer (ZwMapViewOfSection on \Device\PhysicalMemory).
#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

namespace tb {

class DirectIo {
public:
    // 61-byte request shared by map and unmap; the driver rejects anything
    // else before it looks at the fields.
#pragma pack(push, 1)
    struct Request {
        uint64_t section_handle;   // +0x00 out on map, in on unmap
        uint64_t io_space;         // +0x08 fallback mapping
        uint64_t mdl;              // +0x10 out on map, in on unmap
        uint32_t size;             // +0x18 must be 0x1000
        uint64_t physical;         // +0x1C
        uint64_t mapped_va;        // +0x24 out
        uint8_t writeable;         // +0x2C
        uint8_t mac[16];           // +0x2D only checked when writeable
    };
#pragma pack(pop)
    static_assert(sizeof(Request) == 0x3D);

    DirectIo() = default;
    ~DirectIo();
    DirectIo(const DirectIo&) = delete;
    DirectIo& operator=(const DirectIo&) = delete;

    // Loads the image under a random service name and opens \\.\<name>, which
    // is the name the driver derives its device from.
    bool Load(const std::wstring& image_path);
    bool Attach(const std::wstring& service_name);
    bool Stop();

    // Maps one page. Returns the user VA and the request to hand back to
    // Unmap. Read-only unless Write is requested (writes need the vendor check
    // and the hard-coded tag).
    void* Map(uint64_t physical_address, Request& request, bool writeable = false);
    bool Unmap(Request& request);

    bool Read(uint64_t physical_address, void* dst, uint32_t length);
    bool Write(uint64_t physical_address, const void* src, uint32_t length);

    const std::wstring& service() const { return service_; }
    HANDLE device() const { return device_; }

private:
    HANDLE device_ = INVALID_HANDLE_VALUE;
    std::wstring service_;
};

} // namespace tb
