// #pragma once

// #include "doom/fixed.hpp"
// #include "doom/mobj.hpp"
// #include "doom/play/thinker.hpp"
// #include "wad/types.hpp"

// using byte = unsigned char;

// struct Vertex {
//     Vertex() = default;
//     Vertex(const wad::Vertex& vertex);

//     Fixed m_x, m_y;
//     // Fixed m_px, m_py; not sure what this is used for
// };

// struct DegenMobj : public Thinker {
//     void think() override {}

//     Fixed m_x, m_y, m_z;
// };

// constexpr int NO_TOPTEXTURES =             0x00000001;
// constexpr int NO_BOTTOMTEXTURES =          0x00000002;
// constexpr int SECTOR_IS_CLOSED =           0x00000004;
// constexpr int NULL_SECTOR =                0x00000008;
// constexpr int MISSING_TOPTEXTURES =        0x00000010;
// constexpr int MISSING_BOTTOMTEXTURES =     0x00000020;
// constexpr int SECF_SECRET =                0x00000040;
// constexpr int SECF_WASSECRET =             0x00000080;
// constexpr int SECF_HIDDEN =                0x00000100;
// constexpr int SECF_ENDGODMODE =            0x00000200;
// constexpr int SECF_ENDLEVEL =              0x00000400;
// constexpr int SECF_DMGTERRAINFX =          0x00000800;
// constexpr int SECF_HAZARD =                0x00001000;
// constexpr int SECF_DMGUNBLOCKABLE =        0x00002000;
// constexpr int SECF_FRICTION =              0x00004000;
// constexpr int SECF_PUSH =                  0x00008000;
// constexpr int SECF_NOATTACK =              0x00010000;
// constexpr int SECF_SILENT =                0x00020000;
// constexpr int SECF_LIGHTFLOORABSOLUTE =    0x00040000;
// constexpr int SECF_LIGHTCEILINGABSOLUTE =  0x00080000;
// constexpr int SECF_DAMAGEFLAGS = (SECF_ENDGODMODE|SECF_ENDLEVEL|SECF_DMGTERRAINFX|SECF_HAZARD|SECF_DMGUNBLOCKABLE);
// constexpr int SECF_TRANSFERMASK = (SECF_SECRET|SECF_WASSECRET|SECF_DAMAGEFLAGS|SECF_FRICTION|SECF_PUSH);

// // typedef struct
// // {
// //   short amount;
// //   byte leakrate;
// //   byte interval;
// // } damage_t;

// struct Sector
// {
//   unsigned int flags;    //e6y: instead of .no_toptextures and .no_bottomtextures
//   Fixed floorheight;
//   Fixed ceilingheight;
//   byte soundtraversed;   // 0 = untraversed, 1,2 = sndlines-1
//   Mobj *soundtarget;   // thing that made a sound (or null)
//   int blockbox[4];       // mapblock bounding box for height changes
//   int bbox[4];           // bounding box in map units
//   DegenMobj soundorg;  // origin for any sounds played by the sector
//   int validcount;        // if == validcount, already checked
//   // Needed by GL path to register flats in sector for rendering only once
//   int gl_validcount;
// //   mobj_t *thinglist;     // list of mobjs in sector

//   /* killough 8/28/98: friction is a sector property, not an mobj property.
//    * these fields used to be in mobj_t, but presented performance problems
//    * when processed as mobj properties. Fix is to make them sector properties.
//    */
//   int friction,movefactor;

//   // thinker_t for reversable actions
//   void *floordata;    // jff 2/22/98 make thinkers on
//   void *ceilingdata;  // floors, ceilings, and lights independent
//   void *lightingdata;

//   // jff 2/26/98 lockout machinery for stairbuilding
//   signed char stairlock; // -2 on first locked -1 after thinker done 0 normally
//   int prevsec;     // -1 or number of sector for previous step
//   int nextsec;     // -1 or number of next step sector

//   // killough 3/7/98: support flat heights drawn at another sector's heights
//   int heightsec;    // other sector, or -1 if no other sector

//   // killough 4/4/98: dynamic colormaps
//   short bottommap;
//   short midmap;
//   short topmap;
//   short colormap;

//   // list of mobjs that are at least partially in the sector
//   // thinglist is a subset of touching_thinglist
// //   struct msecnode_s *touching_thinglist;               // phares 3/14/98
//     std::vector<Mobj*> m_touchingMobjs;

//   int linecount;
//   struct line_s **lines;

//   int floorsky;
//   int ceilingsky;

//   // killough 3/7/98: floor and ceiling texture offsets
//   Fixed   floor_xoffs,   floor_yoffs;
//   Fixed ceiling_xoffs, ceiling_yoffs;

//   // killough 4/11/98: support for lightlevels coming from another sector
//   int floorlightsec, ceilinglightsec;

//   short floorpic;
//   short ceilingpic;
//   short lightlevel;
//   short special;
//   short tag;

//   // [kb] For R_FixWiggle
//   int cachedheight;
//   int scaleindex;

//   //e6y
//   int INTERP_SectorFloor;
//   int INTERP_SectorCeiling;
//   int INTERP_FloorPanning;
//   int INTERP_CeilingPanning;
//   int fakegroup[2];

//   // hexen
//   seqtype_t seqType;          // stone, metal, heavy, etc...

//   // zdoom
//   Fixed gravity;
//   damage_t damage;
//   short lightlevel_floor;
//   short lightlevel_ceiling;
//   angle_t floor_rotation;
//   angle_t ceiling_rotation;
//   Fixed floor_xscale;
//   Fixed floor_yscale;
//   Fixed ceiling_xscale;
//   Fixed ceiling_yscale;
// } sector_t;

// //
// // The SideDef.
// //

// #define SF_LIGHTABSOLUTE       0x0001
// // #define SF_LIGHTFOG            0x0002
// #define SF_NOFAKECONTRAST      0x0004
// #define SF_SMOOTHLIGHTING      0x0008
// #define SF_CLIPMIDTEX          0x0010
// #define SF_WRAPMIDTEX          0x0020
// // #define SF_NODECALS            0x0040
// #define SF_LIGHTABSOLUTETOP    0x0080
// #define SF_LIGHTABSOLUTEMID    0x0100
// #define SF_LIGHTABSOLUTEBOTTOM 0x0200

// typedef struct
// {
//   Fixed textureoffset; // add this to the calculated texture column
//   Fixed rowoffset;     // add this to the calculated texture top
//   short toptexture;      // Texture indices. We do not maintain names here.
//   short bottomtexture;
//   short midtexture;
//   sector_t* sector;      // Sector the SideDef is facing.

//   // killough 4/4/98, 4/11/98: highest referencing special linedef's type,
//   // or lump number of special effect. Allows texture names to be overloaded
//   // for other functions.

//   int special;

//   int INTERP_WallPanning;

//   Fixed textureoffset_top;
//   Fixed textureoffset_mid;
//   Fixed textureoffset_bottom;
//   Fixed rowoffset_top;
//   Fixed rowoffset_mid;
//   Fixed rowoffset_bottom;

//   Fixed scalex_top;
//   Fixed scaley_top;
//   Fixed scalex_mid;
//   Fixed scaley_mid;
//   Fixed scalex_bottom;
//   Fixed scaley_bottom;

//   int lightlevel;
//   int lightlevel_top;
//   int lightlevel_mid;
//   int lightlevel_bottom;
//   unsigned short flags;
// } side_t;

// //
// // Move clipping aid for LineDefs.
// //
// typedef enum
// {
//   ST_HORIZONTAL,
//   ST_VERTICAL,
//   ST_POSITIVE,
//   ST_NEGATIVE
// } slopetype_t;

// typedef byte r_flags_t;
// #define RF_TOP_TILE 0x01 // Upper texture needs tiling
// #define RF_MID_TILE 0x02 // Mid texture needs tiling
// #define RF_BOT_TILE 0x04 // Lower texture needs tiling
// #define RF_IGNORE   0x08 // Renderer can skip this line
// #define RF_CLOSED   0x10 // Line blocks view
// #define RF_ISOLATED 0x20 // Isolated line

// typedef enum
// {
//   ams_default,
//   ams_one_sided,
//   ams_two_sided,
//   ams_floor_diff,
//   ams_ceiling_diff,
//   ams_extra_floor,
//   ams_special,
//   ams_secret,
//   ams_unseen,
//   ams_locked,
//   ams_teleport,
//   ams_exit,
//   ams_exit_secret,
//   ams_unseen_secret,
//   ams_portal,

//   ams_invisible,
//   ams_revealed_secret,
//   ams_closed_door,
// } automap_style_t;

// typedef unsigned short line_activation_t;
// typedef unsigned int line_flags_t;

// typedef struct line_s
// {
//   int iLineID;           // proff 04/05/2000: needed for OpenGL
//   vertex_t *v1, *v2;     // Vertices, from v1 to v2.
//   Fixed dx, dy;        // Precalculated v2 - v1 for side checking.
//   float texel_length;
//   line_flags_t flags;           // Animation related.
//   short special;
//   short id;
//   int32_t sidenum[2];    // Visual appearance: SideDefs.
//   Fixed bbox[4];       // A bounding box, for the linedef's extent
//   slopetype_t slopetype; // To aid move clipping.
//   sector_t *frontsector; // Front and back sector.
//   sector_t *backsector;
//   int validcount;        // if == validcount, already checked
//   int validcount2;
//   void *specialdata;     // thinker_t for reversable actions
//   int r_validcount;      // cph: if == gametic, r_flags already done
//   r_flags_t r_flags;     // cph
//   degenmobj_t soundorg;  // sound origin for switches/buttons

//   // dsda
//   byte player_activations;

//   // hexen
//   // also used in UDMF -- tag -> arg0/id split
//   int special_args[5];

//   // zdoom
//   line_activation_t activation;
//   byte locknumber;
//   automap_style_t automap_style;
//   int health;
//   int healthgroup;
//   const byte* tranmap;
//   float alpha;
// } line_t;