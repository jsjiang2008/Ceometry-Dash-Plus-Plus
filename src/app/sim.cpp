// ceometry-sim: plays a replay with no window and prints how it ended.
// It runs the same rules as the real game, just without drawing or waiting.
#include <cstddef>
#include <exception>
#include <iostream>
#include <string_view>

#include "Constants.hpp"
#include "Game.hpp"
#include "Level.hpp"
#include "Replay.hpp"

// Returns 0 if the replay worked, or 1 if something was wrong. Scripts and
// CI can check that number without reading the text.
int main(int argc, char* argv[]) {
    const bool wantsHelp = argc == 2 && std::string_view(argv[1]) == "--help";

    // argc also counts the program's own name, so two files makes 3
    if (argc != 3) {
        std::cout << "Type the following command to play a replay: "
                     "./build/ceometry-sim path/to/level-name.level path/to/replay-number.replay\n";
        return wantsHelp ? 0 : 1;
    }

    try {
        const Level level = Level::loadFromFile(argv[1], blockSize, floorY);
        const Replay replay = Replay::loadFromFile(argv[2]);
        Game game{level};

        // Same as the real game's loop, but the jumps come from the file.
        // Stop when the attempt ends or the replay runs out.
        std::size_t tick = 0;
        while (tick < replay.getTickCount() &&
               game.getState().status == Status::Playing) {
            game.step(replay.jumpHeldAt(tick));
            ++tick;
        }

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
    } catch (const std::exception& error) {
        std::cerr << "Simulation failed: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
