#include "Collision.hpp"

namespace {

// True if the two rectangles share some horizontal space (edges touching doesn't count).
bool overlapsHorizontally(const Rect& a, const Rect& b) {
    return a.x < b.x + b.w && a.x + a.w > b.x;
}

}  // namespace

std::optional<float> findLandingY(const Rect& player, float previousBottom,
                                  const std::vector<Block>& blocks, float scrollX) {
    const float currentBottom = player.y + player.h;
    std::optional<float> landingY;

    for (const Block& block : blocks) {
        const Rect box = block.getHitbox(scrollX);

        // Last step the player was above the top; now its bottom is at or below it.
        const bool crossedTop = previousBottom <= box.y && currentBottom >= box.y;

        // Keep the highest top (smallest y) if several were crossed.
        if (overlapsHorizontally(player, box) && crossedTop &&
            (!landingY || box.y < *landingY)) {
            landingY = box.y;
        }
    }
    return landingY;
}

std::optional<float> findCeilingY(const Rect& player, float previousTop,
                                  const std::vector<Block>& blocks, float scrollX) {
    const float currentTop = player.y;
    std::optional<float> ceilingY;

    for (const Block& block : blocks) {
        const Rect box = block.getHitbox(scrollX);
        const float boxBottom = box.y + box.h;

        // Last step the player was fully below the block; now its top is at or above the bottom.
        const bool crossedBottom = previousTop >= boxBottom && currentTop <= boxBottom;

        // Keep the lowest bottom (largest y) if several were crossed.
        if (overlapsHorizontally(player, box) && crossedBottom &&
            (!ceilingY || boxBottom > *ceilingY)) {
            ceilingY = boxBottom;
        }
    }
    return ceilingY;
}

bool hitsBlock(const Rect& player, const std::vector<Block>& blocks, float scrollX) {
    for (const Block& block : blocks) {
        const Rect box = block.getHitbox(scrollX);

        // Strict < and >: sharing an edge (standing on top) is not a crash.
        const bool overlaps = overlapsHorizontally(player, box) &&
                              player.y < box.y + box.h &&
                              player.y + player.h > box.y;
        if (overlaps) {
            return true;
        }
    }
    return false;
}

bool hitsSpike(const Rect& player, const std::vector<Spike>& spikes, float scrollX) {
    for (const Spike& spike : spikes) {
        if (touchesOrOverlaps(player, spike.getHitbox(scrollX))) {
            return true;
        }
    }
    return false;
}
