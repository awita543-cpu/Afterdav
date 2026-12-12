#pragma once

#include <Geode/Geode.hpp>

namespace afterflow::phone {

inline constexpr int COOL_MIN = 15;
inline constexpr int COOL_MAX = 60;
inline constexpr int COOL_STEP = 5;

bool texturesOn();
void setTextures(bool enabled);
void applyTextureFormat();

bool coolOn();
void setCool(bool enabled);
int coolFps();
void setCoolFps(int fps);
bool coolActive();

bool bufferOn();
void setBuffer(bool enabled);

void beginFrame();
void enterBackground();
void enterForeground();

int temperatureCelsius();

}
