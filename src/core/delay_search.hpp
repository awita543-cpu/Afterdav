#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace afterflow {

inline constexpr int MAX_DELAY_TICKS = 380;

inline constexpr int DENSE_DELAY_TICKS = 63;
inline constexpr int MAX_LADDER_STRIDE = 6;

inline int delayLadderStride(int tick) {
    return std::clamp(1 + tick / 64, 1, MAX_LADDER_STRIDE);
}

inline std::vector<int> makeDelayLadder(int maxDelayTicks) {
    int const limit = std::clamp(maxDelayTicks, 0, MAX_DELAY_TICKS);
    std::vector<int> ladder;
    ladder.reserve(static_cast<std::size_t>(limit));
    int tick = 1;
    while (tick <= limit) {
        ladder.push_back(tick);
        tick += tick <= DENSE_DELAY_TICKS ? 1 : delayLadderStride(tick);
    }
    if (limit > 0 && ladder.back() != limit) {
        ladder.push_back(limit);
    }
    return ladder;
}

}
