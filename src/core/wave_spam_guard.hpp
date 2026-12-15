#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace afterdav {

// 5.2.2: the wave Input Buffer must never touch your clicks while you are spamming.
//
// Why: in a narrow wave passage every constant hold or release "dies" in the ghost simulation, so the buffer kept
// finding some delay (up to 96 ticks) or kept a press back (5.2.1 deferred press), and swallowed or time shifted
// the taps. The wave then ran straight up or straight down. 5.2.1 made it worse because a held press was dropped
// when the next tap arrived, so nearly every tap of a spam burst vanished.
//
// The guard looks only at WHEN you click, not at the level, so it cannot be fooled by the geometry:
//  - three inputs (press or release) inside RAPID_SPAN seconds, or two presses closer than PRESS_GAP seconds,
//    count as spam;
//  - after the last spam input the buffer stays off for MEMORY seconds, so the release that ends a long hold
//    right before the spam (the one that used to be delayed) is also left alone;
//  - the x position of every spam input is remembered as a zone. On the next attempt the buffer is also off
//    inside that zone, including the lead in before it, because the first release of the passage is a lone input
//    that the timing rule alone cannot know about yet.
struct WaveSpamGuard {
    static constexpr int CAP = 6;
    static constexpr double RAPID_SPAN = 0.45;
    static constexpr double PRESS_GAP = 0.30;
    static constexpr double MEMORY = 1.0;
    static constexpr double ZONE_MERGE = 160.0;
    static constexpr std::size_t ZONE_CAP = 32;

    struct Zone {
        double lo = 0.0;
        double hi = 0.0;
    };

    std::array<double, CAP> stamps{};
    int count = 0;
    double lastPress = -1e9;
    double offUntil = -1e9;
    std::vector<Zone> zones;

    // Call for every real input made while a wave is active. `x` is the wave's x position, `lead` and `tail` are how
    // far (in x units) before and after a remembered zone the buffer also stays off.
    // Returns true when the buffer has to step aside and let this input go through untouched.
    bool note(double now, bool isDown, double x, double lead, double tail) {
        if (count == CAP) {
            std::copy(stamps.begin() + 1, stamps.end(), stamps.begin());
            --count;
        }
        stamps[count++] = now;

        bool rapid = false;
        if (isDown) {
            if (now - lastPress <= PRESS_GAP) rapid = true;
            lastPress = now;
        }
        if (count >= 3 && now - stamps[count - 3] <= RAPID_SPAN) rapid = true;

        if (rapid) {
            offUntil = now + MEMORY;
            addZone(x);
            return true;
        }
        return now <= offUntil || inZone(x, lead, tail);
    }

    bool inZone(double x, double lead, double tail) const {
        for (auto const& zone : zones) {
            if (x >= zone.lo - lead && x <= zone.hi + tail) return true;
        }
        return false;
    }

    void addZone(double x) {
        for (auto& zone : zones) {
            if (x >= zone.lo - ZONE_MERGE && x <= zone.hi + ZONE_MERGE) {
                zone.lo = std::min(zone.lo, x);
                zone.hi = std::max(zone.hi, x);
                return;
            }
        }
        if (zones.size() < ZONE_CAP) zones.push_back({ x, x });
    }

    // New attempt: forget the timing, keep the zones.
    void reset() {
        count = 0;
        lastPress = -1e9;
        offUntil = -1e9;
    }

    // New level: forget everything.
    void clearZones() {
        zones.clear();
        reset();
    }
};

}
