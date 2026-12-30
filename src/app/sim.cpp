// ceometry-sim: plays a replay with no window and prints how it ended.
// It runs the same rules as the real game, just without drawing or waiting.
#include <chrono>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string_view>

#include "Constants.hpp"
#include "Game.hpp"
#include "Level.hpp"
#include "Replay.hpp"

// Same as the real game's loop, but the jumps come from the file.
// Starts a new attempt, and stops when it ends or the replay runs out.
static void playReplay(Game& game, const Replay& replay) {
    game.reset();
    while (game.getState().tick < replay.getTickCount() &&
           game.getState().status == Status::Playing) {
        game.step(replay.jumpHeldAt(game.getState().tick));
    }
}

// Play the replay over and over for about 2 seconds, and print how many
// physics ticks the rules can run per second on one CPU thread.
static void runBenchmark(Game& game, const Replay& replay) {
    // steady_clock is made for measuring time: it never jumps, even if the
    // computer's clock is changed.
    using Clock = std::chrono::steady_clock;
    constexpr double benchSeconds = 2.0; // Run for around 2 seconds

    std::uint64_t totalTicks = 0;
    double elapsed = 0.0;
    const auto start = Clock::now();
    while (elapsed < benchSeconds) {
        playReplay(game, replay);
        totalTicks += game.getState().tick;
        elapsed = std::chrono::duration<double>(Clock::now() - start).count();
    }

    const double ticksEachSecond = static_cast<double>(totalTicks) / elapsed;
    std::cout << "Speed: " << ticksEachSecond / 1'000'000.0
              << " million ticks per second ("
              << static_cast<std::uint64_t>(ticksEachSecond / ticksPerSecond)
              << "x real time, one thread)\n";
}

// Returns 0 if the replay worked, or 1 if something was wrong. Scripts and
// CI can check that number without reading the text.
int main(int argc, char* argv[]) {
    const bool wantsHelp = argc == 2 && std::string_view(argv[1]) == "--help";

    // --bench goes before the two files
    const bool wantsBench = argc > 1 && std::string_view(argv[1]) == "--bench";

    // argc also counts the program's own name, so two files makes 3
    if (argc != (wantsBench ? 4 : 3)) {
        std::cout << "Type the following command to play a replay: "
                     "./build/ceometry-sim path/to/level-name.level path/to/replay-number.replay\n"
                     "To also measure speed, add --bench right after ceometry-sim\n";
        return wantsHelp ? 0 : 1;
    }

    try {
        // The files are always the last two arguments
        const Level level = Level::loadFromFile(argv[argc - 2], blockSize, floorY);
        const Replay replay = Replay::loadFromFile(argv[argc - 1]);
        Game game{level};

        playReplay(game, replay);

        const std::uint64_t tick = game.getState().tick;
        const Status status = game.getState().status;
        if (status == Status::Died) {
            std::cout << "Died";
        } else if (status == Status::Finished) {
            std::cout << "Finished";
        } else {
            std::cout << "Still playing";
        }
        std::cout << " at tick " << tick << " ("
                  << static_cast<double>(tick) * tickSeconds << " seconds)\n";

        // A saved attempt always ends on its very last tick. If this one
        // didn't, it was recorded on another level or the level has changed.
        if (status == Status::Playing || tick != replay.getTickCount()) {
            // cerr is like cout for errors, doesn't change how it looks in the terminal
            std::cerr << "This replay doesn't match the level: it is "
                      << replay.getTickCount() << " ticks long\n";
            return 1;
        }

        if (wantsBench) {
            runBenchmark(game, replay);
        }
    } catch (const std::exception& error) {
        std::cerr << "Simulation failed: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
