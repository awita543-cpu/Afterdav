#pragma once

#include <array>

namespace afterdav::hud {

inline constexpr int HISTORY = 48;

struct Snapshot {
    int fps = 0;
    int low = 0;
    int high = 0;
    int average = 0;
    int onePercent = 0;
    int stutters = 0;
    float frameMs = 0.f;
};

void reset();
void frame();
Snapshot snapshot();
std::array<float, HISTORY> const& history();
int historyHead();

}
