// What can really be seen in a level, from the shapes of its rooms and the openings between them, against what the mod's light
// reaches: it must not stop where there is nothing in its way, and should stop where there is.
#pragma once
#include <algorithm>
#include <cmath>
#include <random>

#include "../src/walls.h"
#include "levels.h"

namespace sight {

struct V { double x, y, z; };
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline double length(V a) { return std::sqrt(dot(a, a)); }
constexpr double NEVER = 1e18;

template <class T> T read(const uint8_t* p, size_t off) {
    T v;
    memcpy(&v, p + off, sizeof v);
    return v;
}
inline const uint8_t* room(const LevelFile& l, int r) { return l.rooms.data() + size_t(r) * tomb::ROOM_SIZE; }
inline V corner(const uint8_t* r, const int16_t* c) { return {double(c[0]) + read<int32_t>(r, tomb::ROOM_X), double(c[1]), double(c[2]) + read<int32_t>(r, tomb::ROOM_Z)}; }

inline double triangle(V from, V way, V a, V b, V c) {      // how dist along the ray
    const V e = b - a, f = c - a, p = cross(way, f);
    const double det = dot(e, p);
    if (std::abs(det) < 1e-9) return NEVER;
    const V s = from - a, q = cross(s, e);
    const double u = dot(s, p) / det, v = dot(way, q) / det;
    return u < -1e-6 || v < -1e-6 || u + v > 1 + 2e-6 ? NEVER : dot(f, q) / det;
}

// Where a ray (way: of length 1) first meets the shape of a room, and in which.
struct Hit { double dist = NEVER; int room = -1, openings = 0; };
inline Hit trace(const LevelFile& l, int in, V from, V way) {
    double after = 0.001;
    Hit h;
    for (; h.openings < 64; ++h.openings) {
        const uint8_t* r = room(l, in);
        double solid = NEVER, open = NEVER;
        int next = -1;
        for (const Face& f : l.faces[in]) for (int k = 2; k < f.corners; ++k) {
            const double t = triangle(from, way, corner(r, f.at[0]), corner(r, f.at[k - 1]), corner(r, f.at[k]));
            if (t > after) solid = std::min(solid, t);
        }
        for (int i = 0; i < read<int16_t>(l.portals[in].data(), 0); ++i) {
            const auto p = read<Portal>(l.portals[in].data(), 2 + size_t(i) * sizeof(Portal));
            if (dot(way, {double(p.normal[0]), double(p.normal[1]), double(p.normal[2])}) >= 0) continue;
            for (int k = 2; k < 4; ++k) {
                const double t = triangle(from, way, corner(r, p.at[0]), corner(r, p.at[k - 1]), corner(r, p.at[k]));
                if (t > after - 2 && t < open) open = t, next = p.to;
            }
        }
        if (next < 0 || open > solid + 2) {       // (water is a face in an opening: it goes through)
            h.dist = solid, h.room = in;
            break;
        }
        in = next;
        after = std::max(after, open + 1.5);
    }
    return h;
}

// torch_open of src/shaders.cpp
inline float light(const walls::Grid& g, V a, V b) {
    const auto in = [&](int storey, double y0, double y1) {
        const int low = storey & 63, high = storey >> 6 & 63;
        const double l = low == 63 ? 1e6 : (low - 32 + g.y) * 256.0 + 96, h = high == 0 ? -1e6 : (high - 32 + g.y) * 256.0 - 96;
        return std::clamp(std::max(std::max(y0, y1) - l, h - std::min(y0, y1)) / 128, 0.0, 1.0);
    };
    const double px = (a.x - g.x) / 1024, pz = (a.z - g.z) / 1024, dx = (b.x - a.x) / 1024, dz = (b.z - a.z) / 1024, len = length(b - a);
    const double ex = 1 / std::max(std::abs(dx), 1e-5), ez = 1 / std::max(std::abs(dz), 1e-5);
    const int wx = dx < 0 ? -1 : 1, wz = dz < 0 ? -1 : 1;
    int cx = int(std::floor(px)), cz = int(std::floor(pz));
    double nx = (wx * (cx - px) + std::max(wx, 0)) * ex, nz = (wz * (cz - pz) + std::max(wz, 0)) * ez, t = 0, solid = 0;
    bool behind = false;
    for (int i = 0; i < 28; ++i) {
        const double t1 = std::min({nx, nz, 1.0});
        const bool known = cx >= 0 && cz >= 0 && cx < walls::GRID && cz < walls::GRID, x = nx < nz;
        const int k = cz + cx * walls::GRID;
        if (known) {
            const int v = int(g.cell[k]);
            const double y0 = a.y + (b.y - a.y) * t, y1 = a.y + (b.y - a.y) * t1;
            solid += (v < 0 || behind ? 1.0 : std::min(in(v, y0, y1), in(v >> 12, y0, y1))) * (t1 - t) * len;
        }
        if (t1 >= 1 || solid > 1000) break;
        t = t1;
        const int side = (x ? (wx < 0 ? k - walls::GRID : k) : (wz < 0 ? k - 1 : k)) * 2 + !x;
        if (known && side >= 0 && (int(g.side[side / 24]) >> side % 24 & 1)) behind = true;
        if (x) cx += wx, nx += ex;
        else cz += wz, nz += ez;
    }
    const double s = std::clamp((solid - 450) / 550, 0.0, 1.0);
    return float(1 - s * s * (3 - 2 * s));
}

struct Seen {
    int here = 0, here_dark = 0;             // places in her room she can see, and those the light does not get to
    int beyond = 0, beyond_dark = 0;         // the same, in other rooms
    int hidden = 0, hidden_lit = 0;          // places she cannot see, and those that are lit
};
inline Seen compare(const LevelFile& l, int places) {
    Seen s;
    std::mt19937 random(5);
    const auto any = [&](double lo, double hi) { return lo + (hi - lo) * double(random() % 100000) / 100000; };
    struct Spot { int room; double x, z, floor, height; };
    const auto spot = [&](Spot* o) {         // a sector she could be in
        o->room = int(random() % unsigned(l.room_count));
        const uint8_t* r = room(l, o->room);
        const int nx = read<int16_t>(r, tomb::ROOM_NX), nz = read<int16_t>(r, tomb::ROOM_NZ);
        if (nx < 3 || nz < 3) return false;
        const int xi = 1 + int(random() % unsigned(nx - 2)), zi = 1 + int(random() % unsigned(nz - 2));
        const uint8_t* at = read<const uint8_t*>(r, tomb::ROOM_SECTORS) + size_t(zi + xi * nz) * tomb::SECTOR_STRIDE;
        const int floor = read<int8_t>(at, tomb::SECTOR_FLOOR), ceiling = read<int8_t>(at, tomb::SECTOR_CEILING);
        const uint16_t* fd = l.floor_data.data() + read<uint16_t>(at, tomb::SECTOR_FD_INDEX);
        for (int i = 0; fd != l.floor_data.data() && i < 3; ++i, fd += 2) {      // (not one that belongs to another room)
            if ((fd[0] & 0x1F) == 1) return false;
            if ((fd[0] & 0x8000) || (fd[0] & 0x1F) == 4) break;
        }
        o->x = read<int32_t>(r, tomb::ROOM_X) + (xi + any(0.1, 0.9)) * 1024, o->z = read<int32_t>(r, tomb::ROOM_Z) + (zi + any(0.1, 0.9)) * 1024;
        o->floor = floor * 256.0, o->height = (floor - ceiling) * 256.0;
        return floor != tomb::SECTOR_WALL && o->height > 0 && read<uint8_t>(at, tomb::SECTOR_PIT) == 255;
    };
    for (int tries = 0; tries < places * 100 && places > 0; ++tries) {
        Spot at, to;
        if (!spot(&at) || at.height < 768) continue;
        const V lamp = {at.x, at.floor - 580, at.z};
        if (trace(l, at.room, lamp, {0, 1, 0}).dist > 5000 || trace(l, at.room, lamp, {0, -1, 0}).dist > 30000) continue;    // (not inside its shape)
        const walls::Grid g = walls::look({l.rooms.data(), l.room_count, l.floor_data.data()}, at.room, int(std::floor(at.x)), int(at.floor), int(std::floor(at.z)));
        --places;
        for (int k = 0; k < 40; ++k) {
            const double yaw = any(0, 6.2832), pitch = any(-0.4, 0.4);
            const V way = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
            const Hit h = trace(l, at.room, lamp, way);
            if (h.dist > 11000 || h.dist < 200) continue;
            const bool dark = light(g, lamp, {lamp.x + way.x * h.dist, lamp.y + way.y * h.dist, lamp.z + way.z * h.dist}) < 0.5f;
            ++(h.openings ? s.beyond : s.here), (h.openings ? s.beyond_dark : s.here_dark) += dark;
        }
        for (int k = 0; k < 200; ++k) {
            if (!spot(&to)) continue;
            const V place = {to.x, to.floor - any(0, to.height), to.z}, v = place - lamp;
            const double dist = length(v);
            if (dist > 9000 || dist < 1200 || trace(l, at.room, lamp, {v.x / dist, v.y / dist, v.z / dist}).dist > dist - 700) continue;
            ++s.hidden, s.hidden_lit += light(g, lamp, place) > 0.5f;
        }
    }
    return s;
}

}  // namespace sight
