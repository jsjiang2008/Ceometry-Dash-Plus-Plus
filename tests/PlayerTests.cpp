// Tests for Player physics (src/core/Player.cpp).
// Expected numbers come from the decompiled physics values documented there.
#include <gtest/gtest.h>

#include <algorithm>

#include "Player.hpp"

namespace {

    constexpr float dt = 1.0f / 240.0f;  // One physics step, same as the game
    constexpr float floorY = 500.0f;     // Same floor height as the game
    constexpr float size = 40.0f;        // One block, the player's size
    constexpr float farFloor = 1e6f;     // A floor the player never reaches

    // Player has no velocity getter, so measure speed as distance moved in one step.
    // Positive means moving down (y grows downward).
    float measureSpeed(Player& player, bool jumpHeld) {
        const float before = player.getY();
        player.update(dt, farFloor, jumpHeld);
        return (player.getY() - before) / dt;
    }

}  // namespace

// --- Cube ---------------------------------------------------------------

// If you don't press anything, the cube should just sit on the floor
// and not sink through it or drift up.
TEST(CubePhysics, StandingStillStaysOnTheFloor) {
    Player player{floorY - size, size};
    for (int i = 0; i < 240; ++i) {
        player.update(dt, floorY, false);
    }
    EXPECT_FLOAT_EQ(player.getY(), floorY - size);
}

// Makes sure a jump goes about as high as the original (~2.2 blocks).
// If someone changes gravity or jump strength, this catches it.
TEST(CubePhysics, JumpPeaksAtAboutTwoPointTwoBlocks) {
    Player player{floorY - size, size};
    float highestY = player.getY();

    player.update(dt, floorY, true);  // Jump on the first step
    for (int i = 0; i < 240; ++i) {   // One second without input
        player.update(dt, floorY, false);
        highestY = std::min(highestY, player.getY());  // Smaller y = higher up
    }

    const float peakBlocks = (floorY - size - highestY) / size;
    EXPECT_NEAR(peakBlocks, 2.216f, 0.01f);
}

// Checks how long a jump stays in the air. This matters a lot because
// level gaps and spike spacing are designed around this timing.
TEST(CubePhysics, JumpLandsAfterAboutPointFourFourSeconds) {
    Player player{floorY - size, size};
    player.update(dt, floorY, true);  // Jump

    int steps = 1;
    while (player.getY() < floorY - size && steps < 1000) {
        player.update(dt, floorY, false);
        ++steps;
    }

    EXPECT_NEAR(steps * dt, 0.438f, 0.005f);
}

// Holding the jump key should keep you bouncing, not just jump once
// and then stay stuck on the ground.
TEST(CubePhysics, HoldingJumpJumpsAgainOnLanding) {
    Player player{floorY - size, size};
    // Hold for 0.6 s: one full jump (~0.44 s) plus part of a second one.
    for (int i = 0; i < 144; ++i) {
        player.update(dt, floorY, true);
    }
    EXPECT_LT(player.getY(), floorY - size);  // In the air again, not on the floor
}

// Falling for a long time shouldn't make the cube go faster and faster
// forever. It should top out at the max fall speed.
TEST(CubePhysics, FallSpeedNeverExceedsLimit) {
    Player player{0.0f, size};
    for (int i = 0; i < 480; ++i) {  // Two seconds of falling
        player.update(dt, farFloor, false);
    }
    EXPECT_NEAR(measureSpeed(player, false), 1080.0f, 0.5f);
}

// --- Ship ---------------------------------------------------------------

// Holding up in the ship should speed you up, but only to a point.
TEST(ShipPhysics, RiseSpeedCapsAt576) {
    Player player{5000.0f, size};  // Far below the top-of-screen limit
    player.setMode(PlayerMode::Ship);
    for (int i = 0; i < 480; ++i) {
        player.update(dt, farFloor, true);
    }
    EXPECT_NEAR(-measureSpeed(player, true), 576.0f, 0.5f);  // Minus: upward
}

// Same idea going down: letting go makes the ship fall, but it
// shouldn't fall faster than its limit.
TEST(ShipPhysics, FallSpeedCapsAt460Point8) {
    Player player{0.0f, size};
    player.setMode(PlayerMode::Ship);
    for (int i = 0; i < 480; ++i) {
        player.update(dt, farFloor, false);
    }
    EXPECT_NEAR(measureSpeed(player, false), 460.8f, 0.5f);
}

// When the ship flies into a ceiling it should stop there and slide,
// not keep pushing up through the block.
TEST(ShipPhysics, HitCeilingStopsUpwardMovement) {
    Player player{5000.0f, size};
    player.setMode(PlayerMode::Ship);
    for (int i = 0; i < 60; ++i) {
        player.update(dt, farFloor, true);  // Build up upward speed
    }

    player.hitCeiling(4000.0f);
    EXPECT_FLOAT_EQ(player.getY(), 4000.0f);
    EXPECT_TRUE(player.isFalling());  // Upward speed was cancelled
}
