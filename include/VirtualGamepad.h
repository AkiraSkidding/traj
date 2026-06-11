#pragma once
#include <Windows.h>
#include <cstdint>

/// Minimal virtual Xbox 360 gamepad using ViGEmBus driver.
/// Loads ViGEmClient.dll dynamically — if not found, falls back to keyboard.
/// Provides smooth analog steering/throttle/brake to GTA V.
///
/// v2: Enhanced keyboard fallback with pulse-width modulation for semi-analog control.
class VirtualGamepad {
public:
    VirtualGamepad() = default;
    ~VirtualGamepad() { disconnect(); }

    /// Connect to ViGEmBus and create a virtual Xbox 360 controller
    bool connect();

    /// Disconnect and remove the virtual controller
    void disconnect();

    /// Check if connected
    bool isConnected() const { return m_connected; }

    /// Update the gamepad state
    /// @param leftStickX  -1.0 (left) to +1.0 (right) — steering
    /// @param rightTrigger 0.0 to 1.0 — throttle (RT)
    /// @param leftTrigger  0.0 to 1.0 — brake (LT)
    void update(float leftStickX, float rightTrigger, float leftTrigger);

    /// Whether we're using keyboard fallback
    bool isKeyboardFallback() const { return m_keyboardFallback; }

private:
    bool m_connected = false;
    bool m_keyboardFallback = false;

    // ViGEm handles (opaque pointers loaded dynamically)
    void* m_client = nullptr;   // PVIGEM_CLIENT
    void* m_pad = nullptr;      // PVIGEM_TARGET
    HMODULE m_vigemDll = nullptr;

    // Function pointers loaded from ViGEmClient.dll
    using AllocFn = void*(*)();
    using ConnectFn = uint32_t(*)(void*);
    using FreeFn = void(*)(void*);
    using TargetX360AllocFn = void*(*)();
    using TargetAddFn = uint32_t(*)(void*, void*);
    using TargetRemoveFn = uint32_t(*)(void*, void*);
    using TargetFreeFn = void(*)(void*);
    using X360UpdateFn = uint32_t(*)(void*, void*, uint8_t, uint8_t, uint8_t, uint8_t, int16_t, int16_t, int16_t, int16_t);

    AllocFn m_alloc = nullptr;
    ConnectFn m_connect = nullptr;
    FreeFn m_free = nullptr;
    TargetX360AllocFn m_targetAlloc = nullptr;
    TargetAddFn m_targetAdd = nullptr;
    TargetRemoveFn m_targetRemove = nullptr;
    TargetFreeFn m_targetFree = nullptr;
    X360UpdateFn m_x360Update = nullptr;

    /// Try to load ViGEmClient.dll
    bool loadViGEmClient();

    /// Enhanced keyboard fallback with PWM for semi-analog control
    void keyboardUpdate(float steer, float throttle, float brake);

    // Track keyboard state to only send changes
    bool m_keyW = false, m_keyA = false, m_keyS = false, m_keyD = false;
    void pressKey(WORD vk, bool press);

    // PWM counter for semi-analog keyboard steering
    int m_pwmCounter = 0;
};
