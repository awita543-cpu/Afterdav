#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace dvpath {

constexpr int STRENGTH_MIN = 1;
constexpr int STRENGTH_MAX = 10;
constexpr int STRENGTH_DEFAULT = 5;
constexpr int MODE_SLOTS = 8;
constexpr int ACTION_ABORT = 2;
constexpr int BLIND_LIMIT = 24;
constexpr int CPS_MIN = 5;
constexpr int CPS_MAX = 150;
constexpr int TRIGGER_MIN = 2;
constexpr int TRIGGER_MAX = 50;
constexpr int TREMBLE_MAX = 100;
constexpr int JITTER_MAX = 8;
constexpr int WALL_CLOSE = 0;
constexpr int WALL_NORMAL = 1;
constexpr int WALL_FAR = 2;

enum class Kind { Hold, Tap };

struct Plan {
    bool press;
    int switchAfter;
};

struct Style {
    int wall = WALL_NORMAL;
    bool human = false;
    int tremble = 0;
    int jitter = 0;
    bool deep = true;
    bool steady = false;
    int prefer = 0;
    int early = 0;
};

struct Config {
    bool enabled = false;
    int strength = STRENGTH_DEFAULT;
    bool on[MODE_SLOTS] = {};
    int cps[MODE_SLOTS] = {};
    bool safe = false;
    bool quick = true;
    double trigger = 12.0;
    Style style;
};

inline int horizonFor(Kind kind, bool slowResponse, int strength, bool safe = false) {
    int const s = std::clamp(strength, STRENGTH_MIN, STRENGTH_MAX);
    int const base = kind == Kind::Tap ? 20 + 5 * s : (slowResponse ? 16 + 6 * s : 12 + 6 * s);
    return safe ? base * 125 / 100 : base;
}

inline int comfortFor(int horizon, int strength, int wall = WALL_NORMAL) {
    int const s = std::clamp(strength, STRENGTH_MIN, STRENGTH_MAX);
    int percent = 35 + 5 * s;
    if (wall == WALL_CLOSE) percent -= 8;
    if (wall == WALL_FAR) percent += 12;
    percent = std::clamp(percent, 12, 95);
    return std::max(1, horizon * percent / 100);
}

inline int marginFor(int horizon) {
    return std::max(1, horizon / 8);
}

inline int quietTicksFor(int horizon) {
    return std::max(1, horizon / 3);
}

inline int reachFor(int horizon, int minGap) {
    return std::max(horizon, std::min(minGap * 3, horizon * 2));
}

inline int gapFor(Kind kind, int cps, int floorTicks) {
    int const c = std::clamp(cps, CPS_MIN, CPS_MAX);
    double const perSecond = kind == Kind::Tap ? 240.0 : 120.0;
    return std::max(floorTicks, static_cast<int>(std::lround(perSecond / c)));
}

struct Controller {
    bool held = false;
    int dwell = 1 << 20;
    int quiet = 0;
    int blind = 0;
    int wait = 0;
    bool armed = false;
    int revert = 0;
    int extraGap = 0;
    bool strained = false;
    bool urgent = false;
    std::uint32_t seed = 0x9e3779b9u;

    void start(bool pressed) {
        held = pressed;
        dwell = 1 << 20;
        quiet = 0;
        blind = 0;
        wait = 0;
        armed = false;
        revert = 0;
        extraGap = 0;
        urgent = false;
    }

    void idle() {
        ++dwell;
        strained = false;
        if (wait > 0) --wait;
        if (quiet > 0) --quiet;
    }

    void sync(bool pressed) {
        if (held != pressed) {
            held = pressed;
            dwell = 0;
        }
    }

    void reseed(std::uint32_t value) {
        seed = value ? value : 0x9e3779b9u;
    }

    template <class Eval>
    int step(Eval&& eval, Kind kind, int horizon, int strength, int minGap, Style const& style = Style{}) {
        ++dwell;
        strained = false;
        if (kind == Kind::Tap && held) {
            held = false;
            dwell = 0;
            return -1;
        }
        bool back = false;
        if (revert > 0) {
            if (--revert > 0) return 0;
            back = true;
        }
        if (wait > 0 && !back) {
            --wait;
            return 0;
        }
        if (quiet > 0 && !back) {
            --quiet;
            return 0;
        }
        Plan const stay = kind == Kind::Tap ? Plan{ false, -1 } : Plan{ held, -1 };
        Plan const move = kind == Kind::Tap ? Plan{ true, 1 } : Plan{ !held, -1 };
        int const keep = eval(stay);
        if (keep < 0) return failed();
        blind = 0;
        urgent = keep < horizon;
        int const gap = minGap + (style.human ? extraGap : 0);
        if (back) {
            int const other = eval(move);
            if (other < 0) return failed();
            if (other >= std::min(horizon, keep) && dwell >= minGap) return flip();
            revert = 1;
            return 0;
        }
        if (keep >= horizon) {
            armed = false;
            quiet = style.steady ? std::min(3, quietTicksFor(horizon)) : quietTicksFor(horizon);
            if (kind == Kind::Hold && style.prefer != 0 && held != (style.prefer > 0) && dwell >= minGap) {
                int const other = eval(move);
                if (other >= comfortFor(horizon, strength, style.wall)) return flip();
            }
            if (style.human && style.tremble > 0 && kind == Kind::Hold && dwell >= minGap * 2 && chance(style.tremble / 8 + 1)) {
                int const other = eval(move);
                if (other < 0) return failed();
                if (other >= horizon) {
                    revert = std::max(minGap, 1 + static_cast<int>(next() % (2 + style.tremble / 40)));
                    return flip();
                }
            }
            return 0;
        }
        int const lead = minGap > 2 ? std::min(minGap, horizon / 4) : 0;
        int const comfort = std::clamp(comfortFor(horizon, strength, style.wall) + horizon * style.early / 100 + lead, 1, std::max(1, horizon - 1));
        if (keep > comfort) {
            armed = false;
            quiet = std::clamp(keep - comfort - 1, 0, quietTicksFor(horizon));
            return 0;
        }
        int const other = eval(move);
        if (other < 0) return failed();
        int bestNow = other;
        int bestLater = -1;
        if (style.deep && kind == Kind::Hold && other < horizon) {
            int const earliest = std::max(1, minGap - dwell);
            bool const paced = minGap > 2;
            int tries[] = { 2, 3, 4, 6, 8, 12, 16, 24,
                paced ? minGap : 2, paced ? minGap + 2 : 2, paced ? minGap * 3 / 2 : 2, paced ? minGap * 2 : 2, paced ? earliest : 2 };
            std::sort(std::begin(tries), std::end(tries));
            int previous = 0;
            for (int j : tries) {
                if (j >= horizon) break;
                if (j == previous) continue;
                previous = j;
                if (j >= minGap) {
                    int const a = eval(Plan{ !held, j });
                    if (a < 0) { strained = true; break; }
                    bestNow = std::max(bestNow, a);
                    if (a >= horizon) break;
                }
                if (j >= earliest) {
                    int const b = eval(Plan{ held, j });
                    if (b < 0) { strained = true; break; }
                    bestLater = std::max(bestLater, b);
                    if (b >= horizon) break;
                }
            }
        }
        bool const better = bestNow >= horizon || bestNow > keep + std::min(marginFor(horizon), std::max(1, keep / 4));
        bool const go = better && bestNow >= bestLater;
        bool const rescue = go && minGap > 2 && keep <= std::max(2, minGap / 3) && dwell >= std::max(2, minGap / 2);
        if (!go || (dwell < gap && !rescue)) return 0;
        if (style.human && !armed && keep > std::max(2, horizon / 5)) {
            int slack = std::max(0, (keep - marginFor(horizon) - 1) / 2);
            int delay = style.jitter > 0 ? static_cast<int>(next() % (style.jitter + 1)) : 0;
            if (style.tremble > 0 && chance(style.tremble / 2)) ++delay;
            delay = std::min(delay, slack);
            if (delay > 0) {
                armed = true;
                wait = delay - 1;
                return 0;
            }
        }
        return flip(style);
    }

private:
    int failed() {
        strained = true;
        quiet = 2;
        return ++blind >= BLIND_LIMIT ? ACTION_ABORT : 0;
    }

    int flip(Style const& style = Style{}) {
        held = !held;
        dwell = 0;
        armed = false;
        extraGap = style.human && style.jitter > 0 ? static_cast<int>(next() % (style.jitter + 1)) / 2 : 0;
        return held ? 1 : -1;
    }

    std::uint32_t next() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed;
    }

    bool chance(int percent) {
        return static_cast<int>(next() % 100) < std::clamp(percent, 0, 100);
    }
};

}
