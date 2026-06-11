#include "KeyBinds.h"
#include <algorithm>

void KeyBinds::loadDefaults() {
    m_binds.clear();

    // Default key bindings
    setBind(ACTION_TOGGLE_AI, VK_F7);
    setBind(ACTION_RECORD, VK_F9);
    setBind(ACTION_AGGRO_UP, VK_F10);
    setBind(ACTION_AGGRO_DOWN, VK_F11);
    setBind(ACTION_EMERGENCY_STOP, VK_F12);
    setBind(ACTION_QUIT, VK_ESCAPE);
}

void KeyBinds::setBind(const std::string& action, int vkCode) {
    KeyBind bind;
    bind.vkCode = vkCode;
    bind.name = vkToName(vkCode);
    bind.action = action;
    bind.wasPressed = false;
    m_binds[action] = bind;
}

int KeyBinds::getKey(const std::string& action) const {
    auto it = m_binds.find(action);
    if (it != m_binds.end()) return it->second.vkCode;
    return 0;
}

std::string KeyBinds::getKeyName(const std::string& action) const {
    auto it = m_binds.find(action);
    if (it != m_binds.end()) return it->second.name;
    return "?";
}

void KeyBinds::poll() {
    for (auto& [action, bind] : m_binds) {
        bool currentlyPressed = (GetAsyncKeyState(bind.vkCode) & 0x8000) != 0;
        // wasPressed is updated after isJustPressed checks
        bind.wasPressed = currentlyPressed;
    }
}

bool KeyBinds::isJustPressed(const std::string& action) {
    auto it = m_binds.find(action);
    if (it == m_binds.end()) return false;

    bool currentlyPressed = (GetAsyncKeyState(it->second.vkCode) & 0x8000) != 0;
    bool result = currentlyPressed && !it->second.wasPressed;
    it->second.wasPressed = currentlyPressed;
    return result;
}

bool KeyBinds::isHeld(const std::string& action) const {
    auto it = m_binds.find(action);
    if (it == m_binds.end()) return false;
    return (GetAsyncKeyState(it->second.vkCode) & 0x8000) != 0;
}

int KeyBinds::nameToVK(const std::string& name) {
    // Convert name to uppercase for comparison
    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);

    // Function keys
    if (upper == "F1") return VK_F1;
    if (upper == "F2") return VK_F2;
    if (upper == "F3") return VK_F3;
    if (upper == "F4") return VK_F4;
    if (upper == "F5") return VK_F5;
    if (upper == "F6") return VK_F6;
    if (upper == "F7") return VK_F7;
    if (upper == "F8") return VK_F8;
    if (upper == "F9") return VK_F9;
    if (upper == "F10") return VK_F10;
    if (upper == "F11") return VK_F11;
    if (upper == "F12") return VK_F12;

    // Numpad
    if (upper == "NUMPAD0" || upper == "NUM0") return VK_NUMPAD0;
    if (upper == "NUMPAD1" || upper == "NUM1") return VK_NUMPAD1;
    if (upper == "NUMPAD2" || upper == "NUM2") return VK_NUMPAD2;
    if (upper == "NUMPAD3" || upper == "NUM3") return VK_NUMPAD3;
    if (upper == "NUMPAD4" || upper == "NUM4") return VK_NUMPAD4;
    if (upper == "NUMPAD5" || upper == "NUM5") return VK_NUMPAD5;
    if (upper == "NUMPAD6" || upper == "NUM6") return VK_NUMPAD6;
    if (upper == "NUMPAD7" || upper == "NUM7") return VK_NUMPAD7;
    if (upper == "NUMPAD8" || upper == "NUM8") return VK_NUMPAD8;
    if (upper == "NUMPAD9" || upper == "NUM9") return VK_NUMPAD9;

    // Special keys
    if (upper == "INSERT" || upper == "INS") return VK_INSERT;
    if (upper == "DELETE" || upper == "DEL") return VK_DELETE;
    if (upper == "HOME") return VK_HOME;
    if (upper == "END") return VK_END;
    if (upper == "PAGEUP" || upper == "PGUP") return VK_PRIOR;
    if (upper == "PAGEDOWN" || upper == "PGDN") return VK_NEXT;
    if (upper == "ESCAPE" || upper == "ESC") return VK_ESCAPE;
    if (upper == "TAB") return VK_TAB;
    if (upper == "SPACE") return VK_SPACE;
    if (upper == "ENTER" || upper == "RETURN") return VK_RETURN;
    if (upper == "BACKSPACE") return VK_BACK;

    // Letters (A-Z)
    if (upper.length() == 1 && upper[0] >= 'A' && upper[0] <= 'Z') {
        return upper[0]; // VK codes for letters are their ASCII values
    }

    // Numbers (0-9)
    if (upper.length() == 1 && upper[0] >= '0' && upper[0] <= '9') {
        return upper[0];
    }

    return 0; // Unknown
}

std::string KeyBinds::vkToName(int vk) {
    switch (vk) {
        case VK_F1: return "F1";
        case VK_F2: return "F2";
        case VK_F3: return "F3";
        case VK_F4: return "F4";
        case VK_F5: return "F5";
        case VK_F6: return "F6";
        case VK_F7: return "F7";
        case VK_F8: return "F8";
        case VK_F9: return "F9";
        case VK_F10: return "F10";
        case VK_F11: return "F11";
        case VK_F12: return "F12";
        case VK_NUMPAD0: return "Num0";
        case VK_NUMPAD1: return "Num1";
        case VK_NUMPAD2: return "Num2";
        case VK_NUMPAD3: return "Num3";
        case VK_NUMPAD4: return "Num4";
        case VK_NUMPAD5: return "Num5";
        case VK_NUMPAD6: return "Num6";
        case VK_NUMPAD7: return "Num7";
        case VK_NUMPAD8: return "Num8";
        case VK_NUMPAD9: return "Num9";
        case VK_INSERT: return "Insert";
        case VK_DELETE: return "Delete";
        case VK_HOME: return "Home";
        case VK_END: return "End";
        case VK_PRIOR: return "PgUp";
        case VK_NEXT: return "PgDn";
        case VK_ESCAPE: return "Esc";
        case VK_TAB: return "Tab";
        case VK_SPACE: return "Space";
        case VK_RETURN: return "Enter";
        default:
            if (vk >= 'A' && vk <= 'Z') return std::string(1, (char)vk);
            if (vk >= '0' && vk <= '9') return std::string(1, (char)vk);
            return "?";
    }
}
