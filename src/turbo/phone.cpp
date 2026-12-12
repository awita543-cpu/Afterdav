#include "phone.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/PauseLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/cocos/platform/CCGL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

#if defined(GEODE_IS_ANDROID)
#include <jni.h>
#include <android/native_activity.h>
#include <android/battery.h>
#endif

using namespace geode::prelude;

namespace afterflow::phone {

namespace {

constexpr char const* KEY_TEXTURES = "turbo-tex16";
constexpr char const* KEY_COOL = "turbo-cool";
constexpr char const* KEY_COOL_FPS = "turbo-cool-fps";
constexpr char const* KEY_BUFFER = "turbo-buffer16";
constexpr unsigned CONFIG_FRAMES = 30;
constexpr double INTERVAL_EPSILON = 1e-5;

struct State {
    bool configLoaded = false;
    unsigned configTick = 0;
    bool textures = false;
    bool cool = false;
    int coolFps = 30;
    bool buffer = false;

    bool formatSaved = false;
    CCTexture2DPixelFormat savedFormat = kCCTexture2DPixelFormat_RGBA8888;
    bool formatApplied = false;

    bool capped = false;
    double savedInterval = 0.0;
    double appliedInterval = 0.0;

    bool ditherOff = false;
};

State g;

void refreshConfig(bool force) {
    if (!force && g.configLoaded && (++g.configTick % CONFIG_FRAMES) != 0) {
        return;
    }
    auto* mod = Mod::get();
    if (!mod) {
        return;
    }
    g.configLoaded = true;
    g.textures = mod->hasSetting(KEY_TEXTURES) && mod->getSettingValue<bool>(KEY_TEXTURES);
    g.cool = mod->hasSetting(KEY_COOL) && mod->getSettingValue<bool>(KEY_COOL);
    g.coolFps = mod->hasSetting(KEY_COOL_FPS)
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_COOL_FPS)), COOL_MIN, COOL_MAX)
        : 30;
    g.buffer = mod->hasSetting(KEY_BUFFER) && mod->getSettingValue<bool>(KEY_BUFFER);
}

void writeBool(char const* key, bool value) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(key)) {
        mod->setSettingValue<bool>(key, value);
    }
    refreshConfig(true);
}

bool idleScreen() {
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return false;
    }
    if (LevelEditorLayer::get()) {
        return false;
    }
    auto* play = PlayLayer::get();
    if (!play) {
        return true;
    }
    auto* scene = director->getRunningScene();
    if (!scene) {
        return false;
    }
    return scene->getChildByType<PauseLayer>(0) != nullptr;
}

void releaseCap(CCDirector* director) {
    if (!g.capped) {
        return;
    }
    g.capped = false;
    if (director && g.savedInterval > 0.0) {
        double const current = director->getAnimationInterval();
        if (std::abs(current - g.appliedInterval) < INTERVAL_EPSILON) {
            director->setAnimationInterval(g.savedInterval);
        }
    }
    g.savedInterval = 0.0;
    g.appliedInterval = 0.0;
}

void updateCool() {
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return;
    }
    if (!g.cool || !idleScreen()) {
        releaseCap(director);
        return;
    }
    double const wanted = 1.0 / static_cast<double>(g.coolFps);
    double const current = director->getAnimationInterval();
    if (!(current > 0.0) || !std::isfinite(current)) {
        return;
    }
    if (g.capped && std::abs(current - g.appliedInterval) > INTERVAL_EPSILON) {
        g.savedInterval = current;
        g.capped = false;
    }
    if (!g.capped) {
        if (current >= wanted - INTERVAL_EPSILON) {
            return;
        }
        if (g.savedInterval <= 0.0) {
            g.savedInterval = current;
        }
        director->setAnimationInterval(wanted);
        g.appliedInterval = wanted;
        g.capped = true;
        return;
    }
    if (std::abs(g.appliedInterval - wanted) > INTERVAL_EPSILON) {
        if (g.savedInterval <= wanted - INTERVAL_EPSILON) {
            director->setAnimationInterval(wanted);
            g.appliedInterval = wanted;
        }
        else {
            releaseCap(director);
        }
    }
}

void updateDither() {
    if (g.buffer && !g.ditherOff) {
        glDisable(GL_DITHER);
        g.ditherOff = true;
    }
    else if (!g.buffer && g.ditherOff) {
        glEnable(GL_DITHER);
        g.ditherOff = false;
    }
}

}

void applyTextureFormat() {
    refreshConfig(true);
    if (!g.formatSaved) {
        g.savedFormat = CCTexture2D::defaultAlphaPixelFormat();
        g.formatSaved = true;
    }
    if (g.textures && !g.formatApplied) {
        CCTexture2D::setDefaultAlphaPixelFormat(kCCTexture2DPixelFormat_RGBA4444);
        g.formatApplied = true;
    }
    else if (!g.textures && g.formatApplied) {
        CCTexture2D::setDefaultAlphaPixelFormat(g.savedFormat);
        g.formatApplied = false;
    }
}

bool texturesOn() {
    refreshConfig(false);
    return g.textures;
}

void setTextures(bool enabled) {
    writeBool(KEY_TEXTURES, enabled);
    applyTextureFormat();
}

bool coolOn() {
    refreshConfig(false);
    return g.cool;
}

void setCool(bool enabled) {
    writeBool(KEY_COOL, enabled);
}

int coolFps() {
    refreshConfig(false);
    return g.coolFps;
}

void setCoolFps(int fps) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_COOL_FPS)) {
        mod->setSettingValue<int64_t>(KEY_COOL_FPS, std::clamp(fps, COOL_MIN, COOL_MAX));
    }
    refreshConfig(true);
}

bool coolActive() {
    return g.capped;
}

bool bufferOn() {
    refreshConfig(false);
    return g.buffer;
}

void setBuffer(bool enabled) {
    writeBool(KEY_BUFFER, enabled);
}

void enterBackground() {
    releaseCap(CCDirector::sharedDirector());
}

void enterForeground() {
    releaseCap(CCDirector::sharedDirector());
    g.ditherOff = false;
    g.configLoaded = false;
}

void beginFrame() {
    refreshConfig(false);
    updateCool();
    updateDither();
}

int temperatureCelsius() {
#if defined(GEODE_IS_ANDROID)
    try {
        auto* env = geode::android::getJNIEnv();
        if (!env) return -1;
        auto* activity = geode::android::getActivity();
        if (!activity) return -1;
        jclass activityClass = env->GetObjectClass(activity);
        if (!activityClass) return -1;
        jmethodID getSystemService = env->GetMethodID(activityClass, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
        if (!getSystemService) return -1;
        jstring batteryService = env->NewStringUTF("batterymanager");
        jobject batteryManager = env->CallObjectMethod(activity, getSystemService, batteryService);
        env->DeleteLocalRef(batteryService);
        if (!batteryManager) return -1;
        jclass batteryManagerClass = env->GetObjectClass(batteryManager);
        if (!batteryManagerClass) return -1;
        jmethodID getIntProperty = env->GetMethodID(batteryManagerClass, "getIntProperty", "(I)I");
        if (!getIntProperty) return -1;
        jint temperature = env->CallIntMethod(batteryManager, getIntProperty, 4);
        return static_cast<int>(temperature / 10);
    }
    catch (...) {
        return -1;
    }
#elif defined(GEODE_IS_IOS)
    return -1;
#else
    return -1;
#endif
}

}

$on_mod(Loaded) {
    afterflow::phone::applyTextureFormat();
}
