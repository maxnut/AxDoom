#pragma once

#include "doom/bounding_box.hpp"
#include "doom/defs.hpp"
#include "doom/angle.hpp"
#include "doom/play/thinker.hpp"
#include "doom/sounds.hpp"
#include "split.hpp"
#include "wad/types.hpp"
#include "wm_types.hpp"

class SidedefData;

namespace doom {

class Mobj;
class Map;
class NewSpecial;

using byte = unsigned char;

struct Vertex {
    Vertex() = default;
    Vertex(const wad::Vertex& vertex);

    Fixed m_x = 0, m_y = 0;
    // Fixed m_px, m_py; not sure what this is used for
    uint32_t m_index = 0;
};

struct DegenMobj : public SoundOrigin {
    Fixed getX() const override { return m_x; }
    Fixed getY() const override { return m_y; }
    Fixed getZ() const override { return m_z; }

    Fixed m_x = 0, m_y = 0, m_z = 0;
};

constexpr int NO_TOPTEXTURES = 0x00000001;
constexpr int NO_BOTTOMTEXTURES = 0x00000002;
constexpr int SECTOR_IS_CLOSED = 0x00000004;
constexpr int NULL_SECTOR = 0x00000008;
constexpr int MISSING_TOPTEXTURES = 0x00000010;
constexpr int MISSING_BOTTOMTEXTURES = 0x00000020;
constexpr int SECF_SECRET = 0x00000040;
constexpr int SECF_WASSECRET = 0x00000080;
constexpr int SECF_HIDDEN = 0x00000100;
constexpr int SECF_ENDGODMODE = 0x00000200;
constexpr int SECF_ENDLEVEL = 0x00000400;
constexpr int SECF_DMGTERRAINFX = 0x00000800;
constexpr int SECF_HAZARD = 0x00001000;
constexpr int SECF_DMGUNBLOCKABLE = 0x00002000;
constexpr int SECF_FRICTION = 0x00004000;
constexpr int SECF_PUSH = 0x00008000;
constexpr int SECF_NOATTACK = 0x00010000;
constexpr int SECF_SILENT = 0x00020000;
constexpr int SECF_LIGHTFLOORABSOLUTE = 0x00040000;
constexpr int SECF_LIGHTCEILINGABSOLUTE = 0x00080000;
constexpr int SECF_DAMAGEFLAGS =
    (SECF_ENDGODMODE | SECF_ENDLEVEL | SECF_DMGTERRAINFX | SECF_HAZARD | SECF_DMGUNBLOCKABLE);
constexpr int SECF_TRANSFERMASK = (SECF_SECRET | SECF_WASSECRET | SECF_DAMAGEFLAGS | SECF_FRICTION | SECF_PUSH);

struct Damage {
    short amount = 0;
    byte leakrate = 0;
    byte interval = 0;
};

class Linedef;
class Player;

struct SecNode {
    static SecNode* allocate();
    static SecNode* deleteSecNode(SecNode* node);
    static void deleteSecNodeList(SecNode* node);

    Sector* m_sector = nullptr; // a sector containing this object
    Mobj* m_thing = nullptr; // this object
    SecNode* m_tprev = nullptr; // prev msecnode_t for this thing
    SecNode* m_tnext = nullptr; // next msecnode_t for this thing
    SecNode* m_sprev = nullptr; // prev msecnode_t for this sector
    SecNode* m_snext = nullptr; // next msecnode_t for this sector
    bool visited = false; // killough 4/4/98, 4/7/98: used in search algorithms
};

struct Sector {
    Sector() = default;
    Sector(const wad::Sector& sector);

    void addLine(Linedef* line);
    void resetSpecial();
    void transferSpecial(NewSpecial& newSpecial);
    void copySpecial(Sector& other);
    bool isSpecialSector() const { return special || flags & SECF_SECRET || damage.amount; }
    bool isSecret() const { return flags & SECF_SECRET; }
    bool wasSecret() const { return flags & SECF_WASSECRET; }
    bool isRevealedSecret() const { return wasSecret() && !isSecret(); }
    short getFloorLightLevel();
    short getCeilingLightLevel();
    void collectSecretCommon(Player* player);
    void collectSecretVanilla(Player* player);
    void collectSecretBoom(Player* player);

    unsigned int flags = 0; //e6y: instead of .no_toptextures and .no_bottomtextures
    Fixed floorheight = 0;
    Fixed ceilingheight = 0;
    byte soundtraversed = 0; // 0 = untraversed, 1,2 = sndlines-1
    Mobj* soundtarget = nullptr; // thing that made a sound (or null)
    BoundingBox blockbox; // mapblock bounding box for height changes
    BoundingBox bbox; // bounding box in map units
    DegenMobj soundorg; // origin for any sounds played by the sector
    int validcount = 0; // if == validcount, already checked
    // Needed by GL path to register flats in sector for rendering only once
    //   int gl_validcount;
    Mobj* thinglist = nullptr;

    /* killough 8/28/98: friction is a sector property, not an mobj property.
    * these fields used to be in mobj_t, but presented performance problems
    * when processed as mobj properties. Fix is to make them sector properties.
    */
    int friction = ORIG_FRICTION, movefactor = ORIG_FRICTION_FACTOR;

    // thinker_t for reversable actions
    Thinker* m_floordata = nullptr; // jff 2/22/98 make thinkers on
    Thinker* m_ceilingdata = nullptr; // floors, ceilings, and lights independent
    Thinker* m_lightingdata = nullptr;

    // jff 2/26/98 lockout machinery for stairbuilding
    signed char stairlock; // -2 on first locked -1 after thinker done 0 normally
    int prevsec = -1; // -1 or number of sector for previous step
    int nextsec = -1; // -1 or number of next step sector

    // killough 3/7/98: support flat heights drawn at another sector's heights
    int heightsec = -1; // other sector, or -1 if no other sector

    // killough 4/4/98: dynamic colormaps
    short bottommap = 0;
    short midmap = 0;
    short topmap = 0;
    short colormap = 0;

    // list of mobjs that are at least partially in the sector
    // thinglist is a subset of touching_thinglist
    SecNode* touching_thinglist = nullptr; // phares 3/14/98
    std::vector<Linedef*> m_lines;

    int floorsky = 0;
    int ceilingsky = 0;

    // killough 3/7/98: floor and ceiling texture offsets
    Fixed floor_xoffs = 0, floor_yoffs = 0;
    Fixed ceiling_xoffs = 0, ceiling_yoffs = 0;

    // killough 4/11/98: support for lightlevels coming from another sector
    int floorlightsec = -1, ceilinglightsec = -1;

    LumpTexture floorpic;
    LumpTexture ceilingpic;
    short lightlevel = 0;
    short special = 0;
    short tag = 0;

    // [kb] For R_FixWiggle
    int cachedheight = 0;
    int scaleindex = 0;

    //e6y
    int INTERP_SectorFloor = 0;
    int INTERP_SectorCeiling = 0;
    int INTERP_FloorPanning = 0;
    int INTERP_CeilingPanning = 0;
    std::array<int, 2> fakegroup{};

    // hexen
    // seqtype_t seqType;          // stone, metal, heavy, etc...

    // zdoom
    Fixed gravity = FRACUNIT;
    Damage damage;
    short lightlevel_floor = 0;
    short lightlevel_ceiling = 0;
    Angle floor_rotation = 0;
    Angle ceiling_rotation = 0;
    Fixed floor_xscale = FRACUNIT;
    Fixed floor_yscale = FRACUNIT;
    Fixed ceiling_xscale = FRACUNIT;
    Fixed ceiling_yscale = FRACUNIT;

    Split m_split;

    uint32_t m_sectorIndex = 0;
    std::vector<Sector*> m_heightUsers;
};

// //
// // The SideDef.
// //

constexpr int SF_LIGHTABSOLUTE = 0x0001;
// #define SF_LIGHTFOG            0x0002
constexpr int SF_NOFAKECONTRAST = 0x0004;
constexpr int SF_SMOOTHLIGHTING = 0x0008;
constexpr int SF_CLIPMIDTEX = 0x0010;
constexpr int SF_WRAPMIDTEX = 0x0020;
// #define SF_NODECALS            0x0040
constexpr int SF_LIGHTABSOLUTETOP = 0x0080;
constexpr int SF_LIGHTABSOLUTEMID = 0x0100;
constexpr int SF_LIGHTABSOLUTEBOTTOM = 0x0200;

struct Sidedef {
    Sidedef() = default;
    Sidedef(const wad::Sidedef& sidedef, Map& map);

    Fixed textureoffset = 0; // add this to the calculated texture column
    Fixed rowoffset = 0; // add this to the calculated texture top
    LumpTexture toptexture;
    LumpTexture bottomtexture;
    LumpTexture midtexture;
    Sector* sector = nullptr; // Sector the SideDef is facing.

    // killough 4/4/98, 4/11/98: highest referencing special linedef's type,
    // or lump number of special effect. Allows texture names to be overloaded
    // for other functions.

    int special = 0;

    int INTERP_WallPanning = 0;

    Fixed textureoffset_top = 0;
    Fixed textureoffset_mid = 0;
    Fixed textureoffset_bottom = 0;
    Fixed rowoffset_top = 0;
    Fixed rowoffset_mid = 0;
    Fixed rowoffset_bottom = 0;

    Fixed scalex_top = 0;
    Fixed scaley_top = 0;
    Fixed scalex_mid = 0;
    Fixed scaley_mid = 0;
    Fixed scalex_bottom = 0;
    Fixed scaley_bottom = 0;

    int lightlevel = 0;
    int lightlevel_top = 0;
    int lightlevel_mid = 0;
    int lightlevel_bottom = 0;
    unsigned short flags = 0;

    uint32_t m_index = 0;
    SidedefData* m_gpuData = nullptr;
};

//
// Move clipping aid for LineDefs.
//
enum SlopeType { ST_HORIZONTAL, ST_VERTICAL, ST_POSITIVE, ST_NEGATIVE };

// typedef byte r_flags_t;
// #define RF_TOP_TILE 0x01 // Upper texture needs tiling
// #define RF_MID_TILE 0x02 // Mid texture needs tiling
// #define RF_BOT_TILE 0x04 // Lower texture needs tiling
// #define RF_IGNORE   0x08 // Renderer can skip this line
// #define RF_CLOSED   0x10 // Line blocks view
// #define RF_ISOLATED 0x20 // Isolated line

enum AutomapStyle {
    ams_default,
    ams_one_sided,
    ams_two_sided,
    ams_floor_diff,
    ams_ceiling_diff,
    ams_extra_floor,
    ams_special,
    ams_secret,
    ams_unseen,
    ams_locked,
    ams_teleport,
    ams_exit,
    ams_exit_secret,
    ams_unseen_secret,
    ams_portal,

    ams_invisible,
    ams_revealed_secret,
    ams_closed_door,
};

using LineActivation = unsigned short;
using LineFlags = unsigned int;
using RFlags = byte;

struct Linedef {
    Linedef() = default;
    Linedef(const wad::Linedef& linedef, Map& map);

    Vertex *v1 = nullptr, *v2 = nullptr; // Vertices, from v1 to v2.
    Fixed dx = 0, dy = 0; // Precalculated v2 - v1 for side checking.
    float texel_length = 0;
    LineFlags flags = 0; // Animation related.
    short special = 0;
    short id = 0;
    std::array<int32_t, 2> sidenum; // Visual appearance: SideDefs.
    BoundingBox m_bbox; // A bounding box, for the linedef's extent
    SlopeType slopetype = ST_HORIZONTAL; // To aid move clipping.
    Sector* frontsector = nullptr; // Front and back sector.
    Sector* backsector = nullptr;
    int validcount = 0; // if == validcount, already checked
    int validcount2 = 0;
    Thinker* specialdata = nullptr; // thinker_t for reversable actions
    int r_validcount = 0; // cph: if == gametic, r_flags already done
    RFlags r_flags = 0; // cph
    DegenMobj soundorg; // sound origin for switches/buttons

    // dsda
    byte player_activations = 0;

    // hexen
    // also used in UDMF -- tag -> arg0/id split
    std::array<int, 5> special_args;

    // zdoom
    LineActivation activation = 0;
    byte locknumber = 0;
    AutomapStyle automap_style = ams_default;
    int health = 0;
    int healthgroup = 0;
    const byte* tranmap = nullptr;
    float alpha = 1.f;

    uint32_t m_linedefIndex = 0;
};

// line activation
constexpr int SPAC_NONE = 0x0000;
constexpr int SPAC_CROSS = 0x0001;
constexpr int SPAC_USE = 0x0002;
constexpr int SPAC_MCROSS = 0x0004;
constexpr int SPAC_IMPACT = 0x0008;
constexpr int SPAC_PUSH = 0x0010;
constexpr int SPAC_PCROSS = 0x0020;
constexpr int SPAC_USEBACK = 0x0040;
constexpr int SPAC_MPUSH = 0x0080;
constexpr int SPAC_MUSE = 0x0100;
constexpr int SPAC_ANYCROSS = 0x0200;
constexpr int SPAC_DAMAGE = 0x0400;
constexpr int SPAC_DEATH = 0x0800;

//
// LineDef attributes.
//

// Solid, is an obstacle.
constexpr int ML_BLOCKING = 0x0001;

// Blocks monsters only.
constexpr int ML_BLOCKMONSTERS = 0x0002;

// Backside will not be drawn if not two sided.
constexpr int ML_TWOSIDED = 0x0004;

// If a texture is pegged, the texture will have
// the end exposed to air held constant at the
// top or bottom of the texture (stairs or pulled
// down things) and will move with a height change
// of one of the neighbor sectors.
// Unpegged textures always have the first row of
// the texture at the top pixel of the line for both
// top and bottom textures (use next to windows).

// upper texture unpegged
constexpr int ML_DONTPEGTOP = 0x0008;

// lower texture unpegged
constexpr int ML_DONTPEGBOTTOM = 0x0010;

// In AutoMap: don't map as two sided: IT'S A SECRET!
constexpr int ML_SECRET = 0x0020;

// Sound rendering: don't let sound cross two of these.
constexpr int ML_SOUNDBLOCK = 0x0040;

// Don't draw on the automap at all.
constexpr int ML_DONTDRAW = 0x0080;

// Set if already seen, thus drawn in automap.
constexpr int ML_MAPPED = 0x0100;

//jff 3/21/98 Set if line absorbs use by player
//allow multiple push/switch triggers to be used on one push
constexpr int ML_PASSUSE = 0x0200;

// Reserved by EE
// SoM 9/02/02: 3D Middletexture flag!
constexpr int ML_ETERNITY = 0x0400;

// haleyjd 05/02/06: Although it was believed until now that a reserved line
// flag was unnecessary, a problem with Ultimate DOOM E2M7 has disproven this
// theory. It has roughly 1000 linedefs with 0xFE00 masked into the flags, so
// making the next line flag reserved and using it to toggle off ALL extended
// flags will preserve compatibility for such maps. I have been told this map
// is one of the first ever created, so it may have something to do with that.
constexpr int ML_RESERVED = 0x0800;

// mbf21
constexpr int ML_BLOCKLANDMONSTERS = 0x1000;
constexpr int ML_BLOCKPLAYERS = 0x2000;

constexpr int ML_VANILLA = 0x01ff;
constexpr int ML_BOOM = 0x03ff;
constexpr int ML_MBF21 = 0x3fff;

// extensions
constexpr int ML_MONSTERSCANACTIVATE = 0x4000; // zdoom
constexpr int ML_BLOCKEVERYTHING = 0x8000; // zdoom

constexpr int ML_REPEATSPECIAL = 0x00010000; // hexen

// udmf
constexpr int ML_CLIPMIDTEX = 0x00020000;
constexpr int ML_BLOCKSIGHT = 0x00040000;
constexpr int ML_BLOCKHITSCAN = 0x00080000;
constexpr int ML_BLOCKPROJECTILES = 0x00100000;
constexpr int ML_BLOCKUSE = 0x00200000;
constexpr int ML_BLOCKFLOATERS = 0x00400000;
constexpr int ML_JUMPOVER = 0x00800000;
constexpr int ML_3DMIDTEX = 0x01000000;
constexpr int ML_3DMIDTEXIMPASSIBLE = 0x02000000;
constexpr int ML_FIRSTSIDEONLY = 0x04000000;
constexpr int ML_REVEALED = 0x08000000;
constexpr int ML_CHECKSWITCHRANGE = 0x10000000;
constexpr int ML_WRAPMIDTEX = 0x20000000;

constexpr unsigned int NO_INDEX = -1;

constexpr int NF_SUBSECTOR = 0x80000000;

struct Blockmap {
    Blockmap() = default;
    Blockmap(const wad::Blockmap& blockmap);

    Fixed m_xOrigin = 0;
    Fixed m_yOrigin = 0;
    Fixed m_xNeg = 0;
    Fixed m_yNeg = 0;
    int m_columns = 0;
    int m_rows = 0;
    std::vector<std::vector<int>> m_blocklist;
    std::vector<Mobj*> m_blocklinks;
};

struct Thing {
    Thing() = default;
    Thing(const wad::Thing& thing);

    short tid = 0;
    Fixed x = 0;
    Fixed y = 0;
    Fixed height = 0;
    short angle = 0;
    short type = 0;
    int options = 0;
    int special = 0;
    std::array<int, 5> special_args{};
    Fixed gravity = 0;
    Fixed health = 0;
    float alpha = 0;
};

struct PolyObj;

struct Subsector {
    void initializeDefault(const wad::Subsector& seg, Map& map);
    void initializeV4(const wad::Subsector& seg, Map& map);
    void initializeZNodes(const wad::Subsector& seg, Map& map);

    Sector* sector = nullptr;
    int numlines = 0;
    int firstline = 0;
    PolyObj* poly = nullptr;
};

struct Seg {
    Seg() = default;
    void initializeDefault(const wad::Seg& seg, Map& map, size_t i);
    void initializeV4(const wad::Seg& seg, Map& map, size_t i);
    void initializeZNodes(const wad::Seg& seg, Map& map, size_t i);

    Vertex *v1 = nullptr, *v2 = nullptr;
    Sidedef* sidedef = nullptr;
    Linedef* linedef = nullptr;
    // Sector references.
    // Could be retrieved from linedef, too
    // (but that would be slower -- killough)
    // backsector is NULL for one sided lines
    Sector *frontsector = nullptr, *backsector = nullptr;
    Fixed offset = 0;
    Angle angle = 0;
    Angle pangle = 0; // re-calculated angle used for rendering
    uint32_t halflength = 0; // fix long wall wobble
};

struct Ssline {
    Seg* seg = nullptr;
    Linedef* linedef = nullptr;
    Fixed x1 = 0, y1 = 0;
    Fixed x2 = 0, y2 = 0;
    BoundingBox bbox;
};

struct Node {
    void initializeDefault(const wad::Node& node, Map& map);
    void initializeV4(const wad::Node& node, Map& map);
    void initializeZNodes(const wad::Node& node, Map& map);
    void initializeZNodes2(const wad::Node& node, Map& map);

    Fixed x = 0, y = 0, dx = 0, dy = 0;
    std::array<std::array<Fixed, 4>, 2> bbox{};
    std::array<int, 2> children{};
};

using LineActication = unsigned short;

struct LineOpening {
    Fixed m_top = 0;
    Fixed m_bottom = 0;
    Fixed m_range = 0;
    Fixed m_lowfloor = 0;
    Sector* m_frontsector = nullptr;
    Sector* m_backsector = nullptr;

    bool m_touchmidtex = 0;
    bool m_abovemidtex = 0;
};

struct Divline {
    Divline() = default;
    Divline(const Linedef& line);

    Fixed m_x = 0;
    Fixed m_y = 0;
    Fixed m_dx = 0;
    Fixed m_dy = 0;
};

struct Intercept {
    Fixed m_frac = 0; /* along trace line */
    bool m_isaline = 0;
    union {
        Mobj* thing;
        Linedef* line;
    } m_d;
};

struct LineOfSight {
    Fixed sightzstart = 0, t2x = 0, t2y = 0; // eye z of looker
    Divline strace{}; // from t1 to t2
    Fixed topslope = 0, bottomslope = 0; // slopes to top and bottom of target
    BoundingBox bbox{};
    Fixed maxz = 0, minz = 0; // cph - z optimisations for 2sided lines
};

struct PolyObj {
    int numsegs = 0;
    Seg** segs = 0;
    DegenMobj startSpot;
    Vertex* originalPts = nullptr; // used as the base for the rotations
    Vertex* prevPts = nullptr; // use to restore the old point values
    Angle angle = 0;
    int tag = 0; // reference tag assigned in HereticEd
    BoundingBox bbox{};
    int validcount = 0;
    int validcount2 = 0;
    bool crush = 0; // should the polyobj attempt to crush mobjs?
    bool hurt = 0;
    int seqType = 0;
    Fixed size = 0; // polyobj size (area of POLY_AREAUNIT == size of FRACUNIT)
    void* specialdata = nullptr; // pointer a thinker, if the poly is moving
    Subsector* subsector = nullptr;
};

struct PolyBlock {
    PolyObj* polyobj = nullptr;
    PolyBlock* prev = nullptr;
    PolyBlock* next = nullptr;
};

#define PO_LINE_START 1 // polyobj line start special
#define PO_LINE_EXPLICIT 5

struct Bomb {
    Mobj* source = nullptr;
    Mobj* spot = nullptr;
    int damage = 0;
    int distance = 0;
    int flags = 0;
};

}