#pragma once

#include <SDL3/SDL.h>

#include "Game.hpp"
#include "Level.hpp"

// Draws the game. It only reads the Game and never changes it, so nothing
// in here can affect the rules.
class Renderer {
private:
    // Borrowed from main(), which creates and destroys it.
    SDL_Renderer* renderer;

    // One function per kind of thing on screen, used by drawFrame().
    void drawFloor();
    void drawBlock(const Block& block, float scrollX, bool showHitbox);
    void drawSpike(const Spike& spike, float scrollX, bool showHitbox);
    void drawPortal(const Portal& portal, float scrollX, bool activated);
    void drawFinishFlag(float finishX, float scrollX);
    void drawPlayer(const Game& game, float deathProgress);
    void drawModeLabel(PlayerMode mode);
    void drawFinishBanner();

public:
    explicit Renderer(SDL_Renderer* sdlRenderer);

    // Draw one whole frame and show it on screen.
    // deathProgress is how far along the death animation is, from 0 (start)
    // to 1 (end). It's ignored unless the player has died.
    void drawFrame(const Level& level, const Game& game,
                   float deathProgress, bool showHitboxes);
};
