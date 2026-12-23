#pragma once

#include <cstdint>
#include <vector>

#include "Constants.hpp"
#include "Player.hpp"

// How the current attempt is going.
enum class Status {
    Playing,
    Died,
    Finished
};

// Everything that changes during an attempt. The level itself never changes,
// so it isn't stored here. Drawing details like the death animation aren't
// here either, because they don't affect the rules.
//
// The default values are the start of an attempt in cube mode.
struct GameState {
    // Starts standing on the floor.
    Player player{floorY - blockSize, blockSize};

    // Physics steps since the attempt started.
    std::uint64_t tick = 0;

    // How far the level has scrolled, in pixels. Worked out from tick.
    float scrollX = 0.0f;

    // One entry per portal in the level: true once it has been used.
    std::vector<bool> portalUsed;

    Status status = Status::Playing;
};
