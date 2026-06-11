#pragma once
#include <cmath>
#include <algorithm>

/// 3D vector matching GTA V's coordinate system (X=East, Y=North, Z=Up)
struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vector3() = default;
    Vector3(float x, float y, float z) : x(x), y(y), z(z) {}

    Vector3 operator+(const Vector3& other) const {
        return { x + other.x, y + other.y, z + other.z };
    }

    Vector3 operator-(const Vector3& other) const {
        return { x - other.x, y - other.y, z - other.z };
    }

    Vector3 operator*(float scalar) const {
        return { x * scalar, y * scalar, z * scalar };
    }

    Vector3 operator/(float scalar) const {
        return { x / scalar, y / scalar, z / scalar };
    }

    Vector3& operator+=(const Vector3& other) {
        x += other.x; y += other.y; z += other.z;
        return *this;
    }

    float dot(const Vector3& other) const {
        return x * other.x + y * other.y + z * other.z;
    }

    Vector3 cross(const Vector3& other) const {
        return {
            y * other.z - z * other.y,
            z * other.x - x * other.z,
            x * other.y - y * other.x
        };
    }

    float length() const {
        return std::sqrt(x * x + y * y + z * z);
    }

    float lengthSquared() const {
        return x * x + y * y + z * z;
    }

    float length2D() const {
        return std::sqrt(x * x + y * y);
    }

    Vector3 normalized() const {
        float len = length();
        if (len < 0.0001f) return { 0, 0, 0 };
        return *this / len;
    }

    float distanceTo(const Vector3& other) const {
        return (*this - other).length();
    }

    float distanceTo2D(const Vector3& other) const {
        float dx = x - other.x;
        float dy = y - other.y;
        return std::sqrt(dx * dx + dy * dy);
    }

    /// Linearly interpolate between this and target
    Vector3 lerp(const Vector3& target, float t) const {
        t = std::clamp(t, 0.0f, 1.0f);
        return *this + (target - *this) * t;
    }

    /// Angle in radians on the XY plane
    float heading() const {
        return std::atan2(y, x);
    }
};
