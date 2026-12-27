// Tests that play whole attempts, with no window (src/core/Game.cpp).
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "Constants.hpp"
#include "Game.hpp"

namespace {

// Where a cube on the floor has its top edge.
constexpr float playerYOnFloor = floorY - blockSize;

// Jumping once the level has scrolled this far clears a 1x1 object in
// column 10. The player starts 3.75 blocks in, so they're at 7.75 by then.
constexpr float jumpScroll = 4.0f * blockSize;

// Never jump at all, negative so never reached.
constexpr float noJump = -1.0f;

// Build a level from text. Each test uses its own file name, because
// tests can run at the same time.
Level makeLevel(const std::string& name, const std::string& text) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream(path) << text;
    return Level::loadFromFile(path, blockSize, floorY);
}

// Play until the attempt ends, jumping once at the given scroll position.
// The limit (about 40 seconds of play) stops a broken game from hanging the tests.
Status play(Game& game, float jumpAt) {
    bool jumped = (jumpAt == noJump); // If noJump, thinks that jump happened already
    for (int i = 0; i < 10000 && game.getState().status == Status::Playing; ++i) {
        const bool jumpNow = !jumped && game.getState().scrollX >= jumpAt;
        game.step(jumpNow);
        jumped = jumped || jumpNow;
    }
    return game.getState().status;
}

// Check that two games are in exactly the same state. This uses EXPECT_EQ on
// floats on purpose: "close enough" isn't good enough for replays.
void expectSameState(const Game& a, const Game& b) {
    EXPECT_EQ(a.getState().tick, b.getState().tick);
    EXPECT_EQ(a.getState().scrollX, b.getState().scrollX);
    EXPECT_EQ(a.getState().player.getY(), b.getState().player.getY());
    EXPECT_EQ(a.getState().player.getMode(), b.getState().player.getMode());
    EXPECT_EQ(a.getState().portalUsed, b.getState().portalUsed);
    EXPECT_EQ(a.getState().status, b.getState().status);
}

}  // namespace

// --- Dying and surviving --------------------------------------------------

// If you never jump, the first spike should kill you.
TEST(GameAttempt, DoingNothingHitsTheSpike) {
    const Level level = makeLevel("ceometry_game_spike.level", "spike 10 0 1 1\n");
    Game game{level};
    EXPECT_EQ(play(game, noJump), Status::Died);
}

// Same spike, but a well-timed jump should get you over it and to the end.
TEST(GameAttempt, JumpingClearsTheSpike) {
    const Level level = makeLevel("ceometry_game_jump.level", "spike 10 0 1 1\n");
    Game game{level};
    EXPECT_EQ(play(game, jumpScroll), Status::Finished);
}

// Running into the side of a block should kill you.
TEST(GameAttempt, RunningIntoABlockDies) {
    const Level level = makeLevel("ceometry_game_wall.level", "block 10 0 5 1\n");
    Game game{level};
    EXPECT_EQ(play(game, noJump), Status::Died);
}

// Jumping onto that same block should let you ride along the top of it,
// then drop off the end and finish.
TEST(GameAttempt, LandingOnABlockIsSafe) {
    const Level level = makeLevel("ceometry_game_land.level", "block 10 0 5 1\n");
    Game game{level};

    // Play for one second, which ends with the player still on the block.
    for (int i = 0; i < ticksPerSecond; ++i) {
        game.step(game.getState().scrollX >= jumpScroll &&
                  game.getState().scrollX < jumpScroll + 2.0f);
    }
    ASSERT_EQ(game.getState().status, Status::Playing);
    EXPECT_FLOAT_EQ(game.getState().player.getY(), playerYOnFloor - blockSize);

    EXPECT_EQ(play(game, noJump), Status::Finished);
}

// --- Finishing ------------------------------------------------------------

// With nothing in the way you should finish right when you reach the flag,
// not before it and not long after.
TEST(GameAttempt, EmptyLevelFinishesAtTheFlag) {
    const Level level = makeLevel("ceometry_game_empty.level", "");
    Game game{level};
    EXPECT_EQ(play(game, noJump), Status::Finished);

    const float playerPosition = playerX + game.getState().scrollX;
    const float onePhysicsStep = scrollSpeed * tickDt;
    EXPECT_GE(playerPosition, game.getFinishX());
    EXPECT_LE(playerPosition, game.getFinishX() + onePhysicsStep);
}

// --- Portals and the ship -------------------------------------------------

// Touching a ship portal should turn the cube into a ship.
TEST(GamePortal, PortalChangesTheMode) {
    const Level level = makeLevel("ceometry_game_portal.level", "portal_ship 10 0 1 3\n");
    Game game{level};
    EXPECT_EQ(game.getState().player.getMode(), PlayerMode::Cube);
    EXPECT_FALSE(game.getState().portalUsed.at(0));

    play(game, noJump);
    EXPECT_EQ(game.getState().player.getMode(), PlayerMode::Ship);
    EXPECT_TRUE(game.getState().portalUsed.at(0));
}

// A portal should only work once. Here a small cube portal sits inside a wide
// ship portal. You leave the small one while still touching the wide one, and
// the wide one shouldn't turn you back into a ship.
TEST(GamePortal, PortalWorksOnlyOnce) {
    const Level level = makeLevel("ceometry_game_portal_once.level",
        "portal_ship 10 0 10 3\n"
        "portal_cube 12 0 1 3\n");
    Game game{level};
    play(game, noJump);
    EXPECT_EQ(game.getState().player.getMode(), PlayerMode::Cube);
}

// Flying up into a block should hold the ship under it, not kill it.
TEST(GameShip, ShipSlidesAlongUnderABlock) {
    const Level level = makeLevel("ceometry_game_ceiling.level",
        "start ship\n"
        "block 4 3 20 1\n");
    Game game{level};

    // One second of holding: long enough to reach the block, but not its end.
    for (int i = 0; i < ticksPerSecond; ++i) {
        game.step(true);
    }
    EXPECT_EQ(game.getState().status, Status::Playing);
    EXPECT_FLOAT_EQ(game.getState().player.getY(), floorY - 3.0f * blockSize);
}

// --- Ending and restarting ------------------------------------------------

// Once you're dead the game should stay frozen, even if you keep pressing jump.
TEST(GameReset, NothingMovesAfterDying) {
    const Level level = makeLevel("ceometry_game_frozen.level", "spike 10 0 1 1\n");
    Game game{level};
    ASSERT_EQ(play(game, noJump), Status::Died);

    const GameState before = game.getState();
    for (int i = 0; i < 100; ++i) {
        EXPECT_EQ(game.step(true), Status::Died);
    }
    EXPECT_EQ(game.getState().tick, before.tick);
    EXPECT_EQ(game.getState().scrollX, before.scrollX);
    EXPECT_EQ(game.getState().player.getY(), before.player.getY());
}

// Resetting should be just like starting the level fresh. This level starts as
// a ship and turns you into a cube, so it also checks that the mode goes back.
TEST(GameReset, StartsOverFromTheBeginning) {
    const Level level = makeLevel("ceometry_game_reset.level",
        "start ship\n"
        "portal_cube 5 0 1 3\n"
        "spike 10 0 1 1\n");
    Game game{level};
    ASSERT_EQ(play(game, noJump), Status::Died);
    ASSERT_EQ(game.getState().player.getMode(), PlayerMode::Cube);

    game.reset();
    EXPECT_EQ(game.getState().status, Status::Playing);
    EXPECT_EQ(game.getState().tick, 0u);
    EXPECT_EQ(game.getState().player.getMode(), PlayerMode::Ship);

    const Game fresh{level};
    expectSameState(game, fresh);
}

// --- Same inputs, same result ---------------------------------------------

// Two games given the same button presses should match on every single tick.
// Replays and training an AI both depend on this.
TEST(GameDeterminism, SameInputsGiveTheSameResult) {
    const Level level = makeLevel("ceometry_game_same.level",
        "block 10 0 5 1\n"
        "portal_ship 20 0 1 5\n"
        "block 25 5 10 1\n");
    Game first{level};
    Game second{level};

    for (int i = 0; i < 1000; ++i) {
        const float scroll = first.getState().scrollX;
        bool jumpHeld;
        if (scroll < 10.0f * blockSize) {
            // Tap jump once to get onto the block.
            jumpHeld = scroll >= jumpScroll && scroll < jumpScroll + 2.0f;
        } else {
            // Hold for 30 ticks, release for 30, to fly the ship, over and over.
            jumpHeld = i % 60 < 30;
        }

        first.step(jumpHeld);
        second.step(jumpHeld);
        expectSameState(first, second);
        if (HasFailure()) return;  // If one check fails, immediately stop so it doesn't print a million of them
    }
    EXPECT_EQ(first.getState().status, Status::Finished);
    EXPECT_EQ(second.getState().status, Status::Finished);
}
