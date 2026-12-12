#include "unlock.hpp"
#include "phone.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

#if defined(GEODE_IS_ANDROID)
#include <EGL/egl.h>
#endif

using namespace geode::prelude;

namespace afterdav::unlock {

namespace {

constexpr char const* KEY_UNLOCK = "fps-unlock";
constexpr double UNLOCKED_INTERVAL = 1.0 / 1000.0;
constexpr char const* KEY_CAP = "fps-unlock-cap";
constexpr double EPSILON = 1e-5;
constexpr double PACE_FASTEST = 1.0 / 360.0;
constexpr double PACE_GAP = 0.25;
constexpr double SPIN_WINDOW = 0.0015;
constexpr int PACE_WINDOW = 30;
constexpr int SWAP_REFRESH = 60;

using Clock = std::chrono::steady_clock;

struct Pace {
    Clock::time_point released{};
    double average = 0.0;
    double spread = 0.0;
    double goal = 0.0;
    int frames = 0;
    bool started = false;
};

Pace g_pace;
int g_swapTick = 0;

bool g_applied = false;
double g_saved = 0.0;

void pace(int limit) {
    if (limit == CAP_AGGRESSIVE) {
        g_pace.started = false;
        return;
    }
    auto now = Clock::now();
    double const work = std::chrono::duration<double>(now - g_pace.released).count();
    if (!g_pace.started || work > PACE_GAP) {
        g_pace = Pace{};
        g_pace.started = true;
        g_pace.released = now;
        return;
    }
    if (limit > 0) {
        g_pace.goal = 1.0 / static_cast<double>(limit);
        g_pace.frames = 0;
    }
    else {
        if (g_pace.average <= 0.0) {
            g_pace.average = work;
        }
        g_pace.average += (work - g_pace.average) * 0.05;
        g_pace.spread += (std::abs(work - g_pace.average) - g_pace.spread) * 0.05;
        if (++g_pace.frames >= PACE_WINDOW || g_pace.goal <= 0.0) {
            g_pace.frames = 0;
            double const slowest = std::max(g_saved, PACE_FASTEST);
            double const next = std::clamp(g_pace.average + g_pace.spread * 1.5, PACE_FASTEST, slowest);
            if (g_pace.goal <= 0.0 || std::abs(next - g_pace.goal) > g_pace.goal * 0.04) {
                g_pace.goal = next;
            }
        }
    }
    auto const deadline = g_pace.released + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(g_pace.goal));
    double const remaining = std::chrono::duration<double>(deadline - now).count();
    if (remaining > SPIN_WINDOW) {
        std::this_thread::sleep_for(std::chrono::duration<double>(remaining - SPIN_WINDOW));
    }
    while ((now = Clock::now()) < deadline) {
        std::this_thread::yield();
    }
    g_pace.released = now;
}

}

bool supported() {
#if defined(GEODE_IS_ANDROID)
    return true;
#else
    return false;
#endif
}

bool on() {
    auto* mod = Mod::get();
    return supported() && mod && mod->hasSetting(KEY_UNLOCK) && mod->getSettingValue<bool>(KEY_UNLOCK);
}

void set(bool enabled) {
    auto* mod = Mod::get();
    if (supported() && mod && mod->hasSetting(KEY_UNLOCK)) {
        mod->setSettingValue<bool>(KEY_UNLOCK, enabled);
    }
}

int cap() {
    auto* mod = Mod::get();
    return mod && mod->hasSetting(KEY_CAP) ? static_cast<int>(mod->getSettingValue<int64_t>(KEY_CAP)) : 0;
}

void setCap(int value) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_CAP)) {
        mod->setSettingValue<int64_t>(KEY_CAP, value);
        g_pace = Pace{};
    }
}

void beginFrame() {
#if defined(GEODE_IS_ANDROID)
    auto* director = CCDirector::sharedDirector();
    if (!director || phone::coolActive()) {
        g_pace.started = false;
        return;
    }
    bool const wanted = on();
    int const limit = cap();
    if (!wanted && !g_applied) {
        return;
    }
    EGLDisplay const display = eglGetCurrentDisplay();
    double const current = director->getAnimationInterval();
    if (wanted) {
        if (display != EGL_NO_DISPLAY && (!g_applied || limit == CAP_AGGRESSIVE || ++g_swapTick >= SWAP_REFRESH)) {
            g_swapTick = 0;
            eglSwapInterval(display, 0);
        }
        if (std::abs(current - UNLOCKED_INTERVAL) > EPSILON) {
            g_saved = current;
            director->setAnimationInterval(UNLOCKED_INTERVAL);
        }
        g_applied = true;
        pace(limit);
        return;
    }
    if (display != EGL_NO_DISPLAY) {
        eglSwapInterval(display, 1);
    }
    if (g_saved > 0.0 && std::abs(current - UNLOCKED_INTERVAL) <= EPSILON) {
        director->setAnimationInterval(g_saved);
    }
    g_applied = false;
    g_pace.started = false;
#endif
}

double frameInterval(CCDirector* director) {
    if (!director) {
        return 0.0;
    }
    if (g_applied && g_saved > 0.0) {
        int const limit = cap();
        return limit > 0 ? std::max(g_saved, 1.0 / static_cast<double>(limit)) : g_saved;
    }
    return director->getAnimationInterval();
}

}
