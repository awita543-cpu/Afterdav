#include "../src/core/wave_spam_guard.hpp"
#include <cassert>
#include <cstdio>

using afterdav::WaveSpamGuard;

int main() {
    // a lone click or a normal slow wave pattern is left to the buffer
    {
        WaveSpamGuard g;
        assert(!g.note(0.00, true, 100, 150, 30));
        assert(!g.note(0.60, false, 180, 150, 30));
        assert(!g.note(1.30, true, 300, 150, 30));
        assert(!g.note(2.00, false, 400, 150, 30));
    }
    // spam at 8 cps (press every 0.125 s, release 0.06 s later): off from the 3rd input on
    {
        WaveSpamGuard g;
        double t = 0.0;
        int steppedAside = 0;
        for (int i = 0; i < 12; ++i) {
            steppedAside += g.note(t, true, 1000 + i * 10, 150, 30);
            steppedAside += g.note(t + 0.06, false, 1005 + i * 10, 150, 30);
            t += 0.125;
        }
        printf("8cps: %d of 24 inputs went straight through\n", steppedAside);
        assert(steppedAside >= 22);
    }
    // slow narrow spam, 4 cps (press every 0.25 s): still spam
    {
        WaveSpamGuard g;
        double t = 0.0;
        int steppedAside = 0;
        for (int i = 0; i < 8; ++i) {
            steppedAside += g.note(t, true, 2000 + i * 20, 150, 30);
            steppedAside += g.note(t + 0.12, false, 2010 + i * 20, 150, 30);
            t += 0.25;
        }
        assert(steppedAside >= 13);
    }
    // the release that ends a long hold right before a burst is covered by the memory window...
    {
        WaveSpamGuard g;
        for (int i = 0; i < 4; ++i) {
            g.note(i * 0.1, true, 500 + i * 10, 150, 30);
            g.note(i * 0.1 + 0.05, false, 505 + i * 10, 150, 30);
        }
        assert(g.note(0.8, false, 600, 150, 30));      // inside MEMORY
        assert(!g.note(3.0, true, 900, 150, 30));      // long after
    }
    // ...and on the next attempt the zone covers the lone first release before the passage
    {
        WaveSpamGuard g;
        for (int i = 0; i < 6; ++i) {
            g.note(i * 0.1, true, 1000 + i * 12, 150, 30);
            g.note(i * 0.1 + 0.05, false, 1006 + i * 12, 150, 30);
        }
        g.reset();                                      // respawn
        assert(g.note(0.0, false, 900, 150, 30));      // lone release, 100 units before the zone: covered
        g.reset();
        assert(!g.note(0.0, false, 500, 150, 30));     // far before the zone: buffer works
        g.reset();
        assert(!g.note(0.0, true, 1300, 150, 30));     // well after the zone
        g.clearZones();                                 // new level
        g.reset();
        assert(!g.note(0.0, false, 900, 150, 30));
    }
    puts("wave_spam_guard_test: ok");
}
