#include "font.hpp"
#include "doom/game.hpp"
#include "wad_manager.hpp"

std::unique_ptr<Font> Font::s_hudFont;

void Font::init(doom::Game* game) {
    int i;
    int j;
    char buffer[9];

    WadManager* wm = WadManager::get();

    s_hudFont = std::make_unique<Font>();

    // j = HU_FONTSTART;
    // for (i = 0; i < HU_FONTSIZE - 1; i++, j++) {
    //     snprintf(buffer, sizeof(buffer), "DIG%.3d", j);
    //     s_exHudFont.m_textures[i] = wm->getPatchTexture(buffer);
    // }

    j = HU_FONTSTART;
    for (i = 0; i < HU_FONTSIZE; ++i, ++j) {
        if ('0' <= j && j <= '9') {
            if (game->isRaven())
                snprintf(buffer, sizeof(buffer), "FONTA%.2d", j - 32);
            else
                snprintf(buffer, sizeof(buffer), "STCFN%.3d", j);
            s_hudFont->m_textures[i] = wm->getPatchTexture(buffer);
        } else if ('A' <= j && j <= 'Z') {
            if (game->isRaven())
                snprintf(buffer, sizeof(buffer), "FONTA%.2d", j - 32);
            else
                snprintf(buffer, sizeof(buffer), "STCFN%.3d", j);
            s_hudFont->m_textures[i] = wm->getPatchTexture(buffer);
        } else if (!game->isRaven() && j < 97) {
            snprintf(buffer, sizeof(buffer), "STCFN%.3d", j);
            s_hudFont->m_textures[i] = wm->getPatchTexture(buffer);
            //jff 2/23/98 make all font chars defined, useful or not
        } else if (game->isRaven() && j < 91) {
            snprintf(buffer, sizeof(buffer), "FONTA%.2d", j - 32);
            s_hudFont->m_textures[i] = wm->getPatchTexture(buffer);
            //jff 2/23/98 make all font chars defined, useful or not
        } /*else {
            s_hudFont->m_textures[i] = s_exHudFont.m_textures[i]; //jff 2/16/98 account for gap
        }*/
    }

    s_hudFont->m_height = s_hudFont->m_textures['0' - HU_FONTSTART].m_patch->m_height;
    s_hudFont->m_lineHeight = s_hudFont->m_height + 1;
    s_hudFont->m_spaceWidth = 4;
    s_hudFont->m_start = HU_FONTSTART;

    // s_exHudFont.m_height = s_exHudFont.m_textures['0' - HU_FONTSTART].m_patch->m_height;
    // s_exHudFont.m_lineHeight = s_exHudFont.m_height + 1;
    // s_exHudFont.m_spaceWidth = 5;
    // s_exHudFont.m_start = HU_FONTSTART;
}

Font& Font::getHudFont() {
    return *s_hudFont;
}

// Font& Font::getExHudFont() {
//     return s_exHudFont;
// }

int Font::getStringWidth(std::string_view string) {
    int w = 0;
    for (char c : string)
        w += (c = std::toupper(c) - HU_FONTSTART) < 0 || c >= HU_FONTSIZE ? m_spaceWidth
                                                                          : m_textures[c].m_patch->m_width;
    return w;
}

int Font::getStringHeight(std::string_view string) {
    int h = m_height;
    for (char c : string) // killough 1/31/98
        if (c == '\n') h += m_lineHeight;
    return h;
}

int Font::getPixelWidth(std::string_view string) {
    int len = 0;
    int spacing = -1;

    for (char c : string) {
        c = toupper(c) - HU_FONTSTART;
        if (c < 0 || c > HU_FONTSIZE) {
            len += m_spaceWidth;
            continue;
        }
        len += m_textures[c].m_patch->m_width;
        // len += g_menu_font_spacing;
        len += spacing;
    }
    // len -= g_menu_font_spacing; // replace what you took away on the last char only
    len -= spacing; // replace what you took away on the last char only
    return len;
}