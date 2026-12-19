#pragma once

namespace afterdav::bismuth {

inline constexpr int RATIO_MIN = 2;
inline constexpr int RATIO_MAX = 8;
inline constexpr int OPT_COUNT = 6;

enum class Opt {
    Divide,
    Smart,
    Uncap,
    Trim,
    Cull,
    Patches,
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
bool smartActive();
bool uncapActive();
bool trimActive();
bool cullActive();
bool patchesActive();

}
