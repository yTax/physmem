#pragma once

#include <atomic>
#include <functional>
#include <string>

#include <ytxw/config.h>
#include <ytxw/loader_client.h>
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

	// Strict https:// URL validation for approval pages (no whitespace,
	// quotes, control bytes, or non-ASCII).
	bool SafeHttpsUrl(const std::string& url);

	// Opens an approval URL at the desktop shell's integrity level when
	// possible, so an elevated host never spawns an elevated browser.
	bool OpenApprovalUrl(const std::string& url);

	// Authenticates with the stored DPAPI refresh token (or device code),
	// verifies the signed release, streams and opens the runtime envelope,
	// manual-maps it, and invokes ytxw_module_start with a full handoff.
	bool RunDelivery(ytxw::YtxwHostMode mode, std::atomic<bool>* cancel,
	                 const Notify& notify, Delivery* out, std::string* error);

	// Signals the mapped runtime stop hook and releases .pdata/image memory.
	bool StopDelivery(Delivery* d, uint32_t wait_ms = 900);

	// Runs (or refreshes) the device-code flow against a client that already has
	// its endpoint set. Persists the DPAPI cache.dat on success.
	bool EnsureTokens(ytxw::net::LoaderClient* client, const std::string& product,
	                  std::atomic<bool>* cancel, const Notify& notify,
	                  std::string* error);
}
