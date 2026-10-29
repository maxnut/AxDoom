#pragma once

#include "wm_types.hpp"

constexpr int HU_FONTSTART = '!'; /* the first font characters */
constexpr int HU_FONTEND = (0x7f); /*jff 2/16/98 '_' the last font characters */
constexpr int HU_FONTSIZE = (HU_FONTEND - HU_FONTSTART + 1);

namespace doom {
class Game;
}

struct Font {
    static void init(doom::Game* game);
    static void destroy() { s_hudFont = nullptr; }
    static Font& getHudFont();
    // static Font& getExHudFont();

    int getPixelWidth(std::string_view string);
    int getStringWidth(std::string_view string);
    int getStringHeight(std::string_view string);

    std::vector<LumpTexture> m_textures{HU_FONTSIZE};
    int m_height = 0;
    int m_lineHeight = 0;
    int m_spaceWidth = 0;
    int m_start = 0;

    static std::unique_ptr<Font> s_hudFont;
    // static Font s_exHudFont;
};