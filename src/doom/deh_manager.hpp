#pragma once

#include "doom/info.hpp"

namespace doom {

class Game;

struct DehMobjInfo {
    MobjInfo& m_info;
    uint8_t& editedBits;
};

struct DehState {
    State& m_state;
    StateFn* m_codeptr;
    uint8_t& m_definedCodeptrArgs;
};

using FlagMap = ankerl::unordered_dense::map<std::string_view, uint64_t>;

class DehManager {
public:
    DehManager(Game* game);

    void processDehacked(std::istream& stream, bool isLump);
    void applyCompatibility();
    void postProcessDehacked();

    int translateMobjIndex(int index);
    int getDehMobjIndex(int index);
    int getHelperThing() const { return m_helperThing; }

private:
    std::string_view trimLeft(std::string_view sv);
    std::string_view trimRight(std::string_view sv);
    std::string_view getBitsDelim();

    void procThing(std::istream& stream, std::string_view line);
    void procFrame(std::istream& stream, std::string_view line);
    void procPointer(std::istream& stream, std::string_view line);
    void procSounds(std::istream& stream, std::string_view line);
    void procAmmo(std::istream& stream, std::string_view line);
    void procWeapon(std::istream& stream, std::string_view line);
    void procSprite(std::istream& stream, std::string_view line);
    void procMisc(std::istream& stream, std::string_view line);
    void procText(std::istream& stream, std::string_view line);
    void procStrings(std::istream& stream, std::string_view line);
    void procHelperThing(std::istream& stream, std::string_view line);
    void procTodo(std::istream& stream, std::string_view line);
    void procBexCodePointers(std::istream& stream, std::string_view line);
    void procBexSprites(std::istream& stream, std::string_view line);
    void procBexSounds(std::istream& stream, std::string_view line);
    void procBexMusic(std::istream& stream, std::string_view line);
    void procPars(std::istream& stream, std::string_view line);
    void procCheat(std::istream& stream, std::string_view line);
    void setMobjInfoValue(int mobjInfoIndex, int keyIndex, uint64_t value);

    bool procStringSub(std::string_view key, std::string_view lookfor, const std::string& newstring);

    int getData(std::string_view in, std::string_view& outkey, uint64_t& outValue, std::string_view* outStrvalue);
    int svCaseCompare(std::string_view a, std::string_view b);
    int getDehSpriteIndex(const char* key);
    int getDehSFXIndex(const char* key, size_t length);
    int getDehMusicIndex(const char* key, size_t length);
    int getOriginalSpriteIndex(std::string_view key);
    int getOriginalSfxIndex(std::string_view key);
    int getOriginalMusicIndex(std::string_view key);

    uint64_t translateBits(uint64_t value, const FlagMap& map);
    uint64_t stringToFlags(std::string_view sv, const FlagMap& map);
    uint64_t getConvertedDEHBits(uint64_t bits);

    DehMobjInfo getDehMobjInfo(int index);
    DehState getDehState(int index);
    SfxInfo& getDehSfx(int index);

private:
    std::vector<std::pair<std::string, std::function<void(std::istream&, std::string_view)>>> m_blocks;
    std::vector<uint8_t> m_editedMobjinfoBits; 
    std::vector<uint8_t> m_definedCodeptrArgs; 
    std::vector<uint8_t> m_sprnamesState; 
    std::vector<uint8_t> m_sfxState; 
    std::vector<uint8_t> m_musicState; 
    std::vector<StateFn> m_dehCodeptr; 
    std::vector<std::string> m_dehSpritenames;
    std::vector<std::string> m_dehSoundnames;
    std::vector<std::string> m_dehMusicnames;
    ankerl::unordered_dense::map<int, int> m_mobjIndexMap;
    bool m_noText = false;
    bool m_bfgCellsModified = false;
    bool m_isDehMaxSoul = false, m_isDehMegaHealth = false, m_isDehMaxHealth = false;
    bool m_processed = false;
    int m_dehMaxSoul = 0, m_dehMegaHealth = 0, m_dehMaxHealth = 0;
    int m_helperThing = -1;
    size_t m_mobjStartIndex = 0;
    size_t m_mobjEndIndex = 0;
    Game* m_game = nullptr;
};

}