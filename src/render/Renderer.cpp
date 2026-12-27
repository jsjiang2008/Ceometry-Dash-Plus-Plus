#include "Renderer.hpp"

#include <algorithm>
#include <cstddef>

#include "Constants.hpp"
#include "Rect.hpp"

namespace {

// SDL can only draw its own rectangle type, so convert ours.
SDL_FRect toSDL(const Rect& r) {
    return {r.x, r.y, r.w, r.h};
}

}  // namespace

Renderer::Renderer(SDL_Renderer* sdlRenderer)
    : renderer{sdlRenderer} {
}

// Things drawn later cover things drawn earlier, so the order matters:
// background first, then the floor, then the level, then the player, then text on top.
void Renderer::drawFrame(const Level& level, const Game& game,
                         float deathProgress, bool showHitboxes) {
    const GameState& state = game.getState();
    const float scrollX = state.scrollX;

    // Wipe the last frame away by filling the screen with dark blue
    // Color values are red, green, blue, alpha
    // 255 alpha is fully solid, no transparency
    SDL_SetRenderDrawColor(renderer, 20, 25, 40, 255);
    SDL_RenderClear(renderer);

    drawFloor();

    for (const Spike& spike : level.getSpikes()) {
        drawSpike(spike, scrollX, showHitboxes);
    }

    for (const Block& block : level.getBlocks()) {
        drawBlock(block, scrollX, showHitboxes);
    }

    const auto& portals = level.getPortals();
    for (std::size_t i = 0; i < portals.size(); ++i) {
        drawPortal(portals[i], scrollX, state.portalUsed[i]);
    }

    drawFinishFlag(game.getFinishX(), scrollX);
    drawPlayer(game, deathProgress);
    drawModeLabel(state.player.getMode());

    if (state.status == Status::Finished) {
        drawFinishBanner();
    }

    // Show the completed frame
    SDL_RenderPresent(renderer);
}

void Renderer::drawFloor() {
    // Draw the floor gray
    // The parameters are as follows {distance from left of screen, distance from top of screen, width, height}
    const SDL_FRect floorRect{0.0f, floorY, 800.0f, 100.0f};
    SDL_SetRenderDrawColor(renderer, 90, 95, 110, 255);
    SDL_RenderFillRect(renderer, &floorRect);
}

void Renderer::drawBlock(const Block& block, float scrollX, bool showHitbox) {
    const SDL_FRect rect = toSDL(block.getVisualRect(scrollX));

    // Draw a blue block with a white border.
    SDL_SetRenderDrawColor(renderer, 60, 100, 150, 255);
    SDL_RenderFillRect(renderer, &rect);

    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderRect(renderer, &rect);

    if (showHitbox) {
        const SDL_FRect box = toSDL(block.getHitbox(scrollX));
        // Green hitbox: solid, but safe to land on. It covers the white border.
        SDL_SetRenderDrawColor(renderer, 0, 255, 0, 255);
        SDL_RenderRect(renderer, &box);
    }
}

void Renderer::drawSpike(const Spike& spike, float scrollX, bool showHitbox) {
    const SDL_FRect rect = toSDL(spike.getVisualRect(scrollX));

    // Bottom left, tip, bottom right, bottom left to form a spike
    const SDL_FPoint points[]{
        {rect.x,                rect.y + rect.h},
        {rect.x + rect.w * 0.5f, rect.y},
        {rect.x + rect.w,        rect.y + rect.h},
        {rect.x,                rect.y + rect.h}
    };

    // Draw lines from the points to each other
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderLines(renderer, points, 4);

    if (showHitbox) {
        const SDL_FRect box = toSDL(spike.getHitbox(scrollX));
        // Red hitbox: touching it kills you
        SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
        SDL_RenderRect(renderer, &box);
    }
}

void Renderer::drawPortal(const Portal& portal, float scrollX, bool activated) {
    const SDL_FRect rect = toSDL(portal.getVisualRect(scrollX));

    // Green gates select cube mode; blue gates select ship mode.
    SDL_Color color = portal.getTargetMode() == PlayerMode::Cube
        ? SDL_Color{80, 220, 120, 255}
        : SDL_Color{80, 180, 255, 255};
    if (activated) {
        color = SDL_Color{90, 95, 110, 255}; // Used gates stay dim until restart.
    }
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderRect(renderer, &rect);

    // A second outline makes the portal look different from a solid block.
    const SDL_FRect inner{
        rect.x + rect.w * 0.12f, rect.y + rect.h * 0.02f,
        rect.w * 0.76f, rect.h * 0.96f
    };
    SDL_RenderRect(renderer, &inner);
    SDL_RenderDebugText(renderer, rect.x + rect.w * 0.5f - 16.0f, rect.y + 8.0f,
                        portal.getTargetMode() == PlayerMode::Cube ? "CUBE" : "SHIP");
}

void Renderer::drawFinishFlag(float finishX, float scrollX) {
    // Green flag marks the end of the clear runout.
    const SDL_FRect finishPole{finishX - scrollX, floorY - 160.0f, 4.0f, 160.0f};
    const SDL_FRect finishFlag{finishPole.x + finishPole.w, finishPole.y, 44.0f, 24.0f};
    SDL_SetRenderDrawColor(renderer, 60, 220, 120, 255);
    SDL_RenderFillRect(renderer, &finishPole);
    SDL_RenderFillRect(renderer, &finishFlag);
}

void Renderer::drawPlayer(const Game& game, float deathProgress) {
    const Rect playerRect = game.getPlayerRect();

    // Animate a copy so the player's position and hitbox stay unchanged.
    SDL_FRect drawRect = toSDL(playerRect);
    Uint8 alpha = 255;

    if (game.getState().status == Status::Died) {
        // Animation progress: 0 is the start, 1 is the end; clamp keeps it in range.
        const float progress = std::clamp(deathProgress, 0.0f, 1.0f);

        // Grow from the original size toward three times its width and height.
        const float scale = 1.0f + progress * 2.0f;
        drawRect.w = playerRect.w * scale;
        drawRect.h = playerRect.h * scale;

        // Move the top-left corner so the growing rectangle stays centered.
        drawRect.x -= (drawRect.w - playerRect.w) / 2.0f;
        drawRect.y -= (drawRect.h - playerRect.h) / 2.0f;

        // Fade alpha from 255 (solid) toward 0 (invisible).
        alpha = static_cast<Uint8>(255.0f * (1.0f - progress));
    }

    // Blending makes alpha control how much of the background shows through.
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 255, 210, 50, alpha);
    SDL_RenderFillRect(renderer, &drawRect);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE); // Restore normal drawing.
}

void Renderer::drawModeLabel(PlayerMode mode) {
    // Both modes use a square for now, so show which controls are active.
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDebugText(renderer, 10.0f, 10.0f,
                        mode == PlayerMode::Cube ? "Mode: CUBE" : "Mode: SHIP");
}

void Renderer::drawFinishBanner() {
    const SDL_FRect panel{180.0f, 210.0f, 440.0f, 120.0f};
    SDL_SetRenderDrawColor(renderer, 20, 25, 40, 255);
    SDL_RenderFillRect(renderer, &panel);
    SDL_SetRenderDrawColor(renderer, 60, 220, 120, 255);
    SDL_RenderRect(renderer, &panel);

    // SDL's built-in font is sufficient for this prototype's banner.
    SDL_SetRenderScale(renderer, 2.0f, 2.0f);
    SDL_RenderDebugText(renderer, 140.0f, 120.0f, "LEVEL COMPLETE!");
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDebugText(renderer, 128.0f, 140.0f, "Press R to restart");
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);
}
