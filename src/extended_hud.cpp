#include "extended_hud.hpp"
#include "app.hpp"
#include "font.hpp"
#include "doom/game.hpp"
#include "utils.hpp"

void ExtendedHud::draw() {
    auto& font = Font::getHudFont();
    double dt = App::get()->getDeltaTime();
    bool partial = utils::partialView();

    if (m_timer <= 0 && m_frames > 0) {
        double avg = m_sum / m_frames;
        m_fps = std::round(1.0 / avg);

        m_timer = 0.5;
        m_sum = 0;
        m_frames = 0;
    } else {
        m_timer -= dt;
        m_sum += dt;
        m_frames++;
    }

    if (settings::get("hud.show_fps", false)) {
        std::string fpsString = std::format("{}", m_fps);
        utils::drawString(m_guiRenderer, 320 - font.getStringWidth(fpsString),
                   0,
                   PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_RIGHT_TOP),
                   fpsString);
    }

    if (settings::get("hud.show_timer", false) && !m_game->m_automapActive && partial) {
        double millis = m_game->m_playManager.m_levelTime * doom::DOOM_DT * 1000.0;

        uint64_t totalMillis = static_cast<uint64_t>(millis);

        uint64_t hours = totalMillis / 3'600'000;
        uint64_t minutes = (totalMillis / 60'000) % 60;
        uint64_t seconds = (totalMillis / 1'000) % 60;
        uint64_t milliseconds = totalMillis % 1'000;

        std::string timerString;

        if (hours > 0)
            timerString = std::format("{}:{:02}:{:02}.{:03}", hours, minutes, seconds, milliseconds);
        else
            timerString = std::format("{}:{:02}.{:03}", minutes, seconds, milliseconds);

        utils::drawString(m_guiRenderer, 0, 150, PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_LEFT), timerString);
    }

    if (settings::get("hud.show_kills", false) && !m_game->m_automapActive && partial) {
        std::string killsString =
            std::format("kills: {}/{}", m_game->m_totalKills - m_game->m_totalLive, m_game->m_totalKills);

        utils::drawString(m_guiRenderer, 0, 160, PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_LEFT), killsString);
    }
}