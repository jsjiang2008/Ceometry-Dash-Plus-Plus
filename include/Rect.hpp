#pragma once

// A rectangle in pixels. (x, y) is the top-left corner; y grows downward.
// This replaces SDL_FRect in the game rules, so they don't depend on SDL.
struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

// True if a and b overlap, or touch along an edge.
// Works the same as SDL_HasRectIntersectionFloat, which this replaces.
// (inline is needed because the function body is in a header.)
inline bool touchesOrOverlaps(const Rect& a, const Rect& b) {
    return a.x <= b.x + b.w && b.x <= a.x + a.w &&
           a.y <= b.y + b.h && b.y <= a.y + a.h;
}
