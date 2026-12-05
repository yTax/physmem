#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include <ytxw/config.h>
#include <ytxw/hwid.h>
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

	struct GameCandidate
	{
		uint32_t pid = 0;
		uint32_t threads = 0;
	};

	// Game-process selection shared by the live snapshot and the smoke test.
	// FiveM.exe (launcher) and the CEF browser never qualify; only the GTA
	// child process does.
	bool IsGameProcessName(const wchar_t* exe_name);
	uint32_t SelectGameProcess(const GameCandidate* candidates, size_t count);

	// Issues the device challenge, registers the device, then issues a second
	// fresh challenge for CreateSession because DeviceRegister consumes the
	// first one server-side. Release builds refuse a software device key.
	bool BuildDeviceProof(ytxw::net::LoaderClient* client, const std::string& product,
	                      const ytxw::net::LoaderTokens& tokens,
	                      ytxw::net::DeviceProofWire* proof,
	                      ytxw::hwid::HardwareProfile* profile_out,
	                      std::string* core_b64_out, std::string* full_b64_out,
	                      std::string* error);

	// Strict https:// URL validation for approval pages (no whitespace,
	// quotes, control bytes, or non-ASCII).
	bool SafeHttpsUrl(const std::string& url);

	// Opens an approval URL at the desktop shell's integrity level when
	// possible, so an elevated host never spawns an elevated browser. The
	// default browser is asked for a private window so the page stays out of
	// normal history; the shell association is the fallback.
	bool OpenApprovalUrl(const std::string& url);

	// Authenticates with the stored DPAPI refresh token (or device code),
	// verifies the signed release, streams and opens the runtime envelope,
	// manual-maps it, and invokes ytxw_module_start with a full handoff.
	bool RunDelivery(ytxw::YtxwHostMode mode, std::atomic<bool>* cancel,
	                 const Notify& notify, Delivery* out, std::string* error);

	// Signals the mapped runtime stop hook and releases .pdata/image memory.
	bool StopDelivery(Delivery* d, uint32_t wait_ms = 900);

	// Joins the best-effort session snapshot thread before the provider image
	// is unmapped. Returns false while it can still execute mapped code.
	bool JoinSessionSnapshots(uint32_t wait_ms = 900);

	// Runs (or refreshes) the device-code flow against a client that already has
	// its endpoint set. Persists the DPAPI cache.dat on success.
	bool EnsureTokens(ytxw::net::LoaderClient* client, const std::string& product,
	                  std::atomic<bool>* cancel, const Notify& notify,
	                  std::string* error);

	// Device-code flow that returns the refresh token in RAM without writing
	// cache.dat. allow_cached_refresh=false makes setup ignore a stale token
	// from a previous account. Call CommitRefreshToken only after the plugin
	// write and credential self-test succeed.
	bool AcquireTokensDeferred(ytxw::net::LoaderClient* client,
	                           const std::string& product,
	                           bool allow_cached_refresh,
	                           std::atomic<bool>* cancel,
	                           const Notify& notify,
	                           std::string* refresh_token_out,
	                           std::string* error);
	bool CommitRefreshToken(const std::string& refresh_token);
	void DeleteRefreshToken();
}
