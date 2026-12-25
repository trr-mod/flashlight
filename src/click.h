// The sound of the switch, made here: no file, and nothing of the game's.
#pragma once
#include <cstdint>
#include <vector>

namespace click {

std::vector<uint8_t> wave(bool on, float volume);    // a .wav, in memory; volume 0..1
void play(bool on, float volume);                    // returns at once

}  // namespace click
