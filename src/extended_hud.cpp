#include "extended_hud.hpp"
#include "font.hpp"
#include "doom/game.hpp"
#include "utils.hpp"

void ExtendedHud::draw(const FrameContext& ctx) {
    auto& font = Font::getHudFont();
    bool partial = utils::partialView();

    if (m_timer <= 0 && m_frames > 0) {
        double avg = m_sum / m_frames;
        m_fps = std::round(1.0 / avg);

        m_timer = 0.5;
        m_sum = 0;
        m_frames = 0;
    } else {
        m_timer -= ctx.dt;
        m_sum += ctx.dt;
        m_frames++;
    }

    if (settings::get("hud.show_fps", false)) {
        std::string fpsString = std::format("\\c(FFFFFF){}", m_fps);
        utils::drawString(m_guiRenderer,
                          320 - font.getStringWidth(utils::stripColorCodes(fpsString)),
                          0,
                          PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_RIGHT_TOP),
                          fpsString);
    }

    uint32_t x = 2;
    uint32_t yBase = partial ? 160 : 190;
    uint32_t y = yBase;

    if (settings::get("hud.show_kills", false) && !m_game->m_automapActive) {
        std::string killsString =
            std::format("\\c(FFFF00)k\\c {}/{}", m_game->m_totalKills - m_game->m_totalLive, m_game->m_totalKills);

        utils::drawString(m_guiRenderer, x, yBase, PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_LEFT), killsString);
        x += Font::getHudFont().getStringWidth(utils::stripColorCodes(killsString)) + 10;
        if (y == yBase) y -= 10;
    }

    if (settings::get("hud.show_items", false) && !m_game->m_automapActive) {
        size_t itemcount = 0;
        for(size_t i = 0; i < m_game->m_maxPlayers; i++) {
            if(!m_game->m_playerInfo[i].m_inGame) continue;
            itemcount += m_game->m_players[i].itemcount;
        }

        std::string itemsString =
            std::format("\\c(FFFF00)i\\c {}/{}", itemcount, m_game->m_totalItems);

        utils::drawString(m_guiRenderer, x, yBase, PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_LEFT), itemsString);
        x += Font::getHudFont().getStringWidth(utils::stripColorCodes(itemsString)) + 10;
        if (y == yBase) y -= 10;
    }

    if (settings::get("hud.show_secrets", false) && !m_game->m_automapActive) {
        size_t secretcount = 0;
        for(size_t i = 0; i < m_game->m_maxPlayers; i++) {
            if(!m_game->m_playerInfo[i].m_inGame) continue;
            secretcount += m_game->m_players[i].secretcount;
        }

        std::string secretsString =
            std::format("\\c(FFFF00)s\\c {}/{}", secretcount, m_game->m_totalSecret);

        utils::drawString(m_guiRenderer, x, yBase, PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_LEFT), secretsString);
        x += Font::getHudFont().getStringWidth(utils::stripColorCodes(secretsString)) + 10;
        if (y == yBase) y -= 10;
    }

    if (settings::get("hud.show_timer", false) && !m_game->m_automapActive) {
        double millis = m_game->m_playManager.m_levelTime * doom::DOOM_DT * 1000.0;

        uint64_t totalMillis = static_cast<uint64_t>(millis);

        uint64_t hours = totalMillis / 3'600'000;
        uint64_t minutes = (totalMillis / 60'000) % 60;
        uint64_t seconds = (totalMillis / 1'000) % 60;
        uint64_t milliseconds = totalMillis % 1'000;

        std::string timerString;

        if (hours > 0)
            timerString = std::format("\\c(00FF00){}:{:02}:{:02}.{:02}", hours, minutes, seconds, milliseconds);
        else
            timerString = std::format("\\c(00FF00){}:{:02}.{:02}", minutes, seconds, milliseconds);

        utils::drawString(m_guiRenderer, 2, y, PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_LEFT), timerString);
        y -= 10;
    }
}