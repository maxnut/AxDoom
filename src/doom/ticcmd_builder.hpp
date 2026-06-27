#pragma once

#include "doom/defs.hpp"
#include "doom/stat.hpp"
#include "doom/ticcmd.hpp"
#include "settings.hpp"

namespace doom {

enum DoubleCarry { carry_vertmouse, carry_mousex, carry_mousey, NUMDOUBLECARRY };
class TicCmdBuilder {
public:
    TicCmdBuilder(Game* game)
        : m_game(game) {}

    void responder();
    void buildTicCmd(TicCmd& cmd);
    void queueExCmdJump() { m_exCmdQueue.actions |= XC_JUMP; }
    void queueExCmdLook(short look) {
        m_exCmdQueue.actions |= XC_LOOK;
        m_exCmdQueue.look = look;
    }
    void queueExCmdSave(int slot) {
        m_exCmdQueue.actions |= XC_SAVE;
        m_exCmdQueue.save_slot = slot;
    }
    void queueExCmdLoad(int slot) {
        m_exCmdQueue.actions |= XC_LOAD;
        m_exCmdQueue.load_slot = slot;
    }
    void queueExCmdGod() { m_exCmdQueue.actions |= XC_GOD; }
    void queueExCmdNoClip() { m_exCmdQueue.actions |= XC_NOCLIP; }

private:
    void setSpeed(bool reset);
    void resetMotion();
    void convertAnalogMotion(int speed, int& forward, int& side);

    void resetExCmdQueue() { m_exCmdQueue = ExCmd(); }
    void popExCmdQueue(TicCmd& cmd) {
        cmd.ex = m_exCmdQueue;
        resetExCmdQueue();
    }

    int getMaxPlayerMove() const { return m_forwardMove[1]; }
    int carryDouble(DoubleCarry c, double value);

    bool isKeybindPressed(Keybind key);
    bool isKeybindReleased(Keybind key);
    bool isKeybindHeld(Keybind key);

public:
    std::array<std::array<TicCmd, BACKUPTICS>, MAX_MAXPLAYERS> m_localCmds;

    std::array<Fixed, 2> m_forwardMove = {0x19, 0x32};
    std::array<Fixed, 2> m_sideMove = {0x18, 0x28};
    std::array<Fixed, 2> m_flySpeed = {1 * 256, 3 * 256};
    std::array<Fixed, 3> m_angleTurn = {640, 1280, 320};

    int m_mousex = 0;
    int m_mousey = 0;
    int m_dclicktime = 0;
    int m_dclickstate = 0;
    int m_dclicks = 0;
    int m_dclicktime2 = 0;
    int m_dclickstate2 = 0;
    int m_dclicks2 = 0;
    int m_leftAnalogX = 0;
    int m_leftAnalogY = 0;
    int m_turnHeld = 0;
    int m_mouseLookY = 0;
    int m_dClicks = 0;
    int m_stroller = 0;

    double m_mouseStrafeDivisor = 16;

    ExCmd m_exCmdQueue;
    std::array<double, NUMDOUBLECARRY> m_doubleCarry{};

    Game* m_game = nullptr;
};

}