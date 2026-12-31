#include "Observation.hpp"

#include <algorithm>
#include <vector>

#include "Constants.hpp"
#include "Rect.hpp"

namespace {

// What counts as 1 after scaling (explained in Observation.hpp).
constexpr float farDistance = 20.0f * blockSize;
constexpr float fullHeight = floorY;  // The top of the screen is y = 0
constexpr float fullSpeed = 1080.0f;

// Scale a number to between -1 and 1. "full" is the value that counts as 1,
// and anything bigger is cut off.
float scale(float value, float full) {
    return std::clamp(value / full, -1.0f, 1.0f);
}

// The order matches the four type numbers in Observation.hpp.
enum class ObjectType {
    Block,
    Spike,
    CubePortal,
    ShipPortal
};

struct SeenObject {
    ObjectType type;
    Rect box;  // Its hitbox on screen, since that's the part that matters
};

// The game's y grows downward. Turn a rectangle's bottom edge into a height
// above the floor instead.
float heightAboveFloor(const Rect& rect) {
    return floorY - (rect.y + rect.h);
}

// Which of two objects comes first in the list: the one further left. If they
// start at the same place (like a spike on top of a block), the lower one.
// True means a goes before b, false is other way
bool comesFirst(const SeenObject& a, const SeenObject& b) {
    if (a.box.x != b.box.x) return a.box.x < b.box.x;
    if (a.box.y != b.box.y) return a.box.y > b.box.y;
    return a.type < b.type;
}

// Everything the player hasn't fully passed yet, in no particular order.
std::vector<SeenObject> findObjectsAhead(const Game& game) {
    const Level& level = game.getLevel();
    const GameState& state = game.getState();
    std::vector<SeenObject> objects;

    // An object still counts while the player is on or inside it. It's only
    // behind once its right edge is past the player's left edge.
    // Add object to list only if player hasn't fully passed it yet
    const auto addIfAhead = [&](ObjectType type, const Rect& box) {
        if (box.x + box.w >= playerX) {
            objects.push_back({type, box});
        }
    };

    for (const Block& block : level.getBlocks()) {
        addIfAhead(ObjectType::Block, block.getHitbox(state.scrollX));
    }
    for (const Spike& spike : level.getSpikes()) {
        addIfAhead(ObjectType::Spike, spike.getHitbox(state.scrollX));
    }

    const auto& portals = level.getPortals();
    for (std::size_t i = 0; i < portals.size(); ++i) {
        if (state.portalUsed[i]) continue;  // Used portals do nothing

        const ObjectType type = portals[i].getTargetMode() == PlayerMode::Cube
            ? ObjectType::CubePortal : ObjectType::ShipPortal;
        addIfAhead(type, portals[i].getHitbox(state.scrollX));
    }
    return objects;
}

}  // namespace

Observation observe(const Game& game) {
    Observation values{};  // Start with every number at 0

    const Player& player = game.getState().player;
    const Rect playerRect = game.getPlayerRect();

    // The list starts with 4 numbers about the player:
    //   0  height of its bottom edge above the floor
    //   1  vertical speed (positive = going up)
    //   2  1 if standing on something, otherwise 0
    //   3  1 if ship, 0 if cube
    values[0] = scale(heightAboveFloor(playerRect), fullHeight);
    values[1] = scale(-player.getVelocityY(), fullSpeed);  // Flipped, so going up is positive
    values[2] = player.isGrounded() ? 1.0f : 0.0f;
    values[3] = player.getMode() == PlayerMode::Ship ? 1.0f : 0.0f;



    // Then 8 numbers for each of the next 8 objects, nearest first:
    //   +0 1 if it's a block             (only one of these four is 1)
    //   +1 1 if it's a spike
    //   +2 1 if it's a cube portal
    //   +3 1 if it's a ship portal
    //   +4 distance to where it starts   (negative = already reached)
    //   +5 distance to where it ends
    //   +6 height of its bottom edge above the floor
    //   +7 height from its bottom to its top

    // Only the first few are needed, so don't bother sorting the rest.
    std::vector<SeenObject> objects = findObjectsAhead(game);
    const std::size_t count = std::min(objects.size(), observedObjects);
    std::partial_sort(objects.begin(),
                      objects.begin() + static_cast<std::ptrdiff_t>(count),
                      objects.end(), comesFirst);

    const float playerRight = playerRect.x + playerRect.w;
    for (std::size_t i = 0; i < count; ++i) {
        const SeenObject& object = objects[i];
        const std::size_t start = playerValues + i * valuesPerObject;

        // Turn on the one type number that matches, and leave the others at 0.
        values[start + static_cast<std::size_t>(object.type)] = 1.0f;                       // what type it is
        values[start + 4] = scale(object.box.x - playerRight, farDistance);                 // distance to its left edge
        values[start + 5] = scale(object.box.x + object.box.w - playerRight, farDistance);  // distance to its right edge
        values[start + 6] = scale(heightAboveFloor(object.box), fullHeight);                // how high its bottom is
        values[start + 7] = scale(object.box.h, fullHeight);                                // how tall it is
    }

    // If there are fewer than 8 objects left, fill the empty places by setting
    // both distances to 1 (far away). Leaving them at 0 would look like an
    // object touching the player.
    for (std::size_t i = count; i < observedObjects; ++i) {
        const std::size_t start = playerValues + i * valuesPerObject;
        values[start + 4] = 1.0f;
        values[start + 5] = 1.0f;
    }
    return values;
}
