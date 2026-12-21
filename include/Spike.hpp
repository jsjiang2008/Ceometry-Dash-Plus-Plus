#pragma once
#include "Rect.hpp"

class Spike {
private:
    Rect bounds;

public:
    Spike(float x, float y, float width, float height)
        :bounds{x, y, width, height} {
    }

    Rect getVisualRect(float scrollX) const {
        Rect rect = bounds;
        rect.x -= scrollX;
        return rect;
    }

    Rect getHitbox(float scrollX) const {
        Rect rect = getVisualRect(scrollX);

        // Create a hitbox in the center
        return {
            rect.x + rect.w * 0.30f,
            rect.y + rect.h * 0.50f,
            rect.w * 0.40f,
            rect.h * 0.50f
        };
    }
};
