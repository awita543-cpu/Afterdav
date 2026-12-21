#pragma once

namespace cocos2d {
class CCDirector;
}

class PlayLayer;

namespace afterdav::bismuth {

inline constexpr int RATIO_MIN = 2;
inline constexpr int RATIO_MAX = 24;
inline constexpr int OPT_COUNT = 12;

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
    Light,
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
void keepDedupe(PlayLayer* layer, float dt);
void tickFrame();
void resetDedupe();
bool smartActive();
bool uncapActive();
bool trimActive();
bool cullActive();
bool reportOn();
void setReport(bool enabled);
bool dedupeActive();
bool glowActive();
bool autoActive();
bool thinActive();
bool freezeActive();
bool lightActive();
int dedupeRemoved();

enum class Tune {
    Textures,
    Steady,
    Reset,
};

inline constexpr int TUNE_COUNT = 3;
inline constexpr int RECHECK_MAX = 2;

bool tuneOn(Tune option);
void setTune(Tune option, bool enabled);
int recheck();
int recheckFrames();
void setRecheck(int value);
void beginLoad();
void endLoad();
bool loadGlow();
void trimTextures();

enum class Aggr {
    Groups,
    Animated,
    Nearby,
    Deep,
};

constexpr int AGGR_STRENGTH_MIN = 20;
constexpr int AGGR_STRENGTH_MAX = 80;
constexpr int AGGR_STRENGTH_STEP = 10;

bool aggressiveOn();
bool aggressiveActive();
void setAggressive(bool enabled);
bool aggressiveFlag(Aggr flag);
void setAggressiveFlag(Aggr flag, bool enabled);
int aggressiveStrength();
void setAggressiveStrength(int value);

enum class Reason {
    Disabled,
    NoFrame,
    Settle,
    Pressure,
    Pause,
    Camera,
    Player,
    Shift,
    Scene,
    Count,
};

struct Diag {
    unsigned long long full = 0;
    unsigned long long reused = 0;
    unsigned long long forced[static_cast<int>(Reason::Count)] = {};
    double drawMs = 0.0;
    double logicMs = 0.0;
    double extraMs = 0.0;
    double presentMs = 0.0;
    float forcedRate = 0.f;
};

void noteFull();
void noteReuse();
void noteForced(Reason reason);
void notePresent(double seconds);
void noteVisit(double seconds);
void noteUpdate(double seconds);
void noteVisibility(double seconds);
void beginPresent();
void endPresent();
Diag const& diag();
char const* reasonName(Reason reason);

}
