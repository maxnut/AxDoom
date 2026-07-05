#include "save_deserializer.hpp"
#include "doom/map_types.hpp"
#include "doom/play/ceiling.hpp"
#include "doom/play/control_scroll.hpp"
#include "doom/play/door.hpp"
#include "doom/play/elevator.hpp"
#include "doom/play/floor.hpp"
#include "doom/play/lights.hpp"
#include "doom/play/plat.hpp"
#include "doom/save.hpp"
#include "map_session.hpp"
#include "doom/game.hpp"

#include <cstring>
#include <fstream>
#include <stdexcept>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"

using namespace doom;

bool SaveDeserializer::deserialize(const std::filesystem::path& path) {
    if (!readFromFile(path))
        return false;

    m_game->m_map.mapStart();
    deserializeContext();
    deserializePlayerInfo();
    deserializeWorld();
    deserializeThinkers();
    read(m_game->m_rng.m_seed);
    read(m_game->m_rng.m_rndTable);
    read(m_game->m_rng.m_prndIndex);
    read(m_game->m_rng.m_rndIndex);
    m_game->m_map.mapEnd();

    return true;
}

void SaveDeserializer::deserializeContext() {
    m_game->m_compLevel = (CompLevel)readByte();
    uint8_t skill = readByte();
    m_game->m_skillInfo = &m_game->m_skillInfos[skill];
    uint8_t episode = readByte(), map = readByte();

    int boomLogicTic = read<int>(), trueLogicTic = read<int>();
    m_game->m_boomBaseTic = m_game->m_gameTic - boomLogicTic;
    m_game->m_trueBaseTic = m_game->m_gameTic - trueLogicTic;

    m_mapSession.loadMap(episode, map);
    m_game->m_addMobjCallback = nullptr;
    m_game->m_removeMobjCallback = nullptr;
}

void SaveDeserializer::deserializePlayerInfo() {
    for (auto& info : m_game->m_playerInfo) {
        info.m_inGame = readByte();
        if (!info.m_inGame)
            continue;
        read(info.m_class);
    }
}

void SaveDeserializer::deserializeWorld() {
    for (auto& sector : m_game->m_map.m_sectors) {
        read(sector.floorheight);
        read(sector.ceilingheight);
        sector.floorpic = readLumpTexture();
        sector.ceilingpic = readLumpTexture();
        read(sector.lightlevel);
        read(sector.special);
        read(sector.tag);
        // read(sector.seqType);
        read(sector.flags);
        read(sector.gravity);
        read(sector.damage);
        read(sector.lightlevel_floor);
        read(sector.lightlevel_ceiling);
        read(sector.floor_rotation);
        read(sector.ceiling_rotation);
        read(sector.floor_xscale);
        read(sector.floor_yscale);
        read(sector.ceiling_xscale);
        read(sector.ceiling_yscale);
        read(sector.floor_xoffs);
        read(sector.floor_yoffs);
        read(sector.ceiling_xoffs);
        read(sector.ceiling_yoffs);
    }

    for (auto& line : m_game->m_map.m_linedefs) {
        read(line.flags);
        read(line.special);
        read(line.id);
        line.player_activations = readByte();
        read(line.special_args);

        // zdoom
        read(line.automap_style);
        read(line.health);
        read(line.alpha);

        for (size_t j = 0; j < 2; j++) {
            if (line.sidenum[j] != NO_INDEX) {
                auto& si = m_game->m_map.m_sidedefs[line.sidenum[j]];

                read(si.textureoffset);
                read(si.rowoffset);
                si.toptexture = readLumpTexture();
                si.bottomtexture = readLumpTexture();
                si.midtexture = readLumpTexture();

                if (m_game->m_mapFormat->zdoom) {
                    read(si.textureoffset_top);
                    read(si.textureoffset_mid);
                    read(si.textureoffset_bottom);
                    read(si.rowoffset_top);
                    read(si.rowoffset_mid);
                    read(si.rowoffset_bottom);
                    read(si.scalex_top);
                    read(si.scaley_top);
                    read(si.scalex_mid);
                    read(si.scaley_mid);
                    read(si.scalex_bottom);
                    read(si.scaley_bottom);
                    read(si.lightlevel);
                    read(si.lightlevel_top);
                    read(si.lightlevel_mid);
                    read(si.lightlevel_bottom);
                    read(si.flags);
                }
            }
        }
    }
}

void SaveDeserializer::deserializeThinkers() {
    m_game->m_totalLive = 0;
    read(m_game->m_brain);

    auto& pl = m_game->m_playManager;

    m_game->m_mobjList.clear();

    for (auto& thinker : pl.m_thinkers[th_all]) {
        if (auto mobj = dyn_cast<Mobj>(thinker)) {
            mobj->target = nullptr;
            mobj->tracer = nullptr;
            mobj->lastenemy = nullptr;

            if (auto player = dyn_cast<Player>(mobj)) {
                player->attacker = nullptr;
                player->rain1 = nullptr;
                player->rain2 = nullptr;
                player->poisoner = nullptr;
            }

            pl.removeMobj(mobj);
        }
    }

    for (auto& list : pl.m_thinkers) {
        list.clear();
    }

    auto& mlist = m_game->m_mobjList;

    size_t buttonIdx = 0;
    while (true) {
        TrueThinkerclass tc = (TrueThinkerclass)readByte();
        if (tc == tc_end)
            break;

        switch (tc) {
        case tc_player: {
            auto player = std::make_shared<Player>(m_game);
            read(player.get());
            read((Mobj*)player.get());
            pl.addThinker(player);
            mlist.push_back(player);
            break;
        }
        case tc_mobj: {
            auto mobj = std::make_shared<Mobj>(m_game);
            read(mobj.get());
            pl.addThinker(mobj);
            mlist.push_back(mobj);
            break;
        }
        case tc_ceiling: {
            auto th = std::make_shared<Ceiling>(m_game);
            read(T_PTR(Ceiling, th.get()), T_SIZE(Ceiling));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            pl.addThinker(th);
            break;
        }
        case tc_floor: {
            auto th = std::make_shared<Floor>(m_game);
            read(T_PTR(Floor, th.get()), T_SIZE(Floor));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            pl.addThinker(th);
            break;
        }
        case tc_door: {
            auto th = std::make_shared<Door>(m_game);
            read(T_PTR(Door, th.get()), T_SIZE(Door));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            th->line = (int64_t(th->line) == -1) ? nullptr : &m_game->m_map.m_linedefs[int64_t(th->line)];
            pl.addThinker(th);
            break;
        }
        case tc_plat: {
            auto th = std::make_shared<Plat>(m_game);
            read(T_PTR(Plat, th.get()), T_SIZE(Plat));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            pl.addThinker(th);
            break;
        }
        case tc_flicker: {
            auto th = std::make_shared<FireFlicker>(m_game);
            read(T_PTR(FireFlicker, th.get()), T_SIZE(FireFlicker));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            pl.addThinker(th);
            break;
        }
        case tc_flash: {
            auto th = std::make_shared<LightFlash>(m_game);
            read(T_PTR(LightFlash, th.get()), T_SIZE(LightFlash));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            pl.addThinker(th);
            break;
        }
        case tc_strobe: {
            auto th = std::make_shared<Strobe>(m_game);
            read(T_PTR(Strobe, th.get()), T_SIZE(Strobe));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            pl.addThinker(th);
            break;
        }
        case tc_glow: {
            auto th = std::make_shared<Glow>(m_game);
            read(T_PTR(Glow, th.get()), T_SIZE(Glow));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            pl.addThinker(th);
            break;
        }
        case tc_elevator: {
            auto th = std::make_shared<Elevator>(m_game);
            read(T_PTR(Elevator, th.get()), T_SIZE(Elevator));
            th->sector = &m_game->m_map.m_sectors[(size_t)th->sector];
            pl.addThinker(th);
            break;
        }
        case tc_scroll_floor_control: {
            auto th = std::make_shared<ControlScroll>(m_game, ControlScroll::Floor);
            read(T_PTR(ControlScroll, th.get()), T_SIZE(ControlScroll));
            read(T_PTR(Scroll, th.get()), T_SIZE(Scroll));
            pl.addThinker(th);
            break;
        }
        case tc_scroll_floor_carry_control: {
            auto th = std::make_shared<ControlScroll>(m_game, ControlScroll::Carry);
            read(T_PTR(ControlScroll, th.get()), T_SIZE(ControlScroll));
            read(T_PTR(Scroll, th.get()), T_SIZE(Scroll));
            pl.addThinker(th);
            break;
        }
        case tc_scroll_side_control: {
            auto th = std::make_shared<ControlScroll>(m_game, ControlScroll::Side);
            read(T_PTR(ControlScroll, th.get()), T_SIZE(ControlScroll));
            read(T_PTR(Scroll, th.get()), T_SIZE(Scroll));
            pl.addThinker(th);
            break;
        }
        case tc_scroll_ceiling_control: {
            auto th = std::make_shared<ControlScroll>(m_game, ControlScroll::Ceiling);
            read(T_PTR(ControlScroll, th.get()), T_SIZE(ControlScroll));
            read(T_PTR(Scroll, th.get()), T_SIZE(Scroll));
            pl.addThinker(th);
            break;
        }
        case tc_scroll_side: {
            auto th = std::make_shared<Scroll>(m_game, Scroll::Side);
            read(T_PTR(Scroll, th.get()), T_SIZE(Scroll));
            pl.addThinker(th);
            break;
        }
        case tc_button: {
            auto& btn = pl.m_buttonList[buttonIdx++];
            int64_t line = read<int64_t>();
            btn.m_line = line == -1 ? nullptr : &m_game->m_map.m_linedefs[line];
            read(btn.m_where);
            read(btn.m_timer);
            int64_t sw = read<int64_t>();
            btn.m_switchIdx = sw == -1 ? nullptr : &m_game->m_switchList[sw];
            break;
        }
        default:
            throw std::runtime_error("Unknown thinker");
        }
    }

    for (auto& mobj : mlist) {
        mobj->target = getMobjRef(std::get<1>(mobj->target.m_data));
        mobj->tracer = getMobjRef(std::get<1>(mobj->tracer.m_data));
        mobj->lastenemy = getMobjRef(std::get<1>(mobj->lastenemy.m_data));

        if (m_game->isRaven()) {
            mobj->special1.m = getMobjRef(std::get<1>(mobj->special1.m.m_data));
            mobj->special2.m = getMobjRef(std::get<1>(mobj->special2.m.m_data));
        }
    }

    for (auto& info : m_game->m_playerInfo) {
        if (!info.m_player)
            continue;
        Player* pl = info.m_player;
        pl->attacker = getMobjRef(std::get<1>(pl->attacker.m_data));
        pl->rain1 = getMobjRef(std::get<1>(pl->rain1.m_data));
        pl->rain2 = getMobjRef(std::get<1>(pl->rain2.m_data));
        pl->poisoner = getMobjRef(std::get<1>(pl->poisoner.m_data));
    }

    deserializeBlocklinks();

    deserializeThinkerSubclass(th_friends);
    deserializeThinkerSubclass(th_enemies);

    deserializeSecNodes();
}

void SaveDeserializer::deserializeBlocklinks() {
    auto& links = m_game->m_map.m_blockmap.m_blocklinks;
    auto& list = m_game->m_mobjList;

    for (size_t i = 0; i < links.size(); i++) {
        size_t count = read<size_t>();

        links[i] = nullptr;
        Mobj** bprev = &links[i];
        for (size_t j = 0; j < count; ++j) {
            Mobj* mobj = getMobj(read<size_t>());
            if (!mobj)
                throw std::runtime_error("mobj does not exist!");

            *bprev = mobj;
            mobj->bprev = bprev;
            mobj->bnext = nullptr;
            bprev = &mobj->bnext;
        }
    }
}

void SaveDeserializer::deserializeThinkerSubclass(doom::ThinkerClass tclass) {
    auto& pl = m_game->m_playManager;
    pl.m_thinkers[tclass].clear();

    size_t count = read<size_t>();

    for (size_t i = 0; i < count; i++) {
        Mobj* mobj = getMobj(read<size_t>());
        if (!mobj)
            throw std::runtime_error("mobj does not exist!");

        std::erase(pl.m_thinkers[mobj->getClass()], mobj->shared_from_this());
        pl.m_thinkers[tclass].push_back(mobj->shared_from_this());
    }
}

void SaveDeserializer::deserializeSecNodes() {
    int i, sector_i;
    SecNode* msecnode;
    SecNode* msecnode_prev;
    SecNode** msecnode_next;
    bool found;
    int count, existing_count;

    auto& map = m_game->m_map;

    for (sector_i = 0; sector_i < map.m_sectors.size(); ++sector_i) {
        read(count);

        // Due to a bug in m_snext chain management,
        //   this value can differ from the one stored originally.
        existing_count = 0;

        msecnode_prev = nullptr;
        msecnode_next = &map.m_sectors[sector_i].touching_thinglist;
        msecnode = map.m_sectors[sector_i].touching_thinglist;

        // Preserve the m_snext chain, but overwrite the m_things
        while (msecnode) {
            existing_count++;

            // If there are too many, delete the rest of them
            if (existing_count > count) {
                msecnode_prev = msecnode->m_sprev;
                while (msecnode) {
                    SecNode::deleteSecNode(msecnode);

                    if (msecnode_prev)
                        msecnode = msecnode_prev->m_snext;
                    else
                        msecnode = nullptr;
                }

                break;
            }

            msecnode->m_thing = getMobj(read<int64_t>());
            if (!msecnode->m_thing)
                throw std::runtime_error("Mobj not found");

            msecnode_prev = msecnode;
            msecnode_next = &msecnode->m_snext;
            msecnode = msecnode->m_snext;
        }

        // If the count is too low, add the missing msecnodes
        for (i = existing_count; i < count; ++i) {
            msecnode = (SecNode*)std::malloc(sizeof(SecNode));
            msecnode->visited = 0;
            msecnode->m_sector = &map.m_sectors[sector_i];

            msecnode->m_thing = getMobj(read<int64_t>());
            if (!msecnode->m_thing)
                throw std::runtime_error("Mobj not found");

            // This will be filled in below
            msecnode->m_tprev = nullptr;
            msecnode->m_tnext = nullptr;

            // Hook into the chain
            msecnode->m_sprev = msecnode_prev;
            msecnode->m_snext = nullptr;
            *msecnode_next = msecnode;
            msecnode_prev = msecnode;
            msecnode_next = &msecnode->m_snext;
        }
    }

    // The msecnode (sector, thing) pairs are set,
    //   but the m_tnext chains now weave through the wrong msecnodes
    for (auto& thinker : m_game->m_playManager.m_thinkers[th_all]) {
        if (auto mobj = dyn_cast<Mobj>(thinker)) {
            continue;

            // The rewriting going on in this loop reorganizes the m_tnext chains,
            //   so we cannot trust the existing chain length
            read(count);

            mobj->touching_sectorlist = nullptr;
            msecnode_prev = nullptr;
            msecnode_next = &mobj->touching_sectorlist;

            for (i = 0; i < count; ++i) {
                read(sector_i);

                // The sector msecnodes were rewritten above,
                //   so we need to find the actual msecnode match (sector, thing)
                found = false;
                msecnode = map.m_sectors[sector_i].touching_thinglist;
                while (msecnode) {
                    if (msecnode->m_thing == mobj.get()) {
                        found = true;
                        break;
                    }

                    msecnode = msecnode->m_snext;
                }

                if (!found)
                    throw std::runtime_error("mobj missing in sector msecnodes!\n");

                // Rewrite the m_tnext chain with the new msecnodes
                msecnode->m_tprev = msecnode_prev;
                msecnode->m_tnext = nullptr;
                *msecnode_next = msecnode;
                msecnode_prev = msecnode;
                msecnode_next = &msecnode->m_tnext;
            }
        }
    }
}

doom::Mobj* SaveDeserializer::getMobj(int64_t i) {
    if (i == -1)
        return nullptr;
    if (i >= m_game->m_mobjList.size()) {
        throw std::runtime_error("Corrupted savegae");
    }
    return m_game->m_mobjList[i].get();
}

std::shared_ptr<doom::Mobj> SaveDeserializer::getMobjRef(int64_t i) {
    if (i == -1)
        return nullptr;
    if (i >= m_game->m_mobjList.size()) {
        throw std::runtime_error("Corrupted savegae");
    }
    return m_game->m_mobjList[i];
}

bool SaveDeserializer::readFromFile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream.is_open())
        return false;

    m_data = std::vector<uint8_t>((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    m_ptr = m_data.data();
    return true;
}

uint8_t SaveDeserializer::readByte() {
    return *m_ptr++;
}

void SaveDeserializer::read(void* ptr, size_t size) {
    std::memcpy(ptr, m_ptr, size);
    m_ptr += size;
}

template <typename T> T SaveDeserializer::read() {
    T t;
    read<T>(t);
    return t;
}

template <typename T> void SaveDeserializer::read(T& t) {
    read(&t, sizeof(T));
}

void SaveDeserializer::read(doom::Player* player) {
    int id = read<int>();
    read(T_PTR(Player, player), T_SIZE(Player));

    m_game->m_playerInfo[id].m_player = player;

    for (auto& psp : player->psprites) {
        if (!psp.state)
            continue;
        psp.state = &m_game->m_states[(size_t)psp.state];
    }
}

void SaveDeserializer::read(doom::Mobj* mobj) {
    read(T_PTR(Mobj, mobj), T_SIZE(Mobj));
    mobj->floorpic = readLumpTexture();

    mobj->state = &m_game->m_states[(size_t)mobj->state];
    mobj->bprev = nullptr;
    mobj->bnext = nullptr;
    mobj->info = &m_game->m_mobjInfo[mobj->type];
    mobj->linkFromPosition();
    mobj->bprev = nullptr;
    mobj->bnext = nullptr;

    int64_t playerId = (int64_t)mobj->player;
    if (playerId > -1) {
        mobj->player = m_game->m_playerInfo[playerId].m_player;
    } else {
        mobj->player = nullptr;
    }
}

LumpTexture SaveDeserializer::readLumpTexture() {
    uint8_t size = readByte();
    if (size == 0)
        return {};
    char chars[size + 1];
    chars[size] = '\0';
    read(chars, size);
    return WadManager::get()->getTexture(chars);
}

#pragma GCC diagnostic pop