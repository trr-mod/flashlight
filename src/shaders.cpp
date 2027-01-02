#include "shaders.h"

#include <cctype>

namespace shaders {

namespace {

// rel: a point as the game's shaders have it, from the camera, in the world's directions. uViewMatrix has where the camera is.
const char kLight[] = R"GLSL(
uniform vec4 uTorch[@SIZE@];
// How much of the light gets from a to b (world): it goes from sector to sector, and counts how long it is inside something solid,
// or behind a thin wall. Not at once dark: the new graphics' walls are not exactly where the sectors have them, and so the edges
// are soft.
float torch_in(int storey, float y0, float y1)
{
    int low = storey & 63, high = storey >> 6 & 63;
    float l = low == 63 ? 1000000.0 : (float(low - 32) + uTorch[4].z) * 256.0 + 96.0;
    float h = high == 0 ? -1000000.0 : (float(high - 32) + uTorch[4].z) * 256.0 - 96.0;
    return clamp(max(max(y0, y1) - l, h - min(y0, y1)) / 128.0, 0.0, 1.0);
}
float torch_open(vec3 a, vec3 b)
{
    if (uTorch[4].w < 0.5) return 1.0;
    vec2 p = (a.xz - uTorch[4].xy) / 1024.0;
    vec2 d = (b.xz - uTorch[4].xy) / 1024.0 - p;
    vec2 way = vec2(d.x < 0.0 ? -1.0 : 1.0, d.y < 0.0 ? -1.0 : 1.0);
    vec2 each = 1.0 / max(abs(d), vec2(0.00001));
    vec2 cell = floor(p);
    vec2 next = (way * (cell - p) + max(way, vec2(0.0))) * each;
    float len = length(b - a), t = 0.0, solid = 0.0;
    bool behind = false;
    for (int i = 0; i < 28; i++)
    {
        float t1 = min(min(next.x, next.y), 1.0);
        bool known = all(greaterThanEqual(cell, vec2(0.0))) && all(lessThan(cell, vec2(@GRID@.0)));
        int k = known ? int(cell.y) + int(cell.x) * @GRID@ : 0;
        if (known)
        {
            int v = int(uTorch[@HEAD@ + k / 4][k % 4]);
            float inside = 1.0;
            if (v >= 0 && !behind)
            {
                float y0 = mix(a.y, b.y, t), y1 = mix(a.y, b.y, t1);
                inside = min(torch_in(v, y0, y1), torch_in(v >> 12, y0, y1));
            }
            solid += inside * (t1 - t) * len;
        }
        if (t1 >= 1.0 || solid > 1000.0) break;
        t = t1;
        bool x = next.x < next.y;
        if (known && !behind)
        {
            int from = x ? (way.x < 0.0 ? k - @GRID@ : k) : (way.y < 0.0 ? k - 1 : k);
            int side = from * 2 + (x ? 0 : 1);
            if (side >= 0) behind = (int(uTorch[@SIDES@ + side / 96][side / 24 % 4]) >> side % 24 & 1) == 1;
        }
        if (x) { cell.x += way.x; next.x += each.x; }
        else { cell.y += way.y; next.y += each.y; }
    }
    return 1.0 - smoothstep(450.0, 1000.0, solid);
}
vec3 torch_light(vec3 rel, vec3 n)
{
    if (uTorch[0].w <= 0.0) return vec3(0.0);
    vec3 at = rel + vec3(uViewMatrix[0].w, uViewMatrix[1].w, uViewMatrix[2].w);
    vec3 v = at - uTorch[0].xyz;
    float d = length(v);
    float reach = uTorch[1].w;
    if (d >= reach) return vec3(0.0);
    v /= max(d, 1.0);
    // the lamp's glass: a spot of light on the strap round it
    float glass = (1.0 - smoothstep(6.0, 30.0, d)) * 1.2;
    float c = dot(v, uTorch[1].xyz);
    float middle = smoothstep(uTorch[3].x, uTorch[3].y, c);
    float sides = smoothstep(uTorch[3].z, 1.0, c);
    float s = d / 6500.0, w = d / 2200.0;
    float light = middle * 2.2 / (1.0 + s * s) + sides * uTorch[2].w * 1.6 / (1.0 + w * w);
    // (a floor is lit at a very flat angle: a little more than it would get, or the beam would only be seen on walls)
    float faces = max(dot(n, -v), 0.0);
    light *= smoothstep(30.0, 500.0, d) * (1.0 - smoothstep(reach * 0.5, reach, d)) * faces * (1.45 - 0.45 * faces);
    if (light > 0.002) light *= torch_open(uTorch[0].xyz, at);
    return uTorch[2].xyz * (uTorch[0].w * (light + glass));
}
)GLSL";

bool replace(std::string& s, const std::string& from, const std::string& to, size_t at = 0) {
    at = s.find(from, at);
    if (at == std::string::npos) return false;
    s.replace(at, from.size(), to);
    return true;
}

bool word(char c) { return isalnum(static_cast<unsigned char>(c)) || c == '_'; }

}  // namespace

bool add_light(std::string& vertex, std::string& fragment) {
    std::string v = vertex, f = fragment;
    const size_t main = f.find("void main()"), out = f.find("out vec4 fragColor;");
    // With the Gold Edition's retro filter a geometry shader is between the two, which hands on what the vertex shader gives under
    // names of its own: the pixels then read gPos, gNormal and gLight.
    const std::string from = f.find("in vec3 gPos;") != std::string::npos ? "g" : "v", pos = from + "Pos", lit = from + "Light.xyz";
    if (main == std::string::npos || out == std::string::npos || out > main || f.find("uTorch") != std::string::npos ||
        f.find("in vec3 " + pos + ";") == std::string::npos || f.find("uniform vec4 uViewMatrix[4];") == std::string::npos)
        return false;
    // (the Gold Edition's own shaders are the game's with the blanks taken out)
    const bool normal = f.find("vec3 normal = normalize(" + from + "Normal);", main) != std::string::npos ||
                        f.find("vec3 normal=normalize(" + from + "Normal);", main) != std::string::npos;
    bool done = false;
    if (normal) {
        // The new graphics add up their lights, then: d.xyz *= (pow(max((l), ...    d.xyz *= (light + color) * 2.0;
        for (const char* times : {"d.xyz *= (pow(max((", "d.xyz*=(pow(max(("})
            for (const char* sum : {"l", "light"})
                done = done || replace(f, std::string(times) + sum + ")", std::string(sum) + " += torch_light(" + pos + ", normal);\n    " + times + sum + ")", main);
        done = done || replace(f, "d.xyz *= (light + color) * 2.0;", "light += torch_light(" + pos + ", normal);\n    d.xyz *= (light + color) * 2.0;", main);
    } else {
        // The classic ones have their light in the corners, for colours as they are shown, and tell the pixels no place: here it is
        // added, and which way the face looks comes from it.
        const size_t in = v.find("void main()");
        done = in != std::string::npos && v.find("vPos =", in) == std::string::npos && v.find("out vec3 vPos;") != std::string::npos &&
               v.find("vec4 p = vec4(dot(uModelMatrix[0]", in) != std::string::npos &&
               replace(v, "gl_Position =", "vPos = p.xyz;\n\tgl_Position =", in) &&
               replace(f, "d.xyz *= " + lit + ";",
                       "vec3 face = cross(dFdx(" + pos + "), dFdy(" + pos + "));\n"
                       "    face *= (dot(face, " + pos + ") > 0.0 ? -1.0 : 1.0) / max(length(face), 0.000001);\n"
                       "    vec3 torch = torch_light(" + pos + ", face) * 2.0;\n"
                       "    d.xyz *= torch == vec3(0.0) ? " + lit + " : pow(pow(max(" + lit + ", vec3(0.0)), vec3(2.2)) + torch, vec3(1.0 / 2.2));", main);
    }
    if (!done) return false;
    std::string light = kLight;
    while (replace(light, "@SIZE@", std::to_string(SIZE))) {}
    while (replace(light, "@HEAD@", std::to_string(HEAD))) {}
    while (replace(light, "@SIDES@", std::to_string(SIDES))) {}
    while (replace(light, "@GRID@", std::to_string(walls::GRID))) {}
    f.insert(f.find("out vec4 fragColor;"), light);
    vertex = v;
    fragment = f;
    return true;
}

std::string pin(const std::string& source, const std::vector<Place>& places) {
    std::string s = source;
    const std::string key = "uniform ";
    for (size_t at = s.find(key); at != std::string::npos; at = s.find(key, at)) {
        size_t type = at + key.size();
        if (at > 0 && word(s[at - 1])) { at = type; continue; }
        size_t name = s.find(' ', type);
        if (name == std::string::npos) break;
        while (s[name] == ' ') ++name;
        size_t end = name;
        while (end < s.size() && word(s[end])) ++end;
        const std::string n = s.substr(name, end - name);
        for (const Place& p : places) {
            if (p.name != n) continue;
            // As long as the program really uses it: what it leaves out may be another one's place.
            if (p.count && s[end] == '[') s.replace(end + 1, s.find(']', end) - end - 1, std::to_string(p.count));
            const std::string layout = "layout(location = " + std::to_string(p.location) + ") ";
            s.insert(at, layout);
            at += layout.size();
            break;
        }
        at += key.size();
    }
    const size_t line = s.compare(0, 8, "#version") == 0 ? s.find('\n') + 1 : 0;
    s.insert(line, "#extension GL_ARB_explicit_attrib_location : require\n#extension GL_ARB_explicit_uniform_location : require\n");
    return s;
}

}  // namespace shaders
