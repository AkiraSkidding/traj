#pragma once
#include <Windows.h>
#include <string>
#include <atomic>

/// Transparent overlay window drawn on top of the game.
/// Shows AI status, reward score, speed, and keybind info.
class Overlay {
public:
    Overlay() = default;
    ~Overlay() { destroy(); }

    /// Create the overlay window (call from main thread)
    bool create();

    /// Destroy the overlay
    void destroy();

    /// Process window messages (call in a loop or from a thread)
    void processMessages();

    /// Check if overlay is still alive
    bool isAlive() const { return m_alive.load(); }

    // ─── Data to display (set from AI thread) ────────────────────────────────

    void setAIActive(bool active) { m_aiActive = active; }
    void setRecording(bool recording) { m_recording = recording; }
    void setSpeed(float kmh) { m_speed = kmh; }
    void setRewardScore(float score) { m_rewardScore = score; }
    void setRewardDelta(float delta) { m_rewardDelta = delta; }
    void setGripLevel(float grip) { m_gripLevel = grip; }
    void setAggressiveness(float aggro) { m_aggressiveness = aggro; }
    void setTrackNodes(int count) { m_trackNodes = count; }
    void setToggleKeyName(const std::string& name) { m_toggleKeyName = name; }
    void setRecordKeyName(const std::string& name) { m_recordKeyName = name; }
    void setStabilityWarning(bool warn) { m_stabilityWarning = warn; }

private:
    HWND m_hwnd = nullptr;
    std::atomic<bool> m_alive{ false };

    // Display state
    bool m_aiActive = false;
    bool m_recording = false;
    float m_speed = 0.0f;
    float m_rewardScore = 0.0f;
    float m_rewardDelta = 0.0f;
    float m_gripLevel = 1.0f;
    float m_aggressiveness = 0.75f;
    int m_trackNodes = 0;
    std::string m_toggleKeyName = "F7";
    std::string m_recordKeyName = "F9";
    bool m_stabilityWarning = false;

    /// Paint the overlay content
    void paint(HDC hdc, RECT clientRect);

    /// Draw a progress bar
    void drawBar(HDC hdc, int x, int y, int width, int height,
                 float value, COLORREF fillColor, COLORREF bgColor);

    /// Window procedure
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    /// Find the game window to position overlay on top
    static HWND findGameWindow();
};
