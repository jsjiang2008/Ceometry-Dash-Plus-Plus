// Tests for what the AI sees (src/core/Observation.cpp).
// The order of the numbers is explained in Observation.hpp.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "Constants.hpp"
#include "Game.hpp"
#include "Observation.hpp"
#include "Replay.hpp"

namespace {

// Where each number about an object is.
constexpr std::size_t isBlock = 0;
constexpr std::size_t isSpike = 1;
constexpr std::size_t isCubePortal = 2;
constexpr std::size_t isShipPortal = 3;
constexpr std::size_t startDistance = 4;
constexpr std::size_t endDistance = 5;
constexpr std::size_t bottomHeight = 6;
constexpr std::size_t tallness = 7;

// Get one number about one object from the AI's list.
//   object: which object (0 is the nearest)
//   value:  which of its 8 numbers, like isBlock or startDistance
// It skips the player's 4 numbers, then 8 for each object before this one.
// Example: startDistance (4) of object 1 is at 4 + 1 * 8 + 4 = place 16.
float objectValue(const Observation& seen, std::size_t object, std::size_t value) {
    return seen[playerValues + object * valuesPerObject + value];
}

// Is this place in the list unused?
bool isEmpty(const Observation& seen, std::size_t object) {
    return objectValue(seen, object, isBlock) == 0.0f &&
           objectValue(seen, object, isSpike) == 0.0f &&
           objectValue(seen, object, isCubePortal) == 0.0f &&
           objectValue(seen, object, isShipPortal) == 0.0f;
}

// Make a small level for a test by writing the text to a file and loading it.
Level makeLevel(const std::string& name, const std::string& text) {
    const auto path = std::filesystem::temp_directory_path() / name;  // a file in the temp folder
    std::ofstream(path) << text;                                      // write the level text to it
    return Level::loadFromFile(path, blockSize, floorY);              // load it like a normal level
}

// Run the game for this many ticks, holding jump the whole time or not at all.
void stepMany(Game& game, int ticks, bool jumpHeld) {
    for (int i = 0; i < ticks; ++i) {
        game.step(jumpHeld);
    }
}

}  // namespace

// --- The player -----------------------------------------------------------

// At the start you're a cube standing still on the floor.
TEST(ObservePlayer, StartsStandingOnTheFloor) {
    const Level level = makeLevel("ceometry_see_start.level", "");
    const Game game{level};
    const Observation seen = observe(game);
    EXPECT_FLOAT_EQ(seen[0], 0.0f);  // Height
    EXPECT_FLOAT_EQ(seen[1], 0.0f);  // Speed
    EXPECT_FLOAT_EQ(seen[2], 1.0f);  // On the ground
    EXPECT_FLOAT_EQ(seen[3], 0.0f);  // Cube
}

// Going up should be positive and falling negative. It's the opposite of the
// game's own y, so it would be easy to get backwards.
TEST(ObservePlayer, JumpingGoesUpThenDown) {
    const Level level = makeLevel("ceometry_see_jump.level", "");
    Game game{level};

    game.step(true);  // Jump
    Observation seen = observe(game);
    EXPECT_GT(seen[0], 0.0f);  // Above the ground
    EXPECT_GT(seen[1], 0.0f);  // Moving up
    EXPECT_FLOAT_EQ(seen[2], 0.0f);  // In the air

    stepMany(game, 80, false);  // Past the top of the jump, not landed yet
    seen = observe(game);
    EXPECT_GT(seen[0], 0.0f);  // Still above the ground
    EXPECT_LT(seen[1], 0.0f);  // Moving down
}

// The AI needs to know it's a ship, because the controls are different.
TEST(ObservePlayer, ShowsShipMode) {
    const Level level = makeLevel("ceometry_see_ship.level", "start ship\n");
    const Game game{level};
    EXPECT_FLOAT_EQ(observe(game)[3], 1.0f);  // Checks if it is ship gamemode
}

// --- Objects --------------------------------------------------------------

// Check every number for one block, worked out by hand.
TEST(ObserveObjects, DescribesABlock) {
    const Level level = makeLevel("ceometry_see_block.level", "block 10 2 3 1\n");
    const Game game{level};
    const Observation seen = observe(game);

    // For nearest object:
    EXPECT_FLOAT_EQ(objectValue(seen, 0, isBlock), 1.0f);  // It's a block
    EXPECT_FLOAT_EQ(objectValue(seen, 0, isSpike), 0.0f);  // Not a spike
    // Starts at x = 400 and ends at 520. The player's right edge is at 190.
    EXPECT_FLOAT_EQ(objectValue(seen, 0, startDistance), 210.0f / 800.0f);  // Left edge of block is 210 pixels away
    EXPECT_FLOAT_EQ(objectValue(seen, 0, endDistance), 330.0f / 800.0f);  // Right edge of block is 330 pixels away
    // Row 2 is 80 pixels up, and it's 40 tall. The screen is 500 above the floor.
    EXPECT_FLOAT_EQ(objectValue(seen, 0, bottomHeight), 80.0f / 500.0f);  // Bottom is 80 pixels above the floor
    EXPECT_FLOAT_EQ(objectValue(seen, 0, tallness), 40.0f / 500.0f);  // 40 pixels tall
}

// The nearest object should always come first, whatever order the level file
// uses. This also checks that every type turns on the right number.
TEST(ObserveObjects, ListsTheNearestFirst) {
    const Level level = makeLevel("ceometry_see_order.level",
        "portal_ship 16 0 1 3\n"
        "spike 12 0 1 1\n"
        "portal_cube 14 0 1 3\n"
        "block 10 0 1 1\n");
    const Game game{level};
    const Observation seen = observe(game);
    EXPECT_FLOAT_EQ(objectValue(seen, 0, isBlock), 1.0f);       // Nearest is the block (column 10)
    EXPECT_FLOAT_EQ(objectValue(seen, 1, isSpike), 1.0f);       // 2nd is the spike (column 12)
    EXPECT_FLOAT_EQ(objectValue(seen, 2, isCubePortal), 1.0f);  // 3rd is the cube portal (column 14)
    EXPECT_FLOAT_EQ(objectValue(seen, 3, isShipPortal), 1.0f);  // 4th is the ship portal (column 16)
}

// With more objects than places, only the nearest ones should be listed.
TEST(ObserveObjects, KeepsOnlyTheNearestOnes) {
    // Write 13 blocks (5 more than the AI can see), one per column from column 5:
    // "block 5 0 1 1", "block 6 0 1 1", ... up to "block 17 0 1 1"
    std::string text;
    for (std::size_t i = 0; i < observedObjects + 5; ++i) {
        text += "block " + std::to_string(5 + i) + " 0 1 1\n";
    }
    const Level level = makeLevel("ceometry_see_many.level", text);
    const Game game{level};
    const Observation seen = observe(game);

    // The last place should hold the 8th block, which is in column 12
    // Check for distance from player to left edge of this block
    const float expected = (12.0f * blockSize - 190.0f) / 800.0f;
    EXPECT_FLOAT_EQ(objectValue(seen, observedObjects - 1, startDistance), expected);
}

// Unused places should look far away, not like something touching you.
TEST(ObserveObjects, EmptyPlacesLookFarAway) {
    const Level level = makeLevel("ceometry_see_empty.level", "spike 10 0 1 1\n");
    const Game game{level};
    const Observation seen = observe(game);
    EXPECT_FALSE(isEmpty(seen, 0));
    for (std::size_t i = 1; i < observedObjects; ++i) {
        EXPECT_TRUE(isEmpty(seen, i));
        EXPECT_FLOAT_EQ(objectValue(seen, i, startDistance), 1.0f);
        EXPECT_FLOAT_EQ(objectValue(seen, i, endDistance), 1.0f);
    }
}

// A block should stay listed while it's under you, and go away once you've
// passed all of it. This one is up high, so you just run underneath.
TEST(ObserveObjects, ForgetsObjectsYouHavePassed) {
    const Level level = makeLevel("ceometry_see_passed.level", "block 5 5 2 1\n");
    Game game{level};

    stepMany(game, 40, false);  // Scrolled about 69 pixels: now below the block
    Observation seen = observe(game);
    EXPECT_FLOAT_EQ(objectValue(seen, 0, isBlock), 1.0f);
    EXPECT_LT(objectValue(seen, 0, startDistance), 0.0f);
    EXPECT_GT(objectValue(seen, 0, endDistance), 0.0f);

    stepMany(game, 60, false);  // About 173 pixels: past it
    EXPECT_TRUE(isEmpty(observe(game), 0));
}

// A used portal does nothing, so the AI shouldn't see it anymore, even while
// you're still inside it.
TEST(ObserveObjects, HidesUsedPortals) {
    const Level level = makeLevel("ceometry_see_portal.level", "portal_ship 5 0 10 3\n");
    Game game{level};
    EXPECT_FLOAT_EQ(objectValue(observe(game), 0, isShipPortal), 1.0f);

    stepMany(game, 20, false);
    ASSERT_TRUE(game.getState().portalUsed.at(0));
    EXPECT_TRUE(isEmpty(observe(game), 0));
}

// You should be able to see the end of a very long roof coming, even if the
// roof started far behind you.
TEST(ObserveObjects, SeesTheEndOfALongRoof) {
    const Level level = makeLevel("ceometry_see_roof.level", "block 0 10 100 1\n");
    Game game{level};
    EXPECT_FLOAT_EQ(objectValue(observe(game), 0, endDistance), 1.0f);  // Too far to tell

    // Stop with the end 10 blocks away, which is half of 20
    while (100.0f * blockSize - game.getState().scrollX - 190.0f > 10.0f * blockSize) {
        ASSERT_EQ(game.step(false), Status::Playing);
    }
    const Observation seen = observe(game);
    EXPECT_FLOAT_EQ(objectValue(seen, 0, startDistance), -1.0f);
    EXPECT_NEAR(objectValue(seen, 0, endDistance), 0.5f, 0.01f);
}

// --- The whole list -------------------------------------------------------

// Every number should stay between -1 and 1 for a whole real run, through both
// modes. The AI's side will rely on that.
TEST(ObserveRange, StaysBetweenMinusOneAndOne) {
    const std::filesystem::path folder = TEST_DATA_DIR;
    const Level level = Level::loadFromFile(folder / "skyline_sprint.level", blockSize, floorY);
    const Replay replay = Replay::loadFromFile(folder / "skyline_sprint_win.replay");
    Game game{level};

    while (game.getState().status == Status::Playing) {
        for (const float value : observe(game)) {
            ASSERT_GE(value, -1.0f) << "at tick " << game.getState().tick;
            ASSERT_LE(value, 1.0f) << "at tick " << game.getState().tick;
        }
        game.step(replay.jumpHeldAt(game.getState().tick));
    }
}
