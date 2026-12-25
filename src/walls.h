// What stops the light: the open space round Lara, a column for each sector (1024 x 1024 units) with where it is open, on up to two
// storeys, and the thin walls between one column and the next. The shaders follow the light through it (shaders.cpp).
#pragma once
#include <cstdint>

namespace walls {

constexpr int GRID = 24;          // sectors a side, she is in the middle

struct Grid {
    bool ok = false;
    int x = 0, z = 0;             // the world position of its corner
    int y = 0;                    // clicks: what the heights below are counted from
    // [zi + xi * GRID]: -1 = solid, or two storeys, 6 bits each: floor, ceiling, floor, ceiling. A height is 32 more than its clicks
    // from y, growing downward; a floor of 63 is any depth, a ceiling of 0 any height. (24 bits: a float has them exactly)
    float cell[GRID * GRID];
    // A bit for each side: 2 * cell is the one to the next x, 2 * cell + 1 to the next z; 1 = there is no way through. 24 in each.
    float side[GRID * GRID * 2 / 24];
};

struct Level {                    // (games.h)
    const uint8_t* rooms = nullptr;
    int count = 0;
    const uint16_t* floor_data = nullptr;
    const uint8_t* items = nullptr;     // null: no doors
    int doors = 0;                      // the first kind of them
};

// Everything that can be reached through open air from the sector at (x, z) of room `room`: where she could walk, climb or fall, and
// through what can only be seen through, like windows. ok = false: the rooms make no sense, or she is in none.
Grid look(const Level& level, int room, int x, int y, int z);

}  // namespace walls
