#include "click.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace click {

// A slide switch: a small knock when the thumb pushes it and a harder one when it gets there. Each is a grain of noise and the
// ringing of the plastic, gone in a few thousandths of a second.
std::vector<uint8_t> wave(bool on, float volume) {
    constexpr int RATE = 44100, N = RATE * 9 / 100;
    struct Knock { float at, loud, tone, body; };
    const Knock knocks[2] = {{0.004f, 0.35f, on ? 3100.0f : 2600.0f, 900.0f}, {on ? 0.021f : 0.026f, on ? 1.0f : 0.8f, on ? 2500.0f : 1900.0f, on ? 620.0f : 480.0f}};
    std::vector<float> s(N, 0.0f);
    uint32_t seed = 12345;
    for (const Knock& k : knocks) {
        for (int i = static_cast<int>(k.at * RATE); i < N; ++i) {
            const float t = static_cast<float>(i) / RATE - k.at;
            seed = seed * 1664525 + 1013904223;
            const float noise = static_cast<float>(seed >> 16) / 32768.0f - 1.0f;
            s[i] += k.loud * (0.55f * noise * std::exp(-t * 1400) + 0.45f * std::sin(6.28318f * k.tone * t) * std::exp(-t * 520) +
                              0.35f * std::sin(6.28318f * k.body * t) * std::exp(-t * 240));
        }
    }
    float top = 0.001f;
    for (const float v : s) top = std::max(top, std::abs(v));

    struct Head {
        char riff[4]; uint32_t size; char wavefmt[8]; uint32_t sixteen; uint16_t pcm, channels; uint32_t rate, bytes; uint16_t block, bits;
        char data[4]; uint32_t length;
    } h = {{'R', 'I', 'F', 'F'}, 36 + N * 2, {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '}, 16, 1, 1, RATE, RATE * 2, 2, 16, {'d', 'a', 't', 'a'}, N * 2};
    static_assert(sizeof h == 44);
    std::vector<uint8_t> out(sizeof h + N * 2);
    memcpy(out.data(), &h, sizeof h);
    for (int i = 0; i < N; ++i) {
        const auto v = static_cast<int16_t>(std::lround(s[i] / top * std::clamp(volume, 0.0f, 1.0f) * 30000.0f));
        memcpy(out.data() + sizeof h + i * 2, &v, 2);
    }
    return out;
}

void play(bool on, float volume) {
    if (volume <= 0) return;
    // (on a thread of its own: opening the sound card can take longer than a picture)
    auto* w = new std::vector<uint8_t>(wave(on, volume));
    const HANDLE t = CreateThread(nullptr, 0, [](void* p) -> DWORD {
        auto* data = static_cast<std::vector<uint8_t>*>(p);
        PlaySoundW(reinterpret_cast<const wchar_t*>(data->data()), nullptr, SND_MEMORY | SND_SYNC | SND_NODEFAULT);
        delete data;
        return 0;
    }, w, 0, nullptr);
    if (t) CloseHandle(t);
    else delete w;
}

}  // namespace click
