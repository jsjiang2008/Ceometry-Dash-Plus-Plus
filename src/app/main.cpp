#include <SDL3/SDL.h>
#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include "Constants.hpp"
#include "Game.hpp"
#include "Level.hpp"
#include "Rect.hpp"

// --- Drawing ------------------------------------------------------------------
// The game objects only store positions now, so drawing them happens here.
// "static" means only this file uses these functions.

// SDL can only draw its own rectangle type, so convert ours.
static SDL_FRect toSDL(const Rect& r) {
    return {r.x, r.y, r.w, r.h};
}

static void drawBlock(SDL_Renderer* renderer, const Block& block,
                      float scrollX, bool showHitbox) {
    const SDL_FRect rect = toSDL(block.getVisualRect(scrollX));

    // Draw a blue block with a white border.
    SDL_SetRenderDrawColor(renderer, 60, 100, 150, 255);
    SDL_RenderFillRect(renderer, &rect);

    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderRect(renderer, &rect);

    if (showHitbox) {
        const SDL_FRect box = toSDL(block.getHitbox(scrollX));
        // The red hitbox outline covers the block's border.
        SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
        SDL_RenderRect(renderer, &box);
    }
}

static void drawSpike(SDL_Renderer* renderer, const Spike& spike,
                      float scrollX, bool showHitbox) {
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
        // Red hitbox
        SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
        SDL_RenderRect(renderer, &box);
    }
}

static void drawPortal(SDL_Renderer* renderer, const Portal& portal,
                       float scrollX, bool activated) {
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

// Argument count, argument vector
int main(int argc, char* argv[]) {
    // Accept at most one level path. argc also counts the program's own name, so the limit is 2
    if (argc > 2 || (argc == 2 && std::string_view(argv[1]) == "--help")) {
        // If the user wanted help, tell them how to run the game, with the optional level file in []
        std::cout << "Type the following command to run the game: ceometry-dash [path/to/level.level]\n";
        return argc > 2 ? 1 : 0;
    }

    // This if statement checks for if SDL initialized
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL initialization failed: "
                  << SDL_GetError() << '\n';
        return 1;
    }

    // This thing creates a pointer to the window that is created with pixel sizes 800 by 600
    SDL_Window* window = SDL_CreateWindow("Ceometry Dash++", 800, 600, 0);

    // Check if window creation failed or not
    if (!window) {
        std::cerr << "Window creation failed: "
                  << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }

    // Create renderer and see if creation worked or not
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        std::cerr << "Renderer creation failed: "
                << SDL_GetError() << '\n';

        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // Match user's monitor refresh rate, if fail, go back to 60fps
    const bool vsyncOn = SDL_SetRenderVSync(renderer, 1);

    // The floor, only used for drawing (the rules use floorY from Constants.hpp)
    // The parameters are as follows {distance from left of screen, distance from top of screen, width, height}
    const SDL_FRect floorRect{0.0f, floorY, 800.0f, 100.0f};

    // Load the chosen file, or the default level beside the executable.
    Level level;
    try {
        std::filesystem::path levelPath;
        if (argc == 2) {
            levelPath = argv[1];
        } else {
            const char* basePath = SDL_GetBasePath();
            if (!basePath) {
                throw std::runtime_error(SDL_GetError());
            }
            levelPath = std::filesystem::path(basePath) / "levels" / "first.level";
        }
        level = Level::loadFromFile(levelPath, blockSize, floorY);
    } catch (const std::exception& error) {
        std::cerr << "Level loading failed: " << error.what() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // All the rules live in Game: movement, collisions, portals and the finish line.
    // main() only handles the window, input, timing and drawing.
    Game game{level};

    // The death animation plays while the game's status is Died.
    float deathTimer = 0.0f; // Seconds since the collision.
    constexpr float deathDuration = 0.4f; // Seconds before automatically restarting.

    // Red hitbox outlines are a debugging aid; H toggles them.
    bool showHitboxes = false;
    
    // True when jump was pressed and released between the same two frames.
    // Checking which keys are down once per frame would miss a tap that quick.
    bool jumpTapped = false;

    // Run the program and get events that happen
    bool running = true;
    SDL_Event event;

    // Physics advance in fixed steps of tickSeconds (1/240 s, see Constants.hpp).
    // The accumulator stores real time that hasn't been simulated yet.
    double accumulator = 0.0;
    Uint64 previousTime = SDL_GetTicksNS();

    // Define frame target
    constexpr Uint64 targetFPS = 60;
    constexpr Uint64 targetFrameNS = 1'000'000'000ULL / targetFPS;

    // Restart method variable/function
    // Use lambda instead of method to access 
    // local variables without passing them
    const auto restartLevel = [&]() {
        game.reset();

        // Cancel any death animation when restarting, including with R.
        deathTimer = 0.0f;

        // Forget old taps so the new attempt doesn't start with a jump.
        jumpTapped = false;

        // Set window title to game name
        SDL_SetWindowTitle(window, "Ceometry Dash++");

        accumulator = 0.0;
        previousTime = SDL_GetTicksNS();
    };

    while (running) {
        Uint64 frameStart = SDL_GetTicksNS();

        // This while loop checks the events that happened since the last frame
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                // Check if user wants to quit
                running = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN && 
                        event.key.key == SDLK_R && !event.key.repeat) {
                // If 'R' is pressed restart level
                restartLevel();
            } else if (event.type == SDL_EVENT_KEY_DOWN &&
                        event.key.key == SDLK_H && !event.key.repeat) {
                // If 'H' is pressed show or hide hitboxes
                showHitboxes = !showHitboxes;
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                        (event.key.scancode == SDL_SCANCODE_SPACE ||
                         event.key.scancode == SDL_SCANCODE_UP)) {
                // Might be a quick tap; checked below, once all events are read
                jumpTapped = true;
            }
        }

        // If user closes window avoid processing and drawing an extra frame
        if (!running) break;

        // Check for if input is held down.
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const bool jumpHeld = keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_UP];

        // Still held, so it's a normal press and not a quick tap.
        if (jumpHeld) jumpTapped = false;

        // Calculate how much time physics needs to advance
        Uint64 currentTime = SDL_GetTicksNS();
        double elapsed = static_cast<double>(currentTime - previousTime)/1'000'000'000.0;
        previousTime = currentTime;

        // Limit how much catch up work is done to account for if a window was paused
        if (elapsed > 0.25) elapsed = 0.25;

        // Advance the death animation while physics and scrolling stay paused.
        if (game.getState().status == Status::Died) {
            accumulator = 0.0; // Keep the physics loop from running during the animation.
            deathTimer += static_cast<float>(elapsed);

            // Restart only after the animation has finished.
            if (deathTimer >= deathDuration) {
                restartLevel();
            }
        } else if (game.getState().status == Status::Finished) {
            accumulator = 0.0;
        } else {
            accumulator += elapsed;
        }

        // Update physics
        while (accumulator >= tickSeconds) {
            const Status status = game.step(jumpHeld || jumpTapped);
            jumpTapped = false; // A quick tap counts for one step only

            if (status == Status::Died) {
                // Start the animation instead of restarting immediately.
                deathTimer = 0.0f;
                accumulator = 0.0; // Discard unused physics time from this frame.
                break; // Leave the physics loop; drawing below still runs.
            }

            if (status == Status::Finished) {
                accumulator = 0.0;
                SDL_SetWindowTitle(window, "Level complete! Press R to restart");
                break;
            }

            accumulator -= tickSeconds;
        }

        // Short names for what gets drawn this frame
        const GameState& state = game.getState();
        const Rect playerRect = game.getPlayerRect();
        const float scrollX = state.scrollX;

        // Paint the background dark blue
        // Color values are red, green, blue, alpha
        // 255 alpha is fully solid, no transparency
        SDL_SetRenderDrawColor(renderer, 20, 25, 40, 255);

        // Wipe screen clean
        SDL_RenderClear(renderer);

        // Draw the floor gray
        SDL_SetRenderDrawColor(renderer, 90, 95, 110, 255);
        SDL_RenderFillRect(renderer, &floorRect);

        // Draw spikes
        for (const Spike& spike : level.getSpikes()) {
            drawSpike(renderer, spike, scrollX, showHitboxes);
        }

        for (const Block& block : level.getBlocks()) {
            drawBlock(renderer, block, scrollX, showHitboxes);
        }

        const auto& portals = level.getPortals();
        for (std::size_t i = 0; i < portals.size(); ++i) {
            drawPortal(renderer, portals[i], scrollX, state.portalUsed[i]);
        }

        // Green flag marks the end of the clear runout.
        const SDL_FRect finishPole{game.getFinishX() - scrollX, floorY - 160.0f, 4.0f, 160.0f};
        const SDL_FRect finishFlag{finishPole.x + finishPole.w, finishPole.y, 44.0f, 24.0f};
        SDL_SetRenderDrawColor(renderer, 60, 220, 120, 255);
        SDL_RenderFillRect(renderer, &finishPole);
        SDL_RenderFillRect(renderer, &finishFlag);

        // Animate a copy so the player's position and hitbox stay unchanged.
        SDL_FRect drawRect = toSDL(playerRect);
        Uint8 alpha = 255;

        if (state.status == Status::Died) {
            // Animation progress: 0 is the start, 1 is the end; clamp keeps it in range.
            const float progress = std::clamp(
                deathTimer / deathDuration, 0.0f, 1.0f
            );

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

        // Both modes use a square for now, so show which controls are active.
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDebugText(renderer, 10.0f, 10.0f,
                            state.player.getMode() == PlayerMode::Cube ? "Mode: CUBE" : "Mode: SHIP");

        if (state.status == Status::Finished) {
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

        // Show the completed frame
        SDL_RenderPresent(renderer);

        // Measure time elapsed in the frame
        Uint64 frameWorkNS = SDL_GetTicksNS() - frameStart;
        
        // Wait for the unused portion of how long the frame lasts, only if VSync is off
        if (!vsyncOn && frameWorkNS < targetFrameNS) {
            SDL_DelayNS(targetFrameNS - frameWorkNS);
        }
    }

    // Close the window, renderer, stuff like that
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
