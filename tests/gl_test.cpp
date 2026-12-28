// The light in the game's own shaders, on this computer's graphics card, in an empty folder:
//   gl_test <tomb123.exe, only read> [<a level file> [<room> <x> <y> <z> [<which way, radians>]]]
// The programs are made like the game's, the mod is let loose on them, and all that the game relies on has to be as
// before. With a level it also draws where Lara starts, or that place: dark.bmp, light.bmp..., to be looked at.
#include "../src/gl.cpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iterator>
#include <random>
#include <tuple>

#include "../src/beam.h"
#include "check.h"
#include "levels.h"
#include "sight.h"

using namespace gl;

namespace {

HDC g_dc;
std::string g_log;

void*(__stdcall* g_get)(const char*);
template <class F> F fn(const char* name) {
    void* p = g_get(name);
    if (!p) p = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), name));
    if (!p) printf("no %s\n", name);
    return reinterpret_cast<F>(p);
}

bool window() {
    HMODULE dll = LoadLibraryW(L"opengl32.dll");
    g_get = reinterpret_cast<void*(__stdcall*)(const char*)>(reinterpret_cast<void*>(GetProcAddress(dll, "wglGetProcAddress")));
    const auto create = reinterpret_cast<HGLRC(__stdcall*)(HDC)>(reinterpret_cast<void*>(GetProcAddress(dll, "wglCreateContext")));
    const auto current = reinterpret_cast<BOOL(__stdcall*)(HDC, HGLRC)>(reinterpret_cast<void*>(GetProcAddress(dll, "wglMakeCurrent")));
    HWND h = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, nullptr, nullptr);
    g_dc = GetDC(h);
    PIXELFORMATDESCRIPTOR p = {};
    p.nSize = sizeof p, p.nVersion = 1, p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, p.cColorBits = 32, p.cDepthBits = 24;
    SetPixelFormat(g_dc, ChoosePixelFormat(g_dc, &p), &p);
    HGLRC first = create(g_dc);
    if (!first || !current(g_dc, first)) return false;
    // like the game's: only the modern functions
    const auto attribs = fn<HGLRC(__stdcall*)(HDC, HGLRC, const int*)>("wglCreateContextAttribsARB");
    const int want[] = {0x2091, 3, 0x2092, 2, 0x9126, 1, 0};
    HGLRC core = attribs ? attribs(g_dc, nullptr, want) : nullptr;
    return core && current(g_dc, core);
}

const char* const ATTRIBUTES[] = {"aCoord", "aExtra", "aNormal", "aTexCoord", "aLight", "aColor"};
struct Made { GLuint id; size_t vs, fs; bool lit; std::vector<Uniform> before; std::vector<Attribute> attributes; };

GLuint program(const std::string& v, const std::string& f) {
    const GLuint a = compile(VERTEX_SHADER, v), b = compile(FRAGMENT_SHADER, f), p = api.CreateProgram();
    if (!a || !b) return 0;
    api.AttachShader(p, a), api.AttachShader(p, b);
    for (GLuint i = 0; i < 6; ++i) api.BindAttribLocation(p, i, ATTRIBUTES[i]);
    api.LinkProgram(p);
    api.DeleteShader(a), api.DeleteShader(b);
    int ok = 0;
    api.GetProgramiv(p, LINK_STATUS, &ok);
    if (ok) return p;
    api.DeleteProgram(p);
    return 0;
}

// ---- a picture of a level's start ----
constexpr int W = 1280, H = 720;
struct Vertex { float at[3], extra, normal[4], uv[4], light[4], color[4]; };
struct Scene {
    std::vector<Vertex> hd, classic;
    float eye[3], ahead[3];
};
// The rooms as the level has them, with stone all over; from outside a wall is not there, as in the game.
Scene build(const LevelFile& l) {
    Scene s;
    for (int r = 0; r < l.room_count; ++r) for (const Face& f : l.faces[r]) {
        sight::V c[4];
        for (int k = 0; k < f.corners; ++k) c[k] = sight::corner(sight::room(l, r), f.at[k]);
        sight::V n = sight::cross(c[2] - c[0], c[1] - c[0]);      // (into the room)
        const double size = sight::length(n);
        if (size < 1) continue;
        n = {n.x / size, n.y / size, n.z / size};
        for (int k = 2; k < f.corners; ++k) for (const int i : {0, k - 1, k}) {
            Vertex v = {};
            const float at[3] = {float(c[i].x), float(c[i].y), float(c[i].z)}, way[3] = {float(n.x), float(n.y), float(n.z)};
            memcpy(v.at, at, sizeof at);
            const float u = (std::abs(way[0]) > 0.7f ? at[2] : at[0]) / 1024, t = (std::abs(way[1]) > 0.7f ? at[2] : at[1]) / 1024;
            for (int a = 0; a < 3; ++a) v.normal[a] = 127 + 127 * way[a], v.light[a] = 0.16f;
            v.light[3] = u, v.color[3] = t;
            s.hd.push_back(v);
            v.uv[0] = u, v.uv[1] = t, v.uv[2] = v.uv[3] = 32767;
            for (int a = 0; a < 3; ++a) v.light[a] = 0.09f;
            s.classic.push_back(v);
        }
    }
    return s;
}

using Image = std::vector<uint8_t>;           // BGR, bottom row first
void save(const char* name, const Image& i) {
    BITMAPFILEHEADER f = {0x4D42, DWORD(54 + i.size()), 0, 0, 54};
    BITMAPINFOHEADER b = {40, W, H, 1, 24, 0, DWORD(i.size()), 0, 0, 0, 0};
    std::ofstream o(name, std::ios::binary);
    o.write(reinterpret_cast<char*>(&f), sizeof f), o.write(reinterpret_cast<char*>(&b), sizeof b), o.write(reinterpret_cast<const char*>(i.data()), std::streamsize(i.size()));
}

struct Painter {
    GLuint vao = 0, vbo = 0;
    Painter() {
        GLuint fbo, color, depth, tex;
        fn<void(__stdcall*)(int, GLuint*)>("glGenVertexArrays")(1, &vao);
        fn<void(__stdcall*)(GLuint)>("glBindVertexArray")(vao);
        fn<void(__stdcall*)(int, GLuint*)>("glGenBuffers")(1, &vbo);
        fn<void(__stdcall*)(GLenum, GLuint)>("glBindBuffer")(0x8892, vbo);
        fn<void(__stdcall*)(int, GLuint*)>("glGenFramebuffers")(1, &fbo);
        fn<void(__stdcall*)(GLenum, GLuint)>("glBindFramebuffer")(0x8D40, fbo);
        const auto gen = fn<void(__stdcall*)(int, GLuint*)>("glGenRenderbuffers");
        const auto bind = fn<void(__stdcall*)(GLenum, GLuint)>("glBindRenderbuffer");
        const auto store = fn<void(__stdcall*)(GLenum, GLenum, int, int)>("glRenderbufferStorage");
        const auto attach = fn<void(__stdcall*)(GLenum, GLenum, GLenum, GLuint)>("glFramebufferRenderbuffer");
        gen(1, &color), bind(0x8D41, color), store(0x8D41, 0x8C43, W, H), attach(0x8D40, 0x8CE0, 0x8D41, color);      // sRGB
        gen(1, &depth), bind(0x8D41, depth), store(0x8D41, 0x81A6, W, H), attach(0x8D40, 0x8D00, 0x8D41, depth);
        fn<void(__stdcall*)(GLenum)>("glEnable")(0x8DB9);      // (the shaders' colours are linear)
        fn<void(__stdcall*)(GLenum)>("glEnable")(0x0B71);
        fn<void(__stdcall*)(GLenum)>("glEnable")(0x0B44);      // (only what faces the eye)
        fn<void(__stdcall*)(GLenum)>("glFrontFace")(0x0900);
        fn<void(__stdcall*)(int, int, int, int)>("glViewport")(0, 0, W, H);
        // blocks of stone; and a map of shadows with none
        const auto unit = fn<void(__stdcall*)(GLenum)>("glActiveTexture");
        const auto bind_tex = fn<void(__stdcall*)(GLenum, GLuint)>("glBindTexture");
        const auto image = fn<void(__stdcall*)(GLenum, int, int, int, int, int, int, GLenum, GLenum, const void*)>("glTexImage3D");
        const auto par = fn<void(__stdcall*)(GLenum, GLenum, int)>("glTexParameteri");
        const auto gen_tex = fn<void(__stdcall*)(int, GLuint*)>("glGenTextures");
        std::vector<uint8_t> stone(256 * 256 * 4, 255);
        std::mt19937 r(1);
        for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x) {
            const int sx = (x + (y / 64 % 2) * 64) % 128;
            const bool joint = y % 64 < 3 || sx < 3;
            const int v = (joint ? 60 : 135 + (y / 64 * 7 + (x + (y / 64 % 2) * 64) / 128 * 13) % 25) + int(r() % 22);
            stone[(y * 256 + x) * 4] = uint8_t(v), stone[(y * 256 + x) * 4 + 1] = uint8_t(v * 93 / 100), stone[(y * 256 + x) * 4 + 2] = uint8_t(v * 80 / 100);
        }
        gen_tex(1, &tex), unit(0x84C0), bind_tex(0x8C1A, tex);
        image(0x8C1A, 0, 0x8058, 256, 256, 1, 0, 0x1908, 0x1401, stone.data());
        fn<void(__stdcall*)(GLenum)>("glGenerateMipmap")(0x8C1A);
        par(0x8C1A, 0x2801, 0x2703), par(0x8C1A, 0x2800, 0x2601);
        const float one = 1;
        gen_tex(1, &tex), unit(0x84C1), bind_tex(0x8C1A, tex);
        image(0x8C1A, 0, 0x81A6, 1, 1, 1, 0, 0x1902, 0x1406, &one);
        par(0x8C1A, 0x2801, 0x2600), par(0x8C1A, 0x2800, 0x2600), par(0x8C1A, 0x884C, 0x884E);
    }
    Image paint(GLuint p, const Scene& s, bool classic) {
        const auto& all = classic ? s.classic : s.hd;
        fn<void(__stdcall*)(GLenum, ptrdiff_t, const void*, GLenum)>("glBufferData")(0x8892, ptrdiff_t(all.size() * sizeof(Vertex)), all.data(), 0x88E4);
        const auto pointer = fn<void(__stdcall*)(GLuint, int, GLenum, unsigned char, int, const void*)>("glVertexAttribPointer");
        const auto enable = fn<void(__stdcall*)(GLuint)>("glEnableVertexAttribArray");
        const struct { int n; size_t off; } parts[6] = {{3, offsetof(Vertex, at)}, {1, offsetof(Vertex, extra)}, {4, offsetof(Vertex, normal)}, {4, offsetof(Vertex, uv)}, {4, offsetof(Vertex, light)}, {4, offsetof(Vertex, color)}};
        for (GLuint i = 0; i < 6; ++i) enable(i), pointer(i, parts[i].n, 0x1406, 0, sizeof(Vertex), reinterpret_cast<void*>(parts[i].off));
        api.UseProgram(p);
        const auto set = [&](const char* name, std::initializer_list<float> v) {
            const int l = api.GetUniformLocation(p, name);
            if (l >= 0) api.Uniform4fv(l, int(v.size() / 4), v.begin());
        };
        // y down, z ahead: the view's rows are right, down, ahead
        const float* f = s.ahead;
        const float n = std::sqrt(f[0] * f[0] + f[2] * f[2]), rx = f[2] / n, rz = -f[0] / n;
        const float dx = f[1] * rz * -1, dy = f[2] * rx - f[0] * rz, dz = -f[1] * rx;   // down = ahead x right, turned to +y
        const float sign = dy > 0 ? 1.0f : -1.0f;
        set("uViewMatrix", {rx, 0, rz, s.eye[0], dx * sign, dy * sign, dz * sign, s.eye[1], f[0], f[1], f[2], s.eye[2], 0, 0, 0, 1});
        set("uModelMatrix", {1, 0, 0, -s.eye[0], 0, 1, 0, -s.eye[1], 0, 0, 1, -s.eye[2], 0, 0, 0, 1});
        set("uParams", {1, 1, 1, 1}), set("uBrightness", {1, 1, 1, 1}), set("uFogColor", {0, 0, 0, 0});
        const float zero[64] = {};
        for (const char* name : {"uContacts", "uLightPos", "uLightCol", "uAmbient"})
            if (const int l = api.GetUniformLocation(p, name); l >= 0) api.Uniform4fv(l, strcmp(name, "uContacts") ? strcmp(name, "uAmbient") ? 4 : 6 : 16, zero);
        set("uLightPos", {0, -10000, 0, 0});
        for (const char* name : {"sTex0", "sTex1", "sTex0_wrap", "sTex0_mirror"}) if (const int l = api.GetUniformLocation(p, name); l >= 0) api.Uniform1i(l, 0);
        if (const int l = api.GetUniformLocation(p, "sShadow"); l >= 0) api.Uniform1i(l, 1);
        if (const int l = api.GetUniformLocation(p, "sNoise"); l >= 0) api.Uniform1i(l, 5);
        const float tan = 0.7f, near_z = 20, far_z = 40000, a = float(W) / H;
        const float proj[16] = {1 / (tan * a), 0, 0, 0, 0, -1 / tan, 0, 0, 0, 0, (far_z + near_z) / (far_z - near_z), 1, 0, 0, -2 * far_z * near_z / (far_z - near_z), 0};
        const float flat[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.5f, 0.5f, 0, 1};
        api.UniformMatrix4fv(api.GetUniformLocation(p, "uProjMatrix"), 1, 0, proj);
        if (const int l = api.GetUniformLocation(p, "uShadowMatrix"); l >= 0) api.UniformMatrix4fv(l, 1, 0, flat);
        fn<void(__stdcall*)(float, float, float, float)>("glClearColor")(0, 0, 0, 1);
        fn<void(__stdcall*)(unsigned)>("glClear")(0x4100);
        fn<void(__stdcall*)(GLenum, int, int)>("glDrawArrays")(4, 0, int(all.size()));
        Image out(size_t(W) * H * 3);
        fn<void(__stdcall*)(GLenum, int)>("glPixelStorei")(0x0D05, 1);
        fn<void(__stdcall*)(int, int, int, int, GLenum, GLenum, void*)>("glReadPixels")(0, 0, W, H, 0x80E0, 0x1401, out.data());
        return out;
    }
};
double mean(const Image& i, int x0, int y0, int x1, int y1) {     // fractions of the picture in 1/8
    double sum = 0;
    int n = 0;
    for (int y = H * y0 / 8; y < H * y1 / 8; ++y) for (int x = W * x0 / 8; x < W * x1 / 8; ++x) sum += i[size_t(y * W + x) * 3 + 1], ++n;
    return sum / n;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    TrmlHost host = {};
    host.log = [](TrmlMod*, const char* t) { g_log += std::string(t) + "\n"; };
    trml::detail::host = &host;
    if (!window() || !load()) return printf("%sno OpenGL here\n", g_log.c_str()), 1;

    std::ifstream in(argv[1], std::ios::binary);
    const std::string exe{std::istreambuf_iterator<char>(in), {}};
    std::vector<std::string> vs, fs;
    std::vector<size_t> before;                 // how many vertex shaders are in the file before each of the others
    for (size_t at = exe.find("#version 15"); at != std::string::npos; at = exe.find("#version 15", at + 1)) {
        const std::string s = exe.c_str() + at;
        if (s.find("gl_Position") != std::string::npos) vs.push_back(s);
        else fs.push_back(s), before.push_back(vs.size());
    }
    CHECK(vs.size() > 40 && fs.size() > 40);

    // One program for each, with the nearest vertex shader that fits and gives it what it needs.
    std::mt19937 random(7);
    std::vector<Made> all;
    int lit = 0;
    for (size_t i = 0; i < fs.size(); ++i) {
        std::string f = fs[i];
        for (size_t v = before[i]; v-- > 0;) {
            std::string a = vs[v], b = f;
            const bool classic = f.find("d.xyz *= vLight.xyz;") != std::string::npos, gives = a.find("vPos = ") != std::string::npos;
            const bool can = shaders::add_light(a, b);
            if (!can && f.find("vec3 normal = normalize(vNormal);") != std::string::npos && !gives) continue;
            if (can && classic == gives) continue;
            const GLuint p = program(vs[v], f);
            if (!p) continue;
            all.push_back({p, v, i, can, {}, attributes_of(p)});
            lit += can;
            break;
        }
    }
    printf("%zu programs of %zu, %d get the light\n", all.size(), fs.size(), lit);
    CHECK(all.size() == fs.size() && lit == 32);

    // What the game may have set in them.
    for (Made& m : all) {
        m.before = uniforms_of(m.id, nullptr);
        for (Uniform& u : m.before) {
            for (float& x : u.f) x = float(int(random() % 2001) - 1000) / 8;
            u.i = int(random() % 8);
        }
        give_back(m.id, m.before);
    }
    LevelFile level;
    const bool drawn = argc > 2 && level.load(argv[2]);
    if (drawn && argc > 6) level.room = atoi(argv[3]), level.x = atoi(argv[4]), level.y = atoi(argv[5]), level.z = atoi(argv[6]);
    CHECK(argc < 3 || drawn);
    walls::Grid grid;
    Scene scene;
    beam::Lamp lamp = {};
    std::vector<std::function<void()>> after;
    Painter* painter = nullptr;
    std::vector<Image> dark;
    GLuint rooms[2] = {};
    std::vector<Uniform> keep[2];
    if (drawn) {
        for (const Made& m : all) {
            if (fs[m.fs].find("getContactAO(pos, normal)") != std::string::npos && !rooms[0]) rooms[0] = m.id;
            if (fs[m.fs].find("d.xyz *= vLight.xyz;") != std::string::npos && !rooms[1]) rooms[1] = m.id;
        }
        CHECK(rooms[0] && rooms[1]);
        grid = walls::look({level.rooms.data(), level.room_count, level.floor_data.data()}, level.room, level.x, level.y, level.z);
        scene = build(level);
        // she looks where it is the farthest to a wall
        float yaw = 0, best = 0;
        for (int i = 0; i < 64; ++i) {
            const double y = i * 0.098, dist = sight::trace(level, level.room, {double(level.x), level.y - 580.0, double(level.z)}, {std::sin(y), 0, std::cos(y)}).dist;
            if (dist < 1e9 && dist > best) best = float(dist), yaw = float(y);
        }
        if (argc > 7) yaw = float(atof(argv[7]));
        const int32_t none[12] = {};
        const float ahead = 1100;                 // (the camera is where she starts, she is in front of it)
        lamp = beam::aim({level.x + std::sin(yaw) * ahead, double(level.y), level.z + std::cos(yaw) * ahead, yaw, 0}, none, -1, false, 0);
        const float back = 0;
        scene.eye[0] = float(level.x) - std::sin(yaw) * back, scene.eye[1] = float(level.y) - 800, scene.eye[2] = float(level.z) - std::cos(yaw) * back;
        scene.ahead[0] = std::sin(yaw) * 0.985f, scene.ahead[1] = 0.17f, scene.ahead[2] = std::cos(yaw) * 0.985f;
        painter = new Painter;
        for (int k = 0; k < 2; ++k) {
            for (const Made& m : all) if (m.id == rooms[k]) keep[k] = m.before;
            dark.push_back(painter->paint(rooms[k], scene, k == 1));
            give_back(rooms[k], keep[k]);
        }
        save("dark.bmp", dark[0]), save("dark_classic.bmp", dark[1]);
        printf("seen: %.1f %.1f (the farthest wall %.0f away)\n", mean(dark[0], 0, 0, 8, 8), mean(dark[1], 0, 0, 8, 8), best);
        CHECK(mean(dark[0], 0, 0, 8, 8) > 3 && mean(dark[1], 0, 0, 8, 8) > 3);
    }

    api.UseProgram(all[3].id);
    CHECK(prepare() == State::ready);
    printf("%s", g_log.c_str());
    CHECK(int(g_programs.size()) == lit && g_log.find("stay as they were") == std::string::npos && api.GetError() == 0);
    int used = 0;
    api.GetIntegerv(CURRENT_PROGRAM, &used);
    CHECK(used == int(all[3].id));
    for (const Made& m : all) {
        int moved = 0, changed = 0;
        for (const Uniform& u : m.before) {
            moved += api.GetUniformLocation(m.id, u.name.c_str()) != u.location;
            float v[16] = {};
            int i = 0;
            if (floats(u.type)) api.GetUniformfv(m.id, u.location, v), changed += memcmp(v, u.f, size_t(floats(u.type)) * 4) != 0;
            else api.GetUniformiv(m.id, u.location, &i), changed += i != u.i;
        }
        for (const Attribute& a : m.attributes) moved += api.GetAttribLocation(m.id, a.name.c_str()) != a.location;
        CHECK(!moved && !changed && (api.GetUniformLocation(m.id, "uTorch[0]") >= 0) == m.lit);
    }

    if (drawn) {
        const auto cosine = [](float d) { return std::cos(d * 0.01745329f); };
        const Light v = {{{float(lamp.x), float(lamp.y), float(lamp.z), 1}, {lamp.dir.x, lamp.dir.y, lamp.dir.z, 12288}, {1, 0.96f, 0.88f, 0.3f}, {cosine(15), cosine(5), cosine(55), 0}}};
        for (int k = 0; k < 2; ++k) {
            show({}, grid);
            const Image off = painter->paint(rooms[k], scene, k == 1);
            int differ = 0;
            for (size_t i = 0; i < off.size(); ++i) differ = std::max(differ, std::abs(off[i] - dark[k][i]));
            printf("switched off: %d of 255 from the game's\n", differ);
            CHECK(differ <= 1);
            show(v, grid);
            const Image on = painter->paint(rooms[k], scene, k == 1);
            save(k ? "light_classic.bmp" : "light.bmp", on);
            printf("the middle %.1f -> %.1f, the corners %.1f -> %.1f\n", mean(off, 3, 3, 5, 5), mean(on, 3, 3, 5, 5), mean(off, 0, 6, 1, 8), mean(on, 0, 6, 1, 8));
            CHECK(mean(on, 3, 3, 5, 5) > mean(off, 3, 3, 5, 5) * 1.5);
            show(v, walls::Grid{});
            if (!k) for (const auto& [name, r, g, b] : {std::tuple("red.bmp", 1.5f, 0.05f, 0.03f), std::tuple("green.bmp", 0.07f, 1.2f, 0.1f), std::tuple("blue.bmp", 0.1f, 0.3f, 2.0f), std::tuple("purple.bmp", 0.9f, 0.08f, 1.8f)}) {
                Light other = v;
                other.v[2][0] = r, other.v[2][1] = g, other.v[2][2] = b;
                show(other, grid);
                save(name, painter->paint(rooms[k], scene, false));
            }
            save(k ? "through_classic.bmp" : "through.bmp", painter->paint(rooms[k], scene, k == 1));
        }
        // From above, without the ceilings: where the light gets, with and without the walls in its way.
        Scene map = scene;
        map.eye[0] = float(level.x) + lamp.dir.x * 3000, map.eye[1] = float(level.y) - 11000, map.eye[2] = float(level.z) + lamp.dir.z * 3000;
        map.ahead[0] = 0, map.ahead[1] = 1, map.ahead[2] = 0.02f;
        Light wide = v;
        wide.v[3][0] = cosine(60), wide.v[3][1] = cosine(20);
        show(wide, walls::Grid{});
        const Image all_of_it = painter->paint(rooms[0], map, false);
        show(wide, grid);
        const Image stopped = painter->paint(rooms[0], map, false);
        save("map_through.bmp", all_of_it), save("map.bmp", stopped);
        printf("from above: %.1f through the walls, %.1f with them\n", mean(all_of_it, 0, 0, 8, 8), mean(stopped, 0, 0, 8, 8));
        CHECK(api.GetError() == 0);
    }

    // Another of the three games afterwards: its copy of the mod finds them done.
    const size_t done = g_programs.size();
    g_context = nullptr, g_programs.clear();
    CHECK(prepare() == State::ready && g_programs.size() == done);

    // It puts its own walls in them. Back in the first game: the light has that one's again, though they have not changed for it.
    Light lamp_on = {};
    lamp_on.v[0][3] = 1;
    walls::Grid one{}, other{};
    one.ok = other.ok = true;
    std::fill(std::begin(one.cell), std::end(one.cell), 1.0f), std::fill(std::begin(other.cell), std::end(other.cell), 2.0f);
    const GLuint id = g_programs.front().id;
    const int cells = api.GetUniformLocation(id, ("uTorch[" + std::to_string(shaders::HEAD) + "]").c_str());
    const auto has = [&] {
        float v[4] = {};
        api.GetUniformfv(id, cells, v);
        return v[0];
    };
    show(lamp_on, one);
    CHECK(cells >= 0 && has() == 1);
    show({}, one);                                  // (off, as she leaves the game)
    const auto mine = std::tuple(g_light, g_grid, g_has_grid);
    g_light = {}, g_grid = {}, g_has_grid = false;      // the other game's copy
    show(lamp_on, other);
    CHECK(has() == 2);
    show({}, other);
    std::tie(g_light, g_grid, g_has_grid) = mine;
    show(lamp_on, one);
    CHECK(has() == 1);
    const int code = finish();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), UINT(code));
}
