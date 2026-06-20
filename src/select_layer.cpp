#include "select_layer.hpp"
#include "doom_layer.hpp"
#include "imgui.h"
#include "wad_manager.hpp"
#include "engine/core/app.hpp"
#include "pfd/portable-file-dialogs.h"

void SelectLayer::onInit() {
    App::get()->getWindow()->setCursorMode(CursorMode::Visible);
}

void SelectLayer::gui() {
    ImGui::Begin("Select");

    if(ImGui::Button("Load IWAD")) {
        pfd::open_file iwad("Load IWAD", "", {"IWAD File", "*.wad"});

        if(!iwad.result().empty())
            WadManager::get()->loadIWAD(iwad.result().back());
    }

    ImGui::SameLine();

    if(ImGui::Button("Add PWAD")) {
        pfd::open_file pwads("Load PWAD", "", {"PWAD File", "*.wad"});

        for(auto pwad : pwads.result())
            WadManager::get()->loadPWAD(pwad);
    }

    ImGui::SameLine();

    ImGui::InputInt("complevel", &m_compLevel);

    if(ImGui::Button("Ti setuppo sunlust")) {
        WadManager::get()->loadIWAD("Doom2.wad");
        WadManager::get()->loadPWAD("sunlust.wad");
    }

    if(ImGui::Button("Ti setuppo MAP01")) {
        WadManager::get()->loadIWAD("Doom2.wad");
        WadManager::get()->loadPWAD("MAP01.wad");
    }

    if(ImGui::Button("Ti setuppo doom2")) {
        WadManager::get()->loadIWAD("Doom2.wad");
    }

    if(ImGui::Button("Ti setuppo abandon")) {
        WadManager::get()->loadIWAD("Doom2.wad");
        WadManager::get()->loadPWAD("Abandon.wad");
    }

    ImGui::SameLine();

    if(ImGui::Button("Ti setuppo entropy")) {
        WadManager::get()->loadIWAD("Doom2.wad");
        WadManager::get()->loadPWAD("Entropy.wad");
    }

    if(ImGui::Button("Clear"))
        WadManager::get()->clear();

    if(WadManager::get()->hasMaps()) {

        ImGui::Separator();

        for(wad::Map& map : WadManager::get()->getMaps()) {
            if(ImGui::Button(map.getId().c_str())) {
                if(!map.isLoaded()) WadManager::get()->loadMap(map);
                App::get()->addLayer(std::make_unique<DoomLayer>(map, m_compLevel));
                App::get()->removeLayer(this);
            }
        }
    }

    ImGui::End();
}