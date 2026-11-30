#pragma once

#include <cstdlib>
#include <cstring>
#include <string>

#include <ytxw/net.h>
#include <ytxw/runtime_api.h>

namespace runtime_session
{
	struct State
	{
		bool     dev = false;
		std::string config_token;
		std::string product;
		uint64_t version_code = 0;
		ytxw::net::PinnedEndpoint endpoint;
	};

	inline State& get()
	{
		static State state;
		return state;
	}

	inline bool parse_endpoint(const char* url, ytxw::net::PinnedEndpoint* ep, bool* plain)
	{
		if (!url || !ep || !plain) return false;
		std::string value(url);
		bool http = false;
		const std::string https_prefix = "https://";
		const std::string http_prefix = "http://";
		if (value.rfind(https_prefix, 0) == 0)
			value = value.substr(https_prefix.size());
		else if (value.rfind(http_prefix, 0) == 0)
		{
			value = value.substr(http_prefix.size());
			http = true;
		}
		size_t slash = value.find('/');
		if (slash != std::string::npos) value = value.substr(0, slash);
		size_t colon = value.find(':');
		std::string host = colon == std::string::npos ? value : value.substr(0, colon);
		if (host.empty()) return false;
		uint16_t port = http ? 80 : 8443;
		if (colon != std::string::npos)
		{
			int parsed = atoi(value.c_str() + colon + 1);
			if (parsed <= 0 || parsed > 65535) return false;
			port = (uint16_t)parsed;
		}
		ep->ipv4 = host;
		ep->port = port;
		ep->plain_http = http;
		*plain = http;
		return true;
	}

	inline void set_from_handoff(const YtxwSessionHandoff* handoff, const YtxwRuntimeConfig* cfg, bool dev)
	{
		State& s = get();
		s = State{};
		s.dev = dev;
		if (handoff) s.config_token = handoff->config_token;
		if (cfg)
		{
			s.product = cfg->product_id;
			s.version_code = handoff ? handoff->version_code : 0;
			bool plain = false;
			if (!parse_endpoint(cfg->base_url, &s.endpoint, &plain))
			{
				s.endpoint = ytxw::net::PinnedEndpoint{};
			}
			else
			{
				s.endpoint.host_header = cfg->host_header[0] ? cfg->host_header : s.endpoint.ipv4;
				s.endpoint.sni = cfg->sni;
				s.endpoint.plain_http = plain;
				memcpy(s.endpoint.primary_spki_sha256, cfg->primary_spki_sha256, 32);
				memcpy(s.endpoint.backup_spki_sha256, cfg->backup_spki_sha256, 32);
			}
		}
	}

	inline bool usable()
	{
		const State& s = get();
		if (s.dev) return true;
		return !s.config_token.empty() && !s.endpoint.ipv4.empty();
	}
}
