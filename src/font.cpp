#include "font.hpp"
#include "doom/game.hpp"
#include "wad_manager.hpp"

static Font s_hudFont;
// static Font s_exHudFont;

void Font::init(doom::Game* game) {
    int i;
    int j;
    char buffer[9];

    WadManager* wm = WadManager::get();

    // j = HU_FONTSTART;
    // for (i = 0; i < HU_FONTSIZE - 1; i++, j++) {
    //     snprintf(buffer, sizeof(buffer), "DIG%.3d", j);
    //     s_exHudFont.m_textures[i] = wm->getTexture(buffer);
    // }

    j = HU_FONTSTART;
    for (i = 0; i < HU_FONTSIZE; ++i, ++j) {
        if ('0' <= j && j <= '9') {
            if (game->isRaven())
                snprintf(buffer, sizeof(buffer), "FONTA%.2d", j - 32);
            else
                snprintf(buffer, sizeof(buffer), "STCFN%.3d", j);
            s_hudFont.m_textures[i] = wm->getTexture(buffer);
        } else if ('A' <= j && j <= 'Z') {
            if (game->isRaven())
                snprintf(buffer, sizeof(buffer), "FONTA%.2d", j - 32);
            else
                snprintf(buffer, sizeof(buffer), "STCFN%.3d", j);
            s_hudFont.m_textures[i] = wm->getTexture(buffer);
        } else if (!game->isRaven() && j < 97) {
            snprintf(buffer, sizeof(buffer), "STCFN%.3d", j);
            s_hudFont.m_textures[i] = wm->getTexture(buffer);
            //jff 2/23/98 make all font chars defined, useful or not
        } else if (game->isRaven() && j < 91) {
            snprintf(buffer, sizeof(buffer), "FONTA%.2d", j - 32);
            s_hudFont.m_textures[i] = wm->getTexture(buffer);
            //jff 2/23/98 make all font chars defined, useful or not
        } /*else {
            s_hudFont.m_textures[i] = s_exHudFont.m_textures[i]; //jff 2/16/98 account for gap
        }*/
    }

    s_hudFont.m_height = s_hudFont.m_textures['0' - HU_FONTSTART].m_patch->m_height;
    s_hudFont.m_lineHeight = s_hudFont.m_height + 1;
    s_hudFont.m_spaceWidth = 4;
    s_hudFont.m_start = HU_FONTSTART;

    // s_exHudFont.m_height = s_exHudFont.m_textures['0' - HU_FONTSTART].m_patch->m_height;
    // s_exHudFont.m_lineHeight = s_exHudFont.m_height + 1;
    // s_exHudFont.m_spaceWidth = 5;
    // s_exHudFont.m_start = HU_FONTSTART;
}

Font& Font::getHudFont() {
    return s_hudFont;
}

// Font& Font::getExHudFont() {
//     return s_exHudFont;
// }
