#pragma once

#include "doom/info.hpp"

class GUIRenderer;

namespace doom {

class Game;
class State;

//
// Final DOOM 2 animation
// Casting by id Software.
//   in order of appearance
//
struct CastInfo {
    const char** name; // CPhipps - const**
    MobjType type;
};

class FinaleScreen {
public:
    FinaleScreen(Game* game);

    void start();
    void tick();
    void draw(GUIRenderer& renderer);

    bool doomTicker();
    bool uTicker();

    void doomDrawer(GUIRenderer& renderer);
    void uDrawer(GUIRenderer& renderer);

private:
    void castDeath();
    void castTick();
    void checkForAccelerate();
    void startScroll(const char* right, const char* left, const char* music, bool loopMusic);
    void startCast(const char* background, const char* music, bool loopMusic);
    void startPostFinale();

    float getTextSpeed();

    bool showCast() const;

    void castDraw(GUIRenderer& renderer);
    void castPrint(GUIRenderer& renderer, std::string_view text);
    void bunnyScroll(GUIRenderer& renderer);
    void textWrite(GUIRenderer& renderer);

public:
    int finalestage = 0;
    int finalecount = 0;
    const char* finaletext = nullptr;
    const char* finaleflat = nullptr;
    const char* finalepatch = nullptr;
    const char* scrollpic1 = nullptr;
    const char* scrollpic2 = nullptr;

private:
    bool castdeath = false;
    int castnum = 0;
    int casttics = 0;
    State* caststate = nullptr;
    int castframes = 0;
    int castonmelee = 0;
    bool castattacking = false;
    const char* castbackground = nullptr;
    int midstage = 0, acceleratestage = 0;
    bool end_patches_exist = false;
    int laststage;
    int p1offset, p2width;
    const CastInfo* castorder;

private:
    Game* m_game = nullptr;
};

}