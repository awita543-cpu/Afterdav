#include "boost.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

namespace {
    constexpr int COUNT = 9;
    char const* const KEYS[COUNT] = {
        "boost-no-particles", "boost-no-trails", "boost-no-background",
        "boost-no-glow", "boost-no-ground", "boost-no-middleground",
        "boost-no-death", "boost-no-shake", "boost-no-menu-particles",
    };
    bool g_loaded = false;
    bool g_on[COUNT] = {};

    void load() {
        if (g_loaded) {
            return;
        }
        for (int index = 0; index < COUNT; ++index) {
            g_on[index] = Mod::get()->getSavedValue<bool>(KEYS[index], false);
        }
        g_loaded = true;
    }
}

namespace afterflow::boost {

bool on(int index) {
    load();
    return index >= 0 && index < COUNT && g_on[index];
}

int activeCount() {
    load();
    int total = 0;
    for (int index = 0; index < COUNT; ++index) {
        total += g_on[index] ? 1 : 0;
    }
    return total;
}

void toggle(int index) {
    load();
    if (index < 0 || index >= COUNT) {
        return;
    }
    g_on[index] = !g_on[index];
    Mod::get()->setSavedValue<bool>(KEYS[index], g_on[index]);
}

}

class $modify(BoostParticles, CCParticleSystemQuad) {
    void draw() {
        if (afterflow::boost::on(PlayLayer::get() ? 0 : 8)) {
            return;
        }
        CCParticleSystemQuad::draw();
    }
};

class $modify(BoostStreak, CCMotionStreak) {
    void draw() {
        if (afterflow::boost::on(1) && PlayLayer::get()) {
            return;
        }
        CCMotionStreak::draw();
    }
};

class $modify(BoostBackground, PlayLayer) {
    struct Fields {
        bool background = false;
        bool ground = false;
        bool middle = false;
    };

    static void apply(cocos2d::CCNode* node, bool hide, bool& hidden) {
        if (!node) {
            return;
        }
        if (hide) {
            if (node->isVisible()) {
                node->setVisible(false);
                hidden = true;
            }
        }
        else if (hidden) {
            node->setVisible(true);
            hidden = false;
        }
    }

    void addObject(GameObject* object) {
        if (object && afterflow::boost::on(3)) {
            object->m_hasNoGlow = true;
        }
        PlayLayer::addObject(object);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto* fields = m_fields.self();
        apply(m_background, afterflow::boost::on(2), fields->background);
        bool second = fields->ground;
        apply(m_groundLayer, afterflow::boost::on(4), fields->ground);
        apply(m_groundLayer2, afterflow::boost::on(4), second);
        apply(m_middleground, afterflow::boost::on(5), fields->middle);
    }
};

class $modify(BoostDeath, PlayerObject) {
    void playDeathEffect() {
        if (afterflow::boost::on(6) && PlayLayer::get()) {
            return;
        }
        PlayerObject::playDeathEffect();
    }
};

class $modify(BoostShake, GJBaseGameLayer) {
    void shakeCamera(float duration, float strength, float interval) {
        if (afterflow::boost::on(7) && PlayLayer::get()) {
            return;
        }
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};
