#include "save_serializer.hpp"
#include "cast.hpp"
#include "doom/game.hpp"
#include "doom/play/ceiling.hpp"
#include "doom/play/control_scroll.hpp"
#include "doom/play/door.hpp"
#include "doom/play/elevator.hpp"
#include "doom/play/floor.hpp"
#include "doom/play/lights.hpp"
#include "doom/play/plat.hpp"
#include "doom/save.hpp"
#include "play/forces.hpp"
#include "utils.hpp"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"

using namespace doom;

bool SaveSerializer::serialize(const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary);
    if (!file) return false;
    return serialize(file);
}

bool SaveSerializer::serialize(std::ostream& stream) {
    serializeContext();
    serializePlayerInfo();
    serializeWorld();
    serializeThinkers();
    write(m_game->m_rng.m_seed);
    write(m_game->m_rng.m_rndTable);
    write(m_game->m_rng.m_prndIndex);
    write(m_game->m_rng.m_rndIndex);

    stream.write((const char*)m_data.data(), m_data.size());
    return stream.good();
}

void SaveSerializer::serializeContext() {
    writeByte(m_game->m_compLevel);
    writeByte(m_game->m_skillInfo - m_game->m_skillInfos.data());
    writeByte(m_game->m_map.m_episode);
    writeByte(m_game->m_map.m_mapNum);
    write(m_game->m_playManager.m_levelTime);
    int tmp = m_game->boomLogicTic();
    write(tmp);
    tmp = m_game->trueLogicTic();
    write(tmp);
}

void SaveSerializer::serializePlayerInfo() {
    for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
        auto& info = m_game->m_playerInfo[i];
        writeByte(info.m_inGame);
        if (!info.m_inGame) continue;
        write(info.m_class);
    }
}

void SaveSerializer::serializeWorld() {
    for (auto& sector : m_game->m_map.m_sectors) {
        write(sector.floorheight);
        write(sector.ceilingheight);
        write(sector.floorpic);
        write(sector.ceilingpic);
        write(sector.lightlevel);
        write(sector.special);
        write(sector.tag);
        // write(sector.seqType);
        write(sector.flags);
        write(sector.gravity);
        write(sector.damage);
        write(sector.lightlevel_floor);
        write(sector.lightlevel_ceiling);
        write(sector.floor_rotation);
        write(sector.ceiling_rotation);
        write(sector.floor_xscale);
        write(sector.floor_yscale);
        write(sector.ceiling_xscale);
        write(sector.ceiling_yscale);
        write(sector.floor_xoffs);
        write(sector.floor_yoffs);
        write(sector.ceiling_xoffs);
        write(sector.ceiling_yoffs);
    }

    for (auto& line : m_game->m_map.m_linedefs) {
        write(line.flags);
        write(line.special);
        write(line.id);
        writeByte(line.player_activations);
        write(line.special_args);

        // zdoom
        write(line.automap_style);
        write(line.health);
        write(line.alpha);

        for (size_t j = 0; j < 2; j++) {
            if (line.sidenum[j] != NO_INDEX) {
                auto& si = m_game->m_map.m_sidedefs[line.sidenum[j]];

                write(si.textureoffset);
                write(si.rowoffset);
                write(si.toptexture);
                write(si.bottomtexture);
                write(si.midtexture);

                if (m_game->m_mapFormat->zdoom) {
                    write(si.textureoffset_top);
                    write(si.textureoffset_mid);
                    write(si.textureoffset_bottom);
                    write(si.rowoffset_top);
                    write(si.rowoffset_mid);
                    write(si.rowoffset_bottom);
                    write(si.scalex_top);
                    write(si.scaley_top);
                    write(si.scalex_mid);
                    write(si.scaley_mid);
                    write(si.scalex_bottom);
                    write(si.scaley_bottom);
                    write(si.lightlevel);
                    write(si.lightlevel_top);
                    write(si.lightlevel_mid);
                    write(si.lightlevel_bottom);
                    write(si.flags);
                }
            }
        }
    }
}

MobjHandle SaveSerializer::replaceMobjWithIndex(MobjHandle& mobj) {
    auto og = mobj;
    if (!mobj) {
        mobj.m_data = (int64_t)-1;
    } else if (!m_mobjIndices.contains(mobj.get())) {
        spdlog::warn("Mobj not found, will fail to save!");
        mobj.m_data = (int64_t)-1;
    } else {
        mobj.m_data = (int64_t)m_mobjIndices.at(mobj.get());
    }
    return og;
}

void SaveSerializer::serializeThinkers() {
    write(m_game->m_brain);

    int64_t i = 0;
    for (auto& thinkerU : m_game->m_playManager.m_thinkers[th_all]) {
        Thinker* thinker = thinkerU.get();
        if (auto mobj = dyn_cast<Mobj>(thinker)) {
            m_mobjIndices.insert({mobj, i++});
        }
    }

    for (auto& thinkerU : m_game->m_playManager.m_thinkers[th_all]) {
        Thinker* thinker = thinkerU.get();

        if (auto mobj = dyn_cast<Mobj>(thinker)) {
            writeByte(tc_mobj);
            write(mobj);
            continue;
        }

        if (auto ceil = dyn_cast<Ceiling>(thinker)) {
            auto tmp = ceil->sector;
            ceil->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            writeByte(tc_ceiling);
            write(T_PTR(Thinker, ceil), T_SIZE(Thinker));
            write(T_PTR(Ceiling, ceil), T_SIZE(Ceiling));
            write(ceil->texture);
            ceil->sector = tmp;
            continue;
        }

        if (auto floor = dyn_cast<Floor>(thinker)) {
            auto tmp = floor->sector;
            floor->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            writeByte(tc_floor);
            write(T_PTR(Thinker, floor), T_SIZE(Thinker));
            write(T_PTR(Floor, floor), T_SIZE(Floor));
            write(floor->texture);
            floor->sector = tmp;
            continue;
        }

        if (auto door = dyn_cast<Door>(thinker)) {
            auto tmp = door->sector;
            auto tmp2 = door->line;
            door->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            door->line = (Linedef*)(int64_t)(tmp2 ? tmp2->m_linedefIndex : -1);
            writeByte(tc_door);
            write(T_PTR(Thinker, door), T_SIZE(Thinker));
            write(T_PTR(Door, door), T_SIZE(Door));
            door->sector = tmp;
            door->line = tmp2;
            continue;
        }

        if (auto plat = dyn_cast<Plat>(thinker)) {
            auto tmp = plat->sector;
            plat->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            writeByte(tc_plat);
            write(T_PTR(Thinker, plat), T_SIZE(Thinker));
            write(T_PTR(Plat, plat), T_SIZE(Plat));
            plat->sector = tmp;
            continue;
        }

        if (auto ff = dyn_cast<FireFlicker>(thinker)) {
            auto tmp = ff->sector;
            ff->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            writeByte(tc_flicker);
            write(T_PTR(Thinker, ff), T_SIZE(Thinker));
            write(T_PTR(FireFlicker, ff), T_SIZE(FireFlicker));
            ff->sector = tmp;
            continue;
        }

        if (auto lf = dyn_cast<LightFlash>(thinker)) {
            auto tmp = lf->sector;
            lf->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            writeByte(tc_flash);
            write(T_PTR(Thinker, lf), T_SIZE(Thinker));
            write(T_PTR(LightFlash, lf), T_SIZE(LightFlash));
            lf->sector = tmp;
            continue;
        }

        if (auto strobe = dyn_cast<Strobe>(thinker)) {
            auto tmp = strobe->sector;
            strobe->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            writeByte(tc_strobe);
            write(T_PTR(Thinker, strobe), T_SIZE(Thinker));
            write(T_PTR(Strobe, strobe), T_SIZE(Strobe));
            strobe->sector = tmp;
            continue;
        }

        if (auto glow = dyn_cast<Glow>(thinker)) {
            auto tmp = glow->sector;
            glow->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            writeByte(tc_glow);
            write(T_PTR(Thinker, glow), T_SIZE(Thinker));
            write(T_PTR(Glow, glow), T_SIZE(Glow));
            glow->sector = tmp;
            continue;
        }

        if (auto elevator = dyn_cast<Elevator>(thinker)) {
            auto tmp = elevator->sector;
            elevator->sector = (Sector*)(size_t)tmp->m_sectorIndex;
            writeByte(tc_elevator);
            write(T_PTR(Thinker, elevator), T_SIZE(Thinker));
            write(T_PTR(Elevator, elevator), T_SIZE(Elevator));
            elevator->sector = tmp;
            continue;
        }

        if (auto pusher = dyn_cast<Pusher>(thinker)) {
            auto tmp = replaceMobjWithIndex(pusher->source);
            writeByte(tc_pusher);
            write(T_PTR(Thinker, pusher), T_SIZE(Thinker));
            write(T_PTR(Pusher, pusher), T_SIZE(Pusher));
            pusher->source = tmp;
            continue;
        }

        if (auto friction = dyn_cast<Friction>(thinker)) {
            writeByte(tc_friction);
            write(T_PTR(Thinker, friction), T_SIZE(Thinker));
            write(T_PTR(Friction, friction), T_SIZE(Friction));
            continue;
        }

        if (auto cscroll = dyn_cast<ControlScroll>(thinker)) {
            switch (cscroll->m_kind) {
            case ControlScroll::Floor:
                writeByte(tc_scroll_floor_control);
                break;
            case ControlScroll::Carry:
                writeByte(tc_scroll_floor_carry_control);
                break;
            case ControlScroll::Side:
                writeByte(tc_scroll_side_control);
                break;
            case ControlScroll::Ceiling:
                writeByte(tc_scroll_ceiling_control);
                break;
            }
            write(T_PTR(Thinker, cscroll), T_SIZE(Thinker));
            write(T_PTR(ControlScroll, cscroll), T_SIZE(ControlScroll));
            write(T_PTR(Scroll, cscroll), T_SIZE(Scroll));
            continue;
        }

        if (auto scroll = dyn_cast<Scroll>(thinker)) {
            switch (scroll->m_kind) {
            case Scroll::Side:
                writeByte(tc_scroll_side);
                break;
            case Scroll::Control:
                utils::abort("SaveSerializer::serializeThinkers: unreachable");
            }
            write(T_PTR(Thinker, scroll), T_SIZE(Thinker));
            write(T_PTR(Scroll, scroll), T_SIZE(Scroll));
            continue;
        }

        utils::abort("Unknown thinker");
    }

    for (auto& button : m_game->m_playManager.m_buttonList) {
        writeByte(tc_button);
        writeCopy(button.m_line ? (int64_t)(button.m_line->m_linedefIndex) : -1);
        write(button.m_where);
        write(button.m_timer);
        if (button.m_switchIdx)
            writeCopy<int64_t>(button.m_switchIdx - m_game->m_switchList.data());
        else
            writeCopy<int64_t>(-1);
    }

    writeByte(tc_end);

    for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
        if (!m_game->m_playerInfo[i].m_inGame) continue;
        write(&m_game->m_players[i]);
    }

    serializeBlocklinks();

    serializeThinkerSubclass(th_friends);
    serializeThinkerSubclass(th_enemies);

    serializeSecNodes();
}

void SaveSerializer::serializeBlocklinks() {
    for (Mobj* mobj : m_game->m_map.m_blockmap.m_blocklinks) {
        size_t count = 0;
        Mobj* original = mobj;

        while (mobj) {
            ++count;
            mobj = mobj->bnext;
        }

        writeCopy<size_t>(count);

        mobj = original;
        while (mobj) {
            writeCopy<size_t>(m_mobjIndices.at(mobj));
            mobj = mobj->bnext;
        }
    }
}

void SaveSerializer::serializeThinkerSubclass(doom::ThinkerClass tclass) {
    assert(tclass == th_friends || tclass == th_enemies);
    writeCopy<size_t>(m_game->m_playManager.m_thinkers[tclass].size());
    for (auto& thinkerU : m_game->m_playManager.m_thinkers[tclass]) {
        Thinker* thinker = thinkerU.get();
        assert(dyn_cast<Mobj>(thinker));
        Mobj* mobj = cast<Mobj>(thinker);
        writeCopy<size_t>(m_mobjIndices.at(mobj));
    }
}

void SaveSerializer::serializeSecNodes() {
    int sector_i;
    SecNode* msecnode;
    int count;

    auto& map = m_game->m_map;

    // Store the m_things using the mobj_p indices (see p_saveg.c)
    for (sector_i = 0; sector_i < map.m_sectors.size(); ++sector_i) {
        // While this shouldn't be necessary, sometimes the m_snext chain
        //   is not managed correctly, leading to a different length on load.
        count = 0;
        msecnode = map.m_sectors[sector_i].touching_thinglist;
        while (msecnode) {
            if (dyn_cast<Mobj>(msecnode->m_thing)) count++;
            msecnode = msecnode->m_snext;
        }

        write(count);

        msecnode = map.m_sectors[sector_i].touching_thinglist;
        while (msecnode) {
            if (!dyn_cast<Mobj>(msecnode->m_thing)) {
                spdlog::warn("Orphan mobj in msecnode list - undefined behaviour may occur!");
                msecnode = msecnode->m_snext;
                continue;
            }

            writeCopy(m_mobjIndices.at(msecnode->m_thing));

            msecnode = msecnode->m_snext;
        }
    }

    // Store the m_sectors using the sector indices
    for (auto& thinker : m_game->m_playManager.m_thinkers[th_all]) {
        if (auto mobj = dyn_cast<Mobj>(thinker)) {
            // We must store the count because it will be unobtainable
            //   while we are rewriting the m_tnext chains
            count = 0;
            msecnode = mobj->touching_sectorlist;
            while (msecnode) {
                count++;
                msecnode = msecnode->m_tnext;
            }

            write(count);

            msecnode = mobj->touching_sectorlist;
            while (msecnode) {
                sector_i = msecnode->m_sector - map.m_sectors.data();

                write(sector_i);

                msecnode = msecnode->m_tnext;
            }
        }
    }
}

void SaveSerializer::writeByte(uint8_t byte) {
    m_data.push_back(byte);
}

void SaveSerializer::write(void* ptr, size_t size) {
    uint8_t* bytes = (uint8_t*)ptr;
    m_data.insert(m_data.end(), bytes, bytes + size);
}

template <typename T> void SaveSerializer::write(T& t) {
    static_assert(std::is_trivially_copyable_v<T>, "trivially copyable type required.");
    write(&t, sizeof(T));
}

template <typename T> void SaveSerializer::writeCopy(T t) {
    static_assert(std::is_trivially_copyable_v<T>, "trivially copyable type required.");
    write(&t, sizeof(T));
}

void SaveSerializer::write(Player* player) {
    size_t now = m_data.size();

    auto tmp1 = player->psprites;
    auto tmp2 = replaceMobjWithIndex(player->attacker);
    auto tmp3 = replaceMobjWithIndex(player->rain1);
    auto tmp4 = replaceMobjWithIndex(player->rain2);
    auto tmp5 = replaceMobjWithIndex(player->poisoner);
    auto tmp6 = replaceMobjWithIndex(player->mo);
    for (auto& psp : player->psprites) {
        if (!psp.state) continue;
        psp.state = (State*)(psp.state - m_game->m_states.data());
    }

    write(player, sizeof(Player));
    player->psprites = tmp1;
    player->attacker = tmp2;
    player->rain1 = tmp3;
    player->rain2 = tmp4;
    player->poisoner = tmp5;
    player->mo = tmp6;
}

void SaveSerializer::write(Mobj* mobj) {
    write(T_PTR(Thinker, mobj), T_SIZE(Thinker));

    auto tmp1 = mobj->state;
    auto tmp2 = replaceMobjWithIndex(mobj->target);
    auto tmp3 = replaceMobjWithIndex(mobj->tracer);
    auto tmp4 = replaceMobjWithIndex(mobj->lastenemy);
    MobjHandle tmp5, tmp6;

    if (m_game->isRaven()) {
        tmp5 = replaceMobjWithIndex(mobj->special1.m);
        tmp6 = replaceMobjWithIndex(mobj->special2.m);
    }

    auto tmp7 = mobj->player;
    mobj->player = (Player*)int64_t(m_game->getPlayerID(mobj->player) + 1);

    mobj->state = (State*)(mobj->state ? size_t(mobj->state - m_game->m_states.data()) + 1 : 0);
    write(T_PTR(Mobj, mobj), T_SIZE(Mobj));
    write(mobj->floorpic);
    mobj->state = tmp1;
    mobj->target = tmp2;
    mobj->tracer = tmp3;
    mobj->lastenemy = tmp4;

    if (m_game->isRaven()) {
        mobj->special1.m = tmp5;
        mobj->special2.m = tmp6;
    }

    mobj->player = tmp7;
}

void SaveSerializer::write(LumpTexture& lumpTexture) {
    write(lumpTexture.m_source);
    writeByte(lumpTexture.m_name.length());
    for (char c : lumpTexture.m_name) {
        writeByte(c);
    }
}

#pragma GCC diagnostic pop