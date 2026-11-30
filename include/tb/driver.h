// driver backend: drops a signed image, starts it without leaving anything
// behind on disk or in the SCM, and keeps one device handle for the session.
#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace tb {

class Phys;

class Driver {
public:
    enum class Status : uint8_t {
        Ok = 0,
        ImageMissing,
        FileWrite,
        ServiceCreate,
        ServiceStart,
        DeviceOpen,
        HandleQuery,
        BadObject,
    };

    Driver() = default;
    ~Driver();
    Driver(const Driver&) = delete;
    Driver& operator=(const Driver&) = delete;

    // Idempotent: when the device already answers only the handle is opened.
    // keep_service is a development switch; it leaves the SCM key so the
    // driver can be stopped between test runs.
    Status Load(bool keep_service = false);

    bool ReadPhys(uint64_t pa, void* dst, size_t len) const;
    bool WritePhys(uint64_t pa, const void* src, size_t len) const;
    bool WriteDword(uint64_t pa, uint32_t value) const;

    // Walks handle -> FILE_OBJECT -> DEVICE_OBJECT -> DRIVER_OBJECT. Needs the
    // VA map, so it runs after Phys::BuildMap.
    bool ResolveObjects(const Phys& phys);

    // Stops and removes the service when the name is known. Test helper.
    bool Stop();

    HANDLE device() const { return device_; }
    void* file_object() const { return file_object_; }
    void* device_object() const { return device_object_; }
    void* driver_object() const { return driver_object_; }

    const std::wstring& service_name() const { return service_; }
    const std::wstring& image_path() const { return image_path_; }
    Status status() const { return status_; }
    // False when Load() only attached to an instance started by an earlier
    // process; the service key check is not applicable then.
    bool fresh_load() const { return fresh_; }

private:
    bool OpenDevice();

    HANDLE device_ = INVALID_HANDLE_VALUE;
    void* file_object_ = nullptr;
    void* device_object_ = nullptr;
    void* driver_object_ = nullptr;
    std::wstring service_;
    std::wstring image_path_;
    Status status_ = Status::Ok;
    bool fresh_ = false;
};

// Decrypts the embedded image. Empty when the build has no image
// (TB_DRIVER_IMAGE unset).
bool EmbeddedImage(std::vector<uint8_t>& out);

// Lowercase alnum, for service keys, filenames and object names.
std::wstring RandomStem(size_t chars);

} // namespace tb


