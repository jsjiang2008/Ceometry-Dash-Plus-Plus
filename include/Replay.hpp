#pragma once

#include <cstddef>
#include <filesystem>
#include <vector>

// A recording of one attempt: was jump held, yes or no, for every tick.
// That's enough to play the attempt again, because the same inputs on the
// same level always give the same result.
//
// To record:     replay.record(jumpHeld);  game.step(jumpHeld);
// To play back:  game.step(replay.jumpHeldAt(game.getState().tick));
class Replay {
private:
    // One entry per tick. Entry 0 is the input for the very first step.
    std::vector<bool> inputs;

public:
    // Add the input for the next tick. Call once per Game::step().
    void record(bool jumpHeld);

    // Forget everything, ready to record a new attempt.
    void clear();

    // Was jump held on this tick? False for ticks after the recording ends.
    bool jumpHeldAt(std::size_t tick) const;

    // How many ticks were recorded.
    std::size_t getTickCount() const {
        return inputs.size();
    }

    // Write to or read from a small text file (format explained in Replay.cpp).
    // Both throw std::runtime_error if something goes wrong.
    void saveToFile(const std::filesystem::path& path) const;
    static Replay loadFromFile(const std::filesystem::path& path);
};
