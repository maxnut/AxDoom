#pragma once

#include "args.hpp"
#include "doom/game.hpp"
#include "map_session.hpp"
#include "menu_layer.hpp"
#include "music/music_manager.hpp"
#include "engine/render/buffer.hpp"
#include "engine/core/layer.hpp"
#include "settings.hpp"

namespace wad {
class Map;
}

class ImFont;

class DoomLayer : public Layer {
public:
    DoomLayer(Args args) : m_args(args) {}

    void onInit() override;
    void onDestroy() override;
    void update() override;
    void draw() override;
    void gui() override;

private:
    void setupMenuLayer();
    void setupCheatOverrides();

    void menuGui();
    void settingsGui();

public:
    double m_doomAccumulator = 0.0f;

    std::unique_ptr<doom::Game> m_game = nullptr;
    std::optional<MusicManager> m_musicManager = std::nullopt;
    std::optional<MapSession> m_mapSession = std::nullopt;
    SettingsManager m_settingsManager;
    MenuLayer* m_menuLayer = nullptr;

	int m_guiEpisode = 1, m_guiMap = 1, m_guiVsync = 3, m_guiFPSLimit = 0;
    bool m_settings = false;

    Args m_args;

    static constexpr double DOOM_DT = 1.0 / 35.0;
};