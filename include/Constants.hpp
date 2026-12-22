#pragma once

// Game-wide numbers shared by the game, the tests, and later the simulator.
// constexpr means the value is fixed when compiling and can't change.

// Sizes and positions, in pixels. Y grows downward.
constexpr float blockSize = 40.0f;   // One grid cell; also the player's size
constexpr float floorY = 500.0f;     // Top edge of the floor
constexpr float playerX = 150.0f;    // The player's fixed left edge on screen

// Normal speed: 0.9 * 5.77000189 * 60 = 311.58 units/s = 10.386 blocks/s (decompiled 2.2 values)
constexpr float scrollSpeed = 10.386f * blockSize;  // Pixels per second

// Physics runs in fixed steps of 1/240 of a second, like 2.2 Geometry Dash,
// so movement is the same no matter how fast the screen draws.
constexpr int ticksPerSecond = 240;
constexpr double tickSeconds = 1.0 / ticksPerSecond;            // For timing (double precision)
constexpr float tickDt = static_cast<float>(tickSeconds);       // For physics math
