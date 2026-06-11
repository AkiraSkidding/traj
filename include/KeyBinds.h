#pragma once
#include <Windows.h>
#include <string>
#include <unordered_map>

/// Represents a single key binding
struct KeyBind {
    int vkCode = 0;           // Virtual key code (VK_F7, etc.)
    std::string name;         // Display name ("F7", "Numpad1", etc.)
    std::string action;       // Action identifier ("toggle_ai", "record", etc.)
    bool wasPressed = false;  // Previous frame state (for edge detection)
};

/// Manages configurable key bindings loaded from config.json
class KeyBinds {
public:
    KeyBinds() = default;

    /// Load key bindings from config, or use defaults
    void loadDefaults();

    /// Set a specific binding
    void setBind(const std::string& action, int vkCode);

    /// Get the virtual key code for an action
    int getKey(const std::string& action) const;

    /// Get the display name for an action's key
    std::string getKeyName(const std::string& action) const;

    /// Check if an action was just pressed (edge-triggered, not held)
    bool isJustPressed(const std::string& action);

    /// Check if an action is currently held down
    bool isHeld(const std::string& action) const;

    /// Poll all keys (call once per input tick)
    void poll();

    /// Convert a key name string to VK code
    static int nameToVK(const std::string& name);

    /// Convert a VK code to display name
    static std::string vkToName(int vk);

    // Action name constants
    static constexpr const char* ACTION_TOGGLE_AI = "toggle_ai";
    static constexpr const char* ACTION_RECORD = "record";
    static constexpr const char* ACTION_AGGRO_UP = "aggro_up";
    static constexpr const char* ACTION_AGGRO_DOWN = "aggro_down";
    static constexpr const char* ACTION_EMERGENCY_STOP = "emergency_stop";
    static constexpr const char* ACTION_QUIT = "quit";

private:
    std::unordered_map<std::string, KeyBind> m_binds;
};
