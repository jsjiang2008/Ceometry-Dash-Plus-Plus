#include <SDL3/SDL.h>
#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
#include "Player.hpp"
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
    // Don't take more than two arguments because the game accepts 1 level
    if (argc > 2 || (argc == 2 && std::string_view(argv[1]) == "--help")) {
        // If the user wanted help, tell them the build command with optional level file in []
        std::cout << "Usage: ceometry-dash [path/to/level.level]\n";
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

    // Define default size of one block
    constexpr float blockSize = 40.0f;

    // Create two rectangles, one for the ground, one for the floor
    // The parameters are as follows {distance from left of screen, distance from top of screen, width, height}
    SDL_FRect floorRect{0.0f, 500.0f, 800.0f, 100.0f};
    Rect playerRect{150.0f, floorRect.y - blockSize, blockSize, blockSize};

    // Create objects

    // Player (its starting mode comes from the level file, loaded below)
    Player player{playerRect.y, playerRect.h};

    float scrollX = 0.0f;
    Uint64 physicsStep = 0; // Physics steps since start of attempt

    // Normal speed: 0.9 * 5.77000189 * 60 = 311.58 units/s = 10.386 blocks/s (decompiled 2.2 values)
    constexpr float scrollSpeed = 10.386f * blockSize;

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
        level = Level::loadFromFile(levelPath, blockSize, floorRect.y);
    } catch (const std::exception& error) {
        std::cerr << "Level loading failed: " << error.what() << '\n';
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // The level chooses the starting mode (cube unless it has "start ship").
    // It is restored on restart; portals can change the mode during play.
    const PlayerMode startingMode = level.getStartingMode();
    player.setMode(startingMode);

    const auto& spikes = level.getSpikes();
    const auto& blocks = level.getBlocks();
    const auto& portals = level.getPortals();

    // Each portal can activate once per attempt, even if we stay inside its hitbox.
    std::vector<bool> activatedPortals(portals.size(), false);

    // Leave a clear runout after the last object, then finish the level.
    float lastObjectRight = playerRect.x;
    for (const Block& block : blocks) {
        const Rect rect = block.getVisualRect(0.0f);
        lastObjectRight = std::max(lastObjectRight, rect.x + rect.w);
    }
    for (const Spike& spike : spikes) {
        const Rect rect = spike.getVisualRect(0.0f);
        lastObjectRight = std::max(lastObjectRight, rect.x + rect.w);
    }
    for (const Portal& portal : portals) {
        const Rect rect = portal.getVisualRect(0.0f);
        lastObjectRight = std::max(lastObjectRight, rect.x + rect.w);
    }
    const float finishX = lastObjectRight + 12.0f * blockSize;
    bool levelComplete = false;

    // Track whether the death animation is playing and its elapsed time.
    bool dying = false;
    float deathTimer = 0.0f; // Seconds since the collision.
    constexpr float deathDuration = 0.4f; // Seconds before automatically restarting.

    // Red hitbox outlines are a debugging aid; H toggles them.
    bool showHitboxes = false;
    
    // Run the program and get events that happen
    bool running = true;
    SDL_Event event;

    // Physics advance in steps of 1/240 of a second (Ticks per second)
    // 2.2 Geometry dash uses 240 TPS
    // This way movement stays consistent when rendering speed changes
    constexpr double TPS = 1.0 / 240.0;
    double accumulator = 0.0;
    Uint64 previousTime = SDL_GetTicksNS();
    constexpr float dt = static_cast<float>(TPS);

    // Define frame target
    constexpr Uint64 targetFPS = 60;
    constexpr Uint64 targetFrameNS = 1'000'000'000ULL / targetFPS;

    // Restart method variable/function
    // Use lambda instead of method to access 
    // local variables without passing them
    const auto restartLevel = [&]() {
        player = Player{
            floorRect.y - playerRect.h,
            playerRect.h
        };
        player.setMode(startingMode);
        std::fill(activatedPortals.begin(), activatedPortals.end(), false);


        // Reset stuff
        playerRect.y = player.getY();
        scrollX = 0.0f;
        physicsStep = 0;
        levelComplete = false;

        // Cancel any death animation when restarting, including with R.
        dying = false;
        deathTimer = 0.0f;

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
            }
        }

        // If user closes window avoid processing and drawing an extra frame
        if (!running) break;

        // Check for if input is held down.
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const bool jumpHeld = keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_UP];

        // Calculate how much time physics needs to advance
        Uint64 currentTime = SDL_GetTicksNS();
        double elapsed = static_cast<double>(currentTime - previousTime)/1'000'000'000.0;
        previousTime = currentTime;

        // Limit how much catch up work is done to account for if a window was paused
        if (elapsed > 0.25) elapsed = 0.25;

        // Advance the death animation while physics and scrolling stay paused.
        if (dying) {
            accumulator = 0.0; // Keep the physics loop from running during the animation.
            deathTimer += static_cast<float>(elapsed);

            // Restart only after the animation has finished.
            if (deathTimer >= deathDuration) {
                restartLevel();
            }
        } else if (levelComplete) {
            accumulator = 0.0;
        } else {
            accumulator += elapsed;
        }

        // Update physics
        while (accumulator >= TPS) {
            // Remember previous surface
            const float previousBottom = player.getY() + playerRect.h;

            // Move the player and detect landing first.
            player.update(dt, floorRect.y, jumpHeld);

            // Compute the scroll from the step count (in double precision) so rounding errors can't build up
            ++physicsStep;
            scrollX = static_cast<float>(physicsStep * static_cast<double>(scrollSpeed) * TPS);

            // Use player position to check for death
            playerRect.y = player.getY();
            const float currentBottom = playerRect.y + playerRect.h;

            // Find the highest block top crossed during this step.
            float landingY = floorRect.y;

            if (player.isFalling()) {
                for (const Block& block : blocks) {
                    const Rect box = block.getHitbox(scrollX);

                    const bool overlapsHorizontally =
                        playerRect.x < box.x + box.w &&
                        playerRect.x + playerRect.w > box.x;

                    const bool crossedTop =
                        previousBottom <= box.y &&
                        currentBottom >= box.y;
                    
                    if (overlapsHorizontally && crossedTop && box.y < landingY) {
                        landingY = box.y;
                    }
                }
            }

            if (landingY < floorRect.y) {
                player.landOn(landingY);
                playerRect.y = player.getY();
            }

            // Ships can bump into the underside of a block without dying.
            // Find the lowest block bottom the ship's top edge crossed this step.
            if (player.getMode() == PlayerMode::Ship && !player.isFalling()) {
                const float previousTop = previousBottom - playerRect.h;
                const float currentTop = playerRect.y;
                float ceilingY = -1.0f; // No ceiling hit yet (block bottoms are always >= 0).

                for (const Block& block : blocks) {
                    const Rect box = block.getHitbox(scrollX);
                    const float boxBottom = box.y + box.h;

                    const bool overlapsHorizontally = playerRect.x < box.x + box.w 
                                                   && playerRect.x + playerRect.w > box.x;

                    // Last step the ship was fully below the block; now its top is above the bottom.
                    const bool crossedBottom = previousTop >= boxBottom && currentTop <= boxBottom;

                    if (overlapsHorizontally && crossedBottom && boxBottom > ceilingY) {
                        ceilingY = boxBottom;
                    }
                }

                if (ceilingY >= 0.0f) {
                    // Stop just under the block; the crash check below then sees no overlap.
                    player.hitCeiling(ceilingY);
                    playerRect.y = player.getY();
                }
            }


            // Bool to track if death happened
            bool died = false;


            // See if crash into block
            for (const Block& block : blocks) {
                const Rect box = block.getHitbox(scrollX);

                const bool overlaps =
                    playerRect.x < box.x + box.w &&
                    playerRect.x + playerRect.w > box.x &&
                    playerRect.y < box.y + box.h &&
                    playerRect.y + playerRect.h > box.y;

                if (overlaps) {
                    died = true;
                    break;
                }
            }

            // for loop: const to not change objects, & to access without copying
            for (const Spike& spike : spikes) {
                if (died) break;
                const Rect hitbox = spike.getHitbox(scrollX);
                
                // Set died to true
                if (touchesOrOverlaps(playerRect, hitbox)) {
                    died = true;
                    break;
                }
            }

            if (died) {
                // Start the animation instead of restarting immediately.
                dying = true;
                deathTimer = 0.0f;
                accumulator = 0.0; // Discard unused physics time from this frame.
                break; // Leave the physics loop; drawing below still runs.
            }

            // Surviving contact with a portal changes mode without resetting momentum.
            for (std::size_t i = 0; i < portals.size(); ++i) {
                if (activatedPortals[i]) continue;

                const Rect hitbox = portals[i].getHitbox(scrollX);
                if (touchesOrOverlaps(playerRect, hitbox)) {
                    player.setMode(portals[i].getTargetMode());
                    activatedPortals[i] = true;
                }
            }

            if (playerRect.x + scrollX >= finishX) {
                levelComplete = true;
                accumulator = 0.0;
                SDL_SetWindowTitle(window, "Level complete! Press R to restart");
                break;
            }

            // Jumping and ship thrust both happen inside player.update().
            accumulator -= TPS;
        }


        // Update rectangle position
        playerRect.y = player.getY();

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
        for (const Spike& spike : spikes) {
            drawSpike(renderer, spike, scrollX, showHitboxes);
        }

        for (const Block& block : blocks) {
            drawBlock(renderer, block, scrollX, showHitboxes);
        }

        for (std::size_t i = 0; i < portals.size(); ++i) {
            drawPortal(renderer, portals[i], scrollX, activatedPortals[i]);
        }

        // Green flag marks the end of the clear runout.
        const SDL_FRect finishPole{finishX - scrollX, floorRect.y - 160.0f, 4.0f, 160.0f};
        const SDL_FRect finishFlag{finishPole.x + finishPole.w, finishPole.y, 44.0f, 24.0f};
        SDL_SetRenderDrawColor(renderer, 60, 220, 120, 255);
        SDL_RenderFillRect(renderer, &finishPole);
        SDL_RenderFillRect(renderer, &finishFlag);

        // Animate a copy so the player's position and hitbox stay unchanged.
        SDL_FRect drawRect = toSDL(playerRect);
        Uint8 alpha = 255;

        if (dying) {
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
                            player.getMode() == PlayerMode::Cube ? "Mode: CUBE" : "Mode: SHIP");

        if (levelComplete) {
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
