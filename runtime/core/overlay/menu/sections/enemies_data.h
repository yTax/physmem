#pragma once

#include <string>
#include <unordered_set>
#include <vector>
#include <mutex>
#include <atomic>
#include <cstdint>

namespace enemies_data
{
	struct entry_t
	{
		std::string name;
		int         netid = 0;
		bool operator==(const entry_t& o) const { return name == o.name && netid == o.netid; }
	};

	struct hasher_t
	{
		size_t operator()(const entry_t& e) const
		{
			return std::hash<std::string>()(e.name) ^ ((size_t)(uint32_t)e.netid * 0x9E3779B1u);
		}
	};

	inline std::unordered_set<entry_t, hasher_t> entries;
	inline std::mutex                            mu;
	inline std::atomic<bool>                     any_enemy{ false };

	inline auto add(const std::string& name, int netid) -> void
	{
		std::lock_guard<std::mutex> lk(mu);
		entries.insert({ name, netid });
		any_enemy.store(!entries.empty(), std::memory_order_relaxed);
	}

	inline auto remove_all_by_name(const std::string& name) -> void
	{
		std::lock_guard<std::mutex> lk(mu);
		for (auto it = entries.begin(); it != entries.end(); )
			it = (it->name == name) ? entries.erase(it) : std::next(it);
		any_enemy.store(!entries.empty(), std::memory_order_relaxed);
	}

	inline auto toggle(const std::string& name, int netid) -> bool
	{
		std::lock_guard<std::mutex> lk(mu);
		bool was_enemy = entries.find({ name, netid }) != entries.end()
		              || (netid != 0 && entries.find({ name, 0 }) != entries.end());
		bool r;
		if (was_enemy)
		{
			for (auto it = entries.begin(); it != entries.end(); )
				it = (it->name == name) ? entries.erase(it) : std::next(it);
			r = false;
		}
		else
		{
			entries.insert({ name, netid });
			r = true;
		}
		any_enemy.store(!entries.empty(), std::memory_order_relaxed);
		return r;
	}

	inline auto has_any() -> bool
	{
		return any_enemy.load(std::memory_order_relaxed);
	}

	inline auto is_enemy(const std::string& name, int netid) -> bool
	{
		if (name.empty()) return false;
		if (!any_enemy.load(std::memory_order_relaxed)) return false;
		std::lock_guard<std::mutex> lk(mu);
		if (entries.find({ name, netid }) != entries.end()) return true;
		if (netid != 0 && entries.find({ name, 0 }) != entries.end()) return true;
		return false;
	}
}
