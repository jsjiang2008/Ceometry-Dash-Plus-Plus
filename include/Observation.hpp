#pragma once

#include <array>
#include <cstddef>

#include "Game.hpp"

// What the AI gets to see: the game turned into a fixed list of numbers.
// It's always the same length, because a neural network needs that.
//
// The list starts with 4 numbers about the player:
//   0  height of its bottom edge above the floor
//   1  vertical speed (positive = going up)
//   2  1 if standing on something, otherwise 0
//   3  1 if ship, 0 if cube
//
// Then 8 numbers for each of the next 5 objects, nearest first:
//   +0 1 if it's a block             (only one of these four is 1)
//   +1 1 if it's a spike
//   +2 1 if it's a cube portal
//   +3 1 if it's a ship portal
//   +4 distance from the player's right edge (negative = already reached)
//   +5 height of its bottom edge above the floor
//   +6 width
//   +7 height from its bottom to its top
//
// Near the end of a level there can be fewer than 5 objects left. The unused
// places are all 0, so none of the four type numbers is 1.
//
// Sizes and distances are in pixels, and speed is in pixels per second. Unlike
// the rest of the game, up is positive here.
constexpr std::size_t playerValues = 4;
constexpr std::size_t valuesPerObject = 8;
constexpr std::size_t observedObjects = 5;
constexpr std::size_t observationSize = playerValues + observedObjects * valuesPerObject;

using Observation = std::array<float, observationSize>;

// Look at the game as it is right now. Doesn't change it.
Observation observe(const Game& game);
