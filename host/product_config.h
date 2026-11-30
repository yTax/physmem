#pragma once

#include <stdio.h>
#include <string.h>

#include <ytxw/config.h>
#include <ytxw/runtime_api.h>
#include <ytxw/seed_xor.h>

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
		static const Provisioned p{};
		return p;
	}

	inline void product_id(char out[32])
	{
		char decoded[16] = {};
		YTXW_XOR_LABEL(decoded, "titan");
		strncpy_s(out, 32, decoded, _TRUNCATE);
		wipe(decoded, sizeof(decoded));
	}

	inline void endpoint(char* url, size_t cap)
	{
		static const unsigned char ip[4] = { 147, 135, 65, 137 };
		snprintf(url, cap, "https://%u.%u.%u.%u:8443", ip[0], ip[1], ip[2], ip[3]);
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
		endpoint(out->base_url, sizeof(out->base_url));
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
