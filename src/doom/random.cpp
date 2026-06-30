#include "random.hpp"
#include "game.hpp"

namespace doom {

const std::array<unsigned char, 256> RNG::s_doomRndTable = { // 1/19/98 killough -- made const
    0,   8,   109, 220, 222, 241, 149, 107, 75,  248, 254, 140, 16,  66,  74,  21,  211, 47,  80,  242, 154, 27,
    205, 128, 161, 89,  77,  36,  95,  110, 85,  48,  212, 140, 211, 249, 22,  79,  200, 50,  28,  188, 52,  140,
    202, 120, 68,  145, 62,  70,  184, 190, 91,  197, 152, 224, 149, 104, 25,  178, 252, 182, 202, 182, 141, 197,
    4,   81,  181, 242, 145, 42,  39,  227, 156, 198, 225, 193, 219, 93,  122, 175, 249, 0,   175, 143, 70,  239,
    46,  246, 163, 53,  163, 109, 168, 135, 2,   235, 25,  92,  20,  145, 138, 77,  69,  166, 78,  176, 173, 212,
    166, 113, 94,  161, 41,  50,  239, 49,  111, 164, 70,  60,  2,   37,  171, 75,  136, 156, 11,  56,  42,  146,
    138, 229, 73,  146, 77,  61,  98,  196, 135, 106, 63,  197, 195, 86,  96,  203, 113, 101, 170, 247, 181, 113,
    80,  250, 108, 7,   255, 237, 129, 226, 79,  107, 112, 166, 103, 241, 24,  223, 239, 120, 198, 58,  60,  82,
    128, 3,   184, 66,  143, 224, 145, 224, 81,  206, 163, 45,  63,  90,  168, 114, 59,  33,  159, 95,  28,  139,
    123, 98,  125, 196, 15,  70,  194, 253, 54,  14,  109, 226, 71,  17,  161, 93,  186, 87,  244, 138, 20,  52,
    123, 251, 26,  36,  17,  46,  52,  231, 232, 76,  31,  221, 84,  37,  216, 165, 212, 106, 197, 242, 98,  43,
    39,  175, 254, 145, 190, 84,  118, 222, 187, 136, 120, 163, 236, 249};

const std::array<unsigned char, 256> RNG::s_hexenRndTable = {
    201, 1,   243, 19,  18,  42,  183, 203, 101, 123, 154, 137, 34,  118, 10,  216, 135, 246, 0,   107, 133, 229,
    35,  113, 177, 211, 110, 17,  139, 84,  251, 235, 182, 166, 161, 230, 143, 91,  24,  81,  22,  94,  7,   51,
    232, 104, 122, 248, 175, 138, 127, 171, 222, 213, 44,  16,  9,   33,  88,  102, 170, 150, 136, 114, 62,  3,
    142, 237, 6,   252, 249, 56,  74,  30,  13,  21,  180, 199, 32,  132, 187, 234, 78,  210, 46,  131, 197, 8,
    206, 244, 73,  4,   236, 178, 195, 70,  121, 97,  167, 217, 103, 40,  247, 186, 105, 39,  95,  163, 99,  149,
    253, 29,  119, 83,  254, 26,  202, 65,  130, 155, 60,  64,  184, 106, 221, 93,  164, 196, 112, 108, 179, 141,
    54,  109, 11,  126, 75,  165, 191, 227, 87,  225, 156, 15,  98,  162, 116, 79,  169, 140, 190, 205, 168, 194,
    41,  250, 27,  20,  14,  241, 50,  214, 72,  192, 220, 233, 67,  148, 96,  185, 176, 181, 215, 207, 172, 85,
    89,  90,  209, 128, 124, 2,   55,  173, 66,  152, 47,  129, 59,  43,  159, 240, 239, 12,  189, 212, 144, 28,
    200, 77,  219, 198, 134, 228, 45,  92,  125, 151, 5,   53,  255, 52,  68,  245, 160, 158, 61,  86,  58,  82,
    117, 37,  242, 145, 69,  188, 115, 76,  63,  100, 49,  111, 153, 80,  38,  57,  174, 224, 71,  231, 23,  25,
    48,  218, 120, 147, 208, 36,  226, 223, 193, 238, 157, 204, 146, 31};

RNG::RNG(bool hexen, Game& game)
    : m_game(game) {
    m_rndTable = hexen ? s_hexenRndTable : s_doomRndTable;
    clear();
}

int RNG::random(RandomClass rclass) {
    // killough 2/16/98:  We always update both sets of random number
    // generators, to ensure repeatability if the demo_compatibility
    // flag is changed while the program is running. Changing the
    // demo_compatibility flag does not change the sequences generated,
    // only which one is selected from.
    //
    // All of this RNG stuff is tricky as far as demo sync goes --
    // it's like playing with explosives :) Lee
    if (rclass != pr_misc) {
        m_callsThisFrame++;
    }

    int compat = rclass == pr_misc ? (m_prndIndex = (m_prndIndex + 1) & 255) : (m_rndIndex = (m_rndIndex + 1) & 255);

    unsigned long boom;

    // killough 3/31/98:
    // If demo sync insurance is not requested, use
    // much more unstable method by putting everything
    // except pr_misc into pr_all_in_one

    if (rclass != pr_misc && !m_game.m_demoInsurance) { // killough 3/31/98
        rclass = pr_all_in_one;
    }

    boom = m_seed[rclass];

    // killough 3/26/98: add rclass*2 to addend

    m_seed[rclass] = boom * 1664525ul + 221297ul + rclass * 2;

    if (m_game.hasDemoCompatibility())
        return m_rndTable[compat];

    boom >>= 20;

    /* killough 3/30/98: use gametic-levelstarttic to shuffle RNG
   * killough 3/31/98: but only if demo insurance requested,
   * since it's unnecessary for random shuffling otherwise
   * killough 9/29/98: but use basetic now instead of levelstarttic
   * cph - DEMOSYNC - this change makes MBF demos work,
   *       but does it break Boom ones?
   */

    if (m_game.m_demoInsurance)
        boom += m_game.boomLogicTic() * 7;

    return boom & 255;
}

void RNG::clear() {
    unsigned int seed = m_game.m_rngSeed * 2 + 1;
    for (size_t i = 0; i < NUMPRCLASS; i++) {
        m_seed[i] = seed *= 69069ul;
    }
    m_prndIndex = m_rndIndex = 0;
}

int RNG::randomHitscanAngle(RandomClass rclass, Fixed spread) {
    int64_t spread_bam = (spread < 0 ? Fixed(-spread).toAngle() : spread.toAngle());
    int t = random(rclass);
    return (int)((spread_bam * (t - random(rclass))) / 255);
}

int RNG::randomHitscanSlope(RandomClass rclass, Fixed spread) {
    int angle = randomHitscanAngle(rclass, spread);

    if (angle > ANG90)
        return m_game.m_fineTangent[0];
    else if (-angle > ANG90)
        return m_game.m_fineTangent[FINEANGLES / 2 - 1];
    else
        return m_game.m_fineTangent[(ANG90 - angle) >> ANGLETOFINESHIFT];
}

int RNG::subRandom() {
    int r = random(pr_heretic);
    return r - random(pr_heretic);
}

}