#pragma once

#include <Geode/Geode.hpp>

namespace afterdav::unlock {

inline constexpr int CAP_AGGRESSIVE = -1;

bool supported();
bool on();
bool userOn();
bool forced();
void set(bool enabled);
int cap();
void setCap(int value);
void beginFrame();
double frameInterval(cocos2d::CCDirector* director);

}
