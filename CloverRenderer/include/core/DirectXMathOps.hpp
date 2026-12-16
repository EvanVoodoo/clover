#pragma once
#include <DirectXMath.h>

namespace DirectX
{
    // Unary
    constexpr XMFLOAT2 operator-(const XMFLOAT2& v) noexcept { return { -v.x, -v.y }; }

    // Component-wise vector (op) vector
    constexpr XMFLOAT2 operator+(const XMFLOAT2& a, const XMFLOAT2& b) noexcept { return { a.x + b.x, a.y + b.y }; }
    constexpr XMFLOAT2 operator-(const XMFLOAT2& a, const XMFLOAT2& b) noexcept { return { a.x - b.x, a.y - b.y }; }
    constexpr XMFLOAT2 operator*(const XMFLOAT2& a, const XMFLOAT2& b) noexcept { return { a.x * b.x, a.y * b.y }; }
    constexpr XMFLOAT2 operator/(const XMFLOAT2& a, const XMFLOAT2& b) noexcept { return { a.x / b.x, a.y / b.y }; }

    // Vector (op) scalar
    constexpr XMFLOAT2 operator*(const XMFLOAT2& v, float s) noexcept { return { v.x * s, v.y * s }; }
    constexpr XMFLOAT2 operator*(float s, const XMFLOAT2& v) noexcept { return { v.x * s, v.y * s }; }
    constexpr XMFLOAT2 operator/(const XMFLOAT2& v, float s) noexcept { return { v.x / s, v.y / s }; }

    // Compound assignment
    constexpr XMFLOAT2& operator+=(XMFLOAT2& a, const XMFLOAT2& b) noexcept { a.x += b.x; a.y += b.y; return a; }
    constexpr XMFLOAT2& operator-=(XMFLOAT2& a, const XMFLOAT2& b) noexcept { a.x -= b.x; a.y -= b.y; return a; }
    constexpr XMFLOAT2& operator*=(XMFLOAT2& a, const XMFLOAT2& b) noexcept { a.x *= b.x; a.y *= b.y; return a; }
    constexpr XMFLOAT2& operator/=(XMFLOAT2& a, const XMFLOAT2& b) noexcept { a.x /= b.x; a.y /= b.y; return a; }
    constexpr XMFLOAT2& operator*=(XMFLOAT2& v, float s) noexcept { v.x *= s; v.y *= s; return v; }
    constexpr XMFLOAT2& operator/=(XMFLOAT2& v, float s) noexcept { v.x /= s; v.y /= s; return v; }
}