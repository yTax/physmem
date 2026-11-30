#pragma once
#include <string>
#include <vector>
#include "imgui.h"
#include "../headers/flags.h"
#include <map>

enum class section_id
{
	legit    = 1,
	esp      = 2,
	lists    = 3,
	exploits = 4,
	location = 5,
	configs  = 6,
	config   = 7,
};

struct sub_section
{
	std::string name;
	int index;
	bool is_group;
	std::vector<sub_section> items;
	bool is_external;
};

struct section
{
	std::string icon;
	std::string name;
	bool separator;
	std::vector<sub_section> subsections;
};

class c_variables
{
public:
	struct
	{
		std::string name{ "oblivion" };
		window_flags flags{ window_flags_no_saved_settings | window_flags_no_decoration | window_flags_no_scroll_with_mouse | window_flags_no_scrollbar | window_flags_no_background | window_flags_no_nav };
		ImVec2 size{ 860, 492 };
		ImVec2 padding{ 0, 0 };
		ImVec2 spacing{ 0, 0 };
		float rounding{ 8 };
		float shadow{ 0 };
		float border{ 0 };
		float scrollbar{ 10 };
		float scrollbar_content{ 0 };
		ImVec2 scrollbar_border{ 12, 12 };
		float scrollbar_offset{ 20 };
	} window;

	struct
	{
		float bar_width{ 60 };
		float sidebar_width{ 200 };

		std::pair<section_id, std::vector<section>> sections_data
		{
			section_id::legit,
			{
				{
					"", "", true, {}
				},
				{
					"Q", "Legit", true,
					{
						{"Assistance", 0, true, {
							{"Aimbot",     0, false, {}},
							{"Silent Aim", 1, false, {}},
							{"Triggerbot", 2, false, {}},
						}},
					}
				},
				{
					"C", "ESP", false,
					{
						{"Visuals", 0, true, {
							{"Peds",     0, false, {}},
							{"Vehicles", 1, false, {}},
						}},
						{"Screen", 0, true, {
							{"Crosshair", 2, false, {}},
							{"Radar",     3, false, {}},
							{"Tracers",   4, false, {}},
							{"Arrows",    5, false, {}},
						}},
					}
				},
				{
					"G", "Lists", true,
					{
						{"Lists", 0, true, {
							{"Players",       0, false, {}},
							{"Vehicles",      1, false, {}},
							{"Friend Helper", 2, false, {}},
						}},
					}
				},
				{
					"\xEE\xA0\x8E", "Exploits", true,
					{
						{"Miscellaneous", 0, true, {
							{"Player",  0, false, {}},
							{"Vehicle", 1, false, {}},
							{"Weapon",  2, false, {}},
							{"Health",  3, false, {}},
							{"World",   4, false, {}},
						}},
					}
				},
				{
					"\xEE\x95\x9F", "Location", true,
					{
						{"Teleport", 0, true, {
							{"Locations", 0, false, {}},
							{"Saved",     1, false, {}},
						}},
					}
				},
				{

					"N", "Configs", false,
					{
						{"Configs", 0, true, {
							{"Profiles", 0, false, {}},
						}},
					}
				},
				{
					"F", "Config", false,
					{
						{"Config", 0, true, {
							{"General",      0, false, {}},
						{"ESP Settings", 1, false, {}},
						}},
					}
				},
			}
		};
		section_id active_section{ section_id::legit };
		std::vector<int> count_subsections{ 0, 0, 0, 0, 0, 0, 0, 0 };
		std::vector<int> active_subsections{ 0, 0, 0, 0, 0, 0, 0, 0 };
		float section_alpha{ 1 };
		float sub_section_alpha{ 1 };
		bool  reset_scroll{ false };

		float dpi{ 1 };
		int stored_dpi{ 100 };
		bool dpi_changed{ true };
		bool dpi_fix{ false };
		float anim_speed{ 1 };

		ImRect color_edit_rect;
		ImVec2 sub_pos{};
		ImDrawList* drawlist;

		std::string name{ "Past Owl" };
		std::string date{ "01.01.2025 15:30" };
		ImTextureID texture;

		float section_pos{ 0 };
	} gui;

	gui_style style;

};

inline std::unique_ptr<c_variables> var = std::make_unique<c_variables>();
