#include "boost.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/CCParticleSystemQuad.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

namespace {
    char const* const KEYS[3] = { "boost-no-particles", "boost-no-trails", "boost-no-background" };
    bool g_loaded = false;
    bool g_on[3] = {};

    void load() {
        if (g_loaded) {
            return;
        }
        for (int index = 0; index < 3; ++index) {
            g_on[index] = Mod::get()->getSavedValue<bool>(KEYS[index], false);
        }
        g_loaded = true;
    }
}

namespace afterflow::boost {

bool on(int index) {
    load();
    return index >= 0 && index < 3 && g_on[index];
}

void toggle(int index) {
    load();
    if (index < 0 || index >= 3) {
        return;
    }
    g_on[index] = !g_on[index];
    Mod::get()->setSavedValue<bool>(KEYS[index], g_on[index]);
}

}

class $modify(BoostParticles, CCParticleSystemQuad) {
    void draw() {
        if (afterflow::boost::on(0) && PlayLayer::get()) {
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
        bool hidden = false;
    };

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!m_background) {
            return;
        }
        bool const hide = afterflow::boost::on(2);
        if (hide) {
            m_background->setVisible(false);
            m_fields->hidden = true;
        }
        else if (m_fields->hidden) {
            m_background->setVisible(true);
            m_fields->hidden = false;
        }
    }
};
