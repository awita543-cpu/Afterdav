#pragma once

#include <algorithm>

namespace dvpath {

constexpr int STRENGTH_MIN = 1;
constexpr int STRENGTH_MAX = 10;
constexpr int STRENGTH_DEFAULT = 5;
constexpr int MODE_SLOTS = 8;
constexpr int ACTION_ABORT = 2;
constexpr int BLIND_LIMIT = 8;

enum class Kind { Hold, Tap };

struct Plan {
    bool press;
    int switchAfter;
};

struct Config {
    bool enabled = false;
    int strength = STRENGTH_DEFAULT;
    bool on[MODE_SLOTS] = {};
};

inline int horizonFor(Kind kind, bool slowResponse, int strength) {
    int const s = std::clamp(strength, STRENGTH_MIN, STRENGTH_MAX);
    if (kind == Kind::Tap) return 20 + 5 * s;
    return slowResponse ? 16 + 6 * s : 8 + 4 * s;
}

inline int comfortFor(int horizon, int strength) {
    int const s = std::clamp(strength, STRENGTH_MIN, STRENGTH_MAX);
    return std::max(1, horizon * (35 + 5 * s) / 100);
}

inline int marginFor(int horizon) {
    return std::max(1, horizon / 8);
}

inline int quietTicksFor(int horizon) {
    return std::max(1, horizon / 3);
}

struct Controller {
    bool held = false;
    int dwell = 1 << 20;
    int quiet = 0;
    int blind = 0;

    void start(bool pressed) {
        held = pressed;
        dwell = 1 << 20;
        quiet = 0;
        blind = 0;
    }

    void sync(bool pressed) {
        if (held != pressed) {
            held = pressed;
            dwell = 0;
        }
    }

    template <class Eval>
    int step(Eval&& eval, Kind kind, int horizon, int strength, int minGap) {
        ++dwell;
        if (kind == Kind::Tap && held) {
            held = false;
            dwell = 0;
            return -1;
        }
        if (quiet > 0) {
            --quiet;
            return 0;
        }
        Plan const stay = kind == Kind::Tap ? Plan{ false, -1 } : Plan{ held, -1 };
        Plan const move = kind == Kind::Tap ? Plan{ true, 1 } : Plan{ !held, -1 };
        int const keep = eval(stay);
        if (keep < 0) return failed();
        blind = 0;
        if (keep >= horizon) {
            quiet = quietTicksFor(horizon);
            return 0;
        }
        int const comfort = comfortFor(horizon, strength);
        if (keep > comfort) {
            quiet = std::clamp(keep - comfort - 1, 0, quietTicksFor(horizon));
            return 0;
        }
        int const other = eval(move);
        if (other < 0) return failed();
        bool const go = other >= horizon || other > keep + marginFor(horizon);
        if (!go || dwell < minGap) return 0;
        held = !held;
        dwell = 0;
        return held ? 1 : -1;
    }

private:
    int failed() {
        quiet = 2;
        return ++blind >= BLIND_LIMIT ? ACTION_ABORT : 0;
    }
};

}
