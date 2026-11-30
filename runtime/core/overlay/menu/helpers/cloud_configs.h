#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cloud_configs
{
	struct Entry
	{
		std::string id;
		std::string share_code;
		std::string title;
		std::string description;
		std::string visibility;
		std::string body; // schema-2 JSON document as text
		std::string author;
		int revision = 0;
		int pinned_revision = 0;
		bool update_available = false;
		bool autoload = false;
		bool favorite = false;
		bool marketplace = false;
		uint64_t updated_at = 0;
	};

	bool available();
	bool list(std::vector<Entry>* out, std::string* error);
	bool get(const std::string& id_or_share, Entry* out, std::string* error);
	bool save(const Entry& entry, Entry* out, std::string* error);
	bool remove(const std::string& id, std::string* error);
	bool update_meta(const std::string& id, const std::string& title, bool autoload,
	                 bool favorite, std::string* error);
	bool import_share(const std::string& code, bool keep_own_binds, std::string* error);
	bool import_library(const std::string& id_or_share, bool keep_own_binds,
	                    std::string* error);
	bool sync_library(const std::string& lib_id, Entry* out, std::string* error);
	bool library(std::vector<Entry>* out, std::string* error);
}
