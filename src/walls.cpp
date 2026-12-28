#include "walls.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "games.h"

namespace walls {

namespace {

template <class T> T rd(const uint8_t* p, size_t off) {
    T v;
    memcpy(&v, p + off, sizeof v);
    return v;
}

// What the floor data says of a sector: how much lower its floor goes and how much higher its ceiling, at most, and where an
// opening in the wall leads. The entries come in this order: [the floor] [the ceiling] [an opening], then all the rest.
struct Extra { int down = 0, up = 0, door = -1; };
bool floor_kind(int k) { return k == 2 || k == 7 || k == 8 || (k >= 11 && k <= 14); }
bool ceiling_kind(int k) { return k == 3 || k == 9 || k == 10 || (k >= 15 && k <= 18); }
int lean(uint16_t kind, uint16_t word) {
    if ((kind & 0x1F) < 7) return std::abs(static_cast<int8_t>(word & 0xFF)) + std::abs(static_cast<int8_t>(word >> 8));
    // Tomb Raider III's two triangles: each moved (5 bits, signed), with four corners (4 bits each)
    const auto five = [](int v) { return std::abs((v & 0x1F) - ((v & 0x10) << 1)); };
    int corner = 0;
    for (int i = 0; i < 4; ++i) corner = std::max(corner, word >> (4 * i) & 15);
    return corner + std::max(five(kind >> 10), five(kind >> 5));
}
Extra extra(const uint16_t* fd, uint16_t index) {
    Extra e;
    if (!index) return e;
    const uint16_t* p = fd + index;
    bool more = true;
    const auto next = [&] { more = !(p[0] & 0x8000); p += 2; };
    if (floor_kind(p[0] & 0x1F)) e.down = lean(p[0], p[1]), next();
    if (more && ceiling_kind(p[0] & 0x1F)) e.up = lean(p[0], p[1]), next();
    if (more && (p[0] & 0x1F) == 1) e.door = p[1];
    return e;
}

struct Sector { bool there = false, edge = false; int low = 0, high = 0, pit = 255, sky = 255, door = -1;
    bool air() const { return low > high || pit != 255 || sky != 255; }
};      // low <= high: solid
struct Storey { int low, high; };

struct Portal {                         // from one room to another
    int to, dx, dz;                     // the way out of its room; 0, 0 = up or down
    int x0, x1, y0, y1, z0, z1;         // world
};

constexpr int kDoorKinds = 8;

class World {
public:
    explicit World(const Level& l) : l_(l) {}
    const uint8_t* room(int r) const { return l_.rooms + static_cast<size_t>(r) * tomb::ROOM_SIZE; }
    bool is_room(int r) const { return r >= 0 && r < l_.count; }

    Sector sector(int r, int x, int z) const {
        Sector s;
        const uint8_t* p = room(r);
        const int nx = rd<int16_t>(p, tomb::ROOM_NX), nz = rd<int16_t>(p, tomb::ROOM_NZ);
        const int xi = (x - rd<int32_t>(p, tomb::ROOM_X)) >> 10, zi = (z - rd<int32_t>(p, tomb::ROOM_Z)) >> 10;
        const uint8_t* all = rd<const uint8_t*>(p, tomb::ROOM_SECTORS);
        if (!all || nx > 256 || nz > 256 || xi < 0 || zi < 0 || xi >= nx || zi >= nz) return s;
        const uint8_t* at = all + static_cast<size_t>(zi + xi * nz) * tomb::SECTOR_STRIDE;
        const Extra e = extra(l_.floor_data, rd<uint16_t>(at, tomb::SECTOR_FD_INDEX));
        s.there = true;
        s.edge = !xi || !zi || xi == nx - 1 || zi == nz - 1;
        s.pit = rd<uint8_t>(at, tomb::SECTOR_PIT);
        s.sky = rd<uint8_t>(at, tomb::SECTOR_SKY);
        if (is_room(e.door) && e.door != 255) s.door = e.door;
        const int floor = rd<int8_t>(at, tomb::SECTOR_FLOOR);
        if (floor != tomb::SECTOR_WALL) s.low = floor + e.down, s.high = rd<int8_t>(at, tomb::SECTOR_CEILING) - e.up;
        return s;
    }

    // The same, of the room that sector leads into.
    Sector inside(int r, int x, int z) const {
        Sector s = sector(r, x, z);
        for (int i = 0; i < 4 && s.door >= 0; ++i) s = sector(s.door, x, z);
        return s;
    }

    const std::vector<Portal>& portals(int r) {
        const auto [it, fresh] = portals_.try_emplace(r);
        std::vector<Portal>& all = it->second;
        const uint8_t* p = rd<const uint8_t*>(room(r), tomb::ROOM_PORTALS);
        if (!fresh || !p) return all;
        const int n = rd<int16_t>(p, 0), rx = rd<int32_t>(room(r), tomb::ROOM_X), rz = rd<int32_t>(room(r), tomb::ROOM_Z);
        p += 2;
        for (int i = 0; i < n && n <= 512; ++i, p += tomb::PORTAL_SIZE) {
            Portal o = {rd<int16_t>(p, 0), 0, 0, INT32_MAX, INT32_MIN, INT32_MAX, INT32_MIN, INT32_MAX, INT32_MIN};
            const auto out = [&](int axis) { const int v = rd<int16_t>(p, tomb::PORTAL_FACES + axis * 2u); return v > 0 ? -1 : v < 0 ? 1 : 0; };
            o.dx = out(0), o.dz = o.dx ? 0 : out(2);
            for (uint32_t c = 0; c < 4; ++c) {
                const auto corner = [&](uint32_t axis) { return int(rd<int16_t>(p, tomb::PORTAL_CORNERS + c * 6 + axis * 2)); };
                o.x0 = std::min(o.x0, corner(0) + rx), o.x1 = std::max(o.x1, corner(0) + rx);
                o.y0 = std::min(o.y0, corner(1)), o.y1 = std::max(o.y1, corner(1));
                o.z0 = std::min(o.z0, corner(2) + rz), o.z1 = std::max(o.z1, corner(2) + rz);
            }
            if (is_room(o.to)) all.push_back(o);
        }
        return all;
    }

    // Is there a door of room r in the sector at (x, z)? (It is asked where one that is open would have led on.)
    bool door(int r, int x, int z) const {
        if (!l_.items) return false;
        int i = rd<int16_t>(room(r), tomb::ROOM_ITEM_LIST);
        for (int n = 0; i >= 0 && n < 1024; ++n) {
            const uint8_t* item = l_.items + static_cast<size_t>(i) * tomb::ITEM_STRIDE;
            const int kind = rd<int16_t>(item, tomb::ITEM_OBJECT) - l_.doors;
            if (kind >= 0 && kind < kDoorKinds && rd<int32_t>(item, tomb::ITEM_POS_X) >> 10 == x >> 10 && rd<int32_t>(item, tomb::ITEM_POS_Z) >> 10 == z >> 10) return true;
            i = rd<int16_t>(item, tomb::ITEM_NEXT_ITEM);
        }
        return false;
    }

private:
    const Level& l_;
    std::unordered_map<int, std::vector<Portal>> portals_;
};

}  // namespace

Grid look(const Level& level, int room, int x, int y, int z) {
    Grid g{};
    World w(level);
    if (!level.rooms || !level.floor_data || level.count < 1 || level.count > 4096 || !w.is_room(room)) return g;
    g.x = ((x >> 10) - GRID / 2) * 1024;
    g.z = ((z >> 10) - GRID / 2) * 1024;
    g.y = y >> 8;
    std::vector<Storey> storeys[GRID * GRID];
    bool way[GRID * GRID][2] = {};               // from one column into the next, x and z

    struct Step { int room, x, z; };               // the world position of a sector's corner
    std::vector<Step> todo;
    std::unordered_set<uint64_t> seen;
    const auto cell = [&](int wx, int wz) {        // -1: too far
        const int xi = (wx - g.x) >> 10, zi = (wz - g.z) >> 10;
        return xi < 0 || zi < 0 || xi >= GRID || zi >= GRID ? -1 : zi + xi * GRID;
    };
    const auto go = [&](int r, int wx, int wz) {
        const int c = cell(wx, wz);
        if (c < 0 || !w.is_room(r)) return;
        if (seen.insert(uint64_t(r) << 16 | unsigned(c)).second) todo.push_back({r, wx, wz});
    };
    const auto open = [&](int c, int floor, int ceiling) { storeys[c].push_back({floor, ceiling}); };
    const auto pass = [&](int ax, int az, int bx, int bz) {
        const int a = cell(ax, az), b = cell(bx, bz);
        if (a >= 0 && b >= 0) way[std::min(a, b)][ax == bx] = true;
    };
    // An opening of the room `from`, at its sector (sx, sz).
    const auto look_through = [&](int from, const Portal& p, int sx, int sz) {
        if (!p.dx && !p.dz) {
            if (p.x0 < sx + 960 && p.x1 > sx + 64 && p.z0 < sz + 960 && p.z1 > sz + 64) go(p.to, sx, sz);
            return;
        }
        // (its plane is the sector's edge, or 1 less)
        if (p.dx ? (p.x0 - p.dx * 512) >> 10 != sx >> 10 || p.z0 >= sz + 960 || p.z1 <= sz + 64
                 : (p.z0 - p.dz * 512) >> 10 != sz >> 10 || p.x0 >= sx + 960 || p.x1 <= sx + 64)
            return;
        const int bx = sx + p.dx * 1024, bz = sz + p.dz * 1024;
        const Sector edge = w.sector(from, bx, bz);
        if (edge.door < 0 && (w.door(from, sx, sz) || w.door(from, bx, bz) || w.door(p.to, sx, sz) || w.door(p.to, bx, bz))) return;    // shut
        go(p.to, bx, bz);
        if (w.inside(p.to, bx, bz).air()) pass(sx, sz, bx, bz);
        // Something can also be seen where there is only a wall to her: an alcove, or a room made just to be looked at from a window.
        // The light gets into that sector, and not out of it on the other sides.
        const Sector other = w.sector(p.to, bx, bz);
        const int c = cell(bx, bz);
        if (c < 0 || other.door >= 0 || other.air()) return;
        open(c, (p.y1 + 255) >> 8, p.y0 >> 8);
        pass(sx, sz, bx, bz);
        for (const int d : {-1024, 1024}) {        // (but along the same window)
            const int nx = p.dx ? bx : bx + d, nz = p.dx ? bz + d : bz;
            if (p.dx ? nz + 512 > p.z0 && nz + 512 < p.z1 : nx + 512 > p.x0 && nx + 512 < p.x1) pass(bx, bz, nx, nz);
        }
    };

    go(room, (x >> 10) * 1024, (z >> 10) * 1024);
    while (!todo.empty()) {
        const Step at = todo.back();
        todo.pop_back();
        Sector s = w.sector(at.room, at.x, at.z);
        if (!s.there) continue;
        if (s.door >= 0) {
            go(s.door, at.x, at.z);
            // (at the edge of a room it is only the way out. Further in it is a trick: she is taken elsewhere, but sees this room)
            if (s.edge) continue;
        }
        if (s.low <= s.high) {                     // a wall, or a block up to the ceiling
            if (s.pit != 255) go(s.pit, at.x, at.z);
            if (s.sky != 255) go(s.sky, at.x, at.z);
            continue;
        }
        // (where one room goes on in the one below or above, there is nothing between them)
        const auto on = [&](int to, bool down) {
            if (to == 255 || !w.is_room(to)) return;
            go(to, at.x, at.z);
            const Sector o = w.sector(to, at.x, at.z);
            if (o.low > o.high) (down ? s.low : s.high) = down ? std::max(s.low, o.high) : std::min(s.high, o.low);
        };
        on(s.pit, true), on(s.sky, false);
        open(cell(at.x, at.z), s.low, s.high);
        for (const auto& d : {std::pair(1024, 0), std::pair(-1024, 0), std::pair(0, 1024), std::pair(0, -1024)}) {
            go(at.room, at.x + d.first, at.z + d.second);
            if (w.inside(at.room, at.x + d.first, at.z + d.second).air()) pass(at.x, at.z, at.x + d.first, at.z + d.second);
        }
        for (const Portal& p : w.portals(at.room)) look_through(at.room, p, at.x, at.z);
    }
    const auto six = [&](int v) { return std::clamp(v - g.y + 32, 0, 63); };
    int bits[std::size(g.side)] = {};
    for (int i = 0; i < GRID * GRID; ++i) {
        std::vector<Storey>& all = storeys[i];
        g.cell[i] = -1.0f;
        for (int k = 0; k < 2; ++k) if (!way[i][k]) bits[(i * 2 + k) / 24] |= 1 << (i * 2 + k) % 24;
        if (all.empty()) continue;
        g.ok = true;
        // from the top down, those that touch in one; then the two closest in one, until there are no more than two
        std::sort(all.begin(), all.end(), [](const Storey& a, const Storey& b) { return a.high < b.high; });
        size_t n = 0;
        for (size_t k = 1; k < all.size(); ++k) {
            if (all[k].high <= all[n].low) all[n].low = std::max(all[n].low, all[k].low);
            else all[++n] = all[k];
        }
        all.resize(n + 1);
        while (all.size() > 2) {
            size_t near = 0;
            for (size_t k = 1; k + 1 < all.size(); ++k) if (all[k + 1].high - all[k].low < all[near + 1].high - all[near].low) near = k;
            all[near].low = all[near + 1].low;
            all.erase(all.begin() + std::ptrdiff_t(near) + 1);
        }
        const Storey &a = all.front(), &b = all.back();
        g.cell[i] = static_cast<float>(six(a.low) | six(a.high) << 6 | six(b.low) << 12 | six(b.high) << 18);
    }
    for (size_t i = 0; i < std::size(bits); ++i) g.side[i] = static_cast<float>(bits[i]);
    return g;
}

}  // namespace walls
