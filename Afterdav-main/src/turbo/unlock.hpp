#pragma once

#include <Geode/Geode.hpp>

namespace afterdav::unlock {

inline constexpr int CAP_AGGRESSIVE = -1;
inline constexpr int CAP_CUSTOM_MIN = 10;
inline constexpr int CAP_CUSTOM_MAX = 99999;

bool supported();
bool on();
bool userOn();
bool forced();
void set(bool enabled);
int cap();
void setCap(int value);
void beginFrame();
bool vsyncOn();
void setVsync(bool enabled);
bool vsyncApplied();
bool vsyncFellBack();
double frameInterval(cocos2d::CCDirector* director);

}
