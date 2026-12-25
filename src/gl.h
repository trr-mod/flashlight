// The game's OpenGL programs, with the light in them. The game draws on its own thread, the one of the ticks: all of this runs there.
#pragma once
#include "shaders.h"
#include "walls.h"

namespace gl {

enum class State { waiting, ready, failed };      // waiting: no OpenGL here yet

struct Light {                                     // the first vec4s of uTorch (shaders.h), but for the grid's
    float v[4][4] = {};
};

// Puts the light in the programs, once: they are linked again in place, the game notices nothing.
State prepare();
void show(const Light& light, const walls::Grid& grid);

}  // namespace gl
