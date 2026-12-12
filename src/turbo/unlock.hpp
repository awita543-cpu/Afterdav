#pragma once

#include <Geode/Geode.hpp>

namespace afterdav::unlock {

bool supported();
bool on();
void set(bool enabled);
void beginFrame();
double frameInterval(cocos2d::CCDirector* director);

}
