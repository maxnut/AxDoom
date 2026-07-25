#include "text_color.hpp"
#include "color_range.hpp"

#include <cstdio>
#include <cstring>
#include <format>
#include <ranges>

#ifdef _WIN32
#define stricmp _stricmp
#else
#define stricmp strcasecmp
#endif

namespace TextColor {

static std::string_view s_tcLump = R"(// default = 0
// brick = 1
// tan = 2
// gray = 3
// green = 4
// brown = 5
// gold = 6
// red = 7
// blue = 8
// orange = 9
// yellow = 10
// light blue = 11
// black = 12
// purple = 13
// white = 14

exhud_time_label 3
exhud_level_time 4
exhud_total_time 6
exhud_demo_length 5
exhud_armor_zero 3
exhud_armor_one 4
exhud_armor_two 11
exhud_command_entry 3
exhud_command_queue 6
exhud_coords_base 4
exhud_coords_mf50 3
exhud_coords_sr40 4
exhud_coords_sr50 11
exhud_coords_fast 7
exhud_fps_bad 7
exhud_fps_fine 3
exhud_health_bad 7
exhud_health_warning 6
exhud_health_ok 4
exhud_health_super 11
exhud_line_close 4
exhud_line_far 3
exhud_line_special 4
exhud_line_normal 3
exhud_mobj_alive 4
exhud_mobj_dead 3
exhud_player_damage 4
exhud_player_neutral 3
exhud_ammo_label 3
exhud_ammo_mana1 11
exhud_ammo_mana2 4
exhud_ammo_value 3
exhud_ammo_bad 7
exhud_ammo_warning 6
exhud_ammo_ok 4
exhud_ammo_full 11
exhud_render_label 3
exhud_render_good 6
exhud_render_bad 7
exhud_sector_active 7
exhud_sector_special 4
exhud_sector_normal 3
exhud_speed_label 3
exhud_speed_slow 6
exhud_speed_normal 4
exhud_speed_fast 11
exhud_totals_label 7
exhud_totals_value 6
exhud_totals_max 11
exhud_weapon_label 3
exhud_weapon_owned 4
exhud_weapon_berserk 11
exhud_attempts 3
exhud_event_split 3
exhud_line_activation 3
exhud_local_time 3
exhud_free_text 3
hud_message 0
hud_secret_message 6
map_coords 4
map_time_level 3
map_time_total 3
map_title 6
map_totals_label 7
map_totals_value 3
map_totals_max 11
inter_split_normal 3
inter_split_good 4
inter_split_best 6
menu_title 6
menu_tab 2
menu_tab_highlight 6
menu_label 7
menu_label_highlight 1
menu_label_edit 3
menu_value 4
menu_value_highlight 1
menu_value_edit 3
menu_info_highlight 1
menu_info_edit 3
menu_warning 7
stbar_health_bad 7
stbar_health_warning 6
stbar_health_ok 4
stbar_health_super 8
stbar_armor_zero 3
stbar_armor_one 4
stbar_armor_two 8
stbar_ammo_bad 7
stbar_ammo_warning 6
stbar_ammo_ok 4
stbar_ammo_full 8)";

struct TextColor {
    const char* m_key;
    int m_colorRange;
    char m_colorStr[3];
};

static TextColor s_textColors[93] = {TextColor{"exhud_time_label", CR_GRAY},
                                     {"exhud_level_time", CR_GREEN},
                                     {"exhud_total_time", CR_GOLD},
                                     {"exhud_demo_length", CR_BROWN},
                                     {"exhud_armor_zero", CR_GRAY},
                                     {"exhud_armor_one", CR_GREEN},
                                     {"exhud_armor_two", CR_LIGHTBLUE},
                                     {"exhud_command_entry", CR_GRAY},
                                     {"exhud_command_queue", CR_GOLD},
                                     {"exhud_coords_base", CR_GREEN},
                                     {"exhud_coords_mf50", CR_GRAY},
                                     {"exhud_coords_sr40", CR_GREEN},
                                     {"exhud_coords_sr50", CR_LIGHTBLUE},
                                     {"exhud_coords_fast", CR_RED},
                                     {"exhud_fps_bad", CR_RED},
                                     {"exhud_fps_fine", CR_GRAY},
                                     {"exhud_health_bad", CR_RED},
                                     {"exhud_health_warning", CR_GOLD},
                                     {"exhud_health_ok", CR_GREEN},
                                     {"exhud_health_super", CR_LIGHTBLUE},
                                     {"exhud_line_close", CR_GREEN},
                                     {"exhud_line_far", CR_GRAY},
                                     {"exhud_line_special", CR_GREEN},
                                     {"exhud_line_normal", CR_GRAY},
                                     {"exhud_mobj_alive", CR_GREEN},
                                     {"exhud_mobj_dead", CR_GRAY},
                                     {"exhud_player_damage", CR_GREEN},
                                     {"exhud_player_neutral", CR_GRAY},
                                     {"exhud_ammo_label", CR_GRAY},
                                     {"exhud_ammo_mana1", CR_LIGHTBLUE},
                                     {"exhud_ammo_mana2", CR_GREEN},
                                     {"exhud_ammo_value", CR_GRAY},
                                     {"exhud_ammo_bad", CR_RED},
                                     {"exhud_ammo_warning", CR_GOLD},
                                     {"exhud_ammo_ok", CR_GREEN},
                                     {"exhud_ammo_full", CR_LIGHTBLUE},
                                     {"exhud_render_label", CR_GRAY},
                                     {"exhud_render_good", CR_GOLD},
                                     {"exhud_render_bad", CR_RED},
                                     {"exhud_sector_active", CR_RED},
                                     {"exhud_sector_special", CR_GREEN},
                                     {"exhud_sector_normal", CR_GRAY},
                                     {"exhud_speed_label", CR_GRAY},
                                     {"exhud_speed_slow", CR_GOLD},
                                     {"exhud_speed_normal", CR_GREEN},
                                     {"exhud_speed_fast", CR_LIGHTBLUE},
                                     {"exhud_totals_label", CR_RED},
                                     {"exhud_totals_value", CR_GOLD},
                                     {"exhud_totals_max", CR_LIGHTBLUE},
                                     {"exhud_weapon_label", CR_GRAY},
                                     {"exhud_weapon_owned", CR_GREEN},
                                     {"exhud_weapon_berserk", CR_LIGHTBLUE},
                                     {"exhud_attempts", CR_GRAY},
                                     {"exhud_event_split", CR_GRAY},
                                     {"exhud_line_activation", CR_GRAY},
                                     {"exhud_local_time", CR_GRAY},
                                     {"exhud_free_text", CR_GRAY},
                                     {"hud_message", CR_DEFAULT},
                                     {"hud_secret_message", CR_GOLD},
                                     {"map_coords", CR_GREEN},
                                     {"map_time_level", CR_GRAY},
                                     {"map_time_total", CR_GRAY},
                                     {"map_title", CR_GOLD},
                                     {"map_totals_label", CR_RED},
                                     {"map_totals_value", CR_GRAY},
                                     {"map_totals_max", CR_LIGHTBLUE},
                                     {"inter_split_normal", CR_GRAY},
                                     {"inter_split_good", CR_GREEN},
                                     {"inter_split_best", CR_GOLD},
                                     {"menu_title", CR_GOLD},
                                     {"menu_tab", CR_TAN},
                                     {"menu_tab_highlight", CR_GOLD},
                                     {"menu_label", CR_RED},
                                     {"menu_label_highlight", CR_BRICK},
                                     {"menu_label_edit", CR_GRAY},
                                     {"menu_value", CR_GREEN},
                                     {"menu_value_highlight", CR_BRICK},
                                     {"menu_value_edit", CR_GRAY},
                                     {"menu_info_highlight", CR_BRICK},
                                     {"menu_info_edit", CR_GRAY},
                                     {"menu_warning", CR_RED},
                                     {"menu_scrollbar", CR_TAN},
                                     {"stbar_health_bad", CR_RED},
                                     {"stbar_health_warning", CR_GOLD},
                                     {"stbar_health_ok", CR_GREEN},
                                     {"stbar_health_super", CR_BLUE},
                                     {"stbar_armor_zero", CR_GRAY},
                                     {"stbar_armor_one", CR_GREEN},
                                     {"stbar_armor_two", CR_BLUE},
                                     {"stbar_ammo_bad", CR_RED},
                                     {"stbar_ammo_warning", CR_GOLD},
                                     {"stbar_ammo_ok", CR_GREEN},
                                     {"stbar_ammo_full", CR_BLUE}};

const char* textColor(TextColorIndex i) {
    return s_textColors[i].m_colorStr;
}

int textCR(TextColorIndex i) {
    return s_textColors[i].m_colorRange;
}

void loadTextColor() {
    char* lump;
    char** lines;
    int line_i;
    int color_range;
    char key[33] = {0};

    for (auto&& part : s_tcLump | std::views::split(std::string_view("\n\r"))) {
        std::string_view sv(part.begin(), part.end());

        if (!sv[0] || sv[0] == '/') continue;

        std::string line(sv);

        if (std::sscanf(line.c_str(), "%32s %d", key, &color_range) != 2) {
            throw std::runtime_error(std::format("DSDATC lump has unknown format! ({})", sv));
        }

        for (auto& p : s_textColors) {
            if (!stricmp(key, p.m_key)) {
                p.m_colorRange = color_range;
                break;
            }
        }
    }

    for (auto& p : s_textColors) {
        p.m_colorStr[0] = '\x1b';
        p.m_colorStr[1] = 0x30 + p.m_colorRange;
    }
}

static const char* s_colorNameToIndex[CR_HUD_LIMIT] = {
    "",
    "brick",
    "tan",
    "gray",
    "green",
    "brown",
    "gold",
    "red",
    "blue",
    "orange",
    "yellow",
    "light blue",
    "black",
    "purple",
    "white",
};

int colorNameToIndex(const char* name) {
    if (!name) return CR_DEFAULT;

    for (int i = CR_DEFAULT + 1; i < CR_HUD_LIMIT; ++i)
        if (!stricmp(s_colorNameToIndex[i], name)) return i;

    return CR_DEFAULT;
}

}