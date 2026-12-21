#pragma once
#include "Rect.hpp"

class Block {
private:
    // Position and dimensions in the level, before scrolling.
    Rect bounds;

public:
    Block(float x, float y, float width, float height)
        :bounds{x, y, width, height} {
    }

    Rect getVisualRect(float scrollX) const {
        Rect rect = bounds;
        rect.x -= scrollX;
        return rect;
    }

    Rect getHitbox(float scrollX) const {
        // The entire block is solid.
        return getVisualRect(scrollX);
    }
};
