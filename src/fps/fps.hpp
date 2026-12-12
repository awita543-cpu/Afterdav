#pragma once

#include <Geode/Geode.hpp>

#include <string>

namespace afterflow::fps {

inline constexpr int OVERLAY_TAG = 1095912535;
inline constexpr int RESOLUTION_MIN = 20;
inline constexpr int RESOLUTION_MAX = 100;
inline constexpr int RESOLUTION_STEP = 5;
inline constexpr int EXTRAP_RATIO_MIN = 2;
inline constexpr int EXTRAP_RATIO_MAX = 4;
inline constexpr int DYNAMIC_FLOOR_MIN = 30;
inline constexpr int DYNAMIC_FLOOR_MAX = 90;
inline constexpr int DYNAMIC_FLOOR_STEP = 10;

enum class Filter {
    Blurry,
    Pixelated,
    Mixed,
};

using Reporter = void (*)(std::string const&);

int resolution();
void setResolution(int percent);
Filter filter();
void setFilter(Filter value);
char const* filterName(Filter value);
bool msaaSupported();
bool msaa();
void setMsaa(bool enabled);

bool extrapolation();
void setExtrapolation(bool enabled);
int extrapolationRatio();
void setExtrapolationRatio(int ratio);
bool extrapolationAuto();
void setExtrapolationAuto(bool enabled);
int extrapolationShare();

bool dynamicResolution();
void setDynamicResolution(bool enabled);
int dynamicFloor();
void setDynamicFloor(int percent);
int dynamicPercent();

void tickFrame();
bool extrapolate(cocos2d::CCNode* scene);

void setReporter(Reporter reporter);
void reset();
void markStale();
void enterBackground();
void enterForeground();

void suspend(bool enabled);
void restoreViewport();

bool begin(cocos2d::CCNode* scene);
void release();
void finish(cocos2d::CCNode* scene);

}
