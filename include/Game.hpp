#pragma once

#include "GameState.hpp"
#include "Level.hpp"

// Runs the rules of the game, one tick at a time, without a window.
// Anything can drive it: the real game, a test, or later an AI.
class Game {
private:
    // The level is shared, not copied, so it must outlive the Game.
    const Level& level;

    // Reaching this x position in the level finishes it.
    float finishX;

    GameState state;

public:
    explicit Game(const Level& gameLevel);

    // Don't compile Game{Level::loadFromFile(...)}: that temporary level would
    // be gone right after, leaving the Game with a broken reference.
    explicit Game(Level&&) = delete;

    // Start a new attempt from the beginning of the level.
    void reset();

    // Advance the game by one tick (1/240 s) and say how the attempt is going.
    // Does nothing once the attempt is over, until reset() is called.
    Status step(bool jumpHeld);

    // Read-only access, for drawing and tests.
    const GameState& getState() const {
        return state;
    }

    const Level& getLevel() const {
        return level;
    }

    float getFinishX() const {
        return finishX;
    }

    // The player's square on screen, also used as its hitbox.
    Rect getPlayerRect() const {
        return {playerX, state.player.getY(), blockSize, blockSize};
    }
};
