#include "status_bar.hpp"
#include "app.hpp"
#include "color_range.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "text_color.hpp"
#include "doom/game.hpp"

#include <format>

using namespace doom;
using namespace TextColor;

StatusBar::StatusBar(GUIRenderer& guiRenderer, doom::Game* game)
    : m_guiRenderer(guiRenderer)
    , m_game(game) {
    WadManager* wm = WadManager::get();

    int i, facenum;
    char namebuf[9];
    // cph - macro that either acquires a pointer and lock for a lump, or
    // unlocks it. var is referenced exactly once in either case, so ++ in arg works

    // Load the numbers, tall and short
    for (i = 0; i < 10; i++) {
        m_tallnum[i] = wm->getTexture(std::format("STTNUM{}", i));
        m_shortnum[i] = wm->getTexture(std::format("STYSNUM{}", i));
    }

    // Load percent key.
    m_tallPercent = wm->getTexture("STTPRCNT");

    // key cards
    for (i = 0; i < DOOM_NUMCARDS + 3; i++) //jff 2/23/98 show both keys too
    {
        m_keys[i] = wm->getTexture(std::format("STKEYS{}", i));
    }

    //e6y: status bar background
    m_background = wm->getTexture("STBAR");
    // m_border = wm->getTexture("brdr_b");

    // arms background
    m_armsBg = wm->getTexture("STARMS");

    // arms ownership widgets
    for (i = 0; i < 6; i++) {
        // gray #
        m_arms[i][0] = wm->getTexture(std::format("STGNUM{}", i + 2));

        // yellow #
        m_arms[i][1] = m_shortnum[i + 2];
    }

    // face backgrounds for different color players
    // killough 3/7/98: add better support for spy mode by loading all
    // player face backgrounds and using displayplayer to choose them:
    m_faceBack = wm->getTexture("STFB0");

    // face states
    facenum = 0;
    for (i = 0; i < ST_NUMPAINFACES; i++) {
        int j;
        for (j = 0; j < ST_NUMSTRAIGHTFACES; j++) {
            snprintf(namebuf, sizeof(namebuf), "STFST%d%d", i, j);
            m_faces[facenum++] = wm->getTexture(namebuf);
        }
        snprintf(namebuf, sizeof(namebuf), "STFTR%d0", i); // turn right
        m_faces[facenum++] = wm->getTexture(namebuf);
        snprintf(namebuf, sizeof(namebuf), "STFTL%d0", i); // turn left
        m_faces[facenum++] = wm->getTexture(namebuf);
        snprintf(namebuf, sizeof(namebuf), "STFOUCH%d", i); // ouch!
        m_faces[facenum++] = wm->getTexture(namebuf);
        snprintf(namebuf, sizeof(namebuf), "STFEVL%d", i); // evil grin ;)
        m_faces[facenum++] = wm->getTexture(namebuf);
        snprintf(namebuf, sizeof(namebuf), "STFKILL%d", i); // pissed off
        m_faces[facenum++] = wm->getTexture(namebuf);
    }
    m_faces[facenum++] = wm->getTexture("STFGOD0");
    m_faces[facenum++] = wm->getTexture("STFDEAD0");

    // [FG] support widescreen status bar backgrounds
    setScaledWidth();

    loadTextColors();
}

void StatusBar::setScaledWidth() {
    Renderer* r = App::get()->getRenderer();
    int width = m_background.m_patch->m_width;

    if (width == 0) width = ST_WIDTH;

    auto& stretch = r->getStretch();

    // switch (stretch_hud(render_stretch_hud)) {
    switch (stretch.render_stretch_hud) {
    case patch_stretch_not_adjusted:
        m_scaledWidth = width * stretch.patches_scalex;
        break;
    case patch_stretch_doom_format:
        m_scaledWidth = width * r->getWideWidth() / 320;
        break;
    case patch_stretch_fit_to_width:
        m_scaledWidth = width * r->getWideWidth() / 320;
        break;
    }

    m_scaledWidth = (m_scaledWidth + 3) & (int)~3;

    auto& fbi = r->getFramebuffer()->getFramebufferInfo();

    if (m_scaledWidth > fbi.width) m_scaledWidth = fbi.width;

    m_scaledOffsetX = (fbi.width - m_scaledWidth) / 2;
}

void StatusBar::loadTextColors() {
    m_crHealthBad = textCR(dsda_tc_stbar_health_bad);
    m_crHealthWarning = textCR(dsda_tc_stbar_health_warning);
    m_crHealthOk = textCR(dsda_tc_stbar_health_ok);
    m_crHealthSuper = textCR(dsda_tc_stbar_health_super);
    m_crArmorZero = textCR(dsda_tc_stbar_armor_zero);
    m_crArmorOne = textCR(dsda_tc_stbar_armor_one);
    m_crArmorTwo = textCR(dsda_tc_stbar_armor_two);
    m_crAmmoBad = textCR(dsda_tc_stbar_ammo_bad);
    m_crAmmoWarning = textCR(dsda_tc_stbar_ammo_warning);
    m_crAmmoOk = textCR(dsda_tc_stbar_ammo_ok);
    m_crAmmoFull = textCR(dsda_tc_stbar_ammo_full);
}

void StatusBar::drawNum(StNumber& n, int cm, bool refresh) {
    if (!*n.on) return;

    // TODO
    bool sts_colored_numbers = false;

    int numdigits = n.width;
    int num = *n.num;

    int w = n.m_patches[0].m_patch->m_width;
    int h = n.m_patches[0].m_patch->m_height;
    int x = n.x;

    int neg;

    // leban 1/20/99:
    // strange that somebody went through all the work to draw only the
    // differences, and then went and constantly redrew all the numbers.
    // return without drawing if the number didn't change and the bar
    // isn't refreshing.
    if (n.oldnum == num && !refresh) return;

    // CPhipps - compact some code, use num instead of *n.num
    if ((neg = (n.oldnum = num) < 0)) {
        if (numdigits == 2 && num < -9)
            num = -9;
        else if (numdigits == 3 && num < -99)
            num = -99;

        num = -num;
    }

    // if non-number, do not draw it
    if (num == 1994) return;

    //jff 2/16/98 add color translation to digit output
    // in the special case of 0, you draw 0
    if (!num) {
        m_guiRenderer.drawTexture(
            x - w,
            n.y,
            n.m_patches[0],
            false,
            cm,
            PatchTranslation((((cm != CR_DEFAULT) && sts_colored_numbers) ? VPT_TRANS : VPT_NONE) | VPT_ALIGN_BOTTOM));
    }

    // draw the new number
    //jff 2/16/98 add color translation to digit output
    while (num && numdigits--) {
        x -= w;
        m_guiRenderer.drawTexture(
            x,
            n.y,
            n.m_patches[num % 10],
            false,
            cm,
            PatchTranslation((((cm != CR_DEFAULT) && sts_colored_numbers) ? VPT_TRANS : VPT_NONE) | VPT_ALIGN_BOTTOM));
        num /= 10;
    }

    // draw a minus sign if necessary
    //jff 2/16/98 add color translation to digit output
    // cph - patch drawing updated, load by name instead of acquiring pointer earlier
    if (neg)
        m_guiRenderer.drawTexture(
            x - w,
            n.y,
            "STTMINUS",
            false,
            cm,
            PatchTranslation((((cm != CR_DEFAULT) && sts_colored_numbers) ? VPT_TRANS : VPT_NONE) | VPT_ALIGN_BOTTOM));
}

void StatusBar::drawPercent(StPercent& p, int cm, bool refresh) {
    bool sts_pct_always_gray = false;
    bool sts_colored_numbers = false;

    if (*p.on && (refresh || (p.oldnum != *p.num))) {
        // killough 2/21/98: fix percents not updated;
        /* CPhipps - make %'s only be updated if number changed */
        // CPhipps - patch drawing updated
        m_guiRenderer.drawTexture(
            p.x,
            p.y,
            *p.m_percent,
            false,
            sts_pct_always_gray ? CR_GRAY : cm,
            PatchTranslation((sts_colored_numbers || sts_pct_always_gray ? VPT_TRANS : VPT_NONE) | VPT_ALIGN_BOTTOM));
    }

    drawNum(p, cm, refresh);
}

void StatusBar::drawMultiIcon(StMultiIcon& m, bool refresh) {
    if (*m.on && (m.oldinum != *m.inum || refresh)) {
        if (*m.inum != -1) // killough 2/16/98: redraw only if != -1
            m_guiRenderer.drawTexture(m.x, m.y, m.m_patches[*m.inum], false, CR_DEFAULT, VPT_ALIGN_BOTTOM);
        m.oldinum = *m.inum;
    }
}

void StatusBar::start() {
    m_firstTime = true;
    m_playerInfo = &m_game->m_playerInfo[m_game->m_displayPlayer]; // killough 3/7/98

    m_clock = 0;

    m_statusBarOn = true;

    m_faceIndex = 0; // [crispy] fix status bar face hysteresis across level changes
    m_palette = -1;

    m_oldHealth = -1;

    for (size_t i = 0; i < NUMWEAPONS; i++) m_oldWeaponsOwned[i] = getPlayer()->weaponowned[i];

    for (size_t i = 0; i < 3; i++) m_keyBoxes[i] = -1;

    createWidgets();
}

void StatusBar::createWidgets() {
    m_ready = StNumber(ST_AMMOX,
                       ST_AMMOY,
                       m_tallnum,
                       &getPlayer()->ammo[m_game->m_weaponInfo[getPlayer()->readyweapon].ammo],
                       &m_statusBarOn,
                       ST_AMMOWIDTH);
    m_ready.data = getPlayer()->readyweapon;
    m_health = StPercent(ST_HEALTHX, ST_HEALTHY, m_tallnum, &getPlayer()->playerHealth, &m_statusBarOn, &m_tallPercent);

    // weapons owned
    for (size_t i = 0; i < 6; i++) {
        m_wArms[i] = StMultiIcon(ST_ARMSX + (i % 3) * ST_ARMSXSPACE,
                                 ST_ARMSY + (i / 3) * ST_ARMSYSPACE,
                                 m_arms[i],
                                 (int*)&getPlayer()->weaponowned[i + 1],
                                 &m_armsOn);
    }

    // frags sum
    m_frags = StNumber(ST_FRAGSX, ST_FRAGSY, m_tallnum, &m_fragsCount, &m_fragsOn, ST_FRAGSWIDTH);

    // faces
    m_wFaces = StMultiIcon(ST_FACESX, ST_FACESY, m_faces, &m_stFaceIndex, &m_statusBarOn);

    // armor percentage - should be colored later
    m_armor = StPercent(
        ST_ARMORX, ST_ARMORY, m_tallnum, &getPlayer()->armorpoints[ARMOR_ARMOR], &m_statusBarOn, &m_tallPercent);

    // keyboxes 0-2
    m_wKeyBoxes[0] = StMultiIcon(ST_KEY0X, ST_KEY0Y, m_keys, &m_keyBoxes[0], &m_statusBarOn);

    m_wKeyBoxes[1] = StMultiIcon(ST_KEY1X, ST_KEY1Y, m_keys, &m_keyBoxes[1], &m_statusBarOn);

    m_wKeyBoxes[2] = StMultiIcon(ST_KEY2X, ST_KEY2Y, m_keys, &m_keyBoxes[2], &m_statusBarOn);

    // ammo count (all four kinds)
    m_ammo[0] = StNumber(ST_AMMO0X, ST_AMMO0Y, m_shortnum, &getPlayer()->ammo[0], &m_statusBarOn, ST_AMMO0WIDTH);
    m_ammo[1] = StNumber(ST_AMMO1X, ST_AMMO1Y, m_shortnum, &getPlayer()->ammo[1], &m_statusBarOn, ST_AMMO1WIDTH);
    m_ammo[2] = StNumber(ST_AMMO2X, ST_AMMO2Y, m_shortnum, &getPlayer()->ammo[2], &m_statusBarOn, ST_AMMO2WIDTH);
    m_ammo[3] = StNumber(ST_AMMO3X, ST_AMMO3Y, m_shortnum, &getPlayer()->ammo[3], &m_statusBarOn, ST_AMMO3WIDTH);

    // max ammo count (all four kinds)
    m_maxammo[0] =
        StNumber(ST_MAXAMMO0X, ST_MAXAMMO0Y, m_shortnum, &getPlayer()->maxammo[0], &m_statusBarOn, ST_MAXAMMO0WIDTH);
    m_maxammo[1] =
        StNumber(ST_MAXAMMO1X, ST_MAXAMMO1Y, m_shortnum, &getPlayer()->maxammo[1], &m_statusBarOn, ST_MAXAMMO1WIDTH);
    m_maxammo[2] =
        StNumber(ST_MAXAMMO2X, ST_MAXAMMO2Y, m_shortnum, &getPlayer()->maxammo[2], &m_statusBarOn, ST_MAXAMMO2WIDTH);
    m_maxammo[3] =
        StNumber(ST_MAXAMMO3X, ST_MAXAMMO3Y, m_shortnum, &getPlayer()->maxammo[3], &m_statusBarOn, ST_MAXAMMO3WIDTH);
}

int StatusBar::calcPainOffset() {
    int health = getPlayer()->playerHealth > 100 ? 100 : getPlayer()->playerHealth;

    if (health != m_oldHealth) {
        m_lastCalc = ST_FACESTRIDE * (((100 - health) * ST_NUMPAINFACES) / 101);
        m_oldHealth = health;
    }
    return m_lastCalc;
}

void StatusBar::updateFaceWidget() {
    Angle badguyangle;
    Angle diffang;
    bool doevilgrin;
    int painoffset = calcPainOffset();

    if (m_priority < 10) {
        // dead
        if (!getPlayer()->playerHealth) {
            m_priority = 9;
            painoffset = 0;
            m_faceIndex = ST_DEADFACE;
            m_faceCount = 1;
        }
    }

    if (m_priority < 9) {
        if (getPlayer()->bonuscount) {
            // picking up bonus
            doevilgrin = false;

            for (size_t i = 0; i < NUMWEAPONS; i++) {
                if (m_oldWeaponsOwned[i] != getPlayer()->weaponowned[i]) {
                    doevilgrin = true;
                    m_oldWeaponsOwned[i] = getPlayer()->weaponowned[i];
                }
            }
            if (doevilgrin) {
                // evil grin if just picked up weapon
                m_priority = 8;
                m_faceCount = ST_EVILGRINCOUNT;
                m_faceIndex = ST_EVILGRINOFFSET;
            }
        }
    }

    if (m_priority < 8) {
        if (getPlayer()->damagecount && getPlayer()->attacker && getPlayer()->attacker != getPlayer()) {
            // being attacked
            m_priority = 7;

            // haleyjd 10/12/03: classic DOOM problem of missing OUCH face
            // was due to inversion of this test:
            // if(getPlayer()->playerHealth - st_oldhealth > ST_MUCHPAIN)
            // e6y: compatibility optioned
            if ((m_game->m_comp[comp_ouchface] ? (getPlayer()->playerHealth - m_stOldHealth)
                                               : (m_stOldHealth - getPlayer()->playerHealth)) > ST_MUCHPAIN) {
                // e6y
                // There are TWO bugs in the ouch face code.
                // Not only was the condition reversed, but the m_priority system is
                // broken in a way that makes the face not work with monster damage.
                if (!m_game->m_comp[comp_ouchface]) m_priority = 8;

                m_faceCount = ST_TURNCOUNT;
                m_faceIndex = ST_OUCHOFFSET;
            } else {
                badguyangle = m_game->pointToAngle2(
                    getPlayer()->x, getPlayer()->y, getPlayer()->attacker->x, getPlayer()->attacker->y);

                int i;
                if (badguyangle > getPlayer()->angle) {
                    // whether right or left
                    diffang = badguyangle - getPlayer()->angle;
                    i = diffang > ANG180;
                } else {
                    // whether left or right
                    diffang = getPlayer()->angle - badguyangle;
                    i = diffang <= ANG180;
                } // confusing, aint it?

                m_faceCount = ST_TURNCOUNT;

                if (diffang < ANG45) {
                    // head-on
                    m_faceIndex = ST_RAMPAGEOFFSET;
                } else if (i) {
                    // turn face right
                    m_faceIndex = ST_TURNOFFSET;
                } else {
                    // turn face left
                    m_faceIndex = ST_TURNOFFSET + 1;
                }
            }
        }
    }

    if (m_priority < 7) {
        // getting hurt because of your own damn stupidity
        if (getPlayer()->damagecount) {
            // haleyjd 10/12/03: classic DOOM problem of missing OUCH face
            // was due to inversion of this test:
            // if(getPlayer()->playerHealth - st_oldhealth > ST_MUCHPAIN)
            // e6y: compatibility optioned
            if ((m_game->m_comp[comp_ouchface] ? (getPlayer()->playerHealth - m_stOldHealth)
                                               : (m_stOldHealth - getPlayer()->playerHealth)) > ST_MUCHPAIN) {
                m_priority = 7;
                m_faceCount = ST_TURNCOUNT;
                m_faceIndex = ST_OUCHOFFSET;
            } else {
                m_priority = 6;
                m_faceCount = ST_TURNCOUNT;
                m_faceIndex = ST_RAMPAGEOFFSET;
            }
        }
    }

    if (m_priority < 6) {
        // rapid firing
        if (getPlayer()->attackdown) {
            if (m_lastAttackDown == -1)
                m_lastAttackDown = ST_RAMPAGEDELAY;
            else if (!--m_lastAttackDown) {
                m_priority = 5;
                m_faceIndex = ST_RAMPAGEOFFSET;
                m_faceCount = 1;
                m_lastAttackDown = 1;
            }
        } else
            m_lastAttackDown = -1;
    }

    if (m_priority < 5) {
        // invulnerability
        if ((getPlayer()->cheats & CF_GODMODE) || getPlayer()->powers[pw_invulnerability]) {
            m_priority = 4;

            painoffset = 0;
            m_faceIndex = ST_GODFACE;
            m_faceCount = 1;
        }
    }

    // look left or look right if the facecount has timed out
    if (!m_faceCount) {
        m_faceIndex = m_randomNumber % 3;
        m_faceCount = ST_STRAIGHTFACECOUNT;
        m_priority = 0;
    }

    m_faceCount--;

    // [crispy] fix status bar face hysteresis
    m_stFaceIndex = painoffset + m_faceIndex;
}

void StatusBar::updateWidgets() {
    static int largeammo = 1994; // means "n/a"

    // must redirect the pointer if the ready weapon has changed.
    //  if (w_ready.data != getPlayer()->readyweapon)
    //  {
    if (m_game->m_weaponInfo[getPlayer()->readyweapon].ammo == am_noammo)
        m_ready.num = &largeammo;
    else
        m_ready.num = &getPlayer()->ammo[m_game->m_weaponInfo[getPlayer()->readyweapon].ammo];
    //{
    // static int tic=0;
    // static int dir=-1;
    // if (!(tic&15))
    //   getPlayer()->ammo[weaponinfo[getPlayer()->readyweapon].ammo]+=dir;
    // if (getPlayer()->ammo[weaponinfo[getPlayer()->readyweapon].ammo] == -100)
    //   dir = 1;
    // tic++;
    // }
    m_ready.data = getPlayer()->readyweapon;

    // if (*w_ready.on)
    //  STlib_updateNum(&w_ready, true);
    // refresh weapon change
    //  }

    bool sts_traditional_keys = true;

    // update keycard multiple widgets
    for (size_t i = 0; i < 3; i++) {
        m_keyBoxes[i] = getPlayer()->cards[i] ? i : -1;

        //jff 2/24/98 select double key
        //killough 2/28/98: preserve traditional keys by config option

        if (getPlayer()->cards[i + 3]) m_keyBoxes[i] = m_keyBoxes[i] == -1 || sts_traditional_keys ? i + 3 : i + 6;
    }

    // refresh everything if this is him coming back to life
    updateFaceWidget();

    // used by the w_armsbg widget
    m_notDeathmatch = !m_game->m_deathmatch;

    // used by w_arms[] widgets
    m_armsOn = m_statusBarOn && !m_game->m_deathmatch;

    // used by w_frags widget
    m_fragsOn = m_game->m_deathmatch && m_statusBarOn;
    m_fragsCount = 0;

    for (size_t i = 0; i < m_game->m_maxPlayers; i++) {
        if (i != m_game->m_displayPlayer) // killough 3/7/98
            m_fragsCount += getPlayer()->frags[i];
        else
            m_fragsCount -= getPlayer()->frags[i];
    }
}

static int ammoPercent(std::span<WeaponInfo> weaponinfo, Player* player, int weapon) {
    int ammo_i = weaponinfo[weapon].ammo;

    if (!player->maxammo[ammo_i]) return 0;

    return player->ammo[ammo_i] * 100 / player->maxammo[ammo_i];
}

int StatusBar::healthColor(int health) {
    int hud_health_red = 20;
    int hud_health_yellow = 50;
    int hud_health_green = 100;

    if (health < hud_health_red)
        return m_crHealthBad;
    else if (health < hud_health_yellow)
        return m_crHealthWarning;
    else if (health <= hud_health_green)
        return m_crHealthOk;
    else
        return m_crHealthSuper;
}

void StatusBar::drawWidgets(bool refresh) {
    int hud_ammo_red = 15;
    int hud_ammo_yellow = 50;

    // used by w_arms[] widgets
    m_armsOn = m_statusBarOn && !m_game->m_deathmatch;

    // used by w_frags widget
    m_fragsOn = m_game->m_deathmatch && m_statusBarOn;

    //jff 2/16/98 make color of ammo depend on amount
    if (*m_ready.num == getPlayer()->maxammo[m_game->m_weaponInfo[m_ready.data].ammo])
        drawNum(m_ready, m_crAmmoFull, refresh);
    else {
        int ammopct = ammoPercent(m_game->m_weaponInfo, getPlayer(), m_ready.data);

        if (ammopct < hud_ammo_red)
            drawNum(m_ready, m_crAmmoBad, refresh);
        else if (ammopct < hud_ammo_yellow)
            drawNum(m_ready, m_crAmmoWarning, refresh);
        else
            drawNum(m_ready, m_crAmmoOk, refresh);
    }

    for (size_t i = 0; i < 4; i++) {
        drawNum(m_ammo[i], CR_DEFAULT, refresh); //jff 2/16/98 no xlation
        drawNum(m_maxammo[i], CR_DEFAULT, refresh);
    }

    //jff 2/16/98 make color of health depend on amount
    drawPercent(m_health, healthColor(*m_health.num), refresh);

    // armor color dictated by type (Status Bar)
    if (getPlayer()->armortype >= 2)
        drawPercent(m_armor, m_crArmorTwo, refresh);
    else if (getPlayer()->armortype == 1)
        drawPercent(m_armor, m_crArmorOne, refresh);
    else if (getPlayer()->armortype == 0)
        drawPercent(m_armor, m_crArmorZero, refresh);

    for (size_t i = 0; i < 6; i++) drawMultiIcon(m_wArms[i], refresh);

    drawMultiIcon(m_wFaces, refresh);

    for (size_t i = 0; i < 3; i++) drawMultiIcon(m_wKeyBoxes[i], refresh);

    drawNum(m_frags, CR_DEFAULT, refresh);
}

void StatusBar::refreshBackground() {
    int y = ST_Y;
    PatchTranslation flags = VPT_ALIGN_LEFT_TOP;

    if (m_statusBarOn) {
        flags = VPT_ALIGN_BOTTOM;

        m_guiRenderer.drawTexture(ST_X, y, m_background, true, CR_DEFAULT, flags);
        if (!m_game->m_deathmatch) {
            m_guiRenderer.drawTexture(ST_ARMSBGX, y, m_armsBg, false, CR_DEFAULT, flags);
        }

        // killough 3/7/98: make face background change with displayplayer
        if (m_game->m_netGame) {
            m_guiRenderer.drawTexture(
                ST_FX,
                y,
                m_faceBack,
                false,
                m_game->m_displayPlayer ? CR_LIMIT + m_game->m_displayPlayer : CR_DEFAULT,
                PatchTranslation(m_game->m_displayPlayer ? (VPT_TRANS | VPT_ALIGN_BOTTOM) : flags));
        }
    }
}

void StatusBar::update() {
    m_clock++;
    m_randomNumber = m_game->m_rng.mrandom();
    updateWidgets();
    m_stOldHealth = getPlayer()->playerHealth;
}

void StatusBar::draw() {
    /* cph - let status bar on be controlled
    * completely by the call from D_Display
    * proff - really do it
    */

    bool on = utils::partialView();

    if (!on) return;

    // ST_doPaletteStuff(); // Do red-/gold-shifts from damage/items

    if (m_statusBarOn) {
        refreshBackground(); // draw status bar background to off-screen buff
        drawWidgets(true); // and refresh all widgets
    }
}

doom::Player* StatusBar::getPlayer() {
    return m_playerInfo->m_player;
}