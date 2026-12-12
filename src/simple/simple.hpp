#pragma once

#include <Geode/Geode.hpp>
#include <cstdint>

namespace afterdav::simple {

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
    CoinParticles,
    StarParticles,
    PortalParticles,
    PadParticles,
    OrbParticles,
    DeathParticles,
    CheckpointParticles,
    CompleteParticles,
    GridLines,
    Border,
};

enum class ParticleKind {
    Player,
    Effect,
    Level,
    Coin,
    Star,
    Portal,
    Pad,
    Orb,
    Death,
    Checkpoint,
    Complete,
};

inline constexpr int OPT_COUNT = 20;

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
bool culled(cocos2d::CCParticleSystem* system);
bool suppress(cocos2d::CCParticleSystem* system);
void resetCache();
uint32_t stamp();

}
