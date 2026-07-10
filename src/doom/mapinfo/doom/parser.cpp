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

#include "parser.hpp"
#include "doom/game.hpp"
#include "wad_manager.hpp"

#include <cstring>
#include <cstdio>
#include <string>

#ifdef _WIN32
#define stricmp _stricmp
#else
#define stricmp strcasecmp
#endif

namespace doom {

DoomMapInfoMap MapInfoParser::s_defaultMap;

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

static const char* const action_names[] = {
    /*   0 */ "",
    /*   1 */ "Polyobj_StartLine",
    /*   2 */ "Polyobj_RotateLeft",
    /*   3 */ "Polyobj_RotateRight",
    /*   4 */ "Polyobj_Move",
    /*   5 */ "Polyobj_ExplicitLine",
    /*   6 */ "Polyobj_MoveTimes8",
    /*   7 */ "Polyobj_DoorSwing",
    /*   8 */ "Polyobj_DoorSlide",
    /*   9 */ "Line_Horizon",
    /*  10 */ "Door_Close",
    /*  11 */ "Door_Open",
    /*  12 */ "Door_Raise",
    /*  13 */ "Door_LockedRaise",
    /*  14 */ "Door_Animated",
    /*  15 */ "Autosave",
    /*  16 */ "Transfer_WallLight",
    /*  17 */ "Thing_Raise",
    /*  18 */ "StartConversation",
    /*  19 */ "Thing_Stop",
    /*  20 */ "Floor_LowerByValue",
    /*  21 */ "Floor_LowerToLowest",
    /*  22 */ "Floor_LowerToNearest",
    /*  23 */ "Floor_RaiseByValue",
    /*  24 */ "Floor_RaiseToHighest",
    /*  25 */ "Floor_RaiseToNearest",
    /*  26 */ "Stairs_BuildDown",
    /*  27 */ "Stairs_BuildUp",
    /*  28 */ "Floor_RaiseAndCrush",
    /*  29 */ "Pillar_Build",
    /*  30 */ "Pillar_Open",
    /*  31 */ "Stairs_BuildDownSync",
    /*  32 */ "Stairs_BuildUpSync",
    /*  33 */ "ForceField",
    /*  34 */ "ClearForceField",
    /*  35 */ "Floor_RaiseByValueTimes8",
    /*  36 */ "Floor_LowerByValueTimes8",
    /*  37 */ "Floor_MoveToValue",
    /*  38 */ "Ceiling_Waggle",
    /*  39 */ "Teleport_ZombieChanger",
    /*  40 */ "Ceiling_LowerByValue",
    /*  41 */ "Ceiling_RaiseByValue",
    /*  42 */ "Ceiling_CrushAndRaise",
    /*  43 */ "Ceiling_LowerAndCrush",
    /*  44 */ "Ceiling_CrushStop",
    /*  45 */ "Ceiling_CrushRaiseAndStay",
    /*  46 */ "Floor_CrushStop",
    /*  47 */ "Ceiling_MoveToValue",
    /*  48 */ "Sector_Attach3dMidtex",
    /*  49 */ "GlassBreak",
    /*  50 */ "ExtraFloor_LightOnly",
    /*  51 */ "Sector_SetLink",
    /*  52 */ "Scroll_Wall",
    /*  53 */ "Line_SetTextureOffset",
    /*  54 */ "Sector_ChangeFlags",
    /*  55 */ "Line_SetBlocking",
    /*  56 */ "Line_SetTextureScale",
    /*  57 */ "Sector_SetPortal",
    /*  58 */ "Sector_CopyScroller",
    /*  59 */ "Polyobj_OR_MoveToSpot",
    /*  60 */ "Plat_PerpetualRaise",
    /*  61 */ "Plat_Stop",
    /*  62 */ "Plat_DownWaitUpStay",
    /*  63 */ "Plat_DownByValue",
    /*  64 */ "Plat_UpWaitDownStay",
    /*  65 */ "Plat_UpByValue",
    /*  66 */ "Floor_LowerInstant",
    /*  67 */ "Floor_RaiseInstant",
    /*  68 */ "Floor_MoveToValueTimes8",
    /*  69 */ "Ceiling_MoveToValueTimes8",
    /*  70 */ "Teleport",
    /*  71 */ "Teleport_NoFog",
    /*  72 */ "ThrustThing",
    /*  73 */ "DamageThing",
    /*  74 */ "Teleport_NewMap",
    /*  75 */ "Teleport_EndGame",
    /*  76 */ "TeleportOther",
    /*  77 */ "TeleportGroup",
    /*  78 */ "TeleportInSector",
    /*  79 */ "Thing_SetConversation",
    /*  80 */ "ACS_Execute",
    /*  81 */ "ACS_Suspend",
    /*  82 */ "ACS_Terminate",
    /*  83 */ "ACS_LockedExecute",
    /*  84 */ "ACS_ExecuteWithResult",
    /*  85 */ "ACS_LockedExecuteDoor",
    /*  86 */ "Polyobj_MoveToSpot",
    /*  87 */ "Polyobj_Stop",
    /*  88 */ "Polyobj_MoveTo",
    /*  89 */ "Polyobj_OR_MoveTo",
    /*  90 */ "Polyobj_OR_RotateLeft",
    /*  91 */ "Polyobj_OR_RotateRight",
    /*  92 */ "Polyobj_OR_Move",
    /*  93 */ "Polyobj_OR_MoveTimes8",
    /*  94 */ "Pillar_BuildAndCrush",
    /*  95 */ "FloorAndCeiling_LowerByValue",
    /*  96 */ "FloorAndCeiling_RaiseByValue",
    /*  97 */ "Ceiling_LowerAndCrushDist",
    /*  98 */ "Sector_SetTranslucent",
    /*  99 */ "Floor_RaiseAndCrushDoom",
    /* 100 */ "Scroll_Texture_Left",
    /* 101 */ "Scroll_Texture_Right",
    /* 102 */ "Scroll_Texture_Up",
    /* 103 */ "Scroll_Texture_Down",
    /* 104 */ "Ceiling_CrushAndRaiseSilentDist",
    /* 105 */ "Door_WaitRaise",
    /* 106 */ "Door_WaitClose",
    /* 107 */ "Line_SetPortalTarget",
    /* 108 */ "",
    /* 109 */ "Light_ForceLightning",
    /* 110 */ "Light_RaiseByValue",
    /* 111 */ "Light_LowerByValue",
    /* 112 */ "Light_ChangeToValue",
    /* 113 */ "Light_Fade",
    /* 114 */ "Light_Glow",
    /* 115 */ "Light_Flicker",
    /* 116 */ "Light_Strobe",
    /* 117 */ "Light_Stop",
    /* 118 */ "Plane_Copy",
    /* 119 */ "Thing_Damage",
    /* 120 */ "Radius_Quake",
    /* 121 */ "Line_SetIdentification",
    /* 122 */ "",
    /* 123 */ "",
    /* 124 */ "",
    /* 125 */ "Thing_Move",
    /* 126 */ "",
    /* 127 */ "Thing_SetSpecial",
    /* 128 */ "ThrustThingZ",
    /* 129 */ "UsePuzzleItem",
    /* 130 */ "Thing_Activate",
    /* 131 */ "Thing_Deactivate",
    /* 132 */ "Thing_Remove",
    /* 133 */ "Thing_Destroy",
    /* 134 */ "Thing_Projectile",
    /* 135 */ "Thing_Spawn",
    /* 136 */ "Thing_ProjectileGravity",
    /* 137 */ "Thing_SpawnNoFog",
    /* 138 */ "Floor_Waggle",
    /* 139 */ "Thing_SpawnFacing",
    /* 140 */ "Sector_ChangeSound",
    /* 141 */ "",
    /* 142 */ "",
    /* 143 */ "",
    /* 144 */ "",
    /* 145 */ "",
    /* 146 */ "",
    /* 147 */ "",
    /* 148 */ "",
    /* 149 */ "",
    /* 150 */ "",
    /* 151 */ "",
    /* 152 */ "",
    /* 153 */ "",
    /* 154 */ "Teleport_NoStop",
    /* 155 */ "",
    /* 156 */ "Line_SetPortal",
    /* 157 */ "SetGlobalFogParameter",
    /* 158 */ "FS_Execute",
    /* 159 */ "Sector_SetPlaneReflection",
    /* 160 */ "Sector_Set3DFloor",
    /* 161 */ "Sector_SetContents",
    /* 162 */ "",
    /* 163 */ "",
    /* 164 */ "",
    /* 165 */ "",
    /* 166 */ "",
    /* 167 */ "",
    /* 168 */ "Ceiling_CrushAndRaiseDist",
    /* 169 */ "Generic_Crusher2",
    /* 170 */ "Sector_SetCeilingScale2",
    /* 171 */ "Sector_SetFloorScale2",
    /* 172 */ "Plat_UpNearestWaitDownStay",
    /* 173 */ "NoiseAlert",
    /* 174 */ "SendToCommunicator",
    /* 175 */ "Thing_ProjectileIntercept",
    /* 176 */ "Thing_ChangeTID",
    /* 177 */ "Thing_Hate",
    /* 178 */ "Thing_ProjectileAimed",
    /* 179 */ "ChangeSkill",
    /* 180 */ "Thing_SetTranslation",
    /* 181 */ "Plane_Align",
    /* 182 */ "Line_Mirror",
    /* 183 */ "Line_AlignCeiling",
    /* 184 */ "Line_AlignFloor",
    /* 185 */ "Sector_SetRotation",
    /* 186 */ "Sector_SetCeilingPanning",
    /* 187 */ "Sector_SetFloorPanning",
    /* 188 */ "Sector_SetCeilingScale",
    /* 189 */ "Sector_SetFloorScale",
    /* 190 */ "Static_Init",
    /* 191 */ "SetPlayerProperty",
    /* 192 */ "Ceiling_LowerToHighestFloor",
    /* 193 */ "Ceiling_LowerInstant",
    /* 194 */ "Ceiling_RaiseInstant",
    /* 195 */ "Ceiling_CrushRaiseAndStayA",
    /* 196 */ "Ceiling_CrushAndRaiseA",
    /* 197 */ "Ceiling_CrushAndRaiseSilentA",
    /* 198 */ "Ceiling_RaiseByValueTimes8",
    /* 199 */ "Ceiling_LowerByValueTimes8",
    /* 200 */ "Generic_Floor",
    /* 201 */ "Generic_Ceiling",
    /* 202 */ "Generic_Door",
    /* 203 */ "Generic_Lift",
    /* 204 */ "Generic_Stairs",
    /* 205 */ "Generic_Crusher",
    /* 206 */ "Plat_DownWaitUpStayLip",
    /* 207 */ "Plat_PerpetualRaiseLip",
    /* 208 */ "TranslucentLine",
    /* 209 */ "Transfer_Heights",
    /* 210 */ "Transfer_FloorLight",
    /* 211 */ "Transfer_CeilingLight",
    /* 212 */ "Sector_SetColor",
    /* 213 */ "Sector_SetFade",
    /* 214 */ "Sector_SetDamage",
    /* 215 */ "Teleport_Line",
    /* 216 */ "Sector_SetGravity",
    /* 217 */ "Stairs_BuildUpDoom",
    /* 218 */ "Sector_SetWind",
    /* 219 */ "Sector_SetFriction",
    /* 220 */ "Sector_SetCurrent",
    /* 221 */ "Scroll_Texture_Both",
    /* 222 */ "Scroll_Texture_Model",
    /* 223 */ "Scroll_Floor",
    /* 224 */ "Scroll_Ceiling",
    /* 225 */ "Scroll_Texture_Offsets",
    /* 226 */ "ACS_ExecuteAlways",
    /* 227 */ "PointPush_SetForce",
    /* 228 */ "Plat_RaiseAndStayTx0",
    /* 229 */ "Thing_SetGoal",
    /* 230 */ "Plat_UpByValueStayTx",
    /* 231 */ "Plat_ToggleCeiling",
    /* 232 */ "Light_StrobeDoom",
    /* 233 */ "Light_MinNeighbor",
    /* 234 */ "Light_MaxNeighbor",
    /* 235 */ "Floor_TransferTrigger",
    /* 236 */ "Floor_TransferNumeric",
    /* 237 */ "ChangeCamera",
    /* 238 */ "Floor_RaiseToLowestCeiling",
    /* 239 */ "Floor_RaiseByValueTxTy",
    /* 240 */ "Floor_RaiseByTexture",
    /* 241 */ "Floor_LowerToLowestTxTy",
    /* 242 */ "Floor_LowerToHighest",
    /* 243 */ "Exit_Normal",
    /* 244 */ "Exit_Secret",
    /* 245 */ "Elevator_RaiseToNearest",
    /* 246 */ "Elevator_MoveToFloor",
    /* 247 */ "Elevator_LowerToNearest",
    /* 248 */ "HealThing",
    /* 249 */ "Door_CloseWaitOpen",
    /* 250 */ "Floor_Donut",
    /* 251 */ "FloorAndCeiling_LowerRaise",
    /* 252 */ "Ceiling_RaiseToNearest",
    /* 253 */ "Ceiling_LowerToLowest",
    /* 254 */ "Ceiling_LowerToFloor",
    /* 255 */ "Ceiling_CrushRaiseAndStaySilA",

    /* 256 */ "Floor_LowerToHighestEE",
    /* 257 */ "Floor_RaiseToLowest",
    /* 258 */ "Floor_LowerToLowestCeiling",
    /* 259 */ "Floor_RaiseToCeiling",
    /* 260 */ "Floor_ToCeilingInstant",
    /* 261 */ "Floor_LowerByTexture",
    /* 262 */ "Ceiling_RaiseToHighest",
    /* 263 */ "Ceiling_ToHighestInstant",
    /* 264 */ "Ceiling_LowerToNearest",
    /* 265 */ "Ceiling_RaiseToLowest",
    /* 266 */ "Ceiling_RaiseToHighestFloor",
    /* 267 */ "Ceiling_ToFloorInstant",
    /* 268 */ "Ceiling_RaiseByTexture",
    /* 269 */ "Ceiling_LowerByTexture",
    /* 270 */ "Stairs_BuildDownDoom",
    /* 271 */ "Stairs_BuildUpDoomSync",
    /* 272 */ "Stairs_BuildDownDoomSync",
    /* 273 */ "Stairs_BuildUpDoomCrush",
    /* 274 */ "Door_AnimatedClose",
    /* 275 */ "Floor_Stop",
    /* 276 */ "Ceiling_Stop",
    /* 277 */ "Sector_SetFloorGlow",
    /* 278 */ "Sector_SetCeilingGlow",
    /* 279 */ "Floor_MoveToValueAndCrush",
    /* 280 */ "Ceiling_MoveToValueAndCrush",
    /* 281 */ "Line_SetAutomapFlags",
    /* 282 */ "Line_SetAutomapStyle",
    /* 283 */ "Polyobj_StopSound",

    NULL};

int MapInfoParser::actorNameToType(const char* name) {
    for (int i = 0; actor_names[i]; ++i) {
        if (!stricmp(name, actor_names[i]))
            return m_game->m_dehManager.getDehMobjIndex(i);
    }

    return -1;
}

int MapInfoParser::actionNameToNumber(const char* name) {
    int i;

    for (i = 0; action_names[i]; ++i)
        if (action_names[i][0] && !stricmp(name, action_names[i]))
            return i;

    if (!stricmp(name, "Map_SetColormap"))
        return 2701;

    if (!stricmp(name, "Sector_SetColormap"))
        return 2702;

    if (!stricmp(name, "Music_ChangeSong"))
        return 2703;

    if (!stricmp(name, "Music_Stop"))
        return 2704;

    return -1;
}

void MapInfoParser::skipValue() {
    if (m_scanner->CheckToken('=')) {
        do {
            m_scanner->GetNextToken();
        } while (m_scanner->CheckToken(','));

        return;
    }

    if (m_scanner->CheckToken('{')) {
        int brace_count = 1;

        while (m_scanner->TokensLeft()) {
            if (m_scanner->CheckToken('}')) {
                --brace_count;
            } else if (m_scanner->CheckToken('{')) {
                ++brace_count;
            }

            if (!brace_count)
                break;

            m_scanner->GetNextToken();
        }

        return;
    }
}

#define STR_DUP(x)                                                                                                     \
    {                                                                                                                  \
        std::free(x);                                                                                                  \
        x = strdup(m_scanner->string);                                                                                  \
    }
#define RESET_STR(x)                                                                                                   \
    {                                                                                                                  \
        std::free(x);                                                                                                  \
        x = NULL;                                                                                                      \
    }

// The scanner drops the sign when scanning, and we need it back
void MapInfoParser::floatString(char*& str) {
    if (m_scanner->decimal >= 0) {
        STR_DUP(str);
    } else {
        str = (char*)std::realloc(str, strlen(m_scanner->string) + 2);
        str[0] = '-';
        str[1] = '\0';
        strcat(str, m_scanner->string);
    }
}

#define SCAN_INT(x)                                                                                                    \
    {                                                                                                                  \
        m_scanner->MustGetToken('=');                                                                                   \
        m_scanner->MustGetInteger();                                                                                    \
        x = m_scanner->number;                                                                                          \
    }

#define SCAN_FLOAT(x)                                                                                                  \
    {                                                                                                                  \
        m_scanner->MustGetToken('=');                                                                                   \
        m_scanner->MustGetFloat();                                                                                      \
        x = m_scanner->decimal;                                                                                         \
    }

#define SCAN_STRING(x)                                                                                                 \
    {                                                                                                                  \
        m_scanner->MustGetToken('=');                                                                                   \
        m_scanner->MustGetString();                                                                                     \
        STR_DUP(x);                                                                                                    \
    }

#define SCAN_FLOAT_STRING(x)                                                                                           \
    {                                                                                                                  \
        m_scanner->MustGetToken('=');                                                                                   \
        m_scanner->MustGetFloat();                                                                                      \
        floatString(x);                                                                                                \
    }

void MapInfoParser::parseDoomMapInfoMultiString(char*& str) {
    m_scanner->MustGetToken('=');
    m_scanner->MustGetString();
    std::string multi_str(m_scanner->string);

    while (m_scanner->CheckToken(',')) {
        m_scanner->MustGetString();
        multi_str += "\n";
        multi_str += m_scanner->string;
    }

    std::free(str);
    str = strdup(multi_str.c_str());
}

static void dsda_ResetMap(DoomMapInfoMap& map) {
    std::free(map.lump_name);
    std::free(map.nice_name);
    std::free(map.title_patch);
    std::free(map.music);
    std::free(map.inter_music);
    std::free(map.exit_pic);
    std::free(map.enter_pic);
    std::free(map.border_texture);
    std::free(map.gravity);
    std::free(map.air_control);
    std::free(map.author);
    std::free(map.colormap);
    std::free(map.special_actions);

    std::free(map.next.map);
    std::free(map.next.end_pic);
    std::free(map.next.end_pic_b);
    std::free(map.next.music);
    std::free(map.secret_next.map);
    std::free(map.secret_next.end_pic);
    std::free(map.secret_next.end_pic_b);
    std::free(map.secret_next.music);

    std::free(map.sky1.lump);

    memset(&map, 0, sizeof(map));
}

#define REPLACE_WITH_COPY(x)                                                                                           \
    {                                                                                                                  \
        if (x)                                                                                                         \
            x = strdup(x);                                                                                             \
    }

static void dsda_CopyMap(DoomMapInfoMap& dest, DoomMapInfoMap& source) {
    dest = source;

    REPLACE_WITH_COPY(dest.lump_name);
    REPLACE_WITH_COPY(dest.nice_name);
    REPLACE_WITH_COPY(dest.title_patch);
    REPLACE_WITH_COPY(dest.music);
    REPLACE_WITH_COPY(dest.inter_music);
    REPLACE_WITH_COPY(dest.exit_pic);
    REPLACE_WITH_COPY(dest.enter_pic);
    REPLACE_WITH_COPY(dest.border_texture);
    REPLACE_WITH_COPY(dest.gravity);
    REPLACE_WITH_COPY(dest.air_control);
    REPLACE_WITH_COPY(dest.author);
    REPLACE_WITH_COPY(dest.colormap);

    REPLACE_WITH_COPY(dest.next.map);
    REPLACE_WITH_COPY(dest.next.end_pic);
    REPLACE_WITH_COPY(dest.next.end_pic_b);
    REPLACE_WITH_COPY(dest.next.music);
    REPLACE_WITH_COPY(dest.secret_next.map);
    REPLACE_WITH_COPY(dest.secret_next.end_pic);
    REPLACE_WITH_COPY(dest.secret_next.end_pic_b);
    REPLACE_WITH_COPY(dest.secret_next.music);

    REPLACE_WITH_COPY(dest.sky1.lump);

    dest.num_special_actions = 0;
    dest.special_actions = NULL;
}

void MapInfoParser::parseDoomMapInfoMapNext(DoomMapInfoMapNext& next) {
    m_scanner->MustGetToken('=');

    RESET_STR(next.map);
    RESET_STR(next.end_pic);
    RESET_STR(next.end_pic_b);
    RESET_STR(next.music);
    next.loop_music = true;
    next.end = dmi_end_null;

    m_scanner->MustGetString();

    if (m_scanner->StringMatch("EndGame1")) {
        next.end_pic = strdup(WadManager::get()->getGameMode() == retail ? "CREDIT" : "HELP2");
    } else if (m_scanner->StringMatch("EndGame2")) {
        next.end_pic = strdup("VICTORY2");
    } else if (m_scanner->StringMatch("EndGame4")) {
        next.end_pic = strdup("ENDPIC");
    } else if (m_scanner->StringMatch("EndGame3")) {
        next.end = dmi_end_game_scroll;
    } else if (m_scanner->StringMatch("EndGameC")) {
        next.end = dmi_end_game_cast;
    } else if (m_scanner->StringMatch("EndPic")) {
        m_scanner->MustGetToken(',');
        m_scanner->MustGetString();
        STR_DUP(next.end_pic);
    } else if (m_scanner->StringMatch("endgame")) {
        m_scanner->MustGetToken('{');
        while (!m_scanner->CheckToken('}')) {
            m_scanner->MustGetToken(TK_Identifier);

            if (m_scanner->StringMatch("pic")) {
                SCAN_STRING(next.end_pic);
            } else if (m_scanner->StringMatch("hscroll")) {
                next.end = dmi_end_game_scroll;
                m_scanner->MustGetToken('=');
                m_scanner->MustGetString();
                STR_DUP(next.end_pic);
                m_scanner->MustGetToken(',');
                m_scanner->MustGetString();
                STR_DUP(next.end_pic_b);
            } else if (m_scanner->StringMatch("cast")) {
                next.end = dmi_end_game_cast;
            } else if (m_scanner->StringMatch("music")) {
                SCAN_STRING(next.music);
                if (m_scanner->CheckToken(',')) {
                    m_scanner->MustGetInteger();
                    next.loop_music = !!m_scanner->number;
                }
            } else {
                skipValue();
            }
        }
    } else {
        STR_DUP(next.map);
    }
}

void MapInfoParser::parseDoomMapInfoMapSky(DoomMapInfoSky& sky) {
    m_scanner->MustGetToken('=');
    m_scanner->MustGetString();

    STR_DUP(sky.lump);
}

void MapInfoParser::parseDoomMapInfoTitlePatch(DoomMapInfoMap& map) {
    m_scanner->MustGetToken('=');
    m_scanner->MustGetString();

    STR_DUP(map.title_patch);
    if (m_scanner->CheckToken(',')) {
        m_scanner->MustGetInteger();
        if (m_scanner->number)
            map.flags &= ~DMI_SHOW_AUTHOR;
    }
}

void MapInfoParser::parseDoomMapInfoMusic(DoomMapInfoMap& map) {
    m_scanner->MustGetToken('=');
    m_scanner->MustGetString();

    if (strchr(m_scanner->string, ':'))
        return;

    if (m_scanner->CheckToken(',')) {
        m_scanner->MustGetInteger();
        return;
    }

    STR_DUP(map.music);
}

void MapInfoParser::parseDoomMapInfoIntermissionPic(char*& pic) {
    m_scanner->MustGetToken('=');
    m_scanner->MustGetString();

    if (m_scanner->string[0] == '$')
        return;

    STR_DUP(pic);
}

void MapInfoParser::parseDoomMapInfoMapSpecialAction(std::vector<DoomMapInfoSpecialAction>& special_actions) {
    DoomMapInfoSpecialAction special_action = {0};

    m_scanner->MustGetToken('=');

    m_scanner->MustGetString();
    special_action.monster_type = actorNameToType(m_scanner->string);

    m_scanner->MustGetToken(',');

    m_scanner->MustGetString();
    special_action.action_special = actionNameToNumber(m_scanner->string);

    for (int i = 0; i < 5; ++i) {
        if (!m_scanner->CheckToken(','))
            break;

        m_scanner->MustGetInteger();
        special_action.special_args[i] = m_scanner->number;
    }

    if (special_action.monster_type == -1 || special_action.action_special == -1)
        return;

    special_actions.push_back(special_action);
}

static void uppercaseString(char* str) {
    for (; *str; str++)
        *str = toupper(*str);
}

static void dsda_GuessLevelNum(DoomMapInfoMap& map) {
    int level, episode;

    uppercaseString(map.lump_name);

    if (sscanf(map.lump_name, "MAP%d", &level) == 1)
        map.level_num = level;
    else if (sscanf(map.lump_name, "E%dM%d", &episode, &level) == 2)
        map.level_num = (episode - 1) * 10 + level;
    else
        map.level_num = -1;
}

void MapInfoParser::parseDoomMapInfoMapBlock(DoomMapInfoMap& map,
                                             std::vector<DoomMapInfoSpecialAction>& special_actions) {
    m_scanner->MustGetToken('{');
    while (!m_scanner->CheckToken('}')) {
        m_scanner->MustGetToken(TK_Identifier);

        if (m_scanner->StringMatch("LevelNum")) {
            SCAN_INT(map.level_num);
        } else if (m_scanner->StringMatch("Next")) {
            parseDoomMapInfoMapNext(map.next);
        } else if (m_scanner->StringMatch("SecretNext")) {
            parseDoomMapInfoMapNext(map.secret_next);
        } else if (m_scanner->StringMatch("Cluster")) {
            SCAN_INT(map.cluster);
        } else if (m_scanner->StringMatch("Sky1")) {
            parseDoomMapInfoMapSky(map.sky1);
        } else if (m_scanner->StringMatch("TitlePatch")) {
            parseDoomMapInfoTitlePatch(map);
        } else if (m_scanner->StringMatch("Par")) {
            SCAN_INT(map.par);
        } else if (m_scanner->StringMatch("NoIntermission")) {
            map.flags &= ~DMI_INTERMISSION;
        } else if (m_scanner->StringMatch("Intermission")) {
            map.flags |= DMI_INTERMISSION;
        } else if (m_scanner->StringMatch("Music")) {
            parseDoomMapInfoMusic(map);
        } else if (m_scanner->StringMatch("ExitPic")) {
            parseDoomMapInfoIntermissionPic(map.exit_pic);
        } else if (m_scanner->StringMatch("EnterPic")) {
            parseDoomMapInfoIntermissionPic(map.enter_pic);
        } else if (m_scanner->StringMatch("InterMusic")) {
            SCAN_STRING(map.inter_music);
        } else if (m_scanner->StringMatch("BorderTexture")) {
            SCAN_STRING(map.border_texture);
        } else if (m_scanner->StringMatch("EvenLighting")) {
            map.flags |= DMI_EVEN_LIGHTING;
            map.flags &= ~DMI_SMOOTH_LIGHTING;
        } else if (m_scanner->StringMatch("SmoothLighting")) {
            map.flags |= DMI_SMOOTH_LIGHTING;
            map.flags &= ~DMI_EVEN_LIGHTING;
        } else if (m_scanner->StringMatch("Gravity")) {
            SCAN_FLOAT_STRING(map.gravity);
        } else if (m_scanner->StringMatch("AirControl")) {
            SCAN_FLOAT_STRING(map.air_control);
        } else if (m_scanner->StringMatch("AllowMonsterTelefrags")) {
            map.flags |= DMI_ALLOW_MONSTER_TELEFRAGS;
        } else if (m_scanner->StringMatch("KillerActivatesDeathSpecials")) {
            map.flags &= ~DMI_ACTIVATE_OWN_DEATH_SPECIALS;
        } else if (m_scanner->StringMatch("ActivateOwnDeathSpecials")) {
            map.flags |= DMI_ACTIVATE_OWN_DEATH_SPECIALS;
        } else if (m_scanner->StringMatch("SpecialAction")) {
            parseDoomMapInfoMapSpecialAction(special_actions);
        } else if (m_scanner->StringMatch("StrictMonsterActivation")) {
            map.flags &= ~DMI_LAX_MONSTER_ACTIVATION;
        } else if (m_scanner->StringMatch("LaxMonsterActivation")) {
            map.flags |= DMI_LAX_MONSTER_ACTIVATION;
        } else if (m_scanner->StringMatch("MissileShootersActivateImpactLines")) {
            map.flags &= ~DMI_MISSILES_ACTIVATE_IMPACT_LINES;
        } else if (m_scanner->StringMatch("MissilesActivateImpactLines")) {
            map.flags |= DMI_MISSILES_ACTIVATE_IMPACT_LINES;
        } else if (m_scanner->StringMatch("FilterStarts")) {
            map.flags |= DMI_FILTER_STARTS;
        } else if (m_scanner->StringMatch("AllowRespawn")) {
            map.flags |= DMI_ALLOW_RESPAWN;
        } else if (m_scanner->StringMatch("NoJump")) {
            map.flags &= ~DMI_ALLOW_JUMP;
        } else if (m_scanner->StringMatch("AllowJump")) {
            map.flags |= DMI_ALLOW_JUMP;
        } else if (m_scanner->StringMatch("NoFreelook")) {
            map.flags &= ~DMI_ALLOW_FREE_LOOK;
        } else if (m_scanner->StringMatch("AllowFreelook")) {
            map.flags |= DMI_ALLOW_FREE_LOOK;
        } else if (m_scanner->StringMatch("NoCheckSwitchRange")) {
            map.flags &= ~DMI_CHECK_SWITCH_RANGE;
        } else if (m_scanner->StringMatch("CheckSwitchRange")) {
            map.flags |= DMI_CHECK_SWITCH_RANGE;
        } else if (m_scanner->StringMatch("ResetHealth")) {
            map.flags |= DMI_RESET_HEALTH;
        } else if (m_scanner->StringMatch("ResetInventory")) {
            map.flags |= DMI_RESET_INVENTORY;
        } else if (m_scanner->StringMatch("NoPassover")) {
            map.flags &= ~DMI_PASSOVER;
        } else if (m_scanner->StringMatch("Passover")) {
            map.flags |= DMI_PASSOVER;
        } else if (m_scanner->StringMatch("NoGravity")) {
            map.gravity = strdup("0");
        } else if (m_scanner->StringMatch("UsePlayerStartZ")) {
            map.flags |= DMI_USE_PLAYER_START_Z;
        } else if (m_scanner->StringMatch("NoVerticalExplosionThrust")) {
            map.flags &= ~DMI_VERTICAL_EXPLOSION_THRUST;
        } else if (m_scanner->StringMatch("VerticalExplosionThrust")) {
            map.flags |= DMI_VERTICAL_EXPLOSION_THRUST;
        } else if (m_scanner->StringMatch("ExplodeIn2D")) {
            map.flags &= ~DMI_EXPLODE_IN_3D;
        } else if (m_scanner->StringMatch("ExplodeIn3D")) {
            map.flags |= DMI_EXPLODE_IN_3D;
        } else if (m_scanner->StringMatch("Author")) {
            SCAN_STRING(map.author);
        } else if (m_scanner->StringMatch("ColorMap")) {
            SCAN_STRING(map.colormap);
        } else {
            skipValue();
        }
    }

    map.num_special_actions = special_actions.size();
    map.special_actions = (DoomMapInfoSpecialAction*)std::realloc(
        map.special_actions, map.num_special_actions * sizeof(*map.special_actions));

    if (map.num_special_actions > 0) {
        memcpy(map.special_actions, &special_actions[0], map.num_special_actions * sizeof(*map.special_actions));
    }
}

void MapInfoParser::parseDoomMapInfoMap(std::vector<DoomMapInfoMap>& maps) {
    DoomMapInfoMap map;
    std::vector<DoomMapInfoSpecialAction> special_actions;

    // Create a copy of the existing special actions from the default map
    for (int i = 0; i < s_defaultMap.num_special_actions; ++i)
        special_actions.push_back(s_defaultMap.special_actions[i]);

    dsda_CopyMap(map, s_defaultMap);

    m_scanner->MustGetString();
    STR_DUP(map.lump_name);

    m_scanner->MustGetString();
    STR_DUP(map.nice_name);

    dsda_GuessLevelNum(map);

    parseDoomMapInfoMapBlock(map, special_actions);

    for (auto& old_map : maps)
        if (old_map.level_num == map.level_num)
            old_map.level_num = 0;

    for (auto& old_map : maps)
        if (!stricmp(old_map.lump_name, map.lump_name)) {
            dsda_ResetMap(old_map);
            old_map = map;

            return;
        }

    maps.push_back(map);
}

void MapInfoParser::initDefaultMap() {
    dsda_ResetMap(s_defaultMap);

    s_defaultMap.gravity = strdup("800");
    s_defaultMap.flags = DMI_INTERMISSION | DMI_ACTIVATE_OWN_DEATH_SPECIALS | DMI_LAX_MONSTER_ACTIVATION |
        DMI_MISSILES_ACTIVATE_IMPACT_LINES | DMI_SHOW_AUTHOR;
}

void MapInfoParser::parseDoomMapInfoDefaultMap() {
    std::vector<DoomMapInfoSpecialAction> special_actions;

    initDefaultMap();

    parseDoomMapInfoMapBlock(s_defaultMap, special_actions);
}

void MapInfoParser::parseDoomMapInfoAddDefaultMap() {
    std::vector<DoomMapInfoSpecialAction> special_actions;

    // Create a copy of the existing special actions from the default map
    for (int i = 0; i < s_defaultMap.num_special_actions; ++i)
        special_actions.push_back(s_defaultMap.special_actions[i]);

    std::free(s_defaultMap.special_actions);
    s_defaultMap.special_actions = NULL;
    s_defaultMap.num_special_actions = 0;

    parseDoomMapInfoMapBlock(s_defaultMap, special_actions);
}

static void dsda_FreeSkill(DoomMapInfoSkill& skill) {
    std::free(skill.unique_id);
    std::free(skill.ammo_factor);
    std::free(skill.damage_factor);
    std::free(skill.armor_factor);
    std::free(skill.health_factor);
    std::free(skill.monster_health_factor);
    std::free(skill.friend_health_factor);
    std::free(skill.must_confirm);
    std::free(skill.name);
    std::free(skill.pic_name);
    std::free(skill.text_color);
}

void MapInfoParser::parseDoomMapInfoSkill(std::vector<DoomMapInfoSkill>& skills) {
    DoomMapInfoSkill skill = {0};

    m_scanner->MustGetString();
    STR_DUP(skill.unique_id);

    m_scanner->MustGetToken('{');
    while (!m_scanner->CheckToken('}')) {
        m_scanner->MustGetToken(TK_Identifier);

        if (m_scanner->StringMatch("AmmoFactor")) {
            SCAN_FLOAT_STRING(skill.ammo_factor);
        } else if (m_scanner->StringMatch("DamageFactor")) {
            SCAN_FLOAT_STRING(skill.damage_factor);
        } else if (m_scanner->StringMatch("ArmorFactor")) {
            SCAN_FLOAT_STRING(skill.armor_factor);
        } else if (m_scanner->StringMatch("HealthFactor")) {
            SCAN_FLOAT_STRING(skill.health_factor);
        } else if (m_scanner->StringMatch("MonsterHealth")) {
            SCAN_FLOAT_STRING(skill.monster_health_factor);
        } else if (m_scanner->StringMatch("FriendlyHealth")) {
            SCAN_FLOAT_STRING(skill.friend_health_factor);
        } else if (m_scanner->StringMatch("RespawnTime")) {
            SCAN_INT(skill.respawn_time);
        } else if (m_scanner->StringMatch("SpawnFilter")) {
            SCAN_INT(skill.spawn_filter);
        } else if (m_scanner->StringMatch("Key")) {
            m_scanner->MustGetToken('=');
            m_scanner->MustGetString();
            skill.key = tolower(m_scanner->string[0]);
        } else if (m_scanner->StringMatch("MustConfirm")) {
            if (m_scanner->CheckToken('=')) {
                m_scanner->MustGetString();
                STR_DUP(skill.must_confirm);
            }

            skill.flags |= DSI_MUST_CONFIRM;
        } else if (m_scanner->StringMatch("Name")) {
            SCAN_STRING(skill.name);
        } else if (m_scanner->StringMatch("PicName")) {
            SCAN_STRING(skill.pic_name);
        } else if (m_scanner->StringMatch("TextColor")) {
            SCAN_STRING(skill.text_color);
        } else if (m_scanner->StringMatch("SpawnMulti")) {
            skill.flags |= DSI_SPAWN_MULTI;
        } else if (m_scanner->StringMatch("FastMonsters")) {
            skill.flags |= DSI_FAST_MONSTERS;
        } else if (m_scanner->StringMatch("InstantReaction")) {
            skill.flags |= DSI_INSTANT_REACTION;
        } else if (m_scanner->StringMatch("NoPain")) {
            skill.flags |= DSI_NO_PAIN;
        } else if (m_scanner->StringMatch("DefaultSkill")) {
            skill.flags |= DSI_DEFAULT_SKILL;
        } else if (m_scanner->StringMatch("PlayerRespawn")) {
            skill.flags |= DSI_PLAYER_RESPAWN;
        } else if (m_scanner->StringMatch("EasyBossBrain")) {
            skill.flags |= DSI_EASY_BOSS_BRAIN;
        } else {
            skipValue();
        }
    }

    for (auto& old_skill : skills)
        if (!stricmp(old_skill.unique_id, skill.unique_id)) {
            dsda_FreeSkill(old_skill);
            old_skill = skill;

            return;
        }

    skills.push_back(skill);
}

static void dsda_FreeCluster(DoomMapInfoCluster& cluster) {
    std::free(cluster.enter_text);
    std::free(cluster.exit_text);
    std::free(cluster.music);
    std::free(cluster.flat);
    std::free(cluster.pic);
}

void MapInfoParser::parseDoomMapInfoCluster(std::vector<DoomMapInfoCluster>& clusters) {
    DoomMapInfoCluster cluster = {0};

    m_scanner->MustGetInteger();
    cluster.id = m_scanner->number;

    m_scanner->MustGetToken('{');
    while (!m_scanner->CheckToken('}')) {
        m_scanner->MustGetToken(TK_Identifier);

        if (m_scanner->StringMatch("EnterText")) {
            parseDoomMapInfoMultiString(cluster.enter_text);
        } else if (m_scanner->StringMatch("ExitText")) {
            parseDoomMapInfoMultiString(cluster.exit_text);
        } else if (m_scanner->StringMatch("Music")) {
            SCAN_STRING(cluster.music);
        } else if (m_scanner->StringMatch("Flat")) {
            SCAN_STRING(cluster.flat);
        } else if (m_scanner->StringMatch("Pic")) {
            SCAN_STRING(cluster.pic);
        } else {
            skipValue();
        }
    }

    for (auto& old_cluster : clusters)
        if (old_cluster.id == cluster.id) {
            dsda_FreeCluster(old_cluster);
            old_cluster = cluster;
            return;
        }

    clusters.push_back(cluster);
}

static void dsda_FreeEpisode(DoomMapInfoEpisode& episode) {
    std::free(episode.map_lump);
    std::free(episode.name);
    std::free(episode.pic_name);
}

void MapInfoParser::parseDoomMapInfoEpisode(std::vector<DoomMapInfoEpisode>& episodes) {
    DoomMapInfoEpisode episode = {0};

    m_scanner->MustGetString();
    STR_DUP(episode.map_lump);

    if (episode.map_lump[0] == '&')
        m_scanner->ErrorF("Invalid episode map lump %s", episode.map_lump);

    m_scanner->MustGetToken('{');
    while (!m_scanner->CheckToken('}')) {
        m_scanner->MustGetToken(TK_Identifier);

        if (m_scanner->StringMatch("Name")) {
            SCAN_STRING(episode.name);
        } else if (m_scanner->StringMatch("PicName")) {
            SCAN_STRING(episode.pic_name);
        } else if (m_scanner->StringMatch("Key")) {
            m_scanner->MustGetToken('=');
            m_scanner->MustGetString();
            episode.key = tolower(m_scanner->string[0]);
        } else {
            skipValue();
        }
    }

    episodes.push_back(episode);
}

void MapInfoParser::parseDoomMapInfoIdentifier(DoomMapInfo& mapinfo) {
    m_scanner->MustGetToken(TK_Identifier);

    if (m_scanner->StringMatch("map")) {
        parseDoomMapInfoMap(mapinfo.m_maps);
    } else if (m_scanner->StringMatch("defaultmap")) {
        parseDoomMapInfoDefaultMap();
    } else if (m_scanner->StringMatch("adddefaultmap")) {
        parseDoomMapInfoAddDefaultMap();
    } else if (m_scanner->StringMatch("cluster")) {
        parseDoomMapInfoCluster(mapinfo.m_clusters);
    } else if (m_scanner->StringMatch("episode")) {
        parseDoomMapInfoEpisode(mapinfo.m_episodes);
    } else if (m_scanner->StringMatch("clearepisodes")) {
        for (auto& episode : mapinfo.m_episodes)
            dsda_FreeEpisode(episode);
        mapinfo.m_episodes.clear();
        mapinfo.episodes_cleared = true;
    } else if (m_scanner->StringMatch("skill")) {
        parseDoomMapInfoSkill(mapinfo.m_skills);
    } else if (m_scanner->StringMatch("clearskills")) {
        for (auto& skill : mapinfo.m_skills)
            dsda_FreeSkill(skill);
        mapinfo.m_skills.clear();
        mapinfo.skills_cleared = true;
    } else {
        skipValue();
    }
}

DoomMapInfo MapInfoParser::parseDoomMapInfo(const unsigned char* buffer, size_t length, DoomMapinfoErrorFunc err) {
    DoomMapInfo doom_mapinfo;
    m_scanner = std::make_unique<Scanner>((const char*)buffer, length);

    m_scanner->SetErrorCallback(err);

    static bool inited = false;
    if (!inited) {
        initDefaultMap();
        inited = true;
    }

    while (m_scanner->TokensLeft())
        parseDoomMapInfoIdentifier(doom_mapinfo);

    doom_mapinfo.loaded = true;

    return doom_mapinfo;
}

}