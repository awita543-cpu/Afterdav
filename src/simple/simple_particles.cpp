#include "simple.hpp"
#include "turbo/turbo.hpp"
#include "turbo/extra.hpp"
#include "fps/lift.hpp"

#include <Geode/modify/CCParticleSystemQuad.hpp>

using namespace geode::prelude;

class $modify(SimpleParticleSystem, CCParticleSystemQuad) {
    void draw() {
        if (afterflow::simple::inLevel()) {
            if (afterflow::lift::switching()) {
                return;
            }
            if (afterflow::simple::engaged() && afterflow::simple::suppress(this)) {
                return;
            }
            if (afterflow::turbo::skipParticle(this)) {
                return;
            }
            if (afterflow::extra::particle(this)) {
                return;
            }
        }
        CCParticleSystemQuad::draw();
    }
};
