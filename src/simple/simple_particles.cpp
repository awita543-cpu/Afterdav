#include "simple.hpp"

#include <Geode/modify/CCParticleSystemQuad.hpp>

using namespace geode::prelude;

class $modify(SimpleParticleSystem, CCParticleSystemQuad) {
    void draw() {
        if (afterflow::simple::masterOn()
            && afterflow::simple::inLevel()
            && afterflow::simple::suppress(this)) {
            return;
        }
        CCParticleSystemQuad::draw();
    }
};
