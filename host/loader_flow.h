#pragma once

#include <atomic>
#include <functional>
#include <string>

#include <ytxw/config.h>
#include <ytxw/mapper.h>
#include <ytxw/runtime_api.h>

namespace host
{
	struct Delivery
	{
		ytxw::mapper::MappedImage runtime{};
		bool active = false;
	};

	using Notify = std::function<void(const std::string&)>;

	// Authenticates with the stored DPAPI refresh token (or device code),
	// verifies the signed release, streams and opens the runtime envelope,
	// manual-maps it, and invokes ytxw_module_start with a full handoff.
	bool RunDelivery(ytxw::YtxwHostMode mode, std::atomic<bool>* cancel,
	                 const Notify& notify, Delivery* out, std::string* error);

	// Signals the mapped runtime stop hook and releases .pdata/image memory.
	bool StopDelivery(Delivery* d, uint32_t wait_ms = 900);
}
