// Tests for recording, saving and loading replays (src/core/Replay.cpp).
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Constants.hpp"
#include "Game.hpp"
#include "Replay.hpp"

namespace {

std::filesystem::path tempFile(const std::string& name) {
    return std::filesystem::temp_directory_path() / name;
}

std::filesystem::path writeFile(const std::string& name, const std::string& text) {
    const auto path = tempFile(name);
    std::ofstream(path) << text;
    return path;
}

std::string readFile(const std::filesystem::path& path) {
    std::ostringstream text;
    text << std::ifstream(path).rdbuf(); // rdbuf(): stands for "read buffer", gets the stream's buffer
    return text.str();
}

// Make a replay from text like "..##.", where # means jump was held.
Replay makeReplay(const std::string& pattern) {
    Replay replay;
    for (const char c : pattern) {
        replay.record(c == '#');
    }
    return replay;
}

// The opposite: turn a replay back into text, so tests can compare them.
std::string toPattern(const Replay& replay) {
    std::string pattern;
    for (std::size_t tick = 0; tick < replay.getTickCount(); ++tick) {
        pattern += replay.jumpHeldAt(tick) ? '#' : '.';
    }
    return pattern;
}

}  // namespace

// --- Recording ------------------------------------------------------------

// What you record should be exactly what you get back, tick by tick.
TEST(ReplayRecording, RemembersEveryTick) {
    EXPECT_EQ(toPattern(makeReplay("..##.#")), "..##.#");
}

// Asking about a tick after the recording ended should just mean "not held",
// not crash.
TEST(ReplayRecording, NothingIsHeldAfterTheEnd) {
    const Replay replay = makeReplay("##");
    EXPECT_FALSE(replay.jumpHeldAt(2));
    EXPECT_FALSE(replay.jumpHeldAt(1000000));
}

// Clearing should leave nothing behind from the last attempt.
TEST(ReplayRecording, ClearForgetsEverything) {
    Replay replay = makeReplay("###");
    replay.clear();
    EXPECT_EQ(replay.getTickCount(), 0u);
    EXPECT_FALSE(replay.jumpHeldAt(0));
}

// --- Saving and loading ---------------------------------------------------

// Checks the exact text of the file, so we don't change the format by
// accident and break old replays.
TEST(ReplayFile, WritesTheExpectedText) {
    const auto path = tempFile("ceometry_replay_text.replay");
    makeReplay("..###..#.").saveToFile(path);
    EXPECT_EQ(readFile(path),
              "ceometry-replay v1\n"
              "ticks 9\n"
              "2 3\n"
              "7 1\n");
}

// Saving and loading should give back the same replay. The patterns cover
// presses at the very start and very end, and a replay with nothing in it.
TEST(ReplayFile, LoadingGivesBackWhatWasSaved) {
    const auto path = tempFile("ceometry_replay_roundtrip.replay");
    for (const std::string pattern : {"", ".", "#", "....", "####", "#..#", ".##.#.", "#.#.#.#"}) {
        makeReplay(pattern).saveToFile(path);
        EXPECT_EQ(toPattern(Replay::loadFromFile(path)), pattern);
    }
}

// A broken file should be refused with an error, not half loaded.
TEST(ReplayFile, RejectsBrokenFiles) {
    const std::string start = "ceometry-replay v1\nticks 10\n";
    const std::string badFiles[] = {
        "",                                                 // Empty file
        "ceometry-replay v2\nticks 10\n",                   // Version we don't know
        "ceometry-replay v1\n",                             // No tick count
        "ceometry-replay v1\nticks -5\n",                   // Negative length
        "ceometry-replay v1\nticks 999999999999\n",         // Far too long
        "ceometry-replay v1\nticks 10 20\n",                // Extra number
        start + "fly 2 3\n",                                // Word where a number should be
        start + "2\n",                                      // Missing number
        start + "2 3 4\n",                                  // Extra number
        start + "-1 3\n",                                   // Starts before tick 0
        start + "2 0\n",                                    // Zero ticks long
        start + "8 3\n",                                    // Goes past the end
        start + "2 9223372036854775807\n",                  // Huge length
        start + "5 2\n6 1\n",                               // Overlapping
        start + "5 2\n1 1\n",                               // Out of order
    };
    for (const std::string& text : badFiles) {
        const auto path = writeFile("ceometry_replay_broken.replay", text);
        // Print which file only if the check fails
        EXPECT_THROW(Replay::loadFromFile(path), std::runtime_error) << "File was:\n" << text; 
    }
}

// A file that isn't there, or a folder that doesn't exist, should give an
// error instead of silently doing nothing.
TEST(ReplayFile, ReportsPathsItCannotOpen) {
    const auto path = tempFile("ceometry_no_such_folder") / "run.replay";
    EXPECT_THROW(Replay::loadFromFile(path), std::runtime_error);
    EXPECT_THROW(makeReplay("#").saveToFile(path), std::runtime_error);
}

// --- Playing a replay back ------------------------------------------------

// The whole point of replays: record a run, save it, load it, and the same
// run should happen again on every tick.
TEST(ReplayPlayback, RepeatsTheSameRun) {
    const auto levelPath = writeFile("ceometry_replay_run.level",
        "spike 10 0 1 1\n"
        "portal_ship 20 0 1 5\n");
    const Level level = Level::loadFromFile(levelPath, blockSize, floorY);

    // Play once: jump over the spike, then tap on and off to fly the ship.
    Game original{level};
    Replay recording;
    std::vector<float> heights;
    for (int i = 0; i < 10000 && original.getState().status == Status::Playing; ++i) {
        const float scroll = original.getState().scrollX;
        bool jumpHeld;
        // Decide what the player does based on how far they are into the level.
        if (scroll < 10.0f * blockSize) {
            // Hold jump for one block of scrolling to get over the spike.
            jumpHeld = scroll >= 4.0f * blockSize && scroll < 5.0f * blockSize;
        } else {
            // Hold for 30 ticks, release for 30, to fly the ship, over and over.
            jumpHeld = i % 60 < 30;
        }
        recording.record(jumpHeld);
        original.step(jumpHeld);
        heights.push_back(original.getState().player.getY());
    }
    ASSERT_EQ(original.getState().status, Status::Finished);

    const auto replayPath = tempFile("ceometry_replay_run.replay");
    recording.saveToFile(replayPath);
    // Check the replay has same number of ticks as the run.
    const Replay loaded = Replay::loadFromFile(replayPath);
    ASSERT_EQ(loaded.getTickCount(), original.getState().tick);

    // Play it back on a new game.
    Game again{level};
    // Check if the player heights are equal on both original and replay
    for (const float height : heights) {
        again.step(loaded.jumpHeldAt(again.getState().tick));
        ASSERT_EQ(again.getState().player.getY(), height);  // Exact on purpose
    }
    EXPECT_EQ(again.getState().status, Status::Finished);
    EXPECT_EQ(again.getState().tick, original.getState().tick);
}

// --- Real recorded runs ---------------------------------------------------

namespace {

// Play a saved run from tests/data/ and check that it goes the way it did
// when it was recorded. The average height (y, in pixels) catches small physics
// changes that make the player move differently but still reach the same ending.
void expectSameRun(const std::string& replayName, Status ending, double averageY) {
    // CMake fills in TEST_DATA_DIR with the full path to tests/data/
    const std::filesystem::path folder = TEST_DATA_DIR;
    const Level level = Level::loadFromFile(folder / "skyline_sprint.level", blockSize, floorY);
    const Replay replay = Replay::loadFromFile(folder / replayName);

    Game game{level};
    double totalY = 0.0;
    while (game.getState().status == Status::Playing &&
           game.getState().tick < replay.getTickCount()) {
        game.step(replay.jumpHeldAt(game.getState().tick));
        totalY += game.getState().player.getY();
    }
    EXPECT_EQ(game.getState().status, ending);
    EXPECT_EQ(game.getState().tick, replay.getTickCount());
    EXPECT_NEAR(totalY / static_cast<double>(game.getState().tick), averageY, 0.01);
}

}  // namespace

// A real winning run through a whole level, as both cube and ship. If this
// fails after a change, the game plays differently than it did before. If you
// changed the physics on purpose, record new runs and update the numbers.
TEST(RecordedRun, WinningRunStillFinishes) {
    expectSameRun("skyline_sprint_win.replay", Status::Finished, 372.796);
}

// A real run that died partway. It should still die at the same moment.
TEST(RecordedRun, LosingRunStillDiesOnTheSameTick) {
    expectSameRun("skyline_sprint_death.replay", Status::Died, 420.176);
}
