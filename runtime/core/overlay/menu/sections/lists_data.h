#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <cstdint>

namespace lists_data
{
	struct row_pos { float x, y, z; };

	struct player_row_t
	{
		std::string name;
		float       distance;
		bool        is_admin;
		row_pos     coords;
		int         netid = 0;
		uint64_t    ped   = 0;
	};

	inline std::vector<player_row_t> players;
	inline std::mutex                players_mutex;

	inline auto snapshot_players() -> std::vector<player_row_t>
	{
		std::lock_guard<std::mutex> lk(players_mutex);
		return players;
	}

	struct vehicle_row_t
	{
		std::string name;
		std::string plate;
		float       distance;
		bool        occupied;
		bool        has_driver;
		bool        driver_is_npc;
		row_pos     coords;
		uint32_t    lock_state;
	};

	inline std::vector<vehicle_row_t> vehicles;
	inline std::mutex                 vehicles_mutex;

	inline auto snapshot_vehicles() -> std::vector<vehicle_row_t>
	{
		std::lock_guard<std::mutex> lk(vehicles_mutex);
		return vehicles;
	}
}
