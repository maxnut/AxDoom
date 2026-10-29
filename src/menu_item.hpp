#pragma once

#include "engine/core/input.hpp"

class GUIRenderer;
class MenuLayer;

class MenuItem {
public:
    enum Kind { Action, TextInput, Slider, Keybind, Toggle, Selection };

    MenuItem(Kind kind)
        : m_kind(kind) {}
    virtual ~MenuItem() = default;

    virtual bool keyCallback(Key key, bool down, short item, MenuLayer* layer) { return false; };
    virtual bool mouseCallback(MouseButton key, bool down, short item, MenuLayer* layer) { return false; };

    Kind getKind() const { return m_kind; }

    std::string m_prefix;

private:
    Kind m_kind;
};

class MenuActionable : public MenuItem {
public:
    MenuActionable()
        : MenuItem(Kind::Action) {}

    MenuActionable(const std::string& picName, const std::string& altText, std::function<void(MenuLayer*, int)> fn)
        : MenuItem(Kind::Action)
        , m_picName(picName)
        , m_altText(altText)
        , m_routine(fn) {}

    bool keyCallback(Key key, bool down, short item, MenuLayer* layer);

    std::string m_picName;
    std::string m_altText;
    std::function<void(MenuLayer*, int)> m_routine = nullptr;
};

class MenuTextInput : public MenuItem {
public:
    enum class InputMode { Text, Numeric };

    MenuTextInput()
        : MenuItem(Kind::TextInput) {}

    MenuTextInput(const std::string& text)
        : MenuItem(Kind::TextInput)
        , m_text(text) {}

    bool keyCallback(Key key, bool down, short item, MenuLayer* layer);

    std::string m_text = "";
    bool m_interactable = true;
    bool m_selected = false;
    bool m_drawBackground = true;
    InputMode m_inputMode = InputMode::Text;
    size_t m_maxLength = 23;
    bool m_allowNegative = true;
    bool m_allowDecimal = true;

    std::function<void(int, std::string)> m_onSelected = nullptr;
    std::function<void(std::optional<std::string>)> m_onStopEditing = nullptr;
};

class MenuSlider : public MenuItem {
public:
    MenuSlider()
        : MenuItem(Kind::Slider) {}

    int m_value = 0;
    int m_min = 0;
    int m_max = 10;
    int m_step = 1;

    std::function<void(int)> m_onChanged = nullptr;

    bool keyCallback(Key key, bool down, short item, MenuLayer* layer) override;
};

class MenuKeybind : public MenuItem {
public:
    MenuKeybind()
        : MenuItem(Kind::Keybind) {}

    std::vector<std::variant<Key, MouseButton>> m_bindings;

    bool m_waitingForInput = false;

    std::function<void(const std::vector<std::variant<Key, MouseButton>>&)> m_onChanged;

    bool keyCallback(Key key, bool down, short item, MenuLayer* layer) override;
    bool mouseCallback(MouseButton button, bool down, short item, MenuLayer* layer) override;
};

class MenuToggle : public MenuItem {
public:
    MenuToggle()
        : MenuItem(Kind::Toggle) {}

    MenuToggle(bool value)
        : MenuItem(Kind::Toggle)
        , m_value(value) {}

    bool keyCallback(Key key, bool down, short item, MenuLayer* layer) override;

    bool m_value = false;

    std::string m_trueText = "ON";
    std::string m_falseText = "OFF";

    std::function<void(bool)> m_onChanged = nullptr;
};

class MenuSelection : public MenuItem {
public:
    MenuSelection()
        : MenuItem(Kind::Selection) {}

    MenuSelection(std::vector<std::string> options,
                  int initialIndex = 0,
                  std::function<void(int, const std::string&)> onChanged = nullptr)
        : MenuItem(Kind::Selection)
        , m_options(std::move(options))
        , m_selectedIndex(initialIndex)
        , m_tempIndex(initialIndex)
        , m_onChanged(std::move(onChanged)) {}

    bool keyCallback(Key key, bool down, short item, MenuLayer* layer) override;

    std::vector<std::string> m_options;
    int m_selectedIndex = 0;
    int m_tempIndex = 0;
    bool m_selected = false;

    std::function<void(int, const std::string&)> m_onChanged = nullptr;
};