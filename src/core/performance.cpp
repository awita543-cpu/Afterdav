#include "turbo/unlock.hpp"
#include "core/afterdav.hpp"
#include "core/delay_search.hpp"
#include <algorithm>

#ifdef GEODE_IS_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <timeapi.h>
#endif

using namespace geode::prelude;

namespace afterdav {

FrameGuard frameGuard;

bool perfProtectionOn() {
    static bool enabled = false;
    static unsigned stamp = 0;
    static bool loaded = false;
    auto* director = CCDirector::sharedDirector();
    unsigned const frame = director ? director->getTotalFrames() : 0u;
    if (!loaded || frame - stamp >= 30u) {
        loaded = true;
        stamp = frame;
        enabled = Mod::get()->getSettingValue<bool>("perf-protection");
    }
    return enabled;
}

void sampleFrameGuard(int currentTickWindow) {
    auto const now = std::chrono::steady_clock::now();
    if (now - frameGuard.lastSample < std::chrono::milliseconds(3)) {
        return;
    }
    frameGuard.lastSample = now;
    static std::chrono::steady_clock::time_point settingStamp;
    static bool protectionOn = false;
    if (now - settingStamp > std::chrono::milliseconds(500)) {
        settingStamp = now;
        protectionOn = perfProtectionOn();
    }
    if (!protectionOn) {
        frameGuard.lateness = 1.0;
        frameGuard.scale = 1.0;
        return;
    }
    auto* cocosDirector = CCDirector::get();
    if (!cocosDirector) {
        return;
    }
    double interval = afterdav::unlock::frameInterval(cocosDirector) * 1000.0;
    if (!(interval > 1.0 && interval < 100.0)) {
        interval = 16.6;
    }
    interval = std::max(interval, 1000.0 / 60.0);
    double const frameMilliseconds = cocosDirector->getDeltaTime() * 1000.0;
    if (!(frameMilliseconds > 0.0) || frameMilliseconds > 1000.0) {
        return;
    }
    frameGuard.lateness = frameGuard.lateness * 0.9 + (frameMilliseconds / interval) * 0.1;
    double const target = frameGuard.lateness <= 1.15
        ? 1.0
        : std::clamp(1.15 / frameGuard.lateness, 0.35, 1.0);
    double const tickScale = tickBudgetScale(currentTickWindow);
    frameGuard.scale = (target < frameGuard.scale ? target : std::min(1.0, frameGuard.scale + 0.01)) * (0.5 + 0.5 * tickScale);
}

}

#ifdef GEODE_IS_WINDOWS
$on_mod(Loaded) {
    timeBeginPeriod(1);
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
}
#endif
