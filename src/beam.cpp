#include "beam.h"

#include <algorithm>
#include <cmath>

namespace beam {

namespace {
constexpr float kPi = 3.14159265f;
float dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec unit(const Vec& v) {
    const float l = std::sqrt(dot(v, v));
    return l > 1e-4f ? Vec{v.x / l, v.y / l, v.z / l} : Vec{0, 0, 1};
}
float smooth(float lo, float hi, float v) {
    const float t = std::clamp((v - lo) / (hi - lo), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
// The backpack's strap over her shoulder, on the front, in her torso's space.
constexpr float kOut = 36, kUp = 128, kFront = 40;
}  // namespace

Pose between(const Pose& a, const Pose& b, float t) {
    if (std::abs(a.x - b.x) + std::abs(a.y - b.y) + std::abs(a.z - b.z) > 1024) return b;
    const auto turn = [&](float from, float to) { return from + std::remainder(to - from, 2 * kPi) * t; };
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, turn(a.yaw, b.yaw), turn(a.pitch, b.pitch)};
}

Lamp aim(const Pose& p, const int32_t m[12], int side, bool follow, float look) {
    const Vec ahead = {std::sin(p.yaw) * std::cos(p.pitch), -std::sin(p.pitch), std::cos(p.yaw) * std::cos(p.pitch)};
    const auto axis = [&](int i) { return Vec{m[i] / 16384.0f, m[4 + i] / 16384.0f, m[8 + i] / 16384.0f}; };
    const Vec right = axis(0), down = axis(1), front = axis(2);
    const float size = dot(front, front);
    Lamp l = {p.x + ahead.x * kFront, p.y - 560, p.z + ahead.z * kFront, ahead};
    if (size > 0.8f && size < 1.2f) {
        const auto place = [&](int row) { return static_cast<double>(m[row * 4 + 3]) / 16384.0; };
        l.x = p.x + place(0) + right.x * side * kOut - down.x * kUp + front.x * kFront;
        l.y = p.y + place(1) + right.y * side * kOut - down.y * kUp + front.y * kFront;
        l.z = p.z + place(2) + right.z * side * kOut - down.z * kUp + front.z * kFront;
        // It moves with her chest, but always shines where she goes: swimming or crawling her chest faces the ground.
        const float with = 0.65f * smooth(0.45f, 0.85f, dot(front, ahead));
        l.dir = unit({ahead.x + (front.x - ahead.x) * with, ahead.y + (front.y - ahead.y) * with, ahead.z + (front.z - ahead.z) * with});
    }
    if (follow) {
        const float much = 0.6f * (1 - smooth(0.2f, 0.6f, std::abs(ahead.y)));      // (diving, she is already pointed there)
        l.dir.y += (std::clamp(look, -0.7f, 0.7f) - l.dir.y) * much;
        l.dir = unit(l.dir);
    }
    return l;
}

}  // namespace beam
