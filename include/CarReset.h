#pragma once
#include <Windows.h>
#include <string>
#include <cstdint>

/// Handles resetting the car position between agents.
/// Multiple strategies supported — configured via config.json.
///
/// Strategies:
///   "reverse"       — back up and straighten via gamepad/keyboard (no server needed)
///   "chat_command"  — type a chat command like /resetcar (needs server resource)
///   "keybind"       — press a FiveM keybind that triggers a teleport
///   "none"          — do nothing (manual reset by user)
class CarReset {
public:
    enum class Method {
        REVERSE,        // Drive backward to unstick, then straighten
        CHAT_COMMAND,   // Open chat, type command, send
        KEYBIND,        // Press a key that triggers server-side reset
        NONE            // No auto-reset
    };

    CarReset() = default;

    /// Configure the reset method
    void configure(Method method, const std::string& chatCommand = "/resetcar",
                   int keybindVK = 0, float waitTime = 2.0f);

    /// Configure from string (matches config.json values)
    void configureFromString(const std::string& methodStr,
                             const std::string& chatCommand = "/resetcar",
                             int keybindVK = 0, float waitTime = 2.0f);

    /// Execute the reset. Blocks until done (including wait time).
    void execute();

    /// Get the configured wait time after reset
    float getWaitTime() const { return m_waitTime; }

    /// Get the method name for display
    const char* getMethodName() const;

private:
    Method m_method = Method::REVERSE;
    std::string m_chatCommand = "/resetcar";
    int m_keybindVK = 0;
    float m_waitTime = 2.0f;

    /// Find FiveM window
    HWND findGameWindow() const;

    /// Send a key press/release
    void sendKey(WORD vk, bool press) const;

    /// Send a string as keyboard input (for chat commands)
    void sendString(const std::string& text) const;

    /// Execute reverse strategy: back up briefly, then straighten
    void executeReverse() const;

    /// Execute chat command strategy
    void executeChatCommand() const;

    /// Execute keybind strategy
    void executeKeybind() const;
};
