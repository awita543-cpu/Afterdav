#include "simple.hpp"
#include "turbo/turbo.hpp"
#include "turbo/extra.hpp"
#include "fps/lift.hpp"

#include <Geode/modify/CCParticleSystemQuad.hpp>

using namespace geode::prelude;

class $modify(SimpleParticleSystem, CCParticleSystemQuad) {
    void draw() {
        if (afterdav::simple::inLevel()) {
            if (afterdav::lift::switching()) {
                return;
            }
            if (afterdav::simple::engaged() && afterdav::simple::suppress(this)) {
                return;
            }
            if (afterdav::turbo::skipParticle(this)) {
                return;
            }
            if (afterdav::extra::particle(this)) {
                return;
            }
        }
        CCParticleSystemQuad::draw();
    }
};
