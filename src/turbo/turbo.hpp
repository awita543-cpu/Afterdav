#pragma once

#include <Geode/Geode.hpp>

namespace afterflow::turbo {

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

bool liteOn();
void setLite(bool enabled);
bool liteActive();

}
