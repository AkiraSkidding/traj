#include "Overlay.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

// Store instance pointer for WndProc access
static Overlay* g_overlayInstance = nullptr;

static const wchar_t* OVERLAY_CLASS = L"RacingAI_Overlay";

bool Overlay::create() {
    g_overlayInstance = this;

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = OVERLAY_CLASS;
    wc.hbrBackground = nullptr;

    RegisterClassExW(&wc);

    // Create a layered, transparent, topmost, click-through window
    m_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        OVERLAY_CLASS,
        L"Racing AI",
        WS_POPUP,
        0, 0, 350, 280,
        nullptr, nullptr,
        GetModuleHandle(nullptr),
        nullptr
    );

    if (!m_hwnd) return false;

    // Set transparency: use color key for fully transparent background
    SetLayeredWindowAttributes(m_hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);

    // Position in top-left corner of the game window
    HWND gameWnd = findGameWindow();
    if (gameWnd) {
        RECT gameRect;
        GetWindowRect(gameWnd, &gameRect);
        SetWindowPos(m_hwnd, HWND_TOPMOST,
                     gameRect.left + 20, gameRect.top + 60,
                     350, 280, SWP_NOSIZE);
    }

    ShowWindow(m_hwnd, SW_SHOW);
    UpdateWindow(m_hwnd);

    m_alive.store(true);
    return true;
}

void Overlay::destroy() {
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    UnregisterClassW(OVERLAY_CLASS, GetModuleHandle(nullptr));
    m_alive.store(false);
    g_overlayInstance = nullptr;
}

void Overlay::processMessages() {
    MSG msg;
    while (PeekMessage(&msg, m_hwnd, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // Reposition on top of game window each frame
    HWND gameWnd = findGameWindow();
    if (gameWnd && m_hwnd) {
        RECT gameRect;
        GetWindowRect(gameWnd, &gameRect);
        SetWindowPos(m_hwnd, HWND_TOPMOST,
                     gameRect.left + 20, gameRect.top + 60,
                     0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    }

    // Force repaint
    if (m_hwnd) {
        InvalidateRect(m_hwnd, nullptr, TRUE);
        UpdateWindow(m_hwnd);
    }
}

void Overlay::paint(HDC hdc, RECT clientRect) {
    int w = clientRect.right - clientRect.left;
    int h = clientRect.bottom - clientRect.top;

    // Fill background with semi-transparent dark (using a solid brush since we use color key)
    HBRUSH bgBrush = CreateSolidBrush(RGB(20, 20, 30));
    FillRect(hdc, &clientRect, bgBrush);
    DeleteObject(bgBrush);

    SetBkMode(hdc, TRANSPARENT);

    // Title bar
    HFONT titleFont = CreateFontA(18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Consolas");
    HFONT bodyFont = CreateFontA(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Consolas");

    SelectObject(hdc, titleFont);

    // Status indicator
    if (m_aiActive) {
        SetTextColor(hdc, RGB(0, 255, 100));
        TextOutA(hdc, 10, 8, "[ AI ACTIVE ]", 13);
    } else if (m_recording) {
        SetTextColor(hdc, RGB(255, 80, 80));
        TextOutA(hdc, 10, 8, "[ RECORDING ]", 13);
    } else {
        SetTextColor(hdc, RGB(150, 150, 150));
        TextOutA(hdc, 10, 8, "[   IDLE   ]", 12);
    }

    // Separator
    HPEN sepPen = CreatePen(PS_SOLID, 1, RGB(60, 60, 80));
    SelectObject(hdc, sepPen);
    MoveToEx(hdc, 10, 30, nullptr);
    LineTo(hdc, w - 10, 30);
    DeleteObject(sepPen);

    SelectObject(hdc, bodyFont);
    int y = 38;
    char buf[128];

    // Speed
    SetTextColor(hdc, RGB(200, 200, 255));
    snprintf(buf, sizeof(buf), "Speed: %.0f km/h", m_speed);
    TextOutA(hdc, 10, y, buf, (int)strlen(buf));
    y += 20;

    // Reward Score (big, colored)
    if (m_rewardDelta >= 0) {
        SetTextColor(hdc, RGB(50, 255, 120));
    } else {
        SetTextColor(hdc, RGB(255, 80, 60));
    }
    snprintf(buf, sizeof(buf), "Score: %.0f  (%+.1f/s)", m_rewardScore, m_rewardDelta);
    TextOutA(hdc, 10, y, buf, (int)strlen(buf));
    y += 22;

    // Reward bar
    drawBar(hdc, 10, y, w - 20, 12,
            m_rewardScore / 1000.0f, // Normalize to 1000 for full bar
            RGB(50, 200, 100), RGB(40, 40, 50));
    y += 18;

    // Grip level
    SetTextColor(hdc, RGB(200, 200, 200));
    snprintf(buf, sizeof(buf), "Grip: %.0f%%", m_gripLevel * 100.0f);
    TextOutA(hdc, 10, y, buf, (int)strlen(buf));

    COLORREF gripColor = RGB(50, 255, 100);
    if (m_gripLevel < 0.5f) gripColor = RGB(255, 80, 60);
    else if (m_gripLevel < 0.8f) gripColor = RGB(255, 200, 50);
    drawBar(hdc, 100, y + 2, w - 120, 10, m_gripLevel, gripColor, RGB(40, 40, 50));
    y += 20;

    // Stability warning
    if (m_stabilityWarning) {
        SetTextColor(hdc, RGB(255, 60, 60));
        TextOutA(hdc, 10, y, "!! GRIP LOSS !!", 15);
    }
    y += 20;

    // Aggressiveness
    SetTextColor(hdc, RGB(180, 180, 220));
    snprintf(buf, sizeof(buf), "Aggro: %.0f%%", m_aggressiveness * 100.0f);
    TextOutA(hdc, 10, y, buf, (int)strlen(buf));
    drawBar(hdc, 100, y + 2, w - 120, 10, m_aggressiveness,
            RGB(255, 150, 50), RGB(40, 40, 50));
    y += 22;

    // Track info
    SetTextColor(hdc, RGB(150, 150, 180));
    snprintf(buf, sizeof(buf), "Track: %d nodes", m_trackNodes);
    TextOutA(hdc, 10, y, buf, (int)strlen(buf));
    y += 22;

    // Separator
    HPEN sep2 = CreatePen(PS_SOLID, 1, RGB(60, 60, 80));
    SelectObject(hdc, sep2);
    MoveToEx(hdc, 10, y, nullptr);
    LineTo(hdc, w - 10, y);
    DeleteObject(sep2);
    y += 8;

    // Keybinds
    SetTextColor(hdc, RGB(120, 120, 160));
    snprintf(buf, sizeof(buf), "[%s] Toggle AI   [%s] Record",
             m_toggleKeyName.c_str(), m_recordKeyName.c_str());
    TextOutA(hdc, 10, y, buf, (int)strlen(buf));

    DeleteObject(titleFont);
    DeleteObject(bodyFont);
}

void Overlay::drawBar(HDC hdc, int x, int y, int width, int height,
                      float value, COLORREF fillColor, COLORREF bgColor) {
    value = std::max(0.0f, std::min(1.0f, value));

    // Background
    RECT bgRect = { x, y, x + width, y + height };
    HBRUSH bgBrush = CreateSolidBrush(bgColor);
    FillRect(hdc, &bgRect, bgBrush);
    DeleteObject(bgBrush);

    // Fill
    int fillWidth = static_cast<int>(width * value);
    if (fillWidth > 0) {
        RECT fillRect = { x, y, x + fillWidth, y + height };
        HBRUSH fillBrush = CreateSolidBrush(fillColor);
        FillRect(hdc, &fillRect, fillBrush);
        DeleteObject(fillBrush);
    }

    // Border
    HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(80, 80, 100));
    HBRUSH nullBrush = (HBRUSH)GetStockObject(NULL_BRUSH);
    SelectObject(hdc, borderPen);
    SelectObject(hdc, nullBrush);
    Rectangle(hdc, x, y, x + width, y + height);
    DeleteObject(borderPen);
}

LRESULT CALLBACK Overlay::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);

            // Double buffer to prevent flicker
            RECT clientRect;
            GetClientRect(hwnd, &clientRect);
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBmp = CreateCompatibleBitmap(hdc, clientRect.right, clientRect.bottom);
            SelectObject(memDC, memBmp);

            if (g_overlayInstance) {
                g_overlayInstance->paint(memDC, clientRect);
            }

            BitBlt(hdc, 0, 0, clientRect.right, clientRect.bottom, memDC, 0, 0, SRCCOPY);
            DeleteObject(memBmp);
            DeleteDC(memDC);

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            if (g_overlayInstance) {
                g_overlayInstance->m_alive.store(false);
            }
            return 0;
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

HWND Overlay::findGameWindow() {
    // Try common FiveM window titles
    HWND hwnd = FindWindowA(nullptr, "FiveM");
    if (hwnd) return hwnd;

    hwnd = FindWindowA("grcWindow", nullptr);
    if (hwnd) return hwnd;

    hwnd = FindWindowA(nullptr, "Grand Theft Auto V");
    return hwnd;
}
