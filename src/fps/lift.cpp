#include "lift.hpp"

#include "turbo/turbo.hpp"
#include "simple/simple.hpp"
#include "bismuth/bismuth.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/CCLabelBMFont.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCParticleSystem.hpp>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <cstring>

using namespace geode::prelude;

namespace afterdav::lift {

namespace {

struct Cache {
    bool loaded = false;
    bool fast = true;
    int frames = 40;
    bool hud = true;
    bool particles = true;
    bool sprite = true;
    bool streak = true;
    bool label = true;
    uint32_t frame = 0;
    uint32_t stamp = 0;
    uint32_t switchLeft = 0;
    uint32_t hudTick = 0;
    bool inLevel = false;
};

Cache g;

bool readBool(char const* key, bool fallback) {
    auto* mod = Mod::get();
    return mod->hasSetting(key) ? mod->getSettingValue<bool>(key) : fallback;
}

void refresh() {
    auto* mod = Mod::get();
    g.fast = readBool("fast-switch", true);
    g.frames = mod->hasSetting("fast-switch-frames")
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>("fast-switch-frames")), 10, 150)
        : 40;
    bool const trim = afterdav::bismuth::trimActive();
    g.hud = trim || readBool("lift-hud", true);
    g.particles = trim || readBool("lift-particles", true);
    g.sprite = trim || readBool("lift-sprite", true);
    g.streak = trim || readBool("lift-streak", true);
    g.label = trim || readBool("lift-label", true);
    g.loaded = true;
}

}

void tick() {
    ++g.frame;
    g.inLevel = PlayLayer::get() != nullptr;
    if (!g.loaded || g.frame - g.stamp >= 30) {
        g.stamp = g.frame;
        refresh();
    }
    if (g.switchLeft > 0) {
        --g.switchLeft;
    }
}

void beginSwitch() {
    if (!g.loaded) {
        refresh();
    }
    g.hudTick = 0;
    g.switchLeft = g.fast ? static_cast<uint32_t>(g.frames) : 0;
}

bool switching() {
    return g.switchLeft > 0;
}

bool fastOn() {
    return g.fast;
}

int fastFrames() {
    return g.frames;
}

bool pressure() {
    return turbo::pressureReal() || bismuth::trimActive();
}

bool inLevel() {
    return g.inLevel;
}

bool hudOn() {
    return g.hud;
}

bool particlesOn() {
    return g.particles;
}

bool spriteOn() {
    return g.sprite;
}

bool streakOn() {
    return g.streak;
}

bool labelOn() {
    return g.label;
}

bool hudSkip() {
    if (!g.hud) {
        return false;
    }
    uint32_t const stride = (pressure() || turbo::liteGeometry()) ? 4u : 2u;
    return (++g.hudTick % stride) != 0;
}

uint32_t frame() {
    return g.frame;
}

}

class $modify(LiftPlayLayer, PlayLayer) {
    void updateProgressbar() {
        if (afterdav::lift::hudSkip()) {
            return;
        }
        PlayLayer::updateProgressbar();
    }
};

class $modify(LiftParticleSystem, CCParticleSystem) {
    struct Fields {
        float carry = 0.f;
        uint32_t phase = 0;
    };

    void update(float delta) {
        auto* fields = m_fields.self();
        bool const switching = afterdav::lift::switching() && afterdav::lift::inLevel();
        bool const eased = afterdav::lift::inLevel() && (afterdav::turbo::liteGeometry() || (afterdav::lift::particlesOn() && afterdav::lift::pressure()));
        bool const hidden = afterdav::lift::inLevel() && (afterdav::simple::culled(this) || afterdav::turbo::budgetHidden(this));
        if (!switching && !eased && !hidden) {
            if (fields->carry > 0.f) {
                delta += fields->carry;
                fields->carry = 0.f;
            }
            CCParticleSystem::update(delta);
            return;
        }
        uint32_t const stride = hidden ? 4u : (switching ? 3u : 2u);
        fields->carry += delta;
        if ((++fields->phase % stride) != 0) {
            return;
        }
        float const step = std::min(fields->carry, 0.1f);
        fields->carry = 0.f;
        CCParticleSystem::update(step);
    }
};

class $modify(LiftMotionStreak, CCMotionStreak) {
    struct Fields {
        float carry = 0.f;
        bool skip = false;
    };

    void update(float delta) {
        auto* fields = m_fields.self();
        if (!afterdav::lift::streakOn() || !afterdav::lift::pressure() || !afterdav::lift::inLevel()) {
            if (fields->carry > 0.f) {
                delta += fields->carry;
                fields->carry = 0.f;
            }
            CCMotionStreak::update(delta);
            return;
        }
        fields->carry += delta;
        fields->skip = !fields->skip;
        if (fields->skip) {
            return;
        }
        float const step = std::min(fields->carry, 0.1f);
        fields->carry = 0.f;
        CCMotionStreak::update(step);
    }
};

class $modify(LiftSprite, CCSprite) {
    void draw() {
        if (afterdav::lift::spriteOn() && this->getOpacity() == 0 && afterdav::lift::inLevel()) {
            return;
        }
        CCSprite::draw();
    }
};

class $modify(LiftLabel, CCLabelBMFont) {
    void setString(char const* newString, bool needUpdateLabel) {
        if (needUpdateLabel && newString && afterdav::lift::labelOn()) {
            char const* current = this->getString();
            if (current && std::strcmp(current, newString) == 0) {
                return;
            }
        }
        CCLabelBMFont::setString(newString, needUpdateLabel);
    }
};
