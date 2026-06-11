#pragma once
#include <Windows.h>
#include <vector>
#include <cstdint>

/// Fast screen capture using BitBlt (works with any game, even fullscreen borderless).
/// Captures a region of the screen and provides pixel access for LIDAR simulation.
///
/// v2: HSV-based edge detection, multi-sample road color, smoothed speed estimation.
class ScreenCapture {
public:
    ScreenCapture() = default;
    ~ScreenCapture() { cleanup(); }

    /// Initialize capture for the game window
    /// @param width   Capture width (downscaled for performance)
    /// @param height  Capture height
    bool initialize(int width = 320, int height = 180);

    /// Capture a frame
    bool capture();

    /// Get pixel at (x, y) as RGB
    /// @return packed RGB (0xRRGGBB)
    uint32_t getPixel(int x, int y) const;

    /// Get grayscale value at (x, y) — 0 (black) to 255 (white)
    uint8_t getGray(int x, int y) const;

    /// Get RGB components at (x, y)
    void getRGB(int x, int y, uint8_t& r, uint8_t& g, uint8_t& b) const;

    /// Convert RGB to HSV (H: 0-360, S: 0-1, V: 0-1)
    static void rgbToHSV(uint8_t r, uint8_t g, uint8_t b, float& h, float& s, float& v);

    /// Simulate a LIDAR ray from a point in a direction
    /// Returns normalized distance (0=hit immediately, 1=reached max distance)
    /// v2: Uses HSV comparison for lighting-robust edge detection
    float castRay(int startX, int startY, float dirX, float dirY,
                  int maxPixels, uint8_t roadColor, int threshold) const;

    /// Cast ray using HSV-based edge detection (more robust)
    /// @param refH, refS, refV  Reference road color in HSV
    /// @param hueTolerance      Max hue difference (degrees)
    /// @param satTolerance      Max saturation difference
    /// @param valTolerance      Max value difference
    float castRayHSV(int startX, int startY, float dirX, float dirY,
                     int maxPixels,
                     float refH, float refS, float refV,
                     float hueTolerance = 40.0f,
                     float satTolerance = 0.25f,
                     float valTolerance = 0.30f) const;

    /// Get the road color at the car's position (multi-sample average)
    /// Returns grayscale for backward compat
    uint8_t getRoadColorAtCar() const;

    /// Get the road HSV color at the car's position (multi-sample average)
    void getRoadHSVAtCar(float& h, float& s, float& v) const;

    /// Estimate speed from screen pixel changes between frames
    /// v2: Returns exponentially-smoothed value
    float estimateSpeed();

    /// Read the speedometer from the HUD (bottom-right area)
    /// Returns estimated speed in km/h, or -1 if can't read
    float readSpeedFromHUD() const;

    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }

    /// Get raw pixel buffer (BGRA format)
    const uint8_t* getBuffer() const { return m_pixels.data(); }

    void cleanup();

private:
    int m_width = 0;
    int m_height = 0;
    HDC m_screenDC = nullptr;
    HDC m_memDC = nullptr;
    HBITMAP m_bitmap = nullptr;
    HBITMAP m_oldBitmap = nullptr;
    std::vector<uint8_t> m_pixels; // BGRA buffer
    BITMAPINFOHEADER m_bmi = {};

    // Speed estimation state
    std::vector<uint8_t> m_prevFrameGray;
    bool m_hasPrevFrame = false;
    float m_smoothedSpeed = 0.0f;
};
