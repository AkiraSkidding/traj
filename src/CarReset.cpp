#include "CarReset.h"
#include <cstdio>

void CarReset::configure(Method method, const std::string& chatCommand,
                         int keybindVK, float waitTime) {
    m_method = method;
    m_chatCommand = chatCommand;
    m_keybindVK = keybindVK;
    m_waitTime = waitTime;
}

void CarReset::configureFromString(const std::string& methodStr,
                                   const std::string& chatCommand,
                                   int keybindVK, float waitTime) {
    Method method = Method::REVERSE;
    if (methodStr == "chat_command") method = Method::CHAT_COMMAND;
    else if (methodStr == "keybind") method = Method::KEYBIND;
    else if (methodStr == "none") method = Method::NONE;
    else method = Method::REVERSE;

    configure(method, chatCommand, keybindVK, waitTime);
}

void CarReset::execute() {
    switch (m_method) {
        case Method::REVERSE:      executeReverse(); break;
        case Method::CHAT_COMMAND: executeChatCommand(); break;
        case Method::KEYBIND:      executeKeybind(); break;
        case Method::NONE:         break;
    }

    // Wait for the car to settle after reset
    if (m_method != Method::NONE) {
        Sleep(static_cast<DWORD>(m_waitTime * 1000.0f));
    }
}

const char* CarReset::getMethodName() const {
    switch (m_method) {
        case Method::REVERSE:      return "Reverse";
        case Method::CHAT_COMMAND: return "Chat Cmd";
        case Method::KEYBIND:      return "Keybind";
        case Method::NONE:         return "None";
    }
    return "Unknown";
}

HWND CarReset::findGameWindow() const {
    HWND hwnd = FindWindowA(nullptr, "FiveM");
    if (hwnd) return hwnd;
    hwnd = FindWindowA("grcWindow", nullptr);
    if (hwnd) return hwnd;
    hwnd = FindWindowA(nullptr, "Grand Theft Auto V");
    return hwnd;
}

void CarReset::sendKey(WORD vk, bool press) const {
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = vk;
    input.ki.dwFlags = press ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
}

void CarReset::sendString(const std::string& text) const {
    for (char c : text) {
        INPUT inputs[2] = {};

        // Key down
        inputs[0].type = INPUT_KEYBOARD;
        inputs[0].ki.wScan = c;
        inputs[0].ki.dwFlags = KEYEVENTF_UNICODE;

        // Key up
        inputs[1].type = INPUT_KEYBOARD;
        inputs[1].ki.wScan = c;
        inputs[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;

        SendInput(2, inputs, sizeof(INPUT));
        Sleep(5); // Small delay between characters
    }
}

void CarReset::executeReverse() const {
    // Ensure game window is focused
    HWND gameWnd = findGameWindow();
    if (gameWnd) {
        SetForegroundWindow(gameWnd);
        Sleep(50);
    }

    // Release all keys first
    sendKey('W', false);
    sendKey('A', false);
    sendKey('S', false);
    sendKey('D', false);
    Sleep(50);

    // Step 1: Hold brake/reverse for 1.5 seconds to back up from wall
    sendKey('S', true);
    Sleep(1500);
    sendKey('S', false);
    Sleep(100);

    // Step 2: Brief forward + random steer to point in a new direction
    // Alternate left/right to try to unstick
    static int resetCounter = 0;
    resetCounter++;

    WORD steerKey = (resetCounter % 2 == 0) ? 'A' : 'D';
    sendKey(steerKey, true);
    sendKey('W', true);
    Sleep(600);
    sendKey(steerKey, false);
    sendKey('W', false);
    Sleep(100);

    // Step 3: Release everything
    sendKey('W', false);
    sendKey('A', false);
    sendKey('S', false);
    sendKey('D', false);
}

void CarReset::executeChatCommand() const {
    HWND gameWnd = findGameWindow();
    if (gameWnd) {
        SetForegroundWindow(gameWnd);
        Sleep(100);
    }

    // Open chat (T key in FiveM)
    sendKey('T', true);
    Sleep(30);
    sendKey('T', false);
    Sleep(300); // Wait for chat to open

    // Type the command
    sendString(m_chatCommand);
    Sleep(100);

    // Press Enter to send
    sendKey(VK_RETURN, true);
    Sleep(30);
    sendKey(VK_RETURN, false);
    Sleep(100);
}

void CarReset::executeKeybind() const {
    if (m_keybindVK == 0) return;

    HWND gameWnd = findGameWindow();
    if (gameWnd) {
        SetForegroundWindow(gameWnd);
        Sleep(50);
    }

    sendKey(static_cast<WORD>(m_keybindVK), true);
    Sleep(50);
    sendKey(static_cast<WORD>(m_keybindVK), false);
}
