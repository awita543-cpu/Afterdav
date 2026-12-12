#include "unlock.hpp"
#include "phone.hpp"

#include <cmath>

#if defined(GEODE_IS_ANDROID)
#include <EGL/egl.h>
#endif

using namespace geode::prelude;

namespace afterdav::unlock {

namespace {

constexpr char const* KEY_UNLOCK = "fps-unlock";
constexpr double UNLOCKED_INTERVAL = 1.0 / 1000.0;
constexpr double EPSILON = 1e-5;

bool g_applied = false;
double g_saved = 0.0;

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

void beginFrame() {
#if defined(GEODE_IS_ANDROID)
    auto* director = CCDirector::sharedDirector();
    if (!director || phone::coolActive()) {
        return;
    }
    bool const wanted = on();
    if (!wanted && !g_applied) {
        return;
    }
    EGLDisplay const display = eglGetCurrentDisplay();
    double const current = director->getAnimationInterval();
    if (wanted) {
        if (display != EGL_NO_DISPLAY) {
            eglSwapInterval(display, 0);
        }
        if (std::abs(current - UNLOCKED_INTERVAL) > EPSILON) {
            g_saved = current;
            director->setAnimationInterval(UNLOCKED_INTERVAL);
        }
        g_applied = true;
        return;
    }
    if (display != EGL_NO_DISPLAY) {
        eglSwapInterval(display, 1);
    }
    if (g_saved > 0.0 && std::abs(current - UNLOCKED_INTERVAL) <= EPSILON) {
        director->setAnimationInterval(g_saved);
    }
    g_applied = false;
#endif
}

double frameInterval(CCDirector* director) {
    if (!director) {
        return 0.0;
    }
    if (g_applied && g_saved > 0.0) {
        return g_saved;
    }
    return director->getAnimationInterval();
}

}
