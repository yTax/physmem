#pragma once

// Declarative Cloud Configs v2 migration rules. Runs before values are
// applied, so a renamed or rescaled key upgrades in memory without rejecting
// the document. Unknown keys are preserved by the deserializer.
struct cloud_migration_entry
{
	const char* from;
	const char* to;
	double scale;
};

inline constexpr cloud_migration_entry kCloudMigrations[] = {
	{ "esp.visuals.enabled", "visuals.enabled", 1.0 },
	{ "esp.targets", "visuals.targets", 1.0 },
	{ "visuals.box.enable", "visuals.box.enabled", 1.0 },
	{ "visuals.skeleton.enable", "visuals.skeleton.enabled", 1.0 },
	{ "aimbot.fov", "aimbot.fov.x", 1.0 },
	{ "aimbot.fov_x", "aimbot.fov.x", 1.0 },
	{ "aimbot.fov_y", "aimbot.fov.y", 1.0 },
	{ "aimbot.smoothing", "aimbot.smooth.horizontal", 1.0 },
	{ "exploits.godmode", "exploits.god.mode", 1.0 },
};
