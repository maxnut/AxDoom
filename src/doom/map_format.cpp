#include "map_format.hpp"
#include "doom/info.hpp"

namespace doom {

DoomMapFormat::DoomMapFormat() {
    zdoom = false;
    hexen = false;
    polyobjs = false;
    acs = false;
    thing_id = false;
    sndseq = false;
    animdefs = false;
    doublesky = false;
    map99 = false;
    generalized_mask = ~31;
    switch_activation = 0; // not used
    // mapthing_size = sizeof(doom_mapthing_t);
    // maplinedef_size = sizeof(doom_maplinedef_t);
    mt_push = MT_PUSH;
    mt_pull = MT_PULL;
    dn_polyanchor = -1;
    dn_polyspawn_start = -1;
    dn_polyspawn_hurt = -1;
    dn_polyspawn_end = -1;
    visibility = VF_DOOM;
}

}