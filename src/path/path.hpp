#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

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
    int period = 0;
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

inline int gapFor(Kind kind, int cps, int floorTicks) {
    int const c = std::clamp(cps, CPS_MIN, CPS_MAX);
    double const perSecond = kind == Kind::Tap ? 240.0 : 120.0;
    return std::max(floorTicks, static_cast<int>(std::lround(perSecond / c)));
}

template <class Eval>
int searchPlan(Eval&& eval, std::vector<int>& plan, int horizon, int earliest, int gap, int limit) {
    struct Node {
        std::vector<int> at;
        int score;
        bool used;
    };
    static constexpr int backs[] = { 2, 5, 9, 1, 14, 20, 3, 28, 7, 40 };
    int const first = eval(plan);
    if (first >= horizon || first < 0) return first;
    std::vector<Node> nodes{ { plan, first, false } };
    std::size_t best = 0;
    int count = 1;
    if (!plan.empty()) {
        std::vector<int> const none;
        int const score = eval(none);
        ++count;
        if (score >= 0) {
            nodes.push_back({ none, score, false });
            if (score > nodes[best].score) best = nodes.size() - 1;
        }
    }
    while (count < limit && nodes[best].score < horizon) {
        int pick = -1;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (!nodes[i].used && (pick < 0 || nodes[i].score > nodes[pick].score)) pick = static_cast<int>(i);
        }
        if (pick < 0) break;
        nodes[pick].used = true;
        Node const parent = nodes[pick];
        for (int back : backs) {
            int const at = parent.score - back;
            if (at < earliest) continue;
            std::vector<int> child;
            for (int v : parent.at) {
                if (v <= at - gap) child.push_back(v);
            }
            child.push_back(at);
            bool seen = false;
            for (auto const& node : nodes) seen = seen || node.at == child;
            if (seen) continue;
            int const score = eval(child);
            if (score < 0) {
                plan = nodes[best].at;
                return nodes[best].score;
            }
            nodes.push_back({ child, score, false });
            if (score > nodes[best].score) best = nodes.size() - 1;
            if (++count >= limit || score >= horizon) break;
        }
    }
    plan = nodes[best].at;
    return nodes[best].score;
}

struct Controller {
    std::vector<int> plan;
    int age = 1 << 20;
    bool solid = false;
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

    void advance(int elapsed) {
        std::vector<int> next;
        for (int v : plan) {
            if (v - elapsed >= 0) next.push_back(v - elapsed);
            else if (v >= 0 && next.empty()) next.push_back(0);
        }
        plan.swap(next);
        age += elapsed;
    }

    bool due() {
        if (plan.empty() || plan.front() > 0) return false;
        plan.erase(plan.begin());
        return true;
    }

    void start(bool pressed) {
        plan.clear();
        age = 1 << 20;
        solid = false;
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
            quiet = std::min(2, quietTicksFor(horizon));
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
        int const comfort = std::clamp(comfortFor(horizon, strength, style.wall) + horizon * style.early / 100, 1, std::max(1, horizon - 1));
        if (keep > comfort) {
            armed = false;
            quiet = std::clamp(keep - comfort - 1, 0, std::min(2, quietTicksFor(horizon)));
            return 0;
        }
        int const other = eval(move);
        if (other < 0) return failed();
        int bestNow = other;
        int bestLater = -1;
        if (style.deep && kind == Kind::Hold && other < horizon) {
            static constexpr int tries[] = { 2, 3, 4, 6, 8, 12, 16, 24 };
            for (int j : tries) {
                if (j >= horizon) break;
                int const a = eval(Plan{ !held, j });
                if (a < 0) { strained = true; break; }
                bestNow = std::max(bestNow, a);
                if (a >= horizon) break;
                int const b = eval(Plan{ held, j });
                if (b < 0) { strained = true; break; }
                bestLater = std::max(bestLater, b);
                if (b >= horizon) break;
            }
        }
        if (style.deep && kind == Kind::Hold && bestNow < horizon && bestLater < horizon) {
            static constexpr int periods[] = { 3, 6, 12 };
            for (int p : periods) {
                if (p >= horizon) break;
                int const a = eval(Plan{ !held, -1, p });
                if (a < 0) { strained = true; break; }
                bestNow = std::max(bestNow, a);
                if (a >= horizon) break;
                int const b = eval(Plan{ held, -1, p });
                if (b < 0) { strained = true; break; }
                bestLater = std::max(bestLater, b);
                if (b >= horizon) break;
            }
        }
        if (style.deep && kind == Kind::Tap) {
            static constexpr int periods[] = { 12, 20, 30 };
            static constexpr int waits[] = { 3, 6, 10, 16 };
            for (int p : periods) {
                if (bestNow >= horizon) break;
                int const a = eval(Plan{ true, 0, p });
                if (a < 0) { strained = true; break; }
                bestNow = std::max(bestNow, a);
            }
            for (int j : waits) {
                if (j >= horizon || strained || bestLater >= horizon) break;
                for (int p : periods) {
                    int const b = eval(Plan{ false, j, p });
                    if (b < 0) { strained = true; break; }
                    bestLater = std::max(bestLater, b);
                    if (b >= horizon) break;
                }
            }
        }
        bool const better = bestNow >= horizon || bestNow > keep + std::min(marginFor(horizon), std::max(1, keep / 4));
        bool const go = better && (kind == Kind::Tap && style.deep
            ? bestNow > bestLater || (bestNow >= bestLater && keep <= minGap + 4)
            : bestNow >= bestLater);
        if (!go || dwell < gap) return 0;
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
