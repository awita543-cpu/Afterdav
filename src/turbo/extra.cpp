#include "extra.hpp"
#include "turbo.hpp"

#include "simple/simple.hpp"
#include "fps/lift.hpp"
#include "bismuth/bismuth.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <unordered_map>

using namespace geode::prelude;

namespace afterdav::extra {

namespace {

constexpr char const* KEY_THIN = "turbo-thin";
constexpr char const* KEY_THIN_PERCENT = "turbo-thin-percent";
constexpr char const* KEY_FREEZE = "turbo-freeze";
constexpr char const* KEY_FREEZE_MARGIN = "turbo-freeze-margin";
constexpr char const* KEY_CLEAN = "turbo-clean";
constexpr char const* KEY_CLEAN_DELAY = "turbo-clean-delay";
constexpr unsigned CONFIG_FRAMES = 30;
constexpr uint32_t VERDICT_INTERVAL = 48;
constexpr uint32_t STALE_FRAMES = 20;
constexpr uint32_t PRUNE_AGE = 120;
constexpr size_t ENTRY_LIMIT = 2048;
constexpr float RATE_EPSILON = 0.05f;

struct Entry {
    uint32_t last = 0;
    uint32_t verdictFrame = 0;
    float base = 0.f;
    float applied = 0.f;
    bool distant = false;
    bool frozen = false;
    bool touched = false;
};

struct State {
    bool configLoaded = false;
    unsigned configTick = 0;
    bool thin = false;
    int thinPercent = 60;
    bool freeze = false;
    int freezeMargin = 300;
    bool clean = false;
    int cleanDelay = 4;

    uint32_t frame = 1;
    uint32_t prunedFrame = 0;
    unsigned thinSeen = 0;
    unsigned freezeSeen = 0;
    unsigned shownThin = 0;
    unsigned shownFreeze = 0;
    unsigned frozenLive = 0;
    std::unordered_map<CCParticleSystem const*, Entry> entries;

    bool reserved = false;
    bool wasInLevel = false;
    bool cleanPending = false;
    std::chrono::steady_clock::time_point cleanAt;
    int cleanCount = 0;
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
    g.thin = mod->hasSetting(KEY_THIN) && mod->getSettingValue<bool>(KEY_THIN);
    g.thinPercent = mod->hasSetting(KEY_THIN_PERCENT)
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_THIN_PERCENT)), THIN_MIN, THIN_MAX)
        : 60;
    g.freeze = mod->hasSetting(KEY_FREEZE) && mod->getSettingValue<bool>(KEY_FREEZE);
    g.freezeMargin = mod->hasSetting(KEY_FREEZE_MARGIN)
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_FREEZE_MARGIN)), FREEZE_MIN, FREEZE_MAX)
        : 300;
    g.clean = mod->hasSetting(KEY_CLEAN) && mod->getSettingValue<bool>(KEY_CLEAN);
    g.cleanDelay = mod->hasSetting(KEY_CLEAN_DELAY)
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_CLEAN_DELAY)), CLEAN_MIN, CLEAN_MAX)
        : 4;
    if (afterdav::bismuth::trimActive()) {
        g.thin = true;
        g.thinPercent = std::min(g.thinPercent, 45);
    }
    if (afterdav::bismuth::thinActive()) {
        g.thin = true;
        g.thinPercent = std::min(g.thinPercent, 40);
    }
    if (afterdav::bismuth::freezeActive()) {
        g.freeze = true;
    }
    if (afterdav::bismuth::cullActive()) {
        g.freeze = true;
        g.freezeMargin = std::clamp(std::min(g.freezeMargin, 120), FREEZE_MIN, FREEZE_MAX);
    }
}

void writeBool(char const* key, bool value) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(key)) {
        mod->setSettingValue<bool>(key, value);
    }
    refreshConfig(true);
}

void writeInt(char const* key, int value, int low, int high) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(key)) {
        mod->setSettingValue<int64_t>(key, std::clamp(value, low, high));
    }
    refreshConfig(true);
}

void prune() {
    if (g.entries.size() <= ENTRY_LIMIT || g.prunedFrame == g.frame) {
        return;
    }
    g.prunedFrame = g.frame;
    for (auto it = g.entries.begin(); it != g.entries.end();) {
        if (g.frame - it->second.last > PRUNE_AGE) {
            it = g.entries.erase(it);
        }
        else {
            ++it;
        }
    }
}

bool farAway(CCParticleSystem* system, float margin) {
    if (!system->getParent()) {
        return false;
    }
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return false;
    }
    CCSize const win = director->getWinSize();
    if (win.width < 1.f || win.height < 1.f) {
        return false;
    }
    CCPoint const point = system->convertToWorldSpace(CCPointZero);
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
        return false;
    }
    auto const variance = system->getPosVar();
    float const reach = margin + std::max(std::abs(variance.x), std::abs(variance.y));
    return point.x < -reach || point.x > win.width + reach
        || point.y < -reach || point.y > win.height + reach;
}

void wake(CCParticleSystem* system, Entry& entry) {
    if (entry.frozen) {
        system->resumeSchedulerAndActions();
        entry.frozen = false;
        if (g.frozenLive > 0) {
            --g.frozenLive;
        }
    }
}

void restoreRate(CCParticleSystem* system, Entry& entry) {
    if (entry.touched) {
        if (std::abs(system->getEmissionRate() - entry.applied) <= RATE_EPSILON) {
            system->setEmissionRate(entry.base);
        }
        entry.touched = false;
    }
}

}

bool thinOn() {
    refreshConfig(false);
    return g.thin;
}

void setThin(bool enabled) {
    writeBool(KEY_THIN, enabled);
}

int thinPercent() {
    refreshConfig(false);
    return g.thinPercent;
}

void setThinPercent(int percent) {
    writeInt(KEY_THIN_PERCENT, percent, THIN_MIN, THIN_MAX);
}

int thinCount() {
    return static_cast<int>(g.shownThin);
}

bool freezeOn() {
    refreshConfig(false);
    return g.freeze;
}

void setFreeze(bool enabled) {
    writeBool(KEY_FREEZE, enabled);
}

int freezeMargin() {
    refreshConfig(false);
    return g.freezeMargin;
}

void setFreezeMargin(int margin) {
    writeInt(KEY_FREEZE_MARGIN, margin, FREEZE_MIN, FREEZE_MAX);
}

int freezeCount() {
    return static_cast<int>(g.shownFreeze);
}

bool cleanOn() {
    refreshConfig(false);
    return g.clean;
}

void setClean(bool enabled) {
    writeBool(KEY_CLEAN, enabled);
}

int cleanDelay() {
    refreshConfig(false);
    return g.cleanDelay;
}

void setCleanDelay(int seconds) {
    writeInt(KEY_CLEAN_DELAY, seconds, CLEAN_MIN, CLEAN_MAX);
}

int cleanRuns() {
    return g.cleanCount;
}

void beginFrame() {
    refreshConfig(false);
    if (!g.reserved) {
        g.entries.reserve(ENTRY_LIMIT);
        g.reserved = true;
    }
    ++g.frame;
    g.shownThin = g.thinSeen;
    g.shownFreeze = g.freezeSeen;
    g.thinSeen = 0;
    g.freezeSeen = 0;

    bool const inLevel = simple::inLevel();
    if (inLevel && !g.wasInLevel) {
        g.cleanPending = g.clean;
        g.cleanAt = std::chrono::steady_clock::now() + std::chrono::seconds(g.cleanDelay);
    }
    if (!inLevel) {
        g.cleanPending = false;
        if (!g.entries.empty()) {
            g.entries.clear();
            g.frozenLive = 0;
        }
    }
    g.wasInLevel = inLevel;
    if (g.cleanPending && !lift::switching() && std::chrono::steady_clock::now() >= g.cleanAt) {
        g.cleanPending = false;
        if (auto* cache = CCTextureCache::sharedTextureCache()) {
            cache->removeUnusedTextures();
            ++g.cleanCount;
        }
    }
}

void reset() {
    g.entries.clear();
    g.frozenLive = 0;
    g.shownThin = 0;
    g.shownFreeze = 0;
    g.thinSeen = 0;
    g.freezeSeen = 0;
    g.wasInLevel = false;
    g.cleanPending = false;
}

bool particle(CCParticleSystem* system) {
    if (!system) {
        return false;
    }
    bool const geometry = turbo::liteGeometry();
    bool const thinNow = g.thin || geometry;
    bool const freezeNow = g.freeze || geometry;
    int const thinPercentNow = g.thin ? g.thinPercent : 70;
    int const marginNow = g.freeze ? g.freezeMargin : std::min(g.freezeMargin, 200);
    bool const active = thinNow || freezeNow;
    if (!active) {
        if (g.entries.empty()) {
            return false;
        }
        auto it = g.entries.find(system);
        if (it != g.entries.end()) {
            restoreRate(system, it->second);
            wake(system, it->second);
            g.entries.erase(it);
        }
        return false;
    }
    prune();
    auto& entry = g.entries[system];
    float const current = system->getEmissionRate();
    if (entry.last == 0 || g.frame - entry.last > STALE_FRAMES) {
        if (entry.frozen) {
            system->resumeSchedulerAndActions();
            if (g.frozenLive > 0) {
                --g.frozenLive;
            }
            entry.frozen = false;
        }
        if (entry.last == 0 || std::abs(current - entry.applied) > RATE_EPSILON || !entry.touched) {
            entry.base = current;
            entry.touched = false;
        }
        entry.verdictFrame = 0;
    }
    entry.last = g.frame;

    if (thinNow && thinPercentNow < THIN_MAX) {
        if (entry.touched && std::abs(current - entry.applied) > RATE_EPSILON) {
            entry.base = current;
            entry.touched = false;
        }
        float const target = entry.base * static_cast<float>(thinPercentNow) / 100.f;
        if (std::abs(target - current) > RATE_EPSILON) {
            system->setEmissionRate(target);
        }
        entry.applied = target;
        entry.touched = true;
        ++g.thinSeen;
    }
    else {
        restoreRate(system, entry);
    }

    if (freezeNow) {
        uint32_t const stampNow = simple::stamp();
        if (entry.verdictFrame == 0 || stampNow - entry.verdictFrame >= VERDICT_INTERVAL) {
            entry.verdictFrame = stampNow;
            entry.distant = farAway(system, static_cast<float>(marginNow));
        }
        if (entry.distant) {
            if (!entry.frozen) {
                system->pauseSchedulerAndActions();
                entry.frozen = true;
                ++g.frozenLive;
            }
            ++g.freezeSeen;
            return true;
        }
        wake(system, entry);
    }
    else {
        wake(system, entry);
    }
    return false;
}

}
