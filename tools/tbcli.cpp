// Small operator front end. Everything here is also reachable through the
// library; the CLI exists so a test box can be driven without a build.
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "tb/driver.h"
#include "tb/phys.h"

namespace {

bool parse_u64(const char* text, uint64_t& value) {
    char* end = nullptr;
    value = strtoull(text, &end, 0);
    return end && *end == 0;
}

tb::Driver::Status load(bool keep) {
    tb::Driver driver;
    auto status = driver.Load(keep);
    if (status == tb::Driver::Status::Ok)
        printf("loaded service=%ls driver_object=%p device_object=%p\n", driver.service_name().c_str(),
               driver.driver_object(), driver.device_object());
    else
        printf("load failed status=%u\n", (unsigned)status);
    return status;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("usage:\n"
               "  tbcli load [--keep]\n"
               "  tbcli read <hex-pa> <len>\n"
               "  tbcli write <hex-pa> <dword>\n");
        return 2;
    }

    std::string command = argv[1];

    if (command == "load") {
        bool keep = false;
        for (int i = 2; i < argc; ++i)
            if (std::string(argv[i]) == "--keep") keep = true;
        return load(keep) == tb::Driver::Status::Ok ? 0 : 1;
    }

    tb::Driver driver;
    if (driver.Load(true) != tb::Driver::Status::Ok) {
        printf("driver unavailable\n");
        return 1;
    }

    if (command == "read" && argc >= 4) {
        uint64_t pa = 0, length = 0;
        if (!parse_u64(argv[2], pa) || !parse_u64(argv[3], length) || length > 0x10000) return 2;
        std::vector<uint8_t> buffer((size_t)length);
        if (!driver.ReadPhys(pa, buffer.data(), buffer.size())) {
            printf("read failed\n");
            return 1;
        }
        for (size_t i = 0; i < buffer.size(); i += 16) {
            printf("%012llx ", (unsigned long long)(pa + i));
            for (size_t j = 0; j < 16 && i + j < buffer.size(); ++j) printf("%02x", buffer[i + j]);
            printf("\n");
        }
        return 0;
    }

    if (command == "write" && argc >= 4) {
        uint64_t pa = 0, value = 0;
        if (!parse_u64(argv[2], pa) || !parse_u64(argv[3], value)) return 2;
        if (!driver.WriteDword(pa, (uint32_t)value)) {
            printf("write failed\n");
            return 1;
        }
        printf("wrote %08llx at %llx\n", (unsigned long long)value, (unsigned long long)pa);
        return 0;
    }

    printf("unknown command\n");
    return 2;
}
