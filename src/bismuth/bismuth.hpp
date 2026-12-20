#pragma once

namespace cocos2d {
class CCDirector;
}

class PlayLayer;

namespace afterdav::bismuth {

inline constexpr int RATIO_MIN = 2;
inline constexpr int RATIO_MAX = 24;
inline constexpr int OPT_COUNT = 11;

enum class Opt {
    Divide,
    Smart,
    Uncap,
    Trim,
    Cull,
    Patches,
    Dedupe,
    Glow,
    AutoRatio,
    Thin,
    Freeze,
};

char const* optKey(Opt option);

bool masterOn();
void setMaster(bool enabled);

bool optionOn(Opt option);
void setOption(Opt option, bool enabled);
int optionsOnCount();

int ratio();
int effectiveRatio();
void setRatio(int value);

void resetDefaults();

bool divideActive();
bool cachedDivideActive();
bool loopDivideActive();
bool skipIteration(cocos2d::CCDirector* director);
bool insideSkip();
void noteDraw(double seconds);
float adjustDelta(float dt);
void applyDedupe(PlayLayer* layer);
void releaseOwner(PlayLayer* layer);
void noteSplit(double real, double cheap);
bool mobileAutoActive();
void resetAuto();
void keepDedupe(PlayLayer* layer);
void resetDedupe();
bool smartActive();
bool uncapActive();
bool trimActive();
bool mobileLite();
bool cullActive();
bool patchesActive();
bool dedupeActive();
bool glowActive();
bool autoActive();
bool thinActive();
bool freezeActive();
int dedupeRemoved();

}
