#include "bismuth.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cstdint>

using namespace geode::prelude;

namespace afterdav::bismuth {

namespace {

constexpr char const* KEY_MASTER = "bismuth-mode";
constexpr char const* KEY_RATIO = "bismuth-ratio";
constexpr char const* KEYS[OPT_COUNT] = {
    "bismuth-divide",
    "bismuth-smart",
    "bismuth-uncap",
    "bismuth-trim",
    "bismuth-cull",
    "bismuth-patches",
};
constexpr bool DEFAULTS[OPT_COUNT] = { true, true, false, false, true, true };
constexpr int DEFAULT_RATIO = 3;
constexpr unsigned RELOAD_FRAMES = 20;

struct Cache {
    bool loaded = false;
    unsigned stamp = 0;
    bool master = false;
    bool options[OPT_COUNT] = {};
    int ratio = DEFAULT_RATIO;
};

Cache g;

unsigned frameNow() {
    auto* director = CCDirector::sharedDirector();
    return director ? static_cast<unsigned>(director->getTotalFrames()) : 0u;
}

bool readBool(char const* key, bool fallback) {
    auto* mod = Mod::get();
    if (!mod || !mod->hasSetting(key)) {
        return fallback;
    }
    return mod->getSettingValue<bool>(key);
}

void writeBool(char const* key, bool value) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(key)) {
        mod->setSettingValue<bool>(key, value);
    }
}

void reload() {
    auto* mod = Mod::get();
    g.master = readBool(KEY_MASTER, false);
    for (int index = 0; index < OPT_COUNT; ++index) {
        g.options[index] = readBool(KEYS[index], DEFAULTS[index]);
    }
    int value = DEFAULT_RATIO;
    if (mod && mod->hasSetting(KEY_RATIO)) {
        value = static_cast<int>(mod->getSettingValue<int64_t>(KEY_RATIO));
    }
    g.ratio = std::clamp(value, RATIO_MIN, RATIO_MAX);
    g.loaded = true;
    g.stamp = frameNow();
}

void ensure() {
    if (!g.loaded || frameNow() - g.stamp >= RELOAD_FRAMES) {
        reload();
    }
}

bool engagedWith(Opt option) {
    ensure();
    return g.master && g.options[static_cast<int>(option)];
}

}

char const* optKey(Opt option) {
    int const index = static_cast<int>(option);
    return (index >= 0 && index < OPT_COUNT) ? KEYS[index] : "";
}

bool masterOn() {
    ensure();
    return g.master;
}

void setMaster(bool enabled) {
    writeBool(KEY_MASTER, enabled);
    reload();
}

bool optionOn(Opt option) {
    ensure();
    int const index = static_cast<int>(option);
    return index >= 0 && index < OPT_COUNT && g.options[index];
}

void setOption(Opt option, bool enabled) {
    int const index = static_cast<int>(option);
    if (index < 0 || index >= OPT_COUNT) {
        return;
    }
    writeBool(KEYS[index], enabled);
    reload();
}

int optionsOnCount() {
    ensure();
    int total = 0;
    for (int index = 0; index < OPT_COUNT; ++index) {
        if (g.options[index]) {
            ++total;
        }
    }
    return total;
}

int ratio() {
    ensure();
    return g.ratio;
}

void setRatio(int value) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_RATIO)) {
        mod->setSettingValue<int64_t>(KEY_RATIO, std::clamp(value, RATIO_MIN, RATIO_MAX));
    }
    reload();
}

void resetDefaults() {
    for (int index = 0; index < OPT_COUNT; ++index) {
        writeBool(KEYS[index], DEFAULTS[index]);
    }
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_RATIO)) {
        mod->setSettingValue<int64_t>(KEY_RATIO, DEFAULT_RATIO);
    }
    reload();
}

bool divideActive() {
    return engagedWith(Opt::Divide);
}

bool smartActive() {
    ensure();
    return g.options[static_cast<int>(Opt::Smart)];
}

bool uncapActive() {
    return engagedWith(Opt::Uncap);
}

bool trimActive() {
    return engagedWith(Opt::Trim);
}

bool cullActive() {
    return engagedWith(Opt::Cull);
}

bool patchesActive() {
    ensure();
    return !g.master || !g.options[static_cast<int>(Opt::Divide)] || g.options[static_cast<int>(Opt::Patches)];
}

}
