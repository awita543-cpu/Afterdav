#pragma once

#include <cstdint>

namespace afterflow::lift {

void tick();
void beginSwitch();
bool switching();
bool fastOn();
int fastFrames();
bool pressure();
bool inLevel();
bool hudOn();
bool particlesOn();
bool spriteOn();
bool streakOn();
bool labelOn();
bool hudSkip();
uint32_t frame();

}
