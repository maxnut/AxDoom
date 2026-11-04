#include "script_parser.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"

namespace doom {

constexpr size_t MAX_STRING_SIZE = 256;
constexpr char ASCII_COMMENT = ';';
constexpr size_t ASCII_QUOTE = 34;

ScriptParser::ScriptParser(const std::string& lumpName)
    : m_scriptName(lumpName) {
    m_data = WadManager::get()->getLumpData(lumpName);
    m_ptr = m_data.data();
}

bool ScriptParser::parseString() {
    char* text;

    if (m_alreadyGot) {
        m_alreadyGot = false;
        return true;
    }
    bool foundToken = false;
    m_crossed = false;
    if (m_ptr >= getEndPtr()) {
        m_end = true;
        return false;
    }
    while (foundToken == false) {
        while (*m_ptr <= 32) {
            if (m_ptr >= getEndPtr()) {
                m_end = true;
                return false;
            }
            if (*m_ptr++ == '\n') {
                m_line++;
                m_crossed = true;
            }
        }
        if (m_ptr >= getEndPtr()) {
            m_end = true;
            return false;
        }
        if (*m_ptr != ASCII_COMMENT) { // Found a token
            foundToken = true;
        } else { // Skip comment
            while (*m_ptr++ != '\n') {
                if (m_ptr >= getEndPtr()) {
                    m_end = true;
                    return false;
                }
            }
            m_line++;
            m_crossed = true;
        }
    }
    text = m_buffer.data();
    if (*m_ptr == ASCII_QUOTE) { // Quoted string
        m_ptr++;
        while (*m_ptr != ASCII_QUOTE) {
            *text++ = *m_ptr++;
            if (m_ptr == getEndPtr() || text == &m_buffer[MAX_STRING_SIZE - 1]) {
                break;
            }
        }
        m_ptr++;
    } else { // Normal string
        while ((*m_ptr > 32) && (*m_ptr != ASCII_COMMENT)) {
            *text++ = *m_ptr++;
            if (m_ptr == getEndPtr() || text == &m_buffer[MAX_STRING_SIZE - 1]) {
                break;
            }
        }
    }
    *text = 0;
    return true;
}

void ScriptParser::mustParseString() {
    if (parseString()) return;
    error("Missing string.");
}

void ScriptParser::mustParseStringName(const std::string& name) {
    mustParseString();
    if (!compare(name)) error();
}

bool ScriptParser::parseNumber() {
    if (!parseString()) return false;

    auto res = std::from_chars(m_buffer.data(), m_buffer.data() + std::strlen(m_buffer.data()), m_number);
    if (res.ec != std::errc{}) {
        error(std::format("Bad numeric constant \"%s\".\n"
                          "Script %s, Line %d",
                          getString(),
                          m_scriptName,
                          m_line));
    }
    return true;
}

void ScriptParser::mustParseNumber() {
    if (parseNumber()) return;
    error("Missing integer.");
}

void ScriptParser::unget() {
    m_alreadyGot = true;
}

bool ScriptParser::check() {
    const char* text = m_ptr;
    if (text >= getEndPtr()) {
        return false;
    }
    while (*text <= 32) {
        if (*text == '\n') {
            return false;
        }
        text++;
        if (text == getEndPtr()) {
            return false;
        }
    }
    if (*text == ASCII_COMMENT) {
        return false;
    }
    return true;
}

int ScriptParser::matchString(std::span<std::string> strings) {
    for (int i = 0; i < strings.size(); i++) {
        if (compare(strings[i])) {
            return i;
        }
    }
    return -1;
}

int ScriptParser::mustMatchString(std::span<std::string> strings) {
    int i = matchString(strings);
    if (i == -1) error();
    return i;
}

bool ScriptParser::compare(const std::string& text) {
    return utils::icompare(text, getString()) == 0;
}

void ScriptParser::error(const std::string& msg) {
    if (msg.empty()) {
        utils::abort(std::format("Script error, \"{}\" line {}: Bad syntax.", m_scriptName, m_line));
    } else {
        utils::abort(std::format("Script error, \"{}\" line {}: {}", m_scriptName, m_line, msg));
    }
}

}