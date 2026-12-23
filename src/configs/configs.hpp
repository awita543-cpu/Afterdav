#pragma once

#include <Geode/Geode.hpp>
#include <array>
#include <functional>

namespace afterdav::configs {

struct Core {
    int stage = 0;
    bool orbOn = false;
    int orbTicks = 16;
    std::array<int, 8> modeTicks {};
    bool dhtOn = true;
    int dhtStage = -1;
};

void open(bool spanish, cocos2d::ccColor3B accent, std::function<Core()> read, std::function<void(Core const&)> write);

}
