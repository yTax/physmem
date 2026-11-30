// Engine: process attach, exact CR3 translation, module resolution, scan.
#pragma once

#include <windows.h>

#include <cstdint>
#include <memory>
#include <string>

#include "tb/directio.h"
#include "tb/paging.h"

namespace tb {

struct ModuleInfo {
    uint64_t base = 0;
    uint32_t size = 0;
};

class Engine {
public:
    ~Engine();

    // Loads DirectIo and walks to the target's process CR3.
    bool Attach(const wchar_t* process_name, const wchar_t* directio_path);
    bool AttachPid(uint32_t pid, const wchar_t* directio_path);
    void Detach();

    bool Module(const wchar_t* name, ModuleInfo& out);

    bool Read(uint64_t va, void* dst, size_t len);

    // Opens the DirectIo write gate (one bit in the driver's compare) and
    // verifies that a writable mapping works. Call once after Attach.
    bool EnableWrites();

    bool Write(uint64_t va, const void* src, size_t len);

    template <class T>
    bool Read(uint64_t va, T& value) {
        return Read(va, &value, sizeof(T));
    }

    template <class T>
    bool Write(uint64_t va, const T& value) {
        return Write(va, &value, sizeof(T));
    }

    // Mask is IDA style: 'x' compares, anything else is a wildcard.
    bool Scan(const ModuleInfo& module, const char* pattern, const char* mask, uint64_t& hit);

    uint32_t pid() const { return pid_; }
    uint64_t process_cr3() const { return process_cr3_; }
    uint64_t peb() const { return peb_; }
    bool attached() const { return user_ != nullptr; }

private:
    bool Connect(uint32_t pid, const wchar_t* directio_path);

    DirectIo io_;
    uint64_t system_cr3_ = 0;
    uint64_t process_cr3_ = 0;
    uint64_t peb_ = 0;
    uint32_t pid_ = 0;
    HANDLE process_ = nullptr;
    bool writes_ = false;
    std::unique_ptr<Paging> system_;
    std::unique_ptr<Paging> user_;
};

} // namespace tb

