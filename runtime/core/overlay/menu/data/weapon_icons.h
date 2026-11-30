#pragma once

#include "weapon_icons_data.h"
#include <core/overlay/menu/helpers/image.h>

namespace weapon_icons
{
	inline std::unordered_map<uint32_t, ImTextureID> g_map;
	inline bool g_loaded = false;

	inline constexpr auto joaat(const char* s) -> uint32_t
	{
		uint32_t h = 0;
		for (; *s; ++s)
		{
			char c = *s;
			if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
			h += (uint32_t)(uint8_t)c;
			h += h << 10;
			h ^= h >> 6;
		}
		h += h << 3;
		h ^= h >> 11;
		h += h << 15;
		return h;
	}

	inline auto add_one(uint32_t hash, const unsigned char* data, size_t size) -> void
	{
		if (!data || !size) return;
		ImTextureID tex = image->load(data, (int)size);
		if (tex) g_map[hash] = tex;
	}

	#define WI_ADD(name) add_one(joaat(#name), FiveM_Weapons::name, sizeof(FiveM_Weapons::name))

	inline auto init() -> void
	{
		if (g_loaded) return;
		g_loaded = true;

		WI_ADD(gadget_parachute);
		WI_ADD(weapon_advancedrifle);
		WI_ADD(weapon_appistol);
		WI_ADD(weapon_assaultrifle);
		WI_ADD(weapon_assaultrifle_mk2);
		WI_ADD(weapon_assaultshotgun);
		WI_ADD(weapon_assaultsmg);
		WI_ADD(weapon_autoshotgun);
		WI_ADD(weapon_ball);
		WI_ADD(weapon_bat);
		WI_ADD(weapon_battleaxe);
		WI_ADD(weapon_bottle);
		WI_ADD(weapon_bullpuprifle);
		WI_ADD(weapon_bullpuprifle_mk2);
		WI_ADD(weapon_bullpupshotgun);
		WI_ADD(weapon_bzgas);
		WI_ADD(weapon_carbinerifle);
		WI_ADD(weapon_carbinerifle_mk2);
		WI_ADD(weapon_ceramicpistol);
		WI_ADD(weapon_combatmg);
		WI_ADD(weapon_combatmg_mk2);
		WI_ADD(weapon_combatpdw);
		WI_ADD(weapon_combatpistol);
		WI_ADD(weapon_combatshotgun);
		WI_ADD(weapon_compactlauncher);
		WI_ADD(weapon_compactrifle);
		WI_ADD(weapon_crowbar);
		WI_ADD(weapon_dagger);
		WI_ADD(weapon_dbshotgun);
		WI_ADD(weapon_doubleaction);
		WI_ADD(weapon_fireextinguisher);
		WI_ADD(weapon_firework);
		WI_ADD(weapon_flare);
		WI_ADD(weapon_flaregun);
		WI_ADD(weapon_flashlight);
		WI_ADD(weapon_gadgetpistol);
		WI_ADD(weapon_golfclub);
		WI_ADD(weapon_grenade);
		WI_ADD(weapon_grenadelauncher);
		WI_ADD(weapon_grenadelauncher_smoke);
		WI_ADD(weapon_gusenberg);
		WI_ADD(weapon_hammer);
		WI_ADD(weapon_hatchet);
		WI_ADD(weapon_hazardcan);
		WI_ADD(weapon_heavypistol);
		WI_ADD(weapon_heavyshotgun);
		WI_ADD(weapon_heavysniper);
		WI_ADD(weapon_hominglauncher);
		WI_ADD(weapon_knife);
		WI_ADD(weapon_knuckle);
		WI_ADD(weapon_machete);
		WI_ADD(weapon_machinepistol);
		WI_ADD(weapon_marksmanpistol);
		WI_ADD(weapon_marksmanrifle);
		WI_ADD(weapon_marksmanrifle_mk2);
		WI_ADD(weapon_mg);
		WI_ADD(weapon_microsmg);
		WI_ADD(weapon_militaryrifle);
		WI_ADD(weapon_minigun);
		WI_ADD(weapon_minismg);
		WI_ADD(weapon_molotov);
		WI_ADD(weapon_musket);
		WI_ADD(weapon_navyrevolver);
		WI_ADD(weapon_nightstick);
		WI_ADD(weapon_petrolcan);
		WI_ADD(weapon_pipebomb);
		WI_ADD(weapon_pistol);
		WI_ADD(weapon_pistol50);
		WI_ADD(weapon_pistol_mk2);
		WI_ADD(weapon_poolcue);
		WI_ADD(weapon_proxmine);
		WI_ADD(weapon_pumpshotgun);
		WI_ADD(weapon_pumpshotgun_mk2);
		WI_ADD(weapon_railgun);
		WI_ADD(weapon_raycarbine);
		WI_ADD(weapon_rayminigun);
		WI_ADD(weapon_raypistol);
		WI_ADD(weapon_revolver);
		WI_ADD(weapon_revolver_mk2);
		WI_ADD(weapon_rpg);
		WI_ADD(weapon_sawnoffshotgun);
		WI_ADD(weapon_smg);
		WI_ADD(weapon_smg_mk2);
		WI_ADD(weapon_smokegrenade);
		WI_ADD(weapon_sniperrifle);
		WI_ADD(weapon_snowball);
		WI_ADD(weapon_snspistol);
		WI_ADD(weapon_snspistol_mk2);
		WI_ADD(weapon_specialcarbine);
		WI_ADD(weapon_specialcarbine_mk2);
		WI_ADD(weapon_stickybomb);
		WI_ADD(weapon_stone_hatchet);
		WI_ADD(weapon_stungun);
		WI_ADD(weapon_switchblade);
		WI_ADD(weapon_unarmed);
		WI_ADD(weapon_vintagepistol);
		WI_ADD(weapon_wrench);
	}

	#undef WI_ADD

	inline auto get(uint32_t weapon_hash) -> ImTextureID
	{
		auto it = g_map.find(weapon_hash);
		if (it != g_map.end()) return it->second;

		auto pf = g_map.find(joaat("weapon_pistol"));
		if (pf != g_map.end()) return pf->second;

		return nullptr;
	}
}
