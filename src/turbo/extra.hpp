#pragma once

#include <Geode/Geode.hpp>

namespace afterflow::extra {

inline constexpr int THIN_MIN = 10;
inline constexpr int THIN_MAX = 100;
inline constexpr int THIN_STEP = 5;
inline constexpr int FREEZE_MIN = 100;
inline constexpr int FREEZE_MAX = 800;
inline constexpr int FREEZE_STEP = 25;
inline constexpr int CLEAN_MIN = 1;
inline constexpr int CLEAN_MAX = 30;
inline constexpr int CLEAN_STEP = 1;

bool thinOn();
void setThin(bool enabled);
int thinPercent();
void setThinPercent(int percent);
int thinCount();

bool freezeOn();
void setFreeze(bool enabled);
int freezeMargin();
void setFreezeMargin(int margin);
int freezeCount();

bool cleanOn();
void setClean(bool enabled);
int cleanDelay();
void setCleanDelay(int seconds);
int cleanRuns();

void beginFrame();
void reset();
bool particle(cocos2d::CCParticleSystem* system);

}
