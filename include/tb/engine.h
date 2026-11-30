// Engine: process attach, exact CR3 translation, module resolution, scan.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "tb/directio.h"
#include "tb/driver.h"
#include "tb/paging.h"

namespace tb {

struct ModuleInfo {
    uint64_t base = 0;
    uint32_t size = 0;
};

class Engine {
public:
    ~Engine();

    // Loads DirectIo (page tables + reads) and, when with_writer is set,
    // ALSysIO for writes. Either failure leaves the engine detached.
    bool Attach(const wchar_t* process_name, const wchar_t* directio_path, bool with_writer);
    bool AttachPid(uint32_t pid, const wchar_t* directio_path, bool with_writer);
    void Detach();

    bool Module(const wchar_t* name, ModuleInfo& out);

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

    // Mask is IDA style: 'x' compares, anything else is a wildcard.
    bool Scan(const ModuleInfo& module, const char* pattern, const char* mask, uint64_t& hit);

    uint32_t pid() const { return pid_; }
    uint64_t process_cr3() const { return process_cr3_; }
    uint64_t peb() const { return peb_; }
    bool attached() const { return user_ != nullptr; }

private:
    bool Connect(uint32_t pid, const wchar_t* directio_path, bool with_writer);

    DirectIo io_;
    Driver writer_;
    bool has_writer_ = false;
    uint64_t system_cr3_ = 0;
    uint64_t process_cr3_ = 0;
    uint64_t peb_ = 0;
    uint32_t pid_ = 0;
    HANDLE process_ = nullptr;
    std::unique_ptr<Paging> system_;
    std::unique_ptr<Paging> user_;
};

} // namespace tb
