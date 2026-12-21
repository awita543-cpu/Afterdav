#include "../src/path/path.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

struct Corridor {
    std::function<double(int)> center;
    double width;
    bool inside(double y, int t) const { return std::abs(y - center(t)) < width * 0.5; }
};

struct Result {
    bool survived;
    int ticks;
    int switches;
    int evals;
    long cost;
    double meanOffset;
    double maxOffset;
};

Result run(Corridor const& c, int strength, int ticks, bool startHeld, dvpath::Style style = dvpath::Style{}, int minGap = 1) {
    double y = c.center(0);
    bool held = startHeld;
    dvpath::Controller ctl;
    ctl.start(held);
    int const horizon = dvpath::horizonFor(dvpath::Kind::Hold, false, strength);
    Result r{ true, 0, 0, 0, 0, 0.0, 0.0 };
    for (int t = 0; t < ticks; ++t) {
        ctl.sync(held);
        auto eval = [&](dvpath::Plan p) {
            ++r.evals;
            auto fin = [&](int v) { r.cost += v + 1; return v; };
            double yy = y;
            for (int i = 0; i < horizon; ++i) {
                bool const down = p.switchAfter >= 0 && i >= p.switchAfter ? !p.press : p.press;
                yy += down ? 1.0 : -1.0;
                if (!c.inside(yy, t + i + 1)) return fin(i);
            }
            return fin(horizon);
        };
        int const a = ctl.step(eval, dvpath::Kind::Hold, horizon, strength, minGap, style);
        assert(a != dvpath::ACTION_ABORT);
        if (a != 0) {
            held = a > 0;
            ++r.switches;
        }
        y += held ? 1.0 : -1.0;
        if (!c.inside(y, t + 1)) {
            r.survived = false;
            r.ticks = t;
            return r;
        }
        double const off = std::abs(y - c.center(t + 1));
        r.meanOffset += off / ticks;
        r.maxOffset = std::max(r.maxOffset, off);
    }
    r.ticks = ticks;
    return r;
}

int main() {
    struct Case { char const* name; Corridor c; };
    Case cases[] = {
        { "straight w60", { [](int) { return 0.0; }, 60 } },
        { "straight w24", { [](int) { return 0.0; }, 24 } },
        { "tight w12", { [](int) { return 0.0; }, 12 } },
        { "ascending 0.5 w40", { [](int t) { return 0.5 * t; }, 40 } },
        { "descending 0.8 w30", { [](int t) { return -0.8 * t; }, 30 } },
        { "steep 0.9 w20", { [](int t) { return 0.9 * t; }, 20 } },
        { "sine a40 w36", { [](int t) { return 40.0 * std::sin(t / 60.0); }, 36 } },
        { "sine a50 w30", { [](int t) { return 50.0 * std::sin(t / 70.0); }, 30 } },
        { "step up 40", { [](int t) { return t < 400 ? 0.0 : (t < 440 ? (t - 400) : 40.0); }, 40 } },
        { "saw w28", { [](int t) { return 60.0 * (std::fmod(t, 160.0) < 80 ? std::fmod(t, 160.0) / 80.0 : 2.0 - std::fmod(t, 160.0) / 80.0); }, 28 } },
    };
    int failures = 0;
    for (auto const& cs : cases) {
        for (int strength : { 1, 5, 10 }) {
            for (bool start : { true, false }) {
                Result r = run(cs.c, strength, 3000, start);
                printf("%-20s s=%2d start=%d  %s  ticks=%4d switches=%4d ghostTicks/tick=%.1f meanOff=%.1f maxOff=%.1f\n", cs.name, strength, start,
                    r.survived ? "OK  " : "DEAD", r.ticks, r.switches, r.cost / 3000.0, r.meanOffset, r.maxOffset);
                failures += r.survived ? 0 : 1;
            }
        }
    }
    {
        Corridor hard[] = {
            { [](int t) { return 14.0 * std::sin(t / 9.0); }, 9 },
            { [](int t) { return 20.0 * std::sin(t / 14.0) + 8.0 * std::sin(t / 5.0); }, 12 },
            { [](int t) { return 30.0 * (std::fmod(t, 60.0) < 30 ? std::fmod(t, 60.0) / 30.0 : 2.0 - std::fmod(t, 60.0) / 30.0); }, 8 },
        };
        int shallowDead = 0, deepDead = 0;
        for (auto const& c : hard) {
            for (int strength : { 3, 5, 8, 10 }) {
                dvpath::Style a; a.deep = false;
                dvpath::Style b; b.deep = true;
                shallowDead += run(c, strength, 3000, true, a).survived ? 0 : 1;
                deepDead += run(c, strength, 3000, true, b).survived ? 0 : 1;
            }
        }
        printf("hard corridors: shallow dead=%d deep dead=%d\n", shallowDead, deepDead);
        if (deepDead > shallowDead) failures += 1;
    }
    dvpath::Style human;
    human.human = true;
    human.tremble = 60;
    human.jitter = 3;
    for (auto const& cs : cases) {
        for (int strength : { 5, 10 }) {
            for (int wall : { dvpath::WALL_NORMAL, dvpath::WALL_FAR }) {
                human.wall = wall;
                Result r = run(cs.c, strength, 3000, true, human, 1);
                printf("human %-14s s=%2d wall=%d  %s  switches=%4d\n", cs.name, strength, wall, r.survived ? "OK  " : "DEAD", r.switches);
                if (!r.survived && std::string(cs.name) != "tight w12" && std::string(cs.name) != "steep 0.9 w20") failures += 1;
            }
        }
    }
    printf("failures: %d\n", failures);
    return failures ? 1 : 0;
}
