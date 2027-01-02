#include "gl.h"

#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

#include "../sdk/trml.hpp"

namespace gl {

namespace {

using GLenum = unsigned;
using GLuint = unsigned;
constexpr GLenum FRAGMENT_SHADER = 0x8B30, VERTEX_SHADER = 0x8B31, GEOMETRY_SHADER = 0x8DD9, SHADER_TYPE = 0x8B4F, DELETE_STATUS = 0x8B80, COMPILE_STATUS = 0x8B81,
                 LINK_STATUS = 0x8B82, SOURCE_LENGTH = 0x8B88, ACTIVE_UNIFORMS = 0x8B86, ACTIVE_ATTRIBUTES = 0x8B89, CURRENT_PROGRAM = 0x8B8D;
constexpr GLuint kLastName = 4096;                 // the names of its programs are small numbers

#define GL_FUNCTIONS(F)                                                                       \
    F(unsigned char, IsProgram, (GLuint))                                                     \
    F(GLuint, CreateProgram, ())                                                              \
    F(GLuint, CreateShader, (GLenum))                                                         \
    F(void, DeleteProgram, (GLuint))                                                          \
    F(void, DeleteShader, (GLuint))                                                           \
    F(void, ShaderSource, (GLuint, int, const char* const*, const int*))                      \
    F(void, CompileShader, (GLuint))                                                          \
    F(void, AttachShader, (GLuint, GLuint))                                                   \
    F(void, DetachShader, (GLuint, GLuint))                                                   \
    F(void, LinkProgram, (GLuint))                                                            \
    F(void, UseProgram, (GLuint))                                                             \
    F(void, BindAttribLocation, (GLuint, GLuint, const char*))                                \
    F(void, GetAttachedShaders, (GLuint, int, int*, GLuint*))                                 \
    F(void, GetShaderiv, (GLuint, GLenum, int*))                                              \
    F(void, GetProgramiv, (GLuint, GLenum, int*))                                             \
    F(void, GetShaderSource, (GLuint, int, int*, char*))                                      \
    F(void, GetShaderInfoLog, (GLuint, int, int*, char*))                                     \
    F(void, GetProgramInfoLog, (GLuint, int, int*, char*))                                    \
    F(void, GetActiveUniform, (GLuint, GLuint, int, int*, int*, GLenum*, char*))              \
    F(void, GetActiveAttrib, (GLuint, GLuint, int, int*, int*, GLenum*, char*))               \
    F(int, GetUniformLocation, (GLuint, const char*))                                         \
    F(int, GetAttribLocation, (GLuint, const char*))                                          \
    F(void, GetUniformfv, (GLuint, int, float*))                                              \
    F(void, GetUniformiv, (GLuint, int, int*))                                                \
    F(void, Uniform1i, (int, int))                                                            \
    F(void, Uniform1fv, (int, int, const float*))                                             \
    F(void, Uniform2fv, (int, int, const float*))                                             \
    F(void, Uniform3fv, (int, int, const float*))                                             \
    F(void, Uniform4fv, (int, int, const float*))                                             \
    F(void, UniformMatrix4fv, (int, int, unsigned char, const float*))                        \
    F(void, ProgramUniform4fv, (GLuint, int, int, const float*))

struct Api {
#define DECLARE(R, NAME, ARGS) R(__stdcall* NAME) ARGS = nullptr;
    GL_FUNCTIONS(DECLARE)
#undef DECLARE
    HGLRC(__stdcall* GetCurrentContext)() = nullptr;
    void(__stdcall* GetIntegerv)(GLenum, int*) = nullptr;
    const char*(__stdcall* GetString)(GLenum) = nullptr;
    GLenum(__stdcall* GetError)() = nullptr;
} api;

bool load() {
    HMODULE dll = GetModuleHandleW(L"opengl32.dll");
    if (!dll) return false;
    const auto from_dll = [&](auto& f, const char* name) {
        f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(reinterpret_cast<void*>(GetProcAddress(dll, name)));
        return f != nullptr;
    };
    void*(__stdcall * get)(const char*) = nullptr;
    if (!from_dll(get, "wglGetProcAddress") || !from_dll(api.GetIntegerv, "glGetIntegerv") || !from_dll(api.GetString, "glGetString") ||
        !from_dll(api.GetError, "glGetError"))
        return false;
#define LOAD(R, NAME, ARGS)                                                                      \
    if (void* f = get("gl" #NAME)) api.NAME = reinterpret_cast<R(__stdcall*) ARGS>(f);           \
    else return trml::log("graphics: the driver has no gl" #NAME), false;
    GL_FUNCTIONS(LOAD)
#undef LOAD
    return true;
}

struct Uniform {
    std::string name;                 // as asked for: uJoints[3]
    GLenum type;
    int location;
    float f[16];
    int i;
};
struct Attribute { std::string name; int location; };
struct Program {
    GLuint id;
    int torch;                        // where uTorch is
};

std::vector<Program> g_programs;
State g_state = State::waiting;
HGLRC g_context = nullptr;
bool g_has_grid = false;              // what they have now
walls::Grid g_grid;
Light g_light;
std::string g_why;                    // the driver's first complaint

int floats(GLenum type) {             // 0: a texture or a whole number
    switch (type) {
        case 0x1406: return 1;
        case 0x8B50: return 2;
        case 0x8B51: return 3;
        case 0x8B52: return 4;
        case 0x8B5C: return 16;
        default: return 0;
    }
}

std::string source_of(GLuint shader) {
    int n = 0;
    api.GetShaderiv(shader, SOURCE_LENGTH, &n);
    if (n < 2) return {};
    std::string s(static_cast<size_t>(n), '\0');
    int got = 0;
    api.GetShaderSource(shader, n, &got, s.data());
    s.resize(static_cast<size_t>(got));
    return s;
}

void complain(GLuint id, bool shader) {
    if (!g_why.empty()) return;
    char text[600] = "";
    (shader ? api.GetShaderInfoLog : api.GetProgramInfoLog)(id, sizeof text, nullptr, text);
    g_why = text[0] ? text : "no reason given";
}

GLuint compile(GLenum type, const std::string& text) {
    const GLuint s = api.CreateShader(type);
    const char* p = text.c_str();
    api.ShaderSource(s, 1, &p, nullptr);
    api.CompileShader(s);
    int ok = 0;
    api.GetShaderiv(s, COMPILE_STATUS, &ok);
    if (ok) return s;
    complain(s, true);
    api.DeleteShader(s);
    return 0;
}

std::vector<Uniform> uniforms_of(GLuint p, std::vector<shaders::Place>* places) {
    std::vector<Uniform> all;
    int n = 0;
    api.GetProgramiv(p, ACTIVE_UNIFORMS, &n);
    for (int i = 0; i < n; ++i) {
        char name[128] = "";
        int count = 0;
        GLenum type = 0;
        api.GetActiveUniform(p, static_cast<GLuint>(i), sizeof name, nullptr, &count, &type, name);
        std::string base = name;
        const bool array = base.find('[') != std::string::npos || count > 1;
        base = base.substr(0, base.find('['));
        for (int k = 0; k < count; ++k) {
            Uniform u = {array ? base + "[" + std::to_string(k) + "]" : base, type, 0, {}, 0};
            u.location = api.GetUniformLocation(p, u.name.c_str());
            if (u.location < 0) continue;
            if (floats(type)) api.GetUniformfv(p, u.location, u.f);
            else api.GetUniformiv(p, u.location, &u.i);
            if (k == 0 && places) places->push_back({base, u.location, array ? count : 0});
            all.push_back(u);
        }
    }
    return all;
}

std::vector<Attribute> attributes_of(GLuint p) {
    std::vector<Attribute> all;
    int n = 0;
    api.GetProgramiv(p, ACTIVE_ATTRIBUTES, &n);
    for (int i = 0; i < n; ++i) {
        char name[128] = "";
        int count = 0;
        GLenum type = 0;
        api.GetActiveAttrib(p, static_cast<GLuint>(i), sizeof name, nullptr, &count, &type, name);
        const int at = api.GetAttribLocation(p, name);
        if (at >= 0) all.push_back({name, at});
    }
    return all;
}

// Links it, and looks whether everything is where the game expects it.
bool link(GLuint p, const std::vector<Uniform>& uniforms, const std::vector<Attribute>& attributes) {
    for (const Attribute& a : attributes) api.BindAttribLocation(p, static_cast<GLuint>(a.location), a.name.c_str());
    api.LinkProgram(p);
    int ok = 0;
    api.GetProgramiv(p, LINK_STATUS, &ok);
    if (!ok) return complain(p, false), false;
    for (const Uniform& u : uniforms)
        if (api.GetUniformLocation(p, u.name.c_str()) != u.location) {
            if (g_why.empty()) g_why = u.name + " moved";
            return false;
        }
    for (const Attribute& a : attributes)
        if (api.GetAttribLocation(p, a.name.c_str()) != a.location) {
            if (g_why.empty()) g_why = a.name + " moved";
            return false;
        }
    return true;
}

void give_back(GLuint p, const std::vector<Uniform>& uniforms) {     // (linking sets them all to 0)
    api.UseProgram(p);
    for (const Uniform& u : uniforms) switch (floats(u.type)) {
        case 1: api.Uniform1fv(u.location, 1, u.f); break;
        case 2: api.Uniform2fv(u.location, 1, u.f); break;
        case 3: api.Uniform3fv(u.location, 1, u.f); break;
        case 4: api.Uniform4fv(u.location, 1, u.f); break;
        case 16: api.UniformMatrix4fv(u.location, 1, 0, u.f); break;
        default: api.Uniform1i(u.location, u.i); break;
    }
}

enum class Done { other, lit, failed };
Done light_up(GLuint p) {
    int linked = 0, deleted = 0;
    api.GetProgramiv(p, LINK_STATUS, &linked);
    api.GetProgramiv(p, DELETE_STATUS, &deleted);
    if (!linked || deleted) return Done::other;
    // (another of the three games was played before this one, and its copy of the mod has been here)
    const int before = api.GetUniformLocation(p, "uTorch[0]");
    if (before >= 0) return g_programs.push_back({p, before}), Done::lit;

    // Its two shaders. (With the Gold Edition's retro filter the classic ones have a geometry shader between them: that one stays.)
    GLuint all[8] = {}, old[2] = {}, between = 0;
    int n = 0, two = 0;
    api.GetAttachedShaders(p, 8, &n, all);
    std::string vertex, fragment;
    for (int i = 0; i < n; ++i) {
        int type = 0;
        api.GetShaderiv(all[i], SHADER_TYPE, &type);
        if (type == static_cast<int>(GEOMETRY_SHADER) && !between) between = all[i];
        else if (two == 2) return Done::other;
        else if (type == static_cast<int>(VERTEX_SHADER) && vertex.empty()) vertex = source_of(all[i]), old[two++] = all[i];
        else if (type == static_cast<int>(FRAGMENT_SHADER) && fragment.empty()) fragment = source_of(all[i]), old[two++] = all[i];
        else return Done::other;
    }
    if (two != 2 || !shaders::add_light(vertex, fragment)) return Done::other;

    std::vector<shaders::Place> places;
    const std::vector<Uniform> uniforms = uniforms_of(p, &places);
    const std::vector<Attribute> attributes = attributes_of(p);
    const GLuint v = compile(VERTEX_SHADER, shaders::pin(vertex, places)), f = v ? compile(FRAGMENT_SHADER, shaders::pin(fragment, places)) : 0;
    if (!f) {
        if (v) api.DeleteShader(v);
        return Done::failed;
    }
    // First in a program of its own: the game's is only touched when that works.
    const GLuint trial = api.CreateProgram();
    api.AttachShader(trial, v);
    api.AttachShader(trial, f);
    if (between) api.AttachShader(trial, between);
    bool ok = link(trial, uniforms, attributes) && api.GetUniformLocation(trial, "uTorch[0]") >= 0;
    api.DeleteProgram(trial);
    if (ok) {
        const GLuint keep = api.CreateProgram();   // (a shader the game has deleted lives as long as it is attached to something)
        for (const GLuint s : old) {
            api.AttachShader(keep, s);
            api.DetachShader(p, s);
        }
        api.AttachShader(p, v);
        api.AttachShader(p, f);
        ok = link(p, uniforms, attributes);
        const int torch = ok ? api.GetUniformLocation(p, "uTorch[0]") : -1;
        ok = torch >= 0;
        if (ok) g_programs.push_back({p, torch});
        else {
            api.DetachShader(p, v);
            api.DetachShader(p, f);
            for (const GLuint s : old) api.AttachShader(p, s);
            if (!link(p, uniforms, attributes)) trml::log("graphics: program %u could not be put back as it was", p);
        }
        give_back(p, uniforms);
        api.DeleteProgram(keep);
    }
    api.DeleteShader(v);                           // (they stay while the program has them)
    api.DeleteShader(f);
    return ok ? Done::lit : Done::failed;
}

}  // namespace

State prepare() {
    static HGLRC(__stdcall * current)() = nullptr;
    if (!current)
        if (HMODULE dll = GetModuleHandleW(L"opengl32.dll"))
            current = reinterpret_cast<HGLRC(__stdcall*)()>(reinterpret_cast<void*>(GetProcAddress(dll, "wglGetCurrentContext")));
    const HGLRC context = current ? current() : nullptr;
    if (!context) return State::waiting;
    if (context == g_context) return g_state;
    g_context = context;                           // the first time, or the game has made another one
    g_programs.clear();
    g_has_grid = false;
    g_light = {};
    g_why.clear();
    if (!load()) return g_state = State::failed;

    LARGE_INTEGER from, to, second;
    QueryPerformanceCounter(&from);
    int used = 0, failed = 0;
    api.GetIntegerv(CURRENT_PROGRAM, &used);
    for (GLuint p = 1; p <= kLastName; ++p)
        if (api.IsProgram(p) && light_up(p) == Done::failed) ++failed;
    api.UseProgram(static_cast<GLuint>(used));
    for (int i = 0; i < 100 && api.GetError(); ++i) {}
    QueryPerformanceCounter(&to);
    QueryPerformanceFrequency(&second);
    const char* card = api.GetString(0x1F01);
    trml::log("graphics: the light is in %zu programs, %d ms (%s)", g_programs.size(),
              static_cast<int>((to.QuadPart - from.QuadPart) * 1000 / second.QuadPart), card ? card : "?");
    if (failed) trml::log("graphics: %d programs stay as they were: %s", failed, g_why.c_str());
    return g_state = g_programs.empty() ? State::failed : State::ready;
}

void show(const Light& light, const walls::Grid& grid) {
    if (g_state != State::ready) return;
    const bool on = light.v[0][3] > 0;
    if (!on && g_light.v[0][3] <= 0) return;       // off, and they know
    const bool walls_too = on && (!g_has_grid || g_grid.ok != grid.ok || g_grid.x != grid.x || g_grid.z != grid.z || g_grid.y != grid.y ||
                                  memcmp(g_grid.cell, grid.cell, sizeof grid.cell) != 0 || memcmp(g_grid.side, grid.side, sizeof grid.side) != 0);
    if (!walls_too && memcmp(&light, &g_light, sizeof light) == 0) return;
    float v[shaders::SIZE][4] = {};
    memcpy(v, light.v, sizeof light.v);
    v[4][0] = static_cast<float>(grid.x);
    v[4][1] = static_cast<float>(grid.z);
    v[4][2] = static_cast<float>(grid.y);
    v[4][3] = grid.ok ? 1.0f : 0.0f;
    memcpy(v[shaders::HEAD], grid.cell, sizeof grid.cell);
    memcpy(v[shaders::SIDES], grid.side, sizeof grid.side);
    for (const Program& p : g_programs) api.ProgramUniform4fv(p.id, p.torch, walls_too ? shaders::SIZE : shaders::HEAD, v[0]);
    g_light = light;
    if (walls_too) g_grid = grid;
    g_has_grid = on;                               // (once it is off, another of the games can give them its own walls)
}

}  // namespace gl
