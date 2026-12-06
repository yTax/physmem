#include "cloud_configs.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "runtime_session.h"

#include "net/mini_json.h"
#include "ytxw/net.h"
#include "ytxw/seed_xor.h"

namespace cloud_configs
{
	namespace
	{
		using ytxw::json::Value;

		constexpr size_t kMaxDevFile = 2 * 1024 * 1024;

		bool valid_path_id(const std::string& value)
		{
			if (value.empty() || value.size() > 64) return false;
			for (unsigned char c : value)
			{
				const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
					(c >= '0' && c <= '9') || c == '_' || c == '-';
				if (!ok) return false;
			}
			return true;
		}

		std::string configs_base()
		{
			return YTXW_XOR_STRING("/api/v1/loader/configs");
		}

		std::string configs_item(const std::string& id)
		{
			return configs_base() + "/" + id;
		}

		std::string value_text(const Value& v)
		{
			std::string out;
			switch (v.type)
			{
			case ytxw::json::Type::Null: out = "null"; break;
			case ytxw::json::Type::Bool: out = v.b ? "true" : "false"; break;
			case ytxw::json::Type::Number:
			{
				char buf[40];
				if (std::isfinite(v.num) &&
					v.num >= -9007199254740992.0 && v.num <= 9007199254740992.0 &&
					v.num == (double)(long long)v.num)
					snprintf(buf, sizeof(buf), "%lld", (long long)v.num);
				else
					snprintf(buf, sizeof(buf), "%.9g",
						std::isfinite(v.num) ? v.num : 0.0);
				out = buf;
				break;
			}
			case ytxw::json::Type::String: ytxw::json::AppendString(v.str, &out); break;
			case ytxw::json::Type::Array:
			{
				out = "[";
				for (size_t i = 0; i < v.arr.size(); ++i)
				{
					if (i) out.push_back(',');
					out += value_text(v.arr[i]);
				}
				out += "]";
				break;
			}
			case ytxw::json::Type::Object:
			{
				out = "{";
				for (size_t i = 0; i < v.obj.size(); ++i)
				{
					if (i) out.push_back(',');
					ytxw::json::AppendString(v.obj[i].first, &out);
					out.push_back(':');
					out += value_text(v.obj[i].second);
				}
				out += "}";
				break;
			}
			}
			return out;
		}

		std::string str_field(const Value& v, const char* key)
		{
			const std::string* s = v.get_string(key);
			return s ? *s : std::string();
		}

		bool parse_entry(const Value& v, Entry* e)
		{
			if (!v.is_object() || !e) return false;
			*e = Entry{};
			e->id = str_field(v, "id");
			e->share_code = str_field(v, "share_code");
			e->title = str_field(v, "title");
			e->description = str_field(v, "description");
			e->visibility = str_field(v, "visibility");
			e->author = str_field(v, "author_name");
			if (const std::string* body = v.get_string("body"))
			{
				e->body = *body;
			}
			else if (const Value* body_obj = v.get("config"))
			{
				e->body = value_text(*body_obj);
			}
			auto read_revision = [](const Value* value) -> int
			{
				if (!value || !value->is_number() || !std::isfinite(value->num))
					return 0;
				if (value->num <= 0) return 0;
				if (value->num >= 2147483647.0) return 2147483647;
				return (int)value->num;
			};
			e->revision = read_revision(v.get("head_revision"));
			e->pinned_revision = read_revision(v.get("pinned_revision"));
			if (const Value* ua = v.get("update_available"); ua && ua->is_bool())
				e->update_available = ua->b;
			if (const Value* a = v.get("autoload"); a && a->is_bool())
				e->autoload = a->b;
			if (const Value* f = v.get("favorite"); f && f->is_bool())
				e->favorite = f->b;
			if (const Value* m = v.get("marketplace"); m && m->is_bool())
				e->marketplace = m->b;
			else
				e->marketplace = v.get("pinned_revision") != nullptr || v.get("keep_own_binds") != nullptr;
			return true;
		}

		bool dev_path(std::string* path)
		{
			// The runtime is hosted by RTSS.exe whose working directory is under
			// Program Files. Use the user's temp directory so -Dev configs are
			// writable without elevation.
			char temp[MAX_PATH] = {};
			const DWORD len = GetTempPathA(MAX_PATH, temp);
			if (len == 0 || len >= MAX_PATH) return false;
			*path = std::string(temp, len) + "dev-configs.json";
			return true;
		}

		bool dev_read(std::string* text)
		{
			std::string path;
			dev_path(&path);
			FILE* f = fopen(path.c_str(), "rb");
			if (!f) { text->clear(); return true; }
			fseek(f, 0, SEEK_END);
			long n = ftell(f);
			fseek(f, 0, SEEK_SET);
			if (n < 0 || (size_t)n > kMaxDevFile) { fclose(f); return false; }
			text->resize((size_t)n);
			size_t got = fread(text->data(), 1, (size_t)n, f);
			fclose(f);
			return got == (size_t)n;
		}

		bool dev_write(const std::string& text)
		{
			std::string path;
			dev_path(&path);
			FILE* f = fopen(path.c_str(), "wb");
			if (!f) return false;
			size_t wrote = fwrite(text.data(), 1, text.size(), f);
			fclose(f);
			return wrote == text.size();
		}

		bool dev_parse(std::vector<Entry>* out)
		{
			out->clear();
			std::string text;
			if (!dev_read(&text)) return false;
			if (text.empty())
			{
				text = "{\"configs\":[]}";
			}
			Value root;
			if (!ytxw::json::Parse(text.data(), text.size(), &root) || !root.is_object())
				return false;
			const Value* arr = root.get("configs");
			if (!arr || !arr->is_array()) return false;
			for (const auto& v : arr->arr)
			{
				Entry e;
				if (parse_entry(v, &e)) out->push_back(std::move(e));
			}
			return true;
		}

		bool dev_save_all(const std::vector<Entry>& entries)
		{
			std::string out = "{\"configs\":[";
			for (size_t i = 0; i < entries.size(); ++i)
			{
				if (i) out.push_back(',');
				const Entry& e = entries[i];
				out += "{\"id\":";
				ytxw::json::AppendString(e.id, &out);
				out += ",\"share_code\":";
				ytxw::json::AppendString(e.share_code, &out);
				out += ",\"title\":";
				ytxw::json::AppendString(e.title, &out);
				out += ",\"description\":";
				ytxw::json::AppendString(e.description, &out);
				out += ",\"visibility\":";
				ytxw::json::AppendString(e.visibility.empty() ? "private" : e.visibility, &out);
				out += ",\"autoload\":";
				out += e.autoload ? "true" : "false";
				out += ",\"favorite\":";
				out += e.favorite ? "true" : "false";
				out += ",\"body\":";
				ytxw::json::AppendString(e.body, &out);
				out += "}";
			}
			out += "]}";
			return dev_write(out);
		}

		bool http_request(const char* method, const std::string& path,
		                  const std::string& body, bool has_body,
		                  ytxw::net::HttpResponse* out, std::string* error)
		{
			runtime_session::State& s = runtime_session::get();
			if (s.dev)
			{
				if (error) *error = "dev mode";
				return false;
			}
			if (!runtime_session::usable())
			{
				if (error) *error = "no config session";
				return false;
			}
			std::vector<std::pair<std::string, std::string>> headers;
			headers.emplace_back(YTXW_XOR_STRING("Content-Type"),
				YTXW_XOR_STRING("application/json"));
			headers.emplace_back(YTXW_XOR_STRING("X-Config-Token"), s.config_token);
			const std::vector<uint8_t>* req = nullptr;
			std::vector<uint8_t> bytes;
			if (has_body)
			{
				bytes.assign(body.begin(), body.end());
				req = &bytes;
			}
			ytxw::net::PinnedEndpoint ep = s.endpoint;
			if (ep.timeout_ms == 0) ep.timeout_ms = 2500;
			if (!ytxw::net::PinnedRequest(method, ep, path.c_str(), req,
			                              headers, false, out))
			{
				if (error) *error = "transport";
				return false;
			}
			if (out->status < 200 || out->status >= 300)
			{
				if (error) *error = "http " + std::to_string(out->status);
				return false;
			}
			return true;
		}

		bool parse_single(const ytxw::net::HttpResponse& resp, const char* key, Entry* out, std::string* error)
		{
			Value root;
			if (!ytxw::json::Parse((const char*)resp.body.data(), resp.body.size(), &root) || !root.is_object())
			{
				if (error) *error = "bad reply";
				return false;
			}
			const Value* v = root.get(key);
			if (!v || !parse_entry(*v, out))
			{
				if (error) *error = "missing config";
				return false;
			}
			return true;
		}
	}

	bool available()
	{
		return runtime_session::usable();
	}

	bool list(std::vector<Entry>* out, std::string* error)
	{
		if (!out) return false;
		out->clear();
		runtime_session::State& s = runtime_session::get();
		if (s.dev) return dev_parse(out);

		ytxw::net::HttpResponse resp;
		if (!http_request("GET", YTXW_XOR_STRING("/api/v1/loader/configs?view=mine"),
			std::string(), false, &resp, error))
			return false;
		Value root;
		if (!ytxw::json::Parse((const char*)resp.body.data(), resp.body.size(), &root) || !root.is_object())
		{
			if (error) *error = "bad reply";
			return false;
		}
		const Value* arr = root.get("configs");
		if (!arr || !arr->is_array()) return true;
		for (const auto& v : arr->arr)
		{
			Entry e;
			if (parse_entry(v, &e))
			{
				e.marketplace = false;
				out->push_back(std::move(e));
			}
		}
		return true;
	}

	bool get(const std::string& id_or_share, Entry* out, std::string* error)
	{
		if (!out) return false;
		runtime_session::State& s = runtime_session::get();
		if (s.dev)
		{
			std::vector<Entry> entries;
			if (!dev_parse(&entries))
			{
				if (error) *error = "dev read";
				return false;
			}
			for (auto& e : entries)
			{
				if (e.id == id_or_share || e.title == id_or_share || e.share_code == id_or_share)
				{
					*out = std::move(e);
					return true;
				}
			}
			if (error) *error = "not found";
			return false;
		}

		if (!valid_path_id(id_or_share))
		{
			if (error) *error = "invalid config id";
			return false;
		}
		ytxw::net::HttpResponse resp;
		if (!http_request("GET", configs_item(id_or_share), std::string(), false, &resp, error))
			return false;
		return parse_single(resp, "config", out, error);
	}

	bool save(const Entry& entry, Entry* out, std::string* error)
	{
		runtime_session::State& s = runtime_session::get();
		const std::string body = entry.body.empty() ? "{}" : entry.body;
		if (s.dev)
		{
			std::vector<Entry> entries;
			if (!dev_parse(&entries))
			{
				if (error) *error = "dev read";
				return false;
			}
			Entry saved = entry;
			if (saved.id.empty())
			{
				char idbuf[48];
				snprintf(idbuf, sizeof(idbuf), "dev-%llu", (unsigned long long)GetTickCount64());
				saved.id = idbuf;
				char code[32];
				snprintf(code, sizeof(code), "TCFG-DEV0-%04X", (unsigned)(GetTickCount64() & 0xFFFF));
				saved.share_code = code;
			}
			saved.body = body;
			bool found = false;
			for (auto& e : entries)
			{
				const bool match = !entry.id.empty()
					? (e.id == entry.id)
					: (!saved.title.empty() && e.title == saved.title);
				if (match)
				{
					e = saved;
					found = true;
					break;
				}
			}
			if (!found) entries.push_back(saved);
			if (!dev_save_all(entries))
			{
				if (error) *error = "dev write";
				return false;
			}
			if (out) *out = saved;
			return true;
		}

		std::string product_json;
		ytxw::json::AppendString(s.product, &product_json);
		std::string title_json;
		ytxw::json::AppendString(entry.title, &title_json);
		std::string desc_json;
		ytxw::json::AppendString(entry.description, &desc_json);
		std::string vis_json;
		ytxw::json::AppendString(entry.visibility.empty() ? "private" : entry.visibility, &vis_json);

		std::string payload;
		if (entry.id.empty())
		{
			payload = "{\"product\":" + product_json + ",\"title\":" + title_json +
				",\"description\":" + desc_json + ",\"visibility\":" + vis_json +
				",\"autoload\":" + (entry.autoload ? "true" : "false") +
				",\"config\":" + body + "}";
		}
		else
		{
			payload = "{\"title\":" + title_json + ",\"description\":" + desc_json +
				",\"autoload\":" + (entry.autoload ? "true" : "false") +
				",\"config\":" + body + "}";
		}

		if (!entry.id.empty() && !valid_path_id(entry.id))
		{
			if (error) *error = "invalid config id";
			return false;
		}
		ytxw::net::HttpResponse resp;
		const std::string path = entry.id.empty() ? configs_base()
		                                          : configs_item(entry.id);
		if (!http_request(entry.id.empty() ? "POST" : "PUT", path, payload, true, &resp, error))
			return false;
		return parse_single(resp, "config", out, error);
	}

	bool remove(const std::string& id, std::string* error)
	{
		runtime_session::State& s = runtime_session::get();
		if (s.dev)
		{
			std::vector<Entry> entries;
			if (!dev_parse(&entries)) return false;
			entries.erase(std::remove_if(entries.begin(), entries.end(),
				[&](const Entry& e) { return e.id == id; }), entries.end());
			return dev_save_all(entries);
		}
		if (!valid_path_id(id))
		{
			if (error) *error = "invalid config id";
			return false;
		}
		ytxw::net::HttpResponse resp;
		return http_request("DELETE", configs_item(id), std::string(), false, &resp, error);
	}

	bool update_meta(const std::string& id, const std::string& title, bool autoload, bool favorite, std::string* error)
	{
		runtime_session::State& s = runtime_session::get();
		if (s.dev)
		{
			std::vector<Entry> entries;
			if (!dev_parse(&entries))
			{
				if (error) *error = "dev read";
				return false;
			}
			for (auto& e : entries)
			{
				if (e.id != id) continue;
				if (!title.empty()) e.title = title;
				e.autoload = autoload;
				e.favorite = favorite;
			}
			return dev_save_all(entries);
		}
		if (!valid_path_id(id))
		{
			if (error) *error = "invalid config id";
			return false;
		}
		std::string title_json;
		ytxw::json::AppendString(title, &title_json);
		const std::string payload = "{\"title\":" + title_json +
			",\"autoload\":" + (autoload ? "true" : "false") +
			",\"favorite\":" + (favorite ? "true" : "false") + "}";
		ytxw::net::HttpResponse resp;
		return http_request("PATCH", configs_item(id) + YTXW_XOR_STRING("/meta"),
			payload, true, &resp, error);
	}

	bool import_share(const std::string& code, bool keep_own_binds, std::string* error)
	{
		runtime_session::State& s = runtime_session::get();
		if (s.dev)
		{
			if (error) *error = "import needs a session";
			return false;
		}
		if (!valid_path_id(code))
		{
			if (error) *error = "invalid share code";
			return false;
		}
		const std::string payload = std::string("{\"keep_own_binds\":") +
			(keep_own_binds ? "true" : "false") + "}";
		ytxw::net::HttpResponse resp;
		return http_request("POST", configs_item(code) + YTXW_XOR_STRING("/import"),
			payload, true, &resp, error);
	}

	bool import_library(const std::string& id_or_share, bool keep_own_binds, std::string* error)
	{
		return import_share(id_or_share, keep_own_binds, error);
	}

	bool sync_library(const std::string& lib_id, Entry* out, std::string* error)
	{
		if (!valid_path_id(lib_id))
		{
			if (error) *error = "invalid library id";
			return false;
		}
		runtime_session::State& s = runtime_session::get();
		if (s.dev)
		{
			if (error) *error = "sync needs a session";
			return false;
		}
		ytxw::net::HttpResponse resp;
		if (!http_request("POST", configs_base() + YTXW_XOR_STRING("/library/") +
			lib_id + YTXW_XOR_STRING("/sync"), std::string(), false, &resp, error))
			return false;
		Entry parsed;
		if (!parse_single(resp, "library", &parsed, error)) return false;
		parsed.marketplace = true;
		if (out) *out = std::move(parsed);
		return true;
	}

	bool library(std::vector<Entry>* out, std::string* error)
	{
		if (!out) return false;
		out->clear();
		runtime_session::State& s = runtime_session::get();
		if (s.dev) return true;
		ytxw::net::HttpResponse resp;
		if (!http_request("GET", YTXW_XOR_STRING("/api/v1/loader/configs?view=library"),
			std::string(), false, &resp, error))
			return false;
		Value root;
		if (!ytxw::json::Parse((const char*)resp.body.data(), resp.body.size(), &root) || !root.is_object())
		{
			if (error) *error = "bad reply";
			return false;
		}
		const Value* arr = root.get("library");
		if (!arr || !arr->is_array()) return true;
		for (const auto& v : arr->arr)
		{
			Entry e;
			if (parse_entry(v, &e))
			{
				e.marketplace = true;
				out->push_back(std::move(e));
			}
		}
		return true;
	}
}
