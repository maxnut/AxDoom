//
// Copyright(C) 2023 by Ryan Krafnick
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//	DSDA MAPINFO Doom Parser
//

#pragma once

#include "../scanner.hpp"

#include <inttypes.h>
#include <memory>
#include <vector>

namespace doom {

enum DmiEnd {
    dmi_end_null,
    dmi_end_game_scroll,
    dmi_end_game_cast,
};

struct DoomMapInfoMapNext {
    char* map;
    char* end_pic;
    char* end_pic_b;
    char* music;
    bool loop_music;
    DmiEnd end;
};

struct DoomMapInfoSky {
    char* lump;
    // float scrollspeed;
};

struct DoomMapInfoSpecialAction {
    int monster_type;
    int action_special;
    int special_args[5];
};

constexpr int DMI_INTERMISSION = 0x00000001ul;
constexpr int DMI_ALLOW_MONSTER_TELEFRAGS = 0x00000002ul;
constexpr int DMI_ACTIVATE_OWN_DEATH_SPECIALS = 0x00000004ul;
constexpr int DMI_LAX_MONSTER_ACTIVATION = 0x00000008ul;
constexpr int DMI_MISSILES_ACTIVATE_IMPACT_LINES = 0x00000010ul;
constexpr int DMI_FILTER_STARTS = 0x00000020ul;
constexpr int DMI_ALLOW_RESPAWN = 0x00000040ul;
constexpr int DMI_ALLOW_JUMP = 0x00000080ul;
constexpr int DMI_ALLOW_FREE_LOOK = 0x00000100ul;
constexpr int DMI_CHECK_SWITCH_RANGE = 0x00000200ul;
constexpr int DMI_RESET_HEALTH = 0x00000400ul;
constexpr int DMI_RESET_INVENTORY = 0x00000800ul;
constexpr int DMI_USE_PLAYER_START_Z = 0x00001000ul;
constexpr int DMI_VERTICAL_EXPLOSION_THRUST = 0x00002000ul;
constexpr int DMI_EXPLODE_IN_3D = 0x00004000ul;
constexpr int DMI_SHOW_AUTHOR = 0x00008000ul;
constexpr int DMI_PASSOVER = 0x00010000ul;
constexpr int DMI_EVEN_LIGHTING = 0x00020000ul;
constexpr int DMI_SMOOTH_LIGHTING = 0x00040000ul;

using DoomMapInfoMapFlags = uint32_t;

struct DoomMapInfoMap {
    char* lump_name;
    char* nice_name;
    char* author;
    int level_num;
    int cluster;
    DoomMapInfoMapNext next;
    DoomMapInfoMapNext secret_next;
    DoomMapInfoSky sky1;
    char* title_patch;
    char* exit_pic;
    char* enter_pic;
    char* border_texture;
    char* music;
    char* inter_music;
    int par;
    char* gravity;
    char* air_control;
    char* colormap;
    size_t num_special_actions;
    DoomMapInfoSpecialAction* special_actions;
    DoomMapInfoMapFlags flags;
};

constexpr int DSI_SPAWN_MULTI = 0x0001;
constexpr int DSI_FAST_MONSTERS = 0x0002;
constexpr int DSI_INSTANT_REACTION = 0x0004;
constexpr int DSI_NO_PAIN = 0x0010;
constexpr int DSI_DEFAULT_SKILL = 0x0020;
constexpr int DSI_PLAYER_RESPAWN = 0x0080;
constexpr int DSI_EASY_BOSS_BRAIN = 0x0100;
constexpr int DSI_MUST_CONFIRM = 0x0200;
constexpr int DSI_AUTO_USE_HEALTH = 0x0400; // not applicable to doom

using DoomMapInfoSkillFlags = uint16_t;

struct DoomMapInfoSkill {
    char* unique_id;
    char* ammo_factor;
    char* damage_factor;
    char* armor_factor;
    char* health_factor;
    char* monster_health_factor;
    char* friend_health_factor;
    int respawn_time;
    int spawn_filter;
    char key;
    char* must_confirm;
    char* name;
    char* pic_name;
    char* text_color;
    DoomMapInfoSkillFlags flags;
};

struct DoomMapInfoCluster {
    int id;
    char* enter_text;
    char* exit_text;
    char* music;
    char* flat;
    char* pic;
};

struct DoomMapInfoEpisode {
    char* map_lump;
    char* name;
    char* pic_name;
    char key;
};

struct DoomMapInfo {
    std::vector<DoomMapInfoMap> m_maps;
    std::vector<DoomMapInfoSkill> m_skills;
    std::vector<DoomMapInfoCluster> m_clusters;
    std::vector<DoomMapInfoEpisode> m_episodes;
    bool loaded = false;
    bool skills_cleared = false;
    bool episodes_cleared = false;
};

using DoomMapinfoErrorFunc = void (*)(const char* fmt, ...); // this must not return!

class Game;

class MapInfoParser {
public:
    MapInfoParser(Game* game)
        : m_game(game) {}

    DoomMapInfo parseDoomMapInfo(const unsigned char* buffer, size_t length, DoomMapinfoErrorFunc err);

private:
    void parseDoomMapInfoMapSpecialAction(std::vector<DoomMapInfoSpecialAction>& special_actions);
    void parseDoomMapInfoMapBlock(DoomMapInfoMap& map, std::vector<DoomMapInfoSpecialAction>& special_actions);
    void parseDoomMapInfoMap(std::vector<DoomMapInfoMap>& maps);
    void initDefaultMap();
    void floatString(char*& str);
    void parseDoomMapInfoMapNext(DoomMapInfoMapNext& next);
    void parseDoomMapInfoMapSky(DoomMapInfoSky& sky);
    void parseDoomMapInfoTitlePatch(DoomMapInfoMap& map);
    void parseDoomMapInfoMusic(DoomMapInfoMap& map);
    void parseDoomMapInfoIntermissionPic(char*& pic);
    void parseDoomMapInfoDefaultMap();
    void parseDoomMapInfoAddDefaultMap();
    void parseDoomMapInfoSkill(std::vector<DoomMapInfoSkill>& skills);
    void parseDoomMapInfoCluster(std::vector<DoomMapInfoCluster>& clusters);
    void parseDoomMapInfoEpisode(std::vector<DoomMapInfoEpisode>& episodes);
    void parseDoomMapInfoIdentifier(DoomMapInfo& mapinfo);
    void skipValue();
    void parseDoomMapInfoMultiString(char*& str);

    int actorNameToType(const char* name);
    int actionNameToNumber(const char* name);

private:
    std::unique_ptr<Scanner> m_scanner = nullptr;
    Game* m_game = nullptr;

    static DoomMapInfoMap s_defaultMap;
};

}