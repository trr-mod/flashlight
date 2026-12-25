// Where the light is, what stops it, and its click: what needs no game. walls_test [<the game's folder> <1, 2, 3>]: also the walls of the
// levels of that game.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>

#include "../src/beam.h"
#include "../src/click.h"
#include "../src/walls.h"
#include "check.h"
#include "levels.h"
#include "sight.h"

namespace {

struct Made {                      // a room of n x n sectors, walls all round, floor 0 and ceiling -4 clicks
    std::vector<uint8_t> sectors;
    int n;
    explicit Made(int size) : sectors(size_t(size) * size * tomb::SECTOR_STRIDE), n(size) {
        for (int x = 0; x < n; ++x) for (int z = 0; z < n; ++z) {
            const bool wall = !x || !z || x == n - 1 || z == n - 1;
            set(x, z, tomb::SECTOR_PIT, 255), set(x, z, tomb::SECTOR_SKY, 255);
            set(x, z, tomb::SECTOR_FLOOR, uint8_t(wall ? tomb::SECTOR_WALL : 0)), set(x, z, tomb::SECTOR_CEILING, uint8_t(wall ? tomb::SECTOR_WALL : -4));
        }
    }
    void set(int x, int z, uint32_t what, uint8_t v) { sectors[size_t(z + x * n) * tomb::SECTOR_STRIDE + what] = v; }
    void data(int x, int z, uint16_t v) { memcpy(&sectors[size_t(z + x * n) * tomb::SECTOR_STRIDE], &v, 2); }
    void room(uint8_t* r, int wx, int wz) {
        put(r, tomb::ROOM_SECTORS, sectors.data());
        put(r, tomb::ROOM_X, wx), put(r, tomb::ROOM_Z, wz), put(r, tomb::ROOM_NX, int16_t(n)), put(r, tomb::ROOM_NZ, int16_t(n));
    }
};
float cell(const walls::Grid& g, int x, int z) { return g.cell[((z - g.z) >> 10) + ((x - g.x) >> 10) * walls::GRID]; }
// two storeys, clicks; the heights in these tests are counted from 0
float open(int floor, int ceiling, int floor2, int ceiling2) { return float((floor + 32) | (ceiling + 32) << 6 | (floor2 + 32) << 12 | (ceiling2 + 32) << 18); }
float open(int floor, int ceiling) { return open(floor, ceiling, floor, ceiling); }
bool lit(const walls::Grid& g, double x, double y, double z, double x2, double y2, double z2) { return sight::light(g, {x, y, z}, {x2, y2, z2}) > 0.5f; }

struct Rooms {                     // up to three of them, and what is between them
    std::vector<uint8_t> all = std::vector<uint8_t>(3 * tomb::ROOM_SIZE), portals[3], items = std::vector<uint8_t>(tomb::ITEM_STRIDE);
    std::vector<uint16_t> data = {0};
    Rooms() { for (int r = 0; r < 3; ++r) put(at(r), tomb::ROOM_ITEM_LIST, int16_t(-1)); }
    uint8_t* at(int r) { return all.data() + r * tomb::ROOM_SIZE; }
    uint16_t leads(int room) { data.insert(data.end(), {0x8001, uint16_t(room)}); return uint16_t(data.size() - 2); }
    void portal(int r, const Portal& p) {
        portals[r].resize(2 + sizeof p);
        const int16_t one = 1;
        memcpy(portals[r].data(), &one, 2), memcpy(portals[r].data() + 2, &p, sizeof p);
        put(at(r), tomb::ROOM_PORTALS, portals[r].data());
    }
    walls::Grid look(int room, int x, int z, bool doors = false) {
        return walls::look({all.data(), 3, data.data(), doors ? items.data() : nullptr, 57}, room, x, 0, z);
    }
};

void rooms() {
    // two rooms of 3 x 3 open sectors beside each other, an opening in the wall between them
    Rooms w;
    Made a(5), b(5), c(5);
    a.room(w.at(0), 0, 0), b.room(w.at(1), 3 * 1024, 0), c.room(w.at(2), 0, 0);
    constexpr int M = 2 * 1024 + 512;          // the middle of both, z
    walls::Grid g = w.look(0, M, M);
    CHECK(g.ok && g.y == 0 && cell(g, 1024, 1024) == open(0, -4) && cell(g, 0, 1024) == -1 && cell(g, 4 * 1024, 2 * 1024) == -1);
    a.data(4, 2, w.leads(1)), b.data(0, 2, w.leads(0));
    b.set(2, 1, tomb::SECTOR_FLOOR, 2);
    b.data(2, 3, uint16_t(w.data.size())), w.data.insert(w.data.end(), {0x8002, 0x0102});               // (its floor leans: 1 and 2 clicks)
    const auto both = [&] {
        g = w.look(0, M, M);
        CHECK(cell(g, 4 * 1024, 2 * 1024) == open(0, -4) && cell(g, 6 * 1024, 2 * 1024) == open(0, -4) && cell(g, 4 * 1024, 0) == -1);
        CHECK(cell(g, 5 * 1024, 1024) == open(2, -4) && cell(g, 5 * 1024, 3 * 1024) == open(3, -4));
        CHECK(lit(g, M, -500, M, 6 * 1024 + 900, -500, M));
        // the wall between them has no thickness beside the opening: a.x 3 is next to b.x 1
        CHECK(!lit(g, 3 * 1024 + 512, -500, 1500, 5 * 1024 + 900, -500, 1500) && lit(g, 3 * 1024 + 512, -500, 1500, 3 * 1024 + 512, -500, 3500));
    };
    both();
    // the same, but the sectors that lead on have the heights of the room there: most levels are like this
    a.set(4, 2, tomb::SECTOR_FLOOR, 0), a.set(4, 2, tomb::SECTOR_CEILING, uint8_t(-4));
    b.set(0, 2, tomb::SECTOR_FLOOR, 0), b.set(0, 2, tomb::SECTOR_CEILING, uint8_t(-4));
    both();
    // what makes no sense
    CHECK(!walls::look({}, 0, 0, 0, 0).ok && !w.look(3, 0, 0).ok && !w.look(0, 99999, 0).ok);
    CHECK(!w.look(0, 0, 0).ok);     // (in a wall)

    // a window: a wall to her, an opening to the eye
    for (auto [m, x] : {std::pair(&a, 4), std::pair(&b, 0)}) m->data(x, 2, 0), m->set(x, 2, tomb::SECTOR_FLOOR, uint8_t(tomb::SECTOR_WALL));
    CHECK(cell(w.look(0, M, M), 5 * 1024, 2 * 1024) == -1);
    const Portal window = {1, {-1, 0, 0}, {{4096, -1024, 2048}, {4096, 0, 2048}, {4096, 0, 3072}, {4096, -1024, 3072}}};
    w.portal(0, window);
    g = w.look(0, M, M);
    CHECK(cell(g, 5 * 1024, 2 * 1024) == open(0, -4) && lit(g, M, -500, M, 6 * 1024 + 900, -500, M) && !lit(g, 3 * 1024 + 512, -500, 1500, 5 * 1024 + 900, -500, 1500));
    // but not when it is a door, and that is shut
    put(w.items.data(), tomb::ITEM_OBJECT, int16_t(58)), put(w.items.data(), tomb::ITEM_NEXT_ITEM, int16_t(-1));
    put(w.items.data(), tomb::ITEM_POS_X, 3 * 1024 + 512), put(w.items.data(), tomb::ITEM_POS_Z, M);
    put(w.at(0), tomb::ROOM_ITEM_LIST, int16_t(0));
    CHECK(cell(w.look(0, M, M, true), 5 * 1024, 2 * 1024) == -1);
    put(w.items.data(), tomb::ITEM_OBJECT, int16_t(12));
    CHECK(cell(w.look(0, M, M, true), 5 * 1024, 2 * 1024) == open(0, -4));
    // an alcove: only a wall behind the opening. The light gets into that sector, not through it
    b.set(1, 2, tomb::SECTOR_FLOOR, uint8_t(tomb::SECTOR_WALL));
    g = w.look(0, M, M);
    CHECK(cell(g, 4 * 1024, 2 * 1024) == open(0, -4) && lit(g, M, -500, M, 4 * 1024 + 900, -500, M) && !lit(g, M, -500, M, 6 * 1024 + 900, -500, M));

    // a room under the first one, with a hole in the floor between them: two storeys, but one at the hole
    w.portal(0, {0, {0, 0, 0}, {}});
    for (int x = 1; x < 4; ++x) for (int z = 1; z < 4; ++z) c.set(x, z, tomb::SECTOR_FLOOR, 8), c.set(x, z, tomb::SECTOR_CEILING, 4);
    a.set(1, 1, tomb::SECTOR_PIT, 2), a.set(1, 1, tomb::SECTOR_FLOOR, 4), c.set(1, 1, tomb::SECTOR_SKY, 0);
    g = w.look(0, M, M);
    CHECK(cell(g, 1024, 1024) == open(8, -4) && cell(g, 2 * 1024, 2 * 1024) == open(0, -4, 8, 4));
    CHECK(!lit(g, M, -500, M, M + 1200, 2000, M) && lit(g, 1500, -500, 1500, 1500, 2000, 1500));
}

void aims() {
    constexpr int32_t I = 16384;
    const int32_t up[12] = {I, 0, 0, 0, 0, I, 0, -500 * I, 0, 0, I, 0};
    const beam::Pose p = {1000, 2000, 3000, 0, 0};
    const auto near_to = [](double a, double b) { return std::abs(a - b) < 0.01; };
    beam::Lamp l = beam::aim(p, up, -1, false, 0);
    CHECK(near_to(l.x, 964) && near_to(l.y, 1372) && near_to(l.z, 3040) && near_to(l.dir.z, 1));
    CHECK(near_to(beam::aim(p, up, 1, false, 0).x, 1036));
    l = beam::aim(p, up, -1, true, 0.5f);
    CHECK(l.dir.y > 0.2f && l.dir.y < 0.5f && l.dir.z > 0.8f);
    // facing +x
    const int32_t east[12] = {0, 0, I, 0, 0, I, 0, -500 * I, -I, 0, 0, 0};
    l = beam::aim({1000, 2000, 3000, 1.5707963f, 0}, east, -1, false, 0);
    CHECK(near_to(l.x, 1040) && near_to(l.z, 3036) && near_to(l.dir.x, 1));
    // swimming flat: her chest to the ground, the light ahead
    const int32_t flat[12] = {I, 0, 0, 0, 0, 0, I, 0, 0, -I, 0, 0};
    l = beam::aim(p, flat, -1, false, 0);
    CHECK(near_to(l.dir.z, 1) && l.z > 3100);
    // not drawn yet
    const int32_t none[12] = {};
    l = beam::aim(p, none, -1, false, 0);
    CHECK(near_to(l.dir.z, 1) && l.y < 1500);
    // between two ticks; round the back; jumps are not smoothed
    CHECK(near_to(beam::between(p, {1100, 2000, 3000, 0, 0}, 0.25f).x, 1025) && near_to(beam::between(p, {9000, 2000, 3000, 0, 0}, 0.25f).x, 9000));
    CHECK(near_to(std::abs(beam::between({0, 0, 0, 3.0f, 0}, {0, 0, 0, -3.0f, 0}, 0.5f).yaw), 3.14159));
}

void clicks() {
    for (const bool on : {false, true}) {
        const auto w = click::wave(on, 1.0f);
        CHECK(w.size() > 4000 && memcmp(w.data(), "RIFF", 4) == 0 && memcmp(w.data() + 36, "data", 4) == 0);
        uint32_t size;
        memcpy(&size, w.data() + 4, 4);
        CHECK(size + 8 == w.size());
        int top = 0, last = 0;
        for (size_t i = 44; i + 1 < w.size(); i += 2) {
            int16_t v;
            memcpy(&v, &w[i], 2);
            top = std::max(top, abs(v));
            if (i + 400 > w.size()) last = std::max(last, abs(v));
        }
        CHECK(top > 29000 && top <= 30000 && last < 60);      // (it ends in silence: else it would crack)
    }
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    rooms();
    aims();
    clicks();
    int levels = 0;
    sight::Seen sum;
    if (argc > 2) {
        const int n = argv[2][0] - '0';
        std::error_code e;
        for (const auto& f : std::filesystem::directory_iterator(std::wstring(argv[1]) + L"\\" + std::to_wstring(n) + L"\\DATA", e)) {
            const std::string type = f.path().extension().string();
            if (type != ".PHD" && type != ".TR2") continue;
            LevelFile l;
            if (!l.load(f.path().string().c_str())) { printf("%s: not read\n", f.path().string().c_str()); continue; }     // (scenes without Lara)
            const std::string name = f.path().filename().string();
            const walls::Grid g = walls::look({l.rooms.data(), l.room_count, l.floor_data.data()}, l.room, l.x, l.y, l.z);
            const int here = g.ok ? int(cell(g, l.x, l.z)) : -1, feet = (l.y - 256 - g.y * 256) / 256 + 32;
            const bool fine = here >= 0 && (((here & 63) >= feet && (here >> 6 & 63) < feet) || ((here >> 12 & 63) >= feet && (here >> 18) < feet));
            if (!fine) printf("%s: Lara is not in the open\n", name.c_str());
            CHECK(fine);
            if (name.starts_with("CUT")) continue;
            const sight::Seen s = sight::compare(l, 150);
            const auto percent = [](int some, int of) { return 100.0 * some / std::max(of, 1); };
            printf("%-14s dark by mistake: %.2f%% here, %.2f%% of %d in other rooms; lit by mistake: %.1f%% of %d\n", name.c_str(),
                   percent(s.here_dark, s.here), percent(s.beyond_dark, s.beyond), s.beyond, percent(s.hidden_lit, s.hidden), s.hidden);
            CHECK(percent(s.here_dark, s.here) < 1 && percent(s.beyond_dark, s.beyond) < 5 && percent(s.hidden_lit, s.hidden) < 45);
            sum.beyond += s.beyond, sum.beyond_dark += s.beyond_dark, sum.hidden += s.hidden, sum.hidden_lit += s.hidden_lit;
            ++levels;
        }
    }
    if (levels) {
        printf("(%d levels: in other rooms %.2f%% is dark by mistake; %.1f%% of what is hidden is lit)\n", levels, 100.0 * sum.beyond_dark / sum.beyond, 100.0 * sum.hidden_lit / sum.hidden);
        CHECK(sum.beyond_dark * 100 < sum.beyond * 1 && sum.hidden_lit * 100 < sum.hidden * 20);
    }
    return finish();
}
