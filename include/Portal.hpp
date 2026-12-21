#pragma once

#include "Player.hpp"
#include "Rect.hpp"

class Portal {
private:
    Rect bounds;
    PlayerMode targetMode;

public:
    Portal(float x, float y, float width, float height, PlayerMode mode)
        : bounds{x, y, width, height}, targetMode{mode} {
    }

    Rect getVisualRect(float scrollX) const {
        Rect rect = bounds;
        rect.x -= scrollX;
        return rect;
    }

    Rect getHitbox(float scrollX) const {
        // Entering any part of the gate activates it; the gate is not solid.
        return getVisualRect(scrollX);
    }

    PlayerMode getTargetMode() const {
        return targetMode;
    }
};
