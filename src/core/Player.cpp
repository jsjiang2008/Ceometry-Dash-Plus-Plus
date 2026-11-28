#include "Player.hpp"
#include <algorithm>

// Physics values come from decompiled 2.2 physics code (PlayerObject::updateJump
// and updateTimeMod at normal speed), converted to this game's pixels.
//
// Unit conversion (one block = 30 game units = 40 pixels here):
//   The source moves y by velocity * 0.225 every 1/240 s step, so one native
//   velocity unit = 0.225 * 240 = 54 units/s = 1.8 blocks/s = 72 px/s.
//   Its velocity changes by accel * 0.225 per step, so one native
//   acceleration unit = 54 * 72 = 3888 px/s^2.
constexpr float pxPerVelocity = 72.0f;
constexpr float pxPerAcceleration = 3888.0f;

// Y increases as you go down, so gravity is positive and upward speed negative.

// Cube
constexpr float gravity = 0.958199f * pxPerAcceleration;        // 3725.5 px/s^2
constexpr float jumpVelocity = -11.180032f * pxPerVelocity;    // -805.0 px/s
constexpr float maxFallSpeed = 15.0f * pxPerVelocity;          // 1080 px/s

// Ship: the base acceleration is scaled by different factors depending on
// input and on whether the ship is already moving up quickly.
constexpr float shipBaseAccel = 0.958199f * pxPerAcceleration;
constexpr float shipThrustSlow = shipBaseAccel * 0.5f;  // Holding, moving down or rising slowly: 1862.7 px/s^2 up
constexpr float shipThrustFast = shipBaseAccel * 0.4f;  // Holding, already rising quickly: 1490.2 px/s^2 up
constexpr float shipFallSlow = shipBaseAccel * 0.32f;   // Released, moving down or rising slowly: 1192.2 px/s^2 down
constexpr float shipFallFast = shipBaseAccel * 0.48f;   // Released, still rising quickly: 1788.2 px/s^2 down
// "Rising quickly" means upward speed above twice the gravity value: 138 px/s.
constexpr float shipFastRiseSpeed = 2.0f * 0.958199f * pxPerVelocity;
constexpr float shipMaxRiseSpeed = 8.0f * pxPerVelocity;   // 576 px/s
constexpr float shipMaxFallSpeed = 6.4f * pxPerVelocity;   // 460.8 px/s

// Constructor
Player::Player(float initialY, float h) {
    yPosition = initialY;
    yVelocity = 0.0f;
    grounded = true;
    playerHeight = h;
}

// Landing
void Player::landOn(float surfaceY) {
    yPosition = surfaceY - playerHeight;
    yVelocity = 0.0f;
    grounded = true;
}

// Bumping into a ceiling: put the player's top at the ceiling and cancel upward speed
void Player::hitCeiling(float ceilingY) {
    yPosition = ceilingY;
    yVelocity = std::max(yVelocity, 0.0f);
}

// Update velocity, then position, for one physics step
void Player::update(float dt, float floorY, bool jumpHeld) {
    if (mode == PlayerMode::Ship) {
        // Upward speed is negative yVelocity (y grows downward), so flip the
        // sign to compare it with the "rising fast" threshold (138 px/s).
        const bool risingFast = -yVelocity > shipFastRiseSpeed;

        // Pick one of four accelerations:
        //   Holding  + rising fast  -> weaker push up   (shipThrustFast)
        //   Holding  + otherwise    -> stronger push up (shipThrustSlow)
        //   Released + rising fast  -> stronger pull down (shipFallFast)
        //   Released + otherwise    -> weaker pull down   (shipFallSlow)
        // The minus sign makes thrust point up (negative y).
        const float acceleration = jumpHeld
            ? -(risingFast ? shipThrustFast : shipThrustSlow)
            : (risingFast ? shipFallFast : shipFallSlow);

        // Apply the acceleration for this step, then keep the speed within
        // the ship's limits: at most 576 px/s up and 460.8 px/s down.
        yVelocity = std::clamp(
            yVelocity + acceleration * dt, -shipMaxRiseSpeed, shipMaxFallSpeed
        );
    } else if (grounded && jumpHeld) {
        // A cube on the ground jumps at the start of the step.
        // Gravity is skipped on the step the jump happens.
        yVelocity = jumpVelocity;
    } else {
        yVelocity = std::min(yVelocity + gravity * dt, maxFallSpeed);
    }

    // Recheck support each step, including after leaving a block
    grounded = false;

    yPosition += yVelocity * dt;

    // Use the top of the screen as the ship's ceiling until flight corridors exist.
    if (mode == PlayerMode::Ship && yPosition < 0.0f) {
        yPosition = 0.0f;
        yVelocity = std::max(yVelocity, 0.0f);
    }

    if (yPosition + playerHeight >= floorY) {
        landOn(floorY);
    }
}
