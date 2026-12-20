#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace afterdav::timing {

struct Window {
    double start = 0.0;
    double end = 0.0;
};

struct Pick {
    int tick = 0;
    bool exact = false;
    double margin = 0.0;
};

inline Pick pickTick(Window window, int minTick = 0) {
    if (window.end < window.start) {
        return { minTick, false, -1.0 };
    }
    double const first = std::ceil(std::max(window.start, static_cast<double>(minTick)) - 1e-9);
    double const last = std::floor(window.end + 1e-9);
    if (first <= last) {
        double const middle = 0.5 * (window.start + window.end);
        double const best = std::clamp(std::floor(middle + 0.5 - 1e-9), first, last);
        return { static_cast<int>(best), true, std::min(best - window.start, window.end - best) };
    }
    double const below = std::floor(window.end);
    double const above = std::ceil(window.start);
    bool const useBelow = (window.start - below) <= (above - window.end);
    double const nearest = useBelow ? below : above;
    return { std::max(minTick, static_cast<int>(nearest)), false, -std::min(window.start - below, above - window.end) };
}

struct DupGuard {
    std::uintptr_t lastObject = 0;
    std::int64_t lastTick = -1000000;
    bool accept(std::uintptr_t object, std::int64_t tick, int cooldownTicks) {
        std::int64_t const elapsed = tick - lastTick;
        if (object == lastObject && elapsed >= 0 && elapsed < cooldownTicks) {
            return false;
        }
        lastObject = object;
        lastTick = tick;
        return true;
    }
};

inline bool teleported(double previousX, double previousY, double x, double y, double maxStep) {
    return std::fabs(x - previousX) > maxStep || std::fabs(y - previousY) > maxStep;
}

struct TickEstimator {
    static constexpr int SIZE = 7;
    std::array<float, SIZE> samples {};
    int count = 0;
    int next = 0;

    void reset() {
        count = 0;
        next = 0;
    }

    void push(float value) {
        samples[next] = value;
        next = (next + 1) % SIZE;
        count = std::min(count + 1, SIZE);
    }

    bool stable(float& result) const {
        if (count < 5) {
            return false;
        }
        std::array<float, SIZE> sorted = samples;
        std::sort(sorted.begin(), sorted.begin() + count);
        float const middle = sorted[count / 2];
        if (!(middle > 0.f)) {
            return false;
        }
        int close = 0;
        for (int index = 0; index < count; ++index) {
            if (std::fabs(samples[index] - middle) <= middle * 0.08f) {
                ++close;
            }
        }
        if (close * 10 < count * 7) {
            return false;
        }
        result = middle;
        return true;
    }
};

struct TickUpdate {
    float length = 0.f;
    bool changed = false;
};

inline TickUpdate trackTick(TickEstimator& estimator, float current, float dt) {
    if (!(dt > 0.f)) {
        return { current, false };
    }
    estimator.push(dt);
    if (!(current > 0.f)) {
        return { dt, true };
    }
    if (std::fabs(dt - current) < current * 0.03f) {
        return { current * 0.9f + dt * 0.1f, false };
    }
    float stable = 0.f;
    if (estimator.stable(stable) && std::fabs(stable - current) > current * 0.03f) {
        return { stable, true };
    }
    return { current, false };
}

inline bool wholeStep(float dt, float length) {
    return !(length > 0.f) || dt >= length * 0.6f;
}

inline double stepFraction(double traveled, double stepTravel) {
    if (std::fabs(stepTravel) < 0.01) {
        return 0.0;
    }
    double const raw = traveled / stepTravel;
    if (raw < -0.05 || raw > 1.25) {
        return 0.0;
    }
    return std::clamp(raw, 0.0, 0.999);
}

struct Motion {
    double stepX = 0.0;
    double stepY = 0.0;
    int samples = 0;

    void reset() {
        stepX = 0.0;
        stepY = 0.0;
        samples = 0;
    }

    bool primed() const {
        return samples >= 8;
    }

    bool jumped(double dx, double dy, double velocityStep, double hintX) const {
        double const floorStep = primed() ? 20.0 : 48.0;
        double const limitX = std::max({ floorStep, 8.0 * stepX, 8.0 * std::fabs(hintX) });
        double const limitY = std::max({ floorStep, 8.0 * stepY, 4.0 * std::fabs(velocityStep), 3.0 * std::max(stepX, std::fabs(hintX)) });
        return std::fabs(dx) > limitX || std::fabs(dy) > limitY;
    }

    void learn(double dx, double dy) {
        double const rate = samples < 8 ? 0.25 : 0.08;
        stepX += (std::fabs(dx) - stepX) * rate;
        stepY += (std::fabs(dy) - stepY) * rate;
        ++samples;
    }
};

struct TickClock {
    double progress = 0.0;
    double total = 0.0;
    double abandoned = 0.0;
    bool carry = false;
    bool startsTick = false;
    bool endsTick = false;

    void reset() {
        progress = 0.0;
        total = 0.0;
        abandoned = 0.0;
        carry = false;
        startsTick = false;
        endsTick = false;
    }

    void advance(double dt, double length) {
        abandoned = 0.0;
        if (!(length > 0.0)) {
            progress = 0.0;
            total = dt;
            carry = false;
            startsTick = true;
            endsTick = true;
            return;
        }
        if (carry && dt >= length * 0.6 && progress + dt > length * 1.05) {
            abandoned = progress;
            progress = 0.0;
            carry = false;
        }
        startsTick = progress <= 1e-9;
        progress += dt;
        if (progress >= length * 0.99) {
            total = progress;
            progress = 0.0;
            carry = false;
            endsTick = true;
            return;
        }
        endsTick = false;
        total = 0.0;
        carry = dt >= length * 0.6;
    }

    double fraction(double length) const {
        if (!(length > 0.0) || progress <= 1e-9) {
            return 0.0;
        }
        return std::clamp(progress / length, 0.0, 0.999);
    }
};

inline double quantizeFraction(double fraction, double step = 1.0 / 128.0) {
    if (!(fraction > 0.0)) {
        return 0.0;
    }
    return std::clamp(std::round(fraction / step) * step, 0.0, 0.999);
}

struct SubWindow {
    double start = 0.0;
    double end = 0.0;
    bool found = false;
};

template <typename Safe>
inline double bisectEdge(double unsafe, double safe, double resolution, int maxProbes, Safe&& isSafe, int* probes) {
    double lo = unsafe;
    double hi = safe;
    for (int index = 0; index < maxProbes && std::fabs(hi - lo) > resolution; ++index) {
        double const middle = 0.5 * (lo + hi);
        if (probes) {
            ++*probes;
        }
        if (isSafe(middle)) {
            hi = middle;
        }
        else {
            lo = middle;
        }
    }
    return hi;
}

inline double windowCenter(double left, double right) {
    return 0.5 * (left + right);
}

inline double foldTickCost(double average, double elapsedMs, int ticks) {
    if (ticks < 8 || !(elapsedMs >= 0.0)) {
        return average;
    }
    double const sample = elapsedMs / static_cast<double>(ticks);
    return average > 0.0 ? average + (sample - average) * 0.2 : sample;
}

inline double workFloorMs(double tickMs, int ticks, double factor, double cap) {
    if (!(tickMs > 0.0) || ticks <= 0) {
        return 0.0;
    }
    return std::clamp(tickMs * static_cast<double>(ticks) * factor, 0.0, cap);
}

}
