// Process and module lookup that never asks for memory access rights.
#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

#include "tb/phys.h"

namespace tb {

struct Module {
    uint64_t base = 0;
    uint32_t size = 0;
};

uint32_t FindPid(const wchar_t* image_name);

class Proc {
public:
    explicit Proc(uint32_t pid) : pid_(pid) {}
    ~Proc();

    // PROCESS_QUERY_LIMITED_INFORMATION is the one right anti-cheats leave
    // alone; VM_READ/WRITE get stripped by ObRegisterCallbacks.
    bool Open();
    bool Peb(uint64_t& out) const;
    bool FindModule(const Phys& phys, const wchar_t* name, Module& out) const;
    uint32_t pid() const { return pid_; }

private:
    uint32_t pid_ = 0;
    HANDLE handle_ = nullptr;
};

} // namespace tb
