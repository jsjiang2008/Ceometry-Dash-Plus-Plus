// Tests for the collision checks (src/core/Collision.cpp).
// Rectangles are {x, y, width, height} in pixels; y grows downward.
#include <gtest/gtest.h>

#include <vector>

#include "Collision.hpp"

namespace {

// noScroll means the level hasn't scrolled, its at the beginning, so 0.0f
constexpr float noScroll = 0.0f;

// A 40x40 player whose bottom edge is at the given y.
Rect playerWithBottomAt(float bottom) {
    return {150.0f, bottom - 40.0f, 40.0f, 40.0f};
}

}  // namespace

// --- Landing --------------------------------------------------------------

// Falling through a block's top this step should land you right on it.
TEST(Landing, FallingOntoBlockLandsOnTop) {
    const std::vector<Block> blocks{{150.0f, 420.0f, 40.0f, 80.0f}};  // Top at y = 420
    const auto landingY = findLandingY(playerWithBottomAt(423.0f), 418.0f, blocks, noScroll);
    ASSERT_TRUE(landingY.has_value());
    EXPECT_FLOAT_EQ(*landingY, 420.0f);
}

// If you fall past two block tops in one step, you should land on the higher one.
TEST(Landing, PicksTheHighestTopCrossed) {
    const std::vector<Block> blocks{
        {150.0f, 420.0f, 40.0f, 80.0f},   // Top at 420
        {170.0f, 400.0f, 40.0f, 100.0f},  // Top at 400 (higher up)
    };
    const auto landingY = findLandingY(playerWithBottomAt(425.0f), 395.0f, blocks, noScroll);
    ASSERT_TRUE(landingY.has_value());
    EXPECT_FLOAT_EQ(*landingY, 400.0f);
}

// A block off to the side shouldn't catch you, even at the right height.
TEST(Landing, IgnoresBlocksThatDontLineUpSideways) {
    const std::vector<Block> blocks{{300.0f, 420.0f, 40.0f, 80.0f}};
    EXPECT_FALSE(findLandingY(playerWithBottomAt(423.0f), 418.0f, blocks, noScroll));
}

// If you were already below the top before this step, you're hitting the
// block's side, not landing on it.
TEST(Landing, NoLandingIfAlreadyBelowTheTop) {
    const std::vector<Block> blocks{{150.0f, 420.0f, 40.0f, 80.0f}};
    EXPECT_FALSE(findLandingY(playerWithBottomAt(440.0f), 430.0f, blocks, noScroll));
}

// Scrolling moves the blocks left, so a block further right should line up
// with the player once the level has scrolled.
TEST(Landing, AccountsForScrolling) {
    const std::vector<Block> blocks{{350.0f, 420.0f, 40.0f, 80.0f}};  // On screen at x = 150
    EXPECT_TRUE(findLandingY(playerWithBottomAt(423.0f), 418.0f, blocks, 200.0f));
}

// --- Ceilings -------------------------------------------------------------

// A ship flying up through a block's underside should stop at the bottom edge.
TEST(Ceiling, RisingIntoBlockFindsItsBottom) {
    const std::vector<Block> blocks{{150.0f, 260.0f, 40.0f, 40.0f}};  // Bottom at y = 300
    const Rect player{150.0f, 298.0f, 40.0f, 40.0f};                   // Top now at 298
    const auto ceilingY = findCeilingY(player, 302.0f, blocks, noScroll);
    ASSERT_TRUE(ceilingY.has_value());
    EXPECT_FLOAT_EQ(*ceilingY, 300.0f);
}

// Staying below the block the whole step shouldn't count as hitting it.
TEST(Ceiling, NoCeilingIfStillBelowTheBlock) {
    const std::vector<Block> blocks{{150.0f, 260.0f, 40.0f, 40.0f}};
    const Rect player{150.0f, 310.0f, 40.0f, 40.0f};
    EXPECT_FALSE(findCeilingY(player, 315.0f, blocks, noScroll));
}

// --- Crashing -------------------------------------------------------------

// Standing exactly on a block's top edge is safe. If this broke, every
// landing would instantly kill you.
TEST(Crash, StandingOnABlockIsNotACrash) {
    const std::vector<Block> blocks{{150.0f, 420.0f, 40.0f, 80.0f}};
    EXPECT_FALSE(hitsBlock(playerWithBottomAt(420.0f), blocks, noScroll));
}

// Being inside a block (running into its side) is a crash.
TEST(Crash, OverlappingABlockIsACrash) {
    const std::vector<Block> blocks{{170.0f, 420.0f, 40.0f, 80.0f}};
    EXPECT_TRUE(hitsBlock(playerWithBottomAt(500.0f), blocks, noScroll));
}

// --- Spikes ---------------------------------------------------------------

// Touching a spike's hitbox kills you.
TEST(Spikes, TouchingTheHitboxKills) {
    const std::vector<Spike> spikes{{150.0f, 460.0f, 40.0f, 40.0f}};
    EXPECT_TRUE(hitsSpike(playerWithBottomAt(500.0f), spikes, noScroll));
}

// The spike's hitbox is smaller than its picture, so brushing the edge of
// the triangle is safe.
TEST(Spikes, BrushingTheEdgeOfTheSpikeIsSafe) {
    const std::vector<Spike> spikes{{190.0f, 460.0f, 40.0f, 40.0f}};  // Picture starts where the player ends
    EXPECT_FALSE(hitsSpike(playerWithBottomAt(500.0f), spikes, noScroll));
}
