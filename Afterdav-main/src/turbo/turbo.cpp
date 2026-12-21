#include "unlock.hpp"
#include "turbo.hpp"

#include "extra.hpp"
#include "fps/lift.hpp"
#include "phone.hpp"
#include "simple/simple.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

using namespace geode::prelude;

namespace afterdav::turbo {

namespace {

constexpr char const* KEY_BUDGET = "turbo-budget";
constexpr char const* KEY_LIMIT = "turbo-budget-limit";
constexpr char const* KEY_LITE = "turbo-lite";
constexpr char const* KEY_LITE_ENTER = "turbo-lite-enter";
constexpr char const* KEY_LITE_EXIT = "turbo-lite-exit";
constexpr char const* KEY_PRESSURE = "turbo-pressure-percent";
constexpr char const* KEY_NOGLOW = "turbo-noglow";
constexpr char const* KEY_NOGROUND = "turbo-noground";
constexpr char const* KEY_NOMIDDLEGROUND = "turbo-nomiddleground";
constexpr char const* KEY_NODEATHFX = "turbo-nodeathfx";
constexpr char const* KEY_NOSHAKE = "turbo-noshake";
constexpr char const* KEY_NOMENUPARTICLES = "turbo-nomenuparticles";
constexpr char const* KEY_NOBG = "turbo-nobg";
constexpr char const* KEY_LOWRESBG = "turbo-lowresbg";
constexpr char const* KEY_NOPARTICLES = "turbo-noparticles";
constexpr char const* KEY_NOTRAILS = "turbo-notrails";
constexpr char const* KEY_NOSHADOWS = "turbo-noshadows";
constexpr char const* KEY_NOPOSTPROCESSING = "turbo-nopostprocessing";
constexpr char const* KEY_NOBLOOM = "turbo-nobloom";
constexpr char const* KEY_NOLENSFLARE = "turbo-nolensflare";
constexpr char const* KEY_NOMOTIONBLUR = "turbo-nomotionblur";
constexpr char const* KEY_NOAMBIENTOCCLUSION = "turbo-noambientocclusion";
constexpr char const* KEY_NOREFLECTIONS = "turbo-noreflections";
constexpr char const* KEY_NOWATEREFFECTS = "turbo-nowatereffects";
constexpr char const* KEY_NOFOG = "turbo-nofog";
constexpr char const* KEY_NOCLOUDS = "turbo-noclouds";
constexpr double SAMPLE_MAX_SECONDS = 0.5;
constexpr double SMOOTHING = 0.08;
constexpr double PRESSURE_ON = 1.15;
constexpr double PRESSURE_OFF = 1.04;
constexpr double TARGET_FASTEST = 1.0 / 144.0;
constexpr double TARGET_SLOWEST = 1.0 / 30.0;
constexpr unsigned CONFIG_FRAMES = 30;
constexpr unsigned LITE_ENTER_FRAMES = 40;
constexpr unsigned LITE_EXIT_FRAMES = 600;
constexpr uint32_t VERDICT_INTERVAL = 48;
constexpr uint32_t VERDICT_MAX_AGE = 1500;
constexpr size_t VERDICT_LIMIT = 2048;
constexpr uint32_t HIDDEN_HOLD_MS = 120;

struct Seen {
    uint32_t frame = 0;
    bool offscreen = false;
    uint32_t hiddenAt = 0;
};

struct State {
    double all = 0.0;
    double real = 0.0;
    bool allSeen = false;
    bool realSeen = false;
    bool pressAll = false;
    bool pressReal = false;

    bool configLoaded = false;
    unsigned configTick = 0;
    bool budget = false;
    int limit = 16;
    bool lite = false;
    unsigned liteEnter = LITE_ENTER_FRAMES;
    unsigned liteExit = LITE_EXIT_FRAMES;
    double pressureOn = PRESSURE_ON;

    bool noGlow = false;
    bool noGround = false;
    bool noMiddleground = false;
    bool noDeathFx = false;
    bool noShake = false;
    bool noMenuParticles = false;
    bool noBg = false;
    bool lowResBg = false;
    bool noParticles = false;
    bool noTrails = false;
    bool noShadows = false;
    bool noPostProcessing = false;
    bool noBloom = false;
    bool noLensFlare = false;
    bool noMotionBlur = false;
    bool noAmbientOcclusion = false;
    bool noReflections = false;
    bool noWaterEffects = false;
    bool noFog = false;
    bool noClouds = false;

    unsigned drawn = 0;
    unsigned skipped = 0;
    unsigned shownDrawn = 0;
    unsigned shownSkipped = 0;
    std::unordered_map<CCParticleSystem const*, Seen> seen;

    bool liteActive = false;
    unsigned hot = 0;
    unsigned cool = 0;
};

State g;

void refreshConfig(bool force) {
    auto* clock = CCDirector::sharedDirector();
    unsigned const frame = clock ? clock->getTotalFrames() : 0u;
    if (!force && g.configLoaded && frame - g.configTick < CONFIG_FRAMES) {
        return;
    }
    g.configTick = frame;
    auto* mod = Mod::get();
    if (!mod) {
        return;
    }
    g.configLoaded = true;
    g.budget = mod->hasSetting(KEY_BUDGET) ? mod->getSettingValue<bool>(KEY_BUDGET) : false;
    g.limit = mod->hasSetting(KEY_LIMIT)
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_LIMIT)), BUDGET_MIN, BUDGET_MAX)
        : 16;
    g.lite = mod->hasSetting(KEY_LITE) ? mod->getSettingValue<bool>(KEY_LITE) : false;
    g.liteEnter = mod->hasSetting(KEY_LITE_ENTER)
        ? static_cast<unsigned>(std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_LITE_ENTER)), 10, 300))
        : LITE_ENTER_FRAMES;
    g.liteExit = mod->hasSetting(KEY_LITE_EXIT)
        ? static_cast<unsigned>(std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_LITE_EXIT)), 60, 3000))
        : LITE_EXIT_FRAMES;
    g.pressureOn = mod->hasSetting(KEY_PRESSURE)
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_PRESSURE)), 105, 200) / 100.0
        : PRESSURE_ON;
    g.noGlow = mod->hasSetting(KEY_NOGLOW) ? mod->getSettingValue<bool>(KEY_NOGLOW) : false;
    g.noGround = mod->hasSetting(KEY_NOGROUND) ? mod->getSettingValue<bool>(KEY_NOGROUND) : false;
    g.noMiddleground = mod->hasSetting(KEY_NOMIDDLEGROUND) ? mod->getSettingValue<bool>(KEY_NOMIDDLEGROUND) : false;
    g.noDeathFx = mod->hasSetting(KEY_NODEATHFX) ? mod->getSettingValue<bool>(KEY_NODEATHFX) : false;
    g.noShake = mod->hasSetting(KEY_NOSHAKE) ? mod->getSettingValue<bool>(KEY_NOSHAKE) : false;
    g.noMenuParticles = mod->hasSetting(KEY_NOMENUPARTICLES) ? mod->getSettingValue<bool>(KEY_NOMENUPARTICLES) : false;
    g.noBg = mod->hasSetting(KEY_NOBG) ? mod->getSettingValue<bool>(KEY_NOBG) : false;
    g.lowResBg = mod->hasSetting(KEY_LOWRESBG) ? mod->getSettingValue<bool>(KEY_LOWRESBG) : false;
    g.noParticles = mod->hasSetting(KEY_NOPARTICLES) ? mod->getSettingValue<bool>(KEY_NOPARTICLES) : false;
    g.noTrails = mod->hasSetting(KEY_NOTRAILS) ? mod->getSettingValue<bool>(KEY_NOTRAILS) : false;
    g.noShadows = mod->hasSetting(KEY_NOSHADOWS) ? mod->getSettingValue<bool>(KEY_NOSHADOWS) : false;
    g.noPostProcessing = mod->hasSetting(KEY_NOPOSTPROCESSING) ? mod->getSettingValue<bool>(KEY_NOPOSTPROCESSING) : false;
    g.noBloom = mod->hasSetting(KEY_NOBLOOM) ? mod->getSettingValue<bool>(KEY_NOBLOOM) : false;
    g.noLensFlare = mod->hasSetting(KEY_NOLENSFLARE) ? mod->getSettingValue<bool>(KEY_NOLENSFLARE) : false;
    g.noMotionBlur = mod->hasSetting(KEY_NOMOTIONBLUR) ? mod->getSettingValue<bool>(KEY_NOMOTIONBLUR) : false;
    g.noAmbientOcclusion = mod->hasSetting(KEY_NOAMBIENTOCCLUSION) ? mod->getSettingValue<bool>(KEY_NOAMBIENTOCCLUSION) : false;
    g.noReflections = mod->hasSetting(KEY_NOREFLECTIONS) ? mod->getSettingValue<bool>(KEY_NOREFLECTIONS) : false;
    g.noWaterEffects = mod->hasSetting(KEY_NOWATEREFFECTS) ? mod->getSettingValue<bool>(KEY_NOWATEREFFECTS) : false;
    g.noFog = mod->hasSetting(KEY_NOFOG) ? mod->getSettingValue<bool>(KEY_NOFOG) : false;
    g.noClouds = mod->hasSetting(KEY_NOCLOUDS) ? mod->getSettingValue<bool>(KEY_NOCLOUDS) : false;
}

void smooth(double& value, bool& seen, double sample) {
    if (!seen) {
        value = sample;
        seen = true;
        return;
    }
    value += (sample - value) * SMOOTHING;
}

void judge(double value, bool seen, bool& pressure) {
    if (!seen) {
        pressure = false;
        return;
    }
    double const limit = target();
    if (!pressure && value > limit * g.pressureOn) {
        pressure = true;
    }
    else if (pressure && value < limit * PRESSURE_OFF) {
        pressure = false;
    }
}

void leaveLite() {
    if (g.liteActive) {
        g.liteActive = false;
        simple::setEmergency(false);
    }
    g.hot = 0;
    g.cool = 0;
}

}

double target() {
    auto* director = CCDirector::sharedDirector();
    double interval = director ? afterdav::unlock::frameInterval(director) : 0.0;
    if (!(interval > 0.0) || !std::isfinite(interval)) {
        interval = 1.0 / 60.0;
    }
    return std::clamp(interval, TARGET_FASTEST, TARGET_SLOWEST);
}

void sample(double seconds, bool real) {
    if (lift::switching()) {
        return;
    }
    if (!(seconds > 0.0) || seconds > SAMPLE_MAX_SECONDS || !std::isfinite(seconds)) {
        return;
    }
    seconds = std::min(seconds, 0.1);
    smooth(g.all, g.allSeen, seconds);
    if (real) {
        smooth(g.real, g.realSeen, seconds);
    }
    judge(g.all, g.allSeen, g.pressAll);
    judge(g.realSeen ? g.real : g.all, g.realSeen || g.allSeen, g.pressReal);
}

double frameAll() {
    return g.allSeen ? g.all : 0.0;
}

double frameReal() {
    return g.realSeen ? g.real : frameAll();
}

int fpsNow() {
    return g.allSeen && g.all > 0.0 ? static_cast<int>(std::lround(1.0 / g.all)) : 0;
}

bool pressureAll() {
    return g.pressAll;
}

bool pressureReal() {
    return g.pressReal;
}

void reset() {
    g.seen.clear();
    g.drawn = 0;
    g.skipped = 0;
    g.shownDrawn = 0;
    g.shownSkipped = 0;
    g.allSeen = false;
    g.realSeen = false;
    g.pressAll = false;
    g.pressReal = false;
    extra::reset();
    leaveLite();
}

void beginFrame() {
    refreshConfig(false);
    extra::beginFrame();
    phone::beginFrame();
    unlock::beginFrame();
    g.shownDrawn = g.drawn;
    g.shownSkipped = g.skipped;
    g.drawn = 0;
    g.skipped = 0;

    if (!g.lite || !simple::inLevel()) {
        leaveLite();
        return;
    }
    if (!g.liteActive) {
        g.hot = g.pressAll ? g.hot + 1 : 0;
        if (g.hot >= g.liteEnter) {
            g.liteActive = true;
            g.hot = 0;
            g.cool = 0;
            simple::setEmergency(true);
        }
    }
    else {
        g.cool = !g.pressAll ? g.cool + 1 : 0;
        if (g.cool >= g.liteExit) {
            leaveLite();
        }
    }
}

bool budgetOn() {
    refreshConfig(false);
    return g.budget;
}

void setBudget(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_BUDGET)) {
        mod->setSettingValue<bool>(KEY_BUDGET, enabled);
    }
    refreshConfig(true);
    g.seen.clear();
}

int budgetLimit() {
    refreshConfig(false);
    return g.limit;
}

void setBudgetLimit(int limit) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_LIMIT)) {
        mod->setSettingValue<int64_t>(KEY_LIMIT, std::clamp(limit, BUDGET_MIN, BUDGET_MAX));
    }
    refreshConfig(true);
}

int budgetDrawn() {
    return static_cast<int>(g.shownDrawn);
}

int budgetSkipped() {
    return static_cast<int>(g.shownSkipped);
}

bool skipParticle(CCParticleSystem* system) {
    bool const geometry = g.lite && simple::inLevel();
    if (!system || (!g.budget && !geometry)) {
        return false;
    }
    unsigned const drawLimit = g.budget ? static_cast<unsigned>(g.limit) : std::min(static_cast<unsigned>(g.limit), 24u);
    uint32_t const frame = simple::stamp();
    if (g.seen.size() > VERDICT_LIMIT) {
        for (auto it = g.seen.begin(); it != g.seen.end();) {
            if (frame - it->second.frame > VERDICT_MAX_AGE) {
                it = g.seen.erase(it);
            }
            else {
                ++it;
            }
        }
        if (g.seen.size() > VERDICT_LIMIT) {
            g.seen.clear();
        }
    }
    auto& entry = g.seen[system];
    if (entry.frame == 0 || frame - entry.frame >= VERDICT_INTERVAL) {
        entry.frame = frame;
        auto const variance = system->getPosVar();
        float const extra = std::max(std::abs(variance.x), std::abs(variance.y));
        entry.offscreen = simple::offscreen(system, extra);
    }
    if (entry.offscreen) {
        entry.hiddenAt = simple::stamp();
        return true;
    }
    if (g.drawn >= drawLimit) {
        ++g.skipped;
        entry.hiddenAt = simple::stamp();
        return true;
    }
    entry.hiddenAt = 0;
    ++g.drawn;
    return false;
}

bool budgetHidden(CCParticleSystem const* system) {
    if (!g.budget && !(g.lite && simple::inLevel())) {
        return false;
    }
    auto const found = g.seen.find(system);
    return found != g.seen.end() && found->second.hiddenAt != 0 && simple::stamp() - found->second.hiddenAt < HIDDEN_HOLD_MS;
}

bool liteOn() {
    refreshConfig(false);
    return g.lite;
}

void setLite(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_LITE)) {
        mod->setSettingValue<bool>(KEY_LITE, enabled);
    }
    refreshConfig(true);
    if (!enabled) {
        leaveLite();
    }
}

bool liteGeometry() {
    refreshConfig(false);
    return g.lite && simple::inLevel();
}

bool liteActive() {
    return g.liteActive;
}

bool noGlowOn() {
    refreshConfig(false);
    return g.noGlow;
}

void setNoGlow(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOGLOW)) {
        mod->setSettingValue<bool>(KEY_NOGLOW, enabled);
    }
    refreshConfig(true);
}

bool noGroundOn() {
    refreshConfig(false);
    return g.noGround;
}

void setNoGround(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOGROUND)) {
        mod->setSettingValue<bool>(KEY_NOGROUND, enabled);
    }
    refreshConfig(true);
}

bool noMiddlegroundOn() {
    refreshConfig(false);
    return g.noMiddleground;
}

void setNoMiddleground(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOMIDDLEGROUND)) {
        mod->setSettingValue<bool>(KEY_NOMIDDLEGROUND, enabled);
    }
    refreshConfig(true);
}

bool noDeathFxOn() {
    refreshConfig(false);
    return g.noDeathFx;
}

void setNoDeathFx(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NODEATHFX)) {
        mod->setSettingValue<bool>(KEY_NODEATHFX, enabled);
    }
    refreshConfig(true);
}

bool noShakeOn() {
    refreshConfig(false);
    return g.noShake;
}

void setNoShake(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOSHAKE)) {
        mod->setSettingValue<bool>(KEY_NOSHAKE, enabled);
    }
    refreshConfig(true);
}

bool noMenuParticlesOn() {
    refreshConfig(false);
    return g.noMenuParticles;
}

void setNoMenuParticles(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOMENUPARTICLES)) {
        mod->setSettingValue<bool>(KEY_NOMENUPARTICLES, enabled);
    }
    refreshConfig(true);
}

bool noBgOn() {
    refreshConfig(false);
    return g.noBg;
}

void setNoBg(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOBG)) {
        mod->setSettingValue<bool>(KEY_NOBG, enabled);
    }
    refreshConfig(true);
}

bool lowResBgOn() {
    refreshConfig(false);
    return g.lowResBg;
}

void setLowResBg(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_LOWRESBG)) {
        mod->setSettingValue<bool>(KEY_LOWRESBG, enabled);
    }
    refreshConfig(true);
}

bool noParticlesOn() {
    refreshConfig(false);
    return g.noParticles;
}

void setNoParticles(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOPARTICLES)) {
        mod->setSettingValue<bool>(KEY_NOPARTICLES, enabled);
    }
    refreshConfig(true);
}

bool noTrailsOn() {
    refreshConfig(false);
    return g.noTrails;
}

void setNoTrails(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOTRAILS)) {
        mod->setSettingValue<bool>(KEY_NOTRAILS, enabled);
    }
    refreshConfig(true);
}

bool noShadowsOn() {
    refreshConfig(false);
    return g.noShadows;
}

void setNoShadows(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOSHADOWS)) {
        mod->setSettingValue<bool>(KEY_NOSHADOWS, enabled);
    }
    refreshConfig(true);
}

bool noPostProcessingOn() {
    refreshConfig(false);
    return g.noPostProcessing;
}

void setNoPostProcessing(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOPOSTPROCESSING)) {
        mod->setSettingValue<bool>(KEY_NOPOSTPROCESSING, enabled);
    }
    refreshConfig(true);
}

bool noBloomOn() {
    refreshConfig(false);
    return g.noBloom;
}

void setNoBloom(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOBLOOM)) {
        mod->setSettingValue<bool>(KEY_NOBLOOM, enabled);
    }
    refreshConfig(true);
}

bool noLensFlareOn() {
    refreshConfig(false);
    return g.noLensFlare;
}

void setNoLensFlare(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOLENSFLARE)) {
        mod->setSettingValue<bool>(KEY_NOLENSFLARE, enabled);
    }
    refreshConfig(true);
}

bool noMotionBlurOn() {
    refreshConfig(false);
    return g.noMotionBlur;
}

void setNoMotionBlur(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOMOTIONBLUR)) {
        mod->setSettingValue<bool>(KEY_NOMOTIONBLUR, enabled);
    }
    refreshConfig(true);
}

bool noAmbientOcclusionOn() {
    refreshConfig(false);
    return g.noAmbientOcclusion;
}

void setNoAmbientOcclusion(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOAMBIENTOCCLUSION)) {
        mod->setSettingValue<bool>(KEY_NOAMBIENTOCCLUSION, enabled);
    }
    refreshConfig(true);
}

bool noReflectionsOn() {
    refreshConfig(false);
    return g.noReflections;
}

void setNoReflections(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOREFLECTIONS)) {
        mod->setSettingValue<bool>(KEY_NOREFLECTIONS, enabled);
    }
    refreshConfig(true);
}

bool noWaterEffectsOn() {
    refreshConfig(false);
    return g.noWaterEffects;
}

void setNoWaterEffects(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOWATEREFFECTS)) {
        mod->setSettingValue<bool>(KEY_NOWATEREFFECTS, enabled);
    }
    refreshConfig(true);
}

bool noFogOn() {
    refreshConfig(false);
    return g.noFog;
}

void setNoFog(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOFOG)) {
        mod->setSettingValue<bool>(KEY_NOFOG, enabled);
    }
    refreshConfig(true);
}

bool noCloudsOn() {
    refreshConfig(false);
    return g.noClouds;
}

void setNoClouds(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_NOCLOUDS)) {
        mod->setSettingValue<bool>(KEY_NOCLOUDS, enabled);
    }
    refreshConfig(true);
}

}
