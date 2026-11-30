#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <imgui.h>
#include <core/overlay/menu/sections/fonts_shared.h>

namespace weapon_glyphs
{
	struct icon_t { ImFont* font; const char* glyph; };

	inline auto by_name(const std::string& name) -> icon_t
	{
		ImFont* a = fonts_shared::weapon_font_a;
		ImFont* b = fonts_shared::weapon_font_b;
		if (name.empty()) return { nullptr, nullptr };

		auto contains = [&](const char* sub) -> bool { return name.find(sub) != std::string::npos; };

		if (contains("UNARMED"))            return { b, "Z" };
		if (contains("DAGGER"))             return { a, "d" };
		if (contains("KNIFE"))              return { a, "2" };
		if (contains("MACHETE"))            return { a, "4" };
		if (contains("HATCHET"))            return { a, "u" };
		if (contains("HAMMER"))             return { a, "t" };
		if (contains("CROWBAR"))            return { a, "c" };
		if (contains("WRENCH"))             return { b, "b" };
		if (contains("BAT"))                return { a, "K" };
		if (contains("GOLFCLUB"))           return { a, "o" };
		if (contains("NIGHTSTICK"))         return { a, "(" };
		if (contains("KNUCKLE"))            return { a, "3" };
		if (contains("BATTLEAXE"))          return { a, "L" };
		if (contains("POOLCUE"))            return { a, "/" };
		if (contains("FLASHLIGHT"))         return { a, "m" };
		if (contains("SWITCHBLADE"))        return { b, "W" };
		if (contains("BOTTLE"))             return { a, "M" };

		if (contains("PISTOL_MK2") || contains("PISTOLMK2")) return { a, "," };
		if (contains("PISTOL50"))           return { a, "-" };
		if (contains("APPISTOL"))           return { a, "D" };
		if (contains("COMBATPISTOL"))       return { a, "Y" };
		if (contains("SNSPISTOL_MK2") || contains("SNSPISTOLMK2")) return { b, "P" };
		if (contains("SNSPISTOL") || contains("SNS_PISTOL")) return { b, "O" };
		if (contains("HEAVYPISTOL"))        return { a, "w" };
		if (contains("VINTAGEPISTOL"))      return { b, "a" };
		if (contains("MARKSMANPISTOL"))     return { a, "6" };
		if (contains("CERAMICPISTOL"))      return { a, "U" };
		if (contains("MACHINEPISTOL"))      return { a, "5" };
		if (contains("GADGETPISTOL"))       return { a, "n" };
		if (contains("TECPISTOL"))          return { b, "Y" };
		if (contains("FLAREGUN"))           return { a, "l" };
		if (contains("RAYPISTOL"))          return { b, "E" };
		if (contains("STUNGUN"))            return { b, "U" };
		if (contains("REVOLVER_MK2") || contains("REVOLVERMK2")) return { b, "G" };
		if (contains("NAVYREVOLVER"))       return { a, "'" };
		if (contains("REVOLVER"))           return { b, "F" };
		if (contains("DOUBLEACTION"))       return { a, "f" };
		if (contains("PISTOLXM3"))          return { a, "." };
		if (contains("PISTOL"))             return { a, "+" };

		if (contains("MICROSMG"))           return { a, "!" };
		if (contains("SMG_MK2") || contains("SMGMK2")) return { b, "K" };
		if (contains("ASSAULTSMG"))         return { a, "H" };
		if (contains("MINISMG"))            return { a, "$" };
		if (contains("COMBATPDW"))          return { a, "X" };
		if (contains("SMG"))                return { b, "J" };

		if (contains("PUMPSHOTGUN_MK2") || contains("PUMPSHOTGUNMK2")) return { a, "~" };
		if (contains("PUMPSHOTGUN"))        return { a, "}" };
		if (contains("SAWNOFFSHOTGUN"))     return { b, "I" };
		if (contains("ASSAULTSHOTGUN"))     return { a, "G" };
		if (contains("BULLPUPSHOTGUN"))     return { a, "P" };
		if (contains("HEAVYSHOTGUN"))       return { a, "y" };
		if (contains("DBSHOTGUN"))          return { a, "e" };
		if (contains("AUTOSHOTGUN"))        return { a, "I" };
		if (contains("COMBATSHOTGUN"))      return { a, "Z" };
		if (contains("MUSKET"))             return { a, "&" };

		if (contains("ASSAULTRIFLE_MK2") || contains("ASSAULTRIFLEMK2")) return { a, "F" };
		if (contains("ASSAULTRIFLE"))       return { a, "E" };
		if (contains("CARBINERIFLE_MK2") || contains("CARBINERIFLEMK2")) return { a, "T" };
		if (contains("CARBINERIFLE"))       return { a, "S" };
		if (contains("ADVANCEDRIFLE"))      return { a, "C" };
		if (contains("SPECIALCARBINE_MK2") || contains("SPECIALCARBINEMK2")) return { b, "R" };
		if (contains("SPECIALCARBINE"))     return { b, "Q" };
		if (contains("BULLPUPRIFLE_MK2") || contains("BULLPUPRIFLEMK2")) return { a, "O" };
		if (contains("BULLPUPRIFLE"))       return { a, "N" };
		if (contains("COMPACTRIFLE"))       return { a, "b" };
		if (contains("MILITARYRIFLE"))      return { a, "\"" };
		if (contains("HEAVYRIFLE"))         return { a, "x" };
		if (contains("PRECISIONRIFLE"))     return { a, "{" };
		if (contains("TACTICALRIFLE"))      return { b, "X" };
		if (contains("MARKSMANRIFLE_MK2") || contains("MARKSMANRIFLEMK2")) return { a, "8" };
		if (contains("MARKSMANRIFLE"))      return { a, "7" };
		if (contains("RAYCARBINE"))         return { b, "C" };

		if (contains("MACHINE_GUN") || contains("MACHINEGUN")) return { a, "9" };
		if (contains("COMBATMG_MK2") || contains("COMBATMGMK2")) return { a, "W" };
		if (contains("COMBATMG"))           return { a, "V" };
		if (contains("GUSENBERG"))          return { a, "s" };
		if (contains("MG"))                 return { a, "9" };

		if (contains("HEAVYSNIPER_MK2") || contains("HEAVYSNIPERMK2")) return { a, "0" };
		if (contains("HEAVYSNIPER"))        return { a, "z" };
		if (contains("SNIPERRIFLE"))        return { b, "M" };

		if (contains("MINIGUN"))            return { a, "#" };
		if (contains("RAYMINIGUN"))         return { b, "D" };

		if (contains("RPG"))                return { b, "H" };
		if (contains("GRENADELAUNCHER_SMOKE")) return { a, "r" };
		if (contains("GRENADELAUNCHER"))    return { a, "q" };
		if (contains("HOMINGLAUNCHER"))     return { a, "1" };
		if (contains("COMPACTLAUNCHER"))    return { a, "a" };
		if (contains("EMPLAUNCHER"))        return { a, "g" };
		if (contains("FIREWORK"))           return { a, "j" };
		if (contains("RAILGUNXM3"))         return { b, "B" };
		if (contains("RAILGUN"))            return { b, "A" };

		if (contains("GRENADE"))            return { a, "p" };
		if (contains("BZGAS"))              return { a, "Q" };
		if (contains("SMOKEGRENADE"))       return { b, "L" };
		if (contains("FLARE"))              return { a, "k" };
		if (contains("MOLOTOV"))            return { a, "%" };
		if (contains("STICKYBOMB"))         return { b, "S" };
		if (contains("PROXMINE"))           return { a, "|" };
		if (contains("SNOWBALL"))           return { b, "N" };
		if (contains("PIPEBOMB"))           return { a, "*" };
		if (contains("BALL"))               return { a, "J" };
		if (contains("PETROLCAN"))          return { a, ")" };
		if (contains("FERTILIZERCAN"))      return { a, "h" };
		if (contains("HAZARDCAN"))          return { a, "v" };
		if (contains("FIREEXTINGUISHER"))   return { a, "i" };
		if (contains("PARACHUTE"))          return { a, "A" };

		return { nullptr, nullptr };
	}

	inline auto by_name_cached(uint32_t hash, const std::string& name) -> icon_t
	{
		static std::unordered_map<uint32_t, icon_t> memo;
		static ImFont* font_a = nullptr;
		static ImFont* font_b = nullptr;

		if (font_a != fonts_shared::weapon_font_a || font_b != fonts_shared::weapon_font_b)
		{
			memo.clear();
			font_a = fonts_shared::weapon_font_a;
			font_b = fonts_shared::weapon_font_b;
		}

		if (!hash) return by_name(name);

		if (auto it = memo.find(hash); it != memo.end())
			return it->second;

		if (memo.size() > 512) memo.clear();
		return memo.emplace(hash, by_name(name)).first->second;
	}

	inline auto get(uint32_t hash) -> icon_t
	{
		ImFont* a = fonts_shared::weapon_font_a;
		ImFont* b = fonts_shared::weapon_font_b;

		switch (hash)
		{
			case 0x92A27487: return { a, "d" };  // dagger
			case 0x958A4A8F: return { a, "K" };  // bat
			case 0xF9E6AA4B: return { a, "M" };  // bottle
			case 0x84BD7BFD: return { a, "c" };  // crowbar
			case 0xA2719263: return { b, "Z" };  // unarmed
			case 0x8BB05FD7: return { a, "m" };  // flashlight
			case 0x440E4788: return { a, "o" };  // golfclub
			case 0x4E875F73: return { a, "t" };  // hammer
			case 0xF9DCBF2D: return { a, "u" };  // hatchet
			case 0xD8DF3C3C: return { a, "3" };  // knuckle
			case 0x99B507EA: return { a, "2" };  // knife
			case 0xDD5DF8D9: return { a, "4" };  // machete
			case 0xDFE37640: return { b, "W" };  // switchblade
			case 0x678B81B1: return { a, "(" };  // nightstick
			case 0x19044EE0: return { b, "b" };  // wrench
			case 0xCD274149: return { a, "L" };  // battleaxe
			case 0x94117305: return { a, "/" };  // poolcue
			case 0x1B06D571: return { a, "+" };  // pistol
			case 0xBFE256D4: return { a, "," };  // pistolmk2
			case 0x5EF9FEC4: return { a, "Y" };  // combatpistol
			case 0x22D8FE39: return { a, "D" };  // appistol
			case 0x3656C8C1: return { b, "U" };  // stungun
			case 0x99AEEB3B: return { a, "-" };  // pistol50
			case 0xBFD21232: return { b, "O" };  // snspistol
			case 0x88374054: return { b, "P" };  // snspistolmk2
			case 0xD205520E: return { a, "w" };  // heavypistol
			case 0x83839C4:  return { b, "a" };  // vintagepistol
			case 0x47757124: return { a, "l" };  // flaregun
			case 0xDC4DB296: return { a, "6" };  // marksmanpistol
			case 0xC1B3C3D1: return { b, "F" };  // revolver
			case 0xCB96392F: return { b, "G" };  // revolvermk2
			case 0x97EA20B8: return { a, "f" };  // doubleaction
			case 0x2B5EF5EC: return { a, "U" };  // ceramicpistol
			case 0x13532244: return { a, "!" };  // microsmg
			case 0x2BE6766B: return { b, "J" };  // smg
			case 0x78A97CD0: return { b, "K" };  // smgmk2
			case 0xEFE7E2DF: return { a, "H" };  // assaultsmg
			case 0xA3D4D34:  return { a, "X" };  // combatpdw
			case 0xDB1AA450: return { a, "5" };  // machinepistol
			case 0xBD248B55: return { a, "$" };  // minismg
			case 0x1D073A89: return { a, "}" };  // pumpshotgun
			case 0x555AF99A: return { a, "~" };  // pumpshotgun_mk2
			case 0x7846A318: return { b, "I" };  // sawnoffshotgun
			case 0xE284C527: return { a, "G" };  // assaultshotgun
			case 0x9D61E50F: return { a, "P" };  // bullpupshotgun
			case 0xA89CB99E: return { a, "&" };  // musket
			case 0x3AABBBAA: return { a, "y" };  // heavyshotgun
			case 0xEF951FBB: return { a, "e" };  // dbshotgun
			case 0x12E82D3D: return { a, "I" };  // autoshotgun
			case 0xBFEFFF6D: return { a, "E" };  // assaultrifle
			case 0x394F415C: return { a, "F" };  // assaultrifle_mk2
			case 0x83BF0278: return { a, "S" };  // carbinerifle
			case 0xFAD1F1C9: return { a, "T" };  // carbinerifle_mk2
			case 0xAF113F99: return { a, "C" };  // advancedrifle
			case 0xC0A3098D: return { b, "Q" };  // specialcarbine
			case 0x969C3D67: return { b, "R" };  // specialcarbine_mk2
			case 0x7F229F94: return { a, "N" };  // bullpuprifle
			case 0x84D6FAFD: return { a, "O" };  // bullpuprifle_mk2
			case 0x624FE830: return { a, "b" };  // compactrifle
			case 0x9D07F764: return { a, "9" };  // machine_gun
			case 0x7FD62962: return { a, "V" };  // combatmg
			case 0xDBBD7280: return { a, "W" };  // combatmg_mk2
			case 0x61012683: return { a, "s" };  // gusenberg
			case 0x5FC3C11:  return { b, "M" };  // sniperrifle
			case 0xC472FE2:  return { a, "z" };  // heavysniper
			case 0xA914799:  return { a, "0" };  // heavysniper_mk2
			case 0xC734385A: return { a, "7" };  // marksmanrifle
			case 0x6A6C02E0: return { a, "8" };  // marksmanrifle_mk2
			case 0xB1CA77B1: return { b, "H" };  // rpg
			case 0xA284510B: return { a, "q" };  // grenadelauncher
			case 0x4DD2DC56: return { a, "r" };  // grenadelauncher_smoke
			case 0x42BF8A85: return { a, "#" };  // minigun
			case 0x7F7497E5: return { a, "j" };  // firework
			case 0x6D544C99: return { b, "A" };  // railgun
			case 0x63AB0442: return { a, "1" };  // hominglauncher
			case 0x781FE4A:  return { a, "a" };  // compactlauncher
			case 0x93E220BD: return { a, "p" };  // grenade
			case 0xA0973D5E: return { a, "Q" };  // bzgas
			case 0xFDBC8A50: return { b, "L" };  // smokegrenade
			case 0x497FACC3: return { a, "k" };  // flare
			case 0x24B17070: return { a, "%" };  // molotov
			case 0x2C3731D9: return { b, "S" };  // stickybomb
			case 0xAB564B93: return { a, "|" };  // proxmine
			case 0x787F0BB:  return { b, "N" };  // snowball
			case 0xBA45E8B8: return { a, "*" };  // pipebomb
			case 0x23C9F95C: return { a, "J" };  // ball
			case 0x34A67B97: return { a, ")" };  // petrolcan
			case 0x60EC506:  return { a, "i" };  // fireextinguisher
			case 0xFBAB5776: return { a, "A" };  // parachute
			case 0x5A96BA4:  return { a, "Z" };  // combatshotgun
			case 0x184140A1: return { a, "h" };  // fertilizercan
			case 0xBA536372: return { a, "v" };  // hazardcan
			case 0xC78D71B4: return { a, "x" };  // heavyrifle
			case 0x9D1F17E6: return { a, "\"" }; // militaryrifle
			case 0x917F6C8C: return { a, "'" };  // navyrevolver
			case 0x1BC4FDB9: return { a, "." };  // pistolxm3
			case 0x6E7DDDEC: return { a, "{" };  // precisionrifle
			case 0xFEA23564: return { b, "B" };  // railgunxm3
			case 0x476BF155: return { b, "C" };  // raycarbine
			case 0xB62D1F67: return { b, "D" };  // rayminigun
			case 0xAF3696A1: return { b, "E" };  // raypistol
			case 0x3813FC08: return { b, "T" };  // stone_hatchet
			case 0x45CD9CF3: return { b, "V" };  // stungun_mp
			case 0xD1D5F52B: return { b, "X" };  // tacticalrifle
			case 0x14E5AFD5: return { b, "Y" };  // tecpistol
			case 0x57A4368C: return { a, "n" };  // gadgetpistol
			case 0xDB26713A: return { a, "g" };  // emplauncher
			default:         return { nullptr, nullptr };
		}
	}
}
