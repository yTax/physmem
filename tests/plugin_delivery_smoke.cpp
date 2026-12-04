// Plugin delivery gate: signed manifest verification, sealed envelope open,
// PE32 validation, atomic install/upgrade/rollback, and deferred cache.dat.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "gate/gate_c.h"
#include "loader_flow.h"
#include "plugin_delivery.h"
#include "ytxw/crypto.h"
#include "ytxw/loader_client.h"
#include "ytxw/net.h"
#include "ytxw/seed_xor.h"

namespace
{
	int g_failures = 0;

	void check(bool ok, const char* what)
	{
		std::printf(ok ? "[ ok ] %s\n" : "[FAIL] %s\n", what);
		if (!ok) ++g_failures;
	}

	std::string hex32(const uint8_t digest[32])
	{
		static const char* digits = "0123456789abcdef";
		std::string out(64, '0');
		for (int i = 0; i < 32; ++i)
		{
			out[(size_t)i * 2] = digits[digest[i] >> 4];
			out[(size_t)i * 2 + 1] = digits[digest[i] & 0xF];
		}
		return out;
	}

	std::string b64(const uint8_t* data, size_t size)
	{
		char out[1024] = {};
		const size_t len = ytxw::crypto::Base64UrlEncode(data, size, out, sizeof(out));
		return std::string(out, len);
	}

	bool json_string(const std::string& body, const std::string& key, std::string* out)
	{
		const std::string needle = "\"" + key + "\":\"";
		size_t pos = body.find(needle);
		if (pos == std::string::npos) return false;
		pos += needle.size();
		const size_t end = body.find('"', pos);
		if (end == std::string::npos) return false;
		*out = body.substr(pos, end - pos);
		return true;
	}

	void put16(std::vector<uint8_t>* out, uint16_t value)
	{
		out->push_back((uint8_t)(value >> 8));
		out->push_back((uint8_t)value);
	}

	void put32(std::vector<uint8_t>* out, uint32_t value)
	{
		out->push_back((uint8_t)(value >> 24));
		out->push_back((uint8_t)(value >> 16));
		out->push_back((uint8_t)(value >> 8));
		out->push_back((uint8_t)value);
	}

	std::vector<uint8_t> pe32_fixture()
	{
		std::vector<uint8_t> data(512, 0);
		data[0] = 'M'; data[1] = 'Z';
		data[0x3c] = 0x80;
		data[0x80] = 'P'; data[0x81] = 'E'; data[0x82] = 0; data[0x83] = 0;
		data[0x84] = 0x4c; data[0x85] = 0x01; // i386
		data[0x94] = 0xe0; data[0x95] = 0x00; // optional header size
		data[0x96] = 0x00; data[0x97] = 0x20; // DLL
		data[0x98] = 0x0b; data[0x99] = 0x01; // PE32
		return data;
	}

	std::vector<uint8_t> build_envelope(const std::vector<uint8_t>& plain,
	                                    const uint8_t token[32],
	                                    const std::string& product,
	                                    const std::string& plugin_id,
	                                    uint64_t version_code)
	{
		uint8_t key[32] = {};
		if (!ytxw::net::PluginContentKey(token, product.c_str(), key)) return {};
		char stream[65] = {};
		if (!ytxw::net::PluginStreamId(token, stream)) return {};

		uint8_t digest[32] = {};
		if (!ytxw::crypto::Sha256(plain.data(), plain.size(), digest)) return {};
		const std::string hash = hex32(digest);
		const uint32_t chunk_size = 256;
		const uint32_t chunks = (uint32_t)((plain.size() + chunk_size - 1) / chunk_size);
		std::string metadata =
			"{\"format\":1,\"release_id\":\"" + plugin_id + "\","
			"\"product\":\"" + product + "\",\"version_code\":" +
			std::to_string(version_code) + ",\"dll_sha256\":\"" + hash +
			"\",\"watermark_id\":\"host-plugin\",\"chunk_count\":" +
			std::to_string(chunks) + ",\"dll_size\":" +
			std::to_string(plain.size()) +
			",\"expires_at\":\"2030-01-01T00:00:00Z\"}";

		std::vector<uint8_t> env;
		env.insert(env.end(), {0xD1, 0x7A, 0x01, 0x00});
		put32(&env, 0);
		put16(&env, 1);
		put16(&env, 0);
		put32(&env, (uint32_t)metadata.size());
		put32(&env, chunks);
		put32(&env, chunk_size);
		env.insert(env.end(), metadata.begin(), metadata.end());

		for (uint32_t index = 0; index < chunks; ++index)
		{
			const size_t offset = (size_t)index * chunk_size;
			const size_t len = (std::min)((size_t)chunk_size, plain.size() - offset);
			uint8_t nonce[12] = {};
			if (!ytxw_gate_chunk_nonce(nonce, (const uint8_t*)stream, strlen(stream), index))
				return {};
			std::vector<uint8_t> aad(env.begin(), env.begin() + 24);
			aad.insert(aad.end(), metadata.begin(), metadata.end());
			put32(&aad, index);
			std::vector<uint8_t> sealed(len + 16);
			if (!ytxw::crypto::Aes256GcmSeal(key, nonce, plain.data() + offset, len,
				aad.data(), aad.size(), sealed.data()))
				return {};
			put32(&env, (uint32_t)sealed.size());
			env.insert(env.end(), nonce, nonce + 12);
			env.insert(env.end(), sealed.begin(), sealed.end());
		}
		return env;
	}

	class MockServer
	{
	public:
		bool start()
		{
			WSADATA wsa{};
			if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
			listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
			if (listener_ == INVALID_SOCKET) return false;
			sockaddr_in addr{};
			addr.sin_family = AF_INET;
			addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
			addr.sin_port = 0;
			if (bind(listener_, (sockaddr*)&addr, sizeof(addr)) != 0) return false;
			if (listen(listener_, 8) != 0) return false;
			int len = sizeof(addr);
			if (getsockname(listener_, (sockaddr*)&addr, &len) != 0) return false;
			port_ = ntohs(addr.sin_port);
			thread_ = std::thread([this] { accept_loop(); });
			return true;
		}

		void stop()
		{
			stop_.store(true);
			if (listener_ != INVALID_SOCKET)
			{
				closesocket(listener_);
				listener_ = INVALID_SOCKET;
			}
			if (thread_.joinable()) thread_.join();
			WSACleanup();
		}

		uint16_t port() const { return port_; }

		std::string signed_manifest;
		std::string signature;
		std::string plugin_id = "titan-production-10507";
		std::string manifest_hash;
		std::vector<uint8_t> envelope;
		uint64_t min_installer = 10507;
		bool bad_manifest = false;
		bool bad_envelope = false;
		bool forbidden_manifest = false;
		bool version_manifest = false;
		bool forbidden_download = false;
		bool version_download = false;
		std::atomic<int> device_starts{0};

	private:
		void accept_loop()
		{
			while (!stop_.load())
			{
				SOCKET client = accept(listener_, nullptr, nullptr);
				if (client == INVALID_SOCKET) break;
				handle_client(client);
				closesocket(client);
			}
		}

		static bool recv_all(SOCKET s, size_t want, std::string* out)
		{
			out->clear();
			char buf[2048];
			while (out->size() < want)
			{
				const int got = recv(s, buf, (int)(std::min)(want - out->size(), sizeof(buf)), 0);
				if (got <= 0) return false;
				out->append(buf, (size_t)got);
			}
			return true;
		}

		static void send_all(SOCKET s, const std::string& text)
		{
			size_t sent = 0;
			while (sent < text.size())
			{
				const int n = send(s, text.data() + sent, (int)(text.size() - sent), 0);
				if (n <= 0) return;
				sent += (size_t)n;
			}
		}

		void respond(SOCKET client, int status, const std::string& type, const std::string& body)
		{
			const char* reason = status == 200 ? "OK" : (status == 201 ? "Created" : "Error");
			std::string head = "HTTP/1.1 " + std::to_string(status) + " " + reason +
				"\r\nContent-Type: " + type + "\r\nContent-Length: " +
				std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n";
			send_all(client, head);
			send_all(client, body);
		}

		void handle_client(SOCKET client)
		{
			std::string buffer;
			char chunk[2048];
			size_t header_end = std::string::npos;
			while (header_end == std::string::npos)
			{
				const int got = recv(client, chunk, sizeof(chunk), 0);
				if (got <= 0) return;
				buffer.append(chunk, (size_t)got);
				header_end = buffer.find("\r\n\r\n");
				if (buffer.size() > 64 * 1024) return;
			}
			const std::string head = buffer.substr(0, header_end);
			const size_t first = head.find(' ');
			const size_t second = head.find(' ', first + 1);
			if (first == std::string::npos || second == std::string::npos) return;
			const std::string method = head.substr(0, first);
			const std::string path = head.substr(first + 1, second - first - 1);
			size_t content_length = 0;
			std::string lower = head;
			for (char& c : lower) c = (char)tolower((unsigned char)c);
			const size_t cl = lower.find("content-length:");
			if (cl != std::string::npos)
				content_length = (size_t)strtoul(head.c_str() + cl + 15, nullptr, 10);
			if (lower.find("expect: 100-continue") != std::string::npos)
				send_all(client, "HTTP/1.1 100 Continue\r\n\r\n");
			std::string body = buffer.substr(header_end + 4);
			if (body.size() < content_length)
			{
				std::string more;
				if (!recv_all(client, content_length - body.size(), &more)) return;
				body += more;
			}
			handle_request(client, method, path, body);
		}

		void handle_request(SOCKET client, const std::string& method,
		                    const std::string& path, const std::string& body)
		{
			if (method == "GET" && path.rfind("/api/v1/loader/plugin/manifest", 0) == 0)
			{
				if (forbidden_manifest)
				{
					respond(client, 403, "application/json", "{\"code\":\"not_authorized\"}");
					return;
				}
				if (version_manifest)
				{
					respond(client, 403, "application/json", "{\"code\":\"version_rejected\"}");
					return;
				}
				std::string sig = signature;
				if (bad_manifest && !sig.empty()) sig[0] = sig[0] == 'A' ? 'B' : 'A';
				std::string json =
					"{\"plugin_id\":\"" + plugin_id + "\",\"product\":\"titan\","
					"\"channel\":\"production\",\"version\":\"1.5.7\","
					"\"version_code\":10507,\"min_installer_code\":" +
					std::to_string(min_installer) +
					",\"plugin_sha256\":\"" + manifest_hash + "\","
					"\"plugin_size\":512,\"signed_manifest\":\"" + signed_manifest +
					"\",\"signature\":\"" + sig + "\",\"signer_key_id\":\"smoke-key\"}";
				respond(client, 200, "application/json", json);
				return;
			}
			if (method == "POST" && path == "/api/v1/loader/plugin")
			{
				if (forbidden_download)
				{
					respond(client, 403, "application/json", "{\"code\":\"not_authorized\"}");
					return;
				}
				if (version_download)
				{
					respond(client, 403, "application/json", "{\"code\":\"version_rejected\"}");
					return;
				}
				std::vector<uint8_t> env = envelope;
				if (bad_envelope && !env.empty()) env[env.size() - 1] ^= 1;
				respond(client, 200, "application/octet-stream",
					std::string(env.begin(), env.end()));
				return;
			}
			if (method == "POST" && path == "/api/v1/loader/auth/device-code")
			{
				device_starts.fetch_add(1);
				respond(client, 200, "application/json",
					"{\"device_code\":\"" + std::string(43, 'D') +
					"\",\"user_code\":\"K7M9-P2QW\","
					"\"verification_uri\":\"https://example.invalid/activate\","
					"\"expires_in\":600,\"interval_seconds\":1}");
				return;
			}
			if (method == "POST" && path == "/api/v1/loader/auth/device-code/poll")
			{
				respond(client, 200, "application/json",
					"{\"product\":\"titan\",\"access_token\":\"" + std::string(43, 'A') +
					"\",\"refresh_token\":\"" + std::string(43, 'R') +
					"\",\"hwid_salt\":\"" + std::string(43, 'S') + "\"}");
				return;
			}
			respond(client, 404, "application/json", "{\"code\":\"not_authorized\"}");
			(void)body;
		}

		SOCKET listener_ = INVALID_SOCKET;
		uint16_t port_ = 0;
		std::atomic<bool> stop_{false};
		std::thread thread_;
	};

	std::wstring cache_path()
	{
		wchar_t base[MAX_PATH] = {};
		if (!GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH)) return {};
		char rel[64] = {};
		YTXW_XOR_LABEL(rel, "Microsoft\\Windows\\INetCache\\cache.dat");
		std::wstring out(base);
		out.push_back(L'\\');
		for (const char* p = rel; *p; ++p) out.push_back((wchar_t)(unsigned char)*p);
		SecureZeroMemory(rel, sizeof(rel));
		return out;
	}

	bool read_file(const std::wstring& path, std::string* out)
	{
		FILE* f = _wfopen(path.c_str(), L"rb");
		if (!f) return false;
		fseek(f, 0, SEEK_END);
		const long size = ftell(f);
		fseek(f, 0, SEEK_SET);
		if (size <= 0 || size > 16384) { fclose(f); return false; }
		out->resize((size_t)size);
		const size_t got = fread(&(*out)[0], 1, out->size(), f);
		fclose(f);
		return got == out->size();
	}

	std::wstring temp_rtss_dir()
	{
		wchar_t base[MAX_PATH] = {};
		GetTempPathW(MAX_PATH, base);
		wchar_t unique[MAX_PATH] = {};
		swprintf_s(unique, L"%splugin-smoke-%lu-%llu", base,
			(unsigned long)GetCurrentProcessId(), (unsigned long long)GetTickCount64());
		CreateDirectoryW(unique, nullptr);
		CreateDirectoryW((std::wstring(unique) + L"\\Plugins").c_str(), nullptr);
		CreateDirectoryW((std::wstring(unique) + L"\\Plugins\\Client").c_str(), nullptr);
		return unique;
	}

	void remove_tree(const std::wstring& dir)
	{
		WIN32_FIND_DATAW fd{};
		HANDLE find = FindFirstFileW((dir + L"\\*").c_str(), &fd);
		if (find != INVALID_HANDLE_VALUE)
		{
			do
			{
				const std::wstring name = fd.cFileName;
				if (name == L"." || name == L"..") continue;
				const std::wstring full = dir + L"\\" + name;
				if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
					remove_tree(full);
				else
					DeleteFileW(full.c_str());
			} while (FindNextFileW(find, &fd));
			FindClose(find);
		}
		RemoveDirectoryW(dir.c_str());
	}
}

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	MockServer server;
	check(server.start(), "loopback plugin server started");
	if (!server.port())
	{
		std::printf("PLUGIN DELIVERY SMOKE FAIL\n");
		return 1;
	}

	const std::vector<uint8_t> plugin = pe32_fixture();
	uint8_t digest[32] = {};
	check(ytxw::crypto::Sha256(plugin.data(), plugin.size(), digest),
		"plugin fixture hashed");
	const std::string plugin_hash = hex32(digest);

	uint8_t token_raw[32] = {};
	for (int i = 0; i < 32; ++i) token_raw[i] = (uint8_t)(i + 1);
	const std::string bootstrap_token = b64(token_raw, sizeof(token_raw));

	uint8_t seed[32] = {};
	for (int i = 0; i < 32; ++i) seed[i] = (uint8_t)(0x30 + i);
	uint8_t pub[32] = {};
	ytxw_ed25519_keypair(pub, seed);
	const std::string manifest =
		"{\"kind\":\"host-plugin/v1\",\"product\":\"titan\","
		"\"version\":\"1.5.7\",\"version_code\":10507,"
		"\"min_installer_code\":10507,\"plugin_sha256\":\"" + plugin_hash +
		"\",\"plugin_size\":512,\"signer_key_id\":\"smoke-key\","
		"\"issued_at\":\"2026-12-04T00:00:00Z\"}";
	uint8_t sig[64] = {};
	check(ytxw_ed25519_sign(sig, seed, (const uint8_t*)manifest.data(), manifest.size()),
		"plugin manifest signed");
	server.signed_manifest = b64((const uint8_t*)manifest.data(), manifest.size());
	server.signature = b64(sig, sizeof(sig));
	server.manifest_hash = plugin_hash;
	server.envelope = build_envelope(plugin, token_raw, "titan", server.plugin_id, 10507);
	check(!server.envelope.empty(), "plugin envelope sealed");

	ytxw::net::PinnedEndpoint ep;
	ep.ipv4 = "127.0.0.1";
	ep.port = server.port();
	ep.host_header = "127.0.0.1";
	ep.plain_http = true;
	ep.skip_pin = true;
	ytxw::net::LoaderClient client;
	client.SetEndpoint(ep, true);
	client.SetManifestKey(pub);
	client.SetBearer(bootstrap_token);

	std::vector<uint8_t> fetched;
	installer::PluginStepCode code = installer::PluginStepCode::kOk;
	std::wstring error;
	check(installer::FetchAndVerifyPlugin(&client, bootstrap_token, "titan", ep,
		&fetched, {}, &error, &code) && fetched == plugin,
		"manifest + sealed plugin verified");

	// Bad signature fails before the download writes anything.
	server.bad_manifest = true;
	fetched.clear();
	check(!installer::FetchAndVerifyPlugin(&client, bootstrap_token, "titan", ep,
		&fetched, {}, &error, &code) &&
		code == installer::PluginStepCode::kManifestInvalid && fetched.empty(),
		"bad manifest signature rejected");
	server.bad_manifest = false;

	// Tampered envelope fails at plugin_verify.
	server.bad_envelope = true;
	fetched.clear();
	check(!installer::FetchAndVerifyPlugin(&client, bootstrap_token, "titan", ep,
		&fetched, {}, &error, &code) && fetched.empty(),
		"tampered envelope rejected");
	server.bad_envelope = false;

	// Minimum installer gate.
	server.min_installer = 10508;
	fetched.clear();
	check(!installer::FetchAndVerifyPlugin(&client, bootstrap_token, "titan", ep,
		&fetched, {}, &error, &code) &&
		code == installer::PluginStepCode::kVersionRejected,
		"old installer rejected");
	server.min_installer = 10507;

	// 403 taxonomy: license/Discord/maintenance is forbidden, not an old
	// installer; version_rejected remains the only re-download signal.
	server.forbidden_manifest = true;
	fetched.clear();
	check(!installer::FetchAndVerifyPlugin(&client, bootstrap_token, "titan", ep,
		&fetched, {}, &error, &code) &&
		code == installer::PluginStepCode::kForbidden,
		"manifest 403 not_authorized is forbidden");
	server.forbidden_manifest = false;

	server.version_manifest = true;
	fetched.clear();
	check(!installer::FetchAndVerifyPlugin(&client, bootstrap_token, "titan", ep,
		&fetched, {}, &error, &code) &&
		code == installer::PluginStepCode::kVersionRejected,
		"manifest 403 version_rejected is version rejected");
	server.version_manifest = false;

	server.forbidden_download = true;
	fetched.clear();
	check(!installer::FetchAndVerifyPlugin(&client, bootstrap_token, "titan", ep,
		&fetched, {}, &error, &code) &&
		code == installer::PluginStepCode::kForbidden,
		"download 403 not_authorized is forbidden");
	server.forbidden_download = false;

	server.version_download = true;
	fetched.clear();
	check(!installer::FetchAndVerifyPlugin(&client, bootstrap_token, "titan", ep,
		&fetched, {}, &error, &code) &&
		code == installer::PluginStepCode::kVersionRejected,
		"download 403 version_rejected is version rejected");
	server.version_download = false;

	const std::wstring rtss = temp_rtss_dir();
	const std::wstring target = rtss + L"\\Plugins\\Client\\OverlayBridge.dll";
	check(CreateDirectoryW((rtss + L"\\Plugins\\Client").c_str(), nullptr) != 0 ||
		GetLastError() == ERROR_ALREADY_EXISTS, "rtss client dir");

	// Stale 1.5.1 DLL is removed by the atomic write.
	{
		FILE* stale = _wfopen((rtss + L"\\Plugins\\Client\\OverlayUtility.dll").c_str(), L"wb");
		if (stale) { fwrite("stale", 1, 5, stale); fclose(stale); }
	}
	bool had_previous = false;
	check(installer::AtomicWritePlugin(rtss, plugin.data(), plugin.size(),
		&had_previous, &code, &error) && !had_previous,
		"plugin written atomically");
	check(GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES,
		"plugin target exists");
	check(GetFileAttributesW((rtss + L"\\Plugins\\Client\\OverlayUtility.dll").c_str()) ==
		INVALID_FILE_ATTRIBUTES, "stale plugin removed");

	WIN32_FIND_DATAW fd{};
	HANDLE leftovers = FindFirstFileW((rtss + L"\\Plugins\\Client\\*.tmp-*").c_str(), &fd);
	check(leftovers == INVALID_HANDLE_VALUE, "no temp files left");
	if (leftovers != INVALID_HANDLE_VALUE) FindClose(leftovers);
	leftovers = FindFirstFileW((rtss + L"\\Plugins\\Client\\*.bak-*").c_str(), &fd);
	check(leftovers == INVALID_HANDLE_VALUE, "no backup files left");
	if (leftovers != INVALID_HANDLE_VALUE) FindClose(leftovers);

	// Locked target: fail with sharing violation and leave the old bytes intact.
	std::string before;
	{
		FILE* f = _wfopen(target.c_str(), L"rb");
		if (f)
		{
			fseek(f, 0, SEEK_END);
			before.resize((size_t)ftell(f));
			fseek(f, 0, SEEK_SET);
			fread(&before[0], 1, before.size(), f);
			fclose(f);
		}
	}
	HANDLE lock = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ,
		nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	check(lock != INVALID_HANDLE_VALUE, "target locked for upgrade");
	if (lock != INVALID_HANDLE_VALUE)
	{
		check(!installer::AtomicWritePlugin(rtss, plugin.data(), plugin.size(),
			&had_previous, &code, &error) &&
			code == installer::PluginStepCode::kSharingViolation,
			"locked target reports sharing violation");
		CloseHandle(lock);
	}
	std::string after;
	{
		FILE* f = _wfopen(target.c_str(), L"rb");
		if (f)
		{
			fseek(f, 0, SEEK_END);
			after.resize((size_t)ftell(f));
			fseek(f, 0, SEEK_SET);
			fread(&after[0], 1, after.size(), f);
			fclose(f);
		}
	}
	check(before == after, "locked upgrade left existing plugin intact");
	check(installer::AtomicWritePlugin(rtss, plugin.data(), plugin.size(),
		&had_previous, &code, &error) && had_previous,
		"upgrade succeeds after unlock");

	// Deferred cache.dat: setup must not read or overwrite it until commit.
	const std::wstring cache = cache_path();
	check(!cache.empty(), "cache path resolved");
	DeleteFileW(cache.c_str());
	check(host::CommitRefreshToken("old-refresh-token"), "seed old cache.dat");
	std::string old_cache;
	check(read_file(cache, &old_cache), "old cache.dat readable");

	host::DeleteRefreshToken();
	check(host::CommitRefreshToken("old-refresh-token"), "re-seed old cache.dat");
	check(read_file(cache, &old_cache), "old cache.dat readable again");
	ytxw::net::LoaderClient token_client;
	token_client.SetEndpoint(ep, true);
	std::string refresh;
	std::string token_error;
	check(host::AcquireTokensDeferred(&token_client, "titan", false, nullptr,
		[](const std::string&) {}, &refresh, &token_error),
		"deferred device-code flow succeeded");
	check(server.device_starts.load() >= 1, "deferred flow used device-code");
	std::string after_acquire;
	check(read_file(cache, &after_acquire) && after_acquire == old_cache,
		"cache.dat untouched before commit");
	check(!refresh.empty(), "refresh token held in RAM");
	check(host::CommitRefreshToken(refresh), "refresh token committed");
	std::string after_commit;
	check(read_file(cache, &after_commit) && after_commit != old_cache,
		"cache.dat updated only after commit");
	host::DeleteRefreshToken();

	// A fresh install is removed if the later credential step rolls it back.
	installer::RollbackInstalledPlugin(rtss);
	check(GetFileAttributesW(target.c_str()) == INVALID_FILE_ATTRIBUTES,
		"fresh install rollback removed plugin");

	remove_tree(rtss);
	server.stop();
	if (g_failures == 0)
	{
		std::printf("PLUGIN DELIVERY SMOKE PASS\n");
		return 0;
	}
	std::printf("PLUGIN DELIVERY SMOKE FAIL (%d)\n", g_failures);
	return 1;
}
