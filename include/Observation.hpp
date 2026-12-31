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
// Then 8 numbers for each of the next 8 objects, nearest first:
//   +0 1 if it's a block             (only one of these four is 1)
//   +1 1 if it's a spike
//   +2 1 if it's a cube portal
//   +3 1 if it's a ship portal
//   +4 distance to where it starts   (negative = already reached)
//   +5 distance to where it ends
//   +6 height of its bottom edge above the floor
//   +7 height from its bottom to its top
//
// Distances are measured from the player's right edge. Unlike the rest of the
// game, up is positive here.
//
// Neural networks learn best from small numbers, so everything is scaled to fit
// between -1 and 1. Anything too big, like an object very far away, becomes 1:
//   distances  1 = 20 blocks away
//   heights    1 = the distance from the floor to the top of the screen
//   speed      1 = 1080 pixels per second, the fastest the cube can fall
//
// Near the end of a level there can be fewer than 8 objects left. An unused
// place has no type (all four are 0) and both of its distances are 1, so it
// looks like something far away and not like something touching the player.
constexpr std::size_t playerValues = 4;
constexpr std::size_t valuesPerObject = 8;
constexpr std::size_t observedObjects = 8;
constexpr std::size_t observationSize = playerValues + observedObjects * valuesPerObject;

using Observation = std::array<float, observationSize>;

// Look at the game as it is right now. Doesn't change it.
Observation observe(const Game& game);
