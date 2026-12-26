#include "Game.hpp"

#include <algorithm>
#include <cstddef>

#include "Collision.hpp"

namespace {

// Empty space between the last object and the finish flag.
constexpr float finishRunout = 8.0f * blockSize;

// Find where the last object ends, then leave a clear runout after it.
float findFinishX(const Level& level) {
    float lastObjectRight = playerX;
    for (const Block& block : level.getBlocks()) {
        const Rect rect = block.getVisualRect(0.0f);
        lastObjectRight = std::max(lastObjectRight, rect.x + rect.w);
    }
    for (const Spike& spike : level.getSpikes()) {
        const Rect rect = spike.getVisualRect(0.0f);
        lastObjectRight = std::max(lastObjectRight, rect.x + rect.w);
    }
    for (const Portal& portal : level.getPortals()) {
        const Rect rect = portal.getVisualRect(0.0f);
        lastObjectRight = std::max(lastObjectRight, rect.x + rect.w);
    }
    return lastObjectRight + finishRunout;
}

}  // namespace

Game::Game(const Level& gameLevel)
    : level{gameLevel}, finishX{findFinishX(gameLevel)} {
    reset();
}

void Game::reset() {
    state = GameState{};  // Back to the default starting values

    // These two depend on the level, so the defaults can't know them.
    state.player.setMode(level.getStartingMode());
    state.portalUsed.assign(level.getPortals().size(), false); // Portals all false, unused
}

// The order in here matters. For example, landing has to come before the
// crash check, or falling onto a block would count as crashing into it.
Status Game::step(bool jumpHeld) {
    if (state.status != Status::Playing) {
        return state.status;
    }

    Player& player = state.player;  // Short name for the code below

    // Remember where the player was, to see which edges it crosses.
    const Rect before = getPlayerRect();

    // 1. Move the player. Jumping and ship thrust both happen in here.
    player.update(tickDt, floorY, jumpHeld);

    // 2. Scroll. Computing it from the tick count (in double precision)
    //    means rounding errors can't build up.
    ++state.tick;
    state.scrollX = static_cast<float>(
        state.tick * static_cast<double>(scrollSpeed) * tickSeconds);

    // 3. Land on the highest block top crossed during this step, if any.
    if (player.isFalling()) {
        if (const auto landingY = findLandingY(getPlayerRect(), before.y + before.h,
                                               level.getBlocks(), state.scrollX)) {
            player.landOn(*landingY);
        }
    }

    // 4. Ships stop under a block instead of dying.
    if (player.getMode() == PlayerMode::Ship && !player.isFalling()) {
        if (const auto ceilingY = findCeilingY(getPlayerRect(), before.y,
                                               level.getBlocks(), state.scrollX)) {
            player.hitCeiling(*ceilingY);
        }
    }

    // The player won't move again this step.
    const Rect playerRect = getPlayerRect();

    // 5. Crashing into a block or touching a spike ends the attempt.
    if (hitsBlock(playerRect, level.getBlocks(), state.scrollX) ||
        hitsSpike(playerRect, level.getSpikes(), state.scrollX)) {
        state.status = Status::Died;
        return state.status;
    }

    // 6. Portals change the mode but keep the player's speed. Each works once.
    const auto& portals = level.getPortals();
    for (std::size_t i = 0; i < portals.size(); ++i) {
        if (state.portalUsed[i]) continue;

        if (touchesOrOverlaps(playerRect, portals[i].getHitbox(state.scrollX))) {
            player.setMode(portals[i].getTargetMode());
            state.portalUsed[i] = true;
        }
    }

    // 7. Reaching the flag finishes the level.
    if (playerRect.x + state.scrollX >= finishX) {
        state.status = Status::Finished;
    }
    return state.status;
}
