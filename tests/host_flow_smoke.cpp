// Host-flow gate: real game-process selection, the real two-challenge device
// flow against an in-process loopback server, release-image authentication,
// worker-join refusal semantics, and a mapped hung-worker teardown.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "loader_flow.h"
#include "core/game/thread_join.h"
#include "ytxw/crypto.h"
#include "ytxw/mapper.h"
#include "ytxw/net.h"
#include "ytxw/seed_xor.h"

namespace
{
	int g_failures = 0;

	void check(bool ok, const char* what)
	{
		if (ok)
		{
			std::printf("[ ok ] %s\n", what);
		}
		else
		{
			std::printf("[FAIL] %s\n", what);
			++g_failures;
		}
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

	std::string make_challenge(size_t index)
	{
		uint8_t raw[32] = {};
		for (size_t i = 0; i < 32; ++i)
			raw[i] = (uint8_t)(index * 31 + i * 7 + 1);
		char encoded[64] = {};
		const size_t len = ytxw::crypto::Base64UrlEncode(raw, sizeof(raw),
			encoded, sizeof(encoded));
		return std::string(encoded, len);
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

		int challenge_count()
		{
			std::lock_guard<std::mutex> lock(mu_);
			return challenge_count_;
		}

		std::string last_child_sha256()
		{
			std::lock_guard<std::mutex> lock(mu_);
			return last_child_sha256_;
		}

		std::string last_session_challenge()
		{
			std::lock_guard<std::mutex> lock(mu_);
			return last_session_challenge_;
		}

		std::string first_challenge()
		{
			std::lock_guard<std::mutex> lock(mu_);
			return first_challenge_;
		}

		std::string second_challenge()
		{
			std::lock_guard<std::mutex> lock(mu_);
			return second_challenge_;
		}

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
			out->reserve(want);
			char buf[2048];
			while (out->size() < want)
			{
				const int got = recv(s, buf, (int)((std::min)(want - out->size(), sizeof(buf))), 0);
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

		void respond(SOCKET client, int status, const std::string& body)
		{
			const char* reason = status == 201 ? "Created" : "OK";
			std::string head = "HTTP/1.1 " + std::to_string(status) + " " + reason +
				"\r\nContent-Type: application/json\r\nContent-Length: " +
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
			const size_t first_space = head.find(' ');
			const size_t second_space = head.find(' ', first_space + 1);
			if (first_space == std::string::npos || second_space == std::string::npos)
				return;
			const std::string method = head.substr(0, first_space);
			const std::string path = head.substr(first_space + 1, second_space - first_space - 1);

			size_t content_length = 0;
			std::string lower = head;
			for (char& c : lower) c = (char)tolower((unsigned char)c);
			const size_t cl = lower.find("content-length:");
			if (cl != std::string::npos)
				content_length = (size_t)strtoul(head.c_str() + cl + 15, nullptr, 10);
			const bool expect = lower.find("expect: 100-continue") != std::string::npos;
			if (expect)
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
			if (method == "POST" && path == "/api/v1/loader/devices/challenge")
			{
				std::lock_guard<std::mutex> lock(mu_);
				++challenge_count_;
				const std::string challenge = make_challenge(challenge_count_);
				if (challenge_count_ == 1) first_challenge_ = challenge;
				else if (challenge_count_ == 2) second_challenge_ = challenge;
				respond(client, 200, "{\"challenge\":\"" + challenge +
					"\",\"expires_at\":\"2030-01-01T00:00:00Z\"}");
				return;
			}

			if (method == "POST" && path == "/api/v1/loader/devices/register")
			{
				std::string challenge;
				json_string(body, "challenge", &challenge);
				respond(client, 200,
					"{\"device_id\":\"device-smoke\",\"rotated\":false}");
				return;
			}

			if (method == "POST" && path == "/api/v1/loader/sessions")
			{
				std::string child;
				std::string challenge;
				json_string(body, "child_sha256", &child);
				json_string(body, "challenge", &challenge);
				{
					std::lock_guard<std::mutex> lock(mu_);
					last_child_sha256_ = child;
					last_session_challenge_ = challenge;
				}
				respond(client, 201,
					"{\"session_id\":\"11111111-2222-3333-4444-555555555555\","
					"\"state\":\"loader_authorized\","
					"\"telemetry_token\":\"" + std::string(43, 'T') + "\","
					"\"config_token\":\"config-smoke\","
					"\"heartbeat_interval_seconds\":15}");
				return;
			}

			respond(client, 404, "{}");
		}

		SOCKET listener_ = INVALID_SOCKET;
		uint16_t port_ = 0;
		std::atomic<bool> stop_{ false };
		std::thread thread_;
		std::mutex mu_;
		int challenge_count_ = 0;
		std::string first_challenge_;
		std::string second_challenge_;
		std::string last_child_sha256_;
		std::string last_session_challenge_;
	};

	bool read_file(const char* path, std::vector<uint8_t>* out)
	{
		FILE* f = fopen(path, "rb");
		if (!f) return false;
		fseek(f, 0, SEEK_END);
		const long size = ftell(f);
		fseek(f, 0, SEEK_SET);
		if (size <= 0 || size > 32 * 1024 * 1024) { fclose(f); return false; }
		out->resize((size_t)size);
		const size_t got = fread(out->data(), 1, out->size(), f);
		fclose(f);
		return got == out->size();
	}
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	setvbuf(stderr, nullptr, _IONBF, 0);

	// 1. Real process-name selection: the launcher and CEF browser never win.
	{
		check(!host::IsGameProcessName(L"FiveM.exe"), "FiveM.exe launcher skipped");
		check(!host::IsGameProcessName(L"FiveM_ChromeBrowser.exe"), "CEF browser skipped");
		check(host::IsGameProcessName(L"FiveM_b3258_GTAProcess.exe"), "GTAProcess recognized");
		check(host::IsGameProcessName(L"FiveM_b3258_GameProcess.exe"), "GameProcess recognized");

		const wchar_t* names[] = {
			L"FiveM.exe",
			L"FiveM_b3258_GTAProcess.exe",
			L"FiveM_ChromeBrowser.exe",
			L"FiveM_b3323_GameProcess.exe",
		};
		const DWORD pids[] = { 10, 20, 30, 40 };
		const DWORD threads[] = { 90, 210, 300, 180 };
		host::GameCandidate candidates[4];
		size_t count = 0;
		for (size_t i = 0; i < 4; ++i)
			if (host::IsGameProcessName(names[i]))
				candidates[count++] = { pids[i], threads[i] };
		check(count == 2 && host::SelectGameProcess(candidates, count) == 20,
			"highest-thread GTA child selected");
	}

	// 2. Two-challenge flow + CreateSession loader hash, real client code.
	{
		MockServer server;
		check(server.start(), "loopback server started");
		if (server.port())
		{
			ytxw::net::LoaderClient client;
			ytxw::net::PinnedEndpoint ep;
			ep.ipv4 = "127.0.0.1";
			ep.port = server.port();
			ep.host_header = "127.0.0.1";
			ep.plain_http = true;
			ep.skip_pin = true;
			client.SetEndpoint(ep, true);
			client.SetBearer("smoke-bearer");

			ytxw::net::LoaderTokens tokens;
			uint8_t salt[32] = {};
			for (int i = 0; i < 32; ++i) salt[i] = (uint8_t)(i + 1);
			char salt_b64[64] = {};
			const size_t salt_len = ytxw::crypto::Base64UrlEncode(salt, 32, salt_b64,
				sizeof(salt_b64));
			tokens.hwid_salt.assign(salt_b64, salt_len);

			ytxw::net::DeviceProofWire proof;
			ytxw::hwid::HardwareProfile profile;
			std::string core_b64, full_b64, error;
			const bool built = host::BuildDeviceProof(&client, "probe", tokens,
				&proof, &profile, &core_b64, &full_b64, &error);
			check(built, "two device challenges signed");

			const std::string release_runtime_sha(64, 'b');
			const std::string release_loader_sha(64, 'a');
			ytxw::net::SessionCreated session;
			const bool created = client.CreateSession("probe", "release-smoke",
				release_loader_sha, proof, &session);
			check(created, "CreateSession accepted");
			check(server.challenge_count() >= 2, "second challenge issued");
			check(server.first_challenge() != server.second_challenge(),
				"session challenge is fresh");
			check(proof.challenge == server.second_challenge(),
				"proof carries the fresh challenge");
			check(server.last_child_sha256() == release_loader_sha,
				"CreateSession sent loader_sha256");
			check(server.last_child_sha256() != release_runtime_sha,
				"runtime_sha256 never used as child hash");
			(void)profile;
		}
		server.stop();
	}

	// 3. Envelope metadata + zero-region hash must match the signed release.
	{
		std::vector<uint8_t> image(4096, 0x5A);
		const std::vector<std::pair<uint64_t, uint64_t>> regions = {
			{ 0x10, 16 }, { 0x100, 16 }, { 0x800, 16 }
		};
		for (const auto& r : regions)
			memset(image.data() + r.first, 0, (size_t)r.second);

		uint8_t digest[32] = {};
		check(ytxw::net::ZeroRegionsSha256(image.data(), image.size(), regions, digest),
			"zero-region hash computed");

		ytxw::net::ReleaseInfo release;
		release.release_id = "release-smoke";
		release.product = "probe";
		release.version_code = 7;
		release.runtime_sha256 = hex32(digest);
		release.regions = regions;

		ytxw::net::EnvelopeOpenResult opened;
		opened.plaintext = image;
		opened.metadata.release_id = release.release_id;
		opened.metadata.product = release.product;
		opened.metadata.version_code = release.version_code;
		opened.metadata.regions = regions;
		check(ytxw::net::VerifyDeliveredImageAgainstRelease(opened, release),
			"release image accepted");

		release.runtime_sha256[0] = release.runtime_sha256[0] == '0' ? '1' : '0';
		check(!ytxw::net::VerifyDeliveredImageAgainstRelease(opened, release),
			"tampered release hash rejected");

		release.runtime_sha256 = hex32(digest);
		opened.metadata.regions.clear();
		check(!ytxw::net::VerifyDeliveredImageAgainstRelease(opened, release),
			"regionless runtime envelope rejected");
	}

	// 4. Join propagation: a live worker keeps the handle set open.
	{
		HANDLE release = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		HANDLE fast = CreateThread(nullptr, 0, [](LPVOID) -> DWORD { return 0; }, nullptr, 0, nullptr);
		HANDLE slow = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
			WaitForSingleObject((HANDLE)p, INFINITE);
			return 0;
		}, release, 0, nullptr);

		std::vector<HANDLE> handles;
		std::mutex mtx;
		handles.push_back(fast);
		handles.push_back(slow);

		check(!game::threads::join_handles(handles, mtx, 60),
			"live worker refuses clean join");
		check(handles.size() == 1 && handles[0] == slow,
			"live worker handle retained");
		SetEvent(release);
		check(game::threads::join_handles(handles, mtx, 500),
			"released worker joins cleanly");
		check(handles.empty(), "all worker handles released");
		CloseHandle(release);
	}

	// 5. Mapped hung-worker stop hook: PanicUnmap refuses until released.
	if (argc > 1)
	{
		std::vector<uint8_t> blob;
		check(read_file(argv[1], &blob), "hung-worker image read");
		ytxw::mapper::MappedImage image;
		const bool mapped = blob.size() > 0 &&
			ytxw::mapper::MapInProcess(blob.data(), blob.size(), &image);
		check(mapped, "hung-worker image mapped");
		if (mapped)
		{
			check(ytxw::mapper::RunEntry(&image), "hung-worker entry ran");
			char close_name[24] = {};
			char release_name[24] = {};
			char state_name[24] = {};
			YTXW_XOR_LABEL(close_name, "PluginShutdown");
			YTXW_XOR_LABEL(release_name, "ReleaseWorker");
			YTXW_XOR_LABEL(state_name, "PluginQueryState");
			auto close_fn = (ytxw::mapper::StopHookFn)ytxw::mapper::ResolveMappedExport(
				&image, close_name);
			auto release_fn = (void(*)())ytxw::mapper::ResolveMappedExport(
				&image, release_name);
			auto state_fn = (int(*)())ytxw::mapper::ResolveMappedExport(
				&image, state_name);
			ytxw_wipe_stack(close_name, sizeof(close_name));
			ytxw_wipe_stack(release_name, sizeof(release_name));
			ytxw_wipe_stack(state_name, sizeof(state_name));
			check(close_fn != nullptr && release_fn != nullptr && state_fn != nullptr,
				"hung-worker exports resolved");
			if (close_fn && release_fn && state_fn)
			{
				ytxw::mapper::SetStopHook(&image, close_fn, nullptr);
				check(!ytxw::mapper::PanicUnmap(&image, 100),
					"PanicUnmap refused while worker is live");
				check(image.base != nullptr, "refused unmap kept the image");
				release_fn();
				for (int i = 0; i < 500 && state_fn() != 0; ++i)
					Sleep(1);
				check(state_fn() == 0, "worker observed release");
				check(ytxw::mapper::PanicUnmap(&image, 500),
					"PanicUnmap released after worker exit");
				check(image.base == nullptr, "clean unmap cleared the image");
			}
		}
	}
	else
	{
		std::printf("[FAIL] missing hung-worker DLL path\n");
		++g_failures;
	}

	// A manual-mapped fixture leaves CRT/TLS teardown entries behind when the
	// image is freed. Terminate without loader detach; the gate result is final.
	if (g_failures == 0)
	{
		std::printf("HOST FLOW SMOKE PASS\n");
		TerminateProcess(GetCurrentProcess(), 0);
	}
	std::printf("HOST FLOW SMOKE FAIL (%d)\n", g_failures);
	TerminateProcess(GetCurrentProcess(), 1);
}
