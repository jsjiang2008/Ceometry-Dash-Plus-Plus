#pragma once

#include <optional>
#include <vector>

#include "Block.hpp"
#include "Rect.hpp"
#include "Spike.hpp"

// Collision checks for one physics step. Each function only looks at
// rectangles and returns an answer; it doesn't change the player.
//
// "player" is the player's rectangle after moving this step.
// scrollX shifts the level objects to their on-screen position.
// std::optional means "a value, or nothing": nothing = no hit.

// The highest block top the player's bottom edge passed through this step
// (it was above the top before moving, and is at or below it now).
// Only call this while the player is falling.
std::optional<float> findLandingY(const Rect& player, float previousBottom,
                                  const std::vector<Block>& blocks, float scrollX);

// The lowest block bottom the player's top edge passed through this step
// (it was below the bottom before moving, and is at or above it now).
// Used for ships, which slide along ceilings instead of dying.
std::optional<float> findCeilingY(const Rect& player, float previousTop,
                                  const std::vector<Block>& blocks, float scrollX);

// True if the player is inside any block. Just touching an edge doesn't count,
// so standing on a block top or sliding under a ceiling is safe.
bool hitsBlock(const Rect& player, const std::vector<Block>& blocks, float scrollX);

// True if the player touches any spike's hitbox (touching an edge counts).
bool hitsSpike(const Rect& player, const std::vector<Spike>& spikes, float scrollX);
