#include "plugin_delivery.h"

#include <windows.h>
#include <sddl.h>
#include <shlobj.h>

#include <cstring>

#include <ytxw/crypto.h>
#include <ytxw/seed_xor.h>

namespace installer
{
	namespace
	{
		void set_error(std::wstring* error, const wchar_t* text)
		{
			if (error) *error = text ? text : L"";
		}

		bool validate_pe32(const uint8_t* data, size_t size)
		{
			if (!data || size < 0x40 || data[0] != 'M' || data[1] != 'Z') return false;
			const uint32_t pe = (uint32_t)data[0x3c] |
				((uint32_t)data[0x3d] << 8) |
				((uint32_t)data[0x3e] << 16) |
				((uint32_t)data[0x3f] << 24);
			if (pe < 0x40 || (size_t)pe + 24 > size ||
				memcmp(data + pe, "PE\0\0", 4) != 0)
				return false;
			const uint16_t machine = (uint16_t)(data[pe + 4] | (data[pe + 5] << 8));
			const uint16_t characteristics = (uint16_t)(data[pe + 22] | (data[pe + 23] << 8));
			const uint16_t optional_size = (uint16_t)(data[pe + 20] | (data[pe + 21] << 8));
			if (machine != 0x014c || (characteristics & 0x2000) == 0 || optional_size < 2)
				return false;
			const uint16_t magic = (uint16_t)(data[pe + 24] | (data[pe + 25] << 8));
			return magic == 0x10b;
		}

		bool write_all(HANDLE file, const uint8_t* data, size_t size)
		{
			size_t offset = 0;
			while (offset < size)
			{
				DWORD chunk = 0;
				const DWORD want = (DWORD)((size - offset) > 0x10000000 ? 0x10000000 : (size - offset));
				if (!WriteFile(file, data + offset, want, &chunk, nullptr) || chunk == 0)
					return false;
				offset += chunk;
			}
			return true;
		}

		PluginStepCode forbidden_code(ytxw::net::LoaderClient* client,
		                              const ytxw::net::PluginManifestInfo& manifest)
		{
			if (manifest.min_installer_code > kInstallerVersionCode ||
				client->last_body().find("version_rejected") != std::string::npos)
				return PluginStepCode::kVersionRejected;
			return PluginStepCode::kForbidden;
		}
	}

	bool FetchAndVerifyPlugin(ytxw::net::LoaderClient* client,
	                          const std::string& bootstrap_token,
	                          const std::string& product,
	                          const ytxw::net::PinnedEndpoint& fallback,
	                          std::vector<uint8_t>* plugin_bytes,
	                          const PluginStage& stage,
	                          std::wstring* error,
	                          PluginStepCode* step_code)
	{
		if (!client || !plugin_bytes) return false;
		plugin_bytes->clear();
		const auto emit = [&](const char* name, bool ok, PluginStepCode code)
		{
			if (stage) stage(name, ok, (int32_t)code);
		};
		const auto finish = [&](PluginStepCode code, const wchar_t* text)
		{
			if (step_code) *step_code = code;
			set_error(error, text);
			return false;
		};

		ytxw::net::PluginManifestInfo manifest;
		bool manifest_ok = client->PluginManifest(product, kInstallerVersionCode, &manifest);
		if (!manifest_ok && client->last_status() == 0)
		{
			client->SetEndpoint(fallback, false);
			manifest_ok = client->PluginManifest(product, kInstallerVersionCode, &manifest);
		}
		if (!manifest_ok)
		{
			PluginStepCode code = PluginStepCode::kTransport;
			if (client->last_status() == 401) code = PluginStepCode::kUnauthorized;
			else if (client->last_status() == 403) code = forbidden_code(client, manifest);
			else if (client->last_status() == 429) code = PluginStepCode::kRateLimited;
			else if (client->last_status() == 0) code = PluginStepCode::kTransport;
			else code = PluginStepCode::kManifestInvalid;
			emit("plugin_manifest", false, code);
			if (code == PluginStepCode::kVersionRejected)
				return finish(code, L"This setup program is out of date. Download the latest setup program from the portal.");
			if (code == PluginStepCode::kForbidden)
				return finish(code, L"Your license or Discord link is not active right now, or maintenance is in progress.");
			if (code == PluginStepCode::kRateLimited)
				return finish(code, L"Too many setup attempts. Wait a minute and click Complete Setup again.");
			if (code == PluginStepCode::kUnauthorized)
				return finish(code, L"That setup code expired or was revoked. Copy a fresh code from the portal.");
			return finish(code, L"Could not reach the plugin service. Check the connection and click Complete Setup again.");
		}
		emit("plugin_manifest", true, PluginStepCode::kOk);

		std::vector<uint8_t> envelope;
		std::string salt_b64;
		bool download_ok = client->PluginDownload(bootstrap_token, product, kInstallerVersionCode, &envelope, &salt_b64);
		if (!download_ok && client->last_status() == 0)
		{
			client->SetEndpoint(fallback, false);
			download_ok = client->PluginDownload(bootstrap_token, product, kInstallerVersionCode, &envelope, &salt_b64);
		}
		if (!download_ok)
		{
			PluginStepCode code = PluginStepCode::kTransport;
			if (client->last_status() == 401) code = PluginStepCode::kUnauthorized;
			else if (client->last_status() == 403) code = forbidden_code(client, manifest);
			else if (client->last_status() == 429) code = PluginStepCode::kRateLimited;
			else if (client->last_status() == 404) code = PluginStepCode::kManifestInvalid;
			emit("plugin_download", false, code);
			if (code == PluginStepCode::kVersionRejected)
				return finish(code, L"This setup program is out of date. Download the latest setup program from the portal.");
			if (code == PluginStepCode::kForbidden)
				return finish(code, L"Your license or Discord link is not active right now, or maintenance is in progress.");
			if (code == PluginStepCode::kUnauthorized)
				return finish(code, L"That setup code expired or was revoked. Copy a fresh code from the portal.");
			if (code == PluginStepCode::kRateLimited)
				return finish(code, L"Too many setup attempts. Wait a minute and click Complete Setup again.");
			return finish(code, L"The plugin download failed. Click Complete Setup to retry.");
		}
		emit("plugin_download", true, PluginStepCode::kOk);

		uint8_t raw[32] = {};
		size_t raw_len = 0;
		if (!ytxw::crypto::Base64UrlDecodeStrict(bootstrap_token.data(),
			bootstrap_token.size(), raw, sizeof(raw), &raw_len) || raw_len != 32)
		{
			ytxw::crypto::SecureWipe(raw, sizeof(raw));
			ytxw::crypto::SecureWipe(envelope.data(), envelope.size());
			emit("plugin_verify", false, PluginStepCode::kEnvelopeOpen);
			return finish(PluginStepCode::kEnvelopeOpen, L"That setup code is not valid. Copy a fresh code from the portal.");
		}

		uint8_t salt[32] = {};
		size_t salt_len = 0;
		if (!ytxw::crypto::Base64UrlDecodeStrict(salt_b64.data(), salt_b64.size(),
			salt, sizeof(salt), &salt_len) || salt_len != 32)
		{
			ytxw::crypto::SecureWipe(raw, sizeof(raw));
			ytxw::crypto::SecureWipe(envelope.data(), envelope.size());
			emit("plugin_verify", false, PluginStepCode::kEnvelopeOpen);
			return finish(PluginStepCode::kEnvelopeOpen, L"The plugin download was missing its salt.");
		}
		uint8_t key[32] = {};
		char stream_id[65] = {};
		if (!ytxw::net::PluginContentKeyV2(raw, product.c_str(), salt, key) ||
			!ytxw::net::PluginStreamIdV2(raw, salt, stream_id))
		{
			ytxw::crypto::SecureWipe(raw, sizeof(raw));
			ytxw::crypto::SecureWipe(salt, sizeof(salt));
			ytxw::crypto::SecureWipe(key, sizeof(key));
			ytxw::crypto::SecureWipe((uint8_t*)stream_id, sizeof(stream_id));
			ytxw::crypto::SecureWipe(envelope.data(), envelope.size());
			emit("plugin_verify", false, PluginStepCode::kEnvelopeOpen);
			return finish(PluginStepCode::kEnvelopeOpen, L"The plugin key could not be derived.");
		}
		ytxw::crypto::SecureWipe(raw, sizeof(raw));
		ytxw::crypto::SecureWipe(salt, sizeof(salt));

		ytxw::net::EnvelopeOpenResult opened;
		const bool opened_ok = ytxw::net::OpenEnvelope(envelope.data(), envelope.size(),
			stream_id, key, &opened);
		ytxw::crypto::SecureWipe(key, sizeof(key));
		ytxw::crypto::SecureWipe((uint8_t*)stream_id, sizeof(stream_id));
		ytxw::crypto::SecureWipe(envelope.data(), envelope.size());
		if (!opened_ok)
		{
			emit("plugin_verify", false, PluginStepCode::kEnvelopeOpen);
			return finish(PluginStepCode::kEnvelopeOpen, L"The plugin download was corrupted. Click Complete Setup to retry.");
		}

		const std::string watermark = YTXW_XOR_STRING("host-plugin");
		bool metadata_ok =
			opened.metadata.format == 1 &&
			opened.metadata.product == product &&
			opened.metadata.watermark_id == watermark &&
			opened.metadata.release_id == manifest.plugin_id &&
			opened.metadata.version_code == manifest.version_code &&
			opened.metadata.dll_size == manifest.plugin_size &&
			opened.metadata.dll_sha256 == manifest.plugin_sha256;
		if (!metadata_ok)
		{
			ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
			emit("plugin_verify", false, PluginStepCode::kMetadataMismatch);
			return finish(PluginStepCode::kMetadataMismatch, L"The plugin metadata did not match the signed manifest.");
		}
		if (!validate_pe32(opened.plaintext.data(), opened.plaintext.size()))
		{
			ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
			emit("plugin_verify", false, PluginStepCode::kInvalidPe32);
			return finish(PluginStepCode::kInvalidPe32, L"The downloaded plugin is not a 32-bit DLL.");
		}

		plugin_bytes->assign(opened.plaintext.begin(), opened.plaintext.end());
		ytxw::crypto::SecureWipe(opened.plaintext.data(), opened.plaintext.size());
		emit("plugin_verify", true, PluginStepCode::kOk);
		if (step_code) *step_code = PluginStepCode::kOk;
		if (error) error->clear();
		return true;
	}

	bool AtomicWritePlugin(const std::wstring& rtss_dir,
	                       const uint8_t* bytes, size_t size,
	                       bool* out_had_previous,
	                       PluginStepCode* out_code,
	                       std::wstring* out_detail)
	{
		if (out_had_previous) *out_had_previous = false;
		if (out_code) *out_code = PluginStepCode::kOk;
		if (out_detail) out_detail->clear();
		if (!bytes || size == 0) return false;

		const std::wstring plugin_dir = rtss_dir + L"\\Plugins\\Client";
		SHCreateDirectoryExW(nullptr, plugin_dir.c_str(), nullptr);
		const std::wstring target = plugin_dir + L"\\OverlayBridge.dll";
		const std::wstring temp = target + L".tmp-" +
			std::to_wstring(GetCurrentProcessId()) + L"-" +
			std::to_wstring(GetTickCount64());
		const std::wstring backup = target + L".bak-" +
			std::to_wstring(GetCurrentProcessId());

		PSECURITY_DESCRIPTOR sd = nullptr;
		ConvertStringSecurityDescriptorToSecurityDescriptorW(
			L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGX;;;BU)",
			SDDL_REVISION_1, &sd, nullptr);
		SECURITY_ATTRIBUTES sa = {};
		sa.nLength = sizeof(sa);
		sa.lpSecurityDescriptor = sd;
		sa.bInheritHandle = FALSE;

		HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0,
			sd ? &sa : nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			if (sd) LocalFree(sd);
			if (out_code) *out_code = PluginStepCode::kCreateTemp;
			if (out_detail) *out_detail = L"Could not create the plugin file. Check that the RTSS folder is writable.";
			return false;
		}
		const bool wrote = write_all(file, bytes, size) && FlushFileBuffers(file);
		CloseHandle(file);
		if (sd) LocalFree(sd);
		if (!wrote)
		{
			DeleteFileW(temp.c_str());
			if (out_code) *out_code = PluginStepCode::kWriteTemp;
			if (out_detail) *out_detail = L"Could not write the plugin file. Check free space and try again.";
			return false;
		}

		const bool had_previous = GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES;
		if (out_had_previous) *out_had_previous = had_previous;
		if (had_previous)
			CopyFileW(target.c_str(), backup.c_str(), FALSE);

		if (!MoveFileExW(temp.c_str(), target.c_str(),
			MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		{
			const DWORD error = GetLastError();
			DeleteFileW(temp.c_str());
			if (had_previous)
			{
				if (GetFileAttributesW(target.c_str()) == INVALID_FILE_ATTRIBUTES)
					MoveFileExW(backup.c_str(), target.c_str(),
						MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
				else
					DeleteFileW(backup.c_str());
			}
			if (out_code)
				*out_code = (error == ERROR_SHARING_VIOLATION || error == ERROR_ACCESS_DENIED)
					? PluginStepCode::kSharingViolation : PluginStepCode::kMoveReplace;
			if (out_detail)
				*out_detail = (error == ERROR_SHARING_VIOLATION || error == ERROR_ACCESS_DENIED)
					? L"RivaTuner Statistics Server is holding the plugin file. Close it from the tray, click Complete Setup again, then start it."
					: L"The plugin file could not be replaced. Close RivaTuner Statistics Server and try again.";
			return false;
		}

		if (had_previous) DeleteFileW(backup.c_str());
		DeleteFileW((plugin_dir + L"\\OverlayUtility.dll").c_str());
		return true;
	}

	void RollbackInstalledPlugin(const std::wstring& rtss_dir)
	{
		const std::wstring plugin_dir = rtss_dir + L"\\Plugins\\Client";
		DeleteFileW((plugin_dir + L"\\OverlayBridge.dll").c_str());
	}
}
