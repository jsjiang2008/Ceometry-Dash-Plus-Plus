#include <SDL3/SDL.h>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

#include "Constants.hpp"
#include "Game.hpp"
#include "Level.hpp"
#include "Replay.hpp"
#include "render/Renderer.hpp"

// Save a replay into the replays/ folder and return the new file's path.
// Files are numbered (first-1.replay, first-2.replay, ...) so that saving
// never overwrites an older replay.
static std::filesystem::path saveReplay(const Replay& replay,
                                        const std::filesystem::path& levelPath) {
    const std::filesystem::path folder = "replays";
    std::filesystem::create_directories(folder);

    // stem() is the file name without its folder or ending: "first"
    const std::string levelName = levelPath.stem().string();

    // Use the first number that isn't taken yet
    int number = 1;
    std::filesystem::path path;
    do {
        path = folder / (levelName + "-" + std::to_string(number) + ".replay");
        ++number;
    } while (std::filesystem::exists(path));

    replay.saveToFile(path);
    return path;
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
    SDL_Renderer* sdlRenderer = SDL_CreateRenderer(window, nullptr);
    if (!sdlRenderer) {
        std::cerr << "Renderer creation failed: "
                << SDL_GetError() << '\n';

        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // Match user's monitor refresh rate, if fail, go back to 60fps
    const bool vsyncOn = SDL_SetRenderVSync(sdlRenderer, 1);

    // All the drawing code lives in Renderer (src/render/Renderer.cpp).
    Renderer renderer{sdlRenderer};

    // Load the chosen file, or the default level beside the executable.
    Level level;
    std::filesystem::path levelPath;
    try {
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
        SDL_DestroyRenderer(sdlRenderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // All the rules live in Game: movement, collisions, portals and the finish line.
    // main() only handles the window, input and timing.
    Game game{level};

    // Every attempt is recorded. When one ends, it moves to lastAttempt, so S can
    // still save it after the next attempt has started.
    Replay recording;
    Replay lastAttempt;

    // The death animation plays while the game's status is Died.
    float deathTimer = 0.0f; // Seconds since the collision.
    constexpr float deathDuration = 0.4f; // Seconds before automatically restarting.

    // Hitbox outlines (green blocks, red spikes) are a debugging aid; H toggles them.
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
        recording.clear();

        // Cancel any death animation when restarting, including with R.
        deathTimer = 0.0f;

        // Forget old taps so the new attempt doesn't start with a jump.
        jumpTapped = false;

        // Set window title to game name
        SDL_SetWindowTitle(window, "Ceometry Dash++");

        accumulator = 0.0;
        previousTime = SDL_GetTicksNS();
    };

    // Save the last attempt that ended, and say how it went in the terminal
    // and the window title.
    const auto saveLastAttempt = [&]() {
        std::string message;
        if (lastAttempt.getTickCount() == 0) {
            message = "No new attempt to save yet";
        } else {
            try {
                message = "Saved " + saveReplay(lastAttempt, levelPath).string();
                lastAttempt.clear(); // Pressing S again won't save a second copy
            } catch (const std::exception& error) {
                // A failed save shouldn't close the game
                message = std::string("Could not save replay: ") + error.what();
            }
        }
        std::cout << message << std::endl;
        SDL_SetWindowTitle(window, message.c_str());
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
            } else if (event.type == SDL_EVENT_KEY_DOWN &&
                        event.key.key == SDLK_S && !event.key.repeat) {
                // If 'S' is pressed save the last attempt that ended
                saveLastAttempt();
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
            // Record whether jump is held on this tick
            const bool jumpInput = jumpHeld || jumpTapped;
            recording.record(jumpInput);

            // Calculate jump on current tick
            const Status status = game.step(jumpInput);
            jumpTapped = false; // A quick tap counts for one step only

            // The attempt just ended, so keep its recording for S
            if (status != Status::Playing) {
                lastAttempt = recording;
            }

            if (status == Status::Died) {
                // Start the animation instead of restarting immediately.
                deathTimer = 0.0f;
                accumulator = 0.0; // Discard unused physics time from this frame.
                break; // Leave the physics loop; drawing below still runs.
            }

            if (status == Status::Finished) {
                accumulator = 0.0;
                SDL_SetWindowTitle(window, "Level complete! Press R to restart, S to save a replay");
                break;
            }

            accumulator -= tickSeconds;
        }

        // Draw everything
        renderer.drawFrame(level, game, deathTimer / deathDuration, showHitboxes);

        // Measure time elapsed in the frame
        Uint64 frameWorkNS = SDL_GetTicksNS() - frameStart;
        
        // Wait for the unused portion of how long the frame lasts, only if VSync is off
        if (!vsyncOn && frameWorkNS < targetFrameNS) {
            SDL_DelayNS(targetFrameNS - frameWorkNS);
        }
    }

    // Close the window, renderer, stuff like that
    SDL_DestroyRenderer(sdlRenderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
