#pragma once

#include "doom/defs.hpp"
#include "gui_renderer.hpp"
#include "wm_types.hpp"

namespace doom {
class PlayerInfo;
class Player;
class Game;
};

constexpr int ST_HEIGHT = 32;
constexpr int ST_WIDTH = 320;
constexpr int ST_Y = (200 - ST_HEIGHT);

// Palette indices.
// For damage/bonus red-/gold-shifts
constexpr int STARTREDPALS = 1;
constexpr int STARTBONUSPALS = 9;
constexpr int NUMREDPALS = 8;
constexpr int NUMBONUSPALS = 4;
// Radiation suit, green shift.
constexpr int RADIATIONPAL = 13;

// Location of status bar
constexpr int ST_X = 0;
constexpr int ST_X2 = 104;

// proff 08/18/98: Changed for high-res
constexpr int ST_FX = (ST_X + 143);
constexpr int ST_FY = (ST_Y + 1);
//constexpr int ST_FX =                   143;
//constexpr int ST_FY =                   169;

// Number of status faces.
constexpr int ST_NUMPAINFACES = 5;
constexpr int ST_NUMSTRAIGHTFACES = 3;
constexpr int ST_NUMTURNFACES = 2;
constexpr int ST_NUMSPECIALFACES = 3;

constexpr int ST_FACESTRIDE = (ST_NUMSTRAIGHTFACES + ST_NUMTURNFACES + ST_NUMSPECIALFACES);

constexpr int ST_NUMEXTRAFACES = 2;

constexpr int ST_NUMFACES = (ST_FACESTRIDE * ST_NUMPAINFACES + ST_NUMEXTRAFACES);

constexpr int ST_TURNOFFSET = (ST_NUMSTRAIGHTFACES);
constexpr int ST_OUCHOFFSET = (ST_TURNOFFSET + ST_NUMTURNFACES);
constexpr int ST_EVILGRINOFFSET = (ST_OUCHOFFSET + 1);
constexpr int ST_RAMPAGEOFFSET = (ST_EVILGRINOFFSET + 1);
constexpr int ST_GODFACE = (ST_NUMPAINFACES * ST_FACESTRIDE);
constexpr int ST_DEADFACE = (ST_GODFACE + 1);

// proff 08/18/98: Changed for high-res
constexpr int ST_FACESX = (ST_X + 143);
constexpr int ST_FACESY = (ST_Y);
//constexpr int ST_FACESX =               143;
//constexpr int ST_FACESY =               168;

constexpr int ST_EVILGRINCOUNT = (2 * doom::TICRATE);
constexpr int ST_STRAIGHTFACECOUNT = (doom::TICRATE / 2);
constexpr int ST_TURNCOUNT = (1 * doom::TICRATE);
constexpr int ST_OUCHCOUNT = (1 * doom::TICRATE);
constexpr int ST_RAMPAGEDELAY = (2 * doom::TICRATE);

constexpr int ST_MUCHPAIN = 20;

// Location and size of statistics,
//  justified according to widget type.
// Problem is, within which space? STbar? Screen?
// Note: this could be read in by a lump.
//       Problem is, is the stuff rendered
//       into a buffer,
//       or into the frame buffer?
// I dunno, why don't you go and find out!!!  killough

// AMMO number pos.
constexpr int ST_AMMOWIDTH = 3;
// proff 08/18/98: Changed for high-res
constexpr int ST_AMMOX = (ST_X + 44);
constexpr int ST_AMMOY = (ST_Y + 3);
//constexpr int ST_AMMOX =                44;
//constexpr int ST_AMMOY =                171;

// HEALTH number pos.
constexpr int ST_HEALTHWIDTH = 3;
// proff 08/18/98: Changed for high-res
constexpr int ST_HEALTHX = (ST_X + 90);
constexpr int ST_HEALTHY = (ST_Y + 3);
//constexpr int ST_HEALTHX =              90;
//constexpr int ST_HEALTHY =              171;

// Weapon pos.
// proff 08/18/98: Changed for high-res
constexpr int ST_ARMSX = (ST_X + 111);
constexpr int ST_ARMSY = (ST_Y + 4);
constexpr int ST_ARMSBGX = (ST_X + 104);
constexpr int ST_ARMSBGY = (ST_Y);
//constexpr int ST_ARMSX =                111;
//constexpr int ST_ARMSY =                172;
//constexpr int ST_ARMSBGX =              104;
//constexpr int ST_ARMSBGY =              168;
constexpr int ST_ARMSXSPACE = 12;
constexpr int ST_ARMSYSPACE = 10;

// Frags pos.
// proff 08/18/98: Changed for high-res
constexpr int ST_FRAGSX = (ST_X + 138);
constexpr int ST_FRAGSY = (ST_Y + 3);
//constexpr int ST_FRAGSX =               138;
//constexpr int ST_FRAGSY =               171;
constexpr int ST_FRAGSWIDTH = 2;

// ARMOR number pos.
constexpr int ST_ARMORWIDTH = 3;
// proff 08/18/98: Changed for high-res
constexpr int ST_ARMORX = (ST_X + 221);
constexpr int ST_ARMORY = (ST_Y + 3);
//constexpr int ST_ARMORX =               221;
//constexpr int ST_ARMORY =               171;
// Key icon positions.

constexpr int ST_KEY0WIDTH = 8;
constexpr int ST_KEY0HEIGHT = 5;
// proff 08/18/98: Changed for high-res
constexpr int ST_KEY0X = (ST_X + 239);
constexpr int ST_KEY0Y = (ST_Y + 3);
//constexpr int ST_KEY0X =                239;
//constexpr int ST_KEY0Y =                171;
constexpr int ST_KEY1WIDTH = ST_KEY0WIDTH;
// proff 08/18/98: Changed for high-res
constexpr int ST_KEY1X = (ST_X + 239);
constexpr int ST_KEY1Y = (ST_Y + 13);
//constexpr int ST_KEY1X =                239;
//constexpr int ST_KEY1Y =                181;
constexpr int ST_KEY2WIDTH = ST_KEY0WIDTH;
// proff 08/18/98: Changed for high-res
constexpr int ST_KEY2X = (ST_X + 239);
constexpr int ST_KEY2Y = (ST_Y + 23);
//constexpr int ST_KEY2X =                239;
//constexpr int ST_KEY2Y =                191;

// Ammunition counter.
constexpr int ST_AMMO0WIDTH = 3;
constexpr int ST_AMMO0HEIGHT = 6;
// proff 08/18/98: Changed for high-res
constexpr int ST_AMMO0X = (ST_X + 288);
constexpr int ST_AMMO0Y = (ST_Y + 5);
//constexpr int ST_AMMO0X =               288;
//constexpr int ST_AMMO0Y =               173;
constexpr int ST_AMMO1WIDTH = ST_AMMO0WIDTH;
// proff 08/18/98: Changed for high-res
constexpr int ST_AMMO1X = (ST_X + 288);
constexpr int ST_AMMO1Y = (ST_Y + 11);
//constexpr int ST_AMMO1X =               288;
//constexpr int ST_AMMO1Y =               179;
constexpr int ST_AMMO2WIDTH = ST_AMMO0WIDTH;
// proff 08/18/98: Changed for high-res
constexpr int ST_AMMO2X = (ST_X + 288);
constexpr int ST_AMMO2Y = (ST_Y + 23);
//constexpr int ST_AMMO2X =               288;
//constexpr int ST_AMMO2Y =               191;
constexpr int ST_AMMO3WIDTH = ST_AMMO0WIDTH;
// proff 08/18/98: Changed for high-res
constexpr int ST_AMMO3X = (ST_X + 288);
constexpr int ST_AMMO3Y = (ST_Y + 17);
//constexpr int ST_AMMO3X =               288;
//constexpr int ST_AMMO3Y =               185;

// Indicate maximum ammunition.
// Only needed because backpack exists.
constexpr int ST_MAXAMMO0WIDTH = 3;
constexpr int ST_MAXAMMO0HEIGHT = 5;
// proff 08/18/98: Changed for high-res
constexpr int ST_MAXAMMO0X = (ST_X + 314);
constexpr int ST_MAXAMMO0Y = (ST_Y + 5);
//constexpr int ST_MAXAMMO0X =            314;
//constexpr int ST_MAXAMMO0Y =            173;
constexpr int ST_MAXAMMO1WIDTH = ST_MAXAMMO0WIDTH;
// proff 08/18/98: Changed for high-res
constexpr int ST_MAXAMMO1X = (ST_X + 314);
constexpr int ST_MAXAMMO1Y = (ST_Y + 11);
//constexpr int ST_MAXAMMO1X =            314;
//constexpr int ST_MAXAMMO1Y =            179;
constexpr int ST_MAXAMMO2WIDTH = ST_MAXAMMO0WIDTH;
// proff 08/18/98: Changed for high-res
constexpr int ST_MAXAMMO2X = (ST_X + 314);
constexpr int ST_MAXAMMO2Y = (ST_Y + 23);
//constexpr int ST_MAXAMMO2X =            314;
//constexpr int ST_MAXAMMO2Y =            191;
constexpr int ST_MAXAMMO3WIDTH = ST_MAXAMMO0WIDTH;
// proff 08/18/98: Changed for high-res
constexpr int ST_MAXAMMO3X = (ST_X + 314);
constexpr int ST_MAXAMMO3Y = (ST_Y + 17);
//constexpr int ST_MAXAMMO3X =            314;
//constexpr int ST_MAXAMMO3Y =            185;

//
// Background and foreground screen numbers
//
#define BG 4
#define FG 0

//
// Typedefs of widgets
//

// Number widget

struct StNumber {
    StNumber() = default;
    StNumber(int x, int y, std::span<LumpTexture> p, int* num, bool* on, int width)
        : x(x)
        , y(y)
        , oldnum(0)
        , width(width)
        , num(num)
        , on(on)
        , m_patches(p) {}

    // upper right-hand corner
    //  of the number (right-justified)
    int x = 0;
    int y = 0;

    // max # of digits in number
    int width = 0;

    // last number value
    int oldnum = 0;

    // pointer to current value
    int* num = nullptr;

    // pointer to dboolean stating
    //  whether to update number
    bool* on = nullptr;

    // list of patches for 0-9
    std::span<LumpTexture> m_patches;

    // user data
    int data = 0;
};

// Percent widget ("child" of number widget,
//  or, more precisely, contains a number widget.)
struct StPercent : StNumber {
    StPercent() = default;
    StPercent(int x, int y, std::span<LumpTexture> p, int* num, bool* on, LumpTexture* percent)
        : StNumber(x, y, p, num, on, 3)
        , m_percent(percent) {}

    // percent sign graphic
    LumpTexture* m_percent = nullptr;
};

// Multiple Icon widget
struct StMultiIcon {
    StMultiIcon() = default;
    StMultiIcon(int x, int y, std::span<LumpTexture> il, int* inum, bool* on)
        : x(x)
        , y(y)
        , oldinum(-1)
        , inum(inum)
        , on(on)
        , m_patches(il) {}

    // center-justified location of icons
    int x = 0;
    int y = 0;

    // last icon number
    int oldinum = 0;

    // pointer to current icon
    int* inum = nullptr;

    // pointer to dboolean stating
    //  whether to update icon
    bool* on = nullptr;

    // list of icons
    std::span<LumpTexture> m_patches;

    // user data
    int data = 0;
};

class StatusBar {
public:
    StatusBar(GUIRenderer& guiRenderer, doom::Game* game);

    void start();
    void update();
    void draw();
    
    void setScaledWidth();

private:
    void loadTextColors();

    void createWidgets();

    void drawNum(StNumber& n, int cm, bool refresh);
    void drawPercent(StPercent& p, int cm, bool refresh);
    void drawMultiIcon(StMultiIcon& m, bool refresh);

    void updateWidgets();
    void updateFaceWidget();
    void drawWidgets(bool refresh);
    void refreshBackground();

    int calcPainOffset();
    int healthColor(int health);

    doom::Player* getPlayer();

private:
    std::array<LumpTexture, 10> m_tallnum;
    LumpTexture m_tallPercent;
    std::array<LumpTexture, 10> m_shortnum;
    std::array<LumpTexture, doom::DOOM_NUMCARDS + 3> m_keys;
    std::array<LumpTexture, ST_NUMFACES> m_faces;
    LumpTexture m_faceBack;
    LumpTexture m_background;
    LumpTexture m_greenRock;
    LumpTexture m_border;
    LumpTexture m_armsBg;
    std::array<std::array<LumpTexture, 2>, 6> m_arms;
    int m_crHealthBad = 0;
    int m_crHealthWarning = 0;
    int m_crHealthOk = 0;
    int m_crHealthSuper = 0;
    int m_crArmorZero = 0;
    int m_crArmorOne = 0;
    int m_crArmorTwo = 0;
    int m_crAmmoBad = 0;
    int m_crAmmoWarning = 0;
    int m_crAmmoOk = 0;
    int m_crAmmoFull = 0;
    int m_scaledWidth = 0;
    int m_scaledOffsetX = 0;

    StNumber m_ready;

    // in deathmatch only, summary of frags stats
    StNumber m_frags;

    // health widget
    StPercent m_health;

    // weapon ownership widgets
    StMultiIcon m_wArms[6];

    // face status widget
    StMultiIcon m_wFaces;

    // keycard widgets
    StMultiIcon m_wKeyBoxes[3];

    // armor widget
    StPercent m_armor;

    // ammo widgets
    StNumber m_ammo[4];

    // max ammo widgets
    StNumber m_maxammo[4];

    // number of frags so far in deathmatch
    int m_fragsCount = 0;

    // used to use appopriately pained face
    int m_stOldHealth = -1;

    // used for evil grin
    int m_oldWeaponsOwned[doom::NUMWEAPONS]{false};

    // count until face changes
    int m_faceCount = 0;

    // holds key-type for each key box on bar
    int m_keyBoxes[3]{};

    // a random number per tick
    int m_randomNumber;

    bool m_firstTime = false;
    doom::PlayerInfo* m_playerInfo = nullptr;
    unsigned int m_clock = 0;

    // whether left-side main status bar is active
    bool m_statusBarOn;

    // !deathmatch
    bool m_notDeathmatch;

    // !deathmatch && st_statusbaron
    bool m_armsOn;

    // !deathmatch
    bool m_fragsOn;

    int m_stFaceIndex = 0, m_faceIndex = 0;
    int m_palette = 0;

    int m_lastCalc;
    int m_oldHealth = 0;

    int m_lastAttackDown = -1;
    int m_priority = 0;

    GUIRenderer& m_guiRenderer;
    doom::Game* m_game = nullptr;
};