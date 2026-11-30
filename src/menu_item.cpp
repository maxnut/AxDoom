#include "menu_item.hpp"
#include "menu_layer.hpp"
#include "doom/game.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <system_error>
#include <variant>

static char keyToChar(Key key) {
    if (key >= Key::Kp_0 && key <= Key::Kp_9) return char('0' + ((int)key - (int)Key::Kp_0));
    switch (key) {
    case Key::Kp_decimal:
        return '.';
    case Key::Kp_divide:
        return '/';
    case Key::Kp_multiply:
        return '*';
    case Key::Kp_subtract:
        return '-';
    case Key::Kp_add:
        return '+';
    case Key::Kp_equal:
        return '=';
    case Key::Kp_enter:
        return 0;
    default:
        return (char)std::tolower((char)key);
    }
}

static bool isDigit(char c) {
    return std::isdigit((unsigned char)c) != 0;
}

bool MenuActionable::keyCallback(Key key, bool down, short item, MenuLayer* layer) {
    if (key == Key::Enter && down) {
        if (m_routine) m_routine(layer, item);
        layer->getGame()->startVoidSound(layer->getGame()->m_sfxPistol);
        return false;
    }
    return true;
}

bool MenuTextInput::validKeyFilter(Key key, const std::string& str) {
    return (key >= Key::First && key <= Key::Z) || (key >= Key::Kp_0 && key <= Key::Kp_equal);
}

bool MenuTextInput::validForConfirm() {
    for (auto& fn : m_confirmFilters) {
        if (!fn(m_text)) return false;
    }
    return true;
}

bool MenuTextInput::validForKey(Key key) {
    for (auto& fn : m_keyFilters) {
        if (!fn(key, m_text)) return false;
    }
    return true;
}

MenuTextInput& MenuTextInput::numeric(bool negative, int digits, int decimal) {
    m_keyFilters.push_back([negative, digits, decimal](Key key, const std::string& str) {
        char c = keyToChar(key);
        int count = (int)std::count_if(str.begin(), str.end(), isDigit);
        size_t dot = str.find('.');

        if (c == '-') return negative && str.empty();
        if (c == '.') return decimal > 0 && dot == std::string::npos && count > 0 && count < digits;
        if (!isDigit(c)) return false;
        if (count >= digits) return false;
        return dot == std::string::npos || (int)(str.size() - dot - 1) < decimal;
    });
    m_confirmFilters.push_back([](const std::string& str) { return std::any_of(str.begin(), str.end(), isDigit); });
    return *this;
}

MenuTextInput& MenuTextInput::maxLength(size_t max) {
    m_keyFilters.push_back([max](Key key, const std::string& str) { return str.length() < max; });
    return *this;
}

bool MenuTextInput::keyCallback(Key key, bool down, short item, MenuLayer* layer) {
    if (!down) return true;

    if (key == Key::Enter) {
        if (m_interactable) {
            if (m_selected) {
                if (validForConfirm()) {
                    if (m_onStopEditing) m_onStopEditing(m_text);
                    m_selected = false;
                } else {
                    layer->getGame()->startVoidSound(layer->getGame()->m_sfxOof);
                }
            } else {
                m_selected = true;
                m_textOld = m_text;
                if (m_onSelected) m_onSelected(item, m_text);
            }
            return false;
        } else if (m_onSelected) {
            m_onSelected(item, m_text);
            return false;
        }
    } else if (m_selected) {
        if (key == Key::Escape) {
            m_text = m_textOld;
            if (m_onStopEditing) m_onStopEditing(std::nullopt);
            m_selected = false;
            return false;
        } else if (key == Key::Backspace && !m_text.empty()) {
            m_text.pop_back();
            return false;
        }
    }

    if (!m_selected) return true;

    if (validForKey(key)) {
        char c = keyToChar(key);
        if (c) m_text += c;
    }

    return false;
}

static int digitCount(int v) {
    int n = 1;
    while (v >= 10) {
        v /= 10;
        n++;
    }
    return n;
}

static float roundTo(float v, int decimals) {
    float scale = std::pow(10.f, (float)decimals);
    return std::round(v * scale) / scale;
}

std::string MenuSlider::formatValue() const {
    std::string str = std::format("{:.{}f}", m_value, std::max(0, m_decimals));
    if (str.find('.') != std::string::npos) {
        while (str.back() == '0') str.pop_back();
        if (str.back() == '.') str.pop_back();
    }
    return str;
}

bool MenuSlider::keyCallback(Key key, bool down, short item, MenuLayer* layer) {
    if (m_style == Input && (m_input.m_selected || (down && key == Key::Enter))) {
        if (!m_input.m_selected) {
            int intDigits = digitCount((int)std::max(std::abs(m_min), std::abs(m_max)));
            m_input = MenuTextInput(formatValue());
            m_input.numeric(m_min < 0, intDigits + m_decimals, m_decimals);
            m_input.m_drawBackground = false;
            m_input.m_onStopEditing = [this](std::optional<std::string> s) {
                if (!s) return;
                float v;
                auto res = std::from_chars(s->data(), s->data() + s->size(), v);
                if (res.ec != std::errc{}) return;
                v = std::clamp(roundTo(v, m_decimals), m_min, m_max);
                if (v == m_value) return;
                m_value = v;
                if (m_onChanged) m_onChanged(m_value);
            };
        }
        return m_input.keyCallback(key, down, item, layer);
    }

    if (!down) return true;

    float old = m_value;

    if (key == Key::Left) m_value = std::max(m_min, roundTo(m_value - m_step, m_decimals));
    if (key == Key::Right) m_value = std::min(m_max, roundTo(m_value + m_step, m_decimals));

    if (old != m_value) {
        if (m_onChanged) m_onChanged(m_value);

        layer->getGame()->startVoidSound(layer->getGame()->m_sfxStnmov);

        return false;
    }

    return true;
}

bool MenuKeybind::keyCallback(Key key, bool down, short item, MenuLayer* layer) {
    if (!down) return true;

    if (!m_waitingForInput) {
        if (key == Key::Enter) {
            m_waitingForInput = true;
            layer->getGame()->startVoidSound(layer->getGame()->m_sfxPistol);
            return false;
        }

        return true;
    }

    if (key == Key::Escape) {
        m_waitingForInput = false;
        return false;
    }

    if (key == Key::Delete) {
        m_bindings.clear();

        if (m_onChanged) m_onChanged(m_bindings);

        m_waitingForInput = false;
        return false;
    }

    if (std::find_if(m_bindings.begin(), m_bindings.end(), [key](auto variant) {
            return std::holds_alternative<Key>(variant) && std::get<Key>(variant) == key;
        }) == m_bindings.end()) {
        m_bindings.push_back(key);
        if (m_onChanged) m_onChanged(m_bindings);
    }
    layer->getGame()->startVoidSound(layer->getGame()->m_sfxPistol);

    m_waitingForInput = false;

    return false;
}

bool MenuKeybind::mouseCallback(MouseButton button, bool down, short, MenuLayer* layer) {
    if (!m_waitingForInput || !down) return true;

    if (std::find_if(m_bindings.begin(), m_bindings.end(), [button](auto variant) {
            return std::holds_alternative<MouseButton>(variant) && std::get<MouseButton>(variant) == button;
        }) == m_bindings.end()) {
        m_bindings.push_back(button);
        if (m_onChanged) m_onChanged(m_bindings);
    }

    layer->getGame()->startVoidSound(layer->getGame()->m_sfxPistol);

    m_waitingForInput = false;

    return false;
}

bool MenuToggle::keyCallback(Key key, bool down, short, MenuLayer* layer) {
    if (!down) return true;

    if (key != Key::Enter && key != Key::Left && key != Key::Right) return true;

    m_value = !m_value;

    if (m_onChanged) m_onChanged(m_value);

    layer->getGame()->startVoidSound(layer->getGame()->m_sfxStnmov);

    return false;
}

bool MenuSelection::keyCallback(Key key, bool down, short item, MenuLayer* layer) {
    if (!down) return true;

    if (!m_selected) {
        if (key == Key::Enter) {
            if (!m_options.empty()) {
                m_selected = true;
                m_tempIndex = m_selectedIndex;
                layer->getGame()->startVoidSound(layer->getGame()->m_sfxPistol);
                return false;
            }
        }
        return true;
    }

    if (key == Key::Enter) {
        bool changed = (m_selectedIndex != m_tempIndex);
        m_selectedIndex = m_tempIndex;
        m_selected = false;

        layer->getGame()->startVoidSound(layer->getGame()->m_sfxPistol);

        if (changed && m_onChanged && m_selectedIndex >= 0 && m_selectedIndex < static_cast<int>(m_options.size())) {
            m_onChanged(m_selectedIndex, m_options[m_selectedIndex]);
        }
        return false;
    }

    if (key == Key::Escape) {
        m_tempIndex = m_selectedIndex;
        m_selected = false;
        return false;
    }

    if (!m_options.empty()) {
        int count = static_cast<int>(m_options.size());

        if (key == Key::Left || key == Key::Up) {
            m_tempIndex = (m_tempIndex - 1 + count) % count;
            layer->getGame()->startVoidSound(layer->getGame()->m_sfxStnmov);
            return false;
        }

        if (key == Key::Right || key == Key::Down) {
            m_tempIndex = (m_tempIndex + 1) % count;
            layer->getGame()->startVoidSound(layer->getGame()->m_sfxStnmov);
            return false;
        }
    }

    return false;
}