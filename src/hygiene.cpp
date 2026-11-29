#include "tb/hygiene.h"

#include <windows.h>

namespace tb {

HygieneReport Apply(const Driver& drv) {
    HygieneReport report;

    if (!drv.service_name().empty()) {
        SC_HANDLE manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
        if (manager) {
            SC_HANDLE service = OpenServiceW(manager, drv.service_name().c_str(), SERVICE_QUERY_STATUS);
            report.service_removed = service == nullptr;
            if (service) CloseServiceHandle(service);
            CloseServiceHandle(manager);
        }
    }

    if (drv.image_path().empty())
        report.file_removed = true;
    else
        report.file_removed = GetFileAttributesW(drv.image_path().c_str()) == INVALID_FILE_ATTRIBUTES;

    return report;
}

} // namespace tb
