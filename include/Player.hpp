// Only compile this once
#pragma once

// The gamemodes the player can use.
enum class PlayerMode {
    Cube,
    Ship
};

class Player {
private:
    // Private: only accessible within this class
    float yPosition;
    float yVelocity;
    float playerHeight;
    bool grounded;

    // Players default to cube mode; main.cpp can choose another starting mode.
    PlayerMode mode = PlayerMode::Cube;
    

public:
    // Functions to be implemented
    Player(float initialY, float h);

    // Read or change the current mode; movement rules are handled in update().
    PlayerMode getMode() const {
        return mode;
    }
    void setMode(PlayerMode newMode) {
        mode = newMode;
    }

    // One physics step. Cubes jump when grounded and jumpHeld is true;
    // ships use jumpHeld for continuous thrust.
    void update(float dt, float floorY, bool jumpHeld);
    float getY() const {
        return yPosition; 
    }
    // Pixels per second. Negative is up, because y grows downward.
    float getVelocityY() const {
        return yVelocity;
    }
    // True while standing on the floor or a block.
    bool isGrounded() const {
        return grounded;
    }
    void landOn(float surfaceY);
    // Ships only: stop moving up and rest just below a block's bottom edge
    void hitCeiling(float ceilingY);
    bool isFalling() const {
        return yVelocity >= 0.0f;
    }
};
