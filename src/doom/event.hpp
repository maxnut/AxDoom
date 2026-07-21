#pragma once

namespace doom {

//
// Event handling.
//

// Input event types.
enum EventType {
    ev_keydown,
    ev_keyup,
    ev_mouse,
    ev_mousemotion,
    ev_joystick,
    ev_move_analog,
    ev_look_analog,
    ev_trigger,
    ev_text,
};

union EventData {
    int i;
    float f;
};

struct Event {
    EventType type;
    EventData data1;
    EventData data2;
    char* text;
};

enum GameAction {
    ga_nothing,
    ga_loadlevel,
    ga_newgame,
    ga_loadgame,
    ga_playdemo,
    ga_completed,
    ga_victory,
    ga_worlddone,

    // hexen
    ga_leavemap
};

//
// Button/action code definitions.
//
enum ButtonCode {
    BT_ATTACK = 1, // Press "Fire".
    BT_USE = 2, // Use button, to open doors, activate switches.

    // Flag, weapon change pending.
    // If true, the next 4 bits hold weapon num.
    BT_CHANGE = 4,

    // The 4bit weapon mask and shift, convenience.
    BT_WEAPONMASK_OLD = (8 + 16 + 32), // e6y
    BT_WEAPONMASK = (8 + 16 + 32 + 64), // extended to pick up SSG // phares
    BT_WEAPONSHIFT = 3,

    // Special events
    BT_SPECIAL = 128,
    BT_SPECIALMASK = 3,
    BT_PAUSE = 1, // Pause the game.
    BT_JOIN = 64, // Demo joined.
};

}