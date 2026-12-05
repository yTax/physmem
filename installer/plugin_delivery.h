#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <ytxw/loader_client.h>
#include <ytxw/net.h>

namespace installer
{
	constexpr uint64_t kInstallerVersionCode = 10509;
	constexpr const char* kInstallerVersion = "1.5.9";

	enum class PluginStepCode : int32_t
	{
		kOk = 0,
		kTransport = 10,
		kUnauthorized = 11,
		kVersionRejected = 12,
		kRateLimited = 13,
		kForbidden = 14,
		kManifestInvalid = 20,
		kEnvelopeOpen = 30,
		kMetadataMismatch = 31,
		kInvalidPe32 = 32,
		kCreateTemp = 40,
		kWriteTemp = 41,
		kSharingViolation = 42,
		kMoveReplace = 43,
	};

	using PluginStage = std::function<void(const char* stage, bool ok, int32_t step_code)>;

	// Fetches the signed manifest, downloads the sealed envelope, verifies every
	// metadata field and the PE32 shape, and returns the plaintext DLL in RAM.
	// Nothing is written to disk here.
	bool FetchAndVerifyPlugin(ytxw::net::LoaderClient* client,
	                          const std::string& bootstrap_token,
	                          const std::string& product,
	                          const ytxw::net::PinnedEndpoint& fallback,
	                          std::vector<uint8_t>* plugin_bytes,
	                          const PluginStage& stage,
	                          std::wstring* error,
	                          PluginStepCode* step_code);

	// Writes OverlayBridge.dll beside RTSS with a system/admin/read-only-users
	// DACL. The temp file is created in Plugins\Client, never %TEMP%.
	bool AtomicWritePlugin(const std::wstring& rtss_dir,
	                       const uint8_t* bytes, size_t size,
	                       bool* out_had_previous,
	                       PluginStepCode* out_code,
	                       std::wstring* out_detail);

	// Removes a newly written plugin after a later credential step fails on a
	// fresh install. Existing installs are protected by AtomicWritePlugin's
	// backup/restore path.
	void RollbackInstalledPlugin(const std::wstring& rtss_dir);
}
