#include "stats.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace afterdav::hud {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int WINDOW = 300;
constexpr int WARMUP = 20;
constexpr float BUCKET_MS = 125.f;
constexpr float MAX_GAP_MS = 1000.f;

struct State {
    Clock::time_point last{};
    bool primed = false;
    std::array<float, WINDOW> frames{};
    int count = 0;
    int head = 0;
    int warmup = 0;
    float worst = 0.f;
    float best = 0.f;
    int stutters = 0;
    float smooth = 0.f;
    std::array<float, HISTORY> history{};
    int historyHead = 0;
    float bucketMs = 0.f;
    int bucketFrames = 0;
};

State g;

int toFps(float ms) {
    return ms > 0.f ? static_cast<int>(std::lround(1000.f / ms)) : 0;
}

}

void reset() {
    g = State{};
}

void frame() {
    auto const now = Clock::now();
    if (!g.primed) {
        g.primed = true;
        g.last = now;
        return;
    }
    float const ms = std::chrono::duration<float, std::milli>(now - g.last).count();
    g.last = now;
    if (ms <= 0.f || ms > MAX_GAP_MS) {
        return;
    }
    if (g.warmup < WARMUP) {
        ++g.warmup;
        g.smooth = ms;
        return;
    }
    if (ms > g.smooth * 2.f && ms > 20.f) {
        ++g.stutters;
    }
    g.smooth += (ms - g.smooth) * 0.08f;
    g.worst = std::max(g.worst, ms);
    g.best = g.best > 0.f ? std::min(g.best, ms) : ms;
    g.frames[g.head] = ms;
    g.head = (g.head + 1) % WINDOW;
    g.count = std::min(g.count + 1, WINDOW);
    g.bucketMs += ms;
    ++g.bucketFrames;
    if (g.bucketMs >= BUCKET_MS) {
        g.history[g.historyHead] = 1000.f * static_cast<float>(g.bucketFrames) / g.bucketMs;
        g.historyHead = (g.historyHead + 1) % HISTORY;
        g.bucketMs = 0.f;
        g.bucketFrames = 0;
    }
}

Snapshot snapshot() {
    Snapshot result;
    if (g.count == 0) {
        return result;
    }
    std::array<float, WINDOW> sorted = g.frames;
    float total = 0.f;
    for (int index = 0; index < g.count; ++index) {
        total += sorted[index];
    }
    int const slow = std::max(1, g.count / 100);
    std::nth_element(sorted.begin(), sorted.begin() + (g.count - slow), sorted.begin() + g.count);
    float slowTotal = 0.f;
    for (int index = g.count - slow; index < g.count; ++index) {
        slowTotal += sorted[index];
    }
    result.fps = toFps(g.smooth);
    result.low = toFps(g.worst);
    result.high = toFps(g.best);
    result.average = toFps(total / static_cast<float>(g.count));
    result.onePercent = toFps(slowTotal / static_cast<float>(slow));
    result.stutters = g.stutters;
    result.frameMs = g.smooth;
    return result;
}

std::array<float, HISTORY> const& history() {
    return g.history;
}

int historyHead() {
    return g.historyHead;
}

}
