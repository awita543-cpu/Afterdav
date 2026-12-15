#pragma once

#include <algorithm>

namespace afterdav {

// 5.2.1: rules for a wave press that is held back while the buffer keeps looking for a safe tick.
// They live here, without the game headers, so tests/deferred_rules_test.cpp can check them.

// How many ticks the press must survive to count as safe, `elapsed` ticks after the click.
// `target` was measured at click time. The spot that kills the wave does not move, so every tick the press
// waits brings it one tick closer. Keeping the click time number made the check harder every tick, until
// no tick could pass and the press sat there until the wave was about to crash. The need goes down by one
// per tick waited, but never below `floorTicks` (or `target` when that is smaller) and never above `horizon`.
inline int deferredNeedTicks(int target, int elapsed, int horizon, int floorTicks) {
    int const wanted = target - std::max(0, elapsed);
    int const floorNeed = std::min(target, floorTicks);
    int const need = std::min(std::max(wanted, floorNeed), horizon);
    return std::max(need, 1);
}

// If the wave would crash within this many ticks while the press is still held back, the press goes out now.
// Four ticks is no time to turn a wave. A wave needs at least `reactionTicks` to react.
inline int deferredIdleMargin(bool isWave, int reactionTicks, int basicTicks) {
    return isWave ? std::max(reactionTicks, basicTicks) : basicTicks;
}

// When the player let go while the press was still held back, the release is sent after the same hold the
// player made (press at tick 0, release at `releasedAt`), and never sooner than `minTicks`.
inline int deferredReleaseHold(int releasedAt, int minTicks) {
    return std::max(releasedAt, minTicks);
}

}
