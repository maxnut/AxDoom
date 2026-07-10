//-----------------------------------------------------------------------------
//
// Copyright 2017 Christoph Oelckers
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU Lesser General Public License as published by
// the Free Software Foundation, either version 2 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see http://www.gnu.org/licenses/
//
//-----------------------------------------------------------------------------

#include <format>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <assert.h>
#include "umapinfo.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "wad_manager.hpp"

#ifdef _WIN32
#define stricmp _stricmp
#else
#include <strings.h>
#define stricmp strcasecmp
#endif

namespace doom {

static char* M_Strupr(char* str) {
    char* p;
    for (p = str; *p; p++)
        *p = toupper(*p);
    return str;
}

static int G_ValidateMapName(const char* mapname, int* pEpi, int* pMap) {
    // Check if the given map name can be expressed as a gameepisode/gamemap pair and be reconstructed from it.
    char lumpname[9], mapuname[9];
    int epi = -1, map = -1;

    if (strlen(mapname) > 8)
        return 0;
    strncpy(mapuname, mapname, 8);
    mapuname[8] = 0;
    M_Strupr(mapuname);

    if (WadManager::get()->getGameMode() != doom::commercial) {
        if (sscanf(mapuname, "E%dM%d", &epi, &map) != 2)
            return 0;
        snprintf(lumpname, sizeof(lumpname), "E%dM%d", epi, map);
    } else {
        if (sscanf(mapuname, "MAP%d", &map) != 1)
            return 0;
        snprintf(lumpname, sizeof(lumpname), "MAP%02d", map);
        epi = 1;
    }
    if (pEpi)
        *pEpi = epi;
    if (pMap)
        *pMap = map;
    return !strcmp(mapuname, lumpname);
}

// -----------------------------------------------
//
//
// -----------------------------------------------

static void FreeMap(MapEntry* mape) {
    if (mape->mapname)
        std::free(mape->mapname);
    if (mape->levelname)
        std::free(mape->levelname);
    if (mape->label)
        std::free(mape->label);
    if (mape->author)
        std::free(mape->author);
    if (mape->intertext)
        std::free(mape->intertext);
    if (mape->intertextsecret)
        std::free(mape->intertextsecret);
    if (mape->properties)
        std::free(mape->properties);
    if (mape->bossactions)
        std::free(mape->bossactions);
    mape->propertycount = 0;
    mape->mapname = NULL;
    mape->properties = NULL;
}

void ReplaceString(char** pptr, const char* newstring) {
    if (*pptr != NULL)
        std::free(*pptr);
    *pptr = strdup(newstring);
}

// -----------------------------------------------
//
// Parses a set of string and concatenates them
//
// -----------------------------------------------

char* UMapInfoParser::parseMultiString(int error) {
    char* build = NULL;

    if (m_scanner->CheckToken(TK_Identifier)) {
        if (m_scanner->StringMatch("clear")) {
            return strdup("-"); // this was explicitly deleted to override the default.
        } else {
            m_scanner->ErrorF("Either 'clear' or string constant expected");
        }
    }

    do {
        m_scanner->MustGetToken(TK_StringConst);
        if (build == NULL)
            build = strdup(m_scanner->string);
        else {
            size_t newlen = strlen(build) + strlen(m_scanner->string) +
                2; // strlen for both the existing text and the new line, plus room for one \n and one \0
            build = (char*)std::realloc(build, newlen); // Prepare the destination memory for the below strcats
            strcat(build, "\n"); // Replace the existing text's \0 terminator with a \n
            strcat(build, m_scanner->string); // Concatenate the new line onto the existing text
        }
    } while (m_scanner->CheckToken(','));
    return build;
}

// -----------------------------------------------
//
// Parses a lump name. The buffer must be at least 9 characters.
//
// -----------------------------------------------

int UMapInfoParser::parseLumpName(char* buffer) {
    m_scanner->MustGetToken(TK_StringConst);
    if (strlen(m_scanner->string) > 8) {
        m_scanner->ErrorF("String too long. Maximum size is 8 characters.");
        return 0;
    }
    strncpy(buffer, m_scanner->string, 8);
    buffer[8] = 0;
    M_Strupr(buffer);
    return 1;
}

// -----------------------------------------------
//
// Parses a standard property that is already known
// These do not get stored in the property list
// but in dedicated struct member variables.
//
// -----------------------------------------------

int UMapInfoParser::parseStandardProperty(MapEntry& mape) {
    // find the next line with content.
    // this line is no property.

    m_scanner->MustGetToken(TK_Identifier);
    char* pname = strdup(m_scanner->string);
    m_scanner->MustGetToken('=');

    if (!stricmp(pname, "levelname")) {
        m_scanner->MustGetToken(TK_StringConst);
        ReplaceString(&mape.levelname, m_scanner->string);
    } else if (!stricmp(pname, "label")) {
        if (m_scanner->CheckToken(TK_Identifier)) {
            if (m_scanner->StringMatch("clear"))
                ReplaceString(&mape.label, "-");
            else {
                m_scanner->ErrorF("Either 'clear' or string constant expected");
                return 0;
            }
        } else {
            m_scanner->MustGetToken(TK_StringConst);
            ReplaceString(&mape.label, m_scanner->string);
        }
    } else if (!stricmp(pname, "author")) {
        m_scanner->MustGetToken(TK_StringConst);
        ReplaceString(&mape.author, m_scanner->string);
    } else if (!stricmp(pname, "next")) {
        parseLumpName(mape.nextmap);
        if (!G_ValidateMapName(mape.nextmap, NULL, NULL)) {
            m_scanner->ErrorF("Invalid map name %s.", mape.nextmap);
            return 0;
        }
    } else if (!stricmp(pname, "nextsecret")) {
        parseLumpName(mape.nextsecret);
        if (!G_ValidateMapName(mape.nextsecret, NULL, NULL)) {
            m_scanner->ErrorF("Invalid map name %s", mape.nextsecret);
            return 0;
        }
    } else if (!stricmp(pname, "levelpic")) {
        parseLumpName(mape.levelpic);
    } else if (!stricmp(pname, "skytexture")) {
        parseLumpName(mape.skytexture);
    } else if (!stricmp(pname, "music")) {
        parseLumpName(mape.music);
    } else if (!stricmp(pname, "endpic")) {
        parseLumpName(mape.endpic);
    } else if (!stricmp(pname, "endcast")) {
        m_scanner->MustGetToken(TK_BoolConst);
        if (m_scanner->boolean)
            strcpy(mape.endpic, "$CAST");
        else
            strcpy(mape.endpic, "-");
    } else if (!stricmp(pname, "endbunny")) {
        m_scanner->MustGetToken(TK_BoolConst);
        if (m_scanner->boolean)
            strcpy(mape.endpic, "$BUNNY");
        else
            strcpy(mape.endpic, "-");
    } else if (!stricmp(pname, "endgame")) {
        m_scanner->MustGetToken(TK_BoolConst);
        if (m_scanner->boolean)
            strcpy(mape.endpic, "!");
        else
            strcpy(mape.endpic, "-");
    } else if (!stricmp(pname, "exitpic")) {
        parseLumpName(mape.exitpic);
    } else if (!stricmp(pname, "enterpic")) {
        parseLumpName(mape.enterpic);
    } else if (!stricmp(pname, "nointermission")) {
        m_scanner->MustGetToken(TK_BoolConst);
        mape.nointermission = m_scanner->boolean;
    } else if (!stricmp(pname, "partime")) {
        m_scanner->MustGetInteger();
        mape.partime = TICRATE * m_scanner->number;
    } else if (!stricmp(pname, "intertext")) {
        char* lname = parseMultiString(1);
        if (!lname)
            return 0;
        if (mape.intertext != NULL)
            std::free(mape.intertext);
        mape.intertext = lname;
    } else if (!stricmp(pname, "intertextsecret")) {
        char* lname = parseMultiString(1);
        if (!lname)
            return 0;
        if (mape.intertextsecret != NULL)
            std::free(mape.intertextsecret);
        mape.intertextsecret = lname;
    } else if (!stricmp(pname, "interbackdrop")) {
        parseLumpName(mape.interbackdrop);
    } else if (!stricmp(pname, "intermusic")) {
        parseLumpName(mape.intermusic);
    } else if (!stricmp(pname, "episode")) {
        if (m_scanner->CheckToken(TK_Identifier)) {
            if (m_scanner->StringMatch("clear")) {
                m_game->m_episodes.clear();
            } else {
                m_scanner->ErrorF("Either 'clear' or string constant expected");
                return 0;
            }
        } else {
            char lumpname[9] = {0};
            char* alttext = NULL;
            char key = 0;

            parseLumpName(lumpname);
            if (m_scanner->CheckToken(',')) {
                m_scanner->MustGetToken(TK_StringConst);
                alttext = strdup(m_scanner->string);
                if (m_scanner->CheckToken(',')) {
                    m_scanner->MustGetToken(TK_StringConst);
                    key = tolower(m_scanner->string[0]);
                }
            }

            m_game->addEpisode(mape.mapname, alttext, lumpname, key, false);

            if (alttext)
                std::free(alttext);
        }
    } else if (!stricmp(pname, "bossaction")) {
        m_scanner->MustGetToken(TK_Identifier);
        int special, tag;
        if (m_scanner->StringMatch("clear")) {
            // mark level free of boss actions
            special = tag = -1;
            if (mape.bossactions)
                std::free(mape.bossactions);
            mape.bossactions = NULL;
            mape.numbossactions = -1;
        } else {
            int i = actorNameToType(m_scanner->string);

            if (i == -1) {
                m_scanner->ErrorF("Unknown thing type %s", m_scanner->string);
                return 0;
            }

            m_scanner->MustGetToken(',');
            m_scanner->MustGetInteger();
            special = m_scanner->number;
            m_scanner->MustGetToken(',');
            m_scanner->MustGetInteger();
            tag = m_scanner->number;
            // allow no 0-tag specials here, unless a level exit.
            if (tag != 0 || special == 11 || special == 51 || special == 52 || special == 124) {
                if (mape.numbossactions == -1)
                    mape.numbossactions = 1;
                else
                    mape.numbossactions++;
                mape.bossactions =
                    (struct BossAction*)std::realloc(mape.bossactions, sizeof(struct BossAction) * mape.numbossactions);
                mape.bossactions[mape.numbossactions - 1].type = i;
                mape.bossactions[mape.numbossactions - 1].special = special;
                mape.bossactions[mape.numbossactions - 1].tag = tag;
            }
        }
    } else {
        do {
            if (!m_scanner->CheckFloat())
                m_scanner->GetNextToken();
            if (m_scanner->token > TK_BoolConst) {
                m_scanner->Error(TK_Identifier);
            }

        } while (m_scanner->CheckToken(','));
    }
    std::free(pname);
    return 1;
}

// -----------------------------------------------
//
// Parses a complete map entry
//
// -----------------------------------------------

int UMapInfoParser::parseMapEntry(MapEntry& val) {
    val.mapname = NULL;
    val.propertycount = 0;
    val.properties = NULL;

    m_scanner->MustGetIdentifier("map");
    m_scanner->MustGetToken(TK_Identifier);
    if (!G_ValidateMapName(m_scanner->string, NULL, NULL)) {
        m_scanner->ErrorF("Invalid map name %s", m_scanner->string);
        return 0;
    }

    ReplaceString(&val.mapname, m_scanner->string);
    m_scanner->MustGetToken('{');
    while (!m_scanner->CheckToken('}')) {
        parseStandardProperty(val);
    }
    return 1;
}

// -----------------------------------------------
//
// Parses a complete UMAPINFO lump
//
// -----------------------------------------------

std::vector<MapEntry> UMapInfoParser::parseUMapInfo(const unsigned char* buffer, size_t length, UMapInfoErrorFunc err) {
    std::vector<MapEntry> maps;
    m_scanner = std::make_unique<Scanner>((const char*)buffer, length);

    m_scanner->SetErrorCallback(err);

    while (m_scanner->TokensLeft()) {
        MapEntry parsed = {0};
        parseMapEntry(parsed);

        // Set default level progression here to simplify the checks elsewhere. Doing this lets us skip all normal code for this if nothing has been defined.
        if (!parsed.nextmap[0] && !parsed.endpic[0]) {
            if (!stricmp(parsed.mapname, "MAP30"))
                strcpy(parsed.endpic, "$CAST");
            else if (!stricmp(parsed.mapname, "E1M8"))
                strcpy(parsed.endpic, WadManager::get()->getGameMode() == retail ? "CREDIT" : "HELP2");
            else if (!stricmp(parsed.mapname, "E2M8"))
                strcpy(parsed.endpic, "VICTORY2");
            else if (!stricmp(parsed.mapname, "E3M8"))
                strcpy(parsed.endpic, "$BUNNY");
            else if (!stricmp(parsed.mapname, "E4M8"))
                strcpy(parsed.endpic, "ENDPIC");
            // else if (gamemission == tc_chex && !stricmp(parsed.mapname, "E1M5"))
            //     strcpy(parsed.endpic, "CREDIT");
            else {
                int ep, map;
                G_ValidateMapName(parsed.mapname, &ep, &map);
                map++;
                std::string mapName = WadManager::get()->getGameMode() == doom::commercial
                    ? std::format("MAP{:02d}", map)
                    : std::format("E{}M{}", ep, map);
                snprintf(parsed.nextmap, sizeof(parsed.nextmap), "%s", mapName.c_str());
            }
        }

        // Does this property already exist? If yes, replace it.
        size_t i;
        for (i = 0; i < maps.size(); i++) {
            if (!strcmp(parsed.mapname, maps[i].mapname)) {
                FreeMap(&maps[i]);
                maps[i] = parsed;
                break;
            }
        }
        // Not found so create a new one.
        if (i == maps.size()) {
            maps.push_back(parsed);
        }
    }
    return maps;
}

static const char* const actor_names[] = {"DoomPlayer",
                                          "ZombieMan",
                                          "ShotgunGuy",
                                          "Archvile",
                                          "ArchvileFire",
                                          "Revenant",
                                          "RevenantTracer",
                                          "RevenantTracerSmoke",
                                          "Fatso",
                                          "FatShot",
                                          "ChaingunGuy",
                                          "DoomImp",
                                          "Demon",
                                          "Spectre",
                                          "Cacodemon",
                                          "BaronOfHell",
                                          "BaronBall",
                                          "HellKnight",
                                          "LostSoul",
                                          "SpiderMastermind",
                                          "Arachnotron",
                                          "Cyberdemon",
                                          "PainElemental",
                                          "WolfensteinSS",
                                          "CommanderKeen",
                                          "BossBrain",
                                          "BossEye",
                                          "BossTarget",
                                          "SpawnShot",
                                          "SpawnFire",
                                          "ExplosiveBarrel",
                                          "DoomImpBall",
                                          "CacodemonBall",
                                          "Rocket",
                                          "PlasmaBall",
                                          "BFGBall",
                                          "ArachnotronPlasma",
                                          "BulletPuff",
                                          "Blood",
                                          "TeleportFog",
                                          "ItemFog",
                                          "TeleportDest",
                                          "BFGExtra",
                                          "GreenArmor",
                                          "BlueArmor",
                                          "HealthBonus",
                                          "ArmorBonus",
                                          "BlueCard",
                                          "RedCard",
                                          "YellowCard",
                                          "YellowSkull",
                                          "RedSkull",
                                          "BlueSkull",
                                          "Stimpack",
                                          "Medikit",
                                          "Soulsphere",
                                          "InvulnerabilitySphere",
                                          "Berserk",
                                          "BlurSphere",
                                          "RadSuit",
                                          "Allmap",
                                          "Infrared",
                                          "Megasphere",
                                          "Clip",
                                          "ClipBox",
                                          "RocketAmmo",
                                          "RocketBox",
                                          "Cell",
                                          "CellPack",
                                          "Shell",
                                          "ShellBox",
                                          "Backpack",
                                          "BFG9000",
                                          "Chaingun",
                                          "Chainsaw",
                                          "RocketLauncher",
                                          "PlasmaRifle",
                                          "Shotgun",
                                          "SuperShotgun",
                                          "TechLamp",
                                          "TechLamp2",
                                          "Column",
                                          "TallGreenColumn",
                                          "ShortGreenColumn",
                                          "TallRedColumn",
                                          "ShortRedColumn",
                                          "SkullColumn",
                                          "HeartColumn",
                                          "EvilEye",
                                          "FloatingSkull",
                                          "TorchTree",
                                          "BlueTorch",
                                          "GreenTorch",
                                          "RedTorch",
                                          "ShortBlueTorch",
                                          "ShortGreenTorch",
                                          "ShortRedTorch",
                                          "Stalagtite",
                                          "TechPillar",
                                          "CandleStick",
                                          "Candelabra",
                                          "BloodyTwitch",
                                          "Meat2",
                                          "Meat3",
                                          "Meat4",
                                          "Meat5",
                                          "NonsolidMeat2",
                                          "NonsolidMeat4",
                                          "NonsolidMeat3",
                                          "NonsolidMeat5",
                                          "NonsolidTwitch",
                                          "DeadCacodemon",
                                          "DeadMarine",
                                          "DeadZombieMan",
                                          "DeadDemon",
                                          "DeadLostSoul",
                                          "DeadDoomImp",
                                          "DeadShotgunGuy",
                                          "GibbedMarine",
                                          "GibbedMarineExtra",
                                          "HeadsOnAStick",
                                          "Gibs",
                                          "HeadOnAStick",
                                          "HeadCandles",
                                          "DeadStick",
                                          "LiveStick",
                                          "BigTree",
                                          "BurningBarrel",
                                          "HangNoGuts",
                                          "HangBNoBrain",
                                          "HangTLookingDown",
                                          "HangTSkull",
                                          "HangTLookingUp",
                                          "HangTNoBrain",
                                          "ColonGibs",
                                          "SmallBloodPool",
                                          "BrainStem",
                                          "PointPusher",
                                          "PointPuller",
                                          "MBFHelperDog",
                                          "PlasmaBall1",
                                          "PlasmaBall2",
                                          "EvilSceptre",
                                          "UnholyBible",
                                          "MusicChanger",
                                          "Deh_Actor_145",
                                          "Deh_Actor_146",
                                          "Deh_Actor_147",
                                          "Deh_Actor_148",
                                          "Deh_Actor_149",
                                          "Deh_Actor_150",
                                          "Deh_Actor_151",
                                          "Deh_Actor_152",
                                          "Deh_Actor_153",
                                          "Deh_Actor_154",
                                          "Deh_Actor_155",
                                          "Deh_Actor_156",
                                          "Deh_Actor_157",
                                          "Deh_Actor_158",
                                          "Deh_Actor_159",
                                          "Deh_Actor_160",
                                          "Deh_Actor_161",
                                          "Deh_Actor_162",
                                          "Deh_Actor_163",
                                          "Deh_Actor_164",
                                          "Deh_Actor_165",
                                          "Deh_Actor_166",
                                          "Deh_Actor_167",
                                          "Deh_Actor_168",
                                          "Deh_Actor_169",
                                          "Deh_Actor_170",
                                          "Deh_Actor_171",
                                          "Deh_Actor_172",
                                          "Deh_Actor_173",
                                          "Deh_Actor_174",
                                          "Deh_Actor_175",
                                          "Deh_Actor_176",
                                          "Deh_Actor_177",
                                          "Deh_Actor_178",
                                          "Deh_Actor_179",
                                          "Deh_Actor_180",
                                          "Deh_Actor_181",
                                          "Deh_Actor_182",
                                          "Deh_Actor_183",
                                          "Deh_Actor_184",
                                          "Deh_Actor_185",
                                          "Deh_Actor_186",
                                          "Deh_Actor_187",
                                          "Deh_Actor_188",
                                          "Deh_Actor_189",
                                          "Deh_Actor_190",
                                          "Deh_Actor_191",
                                          "Deh_Actor_192",
                                          "Deh_Actor_193",
                                          "Deh_Actor_194",
                                          "Deh_Actor_195",
                                          "Deh_Actor_196",
                                          "Deh_Actor_197",
                                          "Deh_Actor_198",
                                          "Deh_Actor_199",
                                          "Deh_Actor_200",
                                          "Deh_Actor_201",
                                          "Deh_Actor_202",
                                          "Deh_Actor_203",
                                          "Deh_Actor_204",
                                          "Deh_Actor_205",
                                          "Deh_Actor_206",
                                          "Deh_Actor_207",
                                          "Deh_Actor_208",
                                          "Deh_Actor_209",
                                          "Deh_Actor_210",
                                          "Deh_Actor_211",
                                          "Deh_Actor_212",
                                          "Deh_Actor_213",
                                          "Deh_Actor_214",
                                          "Deh_Actor_215",
                                          "Deh_Actor_216",
                                          "Deh_Actor_217",
                                          "Deh_Actor_218",
                                          "Deh_Actor_219",
                                          "Deh_Actor_220",
                                          "Deh_Actor_221",
                                          "Deh_Actor_222",
                                          "Deh_Actor_223",
                                          "Deh_Actor_224",
                                          "Deh_Actor_225",
                                          "Deh_Actor_226",
                                          "Deh_Actor_227",
                                          "Deh_Actor_228",
                                          "Deh_Actor_229",
                                          "Deh_Actor_230",
                                          "Deh_Actor_231",
                                          "Deh_Actor_232",
                                          "Deh_Actor_233",
                                          "Deh_Actor_234",
                                          "Deh_Actor_235",
                                          "Deh_Actor_236",
                                          "Deh_Actor_237",
                                          "Deh_Actor_238",
                                          "Deh_Actor_239",
                                          "Deh_Actor_240",
                                          "Deh_Actor_241",
                                          "Deh_Actor_242",
                                          "Deh_Actor_243",
                                          "Deh_Actor_244",
                                          "Deh_Actor_245",
                                          "Deh_Actor_246",
                                          "Deh_Actor_247",
                                          "Deh_Actor_248",
                                          "Deh_Actor_249",
                                          NULL};

int UMapInfoParser::actorNameToType(const char* name) {
    for (int i = 0; actor_names[i]; ++i)
        if (!stricmp(name, actor_names[i]))
            return m_game->m_dehManager.getDehMobjIndex(i);

    return -1;
}

}