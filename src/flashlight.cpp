// Flashlight: a lamp on the strap of Lara's backpack, that lights the level for real. The light is worked out by the graphics card,
// in the game's own shaders (gl.cpp, shaders.cpp); here is when it is on, where it is (beam.cpp) and what stops it (walls.cpp).
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "../sdk/trml.hpp"
#include "beam.h"
#include "click.h"
#include "games.h"
#include "gl.h"
#include "walls.h"

TRML_MOD("flashlight", "Flashlight", "1.2.0", "TRR Mod", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3,
         TRML_BUILD_STEAM | TRML_BUILD_GOG | TRML_BUILD_GOLD)

namespace {

trml::Value g_on, g_shoulder, g_bright, g_reach, g_sides, g_colour, g_follow, g_walls, g_volume, g_state;

const tomb::Game* g_game;
uint8_t* g_base;

template <class T> T at(uint32_t rva) {
    T v;
    memcpy(&v, g_base + rva, sizeof v);
    return v;
}
template <class T> T rd(const uint8_t* p, uint32_t off) {
    T v;
    memcpy(&v, p + off, sizeof v);
    return v;
}

beam::Pose g_before, g_now;                 // hers, after the last two ticks; the pictures are between them
bool g_has_pose = false;
beam::Vec g_dir = {};                       // the lamp turns a little after her
bool g_has_dir = false;
walls::Grid g_grid;
bool g_lit = false;
gl::State g_gl = gl::State::waiting;

double seconds() {
    static const double each = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1.0 / static_cast<double>(f.QuadPart); }();
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    return static_cast<double>(n.QuadPart) * each;
}

beam::Pose pose_of(const uint8_t* lara) {
    constexpr float TURN = 6.2831853f / 65536;
    return {double(rd<int32_t>(lara, tomb::ITEM_POS_X)), double(rd<int32_t>(lara, tomb::ITEM_POS_Y)), double(rd<int32_t>(lara, tomb::ITEM_POS_Z)),
            rd<int16_t>(lara, tomb::ITEM_ROT_Y) * TURN, rd<int16_t>(lara, tomb::ITEM_ROT_X) * TURN};
}

// For the picture that is `frac` (0..256) of the way between the last two ticks.
void light(int frac) {
    const uint8_t* lara = at<const uint8_t*>(g_game->lara_item);
    if (!g_on || !lara || !g_has_pose || !trml::in_level()) {
        if (g_lit) gl::show({}, g_grid);
        g_lit = g_has_dir = false;
        return;
    }
    int32_t joint[12];
    memcpy(joint, lara + tomb::ITEM_JOINTS + tomb::JOINT_TORSO * tomb::JOINT_STRIDE, sizeof joint);
    float look = 0;
    if (g_follow) {
        const uint8_t *from = g_base + g_game->camera_pos, *to = g_base + g_game->camera_target;
        const double x = double(rd<int32_t>(to, 0)) - rd<int32_t>(from, 0), y = double(rd<int32_t>(to, 4)) - rd<int32_t>(from, 4),
                     z = double(rd<int32_t>(to, 8)) - rd<int32_t>(from, 8), length = std::sqrt(x * x + y * y + z * z);
        if (length > 1) look = static_cast<float>(y / length) - 0.17f;    // (behind her it looks 10 degrees down: that is straight on)
    }
    const float t = std::clamp(static_cast<float>(frac) / 256.0f, 0.0f, 1.0f);
    const beam::Lamp l = beam::aim(beam::between(g_before, g_now, t), joint, g_shoulder.index() ? 1 : -1, bool(g_follow), look);

    static double last = 0;
    const double now = seconds();
    const float k = g_has_dir && now - last < 0.5 ? 1 - std::exp(-static_cast<float>(now - last) / 0.06f) : 1.0f;
    last = now;
    g_dir = {g_dir.x + (l.dir.x - g_dir.x) * k, g_dir.y + (l.dir.y - g_dir.y) * k, g_dir.z + (l.dir.z - g_dir.z) * k};
    float n = std::sqrt(g_dir.x * g_dir.x + g_dir.y * g_dir.y + g_dir.z * g_dir.z);
    if (n < 0.1f) g_dir = l.dir, n = 1;     // (she has turned right round)
    g_dir = {g_dir.x / n, g_dir.y / n, g_dir.z / n};
    g_has_dir = true;

    // (the coloured ones are stronger: most stone gives little of them back)
    static const float COLOURS[][3] = {{1.0f, 0.84f, 0.62f}, {1.0f, 0.96f, 0.88f}, {0.84f, 0.93f, 1.0f}, {1.5f, 0.05f, 0.03f}, {0.07f, 1.2f, 0.1f}, {0.1f, 0.3f, 2.0f}, {0.9f, 0.08f, 1.8f}};
    const float* c = COLOURS[std::clamp(g_colour.index(), 0, int(std::size(COLOURS)) - 1)];
    const auto cosine = [](float degrees) { return std::cos(degrees * 0.01745329f); };
    const gl::Light v = {{{float(l.x), float(l.y), float(l.z), float(g_bright.get() / 100)},
                          {g_dir.x, g_dir.y, g_dir.z, float(g_reach.get() * 1024)},
                          {c[0], c[1], c[2], float(g_sides.get() / 100)},
                          {cosine(15), cosine(5), cosine(55), 0}}};
    static const walls::Grid none{};
    gl::show(v, g_walls ? g_grid : none);
    g_lit = true;
}

// The exe's function that ends a picture: after it the next one is known, and it may come without a tick before it.
int (*g_sync)(int32_t*) = nullptr;
int g_unheard = 0;                          // ticks since it was last here
int sync(int32_t* frac) {
    const int ticks = g_sync(frac);
    g_unheard = 0;
    if (g_lit || g_on) light(frac ? *frac : 256);
    return ticks;
}
void listen() {
    uint8_t* table = at<uint8_t*>(g_game->iface);
    if (!table || (g_sync && ++g_unheard < 30)) return;
    int (*there)(int32_t*);
    memcpy(&there, table + tomb::IFACE_SYNC, sizeof there);
    g_unheard = 0;
    if (!there || there == sync) return;
    g_sync = there;
    there = sync;
    memcpy(table + tomb::IFACE_SYNC, &there, sizeof there);
}

void on_tick(int phase) {
    if (phase != TRML_TICK_POST) return;
    static bool was_on = false;
    if (bool(g_on) != was_on) {
        was_on = !was_on;
        click::play(was_on, static_cast<float>(g_volume.get() / 100));
    }
    const uint8_t* lara = at<const uint8_t*>(g_game->lara_item);
    if (!lara || !trml::in_level()) {
        g_has_pose = false;
        return;
    }
    // At the first tick of a level, not when the light is switched on: it takes a moment, that would be felt.
    const gl::State s = gl::prepare();
    if (s != g_gl) {
        g_gl = s;
        g_state.text(s == gl::State::ready ? "Ready" : "Not possible with this graphics card: see loader.log");
    }
    const beam::Pose p = pose_of(lara);
    g_before = g_has_pose ? g_now : p;
    g_now = p;
    g_has_pose = true;
    listen();
    if (!g_on && !g_lit) return;

    static int age = 0, sx = 0, sz = 0;     // the walls: when she gets to another sector, and three times a second for the doors
    if (!g_lit || ++age >= 10 || sx != int(p.x) >> 10 || sz != int(p.z) >> 10) {
        age = 0, sx = int(p.x) >> 10, sz = int(p.z) >> 10;
        const walls::Level level = {at<const uint8_t*>(g_game->rooms), at<int16_t>(g_game->room_count), at<const uint16_t*>(g_game->floor_data),
                                    at<const uint8_t*>(g_game->items), g_game->doors};
        g_grid = walls::look(level, rd<int16_t>(lara, tomb::ITEM_ROOM), int(p.x), int(p.y), int(p.z));
    }
    light(at<int32_t>(g_game->frame_frac));
}

}  // namespace

bool mod_init(trml::Mod& mod) {
    g_game = &tomb::game(trml::game(), trml::build());
    g_base = trml::game_base();
    mod.page("Flashlight", "A lamp on the strap of Lara's backpack");
    g_on = mod.toggle("on", "Light", false, {.desc = "Switches the lamp on and off, like its key.", .session = true});
    mod.key("key", "Key", 'F', {.desc = "Switches the lamp on and off while you play.", .pressed = [] { if (trml::in_level()) g_on.set(!g_on); }});
    mod.heading("The lamp");
    g_shoulder = mod.choice("shoulder", "Shoulder", {"Left", "Right"}, 0, {.desc = "The strap it is fixed to."});
    g_bright = mod.slider("bright", "Brightness", {25, 200, 5, 0, "%"}, 100);
    g_reach = mod.slider("reach", "Reach (blocks)", {4, 20, 1, 0, ""}, 12, {.desc = "How far the beam reaches. A block is as long as the big cubes Lara climbs."});
    g_sides = mod.slider("sides", "Light to the sides", {0, 100, 5, 0, "%"}, 30, {.desc = "The faint glow around the beam."});
    g_colour = mod.choice("colour", "Colour", {"Warm", "Neutral", "Cold", "Red", "Green", "Blue", "Purple"}, 1);
    g_follow = mod.toggle("follow", "Follows the view up and down", true, {.desc = "The lamp tilts with the camera. Off: it only moves with Lara."});
    g_walls = mod.toggle("walls", "Walls stop the light", true, {.desc = "Off: the light goes through walls. Try it if there are dark patches where there should be none."});
    mod.heading("Sound");
    g_volume = mod.slider("volume", "Click of the switch", {0, 100, 5, 0, "%"}, 50);
    g_state = mod.info("state", "State", "Waiting for a level");
    mod.on_tick(on_tick);
    return true;
}
