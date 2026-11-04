#pragma once

namespace doom {

class ScriptParser {
public:
    ScriptParser(const std::string& lumpName);

    bool parseString();
    void mustParseString();
    void mustParseStringName(const std::string& name);
    bool parseNumber();
    void mustParseNumber();
    void unget();
    bool check();
    int matchString(std::span<std::string> strings);
    int mustMatchString(std::span<std::string> strings);

    bool compare(const std::string& text);

    std::string_view getString() const { return std::string_view{m_buffer.data(), std::strlen(m_buffer.data())}; }
    int getNumber() const { return m_number; }

private:
    const char* getEndPtr() const { return m_data.data() + m_data.size(); }
    [[noreturn]] void error(const std::string& msg = "");

private:
    std::vector<char> m_data;
    std::array<char, 256> m_buffer;
    size_t m_line = 1;
    bool m_alreadyGot = false;
    bool m_end = false;
    bool m_crossed = false;
    char* m_ptr = nullptr;
    int m_number = 0;

    std::string m_scriptName;
};

}