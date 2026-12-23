#include "unlock.hpp"
#include "phone.hpp"
#include "bismuth/bismuth.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

#if defined(GEODE_IS_WINDOWS)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#elif defined(GEODE_IS_MACOS)
#include <OpenGL/OpenGL.h>
#elif defined(GEODE_IS_ANDROID)
#include <EGL/egl.h>
#include <dlfcn.h>
#include <jni.h>
#elif defined(GEODE_IS_IOS)
#include <objc/message.h>
#include <objc/runtime.h>
#endif

using namespace geode::prelude;

namespace afterdav::unlock {

namespace {

constexpr char const* KEY_UNLOCK = "fps-unlock";
constexpr double UNLOCKED_INTERVAL = 1.0 / 100000.0;
constexpr char const* KEY_CAP = "fps-unlock-cap";
constexpr double EPSILON = 1e-9;
constexpr double PACE_FASTEST = 1.0 / 100000.0;
constexpr double PACE_GAP = 0.25;
constexpr double SPIN_WINDOW = 0.0015;
constexpr int PACE_WINDOW = 30;
constexpr int SWAP_REFRESH = 60;
constexpr char const* KEY_VSYNC = "aggressive-vsync";
constexpr double VSYNC_INTERVAL = 1.0 / 1000.0;
constexpr double VSYNC_IGNORED_FPS = 450.0;
constexpr int VSYNC_SETTLE = 90;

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

struct Steady {
    bool applied = false;
    bool ignored = false;
    bool started = false;
    double saved = 0.0;
    double goal = 0.0;
    double average = 0.0;
    int tick = 0;
    int frames = 0;
    int savedSwap = -1;
    int hzTick = 0;
    float hz = 0.f;
    int modeTick = 0;
    double modeInterval = 0.0;
    Clock::time_point last{};
};

Steady g_vs;

struct VsyncRead {
    bool loaded = false;
    bool enabled = false;
};

VsyncRead g_vsyncRead;

#if defined(GEODE_IS_ANDROID)

jobject acquireDisplay(JNIEnv* env) {
    auto const clear = [env]() {
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
    };
    jclass thread = env->FindClass("android/app/ActivityThread");
    clear();
    jobject app = nullptr;
    if (thread) {
        jmethodID current = env->GetStaticMethodID(thread, "currentApplication", "()Landroid/app/Application;");
        clear();
        if (current) {
            app = env->CallStaticObjectMethod(thread, current);
            clear();
        }
    }
    jobject service = nullptr;
    jobject display = nullptr;
    if (app) {
        jclass context = env->FindClass("android/content/Context");
        clear();
        jmethodID getService = context ? env->GetMethodID(context, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;") : nullptr;
        clear();
        jstring name = env->NewStringUTF("window");
        if (getService && name) {
            service = env->CallObjectMethod(app, getService, name);
            clear();
        }
        if (name) {
            env->DeleteLocalRef(name);
        }
        if (context) {
            env->DeleteLocalRef(context);
        }
    }
    if (service) {
        jclass manager = env->FindClass("android/view/WindowManager");
        clear();
        jmethodID getDisplay = manager ? env->GetMethodID(manager, "getDefaultDisplay", "()Landroid/view/Display;") : nullptr;
        clear();
        if (getDisplay) {
            display = env->CallObjectMethod(service, getDisplay);
            clear();
        }
        if (manager) {
            env->DeleteLocalRef(manager);
        }
    }
    for (jobject local : { service, app }) {
        if (local) {
            env->DeleteLocalRef(local);
        }
    }
    if (thread) {
        env->DeleteLocalRef(thread);
    }
    return display;
}

float androidRefreshRate() {
    using Count = jint (*)(JavaVM**, jsize, jsize*);
    static auto const count = reinterpret_cast<Count>(dlsym(RTLD_DEFAULT, "JNI_GetCreatedJavaVMs"));
    static JavaVM* vm = nullptr;
    static jobject screen = nullptr;
    static jmethodID getRate = nullptr;
    if (!vm) {
        jsize found = 0;
        if (!count || count(&vm, 1, &found) != JNI_OK || found < 1) {
            vm = nullptr;
            return 0.f;
        }
    }
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK || !env) {
        return 0.f;
    }
    auto const clear = [env]() {
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
    };
    if (!screen) {
        jobject local = acquireDisplay(env);
        if (!local) {
            return 0.f;
        }
        jclass type = env->FindClass("android/view/Display");
        clear();
        getRate = type ? env->GetMethodID(type, "getRefreshRate", "()F") : nullptr;
        clear();
        if (getRate) {
            screen = env->NewGlobalRef(local);
        }
        if (type) {
            env->DeleteLocalRef(type);
        }
        env->DeleteLocalRef(local);
        if (!screen) {
            return 0.f;
        }
    }
    float const rate = env->CallFloatMethod(screen, getRate);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        env->DeleteGlobalRef(screen);
        screen = nullptr;
        return 0.f;
    }
    return rate > 1.f && rate < 1000.f ? rate : 0.f;
}

#endif

bool vsyncRead() {
    if (g_vsyncRead.loaded) {
        return g_vsyncRead.enabled;
    }
    auto* mod = Mod::get();
    if (!mod) {
        return false;
    }
    g_vsyncRead.enabled = mod->getSavedValue<bool>(KEY_VSYNC, false);
    g_vsyncRead.loaded = true;
    return g_vsyncRead.enabled;
}

struct Choice {
    unsigned frame = 0;
    bool loaded = false;
    bool enabled = false;
    int limit = 0;
};

Choice g_choice;

Choice const& choice() {
    auto* director = CCDirector::sharedDirector();
    unsigned const frame = director ? director->getTotalFrames() : 0u;
    if (g_choice.loaded && g_choice.frame == frame) {
        return g_choice;
    }
    auto* mod = Mod::get();
    if (mod) {
        g_choice.enabled = mod->hasSetting(KEY_UNLOCK) && mod->getSettingValue<bool>(KEY_UNLOCK);
        g_choice.limit = mod->hasSetting(KEY_CAP) ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_CAP)), CAP_AGGRESSIVE, CAP_CUSTOM_MAX) : 0;
        if (!g_choice.enabled && afterdav::bismuth::uncapActive()) {
            g_choice.enabled = true;
            g_choice.limit = CAP_AGGRESSIVE;
        }
        if (vsyncRead()) {
            g_choice.enabled = false;
        }
        g_choice.frame = frame;
        g_choice.loaded = true;
    }
    return g_choice;
}

#if defined(GEODE_IS_WINDOWS) || defined(GEODE_IS_MACOS)

double g_goal = 0.0;
int g_savedSwap = -1;

#if defined(GEODE_IS_WINDOWS)

int readSwap() {
    using Read = int(WINAPI*)();
    static auto const read = reinterpret_cast<Read>(wglGetProcAddress("wglGetSwapIntervalEXT"));
    return read ? read() : -1;
}

void writeSwap(int value) {
    using Write = BOOL(WINAPI*)(int);
    static auto const write = reinterpret_cast<Write>(wglGetProcAddress("wglSwapIntervalEXT"));
    if (write && value >= 0) {
        write(value);
    }
}

#else

int readSwap() {
    CGLContextObj const context = CGLGetCurrentContext();
    GLint value = -1;
    if (!context || CGLGetParameter(context, kCGLCPSwapInterval, &value) != kCGLNoError) {
        return -1;
    }
    return static_cast<int>(value);
}

void writeSwap(int value) {
    CGLContextObj const context = CGLGetCurrentContext();
    if (context && value >= 0) {
        GLint const wanted = value;
        CGLSetParameter(context, kCGLCPSwapInterval, &wanted);
    }
}

#endif

#endif

[[maybe_unused]] void pace(int limit) {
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

#if defined(GEODE_IS_IOS)

struct FrameRateRange {
    float minimum;
    float maximum;
    float preferred;
};

template <class R, class... A>
R send(id target, char const* name, A... args) {
    return reinterpret_cast<R (*)(id, SEL, A...)>(objc_msgSend)(target, sel_registerName(name), args...);
}

bool answers(id target, char const* name) {
    return target && send<BOOL>(target, "respondsToSelector:", sel_registerName(name));
}

bool classAnswers(Class type, char const* name) {
    return type && class_respondsToSelector(object_getClass(reinterpret_cast<id>(type)), sel_registerName(name));
}

id findDisplayLink() {
    Class const caller = objc_getClass("CCDirectorCaller");
    if (!classAnswers(caller, "sharedDirectorCaller")) {
        return nil;
    }
    id const instance = send<id>(reinterpret_cast<id>(caller), "sharedDirectorCaller");
    if (!instance) {
        return nil;
    }
    for (char const* name : { "displayLink", "_displayLink", "m_displayLink" }) {
        Ivar const slot = class_getInstanceVariable(object_getClass(instance), name);
        if (slot) {
            return object_getIvar(instance, slot);
        }
    }
    return nil;
}

int screenLimit() {
    Class const screenType = objc_getClass("UIScreen");
    if (!classAnswers(screenType, "mainScreen")) {
        return 60;
    }
    id const screen = send<id>(reinterpret_cast<id>(screenType), "mainScreen");
    if (!answers(screen, "maximumFramesPerSecond")) {
        return 60;
    }
    long const value = send<long>(screen, "maximumFramesPerSecond");
    return value >= 30 ? static_cast<int>(value) : 60;
}

long g_savedPreferred = -1;
int g_iosRate = 60;

bool applyRate(int limit) {
    id const link = findDisplayLink();
    if (!link || !answers(link, "setPreferredFramesPerSecond:")) {
        return false;
    }
    int const ceiling = screenLimit();
    int const target = limit > 0 ? std::min(limit, ceiling) : ceiling;
    if (g_savedPreferred < 0 && answers(link, "preferredFramesPerSecond")) {
        g_savedPreferred = send<long>(link, "preferredFramesPerSecond");
    }
    send<void, long>(link, "setPreferredFramesPerSecond:", static_cast<long>(target));
    if (answers(link, "setPreferredFrameRateRange:")) {
        float const rate = static_cast<float>(target);
        send<void, FrameRateRange>(link, "setPreferredFrameRateRange:", FrameRateRange{ rate, rate, rate });
    }
    g_iosRate = target;
    return true;
}

void restoreRate() {
    id const link = findDisplayLink();
    if (link && answers(link, "setPreferredFramesPerSecond:")) {
        send<void, long>(link, "setPreferredFramesPerSecond:", g_savedPreferred >= 0 ? g_savedPreferred : 0L);
        if (answers(link, "setPreferredFrameRateRange:")) {
            send<void, FrameRateRange>(link, "setPreferredFrameRateRange:", FrameRateRange{ 0.f, 0.f, 0.f });
        }
    }
    g_savedPreferred = -1;
}

#endif

}

bool supported() {
    return true;
}

bool on() {
    return choice().enabled;
}

bool userOn() {
    auto* mod = Mod::get();
    return mod && mod->hasSetting(KEY_UNLOCK) && mod->getSettingValue<bool>(KEY_UNLOCK);
}

bool forced() {
    return !userOn() && afterdav::bismuth::uncapActive();
}

void set(bool enabled) {
    auto* mod = Mod::get();
    if (supported() && mod && mod->hasSetting(KEY_UNLOCK)) {
        mod->setSettingValue<bool>(KEY_UNLOCK, enabled);
        g_choice.loaded = false;
    }
}

int cap() {
    return choice().limit;
}

void setCap(int value) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_CAP)) {
        bool const takeOver = forced();
        mod->setSettingValue<int64_t>(KEY_CAP, std::clamp(value, CAP_AGGRESSIVE, CAP_CUSTOM_MAX));
        if (takeOver && mod->hasSetting(KEY_UNLOCK)) {
            mod->setSettingValue<bool>(KEY_UNLOCK, true);
        }
        g_pace = Pace{};
        g_choice.loaded = false;
    }
}

static void beginUnlockFrame() {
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
        if (display != EGL_NO_DISPLAY && (!g_applied || ++g_swapTick >= SWAP_REFRESH)) {
            g_swapTick = 0;
            eglSwapInterval(display, 0);
        }
        if (std::abs(current - UNLOCKED_INTERVAL) > EPSILON) {
            if (!g_applied || g_saved <= 0.0) {
                g_saved = current;
            }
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
#elif defined(GEODE_IS_IOS)
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return;
    }
    bool const wanted = on() && !phone::coolActive();
    if (!wanted && !g_applied) {
        return;
    }
    if (wanted) {
        if (g_swapTick++ % SWAP_REFRESH == 0) {
            if (!g_applied) {
                g_saved = director->getAnimationInterval();
            }
            g_applied = applyRate(cap());
        }
        return;
    }
    restoreRate();
    g_applied = false;
    g_swapTick = 0;
#elif defined(GEODE_IS_WINDOWS) || defined(GEODE_IS_MACOS)
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return;
    }
    bool const wanted = on() && !phone::coolActive();
    if (!wanted && !g_applied) {
        return;
    }
    double const current = director->getAnimationInterval();
    if (wanted) {
        int const limit = cap();
        double const goal = limit > 0 ? 1.0 / static_cast<double>(limit) : UNLOCKED_INTERVAL;
        bool const changedOutside = g_applied && std::abs(current - g_goal) > EPSILON;
        if (!g_applied) {
            g_savedSwap = readSwap();
        }
        if (!g_applied || changedOutside) {
            g_saved = current;
        }
        if (!g_applied || changedOutside || ++g_swapTick >= SWAP_REFRESH) {
            g_swapTick = 0;
            writeSwap(0);
        }
        if (std::abs(current - goal) > EPSILON) {
            director->setAnimationInterval(goal);
        }
        g_goal = goal;
        g_applied = true;
        return;
    }
    writeSwap(g_savedSwap);
    if (g_saved > 0.0 && std::abs(current - g_goal) <= EPSILON) {
        director->setAnimationInterval(g_saved);
    }
    g_applied = false;
    g_swapTick = 0;
#endif
}

[[maybe_unused]] static void noteVsyncPace() {
    auto const now = Clock::now();
    if (g_vs.started) {
        double const delta = std::chrono::duration<double>(now - g_vs.last).count();
        if (delta > 0.0 && delta < 0.25) {
            g_vs.average = g_vs.average > 0.0 ? g_vs.average + (delta - g_vs.average) * 0.05 : delta;
        }
    }
    g_vs.last = now;
    g_vs.started = true;
}

[[maybe_unused]] static bool vsyncHonored() {
    if (g_vs.ignored) {
        return false;
    }
    if (afterdav::bismuth::loopDivideActive()) {
        g_vs.frames = 0;
        g_vs.average = 0.0;
        return true;
    }
    double const ceiling = g_vs.hz > 1.f ? static_cast<double>(g_vs.hz) * 1.8 : VSYNC_IGNORED_FPS;
    if (++g_vs.frames >= VSYNC_SETTLE && g_vs.average > 0.0 && g_vs.average < 1.0 / ceiling) {
        g_vs.ignored = true;
    }
    return !g_vs.ignored;
}

[[maybe_unused]] static double vsyncFallback() {
#if defined(GEODE_IS_WINDOWS)
    if (g_vs.modeTick-- <= 0) {
        g_vs.modeTick = 180;
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        g_vs.modeInterval = EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 1
            ? 1.0 / static_cast<double>(mode.dmDisplayFrequency)
            : 0.0;
    }
    if (g_vs.modeInterval > 0.0) {
        return g_vs.modeInterval;
    }
#endif
    if (g_vs.hz > 1.f) {
        return 1.0 / static_cast<double>(g_vs.hz);
    }
    return g_vs.saved > 0.0 ? g_vs.saved : 1.0 / 60.0;
}

[[maybe_unused]] static void steadyInterval(CCDirector* director, double current) {
    double const goal = vsyncHonored() ? VSYNC_INTERVAL : vsyncFallback();
    bool const ours = g_vs.applied && std::abs(current - g_vs.goal) <= EPSILON;
    if (!g_vs.applied || (!ours && current > 0.0)) {
        g_vs.saved = current;
    }
    if (std::abs(current - goal) > EPSILON) {
        director->setAnimationInterval(goal);
    }
    g_vs.goal = goal;
}

static void beginVsyncFrame() {
#if defined(GEODE_IS_ANDROID)
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return;
    }
    bool const wanted = vsyncRead() && !phone::coolActive();
    if (!wanted && !g_vs.applied) {
        return;
    }
    EGLDisplay const display = eglGetCurrentDisplay();
    double const current = director->getAnimationInterval();
    if (wanted) {
        if (display != EGL_NO_DISPLAY && (!g_vs.applied || ++g_vs.tick >= SWAP_REFRESH)) {
            g_vs.tick = 0;
            eglSwapInterval(display, 1);
        }
        if (!g_vs.applied || ++g_vs.hzTick >= 180) {
            g_vs.hzTick = 0;
            g_vs.hz = androidRefreshRate();
        }
        noteVsyncPace();
        steadyInterval(director, current);
        g_vs.applied = true;
        return;
    }
    if (display != EGL_NO_DISPLAY) {
        eglSwapInterval(display, 1);
    }
    if (g_vs.saved > 0.0 && std::abs(current - g_vs.goal) <= EPSILON) {
        director->setAnimationInterval(g_vs.saved);
    }
    g_vs = Steady{};
#elif defined(GEODE_IS_IOS)
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return;
    }
    bool const wanted = vsyncRead() && !phone::coolActive();
    if (!wanted && !g_vs.applied) {
        return;
    }
    if (wanted) {
        if (g_vs.tick++ % SWAP_REFRESH == 0) {
            g_vs.applied = applyRate(0);
        }
        return;
    }
    restoreRate();
    g_vs = Steady{};
#elif defined(GEODE_IS_WINDOWS) || defined(GEODE_IS_MACOS)
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return;
    }
    bool const wanted = vsyncRead() && !phone::coolActive();
    if (!wanted && !g_vs.applied) {
        return;
    }
    double const current = director->getAnimationInterval();
    if (wanted) {
        if (!g_vs.applied) {
            g_vs.savedSwap = readSwap();
        }
        if (!g_vs.applied || ++g_vs.tick >= SWAP_REFRESH) {
            g_vs.tick = 0;
            writeSwap(1);
        }
        noteVsyncPace();
        steadyInterval(director, current);
        g_vs.applied = true;
        return;
    }
    writeSwap(g_vs.savedSwap);
    if (g_vs.saved > 0.0 && std::abs(current - g_vs.goal) <= EPSILON) {
        director->setAnimationInterval(g_vs.saved);
    }
    g_vs = Steady{};
#endif
}

void beginFrame() {
    beginUnlockFrame();
    beginVsyncFrame();
}

bool vsyncOn() {
    return vsyncRead();
}

void setVsync(bool enabled) {
    auto* mod = Mod::get();
    if (!mod) {
        return;
    }
    mod->setSavedValue<bool>(KEY_VSYNC, enabled);
    g_vsyncRead.loaded = false;
    g_choice.loaded = false;
    g_vs.ignored = false;
    g_vs.frames = 0;
    g_vs.average = 0.0;
    g_vs.started = false;
    g_pace = Pace{};
}

bool vsyncApplied() {
    return g_vs.applied;
}

bool vsyncFellBack() {
    return g_vs.applied && g_vs.ignored;
}

double frameInterval(CCDirector* director) {
    if (!director) {
        return 0.0;
    }
#if defined(GEODE_IS_IOS)
    if ((g_applied || g_vs.applied) && g_iosRate > 0) {
        return 1.0 / static_cast<double>(g_iosRate);
    }
#endif
    if (g_vs.applied && g_vs.saved > 0.0) {
        return g_vs.saved;
    }
    if (g_applied && g_saved > 0.0) {
        int const limit = cap();
        return limit > 0 ? std::max(g_saved, 1.0 / static_cast<double>(limit)) : g_saved;
    }
    return director->getAnimationInterval();
}

}
