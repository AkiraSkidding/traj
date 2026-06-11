#include "VirtualGamepad.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <winioctl.h>
#include <cfgmgr32.h>
#include <initguid.h>

#pragma comment(lib, "cfgmgr32.lib")

// ViGEmBus device interface GUID {96E42B22-F5E9-42F8-B043-ED0F932F7DE2}
DEFINE_GUID(GUID_DEVINTERFACE_VIGEM,
    0x96E42B22, 0xF5E9, 0x42F8, 0xB0, 0x43, 0xED, 0x0F, 0x93, 0x2F, 0x7D, 0xE2);

// IOCTL codes
#define IOCTL_VIGEM_PLUGIN_TARGET CTL_CODE(FILE_DEVICE_BUS_EXTENDER, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_VIGEM_UNPLUG_TARGET CTL_CODE(FILE_DEVICE_BUS_EXTENDER, 0x802, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_VIGEM_X360_SUBMIT   CTL_CODE(FILE_DEVICE_BUS_EXTENDER, 0x805, METHOD_BUFFERED, FILE_ANY_ACCESS)

#pragma pack(push, 1)
struct VIGEM_PLUGIN_TARGET {
    ULONG Size;
    ULONG SerialNo;
    USHORT VendorId;
    USHORT ProductId;
    ULONG TargetType;
};
struct VIGEM_X360_REPORT {
    ULONG Size;
    ULONG SerialNo;
    USHORT wButtons;
    BYTE bLeftTrigger;
    BYTE bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
};
#pragma pack(pop)

static HANDLE g_busHandle = INVALID_HANDLE_VALUE;
static ULONG g_serialNo = 1;

static HANDLE OpenViGEmBus() {
    ULONG bufLen = 0;
    CONFIGRET cr = CM_Get_Device_Interface_List_SizeA(&bufLen, (LPGUID)&GUID_DEVINTERFACE_VIGEM, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT);
    if (cr != CR_SUCCESS || bufLen <= 1) return INVALID_HANDLE_VALUE;

    char* buf = new char[bufLen];
    cr = CM_Get_Device_Interface_ListA((LPGUID)&GUID_DEVINTERFACE_VIGEM, nullptr, buf, bufLen, CM_GET_DEVICE_INTERFACE_LIST_PRESENT);
    if (cr != CR_SUCCESS || buf[0] == '\0') { delete[] buf; return INVALID_HANDLE_VALUE; }

    HANDLE h = CreateFileA(buf, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
    delete[] buf;
    return h;
}

bool VirtualGamepad::loadViGEmClient() { return false; }

bool VirtualGamepad::connect() {
    if (m_connected) return true;

    g_busHandle = OpenViGEmBus();
    if (g_busHandle == INVALID_HANDLE_VALUE) {
        printf("  [!] ViGEmBus device not found. Using enhanced keyboard fallback.\n");
        m_keyboardFallback = true;
        m_connected = true;
        return true;
    }

    VIGEM_PLUGIN_TARGET plugin = {};
    plugin.Size = sizeof(plugin);
    plugin.SerialNo = g_serialNo;
    plugin.VendorId = 0x045E;
    plugin.ProductId = 0x028E;
    plugin.TargetType = 0; // Xbox360

    DWORD br = 0;
    BOOL ok = DeviceIoControl(g_busHandle, IOCTL_VIGEM_PLUGIN_TARGET,
                              &plugin, sizeof(plugin), nullptr, 0, &br, nullptr);
    if (!ok) {
        printf("  [!] ViGEm plugin failed (err=%lu). Using enhanced keyboard fallback.\n", GetLastError());
        CloseHandle(g_busHandle);
        g_busHandle = INVALID_HANDLE_VALUE;
        m_keyboardFallback = true;
        m_connected = true;
        return true;
    }

    printf("  [+] Virtual Xbox 360 controller connected (analog steering)!\n");
    m_keyboardFallback = false;
    m_connected = true;
    return true;
}

void VirtualGamepad::disconnect() {
    if (!m_connected) return;

    if (!m_keyboardFallback && g_busHandle != INVALID_HANDLE_VALUE) {
        update(0.0f, 0.0f, 0.0f);
        Sleep(50);
        VIGEM_PLUGIN_TARGET unplug = {};
        unplug.Size = sizeof(unplug);
        unplug.SerialNo = g_serialNo;
        DWORD br = 0;
        DeviceIoControl(g_busHandle, IOCTL_VIGEM_UNPLUG_TARGET, &unplug, sizeof(unplug), nullptr, 0, &br, nullptr);
        CloseHandle(g_busHandle);
        g_busHandle = INVALID_HANDLE_VALUE;
    }
    if (m_keyboardFallback) {
        pressKey('W', false); pressKey('A', false);
        pressKey('S', false); pressKey('D', false);
    }
    m_connected = false;
}

void VirtualGamepad::update(float leftStickX, float rightTrigger, float leftTrigger) {
    if (!m_connected) return;
    if (m_keyboardFallback) { keyboardUpdate(leftStickX, rightTrigger, leftTrigger); return; }
    if (g_busHandle == INVALID_HANDLE_VALUE) return;

    leftStickX = std::clamp(leftStickX, -1.0f, 1.0f);
    rightTrigger = std::clamp(rightTrigger, 0.0f, 1.0f);
    leftTrigger = std::clamp(leftTrigger, 0.0f, 1.0f);

    VIGEM_X360_REPORT report = {};
    report.Size = sizeof(report);
    report.SerialNo = g_serialNo;
    report.sThumbLX = static_cast<SHORT>(leftStickX * 32767.0f);
    report.bRightTrigger = static_cast<BYTE>(rightTrigger * 255.0f);
    report.bLeftTrigger = static_cast<BYTE>(leftTrigger * 255.0f);

    DWORD br = 0;
    DeviceIoControl(g_busHandle, IOCTL_VIGEM_X360_SUBMIT, &report, sizeof(report), nullptr, 0, &br, nullptr);
}

void VirtualGamepad::keyboardUpdate(float steer, float throttle, float brake) {
    HWND gameWnd = FindWindowA("grcWindow", nullptr);
    if (!gameWnd) gameWnd = FindWindowA(nullptr, "FiveM");
    if (gameWnd && GetForegroundWindow() != gameWnd) {
        SetForegroundWindow(gameWnd);
        Sleep(5);
    }

    // ─── Enhanced PWM Steering ──────────────────────────────────────────────
    //
    // Since keyboard is binary (pressed/not pressed), we simulate analog
    // steering using pulse-width modulation. Each update cycle:
    //   - |steer| > 0.7  → always press
    //   - |steer| > 0.3  → press 2 out of 3 cycles
    //   - |steer| > 0.1  → press 1 out of 3 cycles (light tap)
    //   - |steer| <= 0.1 → release
    //
    // This gives FiveM's input handler time to interpolate, producing
    // semi-analog steering even with keyboard.

    m_pwmCounter++;
    float absSteer = std::abs(steer);

    bool wantA = false, wantD = false;

    if (absSteer > 0.7f) {
        // Full lock
        wantA = (steer < 0);
        wantD = (steer > 0);
    } else if (absSteer > 0.3f) {
        // Medium: press 2 out of 3 cycles
        bool active = (m_pwmCounter % 3) != 0;
        wantA = active && (steer < 0);
        wantD = active && (steer > 0);
    } else if (absSteer > 0.10f) {
        // Light: press 1 out of 3 cycles
        bool active = (m_pwmCounter % 3) == 0;
        wantA = active && (steer < 0);
        wantD = active && (steer > 0);
    }

    // Throttle: similar PWM approach
    bool wantW = false;
    if (throttle > 0.7f) {
        wantW = true;
    } else if (throttle > 0.3f) {
        wantW = (m_pwmCounter % 3) != 0;
    } else if (throttle > 0.1f) {
        wantW = (m_pwmCounter % 4) == 0;
    }

    // Brake
    bool wantS = brake > 0.2f;

    // Only send input changes to reduce overhead
    if (wantA != m_keyA) { pressKey('A', wantA); m_keyA = wantA; }
    if (wantD != m_keyD) { pressKey('D', wantD); m_keyD = wantD; }
    if (wantW != m_keyW) { pressKey('W', wantW); m_keyW = wantW; }
    if (wantS != m_keyS) { pressKey('S', wantS); m_keyS = wantS; }
}

void VirtualGamepad::pressKey(WORD vk, bool press) {
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = vk;
    input.ki.dwFlags = press ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
}
