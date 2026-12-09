#pragma once

#include <Geode/Geode.hpp>

namespace afterflow::simple {

enum class Opt {
    PlayerParticles,
    EffectParticles,
    LevelParticles,
    IconTrail,
    FadeTrail,
    WaveTrail,
    Rings,
    Impacts,
    Spawn,
    Culling,
};

enum class ParticleKind {
    Player,
    Effect,
    Level,
};

inline constexpr int OPT_COUNT = 10;

char const* optKey(Opt option);
char const* optKeyAt(int index);

bool masterOn();
void setMaster(bool enabled);

bool optionOn(int index);
void setOption(int index, bool enabled);
int optionsOnCount();

void setAllButWave();
void setNone();

void reload();
bool active(Opt option);
bool engaged();
void setEmergency(bool enabled);
bool emergencyOn();

void tickPlayer(PlayerObject* player, int slot);
bool offscreen(cocos2d::CCNode* node, float extra);
ParticleKind classify(cocos2d::CCParticleSystem* system);
bool hidesParticle(ParticleKind kind);
bool inLevel();
bool suppress(cocos2d::CCParticleSystem* system);
void resetCache();

}
