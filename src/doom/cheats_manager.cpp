#include "cheats_manager.hpp"
#include "doom/mobj.hpp"
#include "doom/game.hpp"
#include "doom/play/thinker.hpp"

namespace doom {

void CheatsManager::massacre() {
    // jff 02/01/98 'em' cheat - kill all monsters
    // partially taken from Chi's .46 port
    //
    // killough 2/7/98: cleaned up code and changed to use dprintf;
    // fixed lost soul bug (LSs left behind when PEs are killed)

    int killcount = 0;

    // killough 7/20/98: kill friendly monsters only if no others to kill
    uint64_t mask = MF_FRIEND;
    // P_MapStart();
    m_game->m_map.mapStart();
    auto& list = m_game->m_playManager.m_thinkers[th_all];
    do
        for (size_t i = 0; i < list.size(); i++) {
            auto& thinker = list[i];
            Mobj* mobj = dyn_cast<Mobj>(thinker.get());
            if (mobj && !(mobj->flags & mask) && // killough 7/20/98
                (mobj->flags & MF_COUNTKILL || mobj->type == MT_SKULL)) { // killough 3/6/98: kill even if PE is dead
                if (mobj->health > 0) {
                    killcount++;
                    mobj->dealDamage(nullptr, nullptr, 10000);
                }
                if (mobj->type == MT_PAIN) {
                    // TODO vile
                    // A_PainDie((mobj_t*)currentthinker); // killough 2/8/98
                    // P_SetMobjState((mobj_t*)currentthinker, S_PAIN_DIE6);
                }
            }
        }
    while (!killcount&& mask ? mask = 0, 1 : 0); // killough 7/20/98
    m_game->m_map.mapEnd();
    // killough 3/22/98: make more intelligent about plural
    // Ty 03/27/98 - string(s) *not* externalized
    // doom_printf("%d Monster%s Killed", killcount, killcount == 1 ? "" : "s");
}

void CheatsManager::keys() {
    Player* plyr = m_game->m_playerInfo[m_game->m_consolePlayer].m_player;
    for (size_t i = 0; i < NUMCARDS; i++)
        if (!plyr->cards[i]) // only print message if at least one key added
        { // however, caller may overwrite message anyway
            plyr->cards[i] = true;
            // dsda_AddMessage("Keys Added");
        }

    // heretic - reset status bar
    // SB_Start();
}

void CheatsManager::fullAmmo() {
    Player* plyr = m_game->m_playerInfo[m_game->m_consolePlayer].m_player;
    GameMode gameMode = WadManager::get()->getGameMode();
    int i;

    if (m_game->isHexen()) {
        for (i = 0; i < NUMARMOR; i++) {
            plyr->armorpoints[i] = m_game->m_playerClasses[plyr->pclass].m_armorIncrement[i];
        }
        for (i = 0; i < HEXEN_NUMWEAPONS; i++) {
            plyr->weaponowned[i] = true;
        }
        for (i = 0; i < NUMMANA; i++) {
            plyr->ammo[i] = MAX_MANA;
        }
    } else {
        if (!plyr->backpack) {
            for (i = 0; i < NUMAMMO; i++)
                plyr->maxammo[i] *= 2;
            plyr->backpack = true;
        }

        plyr->armorpoints[ARMOR_ARMOR] = m_game->m_idfaArmor; // Ty 03/09/98 - deh
        plyr->armortype = m_game->m_idfaArmorClass; // Ty 03/09/98 - deh

        // You can't own weapons that aren't in the game // phares 02/27/98
        for (i = 0; i < NUMWEAPONS; i++)
            if (!(((i == wp_plasma || i == wp_bfg) && gameMode == shareware) ||
                  (i == wp_supershotgun && gameMode != commercial)))
                plyr->weaponowned[i] = true;

        for (i = 0; i < NUMAMMO; i++)
            if (i != am_cell || gameMode != shareware)
                plyr->ammo[i] = plyr->maxammo[i];

        // dsda_AddMessage(s_STSTR_FAADDED);
    }
}

void CheatsManager::kfa() {
    keys();
    fullAmmo();
}

void CheatsManager::noclip() {
    if(m_game->m_demoRecording) {
        m_game->m_ticCmdBuilder.queueExCmdNoClip();
        return;
    }
    Player* plyr = m_game->m_playerInfo[m_game->m_consolePlayer].m_player;
    plyr->cheats ^= CF_NOCLIP;
}

}