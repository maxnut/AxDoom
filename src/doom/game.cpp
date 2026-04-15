#include "game.hpp"
#include "doom/fixed.hpp"
#include "doom/info.hpp"

void Game::loadMap(const wad::Map& map) {
    m_map = Map(map);
}

DoomGame::DoomGame() {
    m_mobjInfo.reserve(DOOM_NUMMOBJTYPES);
    m_mobjTypeZero = DOOM_MT_ZERO;

    m_states = std::span<State>(g_doomStates);
    m_spritenames = std::span<const char*>(g_doomSpritenames);

    for(auto& doomInfo : g_doomMobjInfo) {
        m_mobjInfo.emplace_back(doomInfo);
    }

    m_mobjInfo[MT_WOLFSS].m_droppeditem    = MT_CLIP;
    m_mobjInfo[MT_POSSESSED].m_droppeditem = MT_CLIP;
    m_mobjInfo[MT_SHOTGUY].m_droppeditem   = MT_SHOTGUN;
    m_mobjInfo[MT_CHAINGUY].m_droppeditem  = MT_CHAINGUN;

    // m_mobjInfo[MT_VILE].m_flags2    = MF2_SHORTMRANGE | MF2_DMGIGNORED | MF2_NOTHRESHOLD;
    // m_mobjInfo[MT_CYBORG].m_flags2  = MF2_NORADIUSDMG | MF2_HIGHERMPROB | MF2_RANGEHALF |
    //                                 MF2_FULLVOLSOUNDS | MF2_E2M8BOSS | MF2_E4M6BOSS;
    // m_mobjInfo[MT_SPIDER].m_flags2  = MF2_NORADIUSDMG | MF2_RANGEHALF | MF2_FULLVOLSOUNDS |
    //                                 MF2_E3M8BOSS | MF2_E4M8BOSS;
    // m_mobjInfo[MT_SKULL].m_flags2   = MF2_RANGEHALF;
    // m_mobjInfo[MT_FATSO].m_flags2   = MF2_MAP07BOSS1;
    // m_mobjInfo[MT_BABY].m_flags2    = MF2_MAP07BOSS2;
    // m_mobjInfo[MT_BRUISER].m_flags2 = MF2_E1M8BOSS;
    // m_mobjInfo[MT_UNDEAD].m_flags2  = MF2_LONGMELEE | MF2_RANGEHALF;

    m_mobjInfo[MT_BRUISER].m_projectile_group = PG_BARON;
    m_mobjInfo[MT_KNIGHT].m_projectile_group = PG_BARON;

    m_mobjInfo[MT_BRUISERSHOT].m_altspeed = 20 * FRACUNIT;
    m_mobjInfo[MT_HEADSHOT].m_altspeed = 20 * FRACUNIT;
    m_mobjInfo[MT_TROOPSHOT].m_altspeed = 20 * FRACUNIT;

    for (size_t i = S_SARG_RUN1; i <= S_SARG_PAIN2; ++i) {
        m_states[i].m_flags |= STATEF_SKILL5FAST;
    }
}