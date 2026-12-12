#include <Geode/Geode.hpp>

#include "turbo/turbo.hpp"
#include "turbo/extra.hpp"
#include "turbo/phone.hpp"

using namespace geode::prelude;

namespace {

constexpr char const* PROFILE_KEY = "platform-profile";
constexpr char const* PROFILE_VERSION = "4.2.5";

void setBool(char const* key, bool value) {
    auto* mod = Mod::get();
    if (mod->hasSetting(key)) {
        mod->setSettingValue<bool>(key, value);
    }
}

void setInt(char const* key, int64_t value) {
    auto* mod = Mod::get();
    if (mod->hasSetting(key)) {
        mod->setSettingValue<int64_t>(key, value);
    }
}

void applyLifts() {
    for (auto const* key : { "fast-switch", "lift-hud", "lift-particles", "lift-sprite", "lift-streak", "lift-label" }) {
        setBool(key, true);
    }
}

void applyMobileOptimizations() {
    setBool("turbo-freeze", true);
    setInt("turbo-freeze-margin", 200);
    setBool("turbo-thin", true);
    setInt("turbo-thin-percent", 50);
    setBool("turbo-clean", true);
    setInt("turbo-clean-delay", 3);
    setBool("turbo-buffer16", true);
    setBool("simple-culling", true);
    setBool("lift-particles", true);
    setBool("lift-streak", true);
    setBool("lift-sprite", true);
}

void applyProfile() {
#if defined(GEODE_IS_ANDROID32)
    applyLifts();
    applyMobileOptimizations();
    setInt("fast-switch-frames", 70);
    afterflow::phone::setTextures(true);
    afterflow::phone::setBuffer(true);
    afterflow::phone::setCool(true);
    afterflow::turbo::setBudget(true);
    afterflow::turbo::setBudgetLimit(24);
    afterflow::extra::setThin(true);
    afterflow::extra::setThinPercent(50);
#elif defined(GEODE_IS_ANDROID64)
    applyLifts();
    applyMobileOptimizations();
    setInt("fast-switch-frames", 55);
    afterflow::phone::setTextures(true);
    afterflow::turbo::setBudget(true);
    afterflow::turbo::setBudgetLimit(40);
#elif defined(GEODE_IS_IOS)
    applyLifts();
    applyMobileOptimizations();
    setInt("fast-switch-frames", 50);
    afterflow::phone::setCool(true);
    afterflow::turbo::setBudget(true);
    afterflow::turbo::setBudgetLimit(48);
#elif defined(GEODE_IS_MACOS)
    applyLifts();
    setInt("fast-switch-frames", 35);
    afterflow::turbo::setBudget(true);
    afterflow::turbo::setBudgetLimit(64);
#else
    applyLifts();
#endif
}

}

$on_mod(Loaded) {
    auto* mod = Mod::get();
    if (mod->getSavedValue<std::string>(PROFILE_KEY, "") == PROFILE_VERSION) {
        return;
    }
    applyProfile();
    mod->setSavedValue<std::string>(PROFILE_KEY, PROFILE_VERSION);
}
