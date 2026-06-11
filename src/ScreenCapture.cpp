#include "ScreenCapture.h"
#include <cmath>
#include <algorithm>

bool ScreenCapture::initialize(int width, int height) {
    cleanup();

    m_width = width;
    m_height = height;

    m_screenDC = GetDC(nullptr); // Entire screen
    if (!m_screenDC) return false;

    m_memDC = CreateCompatibleDC(m_screenDC);
    if (!m_memDC) return false;

    m_bitmap = CreateCompatibleBitmap(m_screenDC, m_width, m_height);
    if (!m_bitmap) return false;

    m_oldBitmap = (HBITMAP)SelectObject(m_memDC, m_bitmap);

    // Setup bitmap info for pixel extraction
    m_bmi = {};
    m_bmi.biSize = sizeof(BITMAPINFOHEADER);
    m_bmi.biWidth = m_width;
    m_bmi.biHeight = -m_height; // Top-down
    m_bmi.biPlanes = 1;
    m_bmi.biBitCount = 32; // BGRA
    m_bmi.biCompression = BI_RGB;

    m_pixels.resize(m_width * m_height * 4, 0);
    m_prevFrameGray.resize(m_width * m_height, 0);
    m_hasPrevFrame = false;
    m_smoothedSpeed = 0.0f;

    return true;
}

bool ScreenCapture::capture() {
    if (!m_screenDC || !m_memDC) return false;

    // Get screen dimensions
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);

    // Stretch-blit the screen to our smaller buffer
    SetStretchBltMode(m_memDC, HALFTONE);
    StretchBlt(m_memDC, 0, 0, m_width, m_height,
               m_screenDC, 0, 0, screenW, screenH, SRCCOPY);

    // Extract pixels
    GetDIBits(m_memDC, m_bitmap, 0, m_height,
              m_pixels.data(), (BITMAPINFO*)&m_bmi, DIB_RGB_COLORS);

    return true;
}

uint32_t ScreenCapture::getPixel(int x, int y) const {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) return 0;
    int idx = (y * m_width + x) * 4;
    uint8_t b = m_pixels[idx];
    uint8_t g = m_pixels[idx + 1];
    uint8_t r = m_pixels[idx + 2];
    return (r << 16) | (g << 8) | b;
}

uint8_t ScreenCapture::getGray(int x, int y) const {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) return 0;
    int idx = (y * m_width + x) * 4;
    uint8_t b = m_pixels[idx];
    uint8_t g = m_pixels[idx + 1];
    uint8_t r = m_pixels[idx + 2];
    return static_cast<uint8_t>(0.299f * r + 0.587f * g + 0.114f * b);
}

void ScreenCapture::getRGB(int x, int y, uint8_t& r, uint8_t& g, uint8_t& b) const {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height) {
        r = g = b = 0;
        return;
    }
    int idx = (y * m_width + x) * 4;
    b = m_pixels[idx];
    g = m_pixels[idx + 1];
    r = m_pixels[idx + 2];
}

void ScreenCapture::rgbToHSV(uint8_t r, uint8_t g, uint8_t b, float& h, float& s, float& v) {
    float rf = r / 255.0f;
    float gf = g / 255.0f;
    float bf = b / 255.0f;

    float maxC = std::max({ rf, gf, bf });
    float minC = std::min({ rf, gf, bf });
    float delta = maxC - minC;

    v = maxC;

    if (maxC < 0.001f) {
        s = 0.0f;
        h = 0.0f;
        return;
    }

    s = delta / maxC;

    if (delta < 0.001f) {
        h = 0.0f;
        return;
    }

    if (rf >= maxC) {
        h = 60.0f * std::fmod((gf - bf) / delta, 6.0f);
    } else if (gf >= maxC) {
        h = 60.0f * ((bf - rf) / delta + 2.0f);
    } else {
        h = 60.0f * ((rf - gf) / delta + 4.0f);
    }

    if (h < 0.0f) h += 360.0f;
}

float ScreenCapture::castRay(int startX, int startY, float dirX, float dirY,
                             int maxPixels, uint8_t roadColor, int threshold) const {
    float x = static_cast<float>(startX);
    float y = static_cast<float>(startY);

    for (int step = 0; step < maxPixels; ++step) {
        x += dirX;
        y += dirY;

        int px = static_cast<int>(x);
        int py = static_cast<int>(y);

        // Out of bounds = edge
        if (px < 0 || px >= m_width || py < 0 || py >= m_height) {
            return static_cast<float>(step) / maxPixels;
        }

        uint8_t gray = getGray(px, py);
        int diff = std::abs(static_cast<int>(gray) - static_cast<int>(roadColor));

        // If color differs significantly from road, we hit an edge
        if (diff > threshold) {
            return static_cast<float>(step) / maxPixels;
        }
    }

    return 1.0f; // Reached max distance, no edge found
}

float ScreenCapture::castRayHSV(int startX, int startY, float dirX, float dirY,
                                int maxPixels,
                                float refH, float refS, float refV,
                                float hueTolerance, float satTolerance,
                                float valTolerance) const {
    float x = static_cast<float>(startX);
    float y = static_cast<float>(startY);

    int edgeCount = 0; // Require consecutive edge pixels to avoid noise

    for (int step = 0; step < maxPixels; ++step) {
        x += dirX;
        y += dirY;

        int px = static_cast<int>(x);
        int py = static_cast<int>(y);

        if (px < 0 || px >= m_width || py < 0 || py >= m_height) {
            return static_cast<float>(step) / maxPixels;
        }

        uint8_t r, g, b;
        getRGB(px, py, r, g, b);

        float h, s, v;
        rgbToHSV(r, g, b, h, s, v);

        // Compute HSV distance
        float hueDiff = std::abs(h - refH);
        if (hueDiff > 180.0f) hueDiff = 360.0f - hueDiff; // Wrap around

        float satDiff = std::abs(s - refS);
        float valDiff = std::abs(v - refV);

        // For dark pixels (road in shadow), relax hue tolerance
        float effectiveHueTol = hueTolerance;
        if (v < 0.3f || refV < 0.3f) {
            effectiveHueTol = 180.0f; // Don't compare hue for very dark pixels
        }

        bool isEdge = (hueDiff > effectiveHueTol) ||
                      (satDiff > satTolerance) ||
                      (valDiff > valTolerance);

        if (isEdge) {
            edgeCount++;
            // Require 2 consecutive edge pixels to confirm (reduces noise)
            if (edgeCount >= 2) {
                return static_cast<float>(step - 1) / maxPixels;
            }
        } else {
            edgeCount = 0;
        }
    }

    return 1.0f;
}

uint8_t ScreenCapture::getRoadColorAtCar() const {
    // Sample the road color just ahead of the car (bottom center, slightly up)
    int cx = m_width / 2;
    int cy = m_height * 3 / 4; // 75% down = just in front of car

    // Average a larger area for stability (7x7 instead of 5x5)
    int sum = 0;
    int count = 0;
    for (int dy = -3; dy <= 3; ++dy) {
        for (int dx = -3; dx <= 3; ++dx) {
            sum += getGray(cx + dx, cy + dy);
            count++;
        }
    }
    return static_cast<uint8_t>(sum / count);
}

void ScreenCapture::getRoadHSVAtCar(float& h, float& s, float& v) const {
    int cx = m_width / 2;
    int cy = m_height * 3 / 4;

    // Multi-sample average in HSV
    float sumH = 0.0f, sumS = 0.0f, sumV = 0.0f;
    int count = 0;

    // Sample multiple points around the car position
    const int offsets[][2] = {
        {0, 0}, {-5, 0}, {5, 0}, {0, -5}, {0, 5},
        {-3, -3}, {3, -3}, {-3, 3}, {3, 3},
        {0, -10}, {-8, 0}, {8, 0}
    };

    for (const auto& off : offsets) {
        int px = cx + off[0];
        int py = cy + off[1];
        if (px < 0 || px >= m_width || py < 0 || py >= m_height) continue;

        uint8_t r, g, b;
        getRGB(px, py, r, g, b);

        float ph, ps, pv;
        rgbToHSV(r, g, b, ph, ps, pv);

        sumH += ph;
        sumS += ps;
        sumV += pv;
        count++;
    }

    if (count > 0) {
        h = sumH / count;
        s = sumS / count;
        v = sumV / count;
    } else {
        h = 0.0f;
        s = 0.0f;
        v = 0.5f;
    }
}

float ScreenCapture::estimateSpeed() {
    // Compare middle band of screen between frames using pixel differences
    // Returns smoothed speed estimate

    if (!m_hasPrevFrame) {
        // Store current frame for next comparison
        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                m_prevFrameGray[y * m_width + x] = getGray(x, y);
            }
        }
        m_hasPrevFrame = true;
        return 0.0f;
    }

    // Compare bottom 60% of screen (where road motion is visible)
    // Skip the very bottom (car/HUD) and very top (sky — doesn't move much)
    float totalDiff = 0.0f;
    int samples = 0;
    int yStart = m_height * 2 / 10;  // 20% from top
    int yEnd = m_height * 8 / 10;    // 80% from top

    for (int y = yStart; y < yEnd; y += 2) {
        for (int x = 0; x < m_width; x += 2) {
            int idx = y * m_width + x;
            uint8_t curr = getGray(x, y);
            int diff = std::abs(static_cast<int>(curr) - static_cast<int>(m_prevFrameGray[idx]));
            totalDiff += static_cast<float>(diff);
            samples++;
        }
    }

    // Update prev frame
    for (int y = 0; y < m_height; ++y) {
        for (int x = 0; x < m_width; ++x) {
            m_prevFrameGray[y * m_width + x] = getGray(x, y);
        }
    }

    float avgDiff = totalDiff / std::max(samples, 1);

    // Map pixel difference to approximate speed (m/s)
    // Calibrated: avgDiff of ~5 ≈ idle, ~20 ≈ moderate speed, ~40+ ≈ fast
    float rawSpeed = std::max(0.0f, (avgDiff - 3.0f) * 1.5f);
    rawSpeed = std::min(rawSpeed, 80.0f);

    // Exponential moving average for smoothing
    m_smoothedSpeed = m_smoothedSpeed * 0.7f + rawSpeed * 0.3f;

    return m_smoothedSpeed;
}

float ScreenCapture::readSpeedFromHUD() const {
    // The GTA V / FiveM speedometer is in the bottom-right area of the screen
    // This is a simplified approach — we look at the brightness pattern
    // For now, return -1 (not implemented) and rely on pixel-diff speed
    return -1.0f;
}

void ScreenCapture::cleanup() {
    if (m_memDC && m_oldBitmap) {
        SelectObject(m_memDC, m_oldBitmap);
        m_oldBitmap = nullptr;
    }
    if (m_bitmap) { DeleteObject(m_bitmap); m_bitmap = nullptr; }
    if (m_memDC) { DeleteDC(m_memDC); m_memDC = nullptr; }
    if (m_screenDC) { ReleaseDC(nullptr, m_screenDC); m_screenDC = nullptr; }
    m_pixels.clear();
    m_prevFrameGray.clear();
    m_hasPrevFrame = false;
}
