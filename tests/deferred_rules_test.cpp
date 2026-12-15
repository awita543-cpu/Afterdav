#include "../src/core/deferred_rules.hpp"

#include <cassert>

int main() {
    using namespace afterdav;

    // The need goes down one tick per tick waited, like the crash spot gets closer.
    assert(deferredNeedTicks(100, 0, 640, 40) == 100);
    assert(deferredNeedTicks(100, 1, 640, 40) == 99);
    assert(deferredNeedTicks(100, 30, 640, 40) == 70);

    // It never goes under the floor.
    assert(deferredNeedTicks(100, 90, 640, 40) == 40);
    assert(deferredNeedTicks(100, 5000, 640, 40) == 40);

    // A small target is not raised to the floor.
    assert(deferredNeedTicks(20, 0, 640, 40) == 20);
    assert(deferredNeedTicks(20, 10, 640, 40) == 20);

    // It never goes over the horizon and never under 1.
    assert(deferredNeedTicks(900, 0, 640, 40) == 640);
    assert(deferredNeedTicks(0, 0, 640, 40) == 1);
    assert(deferredNeedTicks(-5, 3, 640, 40) == 1);
    assert(deferredNeedTicks(100, -4, 640, 40) == 100);

    // A tick that was safe at click time stays safe: waiting never asks for more than the click asked.
    for (int elapsed = 0; elapsed < 400; ++elapsed) {
        assert(deferredNeedTicks(150, elapsed, 640, 40) <= 150);
        assert(deferredNeedTicks(150, elapsed + 1, 640, 40) <= deferredNeedTicks(150, elapsed, 640, 40));
    }

    // Wave gets the reaction time, other modes keep the old four ticks.
    assert(deferredIdleMargin(true, 12, 4) == 12);
    assert(deferredIdleMargin(true, 3, 4) == 4);
    assert(deferredIdleMargin(false, 12, 4) == 4);

    // The release keeps the hold the player made.
    assert(deferredReleaseHold(0, 4) == 4);
    assert(deferredReleaseHold(3, 4) == 4);
    assert(deferredReleaseHold(40, 4) == 40);
    return 0;
}
