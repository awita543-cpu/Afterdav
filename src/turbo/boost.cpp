#include "boost.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

namespace {
    constexpr int COUNT = 22;
    char const* const KEYS[COUNT] = {
        "boost-no-particles", "boost-no-trails", "boost-no-background",
        "boost-no-glow", "boost-no-ground", "boost-no-middleground",
        "boost-no-death", "boost-no-shake", "boost-no-menu-particles",
        "boost-no-shine", "boost-no-rings", "boost-no-dash",
        "boost-no-wave-trail", "boost-no-progress",
        "boost-no-player-circles", "boost-no-scale-circle", "boost-no-bump",
        "boost-no-spawn", "boost-no-complete", "boost-no-dart-streak",
        "boost-no-fade-streak", "boost-no-spider-run",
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

namespace afterdav::boost {

bool on(int index) {
    load();
    return index >= 0 && index < COUNT && g_on[index];
}

bool inLevel(int index) {
    return on(index) && PlayLayer::get() != nullptr;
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
        if (afterdav::boost::on(PlayLayer::get() ? 0 : 8)) {
            return;
        }
        CCParticleSystemQuad::draw();
    }
};

class $modify(BoostStreak, CCMotionStreak) {
    void draw() {
        if (afterdav::boost::on(1) && PlayLayer::get()) {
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
        bool progress = false;
        unsigned hudTick = 0;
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
        if (object && afterdav::boost::on(3)) {
            object->m_hasNoGlow = true;
        }
        PlayLayer::addObject(object);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto* fields = m_fields.self();
        apply(m_background, afterdav::boost::on(2), fields->background);
        bool second = fields->ground;
        apply(m_groundLayer, afterdav::boost::on(4), fields->ground);
        apply(m_groundLayer2, afterdav::boost::on(4), second);
        apply(m_middleground, afterdav::boost::on(5), fields->middle);
        if ((fields->hudTick++ % 20) == 0) {
            bool const hide = afterdav::boost::on(13);
            if (hide || fields->progress) {
                for (char const* id : { "progress-bar", "percentage-label" }) {
                    if (auto* node = m_uiLayer ? m_uiLayer->getChildByIDRecursive(id) : nullptr) {
                        node->setVisible(!hide);
                    }
                }
                fields->progress = hide;
            }
        }
    }
};

class $modify(BoostDeath, PlayerObject) {
    void playDeathEffect() {
        if (afterdav::boost::on(6) && PlayLayer::get()) {
            return;
        }
        PlayerObject::playDeathEffect();
    }
};

class $modify(BoostShake, GJBaseGameLayer) {
    void shakeCamera(float duration, float strength, float interval) {
        if (afterdav::boost::on(7) && PlayLayer::get()) {
            return;
        }
        GJBaseGameLayer::shakeCamera(duration, strength, interval);
    }
};
