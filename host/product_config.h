#pragma once

#include <stdio.h>
#include <string.h>

#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <ytxw/config.h>
#include <ytxw/net.h>
#include <ytxw/runtime_api.h>
#include <ytxw/seed_xor.h>

// Owner-provisioned material is injected at build time. The header is
// gitignored and may live in host/ or in an include directory passed by
// -DTITAN_PROVISIONED_KEYS_DIR. Test builds generate ephemeral keys into the
// build tree and mark them with TITAN_PROVISIONED_KEYS_TEST.
#if defined(TITAN_PROVISIONED_KEYS_HEADER)
#include TITAN_PROVISIONED_KEYS_HEADER
#define TITAN_HAVE_PROVISIONED_KEYS 1
#elif defined(__has_include)
#if __has_include("provisioned_keys.h")
#include "provisioned_keys.h"
#define TITAN_HAVE_PROVISIONED_KEYS 1
#endif
#endif

namespace product
{
	inline void wipe(void* p, size_t n)
	{
		volatile unsigned char* v = (volatile unsigned char*)p;
		for (size_t i = 0; i < n; ++i) v[i] = 0;
	}

	// Owner-provisioned pins and keys are injected at build time. All-zero
	// material fails closed: the runtime never trusts an unverified receipt.
	struct Provisioned
	{
		unsigned char primary_spki[32];
		unsigned char backup_spki[32];
		unsigned char manifest_key[32];
		unsigned char receipt_key[32];
	};

	inline const Provisioned& provisioned()
	{
#ifdef TITAN_HAVE_PROVISIONED_KEYS
		static const Provisioned p = []()
		{
			Provisioned v{};
			memcpy(v.primary_spki, titan_provisioned::primary_spki, 32);
			memcpy(v.backup_spki, titan_provisioned::backup_spki, 32);
			memcpy(v.manifest_key, titan_provisioned::manifest_key, 32);
			memcpy(v.receipt_key, titan_provisioned::receipt_key, 32);
			return v;
		}();
		return p;
#else
		static const Provisioned p{};
		return p;
#endif
	}

	// Runtime fail-closed check: an all-zero pin/key set is never trusted.
	inline bool provisioned_ready()
	{
		const Provisioned& p = provisioned();
		unsigned char acc = 0;
		for (int i = 0; i < 32; ++i)
			acc |= (unsigned char)(p.primary_spki[i] | p.backup_spki[i] |
				p.manifest_key[i] | p.receipt_key[i]);
		return acc != 0;
	}

	inline void product_id(char out[32])
	{
		char decoded[16] = {};
		YTXW_XOR_LABEL(decoded, "titan");
		strncpy_s(out, 32, decoded, _TRUNCATE);
		wipe(decoded, sizeof(decoded));
	}

	// Decodes the loader hostname onto the stack. The literal never survives in
	// .rdata (scan-clean); the caller wipes its buffer after copying.
	inline void loader_host(char* out, size_t cap)
	{
		char decoded[32] = {};
		YTXW_XOR_LABEL(decoded, "api.titanbypass.com");
		strncpy_s(out, cap, decoded, _TRUNCATE);
		wipe(decoded, sizeof(decoded));
	}

	inline void fallback_ipv4(char out[16])
	{
		char decoded[16] = {};
		YTXW_XOR_LABEL(decoded, "147.135.65.137");
		strncpy_s(out, 16, decoded, _TRUNCATE);
		wipe(decoded, sizeof(decoded));
	}

	namespace detail
	{
		constexpr unsigned long long kResolveTtlMs = 10ull * 60ull * 1000ull;

		struct CachedEndpoint
		{
			char ipv4[16];
			unsigned long long fetched_ms;
		};

		inline SRWLOCK* cache_lock()
		{
			static SRWLOCK lock = SRWLOCK_INIT;
			return &lock;
		}

		inline CachedEndpoint* cache()
		{
			static CachedEndpoint entry{};
			return &entry;
		}

		inline bool cache_lookup(char out[16], unsigned long long now_ms)
		{
			bool hit = false;
			AcquireSRWLockShared(cache_lock());
			const CachedEndpoint* c = cache();
			if (c->ipv4[0] && now_ms - c->fetched_ms < kResolveTtlMs)
			{
				memcpy(out, c->ipv4, sizeof(c->ipv4));
				hit = true;
			}
			ReleaseSRWLockShared(cache_lock());
			return hit;
		}

		inline void cache_store(const char ipv4[16], unsigned long long now_ms)
		{
			AcquireSRWLockExclusive(cache_lock());
			CachedEndpoint* c = cache();
			memcpy(c->ipv4, ipv4, sizeof(c->ipv4));
			c->fetched_ms = now_ms;
			ReleaseSRWLockExclusive(cache_lock());
		}

		inline void cache_clear()
		{
			AcquireSRWLockExclusive(cache_lock());
			CachedEndpoint* c = cache();
			c->ipv4[0] = 0;
			c->fetched_ms = 0;
			ReleaseSRWLockExclusive(cache_lock());
		}

		inline void resolve_ipv4(char out[16], bool prefer_fallback)
		{
			if (prefer_fallback)
			{
				fallback_ipv4(out);
				return;
			}
			const unsigned long long now = GetTickCount64();
			if (cache_lookup(out, now)) return;

			char host[32] = {};
			loader_host(host, sizeof(host));
			std::string resolved;
			if (ytxw::net::ResolveHostDoH(host, &resolved) && !resolved.empty() &&
				resolved.size() < sizeof(out))
				strncpy_s(out, 16, resolved.c_str(), _TRUNCATE);
			else
				fallback_ipv4(out);
			wipe(host, sizeof(host));
			cache_store(out, now);
		}
	}

	// Drops a cached DoH answer. The pinned handshake already rejects a forged
	// address, but a stale or poisoned answer must not keep failing for the
	// whole TTL once the caller has proven the endpoint unreachable.
	inline void invalidate_resolution()
	{
		detail::cache_clear();
	}

	// Records an address that just completed a pinned request, so the runtime
	// stage reuses the working fallback instead of resolving the dead answer
	// again in the same launch.
	inline void cache_resolution(const char* ipv4)
	{
		if (ipv4 && ipv4[0]) detail::cache_store(ipv4, GetTickCount64());
	}

	// Resolves the loader hostname over DoH once (10 minute cache) and fills a
	// pinned endpoint that carries the hostname for SNI/Host routing. Falls back
	// to the compiled OVH address when DoH is unreachable or blocked, and can be
	// forced onto that address after a cached answer fails to complete.
	inline void resolve_endpoint(ytxw::net::PinnedEndpoint* ep, ytxw::YtxwHostMode mode,
		bool prefer_fallback = false)
	{
		if (!ep) return;
		*ep = ytxw::net::PinnedEndpoint{};
		char ip[16] = {};
		detail::resolve_ipv4(ip, prefer_fallback);
		char host[32] = {};
		loader_host(host, sizeof(host));

		const Provisioned& p = provisioned();
		ep->ipv4 = ip;
		ep->port = 8443;
		ep->host_header = host;
		ep->sni = host;
		ep->plain_http = false;
		ep->skip_pin = false;
		memcpy(ep->primary_spki_sha256, p.primary_spki, 32);
		memcpy(ep->backup_spki_sha256, p.backup_spki, 32);
		(void)mode;

		wipe(ip, sizeof(ip));
		wipe(host, sizeof(host));
	}

	// Compiled fallback endpoint, bypassing DoH and the resolver cache.
	inline void fallback_endpoint(ytxw::net::PinnedEndpoint* ep, ytxw::YtxwHostMode mode)
	{
		if (!ep) return;
		*ep = ytxw::net::PinnedEndpoint{};
		char ip[16] = {};
		fallback_ipv4(ip);
		char host[32] = {};
		loader_host(host, sizeof(host));

		const Provisioned& p = provisioned();
		ep->ipv4 = ip;
		ep->port = 8443;
		ep->host_header = host;
		ep->sni = host;
		ep->plain_http = false;
		ep->skip_pin = false;
		memcpy(ep->primary_spki_sha256, p.primary_spki, 32);
		memcpy(ep->backup_spki_sha256, p.backup_spki, 32);
		(void)mode;

		wipe(ip, sizeof(ip));
		wipe(host, sizeof(host));
	}

	inline void fill_runtime_config(YtxwRuntimeConfig* out, ytxw::YtxwHostMode mode)
	{
		if (!out) return;
		memset(out, 0, sizeof(*out));
		const Provisioned& p = provisioned();
		memcpy(out->primary_spki_sha256, p.primary_spki, 32);
		memcpy(out->backup_spki_sha256, p.backup_spki, 32);
		memcpy(out->manifest_ed25519_pubkey, p.manifest_key, 32);
		memcpy(out->receipt_ed25519_pubkey, p.receipt_key, 32);

		ytxw::net::PinnedEndpoint ep;
		resolve_endpoint(&ep, mode);
		snprintf(out->base_url, sizeof(out->base_url), "https://%s:%u",
			ep.ipv4.c_str(), (unsigned)ep.port);
		strncpy_s(out->host_header, sizeof(out->host_header), ep.host_header.c_str(), _TRUNCATE);
		strncpy_s(out->sni, sizeof(out->sni), ep.sni.c_str(), _TRUNCATE);

		out->host_mode = (uint16_t)mode;
		out->dev_http_allowed = 0;
		product_id(out->product_id);
	}

	inline void fill_product_config(ytxw::YtxwProductConfig* out, ytxw::YtxwHostMode mode)
	{
		if (!out) return;
		memset(out, 0, sizeof(*out));
		const Provisioned& p = provisioned();
		memcpy(out->primary_spki_sha256, p.primary_spki, 32);
		memcpy(out->backup_spki_sha256, p.backup_spki, 32);
		memcpy(out->manifest_ed25519_pubkey, p.manifest_key, 32);
		memcpy(out->receipt_ed25519_pubkey, p.receipt_key, 32);
		out->fallback_ipv4_be = (147u << 24) | (135u << 16) | (65u << 8) | 137u;
		out->fallback_port = 8443;
		out->host_mode = (uint16_t)mode;
		product_id(out->product_id);
	}
}
