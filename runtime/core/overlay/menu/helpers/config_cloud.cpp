// Cloud Configs v2 serializer/deserializer. The wire document is schema 2:
// stable semantic slugs, named string-set flags, binds kept outside settings,
// friends/enemies/locations, unknown-key retention, and declarative
// migrations. No registry path is referenced anywhere in this file.
#include "../headers/config.h"

#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "../sections/friends_data.h"
#include "../sections/enemies_data.h"
#include "../sections/locations_model.h"

#include "config_migrations.h"
#include "net/mini_json.h"
#include "runtime_session.h"

namespace
{
	using ytxw::json::Value;

	struct slug_entry { const char* label; const char* slug; };

	const slug_entry kSlugTable[] = {
		{ "Enable Visuals", "visuals.enabled" },
		{ "Targets##esp", "visuals.targets" },
		{ "Visible Check##esp", "visuals.visible.check" },
		{ "Spectator List", "visuals.spectator.list" },
		{ "Radar##radar", "radar.radar" },
		{ "Radar Size##radar", "radar.size" },
		{ "Radar Range##radar", "radar.range" },
		{ "Radar Show Peds##radar", "radar.show.peds" },
		{ "Radar Show Names##radar", "radar.show.names" },
		{ "Radar Rotate##radar", "radar.rotate" },
		{ "Keybind List", "visuals.keybind.list" },
		{ "Render Distance", "visuals.render.distance" },
		{ "Target RGB", "visuals.target.rgb" },
		{ "Enable Skeleton", "visuals.skeleton.enabled" },
		{ "Enable Skeleton##vis", "visuals.skeleton.enabled.color_visible" },
		{ "Enable Skeleton##invis", "visuals.skeleton.enabled.color_invisible" },
		{ "Skeleton Thickness", "visuals.skeleton.thickness" },
		{ "Enable Head Circle", "visuals.head.circle.enabled" },
		{ "Enable Head Circle##vis", "visuals.head.circle.enabled.color_visible" },
		{ "Enable Head Circle##invis", "visuals.head.circle.enabled.color_invisible" },
		{ "Head Circle Style", "visuals.head.circle.style" },
		{ "Head Circle Size", "visuals.head.circle.size" },
		{ "Head Circle Thickness", "visuals.head.circle.thickness" },
		{ "Show Flags", "visuals.show.flags" },
		{ "Show Flags##color", "visuals.show.flags.color" },
		{ "Enable Box", "visuals.box.enabled" },
		{ "Enable Box##vis", "visuals.box.enabled.color_visible" },
		{ "Enable Box##invis", "visuals.box.enabled.color_invisible" },
		{ "Enable Box##style", "visuals.box.enabled.style" },
		{ "Enable Box##fill", "visuals.box.enabled.fill_color" },
		{ "Enable View Angle", "visuals.view.angle.enabled" },
		{ "Enable View Angle##color", "visuals.view.angle.enabled.color" },
		{ "Enable Health", "visuals.health.enabled" },
		{ "Health Position##color", "visuals.health.position.color" },
		{ "Health Position##pos", "visuals.health.position.position" },
		{ "Enable Armor", "visuals.armor.enabled" },
		{ "Armor Position##color", "visuals.armor.position.color" },
		{ "Armor Position##pos", "visuals.armor.position.position" },
		{ "Enable Name", "visuals.name.enabled" },
		{ "Enable Name##vis", "visuals.name.enabled.color_visible" },
		{ "Enable Name##invis", "visuals.name.enabled.color_invisible" },
		{ "Enable Name##pos", "visuals.name.enabled.position" },
		{ "Enable Weapon", "visuals.weapon.enabled" },
		{ "Enable Weapon##vis", "visuals.weapon.enabled.color_visible" },
		{ "Enable Weapon##invis", "visuals.weapon.enabled.color_invisible" },
		{ "Enable Weapon##pos", "visuals.weapon.enabled.position" },
		{ "Enable Weapon##display", "visuals.weapon.enabled.display" },
		{ "Weapon Icon Size", "visuals.weapon.icon.size" },
		{ "Hide Unarmed", "misc.hide.unarmed" },
		{ "Enable Distance", "visuals.distance.enabled" },
		{ "Enable Distance##vis", "visuals.distance.enabled.color_visible" },
		{ "Enable Distance##invis", "visuals.distance.enabled.color_invisible" },
		{ "Enable Distance##pos", "visuals.distance.enabled.position" },
		{ "Show Friends##color", "friends.show.friends.color" },
		{ "Show Enemies##color", "visuals.show.enemies.color" },
		{ "Enable Vehicle ESP", "vehicle.esp.enabled" },
		{ "Only Unoccupied", "misc.only.unoccupied" },
		{ "Vehicle Render Distance", "vehicle.render.distance" },
		{ "Enable Vehicle Box", "vehicle.box.enabled" },
		{ "Enable Vehicle Box##color", "vehicle.box.enabled.color" },
		{ "Vehicle Box Style", "vehicle.box.style" },
		{ "Enable Vehicle Skeleton", "vehicle.skeleton.enabled" },
		{ "Enable Vehicle Skeleton##color", "vehicle.skeleton.enabled.color" },
		{ "Enable Vehicle Wheels", "vehicle.wheels.enabled" },
		{ "Vehicle Wheels Radius", "vehicle.wheels.radius" },
		{ "Enable Vehicle Marker", "vehicle.marker.enabled" },
		{ "Enable Vehicle Marker##color", "vehicle.marker.enabled.color" },
		{ "Vehicle Marker Size", "vehicle.marker.size" },
		{ "Enable Vehicle Plate", "vehicle.plate.enabled" },
		{ "Enable Vehicle Plate##color", "vehicle.plate.enabled.color" },
		{ "Enable Vehicle Name", "vehicle.name.enabled" },
		{ "Enable Vehicle Name##color", "vehicle.name.enabled.color" },
		{ "Enable Vehicle Lock State", "vehicle.lock.state.enabled" },
		{ "Enable Vehicle Driver", "vehicle.driver.enabled" },
		{ "Enable Vehicle Distance", "vehicle.distance.enabled" },
		{ "Enable Vehicle Distance##color", "vehicle.distance.enabled.color" },
		{ "Enable Vehicle Speed", "vehicle.speed.enabled" },
		{ "Enable Vehicle Speed##color", "vehicle.speed.enabled.color" },
		{ "Enable Vehicle Health", "vehicle.health.enabled" },
		{ "Enable Vehicle Health##color", "vehicle.health.enabled.color" },
		{ "Enable Vehicle Health##pos", "vehicle.health.enabled.position" },
		{ "Silent Aim", "misc.silent.aim" },
		{ "FOV X", "misc.fov.x" },
		{ "FOV Y", "misc.fov.y" },
		{ "Max Distance", "visuals.max.distance" },
		{ "Hitbox", "visuals.hitbox" },
		{ "Closest Bones", "misc.closest.bones" },
		{ "Visible Check##silent", "silent_aim.visible.check" },
		{ "Targets##silent", "silent_aim.targets" },
		{ "Prediction", "misc.prediction" },
		{ "Instant Hit##silent", "silent_aim.instant.hit" },
		{ "Respect Weapon Range", "visuals.respect.weapon.range" },
		{ "Target Lock", "misc.target.lock" },
		{ "Target Wheels", "misc.target.wheels" },
		{ "Target Wheels##mode", "misc.target.wheels.mode" },
		{ "Miss Chance", "misc.miss.chance" },
		{ "Magic Bullet", "misc.magic.bullet" },
		{ "Show FOV", "misc.show.fov" },
		{ "Show FOV##color", "misc.show.fov.color" },
		{ "Aim Line", "misc.aim.line" },
		{ "Aim Line##color", "misc.aim.line.color" },
		{ "Triggerbot", "misc.triggerbot" },
		{ "Max Distance##trig", "triggerbot.max.distance" },
		{ "Delay##trig", "triggerbot.delay" },
		{ "Random Delay##trig", "triggerbot.random.delay" },
		{ "Delay Min##trig", "triggerbot.delay.min" },
		{ "Delay Max##trig", "triggerbot.delay.max" },
		{ "Fire Mode##trig", "triggerbot.fire.mode" },
		{ "Shot Interval##trig", "triggerbot.shot.interval" },
		{ "Shot Count##trig", "triggerbot.shot.count" },
		{ "Visible Check##trig", "triggerbot.visible.check" },
		{ "Respect Range##trig", "triggerbot.respect.range" },
		{ "Targets##trig", "triggerbot.targets" },
		{ "Skip In Vehicle##trig", "triggerbot.skip.in.vehicle" },
		{ "Head Only##trig", "triggerbot.head.only" },
		{ "Max Target Speed##trig", "triggerbot.max.target.speed" },
		{ "Aimbot", "misc.aimbot" },
		{ "FOV X##ab", "aimbot.fov.x" },
		{ "FOV Y##ab", "aimbot.fov.y" },
		{ "Max Distance##ab", "aimbot.max.distance" },
		{ "Hitbox##ab", "aimbot.hitbox" },
		{ "Closest Bones##ab", "aimbot.closest.bones" },
		{ "Target Selection##ab", "aimbot.target.selection" },
		{ "Visible Check##ab", "aimbot.visible.check" },
		{ "Respect Weapon Range##ab", "aimbot.respect.weapon.range" },
		{ "Targets##ab", "aimbot.targets" },
		{ "Sticky Aim##ab", "aimbot.sticky.aim" },
		{ "Show FOV##ab", "aimbot.show.fov" },
		{ "Show FOV##ab_color", "aimbot.show.fov.color" },
		{ "Show Line##ab", "aimbot.show.line" },
		{ "Show Line##ab_color", "aimbot.show.line.color" },
		{ "Smooth##ab", "aimbot.smooth" },
		{ "Aim Style##ab", "aimbot.aim.style" },
		{ "Smooth Horizontal##ab", "aimbot.smooth.horizontal" },
		{ "Smooth Vertical##ab", "aimbot.smooth.vertical" },
		{ "Aim Speed##ab", "aimbot.aim.speed" },
		{ "Roll Aim Boost##ab", "aimbot.roll.aim.boost" },
		{ "Roll Boost Multiplier##ab", "aimbot.roll.boost.multiplier" },
		{ "Stream Proof", "settings.stream.proof" },
		{ "Show Cursor In Captures", "settings.show.cursor.in.captures" },
		{ "Projector", "settings.projector" },
		{ "Projector Monitor", "settings.projector.monitor" },
		{ "Projector Cursor", "settings.projector.cursor" },
		{ "Overlay On Projector", "settings.overlay.on.projector" },
		{ "VSync", "settings.vsync" },
		{ "Max FPS", "settings.max.fps" },
		{ "Menu Key", "settings.menu.key" },
		{ "Panic Key", "settings.panic.key" },
		{ "Menu Accent Color##color", "settings.menu.accent.color.color" },
		{ "ESP Font", "settings.esp.font" },
		{ "ESP Font Size", "settings.esp.font.size" },
		{ "ESP Font Outline", "settings.esp.font.outline" },
		{ "ESP Font Outline##color", "settings.esp.font.outline.color" },
		{ "ESP Font Outline Thickness", "settings.esp.font.outline.thickness" },
		{ "God Mode##xp", "exploits.god.mode" },
		{ "Invisible##xp", "exploits.invisible" },
		{ "Desync##xp", "exploits.desync" },
		{ "Fake Lag##xp", "exploits.fake.lag" },
		{ "Fake Lag Ms##xp", "exploits.fake.lag.ms" },
		{ "No Collision##xp", "exploits.no.collision" },
		{ "Infinite Combat Roll##xp", "exploits.infinite.combat.roll" },
		{ "No Ragdoll##xp", "exploits.no.ragdoll" },
		{ "Infinite Stamina##xp", "exploits.infinite.stamina" },
		{ "Double Shot##xp", "exploits.double.shot" },
		{ "Double Damage##xp", "exploits.double.damage" },
		{ "Anti HS##xp", "exploits.anti.hs" },
		{ "Clear Others##antihs_xp", "exploits.clear.others" },
		{ "Bubble##xp", "exploits.bubble" },
		{ "Clear Others##bubble_xp", "exploits.clear.others.2" },
		{ "Friend Protect##xp", "exploits.friend.protect" },
		{ "Fast Run##xp", "exploits.fast.run" },
		{ "Fast Run Speed##xp", "exploits.fast.run.speed" },
		{ "Solo Session##xp", "exploits.solo.session" },
		{ "Auto TP to Waypoint##xp", "exploits.auto.tp.to.waypoint" },
		{ "NoClip##xp", "exploits.noclip" },
		{ "NoClip Speed##xp", "exploits.noclip.speed" },
		{ "NoClip Modifier##xp", "exploits.noclip.modifier" },
		{ "Friend Aim Bind##fh", "friends.friend.aim.bind" },
		{ "Friend Proximity Radius##fh", "friends.friend.proximity.radius" },
		{ "Friend Show 3D Circle##fh", "friends.friend.show.3d.circle" },
		{ "Friend 3D Circle##fh_color", "friends.friend.3d.circle.color" },
		{ "Friend Show Targets##fh", "friends.friend.show.targets" },
		{ "Anti Speedboost##xp", "exploits.anti.speedboost" },
		{ "Anti Peek##xp", "exploits.anti.peek" },
		{ "Range##anti_peek", "anti_peek.range" },
		{ "##anti_peek_mode", "anti_peek.anti.peek.mode" },
		{ "No Recoil##xp", "exploits.no.recoil" },
		{ "No Spread##xp", "exploits.no.spread" },
		{ "Infinite Range##xp", "exploits.infinite.range" },
		{ "Rapid Fire##xp", "exploits.rapid.fire" },
		{ "Infinite Ammo##xp", "exploits.infinite.ammo" },
		{ "Unlock Actions##xp", "exploits.unlock.actions" },
		{ "No Reload##xp", "exploits.no.reload" },
		{ "Edit Weapon Size##xp", "exploits.edit.weapon.size" },
		{ "Weapon Size##xp", "exploits.weapon.size" },
		{ "Ammo Amount##xp", "exploits.ammo.amount" },
		{ "Vehicle God Mode##xp", "exploits.vehicle.god.mode" },
		{ "Unlock All Nearby##xp", "exploits.unlock.all.nearby" },
		{ "Lock All Nearby##xp", "exploits.lock.all.nearby" },
		{ "Vehicle Custom Color##xp", "exploits.vehicle.custom.color" },
		{ "Primary Color##xp", "exploits.primary.color" },
		{ "Secondary Color##xp", "exploits.secondary.color" },
		{ "Vehicle Rainbow##xp", "exploits.vehicle.rainbow" },
		{ "Rainbow Speed##xp", "exploits.rainbow.speed" },
		{ "Jumping Car##xp", "exploits.jumping.car" },
		{ "Rocket Boost##xp", "exploits.rocket.boost" },
		{ "Parachute##xp", "exploits.parachute" },
		{ "Ramp Car##xp", "exploits.ramp.car" },
		{ "Vehicle Flag##xp", "exploits.vehicle.flag" },
		{ "Fix Vehicle Bind##xp", "exploits.fix.vehicle.bind" },
		{ "Seat Belt##xp", "exploits.seat.belt" },
		{ "Tyres Don't Burst##xp", "exploits.tyres.don.t.burst" },
		{ "Don't Fall Off##xp", "exploits.don.t.fall.off" },
		{ "Super Handling##xp", "exploits.super.handling" },
		{ "Horn Boost##xp", "exploits.horn.boost" },
		{ "Horn Boost Speed##xp", "exploits.horn.boost.speed" },
	};

	std::string to_lower(std::string s)
	{
		std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return s;
	}

	std::string sanitize_slug(const std::string& raw, char separator, size_t max_len, bool dot_ok)
	{
		std::string out;
		out.reserve(raw.size());
		for (unsigned char c : to_lower(raw))
		{
			const bool alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
			const bool allowed_sep = (c == separator) || (dot_ok && c == '.') || (c == '_') || (c == '-');
			if (alnum) out.push_back((char)c);
			else if (allowed_sep && !out.empty() && out.back() != separator && out.back() != '.')
				out.push_back(separator);
		}
		while (!out.empty() && (out.back() == separator || out.back() == '.')) out.pop_back();
		while (!out.empty() && (out.front() == separator || out.front() == '.')) out.erase(out.begin());
		if (out.empty()) out = "option";
		if (out.size() > max_len) out.resize(max_len);
		return out;
	}

	std::string migrate_slug(const std::string& slug, double* scale)
	{
		for (const auto& m : kCloudMigrations)
		{
			if (slug == m.from)
			{
				if (scale) *scale = m.scale;
				return m.to;
			}
		}
		if (scale) *scale = 1.0;
		return slug;
	}

	void append_number(std::string* out, double value)
	{
		if (std::isfinite(value) && value == (double)(long long)value &&
			value >= -9007199254740992.0 && value <= 9007199254740992.0)
		{
			char buf[32];
			snprintf(buf, sizeof(buf), "%lld", (long long)value);
			out->append(buf);
			return;
		}
		char buf[40];
		snprintf(buf, sizeof(buf), "%.9g", std::isfinite(value) ? value : 0.0);
		out->append(buf);
	}

	void append_json_value(const Value& v, std::string* out)
	{
		switch (v.type)
		{
		case ytxw::json::Type::Null: out->append("null"); break;
		case ytxw::json::Type::Bool: out->append(v.b ? "true" : "false"); break;
		case ytxw::json::Type::Number: append_number(out, v.num); break;
		case ytxw::json::Type::String: ytxw::json::AppendString(v.str, out); break;
		case ytxw::json::Type::Array:
		{
			out->push_back('[');
			for (size_t i = 0; i < v.arr.size(); ++i)
			{
				if (i) out->push_back(',');
				append_json_value(v.arr[i], out);
			}
			out->push_back(']');
			break;
		}
		case ytxw::json::Type::Object:
		{
			out->push_back('{');
			for (size_t i = 0; i < v.obj.size(); ++i)
			{
				if (i) out->push_back(',');
				ytxw::json::AppendString(v.obj[i].first, out);
				out->push_back(':');
				append_json_value(v.obj[i].second, out);
			}
			out->push_back('}');
			break;
		}
		}
	}

	void append_kv(std::vector<std::string>* entries, const std::string& key, const std::string& value)
	{
		std::string row;
		ytxw::json::AppendString(key, &row);
		row.push_back(':');
		row += value;
		entries->push_back(std::move(row));
	}

	std::string join_entries(const std::vector<std::string>& entries)
	{
		std::string out;
		for (size_t i = 0; i < entries.size(); ++i)
		{
			if (i) out.push_back(',');
			out += entries[i];
		}
		return out;
	}

	std::string number_json(double v)
	{
		std::string s;
		append_number(&s, v);
		return s;
	}

	void clamp_int(int lo, int hi, int* v)
	{
		if (*v < lo) *v = lo;
		if (*v > hi) *v = hi;
	}

	void clamp_float(float lo, float hi, float* v)
	{
		if (*v < lo) *v = lo;
		if (*v > hi) *v = hi;
	}

	bool read_number(const Value& v, double* out)
	{
		if (v.type != ytxw::json::Type::Number || !std::isfinite(v.num)) return false;
		*out = v.num;
		return true;
	}

	bool read_int(const Value& v, int* out, int lo, int hi)
	{
		double n = 0;
		if (!read_number(v, &n)) return false;
		if (n <= (double)lo) { *out = lo; return true; }
		if (n >= (double)hi) { *out = hi; return true; }
		*out = (int)std::llround(n);
		return true;
	}

	bool read_float(const Value& v, float* out, float lo, float hi)
	{
		double n = 0;
		if (!read_number(v, &n)) return false;
		if (n <= (double)lo) { *out = lo; return true; }
		if (n >= (double)hi) { *out = hi; return true; }
		*out = (float)n;
		return std::isfinite(*out);
	}
}

std::string cloud_flag_for_item(const std::string& item)
{
	return sanitize_slug(item, '_', 32, false);
}

std::string cloud_slug_for_label(const std::string& label)
{
	static const std::unordered_map<std::string, std::string> table = []()
	{
		std::unordered_map<std::string, std::string> m;
		m.reserve(sizeof(kSlugTable) / sizeof(kSlugTable[0]));
		for (const auto& e : kSlugTable) m.emplace(e.label, e.slug);
		return m;
	}();

	auto it = table.find(label);
	if (it != table.end()) return it->second;

	uint64_t h = 1469598103934665603ull;
	for (unsigned char c : label)
	{
		h ^= c;
		h *= 1099511628211ull;
	}
	char buf[32];
	snprintf(buf, sizeof(buf), "custom.%016llx", (unsigned long long)h);
	return buf;
}

std::string c_config::serialize_cloud(const std::string& product, uint64_t min_runtime, bool include_binds) const
{
	std::vector<std::string> settings;
	std::vector<std::string> binds;
	settings.reserve(order.size());

	for (const auto& [label, type] : order)
	{
		auto it = options.find(label);
		if (it == options.end()) continue;
		auto slug_it = slug_by_label.find(label);
		const std::string slug = slug_it != slug_by_label.end() ? slug_it->second : cloud_slug_for_label(label);

		std::visit([&](const auto& w)
		{
			using T = std::decay_t<decltype(w)>;
			if constexpr (std::is_same_v<T, checkbox_t>)
			{
				append_kv(&settings, slug, w.callback ? "true" : "false");
				if constexpr (std::is_same_v<T, checkbox_t>)
				{
					if (include_binds && w.keybind && w.key_data.key > 0)
					{
						std::string bind = "{\"key\":" + std::to_string(w.key_data.key) +
							",\"mode\":\"" + (w.key_data.mode == 0 ? "toggle" : "hold") + "\"}";
						append_kv(&binds, slug, bind);
					}
				}
			}
			else if constexpr (std::is_same_v<T, slider_int_t>)
			{
				append_kv(&settings, slug, std::to_string(w.callback));
			}
			else if constexpr (std::is_same_v<T, slider_float_t>)
			{
				append_kv(&settings, slug, number_json(w.callback));
			}
			else if constexpr (std::is_same_v<T, range_int_t>)
			{
				append_kv(&settings, slug + ".min", std::to_string(w.callback));
				append_kv(&settings, slug + ".max", std::to_string(w.callback_two));
			}
			else if constexpr (std::is_same_v<T, range_float_t>)
			{
				append_kv(&settings, slug + ".min", number_json(w.callback));
				append_kv(&settings, slug + ".max", number_json(w.callback_two));
			}
			else if constexpr (std::is_same_v<T, dropdown_t>)
			{
				append_kv(&settings, slug, std::to_string(w.callback));
			}
			else if constexpr (std::is_same_v<T, multi_dropdown_t>)
			{
				std::string arr = "[";
				bool first = true;
				for (size_t i = 0; i < w.callback.size(); ++i)
				{
					if (!w.callback[i]) continue;
					const std::string flag = i < w.flags.size() ? w.flags[i] : cloud_flag_for_item(std::to_string(i));
					if (!first) arr.push_back(',');
					ytxw::json::AppendString(flag, &arr);
					first = false;
				}
				auto preserved = preserved_flags.find(slug);
				if (preserved != preserved_flags.end())
				{
					for (const auto& flag : preserved->second)
					{
						if (!first) arr.push_back(',');
						ytxw::json::AppendString(flag, &arr);
						first = false;
					}
				}
				arr.push_back(']');
				append_kv(&settings, slug, arr);
			}
			else if constexpr (std::is_same_v<T, color_edit_t>)
			{
				std::string arr = "[";
				for (int i = 0; i < 4; ++i)
				{
					float c = w.color[(size_t)i];
					if (c < 0.f) c = 0.f;
					if (c > 1.f) c = 1.f;
					if (i) arr.push_back(',');
					arr += number_json(c);
				}
				arr.push_back(']');
				append_kv(&settings, slug, arr);
			}
		}, it->second);
	}

	for (const auto& [slug, raw] : unknown_settings)
		append_kv(&settings, slug, raw);

	std::vector<std::string> friends;
	{
		std::lock_guard<std::mutex> lk(friends_data::mu);
		for (const auto& e : friends_data::entries)
		{
			std::string row = "{\"name\":";
			ytxw::json::AppendString(e.name, &row);
			row += ",\"net_id\":" + std::to_string(e.netid) + "}";
			friends.push_back(std::move(row));
		}
	}
	std::vector<std::string> enemies;
	{
		std::lock_guard<std::mutex> lk(enemies_data::mu);
		for (const auto& e : enemies_data::entries)
		{
			std::string row = "{\"name\":";
			ytxw::json::AppendString(e.name, &row);
			row += ",\"net_id\":" + std::to_string(e.netid) + "}";
			enemies.push_back(std::move(row));
		}
	}
	std::vector<std::string> locations;
	for (const auto& l : sections::locations::def::saved)
	{
		std::string row = "{\"name\":";
		ytxw::json::AppendString(l.name, &row);
		row += ",\"x\":" + number_json(l.x) + ",\"y\":" + number_json(l.y) +
			",\"z\":" + number_json(l.z) + ",\"favorite\":" + (l.favorite ? "true" : "false") + "}";
		locations.push_back(std::move(row));
	}

	std::string product_json;
	ytxw::json::AppendString(product, &product_json);

	std::string out;
	out.reserve(2048);
	out += "{\"schema\":2,\"product\":" + product_json;
	out += ",\"min_runtime\":" + std::to_string((unsigned long long)min_runtime);
	out += ",\"settings\":{" + join_entries(settings) + "}";
	out += ",\"binds\":{" + join_entries(binds) + "}";
	out += ",\"friends\":[" + join_entries(friends) + "]";
	out += ",\"enemies\":[" + join_entries(enemies) + "]";
	out += ",\"locations\":[" + join_entries(locations) + "]}";
	return out;
}

bool c_config::deserialize_cloud(const std::string& json, bool keep_current_binds, std::string* error)
{
	Value root;
	if (!ytxw::json::Parse(json.data(), json.size(), &root) || !root.is_object())
	{
		if (error) *error = "invalid json";
		return false;
	}
	const Value* schema = root.get("schema");
	const Value* settings = root.get("settings");
	double schema_version = 0;
	if (!schema || !read_number(*schema, &schema_version) ||
		schema_version != 2.0 || !settings || !settings->is_object())
	{
		if (error) *error = "unsupported schema";
		return false;
	}

	if (const Value* mr = root.get("min_runtime"); mr && mr->is_number())
	{
		double required = 0;
		if (!read_number(*mr, &required) || required < 0)
		{
			if (error) *error = "invalid min_runtime";
			return false;
		}
		const uint64_t version = runtime_session::get().version_code;
		if (version > 0 && required > (double)version)
		{
			if (error) *error = "config requires newer client update";
			return false;
		}
	}

	unknown_settings.clear();
	preserved_flags.clear();

	for (const auto& [raw_slug, value] : settings->obj)
	{
		double scale = 1.0;
		const std::string slug = migrate_slug(raw_slug, &scale);

		auto label_it = label_by_slug.find(slug);
		if (label_it == label_by_slug.end())
		{
			// Range siblings are consumed by the second pass; never retain them
			// as unknown keys or they would be emitted twice.
			bool range_sibling = false;
			if (slug.size() > 4 &&
				(slug.compare(slug.size() - 4, 4, ".min") == 0 ||
				 slug.compare(slug.size() - 4, 4, ".max") == 0))
			{
				const std::string base = slug.substr(0, slug.size() - 4);
				auto base_it = label_by_slug.find(base);
				if (base_it != label_by_slug.end())
				{
					auto opt = options.find(base_it->second);
					if (opt != options.end() &&
						(std::holds_alternative<range_int_t>(opt->second) ||
						 std::holds_alternative<range_float_t>(opt->second)))
						range_sibling = true;
				}
			}
			if (!range_sibling)
			{
				std::string raw;
				append_json_value(value, &raw);
				unknown_settings.emplace_back(slug, std::move(raw));
			}
			continue;
		}

		auto opt_it = options.find(label_it->second);
		if (opt_it == options.end()) continue;

		std::visit([&](auto& w)
		{
			using T = std::decay_t<decltype(w)>;
			if constexpr (std::is_same_v<T, checkbox_t>)
			{
				if (value.type == ytxw::json::Type::Bool) w.callback = value.b;
				else if (value.type == ytxw::json::Type::Number)
					w.callback = std::isfinite(value.num) && value.num != 0.0;
			}
			else if constexpr (std::is_same_v<T, slider_int_t>)
			{
				double v = 0;
				if (read_number(value, &v) && std::isfinite(v * scale))
				{
					double scaled = v * scale;
					if (scaled <= (double)w.min) w.callback = w.min;
					else if (scaled >= (double)w.max) w.callback = w.max;
					else w.callback = (int)std::llround(scaled);
					clamp_int(w.min, w.max, &w.callback);
				}
			}
			else if constexpr (std::is_same_v<T, slider_float_t>)
			{
				double v = 0;
				if (read_number(value, &v) && std::isfinite(v * scale))
				{
					double scaled = v * scale;
					float f = (scaled <= (double)w.min) ? w.min
					        : (scaled >= (double)w.max) ? w.max
					        : (float)scaled;
					if (std::isfinite(f))
					{
						w.callback = f;
						clamp_float(w.min, w.max, &w.callback);
					}
				}
			}
			else if constexpr (std::is_same_v<T, range_int_t>)
			{
				// A range arrives as two sibling keys: <slug>.min/.max.
			}
			else if constexpr (std::is_same_v<T, range_float_t>)
			{
			}
			else if constexpr (std::is_same_v<T, dropdown_t>)
			{
				double v = 0;
				if (read_number(value, &v))
				{
					if (v <= 0) w.callback = 0;
					else if (v >= (double)INT_MAX) w.callback = INT_MAX;
					else w.callback = (int)v;
					if (!w.items.empty() && w.callback >= (int)w.items.size())
						w.callback = (int)w.items.size() - 1;
				}
			}
			else if constexpr (std::is_same_v<T, multi_dropdown_t>)
			{
				if (value.type != ytxw::json::Type::Array) return;
				for (size_t b = 0; b < w.callback.size(); ++b) w.callback[b] = false;
				for (const auto& flag : value.arr)
				{
					if (flag.type != ytxw::json::Type::String) continue;
					auto it = std::find(w.flags.begin(), w.flags.end(), flag.str);
					if (it != w.flags.end())
					{
						size_t idx = (size_t)(it - w.flags.begin());
						if (idx < w.callback.size()) w.callback[idx] = true;
					}
					else
					{
						preserved_flags[slug].push_back(flag.str);
					}
				}
			}
			else if constexpr (std::is_same_v<T, color_edit_t>)
			{
				if (value.type != ytxw::json::Type::Array || value.arr.size() != 4) return;
				float parsed[4] = {};
				for (int i = 0; i < 4; ++i)
				{
					if (!read_float(value.arr[(size_t)i], &parsed[i], 0.f, 1.f))
						return;
				}
				for (int i = 0; i < 4; ++i)
					w.color[(size_t)i] = parsed[i];
			}
		}, opt_it->second);
	}

	// Range siblings are applied after the main loop so migration renames are
	// shared with the scalar path.
	for (const auto& [raw_slug, value] : settings->obj)
	{
		double scale = 1.0;
		std::string slug = migrate_slug(raw_slug, &scale);
		bool is_max = false;
		if (slug.size() > 4 && slug.compare(slug.size() - 4, 4, ".max") == 0)
		{
			is_max = true;
			slug.resize(slug.size() - 4);
		}
		else if (slug.size() > 4 && slug.compare(slug.size() - 4, 4, ".min") == 0)
		{
			slug.resize(slug.size() - 4);
		}
		else
		{
			continue;
		}
		auto label_it = label_by_slug.find(slug);
		if (label_it == label_by_slug.end()) continue;
		auto opt_it = options.find(label_it->second);
		if (opt_it == options.end()) continue;
		double v = 0;
		if (!read_number(value, &v)) continue;
		v *= scale;
		if (!std::isfinite(v)) continue;
		std::visit([&](auto& w)
		{
			using T = std::decay_t<decltype(w)>;
			if constexpr (std::is_same_v<T, range_int_t>)
			{
				int iv = (v <= (double)w.min) ? w.min
				       : (v >= (double)w.max) ? w.max
				       : (int)std::llround(v);
				clamp_int(w.min, w.max, &iv);
				(is_max ? w.callback_two : w.callback) = iv;
			}
			else if constexpr (std::is_same_v<T, range_float_t>)
			{
				float fv = (v <= (double)w.min) ? w.min
				         : (v >= (double)w.max) ? w.max
				         : (float)v;
				if (!std::isfinite(fv)) return;
				clamp_float(w.min, w.max, &fv);
				(is_max ? w.callback_two : w.callback) = fv;
			}
		}, opt_it->second);
	}

	if (!keep_current_binds)
	{
		if (const Value* binds = root.get("binds"); binds && binds->is_object())
		{
			for (const auto& [slug, bind] : binds->obj)
			{
				auto label_it = label_by_slug.find(slug);
				if (label_it == label_by_slug.end() || !bind.is_object()) continue;
				auto opt_it = options.find(label_it->second);
				if (opt_it == options.end()) continue;
				if (auto* cb = std::get_if<checkbox_t>(&opt_it->second); cb && cb->keybind)
				{
					if (const Value* key = bind.get("key"); key && key->type == ytxw::json::Type::Number)
					{
						int k = 0;
						if (read_int(*key, &k, 0, 0xFFFF))
						{
							const bool vk = k >= 0 && k <= 0xFF;
							const bool named = k >= ImGuiKey_NamedKey_BEGIN &&
								k < ImGuiKey_NamedKey_END;
							if (vk || named) cb->key_data.key = k;
						}
					}
					if (const std::string* mode = bind.get_string("mode"))
						cb->key_data.mode = (*mode == "hold") ? 1 : 0;
				}
			}
		}
	}

	// Parse every list into temporaries first. A malformed document must fail
	// before the live friends/enemies/location lists are cleared.
	auto parse_people = [](const Value* arr, auto* out) -> bool
	{
		if (!arr) return true;
		if (!arr->is_array()) return false;
		for (const auto& e : arr->arr)
		{
			if (!e.is_object()) continue;
			const std::string* name = e.get_string("name");
			const Value* id = e.get("net_id");
			if (!name || !id) continue;
			int netid = 0;
			if (!read_int(*id, &netid, INT_MIN, INT_MAX)) continue;
			out->insert({ *name, netid });
		}
		return true;
	};

	std::unordered_set<friends_data::entry_t, friends_data::hasher_t> next_friends;
	std::unordered_set<enemies_data::entry_t, enemies_data::hasher_t> next_enemies;
	if (!parse_people(root.get("friends"), &next_friends) ||
		!parse_people(root.get("enemies"), &next_enemies))
	{
		if (error) *error = "invalid people list";
		return false;
	}

	std::vector<sections::locations::saved_t> next_locations;
	if (const Value* locs = root.get("locations"))
	{
		if (!locs->is_array())
		{
			if (error) *error = "invalid locations list";
			return false;
		}
		for (const auto& e : locs->arr)
		{
			if (!e.is_object()) continue;
			const std::string* name = e.get_string("name");
			const Value* x = e.get("x");
			const Value* y = e.get("y");
			const Value* z = e.get("z");
			if (!name || !x || !y || !z) continue;

			double dx = 0, dy = 0, dz = 0;
			if (!read_number(*x, &dx) || !read_number(*y, &dy) || !read_number(*z, &dz))
				continue;
			if (std::fabs(dx) > 1.0e9 || std::fabs(dy) > 1.0e9 || std::fabs(dz) > 1.0e9)
				continue;

			const Value* fav = e.get("favorite");
			next_locations.push_back({ *name, (float)dx, (float)dy, (float)dz,
				fav && fav->type == ytxw::json::Type::Bool && fav->b });
		}
	}

	{
		std::lock_guard<std::mutex> lk(friends_data::mu);
		friends_data::entries = std::move(next_friends);
		friends_data::any_friend.store(!friends_data::entries.empty(), std::memory_order_relaxed);
	}
	{
		std::lock_guard<std::mutex> lk(enemies_data::mu);
		enemies_data::entries = std::move(next_enemies);
		enemies_data::any_enemy.store(!enemies_data::entries.empty(), std::memory_order_relaxed);
	}
	sections::locations::def::saved = std::move(next_locations);
	sections::locations::def::saved_loaded = true;

	return true;
}
