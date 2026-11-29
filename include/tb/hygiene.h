// Post-load hygiene. Only touches what the loader itself created: the service
// key and the image file. Earlier builds also rewrote driver/device object
// names and mutated image padding through physical writes; both are gone.
// A bad name write in that path faulted the unload handler (0x7E), and the
// padding pass never found a byte to change on the real image.
#pragma once

#include <string>

#include "tb/driver.h"

namespace tb {

struct HygieneReport {
    bool service_removed = false;
    bool file_removed = false;
};

// Verifies that the SCM key and the image file are gone. No kernel writes.
HygieneReport Apply(const Driver& drv);

} // namespace tb
