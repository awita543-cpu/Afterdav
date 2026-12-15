#include "../src/core/delay_search.hpp"

#include <cassert>
#include <vector>

int main() {
    using afterdav::makeDelayLadder;

    assert(makeDelayLadder(-10).empty());
    assert(makeDelayLadder(0).empty());
    assert((makeDelayLadder(1) == std::vector<int>{1}));
    assert((makeDelayLadder(4) == std::vector<int>{1, 2, 3, 4}));

    auto const dense = makeDelayLadder(afterdav::DENSE_DELAY_TICKS);
    assert(static_cast<int>(dense.size()) == afterdav::DENSE_DELAY_TICKS);
    for (int tick = 1; tick <= afterdav::DENSE_DELAY_TICKS; ++tick) {
        assert(dense[static_cast<std::size_t>(tick - 1)] == tick);
    }

    auto const full = makeDelayLadder(1200);
    assert(full.back() == 1200);
    assert(full.size() == 1200);
    for (std::size_t index = 1; index < full.size(); ++index) {
        assert(full[index] - full[index - 1] == 1);
    }

    auto const clamped = makeDelayLadder(9999);
    assert(clamped.back() == 1200);
    assert(clamped == full);

    auto const odd = makeDelayLadder(101);
    assert(odd.back() == 101);
}
