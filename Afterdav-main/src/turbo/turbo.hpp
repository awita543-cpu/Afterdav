#pragma once

#include <Geode/Geode.hpp>

namespace afterdav::turbo {

inline constexpr int BUDGET_MIN = 4;
inline constexpr int BUDGET_MAX = 128;

void sample(double seconds, bool real);
double frameAll();
double frameReal();
double target();
int fpsNow();
bool pressureAll();
bool pressureReal();

void beginFrame();
void reset();

bool budgetOn();
void setBudget(bool enabled);
int budgetLimit();
void setBudgetLimit(int limit);
int budgetDrawn();
int budgetSkipped();
bool skipParticle(cocos2d::CCParticleSystem* system);
bool budgetHidden(cocos2d::CCParticleSystem const* system);

bool liteOn();
void setLite(bool enabled);
bool liteActive();
bool liteGeometry();

bool noGlowOn();
void setNoGlow(bool enabled);
bool noGroundOn();
void setNoGround(bool enabled);
bool noMiddlegroundOn();
void setNoMiddleground(bool enabled);
bool noDeathFxOn();
void setNoDeathFx(bool enabled);
bool noShakeOn();
void setNoShake(bool enabled);
bool noMenuParticlesOn();
void setNoMenuParticles(bool enabled);
bool noBgOn();
void setNoBg(bool enabled);
bool lowResBgOn();
void setLowResBg(bool enabled);
bool noParticlesOn();
void setNoParticles(bool enabled);
bool noTrailsOn();
void setNoTrails(bool enabled);

bool noShadowsOn();
void setNoShadows(bool enabled);
bool noPostProcessingOn();
void setNoPostProcessing(bool enabled);
bool noBloomOn();
void setNoBloom(bool enabled);
bool noLensFlareOn();
void setNoLensFlare(bool enabled);
bool noMotionBlurOn();
void setNoMotionBlur(bool enabled);
bool noAmbientOcclusionOn();
void setNoAmbientOcclusion(bool enabled);
bool noReflectionsOn();
void setNoReflections(bool enabled);
bool noWaterEffectsOn();
void setNoWaterEffects(bool enabled);
bool noFogOn();
void setNoFog(bool enabled);
bool noCloudsOn();
void setNoClouds(bool enabled);

}
