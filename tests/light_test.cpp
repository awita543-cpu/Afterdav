#include "../src/bismuth/lightplan.hpp"

#include <cassert>
#include <chrono>
#include <cstdio>

using namespace afterdav::bismuth::light;

Entry portal(float x, int id, int family = 2, bool cullable = true, float y = 0.f) {
    return Entry{ x, y, id, family, 0, PORTAL_REACH, PORTAL_RISE, cullable };
}

std::size_t hiddenOf(std::vector<Entry> const& entries) {
    std::size_t total = 0;
    for (auto const leader : plan(entries)) {
        total += leader != NO_LEADER;
    }
    return total;
}

int main() {
    std::vector<Entry> row;
    for (int index = 0; index < 50; ++index) {
        row.push_back(portal(index * 5.f, 13));
    }
    assert(hiddenOf(row) == 49);
    assert(hiddenOf({ portal(0, 13), portal(30, 12), portal(60, 13) }) == 0);
    assert(hiddenOf({ portal(0, 13), portal(400, 13) }) == 0);
    assert(hiddenOf({ portal(0, 13), portal(10, 13, 2, true, 200.f) }) == 0);
    assert(hiddenOf({ portal(0, 13), portal(10, 101, 3), portal(20, 13) }) == 1);
    assert(hiddenOf({ portal(0, 13), portal(10, 13, 2, false), portal(20, 13) }) == 0);
    std::vector<Entry> pile;
    for (int index = 0; index < 500; ++index) {
        pile.push_back(Entry{ 1.f, 1.f, 1614, -1614, 0, PICKUP_REACH, PICKUP_REACH, true });
    }
    assert(hiddenOf(pile) == 499);
    std::vector<Entry> big;
    for (int index = 0; index < 100000; ++index) {
        big.push_back(portal(index * 3.f, 13));
    }
    auto const begin = std::chrono::steady_clock::now();
    auto const hidden = hiddenOf(big);
    double const ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    std::printf("ok, 100000 portals planned in %.1f ms, %zu hidden\n", ms, hidden);
}
