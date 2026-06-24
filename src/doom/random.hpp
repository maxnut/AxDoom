#pragma once

#include "doom/fixed.hpp"
#include <array>

namespace doom {

enum RandomClass {
  pr_skullfly,                // #1
  pr_damage,                  // #2
  pr_crush,                   // #3
  pr_genlift,                 // #4
  pr_killtics,                // #5
  pr_damagemobj,              // #6
  pr_painchance,              // #7
  pr_lights,                  // #8
  pr_explode,                 // #9
  pr_respawn,                 // #10
  pr_lastlook,                // #11
  pr_spawnthing,              // #12
  pr_spawnpuff,               // #13
  pr_spawnblood,              // #14
  pr_missile,                 // #15
  pr_shadow,                  // #16
  pr_plats,                   // #17
  pr_punch,                   // #18
  pr_punchangle,              // #19
  pr_saw,                     // #20
  pr_plasma,                  // #21
  pr_gunshot,                 // #22
  pr_misfire,                 // #23
  pr_shotgun,                 // #24
  pr_bfg,                     // #25
  pr_slimehurt,               // #26
  pr_dmspawn,                 // #27
  pr_missrange,               // #28
  pr_trywalk,                 // #29
  pr_newchase,                // #30
  pr_newchasedir,             // #31
  pr_see,                     // #32
  pr_facetarget,              // #33
  pr_posattack,               // #34
  pr_sposattack,              // #35
  pr_cposattack,              // #36
  pr_spidrefire,              // #37
  pr_troopattack,             // #38
  pr_sargattack,              // #39
  pr_headattack,              // #40
  pr_bruisattack,             // #41
  pr_tracer,                  // #42
  pr_skelfist,                // #43
  pr_scream,                  // #44
  pr_brainscream,             // #45
  pr_cposrefire,              // #46
  pr_brainexp,                // #47
  pr_spawnfly,                // #48
  pr_misc,                    // #49
  pr_all_in_one,              // #50
  /* CPhipps - new entries from MBF, mostly unused for now */
  pr_opendoor,                // #51
  pr_targetsearch,            // #52
  pr_friends,                 // #53
  pr_threshold,               // #54
  pr_skiptarget,              // #55
  pr_enemystrafe,             // #56
  pr_avoidcrush,              // #57
  pr_stayonlift,              // #58
  pr_helpfriend,              // #59
  pr_dropoff,                 // #60
  pr_randomjump,              // #61
  pr_defect,                  // #62  // Start new entries -- add new entries below
  pr_heretic,                 // #63
  pr_mbf21,                   // #64
  pr_hexen,                   // #65

  // End of new entries
  NUMPRCLASS               // MUST be last item in list
};

class Game;

class RNG {
public:
    RNG(bool hexen, Game& game);

    int random(RandomClass rclass);
    int mrandom() { return random(pr_misc); }
    int randomHitscanAngle(RandomClass rclass, Fixed spread);
    int randomHitscanSlope(RandomClass rclass, Fixed spread);
    int hitDice(int a) { return (1+(random(pr_heretic)&7)) * a; }
    int subRandom();
    void clear();

public:
    size_t m_callsThisFrame = 0;

private:
    std::array<unsigned int, NUMPRCLASS> m_seed;
    std::array<unsigned char, 256> m_rndTable;
    int m_rndIndex = 0, m_prndIndex = 0;
    Game& m_game;

    static const std::array<unsigned char, 256> s_doomRndTable;
    static const std::array<unsigned char, 256> s_hexenRndTable;
};

}