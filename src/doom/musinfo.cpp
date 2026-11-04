#include "musinfo.hpp"
#include "doom/game.hpp"
#include "doom/script_parser.hpp"
#include "wad_manager.hpp"

namespace doom {

MusInfo MusInfo::parse(Game* game, const std::string& mapid) {
    MusInfo musinfo;

    WadManager* wm = WadManager::get();

    if (wm->getGameMode() == shareware || !wm->lumpExists("MUSINFO")) return musinfo;

    int inMap = false;
    std::string load_muslump;

    /* don't restart music that is already playing */
    if (!game->m_musicLumpPlaying.empty() && game->m_musicLumpPlaying == game->m_music[game->m_musicPlaying].name) {
        load_muslump = game->m_music[game->m_musicPlaying].name;
    }

    musinfo.current_item = load_muslump;
    game->m_music[game->m_musicPlaying].name = load_muslump;

    ScriptParser parser("MUSINFO");

    while (parser.parseString()) {
        if (inMap || parser.compare(mapid)) {
            if (!inMap) {
                parser.parseString();
                inMap = true;
            }

            std::string_view str = parser.getString();

            if (str[0] == 'E' || str[0] == 'e' || str[0] == 'M' || str[0] == 'm') {
                break;
            }

            // Check number in range
            int num;
            auto res = std::from_chars(str.data(), str.data() + str.size(), num);
            if (res.ec == std::errc{} && num >= 0 && num < MAX_MUS_ENTRIES) {
                if (parser.parseString()) {
                    str = parser.getString();
                    if (wm->lumpExists(std::string(str))) {
                        musinfo.items[num] = str;
                    } else {
                        spdlog::error("MusInfo::parse: Unknown MUS lump {}", str);
                    }
                }
            } else {
                spdlog::error("MusInfo::parse: Number not in range 0 to {}", MAX_MUS_ENTRIES - 1);
            }
        }
    }

    return musinfo;
}

void MusicSource::think() {
    auto& minf = m_game->m_musInfo;

    if(minf.mapthing != this && subsector->sector == m_game->m_players[m_game->m_displayPlayer].mo->subsector->sector) {
        minf.lastmapthing = minf.mapthing;
        minf.mapthing = this;
        minf.tics = 30;
    }
}

}