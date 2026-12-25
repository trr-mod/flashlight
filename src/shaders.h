// The light itself: added to the texts of the game's own shaders. Nothing here touches the game or OpenGL.
#pragma once
#include <string>
#include <vector>

#include "walls.h"

namespace shaders {

// uTorch, the only uniform added, an array of vec4:
//   0  the lamp's place in the world, and its power (0 = off)
//   1  where it points, and how far it reaches (units)
//   2  its colour, and how strong the light to the sides is
//   3  how narrow the middle is: the cosine where it begins and where it is full; that of the light to the sides; free
//   4  the walls' grid: x and z of its corner, what its heights are counted from, 1 = there is one
//   5  the grid's cells, four in each; then its sides (walls.h)
constexpr int HEAD = 5, SIDES = HEAD + walls::GRID * walls::GRID / 4, SIZE = SIDES + walls::GRID * walls::GRID * 2 / 24 / 4;

// Adds the light to a program that draws the world, in either graphics. False: it is another kind, and nothing was changed.
bool add_light(std::string& vertex, std::string& fragment);

// Gives the uniforms the places they have now, so that the game finds them after the program has been linked again.
struct Place { std::string name; int location, count; };      // count: 0 = not an array
std::string pin(const std::string& source, const std::vector<Place>& places);

}  // namespace shaders
