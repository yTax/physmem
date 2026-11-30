#pragma once

#include <imgui.h>

namespace fonts_shared
{
	inline ImFont* gender_font        = nullptr;
	inline ImFont* mdl2_icon_font     = nullptr;
	inline ImFont* mdl2_icon_font_lg  = nullptr;
	inline ImFont* game_icons_font    = nullptr;
	inline ImFont* material_icons_font = nullptr;
	inline ImFont* weapon_font_a      = nullptr;
	inline ImFont* weapon_font_b      = nullptr;
	inline ImFont* weapon_font_a_sm   = nullptr;
	inline ImFont* fa_solid_font      = nullptr;
	inline ImFont* fa_solid_font_sm   = nullptr;

	#define MICON_PLACE              "\xEE\x95\x9F"
	#define MICON_PERSON             "\xEE\x9F\xBD"
	#define MICON_PERSON_ADD         "\xEE\x9F\xBE"
	#define MICON_PERSON_REMOVE      "\xEE\xBD\xA6"
	#define MICON_CHECKROOM          "\xEF\x86\x9E"
	#define MICON_SWITCH_ACCOUNT     "\xEE\xA7\xAD"
	#define MICON_PEOPLE             "\xEE\x9F\xBB"
	#define MICON_VISIBILITY         "\xEE\xA3\xB4"

	#define MICON_MOVE_TO_INBOX      "\xEE\x85\xA8"
	#define MICON_BUILD              "\xEE\xA1\xA9"
	#define MICON_DONUT_LARGE        "\xEE\xA4\x97"
	#define MICON_LOCK_OPEN          "\xEE\xA2\x98"
	#define MICON_LOCK               "\xEE\xA2\x97"
	#define MICON_CHECK              "\xEE\x97\x8A"
	#define MICON_STAR               "\xEE\xA0\x88"
	#define MICON_VIDEOCAM           "\xEE\x81\x8B"
	#define MICON_CONTENT_COPY       "\xEE\x85\x8D"
	#define MICON_LINK               "\xEE\x85\x97"
	#define MICON_MUSIC_NOTE         "\xEE\x90\x85"
	#define MICON_NEAR_ME            "\xEE\x95\xA9"
	#define MICON_RESTAURANT         "\xEE\x95\xAC"
}
