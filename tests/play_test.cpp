// The whole mod in a game made of nothing but the memory it reads, for each of the three games: the key, the ticks, the pictures
// between them, the end of the level. The graphics are played by the test.
#include "../src/flashlight.cpp"

#include <map>
#include <string>

#include "check.h"

static int g_shown = 0, g_prepared = 0;
static gl::Light g_last;
static bool g_last_walls = false;
gl::State gl::prepare() { return ++g_prepared, gl::State::ready; }
void gl::show(const Light& l, const walls::Grid& g) { ++g_shown, g_last = l, g_last_walls = g.ok; }

static std::map<std::string, double> g_values;
static std::map<std::string, TrmlRow> g_rows;
static std::string g_text;
static bool g_in_level = true;
static uint32_t g_which = 0, g_build = TRML_BUILD_STEAM;
static std::vector<uint8_t> g_memory;
static TrmlTickFn g_tick;
static int g_synced = 0, g_frac = 0;
template <class T> static void poke(size_t at, T v) { memcpy(&g_memory[at], &v, sizeof v); }

static int run(uint32_t which, uint32_t build) {
    g_which = which, g_build = build;
    g_memory.assign(0x600000, 0);
    const tomb::Game& g = tomb::game(which, build);
    static uint8_t table[0x1000], lara[0x1000], room[tomb::ROOM_SIZE], sectors[9 * tomb::SECTOR_STRIDE];
    static const uint16_t data[2] = {};
    int (*end)(int32_t*) = [](int32_t* f) { return ++g_synced, *f = g_frac, 2; };
    memcpy(table + tomb::IFACE_SYNC, &end, sizeof end);
    memset(lara, 0, sizeof lara);
    for (int i = 0; i < 9; ++i) {
        uint8_t* s = sectors + i * tomb::SECTOR_STRIDE;
        s[tomb::SECTOR_PIT] = s[tomb::SECTOR_SKY] = 255;
        s[tomb::SECTOR_FLOOR] = i == 4 ? 0 : uint8_t(tomb::SECTOR_WALL), s[tomb::SECTOR_CEILING] = i == 4 ? uint8_t(-4) : uint8_t(tomb::SECTOR_WALL);
    }
    const uint8_t* p = sectors;
    const int16_t three = 3;
    memcpy(room + tomb::ROOM_SECTORS, &p, 8), memcpy(room + tomb::ROOM_NX, &three, 2), memcpy(room + tomb::ROOM_NZ, &three, 2);
    poke(g.iface, static_cast<uint8_t*>(table)), poke(g.rooms, static_cast<uint8_t*>(room)), poke(g.floor_data, static_cast<const uint16_t*>(data));
    poke(g.room_count, int16_t(1)), poke(g.frame_frac, int32_t(256));
    const auto place = [&](int x, int z) { memcpy(lara + tomb::ITEM_POS_X, &x, 4), memcpy(lara + tomb::ITEM_POS_Z, &z, 4); };

    TrmlHost h = {};
    h.log = [](TrmlMod*, const char*) {};
    h.page = [](TrmlMod*, const char*, const char*, int32_t) { return 1; };
    h.row = [](TrmlMod*, const TrmlRow* r) { if (r->id) g_values[r->id] = r->value, g_rows[r->id] = *r; return 1; };
    h.get = [](TrmlMod*, const char* id) { return g_values[id]; };
    h.set = [](TrmlMod*, const char* id, double v) { g_values[id] = v; return 1; };
    h.set_text = [](TrmlMod*, const char*, const char* t) { g_text = t; return 1; };
    h.on_tick = [](TrmlMod*, TrmlTickFn f, void*) { g_tick = f; return 1; };
    h.in_level = []() { return int(g_in_level); };
    h.game = []() { return g_which; };
    h.build = []() { return g_build; };
    h.game_base = []() { return g_memory.data(); };
    CHECK(trml_mod_init(&h, nullptr) == 1);
    CHECK(g_rows["key"].value == 'F' && g_values["on"] == 0 && (g_rows["on"].flags & TRML_SESSION));
    g_values["volume"] = 0, g_values["follow"] = 0;       // (no noise from a test)
    const auto tick = [] { g_tick(nullptr, TRML_TICK_PRE), g_tick(nullptr, TRML_TICK_POST); };
    const auto picture = [&] { int (*f)(int32_t*); int32_t frac = 0; memcpy(&f, table + tomb::IFACE_SYNC, sizeof f); CHECK(f(&frac) == 2 && frac == g_frac); };
    const auto press = [] { g_rows["key"].on_press(g_rows["key"].user, "key"); };

    g_shown = g_prepared = g_synced = 0;
    tick();                                   // no Lara yet
    CHECK(!g_prepared);
    poke(g.lara_item, static_cast<uint8_t*>(lara));
    place(1500, 1500);
    tick(), picture();
    CHECK(g_prepared == 1 && g_text == "Ready" && g_shown == 0 && g_synced == 1);        // off: nothing is done
    press();
    tick();
    CHECK(g_values["on"] == 1 && g_shown == 1 && g_last.v[0][3] == 1.0f && g_last_walls && g_last.v[1][2] > 0.99f);
    place(1500, 1600);
    tick();
    const float end_z = g_last.v[0][2];
    g_frac = 64;
    picture();
    CHECK(g_synced == 2 && std::abs(end_z - g_last.v[0][2] - 75) < 0.1f);               // a quarter of the way
    g_values["walls"] = 0;
    picture();
    CHECK(!g_last_walls);
    g_values["walls"] = 1;
    // the exe puts its own function back: it is found again
    memcpy(table + tomb::IFACE_SYNC, &end, sizeof end);
    for (int i = 0; i < 40; ++i) tick();
    int before = g_shown;
    picture();
    CHECK(g_shown == before + 1);
    press(), tick();
    CHECK(g_values["on"] == 0 && g_last.v[0][3] == 0);
    before = g_shown;
    tick(), picture();
    CHECK(g_shown == before);
    // on, and the level ends
    press(), tick();
    CHECK(g_last.v[0][3] == 1.0f);
    g_in_level = false;
    poke(g.lara_item, static_cast<uint8_t*>(nullptr));
    picture();
    CHECK(g_last.v[0][3] == 0);
    press();
    CHECK(g_values["on"] == 1);               // (the key does nothing outside a level)
    return finish();
}

// play_test <the game: 1, 2, 3> [gog | gold]: with the addresses of Steam's game, of GOG's, or of the Gold Edition
int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) return 2;
    const uint32_t build = argc == 2 ? TRML_BUILD_STEAM : !strcmp(argv[2], "gog") ? TRML_BUILD_GOG : !strcmp(argv[2], "gold") ? TRML_BUILD_GOLD : 0;
    if (!build) return 2;
    return run(argv[1][0] == '3' ? TRML_GAME_TR3 : argv[1][0] == '2' ? TRML_GAME_TR2 : TRML_GAME_TR1, build);
}
