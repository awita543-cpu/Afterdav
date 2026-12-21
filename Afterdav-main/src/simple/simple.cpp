#include "simple.hpp"
#include "bismuth/bismuth.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <unordered_map>

using namespace geode::prelude;

namespace afterdav::simple {

namespace {

constexpr char const* KEY_MASTER = "simple-mode";
constexpr char const* KEYS[OPT_COUNT] = {
    "simple-particles-player",
    "simple-particles-effects",
    "simple-particles-level",
    "simple-trail-icon",
    "simple-trail-fade",
    "simple-wave",
    "simple-rings",
    "simple-impacts",
    "simple-spawn",
    "simple-culling",
    "simple-particles-coin",
    "simple-particles-star",
    "simple-particles-portal",
    "simple-particles-pad",
    "simple-particles-orb",
    "simple-particles-death",
    "simple-particles-checkpoint",
    "simple-particles-complete",
    "simple-grid",
    "simple-border",
};
constexpr bool EMERGENCY_SET[OPT_COUNT] = {
    true, true, true, true, true, false, true, true, true, true,
    true, true, true, true, true, true, true, true, true, true,
};
constexpr uint32_t RELOAD_FRAMES = 30;
constexpr uint32_t VERDICT_MAX_AGE = 1500;
constexpr float CULL_MARGIN = 180.f;
constexpr float PLAYER_REACH = 90.f;
constexpr uint32_t VERDICT_INTERVAL = 48;
constexpr uint32_t KIND_INTERVAL = 400;
constexpr size_t VERDICT_LIMIT = 4096;

struct HiddenState {
    bool trail = false;
    bool wave = false;
};

struct Verdict {
    uint32_t frame = 0;
    uint32_t kindFrame = 0;
    ParticleKind kind = ParticleKind::Level;
    bool offscreen = false;
};

struct Cache {
    bool loaded = false;
    uint32_t reloadFrame = 0;
    bool master = false;
    bool emergency = false;
    bool options[OPT_COUNT] = {};
    uint32_t counter = 0;
    HiddenState hidden[2];
    std::unordered_map<CCParticleSystem const*, Verdict> verdicts;
};

Cache g;

uint32_t currentFrame() {
    auto* director = CCDirector::sharedDirector();
    return director ? static_cast<uint32_t>(director->getTotalFrames()) + 1u : 1u;
}

uint32_t clockMs() {
    static uint32_t lastFrame = 0;
    static uint32_t lastMs = 1;
    uint32_t const frame = currentFrame();
    if (frame != lastFrame) {
        lastFrame = frame;
        auto const now = std::chrono::steady_clock::now().time_since_epoch();
        lastMs = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
        if (lastMs == 0) {
            lastMs = 1;
        }
    }
    return lastMs;
}

bool readBool(char const* key, bool fallback) {
    auto* mod = Mod::get();
    if (!mod || !mod->hasSetting(key)) {
        return fallback;
    }
    return mod->getSettingValue<bool>(key);
}

void writeBool(char const* key, bool value) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(key)) {
        mod->setSettingValue<bool>(key, value);
    }
}

void hideNode(CCNode* node, bool& flag) {
    if (!node) {
        return;
    }
    if (node->isVisible()) {
        node->setVisible(false);
    }
    flag = true;
}

void restoreNode(CCNode* node, bool& flag) {
    if (!flag) {
        return;
    }
    flag = false;
    if (node && !node->isVisible()) {
        node->setVisible(true);
    }
}

}

char const* optKey(Opt option) {
    int const index = static_cast<int>(option);
    return (index >= 0 && index < OPT_COUNT) ? KEYS[index] : "";
}

char const* optKeyAt(int index) {
    return (index >= 0 && index < OPT_COUNT) ? KEYS[index] : "";
}

void reload() {
    g.master = readBool(KEY_MASTER, false);
    for (int index = 0; index < OPT_COUNT; ++index) {
        g.options[index] = readBool(KEYS[index], index != static_cast<int>(Opt::WaveTrail));
    }
    g.loaded = true;
    g.reloadFrame = currentFrame();
}

namespace {

void refreshIfStale() {
    if (!g.loaded || currentFrame() - g.reloadFrame >= RELOAD_FRAMES) {
        reload();
    }
}

}

bool masterOn() {
    refreshIfStale();
    return g.master;
}

void setMaster(bool enabled) {
    writeBool(KEY_MASTER, enabled);
    reload();
}

bool optionOn(int index) {
    if (index < 0 || index >= OPT_COUNT) {
        return false;
    }
    if (!g.loaded) {
        reload();
    }
    return g.options[index];
}

void setOption(int index, bool enabled) {
    if (index < 0 || index >= OPT_COUNT) {
        return;
    }
    writeBool(KEYS[index], enabled);
    reload();
}

int optionsOnCount() {
    if (!g.loaded) {
        reload();
    }
    int total = 0;
    for (int index = 0; index < OPT_COUNT; ++index) {
        if (g.options[index]) {
            ++total;
        }
    }
    return total;
}

void setAllButWave() {
    for (int index = 0; index < OPT_COUNT; ++index) {
        writeBool(KEYS[index], index != static_cast<int>(Opt::WaveTrail));
    }
    reload();
}

void setNone() {
    for (int index = 0; index < OPT_COUNT; ++index) {
        writeBool(KEYS[index], false);
    }
    reload();
}

bool active(Opt option) {
    refreshIfStale();
    int const index = static_cast<int>(option);
    if (index < 0 || index >= OPT_COUNT) {
        return false;
    }
    if (g.master && g.options[index]) {
        return true;
    }
    if (option == Opt::Culling && bismuth::cullActive()) {
        return true;
    }
    return g.emergency && EMERGENCY_SET[index];
}

bool engaged() {
    refreshIfStale();
    return g.master || g.emergency || bismuth::cullActive();
}

void setEmergency(bool enabled) {
    if (g.emergency == enabled) {
        return;
    }
    g.emergency = enabled;
    g.verdicts.clear();
}

bool emergencyOn() {
    return g.emergency;
}

bool inLevel() {
    auto* manager = GameManager::get();
    return manager && manager->m_playLayer;
}

void tickPlayer(PlayerObject* player, int slot) {
    if (!player || slot < 0 || slot > 1) {
        return;
    }
    auto& hidden = g.hidden[slot];
    if (active(Opt::IconTrail)) {
        hideNode(player->m_regularTrail, hidden.trail);
    }
    else {
        restoreNode(player->m_regularTrail, hidden.trail);
    }
    if (active(Opt::WaveTrail)) {
        hideNode(player->m_waveTrail, hidden.wave);
    }
    else {
        restoreNode(player->m_waveTrail, hidden.wave);
    }
}

bool offscreen(CCNode* node, float extra) {
    if (!node || !node->getParent()) {
        return false;
    }
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return false;
    }
    CCSize const win = director->getWinSize();
    if (win.width < 1.f || win.height < 1.f) {
        return false;
    }
    CCPoint const point = node->convertToWorldSpace(CCPointZero);
    if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
        return false;
    }
    float const margin = CULL_MARGIN + std::max(0.f, extra);
    return point.x < -margin || point.x > win.width + margin
        || point.y < -margin || point.y > win.height + margin;
}

ParticleKind classify(CCParticleSystem* system) {
    auto* manager = GameManager::get();
    auto* layer = manager ? manager->m_playLayer : nullptr;
    if (system && layer) {
        CCPoint const at = system->convertToWorldSpace(CCPointZero);
        PlayerObject* const players[2] = { layer->m_player1, layer->m_player2 };
        for (auto* player : players) {
            if (!player || !player->getParent()) {
                continue;
            }
            CCPoint const where = player->getParent()->convertToWorldSpace(player->getPosition());
            float const dx = at.x - where.x;
            float const dy = at.y - where.y;
            if (dx * dx + dy * dy <= PLAYER_REACH * PLAYER_REACH) {
                return ParticleKind::Player;
            }
        }
    }
    if (!system) {
        return ParticleKind::Level;
    }
    if (system->getDuration() >= 0.f) {
        return ParticleKind::Effect;
    }
    return ParticleKind::Level;
}

bool hidesParticle(ParticleKind kind) {
    switch (kind) {
        case ParticleKind::Player: return active(Opt::PlayerParticles);
        case ParticleKind::Effect: return active(Opt::EffectParticles);
        case ParticleKind::Coin: return active(Opt::CoinParticles);
        case ParticleKind::Star: return active(Opt::StarParticles);
        case ParticleKind::Portal: return active(Opt::PortalParticles);
        case ParticleKind::Pad: return active(Opt::PadParticles);
        case ParticleKind::Orb: return active(Opt::OrbParticles);
        case ParticleKind::Death: return active(Opt::DeathParticles);
        case ParticleKind::Checkpoint: return active(Opt::CheckpointParticles);
        case ParticleKind::Complete: return active(Opt::CompleteParticles);
        default: return active(Opt::LevelParticles);
    }
}

void resetCache() {
    g.verdicts.clear();
}

uint32_t stamp() {
    return clockMs();
}

bool culled(CCParticleSystem* system) {
    if (!system || !engaged() || !active(Opt::Culling)) {
        return false;
    }
    auto const found = g.verdicts.find(system);
    return found != g.verdicts.end() && found->second.offscreen
        && clockMs() - found->second.frame < VERDICT_INTERVAL * 2 + 16;
}

bool suppress(CCParticleSystem* system) {
    if (!system) {
        return false;
    }
    bool const hideKinds = active(Opt::PlayerParticles)
        || active(Opt::EffectParticles)
        || active(Opt::LevelParticles);
    bool const cull = active(Opt::Culling);
    if (!hideKinds && !cull) {
        return false;
    }
    uint32_t const frame = clockMs();
    if (g.verdicts.size() > VERDICT_LIMIT) {
        for (auto it = g.verdicts.begin(); it != g.verdicts.end();) {
            if (frame - it->second.frame > VERDICT_MAX_AGE) {
                it = g.verdicts.erase(it);
            }
            else {
                ++it;
            }
        }
        if (g.verdicts.size() > VERDICT_LIMIT) {
            g.verdicts.clear();
        }
    }
    auto& verdict = g.verdicts[system];
    if (verdict.frame == 0 || frame - verdict.frame >= VERDICT_INTERVAL) {
        verdict.frame = frame;
        if (!hideKinds) {
            verdict.kind = ParticleKind::Level;
        }
        else if (verdict.kindFrame == 0 || frame - verdict.kindFrame >= KIND_INTERVAL) {
            verdict.kindFrame = frame;
            verdict.kind = classify(system);
        }
        if (cull) {
            auto const variance = system->getPosVar();
            float const extra = std::max(std::abs(variance.x), std::abs(variance.y));
            verdict.offscreen = offscreen(system, extra);
        }
        else {
            verdict.offscreen = false;
        }
    }
    if (hideKinds && hidesParticle(verdict.kind)) {
        int const kindIndex = verdict.kind == ParticleKind::Player ? 0 : (verdict.kind == ParticleKind::Effect ? 1 : 2);
        bool const userAsked = g.master && g.options[kindIndex];
        if (userAsked && verdict.kind != ParticleKind::Player && system->isActive()) {
            system->stopSystem();
        }
        return true;
    }
    return cull && verdict.offscreen;
}

}
