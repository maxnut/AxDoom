#include "strings.hpp"
#include "doom/type.hpp"

namespace doom {

static const char* debug_quit_msg = "THIS IS NO MESSAGE!\nPage intentionally left blank.";

// killough 1/18/98: remove hardcoded limit, add const:
const char** endmsg[] = {
    // DOOM1
    &s_QUITMSG,
    &s_QUITMSG1, // "please don't leave, there's more\ndemons to toast!",
    &s_QUITMSG2, // "let's beat it -- this is turning\ninto a bloodbath!",
    &s_QUITMSG3, // "i wouldn't leave if i were you.\ndos is much worse.",
    &s_QUITMSG4, // "you're trying to say you like dos\nbetter than me, right?",
    &s_QUITMSG5, // "don't leave yet -- there's a\ndemon around that corner!",
    &s_QUITMSG6, // "ya know, next time you come in here\ni'm gonna toast ya.",
    &s_QUITMSG7, // "go ahead and leave. see if i care.",  // 1/15/98 killough

    // QuitDOOM II messages
    &s_QUITMSG8, // "you want to quit?\nthen, thou hast lost an eighth!",
    &s_QUITMSG9, // "don't go now, there's a \ndimensional shambler waiting\nat the dos prompt!",
    &s_QUITMSG10, // "get outta here and go back\nto your boring programs.",
    &s_QUITMSG11, // "if i were your boss, i'd \n deathmatch ya in a minute!",
    &s_QUITMSG12, // "look, bud. you leave now\nand you forfeit your body count!",
    &s_QUITMSG13, // "just leave. when you come\nback, i'll be waiting with a bat.",
    &s_QUITMSG14, // "you're lucky i don't smack\nyou for thinking about leaving.",  // 1/15/98 killough

    // FinalDOOM?

    // Internal debug. Different style, too.
    &debug_quit_msg, // 1/15/98 killough
};

// killough 1/18/98: remove hardcoded limit and replace with var (silly hack):
const size_t NUM_QUITMESSAGES = sizeof(endmsg) / sizeof(*endmsg) - 1;

const char* s_PRESSKEY = PRESSKEY;
const char* s_PRESSYN = PRESSYN;
const char* s_QUITMSG = QUITMSG;
const char* s_QUITMSG1 = QUITMSG1;
const char* s_QUITMSG2 = QUITMSG2;
const char* s_QUITMSG3 = QUITMSG3;
const char* s_QUITMSG4 = QUITMSG4;
const char* s_QUITMSG5 = QUITMSG5;
const char* s_QUITMSG6 = QUITMSG6;
const char* s_QUITMSG7 = QUITMSG7;
const char* s_QUITMSG8 = QUITMSG8;
const char* s_QUITMSG9 = QUITMSG9;
const char* s_QUITMSG10 = QUITMSG10;
const char* s_QUITMSG11 = QUITMSG11;
const char* s_QUITMSG12 = QUITMSG12;
const char* s_QUITMSG13 = QUITMSG13;
const char* s_QUITMSG14 = QUITMSG14;
const char* s_QSAVESPOT = QSAVESPOT; // PRESSKEY;
const char* s_SAVEDEAD = SAVEDEAD; // PRESSKEY; // remove duplicate y/n
const char* s_NEWGAME = NEWGAME; // PRESSKEY;
const char* s_RESTARTLEVEL = RESTARTLEVEL; // PRESSYN;
const char* s_NIGHTMARE = NIGHTMARE; // PRESSYN;
const char* s_SWSTRING = SWSTRING; // PRESSKEY;
const char* s_MSGOFF = MSGOFF;
const char* s_MSGON = MSGON;
const char* s_NETEND = NETEND; // PRESSKEY;
const char* s_ENDGAME = ENDGAME; // PRESSYN; // killough 4/4/98: end
const char* s_DOSY = DOSY;
const char* s_DETAILHI = DETAILHI;
const char* s_DETAILLO = DETAILLO;
const char* s_GAMMALVL0 = GAMMALVL0;
const char* s_GAMMALVL1 = GAMMALVL1;
const char* s_GAMMALVL2 = GAMMALVL2;
const char* s_GAMMALVL3 = GAMMALVL3;
const char* s_GAMMALVL4 = GAMMALVL4;
const char* s_EMPTYSTRING = EMPTYSTRING;
const char* s_GOTARMOR = GOTARMOR;
const char* s_GOTMEGA = GOTMEGA;
const char* s_GOTHTHBONUS = GOTHTHBONUS;
const char* s_GOTARMBONUS = GOTARMBONUS;
const char* s_GOTSTIM = GOTSTIM;
const char* s_GOTMEDINEED = GOTMEDINEED;
const char* s_GOTMEDIKIT = GOTMEDIKIT;
const char* s_GOTSUPER = GOTSUPER;
const char* s_GOTBLUECARD = GOTBLUECARD;
const char* s_GOTYELWCARD = GOTYELWCARD;
const char* s_GOTREDCARD = GOTREDCARD;
const char* s_GOTBLUESKUL = GOTBLUESKUL;
const char* s_GOTYELWSKUL = GOTYELWSKUL;
const char* s_GOTREDSKULL = GOTREDSKULL;
const char* s_GOTINVUL = GOTINVUL;
const char* s_GOTBERSERK = GOTBERSERK;
const char* s_GOTINVIS = GOTINVIS;
const char* s_GOTSUIT = GOTSUIT;
const char* s_GOTMAP = GOTMAP;
const char* s_GOTVISOR = GOTVISOR;
const char* s_GOTMSPHERE = GOTMSPHERE;
const char* s_GOTCLIP = GOTCLIP;
const char* s_GOTCLIPBOX = GOTCLIPBOX;
const char* s_GOTROCKET = GOTROCKET;
const char* s_GOTROCKBOX = GOTROCKBOX;
const char* s_GOTCELL = GOTCELL;
const char* s_GOTCELLBOX = GOTCELLBOX;
const char* s_GOTSHELLS = GOTSHELLS;
const char* s_GOTSHELLBOX = GOTSHELLBOX;
const char* s_GOTBACKPACK = GOTBACKPACK;
const char* s_GOTBFG9000 = GOTBFG9000;
const char* s_GOTCHAINGUN = GOTCHAINGUN;
const char* s_GOTCHAINSAW = GOTCHAINSAW;
const char* s_GOTLAUNCHER = GOTLAUNCHER;
const char* s_GOTPLASMA = GOTPLASMA;
const char* s_GOTSHOTGUN = GOTSHOTGUN;
const char* s_GOTSHOTGUN2 = GOTSHOTGUN2;
const char* s_PD_BLUEO = PD_BLUEO;
const char* s_PD_REDO = PD_REDO;
const char* s_PD_YELLOWO = PD_YELLOWO;
const char* s_PD_BLUEK = PD_BLUEK;
const char* s_PD_REDK = PD_REDK;
const char* s_PD_YELLOWK = PD_YELLOWK;
const char* s_PD_BLUEC = PD_BLUEC;
const char* s_PD_REDC = PD_REDC;
const char* s_PD_YELLOWC = PD_YELLOWC;
const char* s_PD_BLUES = PD_BLUES;
const char* s_PD_REDS = PD_REDS;
const char* s_PD_YELLOWS = PD_YELLOWS;
const char* s_PD_ANY = PD_ANY;
const char* s_PD_ALL3 = PD_ALL3;
const char* s_PD_ALL6 = PD_ALL6;
const char* s_GGSAVED = GGSAVED;
const char* s_HUSTR_MSGU = HUSTR_MSGU;
const char* s_HUSTR_E1M1 = HUSTR_E1M1;
const char* s_HUSTR_E1M2 = HUSTR_E1M2;
const char* s_HUSTR_E1M3 = HUSTR_E1M3;
const char* s_HUSTR_E1M4 = HUSTR_E1M4;
const char* s_HUSTR_E1M5 = HUSTR_E1M5;
const char* s_HUSTR_E1M6 = HUSTR_E1M6;
const char* s_HUSTR_E1M7 = HUSTR_E1M7;
const char* s_HUSTR_E1M8 = HUSTR_E1M8;
const char* s_HUSTR_E1M9 = HUSTR_E1M9;
const char* s_HUSTR_E2M1 = HUSTR_E2M1;
const char* s_HUSTR_E2M2 = HUSTR_E2M2;
const char* s_HUSTR_E2M3 = HUSTR_E2M3;
const char* s_HUSTR_E2M4 = HUSTR_E2M4;
const char* s_HUSTR_E2M5 = HUSTR_E2M5;
const char* s_HUSTR_E2M6 = HUSTR_E2M6;
const char* s_HUSTR_E2M7 = HUSTR_E2M7;
const char* s_HUSTR_E2M8 = HUSTR_E2M8;
const char* s_HUSTR_E2M9 = HUSTR_E2M9;
const char* s_HUSTR_E3M1 = HUSTR_E3M1;
const char* s_HUSTR_E3M2 = HUSTR_E3M2;
const char* s_HUSTR_E3M3 = HUSTR_E3M3;
const char* s_HUSTR_E3M4 = HUSTR_E3M4;
const char* s_HUSTR_E3M5 = HUSTR_E3M5;
const char* s_HUSTR_E3M6 = HUSTR_E3M6;
const char* s_HUSTR_E3M7 = HUSTR_E3M7;
const char* s_HUSTR_E3M8 = HUSTR_E3M8;
const char* s_HUSTR_E3M9 = HUSTR_E3M9;
const char* s_HUSTR_E4M1 = HUSTR_E4M1;
const char* s_HUSTR_E4M2 = HUSTR_E4M2;
const char* s_HUSTR_E4M3 = HUSTR_E4M3;
const char* s_HUSTR_E4M4 = HUSTR_E4M4;
const char* s_HUSTR_E4M5 = HUSTR_E4M5;
const char* s_HUSTR_E4M6 = HUSTR_E4M6;
const char* s_HUSTR_E4M7 = HUSTR_E4M7;
const char* s_HUSTR_E4M8 = HUSTR_E4M8;
const char* s_HUSTR_E4M9 = HUSTR_E4M9;
const char* s_HUSTR_1 = HUSTR_1;
const char* s_HUSTR_2 = HUSTR_2;
const char* s_HUSTR_3 = HUSTR_3;
const char* s_HUSTR_4 = HUSTR_4;
const char* s_HUSTR_5 = HUSTR_5;
const char* s_HUSTR_6 = HUSTR_6;
const char* s_HUSTR_7 = HUSTR_7;
const char* s_HUSTR_8 = HUSTR_8;
const char* s_HUSTR_9 = HUSTR_9;
const char* s_HUSTR_10 = HUSTR_10;
const char* s_HUSTR_11 = HUSTR_11;
const char* s_HUSTR_12 = HUSTR_12;
const char* s_HUSTR_13 = HUSTR_13;
const char* s_HUSTR_14 = HUSTR_14;
const char* s_HUSTR_15 = HUSTR_15;
const char* s_HUSTR_16 = HUSTR_16;
const char* s_HUSTR_17 = HUSTR_17;
const char* s_HUSTR_18 = HUSTR_18;
const char* s_HUSTR_19 = HUSTR_19;
const char* s_HUSTR_20 = HUSTR_20;
const char* s_HUSTR_21 = HUSTR_21;
const char* s_HUSTR_22 = HUSTR_22;
const char* s_HUSTR_23 = HUSTR_23;
const char* s_HUSTR_24 = HUSTR_24;
const char* s_HUSTR_25 = HUSTR_25;
const char* s_HUSTR_26 = HUSTR_26;
const char* s_HUSTR_27 = HUSTR_27;
const char* s_HUSTR_28 = HUSTR_28;
const char* s_HUSTR_29 = HUSTR_29;
const char* s_HUSTR_30 = HUSTR_30;
const char* s_HUSTR_31 = HUSTR_31;
const char* s_HUSTR_32 = HUSTR_32;
const char* s_HUSTR_33 = HUSTR_33;
const char* s_PHUSTR_1 = PHUSTR_1;
const char* s_PHUSTR_2 = PHUSTR_2;
const char* s_PHUSTR_3 = PHUSTR_3;
const char* s_PHUSTR_4 = PHUSTR_4;
const char* s_PHUSTR_5 = PHUSTR_5;
const char* s_PHUSTR_6 = PHUSTR_6;
const char* s_PHUSTR_7 = PHUSTR_7;
const char* s_PHUSTR_8 = PHUSTR_8;
const char* s_PHUSTR_9 = PHUSTR_9;
const char* s_PHUSTR_10 = PHUSTR_10;
const char* s_PHUSTR_11 = PHUSTR_11;
const char* s_PHUSTR_12 = PHUSTR_12;
const char* s_PHUSTR_13 = PHUSTR_13;
const char* s_PHUSTR_14 = PHUSTR_14;
const char* s_PHUSTR_15 = PHUSTR_15;
const char* s_PHUSTR_16 = PHUSTR_16;
const char* s_PHUSTR_17 = PHUSTR_17;
const char* s_PHUSTR_18 = PHUSTR_18;
const char* s_PHUSTR_19 = PHUSTR_19;
const char* s_PHUSTR_20 = PHUSTR_20;
const char* s_PHUSTR_21 = PHUSTR_21;
const char* s_PHUSTR_22 = PHUSTR_22;
const char* s_PHUSTR_23 = PHUSTR_23;
const char* s_PHUSTR_24 = PHUSTR_24;
const char* s_PHUSTR_25 = PHUSTR_25;
const char* s_PHUSTR_26 = PHUSTR_26;
const char* s_PHUSTR_27 = PHUSTR_27;
const char* s_PHUSTR_28 = PHUSTR_28;
const char* s_PHUSTR_29 = PHUSTR_29;
const char* s_PHUSTR_30 = PHUSTR_30;
const char* s_PHUSTR_31 = PHUSTR_31;
const char* s_PHUSTR_32 = PHUSTR_32;
const char* s_THUSTR_1 = THUSTR_1;
const char* s_THUSTR_2 = THUSTR_2;
const char* s_THUSTR_3 = THUSTR_3;
const char* s_THUSTR_4 = THUSTR_4;
const char* s_THUSTR_5 = THUSTR_5;
const char* s_THUSTR_6 = THUSTR_6;
const char* s_THUSTR_7 = THUSTR_7;
const char* s_THUSTR_8 = THUSTR_8;
const char* s_THUSTR_9 = THUSTR_9;
const char* s_THUSTR_10 = THUSTR_10;
const char* s_THUSTR_11 = THUSTR_11;
const char* s_THUSTR_12 = THUSTR_12;
const char* s_THUSTR_13 = THUSTR_13;
const char* s_THUSTR_14 = THUSTR_14;
const char* s_THUSTR_15 = THUSTR_15;
const char* s_THUSTR_16 = THUSTR_16;
const char* s_THUSTR_17 = THUSTR_17;
const char* s_THUSTR_18 = THUSTR_18;
const char* s_THUSTR_19 = THUSTR_19;
const char* s_THUSTR_20 = THUSTR_20;
const char* s_THUSTR_21 = THUSTR_21;
const char* s_THUSTR_22 = THUSTR_22;
const char* s_THUSTR_23 = THUSTR_23;
const char* s_THUSTR_24 = THUSTR_24;
const char* s_THUSTR_25 = THUSTR_25;
const char* s_THUSTR_26 = THUSTR_26;
const char* s_THUSTR_27 = THUSTR_27;
const char* s_THUSTR_28 = THUSTR_28;
const char* s_THUSTR_29 = THUSTR_29;
const char* s_THUSTR_30 = THUSTR_30;
const char* s_THUSTR_31 = THUSTR_31;
const char* s_THUSTR_32 = THUSTR_32;
const char* s_AMSTR_FOLLOWON = AMSTR_FOLLOWON;
const char* s_AMSTR_FOLLOWOFF = AMSTR_FOLLOWOFF;
const char* s_AMSTR_GRIDON = AMSTR_GRIDON;
const char* s_AMSTR_GRIDOFF = AMSTR_GRIDOFF;
const char* s_AMSTR_MARKEDSPOT = AMSTR_MARKEDSPOT;
const char* s_AMSTR_MARKSCLEARED = AMSTR_MARKSCLEARED;
// CPhipps - automap rotate & overlay
const char* s_AMSTR_ROTATEON = AMSTR_ROTATEON;
const char* s_AMSTR_ROTATEOFF = AMSTR_ROTATEOFF;
const char* s_AMSTR_OVERLAYON = AMSTR_OVERLAYON;
const char* s_AMSTR_OVERLAYOFF = AMSTR_OVERLAYOFF;
// e6y: textured automap
const char* s_AMSTR_TEXTUREDON = AMSTR_TEXTUREDON;
const char* s_AMSTR_TEXTUREDOFF = AMSTR_TEXTUREDOFF;

const char* s_STSTR_MUS = STSTR_MUS;
const char* s_STSTR_NOMUS = STSTR_NOMUS;
const char* s_STSTR_DQDON = STSTR_DQDON;
const char* s_STSTR_DQDOFF = STSTR_DQDOFF;
const char* s_STSTR_KFAADDED = STSTR_KFAADDED;
const char* s_STSTR_FAADDED = STSTR_FAADDED;
const char* s_STSTR_NCON = STSTR_NCON;
const char* s_STSTR_NCOFF = STSTR_NCOFF;
const char* s_STSTR_BEHOLD = STSTR_BEHOLD;
const char* s_STSTR_BEHOLDX = STSTR_BEHOLDX;
const char* s_STSTR_CHOPPERS = STSTR_CHOPPERS;
const char* s_STSTR_CLEV = STSTR_CLEV;
const char* s_STSTR_COMPON = STSTR_COMPON;
const char* s_STSTR_COMPOFF = STSTR_COMPOFF;
const char* s_E1TEXT = E1TEXT;
const char* s_E2TEXT = E2TEXT;
const char* s_E3TEXT = E3TEXT;
const char* s_E4TEXT = E4TEXT;
const char* s_C1TEXT = C1TEXT;
const char* s_C2TEXT = C2TEXT;
const char* s_C3TEXT = C3TEXT;
const char* s_C4TEXT = C4TEXT;
const char* s_C5TEXT = C5TEXT;
const char* s_C6TEXT = C6TEXT;
const char* s_P1TEXT = P1TEXT;
const char* s_P2TEXT = P2TEXT;
const char* s_P3TEXT = P3TEXT;
const char* s_P4TEXT = P4TEXT;
const char* s_P5TEXT = P5TEXT;
const char* s_P6TEXT = P6TEXT;
const char* s_T1TEXT = T1TEXT;
const char* s_T2TEXT = T2TEXT;
const char* s_T3TEXT = T3TEXT;
const char* s_T4TEXT = T4TEXT;
const char* s_T5TEXT = T5TEXT;
const char* s_T6TEXT = T6TEXT;
const char* s_CC_ZOMBIE = CC_ZOMBIE;
const char* s_CC_SHOTGUN = CC_SHOTGUN;
const char* s_CC_HEAVY = CC_HEAVY;
const char* s_CC_IMP = CC_IMP;
const char* s_CC_DEMON = CC_DEMON;
const char* s_CC_LOST = CC_LOST;
const char* s_CC_CACO = CC_CACO;
const char* s_CC_HELL = CC_HELL;
const char* s_CC_BARON = CC_BARON;
const char* s_CC_ARACH = CC_ARACH;
const char* s_CC_PAIN = CC_PAIN;
const char* s_CC_REVEN = CC_REVEN;
const char* s_CC_MANCU = CC_MANCU;
const char* s_CC_ARCH = CC_ARCH;
const char* s_CC_SPIDER = CC_SPIDER;
const char* s_CC_CYBER = CC_CYBER;
const char* s_CC_HERO = CC_HERO;
// Ty 03/30/98 - new substitutions for background textures
//               during int screens
const char* bgflatE1 = "FLOOR4_8"; // end of DOOM Episode 1
const char* bgflatE2 = "SFLR6_1"; // end of DOOM Episode 2
const char* bgflatE3 = "MFLR8_4"; // end of DOOM Episode 3
const char* bgflatE4 = "MFLR8_3"; // end of DOOM Episode 4
const char* bgflat06 = "SLIME16"; // DOOM2 after MAP06
const char* bgflat11 = "RROCK14"; // DOOM2 after MAP11
const char* bgflat20 = "RROCK07"; // DOOM2 after MAP20
const char* bgflat30 = "RROCK17"; // DOOM2 after MAP30
const char* bgflat15 = "RROCK13"; // DOOM2 going MAP15 to MAP31
const char* bgflat31 = "RROCK19"; // DOOM2 going MAP31 to MAP32
const char* bgcastcall = "BOSSBACK"; // Panel behind cast call

const char* comp_lev_str[MAX_COMPATIBILITY_LEVEL] = {"Doom v1.2",
                                                     "Doom v1.666",
                                                     "Doom/Doom2 v1.9",
                                                     "Ultimate Doom/Doom95",
                                                     "Final Doom",
                                                     "early DosDoom",
                                                     "TASDoom",
                                                     "\"boom compatibility\"",
                                                     "boom v2.01",
                                                     "boom v2.02",
                                                     "lxdoom v1.3.2+",
                                                     "MBF",
                                                     "PrBoom 2.03beta",
                                                     "PrBoom v2.1.0-2.1.1",
                                                     "PrBoom v2.1.2-v2.2.6",
                                                     "PrBoom v2.3.x",
                                                     "PrBoom 2.4.0",
                                                     "Current PrBoom",
                                                     "",
                                                     "",
                                                     "",
                                                     "MBF21"};

const char* hexen_skill_fighter[5] = {"SQUIRE", "KNIGHT", "WARRIOR", "BERSERKER", "TITAN"};
const char* hexen_skill_cleric[5] = {"ALTAR BOY", "ACOLYTE", "PRIEST", "CARDINAL", "POPE"};
const char* hexen_skill_mage[5] = {"APPRENTICE", "ENCHANTER", "SORCERER", "WARLOCK", "ARCHIMAGE"};

const char* deh_newlevel = "NEWLEVEL"; // CPhipps - const

// DOOM shareware/registered/retail (Ultimate) names.
// CPhipps - const**const
const char** const mapnames[] = {&s_HUSTR_E1M1, &s_HUSTR_E1M2, &s_HUSTR_E1M3, &s_HUSTR_E1M4, &s_HUSTR_E1M5,
                                 &s_HUSTR_E1M6, &s_HUSTR_E1M7, &s_HUSTR_E1M8, &s_HUSTR_E1M9,

                                 &s_HUSTR_E2M1, &s_HUSTR_E2M2, &s_HUSTR_E2M3, &s_HUSTR_E2M4, &s_HUSTR_E2M5,
                                 &s_HUSTR_E2M6, &s_HUSTR_E2M7, &s_HUSTR_E2M8, &s_HUSTR_E2M9,

                                 &s_HUSTR_E3M1, &s_HUSTR_E3M2, &s_HUSTR_E3M3, &s_HUSTR_E3M4, &s_HUSTR_E3M5,
                                 &s_HUSTR_E3M6, &s_HUSTR_E3M7, &s_HUSTR_E3M8, &s_HUSTR_E3M9,

                                 &s_HUSTR_E4M1, &s_HUSTR_E4M2, &s_HUSTR_E4M3, &s_HUSTR_E4M4, &s_HUSTR_E4M5,
                                 &s_HUSTR_E4M6, &s_HUSTR_E4M7, &s_HUSTR_E4M8, &s_HUSTR_E4M9,

                                 &deh_newlevel, // spares?  Unused.
                                 &deh_newlevel, &deh_newlevel, &deh_newlevel, &deh_newlevel, &deh_newlevel,
                                 &deh_newlevel, &deh_newlevel, &deh_newlevel,

                                 &deh_newlevel, // spares?  Unused.
                                 &deh_newlevel, &deh_newlevel, &deh_newlevel, &deh_newlevel, &deh_newlevel,
                                 &deh_newlevel, &deh_newlevel, &deh_newlevel};

// CPhipps - const**const
const char** const mapnames2[] = // DOOM 2 map names.
    {
        &s_HUSTR_1,  &s_HUSTR_2,  &s_HUSTR_3,  &s_HUSTR_4,  &s_HUSTR_5,  &s_HUSTR_6,  &s_HUSTR_7,
        &s_HUSTR_8,  &s_HUSTR_9,  &s_HUSTR_10, &s_HUSTR_11,

        &s_HUSTR_12, &s_HUSTR_13, &s_HUSTR_14, &s_HUSTR_15, &s_HUSTR_16, &s_HUSTR_17, &s_HUSTR_18,
        &s_HUSTR_19, &s_HUSTR_20,

        &s_HUSTR_21, &s_HUSTR_22, &s_HUSTR_23, &s_HUSTR_24, &s_HUSTR_25, &s_HUSTR_26, &s_HUSTR_27,
        &s_HUSTR_28, &s_HUSTR_29, &s_HUSTR_30, &s_HUSTR_31, &s_HUSTR_32, &s_HUSTR_33,
};

// CPhipps - const**const
const char** const mapnamesp[] = // Plutonia WAD map names.
    {
        &s_PHUSTR_1,  &s_PHUSTR_2,  &s_PHUSTR_3,  &s_PHUSTR_4,  &s_PHUSTR_5,  &s_PHUSTR_6,
        &s_PHUSTR_7,  &s_PHUSTR_8,  &s_PHUSTR_9,  &s_PHUSTR_10, &s_PHUSTR_11,

        &s_PHUSTR_12, &s_PHUSTR_13, &s_PHUSTR_14, &s_PHUSTR_15, &s_PHUSTR_16, &s_PHUSTR_17,
        &s_PHUSTR_18, &s_PHUSTR_19, &s_PHUSTR_20,

        &s_PHUSTR_21, &s_PHUSTR_22, &s_PHUSTR_23, &s_PHUSTR_24, &s_PHUSTR_25, &s_PHUSTR_26,
        &s_PHUSTR_27, &s_PHUSTR_28, &s_PHUSTR_29, &s_PHUSTR_30, &s_PHUSTR_31, &s_PHUSTR_32,
};

// CPhipps - const**const
const char** const mapnamest[] = // TNT WAD map names.
    {
        &s_THUSTR_1,  &s_THUSTR_2,  &s_THUSTR_3,  &s_THUSTR_4,  &s_THUSTR_5,  &s_THUSTR_6,
        &s_THUSTR_7,  &s_THUSTR_8,  &s_THUSTR_9,  &s_THUSTR_10, &s_THUSTR_11,

        &s_THUSTR_12, &s_THUSTR_13, &s_THUSTR_14, &s_THUSTR_15, &s_THUSTR_16, &s_THUSTR_17,
        &s_THUSTR_18, &s_THUSTR_19, &s_THUSTR_20,

        &s_THUSTR_21, &s_THUSTR_22, &s_THUSTR_23, &s_THUSTR_24, &s_THUSTR_25, &s_THUSTR_26,
        &s_THUSTR_27, &s_THUSTR_28, &s_THUSTR_29, &s_THUSTR_30, &s_THUSTR_31, &s_THUSTR_32,
};

const char* LevelNames[] = {
    // EPISODE 1 - THE CITY OF THE DAMNED
    "E1M1:  THE DOCKS",
    "E1M2:  THE DUNGEONS",
    "E1M3:  THE GATEHOUSE",
    "E1M4:  THE GUARD TOWER",
    "E1M5:  THE CITADEL",
    "E1M6:  THE CATHEDRAL",
    "E1M7:  THE CRYPTS",
    "E1M8:  HELL'S MAW",
    "E1M9:  THE GRAVEYARD",
    // EPISODE 2 - HELL'S MAW
    "E2M1:  THE CRATER",
    "E2M2:  THE LAVA PITS",
    "E2M3:  THE RIVER OF FIRE",
    "E2M4:  THE ICE GROTTO",
    "E2M5:  THE CATACOMBS",
    "E2M6:  THE LABYRINTH",
    "E2M7:  THE GREAT HALL",
    "E2M8:  THE PORTALS OF CHAOS",
    "E2M9:  THE GLACIER",
    // EPISODE 3 - THE DOME OF D'SPARIL
    "E3M1:  THE STOREHOUSE",
    "E3M2:  THE CESSPOOL",
    "E3M3:  THE CONFLUENCE",
    "E3M4:  THE AZURE FORTRESS",
    "E3M5:  THE OPHIDIAN LAIR",
    "E3M6:  THE HALLS OF FEAR",
    "E3M7:  THE CHASM",
    "E3M8:  D'SPARIL'S KEEP",
    "E3M9:  THE AQUIFER",
    // EPISODE 4: THE OSSUARY
    "E4M1:  CATAFALQUE",
    "E4M2:  BLOCKHOUSE",
    "E4M3:  AMBULATORY",
    "E4M4:  SEPULCHER",
    "E4M5:  GREAT STAIR",
    "E4M6:  HALLS OF THE APOSTATE",
    "E4M7:  RAMPARTS OF PERDITION",
    "E4M8:  SHATTERED BRIDGE",
    "E4M9:  MAUSOLEUM",
    // EPISODE 5: THE STAGNANT DEMESNE
    "E5M1:  OCHRE CLIFFS",
    "E5M2:  RAPIDS",
    "E5M3:  QUAY",
    "E5M4:  COURTYARD",
    "E5M5:  HYDRATYR",
    "E5M6:  COLONNADE",
    "E5M7:  FOETID MANSE",
    "E5M8:  FIELD OF JUDGEMENT",
    "E5M9:  SKEIN OF D'SPARIL",
    // EPISODE 6: unnamed
    "E6M1:  UNKNOWN",
    "E6M2:  UNKNOWN",
    "E6M3:  UNKNOWN",
    "E6M4:  UNKNOWN",
    "E6M5:  UNKNOWN",
    "E6M6:  UNKNOWN",
    "E6M7:  UNKNOWN",
    "E6M8:  UNKNOWN",
    "E6M9:  UNKNOWN",
};

}