#include "menu_item.hpp"
#include "menu_layer.hpp"
#include "doom/game.hpp"
#include <variant>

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

bool MenuTextInput::numericFilter(Key key, const std::string& str) {
    return (key >= Key::Zero && key <= Key::Nine) || (key >= Key::Kp_0 && key <= Key::Kp_9) ||
        (key == Key::Period || key == Key::Kp_decimal || key == Key::Minus || key == Key::Kp_subtract);
}

bool MenuTextInput::notNegativeFilter(Key key, const std::string& str) {
    return key != Key::Minus && key != Key::Kp_subtract;
}

bool MenuTextInput::notDecimalFilter(Key key, const std::string& str) {
    return key != Key::Period && key != Key::Kp_decimal;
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

MenuTextInput& MenuTextInput::numeric() {
    m_keyFilters.push_back(numericFilter);
    return *this;
}

MenuTextInput& MenuTextInput::notNegative() {
    m_keyFilters.push_back(notNegativeFilter);
    return *this;
}

MenuTextInput& MenuTextInput::notDecimal() {
    m_keyFilters.push_back(notDecimalFilter);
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

    if (validForKey(key)) m_text += std::tolower((char)key);

    return false;
}

bool MenuSlider::keyCallback(Key key, bool down, short item, MenuLayer* layer) {
    if (!down) return true;

    int old = m_value;

    if (key == Key::Left) m_value = std::max(m_min, m_value - m_step);
    if (key == Key::Right) m_value = std::min(m_max, m_value + m_step);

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