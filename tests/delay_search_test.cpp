#include "../src/core/delay_search.hpp"

#include <cassert>
#include <vector>

int main() {
    using afterflow::makeDelayLadder;

    assert(makeDelayLadder(-10).empty());
    assert(makeDelayLadder(0).empty());
    assert((makeDelayLadder(1) == std::vector<int>{1}));
    assert((makeDelayLadder(4) == std::vector<int>{1, 2, 3, 4}));

    auto const dense = makeDelayLadder(afterflow::DENSE_DELAY_TICKS);
    assert(static_cast<int>(dense.size()) == afterflow::DENSE_DELAY_TICKS);
    for (int tick = 1; tick <= afterflow::DENSE_DELAY_TICKS; ++tick) {
        assert(dense[static_cast<std::size_t>(tick - 1)] == tick);
    }

    auto const full = makeDelayLadder(380);
    assert(full.back() == 380);
    assert(full.size() < 200);
    for (std::size_t index = 1; index < full.size(); ++index) {
        int const gap = full[index] - full[index - 1];
        assert(gap >= 1 && gap <= afterflow::MAX_LADDER_STRIDE);
    }

    auto const clamped = makeDelayLadder(999);
    assert(clamped.back() == 380);
    assert(clamped == full);

    auto const odd = makeDelayLadder(101);
    assert(odd.back() == 101);
}
