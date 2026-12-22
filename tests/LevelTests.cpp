// Tests for the level file loader (src/core/Level.cpp).
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "Constants.hpp"  // blockSize and floorY: the same values the game uses
#include "Level.hpp"

namespace {

// Write text to a file in the system's temp folder and return its path.
std::filesystem::path writeLevel(const std::string& name, const std::string& text) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream(path) << text;
    return path;
}

Level load(const std::string& name, const std::string& text) {
    return Level::loadFromFile(writeLevel(name, text), blockSize, floorY);
}

// Load a level that should fail and return the error message.
std::string loadError(const std::string& name, const std::string& text) {
    try {
        load(name, text);
    } catch (const std::runtime_error& error) {
        return error.what();
    }
    return "";  // No error: the test that called this will fail
}

}  // namespace

// --- Starting mode --------------------------------------------------------

// A level with no start line should start you as a cube, so old
// level files keep working without changes.
TEST(LevelLoading, DefaultsToCubeMode) {
    const Level level = load("ceometry_cube.level", "spike 5 0 1 1\n");
    EXPECT_EQ(level.getStartingMode(), PlayerMode::Cube);
}

// Writing "start ship" at the top should actually start you in the ship.
TEST(LevelLoading, StartShipLineSetsShipMode) {
    const Level level = load("ceometry_ship.level", "start ship\n");
    EXPECT_EQ(level.getStartingMode(), PlayerMode::Ship);
}

// --- Objects and coordinates ----------------------------------------------

// Level files use grid cells, but the game uses pixels. This makes sure
// a block ends up in the right spot and at the right size on screen.
TEST(LevelLoading, ConvertsGridCellsToPixels) {
    const Level level = load("ceometry_block.level", "block 10 0 1 2\n");
    ASSERT_EQ(level.getBlocks().size(), 1u);  // Stop here if there's no block to check

    const Rect rect = level.getBlocks()[0].getVisualRect(0.0f);
    EXPECT_FLOAT_EQ(rect.x, 400.0f);  // Column 10 * 40
    EXPECT_FLOAT_EQ(rect.y, 420.0f);  // 500 - (row 0 + height 2) * 40
    EXPECT_FLOAT_EQ(rect.w, 40.0f);
    EXPECT_FLOAT_EQ(rect.h, 80.0f);
}

// Blocks, spikes and portals should each go into their own list,
// so a spike doesn't accidentally get treated like a block.
TEST(LevelLoading, SortsObjectsByType) {
    const Level level = load("ceometry_mixed.level",
                             "block 1 0 1 1\n"
                             "spike 2 0 1 1\n"
                             "spike 3 0 1 1\n"
                             "portal_ship 4 0 1 3\n");
    EXPECT_EQ(level.getBlocks().size(), 1u);
    EXPECT_EQ(level.getSpikes().size(), 2u);
    ASSERT_EQ(level.getPortals().size(), 1u);
    EXPECT_EQ(level.getPortals()[0].getTargetMode(), PlayerMode::Ship);
}

// Comments and empty lines are just for people reading the file,
// so the loader should skip them instead of erroring.
TEST(LevelLoading, IgnoresCommentsAndBlankLines) {
    const Level level = load("ceometry_comments.level",
                             "# A comment line\n"
                             "\n"
                             "spike 5 0 1 1  # A comment after an object\n");
    EXPECT_EQ(level.getSpikes().size(), 1u);
}

// --- Errors ---------------------------------------------------------------

// Two start lines don't make sense, so this should fail, and the error
// should tell you which line the problem is on.
TEST(LevelLoading, RejectsSecondStartLineWithLineNumber) {
    const std::string error = loadError("ceometry_dup.level", "start ship\nstart cube\n");
    EXPECT_NE(error.find(":2:"), std::string::npos) << "Error was: " << error;
    EXPECT_NE(error.find("Only one start line"), std::string::npos) << "Error was: " << error;
}

// Only cube and ship exist right now, so any other mode is a mistake.
TEST(LevelLoading, RejectsUnknownStartMode) {
    EXPECT_THROW(load("ceometry_ufo.level", "start ufo\n"), std::runtime_error);
}

// A typo or an object the game doesn't have yet (like a coin) should
// give an error pointing at that line, not get silently skipped.
TEST(LevelLoading, RejectsUnknownObjectType) {
    const std::string error = loadError("ceometry_coin.level", "spike 1 0 1 1\ncoin 5 0 1 1\n");
    EXPECT_NE(error.find(":2:"), std::string::npos) << "Error was: " << error;
}

// Every object needs all four numbers. If one is missing, fail
// instead of guessing.
TEST(LevelLoading, RejectsMissingNumbers) {
    EXPECT_THROW(load("ceometry_short.level", "block 1 0 1\n"), std::runtime_error);
}

// Objects can't be placed before the start of the level or below
// the floor, so negative positions should be rejected.
TEST(LevelLoading, RejectsNegativeCoordinates) {
    EXPECT_THROW(load("ceometry_negative.level", "spike -1 0 1 1\n"), std::runtime_error);
}

// If the file path is wrong, the game should give a clear error
// instead of loading an empty level.
TEST(LevelLoading, RejectsMissingFile) {
    EXPECT_THROW(Level::loadFromFile("does/not/exist.level", blockSize, floorY),
                 std::runtime_error);
}
