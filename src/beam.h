// Where the lamp is and where it points: worked out for every picture, from how Lara was drawn.
#pragma once
#include <cstdint>

namespace beam {

struct Vec { float x, y, z; };          // world: y grows downward
struct Pose { double x, y, z; float yaw, pitch; };   // hers; radians, pitch + = up

Pose between(const Pose& a, const Pose& b, float t);  // t 0..1; b if they are too far apart for one tick

struct Lamp { double x, y, z; Vec dir; };
// joint: her torso's (games.h, ITEM_JOINTS), all 0 = not drawn yet. side: -1 the left shoulder, 1 the right one.
// look: the camera's direction as a slope down (-1..1), only used with follow.
Lamp aim(const Pose& p, const int32_t joint[12], int side, bool follow, float look);

}  // namespace beam
