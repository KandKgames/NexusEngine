#pragma once
#include <array>
#include <cmath>

namespace nexus {
struct Vec3 {
    float x{}, y{}, z{};
    constexpr Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    constexpr Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr float dot(Vec3 b) const { return x * b.x + y * b.y + z * b.z; }
    constexpr Vec3 cross(Vec3 b) const {
        return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x};
    }
    float length() const { return std::sqrt(dot(*this)); }
    Vec3 normalized() const {
        float n = length();
        return n > 0 ? *this * (1 / n) : Vec3{};
    }
};
struct Quat {
    float x{}, y{}, z{}, w{1};
    /// Right-handed rotation, angle in radians.
    static Quat axisAngle(Vec3 axis, float angle) {
        if (axis.dot(axis) == 0)
            return {};
        auto v = axis.normalized() * std::sin(angle / 2);
        return {v.x, v.y, v.z, std::cos(angle / 2)};
    }
    Quat operator*(Quat b) const {
        Vec3 u{x, y, z}, v{b.x, b.y, b.z};
        auto r = u * b.w + v * w + u.cross(v);
        return {r.x, r.y, r.z, w * b.w - u.dot(v)};
    }
    Vec3 rotate(Vec3 v) const {
        Vec3 u{x, y, z};
        float n = u.dot(u) + w * w;
        return n > 0 ? v + u.cross(v * w + u.cross(v)) * (2 / n) : v;
    }
};
/// Column-major storage. A * B applies B first.
struct Mat4 {
    std::array<float, 16> m{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Mat4 operator*(const Mat4& b) const {
        Mat4 r;
        r.m.fill(0);
        for (int j = 0; j < 4; ++j)
            for (int i = 0; i < 4; ++i)
                for (int k = 0; k < 4; ++k)
                    r.m[j * 4 + i] += m[k * 4 + i] * b.m[j * 4 + k];
        return r;
    }
    Vec3 point(Vec3 p) const {
        return {m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12],
                m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13],
                m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]};
    }
};
struct Transform {
    Vec3 position{};
    Quat rotation{};
    Vec3 scale{1, 1, 1};
    Mat4 matrix() const {
        auto a = rotation.rotate({scale.x, 0, 0}), b = rotation.rotate({0, scale.y, 0}),
             c = rotation.rotate({0, 0, scale.z});
        return {{a.x, a.y, a.z, 0, b.x, b.y, b.z, 0, c.x, c.y, c.z, 0, position.x, position.y,
                 position.z, 1}};
    }
};
struct Ray {
    Vec3 origin, direction;
};
struct AABB {
    Vec3 min, max;
    bool contains(Vec3 p) const {
        return min.x <= p.x && p.x <= max.x && min.y <= p.y && p.y <= max.y && min.z <= p.z &&
               p.z <= max.z;
    }
};
} // namespace nexus
