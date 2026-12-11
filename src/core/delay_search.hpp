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

inline double tickBudgetScale(int tick) {
    if (tick <= 0) return 0.0;
    if (tick >= MAX_DELAY_TICKS) return 1.0;
    return static_cast<double>(tick) / static_cast<double>(MAX_DELAY_TICKS);
}

inline std::vector<int> makeDelayLadder(int maxDelayTicks) {
    int const limit = std::clamp(maxDelayTicks, 0, MAX_DELAY_TICKS);
    std::vector<int> ladder;
    ladder.reserve(static_cast<std::size_t>(limit));
    for (int tick = 1; tick <= limit; ++tick) {
        ladder.push_back(tick);
    }
    return ladder;
}

}
