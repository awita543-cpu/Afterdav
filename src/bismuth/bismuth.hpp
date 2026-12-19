#pragma once

namespace cocos2d {
class CCDirector;
}

class GJBaseGameLayer;
class PlayLayer;

namespace afterdav::bismuth {

inline constexpr int RATIO_MIN = 2;
inline constexpr int RATIO_MAX = 8;
inline constexpr int OPT_COUNT = 8;

enum class Opt {
    Divide,
    Smart,
    Uncap,
    Trim,
    Cull,
    Patches,
    Lazy,
    Dedupe,
};

char const* optKey(Opt option);

bool masterOn();
void setMaster(bool enabled);

bool optionOn(Opt option);
void setOption(Opt option, bool enabled);
int optionsOnCount();

int ratio();
void setRatio(int value);

void resetDefaults();

bool divideActive();
bool cachedDivideActive();
bool loopDivideActive();
bool skipIteration(cocos2d::CCDirector* director);
float adjustDelta(float dt);
bool skipVisibility(GJBaseGameLayer* layer);
void applyDedupe(PlayLayer* layer);
bool smartActive();
bool uncapActive();
bool trimActive();
bool cullActive();
bool patchesActive();
bool lazyActive();
bool dedupeActive();
int dedupeRemoved();

}
