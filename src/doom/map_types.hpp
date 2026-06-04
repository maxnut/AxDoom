#pragma once

#include "doom/bounding_box.hpp"
#include "doom/defs.hpp"
#include "doom/angle.hpp"
#include "doom/play/thinker.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/texture.hpp"
#include "wad/types.hpp"
#include "wad_manager.hpp"
#include <utility>

namespace doom {

class Mobj;
class Map;

using byte = unsigned char;

struct Vertex {
    Vertex() = default;
    Vertex(const wad::Vertex& vertex);

    Fixed m_x, m_y;
    // Fixed m_px, m_py; not sure what this is used for
};

struct DegenMobj {
    Fixed m_x, m_y, m_z;
};

constexpr int NO_TOPTEXTURES =             0x00000001;
constexpr int NO_BOTTOMTEXTURES =          0x00000002;
constexpr int SECTOR_IS_CLOSED =           0x00000004;
constexpr int NULL_SECTOR =                0x00000008;
constexpr int MISSING_TOPTEXTURES =        0x00000010;
constexpr int MISSING_BOTTOMTEXTURES =     0x00000020;
constexpr int SECF_SECRET =                0x00000040;
constexpr int SECF_WASSECRET =             0x00000080;
constexpr int SECF_HIDDEN =                0x00000100;
constexpr int SECF_ENDGODMODE =            0x00000200;
constexpr int SECF_ENDLEVEL =              0x00000400;
constexpr int SECF_DMGTERRAINFX =          0x00000800;
constexpr int SECF_HAZARD =                0x00001000;
constexpr int SECF_DMGUNBLOCKABLE =        0x00002000;
constexpr int SECF_FRICTION =              0x00004000;
constexpr int SECF_PUSH =                  0x00008000;
constexpr int SECF_NOATTACK =              0x00010000;
constexpr int SECF_SILENT =                0x00020000;
constexpr int SECF_LIGHTFLOORABSOLUTE =    0x00040000;
constexpr int SECF_LIGHTCEILINGABSOLUTE =  0x00080000;
constexpr int SECF_DAMAGEFLAGS = (SECF_ENDGODMODE|SECF_ENDLEVEL|SECF_DMGTERRAINFX|SECF_HAZARD|SECF_DMGUNBLOCKABLE);
constexpr int SECF_TRANSFERMASK = (SECF_SECRET|SECF_WASSECRET|SECF_DAMAGEFLAGS|SECF_FRICTION|SECF_PUSH);

struct Damage
{
  short amount;
  byte leakrate;
  byte interval;
};

class Linedef;

struct SecNode {
    Mobj* m_mobj = nullptr;
    bool m_visited = false;
};

struct Split {
    struct Entry {
        ::Vertex* m_vertex = nullptr;
        uint8_t m_mode = 0;
    };
	std::vector<std::shared_ptr<Mesh>> m_affectedMeshes;
	std::vector<Entry> m_affectedVertices;
    std::vector<float> m_baseHeights;
    float m_baseHeight = 0;
};

struct Sector {
    Sector() = default;
    Sector(const wad::Sector& sector);

    void addLine(Linedef* line);
    bool isSpecialSector() const { return special || flags & SECF_SECRET || damage.amount; }
    
    unsigned int flags;    //e6y: instead of .no_toptextures and .no_bottomtextures
    Fixed floorheight;
    Fixed ceilingheight;
    byte soundtraversed;   // 0 = untraversed, 1,2 = sndlines-1
    Mobj *soundtarget;   // thing that made a sound (or null)
    BoundingBox blockbox;       // mapblock bounding box for height changes
    BoundingBox bbox;           // bounding box in map units
    DegenMobj soundorg;  // origin for any sounds played by the sector
    int validcount;        // if == validcount, already checked
    // Needed by GL path to register flats in sector for rendering only once
    //   int gl_validcount;
    std::vector<Mobj*> m_mobjs;

    /* killough 8/28/98: friction is a sector property, not an mobj property.
    * these fields used to be in mobj_t, but presented performance problems
    * when processed as mobj properties. Fix is to make them sector properties.
    */
    int friction = ORIG_FRICTION,movefactor = ORIG_FRICTION_FACTOR;

    // thinker_t for reversable actions
    Thinker* m_floordata = nullptr;    // jff 2/22/98 make thinkers on
    Thinker* m_ceilingdata = nullptr;  // floors, ceilings, and lights independent
    Thinker* m_lightingdata = nullptr;

    // jff 2/26/98 lockout machinery for stairbuilding
    signed char stairlock; // -2 on first locked -1 after thinker done 0 normally
    int prevsec = -1;     // -1 or number of sector for previous step
    int nextsec = -1;     // -1 or number of next step sector

    // killough 3/7/98: support flat heights drawn at another sector's heights
    int heightsec = -1;    // other sector, or -1 if no other sector

    // killough 4/4/98: dynamic colormaps
    short bottommap = 0;
    short midmap = 0;
    short topmap = 0;
    short colormap = 0;

    // list of mobjs that are at least partially in the sector
    // thinglist is a subset of touching_thinglist
    //   struct msecnode_s *touching_thinglist;               // phares 3/14/98
    std::vector<SecNode> m_touchingMobjs;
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
    short lightlevel;
    short special;
    short tag;

    // [kb] For R_FixWiggle
    int cachedheight = 0;
    int scaleindex = 0;

    //e6y
    int INTERP_SectorFloor;
    int INTERP_SectorCeiling;
    int INTERP_FloorPanning;
    int INTERP_CeilingPanning;
    int fakegroup[2];

    // hexen
    // seqtype_t seqType;          // stone, metal, heavy, etc...

    // zdoom
    Fixed gravity = FRACUNIT;
    Damage damage;
    short lightlevel_floor;
    short lightlevel_ceiling;
    Angle floor_rotation = 0;
    Angle ceiling_rotation = 0;
    Fixed floor_xscale = FRACUNIT;
    Fixed floor_yscale = FRACUNIT;
    Fixed ceiling_xscale = FRACUNIT;
    Fixed ceiling_yscale = FRACUNIT;

    std::pair<Split, Split> m_splits;
};

// //
// // The SideDef.
// //

constexpr int SF_LIGHTABSOLUTE =        0x0001;
// #define SF_LIGHTFOG            0x0002
constexpr int SF_NOFAKECONTRAST =       0x0004;
constexpr int SF_SMOOTHLIGHTING =       0x0008;
constexpr int SF_CLIPMIDTEX =           0x0010;
constexpr int SF_WRAPMIDTEX =           0x0020;
// #define SF_NODECALS            0x0040
constexpr int SF_LIGHTABSOLUTETOP =     0x0080;
constexpr int SF_LIGHTABSOLUTEMID =     0x0100;
constexpr int SF_LIGHTABSOLUTEBOTTOM =  0x0200;

struct Sidedef {
    Sidedef() = default;
    Sidedef(const wad::Sidedef& sidedef, Map& map);

    Fixed textureoffset; // add this to the calculated texture column
    Fixed rowoffset;     // add this to the calculated texture top
    LumpTexture toptexture;
    LumpTexture bottomtexture;
    LumpTexture midtexture;
    Sector* sector;      // Sector the SideDef is facing.

    // killough 4/4/98, 4/11/98: highest referencing special linedef's type,
    // or lump number of special effect. Allows texture names to be overloaded
    // for other functions.

    int special;

    int INTERP_WallPanning;

    Fixed textureoffset_top;
    Fixed textureoffset_mid;
    Fixed textureoffset_bottom;
    Fixed rowoffset_top;
    Fixed rowoffset_mid;
    Fixed rowoffset_bottom;

    Fixed scalex_top;
    Fixed scaley_top;
    Fixed scalex_mid;
    Fixed scaley_mid;
    Fixed scalex_bottom;
    Fixed scaley_bottom;

    int lightlevel;
    int lightlevel_top;
    int lightlevel_mid;
    int lightlevel_bottom;
    unsigned short flags;
};

//
// Move clipping aid for LineDefs.
//
enum SlopeType
{
  ST_HORIZONTAL,
  ST_VERTICAL,
  ST_POSITIVE,
  ST_NEGATIVE
};

// typedef byte r_flags_t;
// #define RF_TOP_TILE 0x01 // Upper texture needs tiling
// #define RF_MID_TILE 0x02 // Mid texture needs tiling
// #define RF_BOT_TILE 0x04 // Lower texture needs tiling
// #define RF_IGNORE   0x08 // Renderer can skip this line
// #define RF_CLOSED   0x10 // Line blocks view
// #define RF_ISOLATED 0x20 // Isolated line

enum AutomapStyle
{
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
    Linedef(const wad::Linedef& linedef, Map& map);
        
    Vertex *v1, *v2;     // Vertices, from v1 to v2.
    Fixed dx, dy;        // Precalculated v2 - v1 for side checking.
    float texel_length;
    LineFlags flags;           // Animation related.
    short special;
    short id;
    int32_t sidenum[2];    // Visual appearance: SideDefs.
    BoundingBox m_bbox;       // A bounding box, for the linedef's extent
    SlopeType slopetype; // To aid move clipping.
    Sector *frontsector; // Front and back sector.
    Sector *backsector;
    int validcount;        // if == validcount, already checked
    int validcount2;
    Thinker* specialdata;     // thinker_t for reversable actions
    int r_validcount;      // cph: if == gametic, r_flags already done
    RFlags r_flags;     // cph
    DegenMobj soundorg;  // sound origin for switches/buttons

    // dsda
    byte player_activations;

    // hexen
    // also used in UDMF -- tag -> arg0/id split
    int special_args[5];

    // zdoom
    LineActivation activation;
    byte locknumber;
    AutomapStyle automap_style;
    int health;
    int healthgroup;
    const byte* tranmap;
    float alpha = 1.f;
};

// line activation
constexpr int SPAC_NONE =      0x0000;
constexpr int SPAC_CROSS =     0x0001;
constexpr int SPAC_USE =       0x0002;
constexpr int SPAC_MCROSS =    0x0004;
constexpr int SPAC_IMPACT =    0x0008;
constexpr int SPAC_PUSH =      0x0010;
constexpr int SPAC_PCROSS =    0x0020;
constexpr int SPAC_USEBACK =   0x0040;
constexpr int SPAC_MPUSH =     0x0080;
constexpr int SPAC_MUSE =      0x0100;
constexpr int SPAC_ANYCROSS =  0x0200;
constexpr int SPAC_DAMAGE =    0x0400;
constexpr int SPAC_DEATH =     0x0800;

//
// LineDef attributes.
//

// Solid, is an obstacle.
constexpr int ML_BLOCKING =       0x0001;

// Blocks monsters only.
constexpr int ML_BLOCKMONSTERS =  0x0002;

// Backside will not be drawn if not two sided.
constexpr int ML_TWOSIDED =       0x0004;

// If a texture is pegged, the texture will have
// the end exposed to air held constant at the
// top or bottom of the texture (stairs or pulled
// down things) and will move with a height change
// of one of the neighbor sectors.
// Unpegged textures always have the first row of
// the texture at the top pixel of the line for both
// top and bottom textures (use next to windows).

// upper texture unpegged
constexpr int ML_DONTPEGTOP =     0x0008;

// lower texture unpegged
constexpr int ML_DONTPEGBOTTOM =  0x0010;

// In AutoMap: don't map as two sided: IT'S A SECRET!
constexpr int ML_SECRET =         0x0020;

// Sound rendering: don't let sound cross two of these.
constexpr int ML_SOUNDBLOCK =     0x0040;

// Don't draw on the automap at all.
constexpr int ML_DONTDRAW =       0x0080;

// Set if already seen, thus drawn in automap.
constexpr int ML_MAPPED =         0x0100;

//jff 3/21/98 Set if line absorbs use by player
//allow multiple push/switch triggers to be used on one push
constexpr int ML_PASSUSE =  0x0200;

// Reserved by EE
// SoM 9/02/02: 3D Middletexture flag!
constexpr int ML_ETERNITY =  0x0400;

// haleyjd 05/02/06: Although it was believed until now that a reserved line
// flag was unnecessary, a problem with Ultimate DOOM E2M7 has disproven this
// theory. It has roughly 1000 linedefs with 0xFE00 masked into the flags, so
// making the next line flag reserved and using it to toggle off ALL extended
// flags will preserve compatibility for such maps. I have been told this map
// is one of the first ever created, so it may have something to do with that.
constexpr int ML_RESERVED =  0x0800;

// mbf21
constexpr int ML_BLOCKLANDMONSTERS =  0x1000;
constexpr int ML_BLOCKPLAYERS =       0x2000;

constexpr int ML_VANILLA =  0x01ff;
constexpr int ML_BOOM =     0x03ff;
constexpr int ML_MBF21 =    0x3fff;

// extensions
constexpr int ML_MONSTERSCANACTIVATE =  0x4000; // zdoom
constexpr int ML_BLOCKEVERYTHING =      0x8000; // zdoom

constexpr int ML_REPEATSPECIAL =        0x00010000; // hexen

// udmf
constexpr int ML_CLIPMIDTEX =           0x00020000;
constexpr int ML_BLOCKSIGHT =           0x00040000;
constexpr int ML_BLOCKHITSCAN =         0x00080000;
constexpr int ML_BLOCKPROJECTILES =     0x00100000;
constexpr int ML_BLOCKUSE =             0x00200000;
constexpr int ML_BLOCKFLOATERS =        0x00400000;
constexpr int ML_JUMPOVER =             0x00800000;
constexpr int ML_3DMIDTEX =             0x01000000;
constexpr int ML_3DMIDTEXIMPASSIBLE =   0x02000000;
constexpr int ML_FIRSTSIDEONLY =        0x04000000;
constexpr int ML_REVEALED =             0x08000000;
constexpr int ML_CHECKSWITCHRANGE =     0x10000000;
constexpr int ML_WRAPMIDTEX =           0x20000000;

constexpr unsigned int NO_INDEX = -1;

constexpr int NF_SUBSECTOR =    0x80000000;

struct Blockmap {
    Blockmap() = default;
    Blockmap(const wad::Blockmap& blockmap);

    Fixed m_xOrigin;
    Fixed m_yOrigin;
    int m_columns;
    int m_rows;
    std::vector<std::vector<int>> m_blocklist;
    std::vector<std::vector<Mobj*>> m_mobjs;
};

struct Thing {
    Thing() = default;
    Thing(const wad::Thing& thing);

    short tid;
    Fixed x;
    Fixed y;
    Fixed height;
    short angle;
    short type;
    int options;
    int special;
    int special_args[5];
    Fixed gravity;
    Fixed health;
    float alpha;
};

struct Subsector {
    void initializeDefault(const wad::Subsector& seg, Map& map);
    void initializeV4(const wad::Subsector& seg, Map& map);
    void initializeZNodes(const wad::Subsector& seg, Map& map);

    Sector* sector = nullptr;
    int numlines;
    int firstline;
};

struct Seg {
    Seg() = default;
    void initializeDefault(const wad::Seg& seg, Map& map);
    void initializeV4(const wad::Seg& seg, Map& map);
    void initializeZNodes(const wad::Seg& seg, Map& map);

    Vertex *v1 = nullptr, *v2 = nullptr;
    Sidedef* sidedef;
    Linedef* linedef;
    // Sector references.
    // Could be retrieved from linedef, too
    // (but that would be slower -- killough)
    // backsector is NULL for one sided lines
    Sector *frontsector = nullptr, *backsector = nullptr;
    Fixed offset;
    Angle angle;
    Angle pangle; // re-calculated angle used for rendering
    uint32_t halflength; // fix long wall wobble
};

struct Ssline {
    Seg* seg;
    Linedef* linedef;
    Fixed x1, y1;
    Fixed x2, y2;
    BoundingBox bbox;
};

struct Node {
    void initializeDefault(const wad::Node& node, Map& map);
    void initializeV4(const wad::Node& node, Map& map);
    void initializeZNodes(const wad::Node& node, Map& map);
    void initializeZNodes2(const wad::Node& node, Map& map);

    Fixed x, y, dx, dy;
    Fixed bbox[2][4];
    int children[2];
};
    
using LineActication = unsigned short;

struct LineOpening {
    Fixed m_top;
    Fixed m_bottom;
    Fixed m_range;
    Fixed m_lowfloor;
    Sector* m_frontsector;
    Sector* m_backsector;

    bool m_touchmidtex;
    bool m_abovemidtex;
};

struct Divline {
    Divline() = default;
    Divline(const Linedef& line);

    Fixed m_x;
    Fixed m_y;
    Fixed m_dx;
    Fixed m_dy;
};

struct Intercept {
    Fixed m_frac;           /* along trace line */
    bool m_isaline;
    union {
        Mobj *thing;
        Linedef *line;
    } m_d;
};

}