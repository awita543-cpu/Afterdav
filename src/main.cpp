#include <array>
#include <Geode/Geode.hpp>
#include <random>
#include "spam/spam.hpp"
#include "core/afterdav.hpp"
#include "core/delay_search.hpp"
#include "dht/dht.hpp"
#include "customization/themes.hpp"
#include "spam/spam_config.hpp"
#include "path/path.hpp"
#include "fps/fps.hpp"
#include "fps/lift.hpp"
#include "simple/simple.hpp"
#include "bismuth/bismuth.hpp"
#include "bismuth/light.hpp"
#include "turbo/turbo.hpp"
#include "turbo/extra.hpp"
#include "turbo/phone.hpp"
#include "turbo/unlock.hpp"
#include "configs/configs.hpp"
#include "hud/stats.hpp"
#include "turbo/boost.hpp"
#include "shadow/shadow.hpp"
#include "versions/versions.hpp"
#include "assist/timing.hpp"
#include <Geode/utils/general.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/utils/VersionInfo.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/SceneEvent.hpp>
#include <Geode/cocos/touch_dispatcher/CCTouchDispatcher.h>
#include <Geode/cocos/misc_nodes/CCRenderTexture.h>
#include <Geode/cocos/platform/CCGL.h>
#include <Geode/cocos/shaders/CCGLProgram.h>
#include <Geode/cocos/kazmath/include/kazmath/kazmath.h>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/AppDelegate.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/RingObject.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/cocos/layers_scenes_transitions_nodes/CCTransition.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cwctype>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

#ifdef GEODE_IS_MACOS
#include <signal.h>
#include <sys/types.h>
#include <unistd.h>
#endif

using namespace geode::prelude;
using namespace afterdav;

namespace {

    constexpr int MOD_HOOK_PRIORITY = -1000000;
    constexpr float TICK_DURATION = 0.25f;
    constexpr char const* KEYBIND_STAGE = "keybind-stage";
    constexpr char const* KEYBIND_TERMINAL = "keybind-terminal";
    constexpr char const* KEYBIND_INTRO_DONE = "keybind-intro-done";
    constexpr char const* KEYBIND_CLICK_P1 = "keybind-click-p1";
    constexpr char const* KEYBIND_CLICK_P2 = "keybind-click-p2";
    constexpr char const* KEYBIND_STAGE_PREV = "keybind-stage-prev";
    constexpr char const* KEYBIND_CLICK_SOUND = "keybind-click-sound";
    constexpr char const* KEYBIND_PERF_PROTECTION = "keybind-perf-protection";
    constexpr char const* KEYBIND_SPAM = "keybind-spam-toggle";
    constexpr char const* KEYBIND_PATH = "keybind-path-toggle";
    void spamToggle();
    void pathToggle();

    constexpr size_t RECENT_LOG_CAPACITY = 64;
    std::mutex g_recentLogMutex;
    std::deque<std::string> g_recentLog;

    struct LogWorker {
        std::mutex mutex;
        std::condition_variable wake;
        std::vector<std::string> pending;
        std::filesystem::path path;
        bool started = false;
    };

    LogWorker& logWorker() {
        static LogWorker* worker = new LogWorker();
        return *worker;
    }

#ifdef _WIN32
    HANDLE g_terminalLogHandle = INVALID_HANDLE_VALUE;
    std::mutex g_terminalLogIoMutex;
    std::string g_windowsTerminalLogFileName = "afterdav-terminal.log";
#endif

    constexpr uint64_t typeBit(GameObjectType objectType) {
        return 1ull << static_cast<int>(objectType);
    }

    constexpr uint64_t COLLIDING_OBJECT_TYPES = typeBit(GameObjectType::Solid) | typeBit(GameObjectType::Hazard) | typeBit(GameObjectType::Slope) |
                                         typeBit(GameObjectType::CollisionObject) | typeBit(GameObjectType::AnimatedHazard);

    constexpr uint64_t HAZARD_OBJECT_TYPES = typeBit(GameObjectType::Hazard) | typeBit(GameObjectType::AnimatedHazard);

    constexpr uint64_t INTERACTABLE_OBJECT_TYPES =
        typeBit(GameObjectType::YellowJumpPad) | typeBit(GameObjectType::PinkJumpPad) | typeBit(GameObjectType::RedJumpPad) |
        typeBit(GameObjectType::GravityPad) | typeBit(GameObjectType::SpiderPad) | typeBit(GameObjectType::YellowJumpRing) |
        typeBit(GameObjectType::PinkJumpRing) | typeBit(GameObjectType::RedJumpRing) | typeBit(GameObjectType::GravityRing) |
        typeBit(GameObjectType::GreenRing) | typeBit(GameObjectType::DropRing) | typeBit(GameObjectType::CustomRing) |
        typeBit(GameObjectType::DashRing) | typeBit(GameObjectType::GravityDashRing) | typeBit(GameObjectType::SpiderOrb) |
        typeBit(GameObjectType::InverseGravityPortal) | typeBit(GameObjectType::NormalGravityPortal) |
        typeBit(GameObjectType::GravityTogglePortal);

    constexpr uint64_t MODE_PORTAL_OBJECT_TYPES =
        typeBit(GameObjectType::ShipPortal) | typeBit(GameObjectType::CubePortal) | typeBit(GameObjectType::BallPortal) |
        typeBit(GameObjectType::UfoPortal) | typeBit(GameObjectType::WavePortal) | typeBit(GameObjectType::RobotPortal) |
        typeBit(GameObjectType::SpiderPortal) | typeBit(GameObjectType::SwingPortal) | typeBit(GameObjectType::DualPortal) |
        typeBit(GameObjectType::SoloPortal) | typeBit(GameObjectType::TeleportPortal) | typeBit(GameObjectType::TeleportOrb);

    constexpr uint64_t SIZE_PORTAL_OBJECT_TYPES = typeBit(GameObjectType::RegularSizePortal) | typeBit(GameObjectType::MiniSizePortal);

    constexpr int HOLD_SAMPLE_COUNT = 8;
    constexpr int SPIDER_LAND_TICKS = 12;
    constexpr int SPAM_STREAK_COUNT = 3;
    constexpr int WAVE_TURN_MARGIN_TICKS[] = { 4, 8, 12 };
    constexpr int WAVE_MIN_TURN_TICKS = 6;
    constexpr int WAVE_ESCAPE_TICKS = 16;
    constexpr int WAVE_REACTION_TICKS = 12;
    constexpr int ROBOT_HOLD_TICKS[] = { 6, 14, 26, 45 };
    constexpr int SPIDER_RETAP_TICKS[] = { 4, 8, 12 };
    constexpr int SPIDER_MIN_RETAP_TICKS = 4;
    constexpr int SHIP_RECOVERY_TICKS[] = { 8, 16, 24 };
    constexpr int UFO_REFLAP_TICKS[] = { 6, 12, 18 };

    bool hasType(uint64_t typeMask, GameObject* gameObject) {
        auto objectType = static_cast<unsigned>(gameObject->m_objectType);
        return objectType < 64 && ((typeMask >> objectType) & 1);
    }

#ifdef AFTERDAV_LEGACY_GEODE
    using GameIntList = gd::vector<int>;
    using GameObjectList = gd::vector<GameObject*>;
#else
    using GameIntList = std::vector<int>;
    using GameObjectList = std::vector<GameObject*>;
#endif

    template <class T>
    T* childByType(CCNode* node) {
        if (!node) {
            return nullptr;
        }
        auto* children = node->getChildren();
        if (!children) {
            return nullptr;
        }
        for (unsigned int index = 0; index < children->count(); ++index) {
            auto* child = static_cast<CCNode*>(children->objectAtIndex(index));
            if (!child) {
                continue;
            }
            if (auto* typed = typeinfo_cast<T*>(child)) {
                return typed;
            }
        }
        return nullptr;
    }

    float speedPortalValue(int objectId) {
        switch (objectId) {
            case 200: return 0.7f;
            case 201: return 0.9f;
            case 202: return 1.1f;
            case 203: return 1.3f;
            case 1334: return 1.6f;
            default: return 0.f;
        }
    }

    struct Stage {
        bool isEnabled;
        int ticksAllModes;
        int ticksWaveMode;
        bool isCustom;
        int orbTicks;
    };

    constexpr Stage STAGE_TABLE[] = {
        { true, 2, 2, false, 2 },
        { true, 4, 4, false, 4 },
        { true, 8, 8, false, 8 },
        { true, 16, 8, false, 16 },
        { true, 24, 12, false, 24 },
        { true, 32, 16, false, 32 },
        { true, 40, 20, false, 40 },
        { true, 80, 40, false, 80 },
        { false, 0, 0, false, -1 },
    };
    constexpr int STAGE_TABLE_SIZE = sizeof(STAGE_TABLE) / sizeof(STAGE_TABLE[0]);

    constexpr int STAGE_MAX_STAGES = 24;
    constexpr int CUSTOM_STAGE_LIMIT = 4;
    constexpr int CUSTOM_TICKS_MIN = 1;
    constexpr int CUSTOM_TICKS_MAX = MAX_DELAY_TICKS;
    constexpr int CUSTOM_TICKS_SAFE = 120;
    constexpr int FLYER_SEARCH_SAFE_TICKS = 40;
    constexpr int SEARCH_SCALE_START_TICKS = 60;
    constexpr int ORB_BUFFER_MAX = 380;
    int g_searchWindowTicks = 0;
    constexpr int ORB_BUFFER_DEFAULT = 16;
    constexpr int MODE_TICK_COUNT = 8;
    char const* const MODE_TICK_NAMES[MODE_TICK_COUNT] = {
        "cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing"
    };

    struct CustomStage {
        int ticksAll;
        int ticksWave;
    };

    std::vector<CustomStage> g_customStages;
    bool g_customStagesLoaded = false;

    int clampCustomTicks(int value) {
        return std::clamp(value, CUSTOM_TICKS_MIN, CUSTOM_TICKS_MAX);
    }

    int g_advantageTicks = 0;
    int g_orbWaitDelay = -1;
    double g_orbSub = 0.0;
    bool g_orbWaitSurvive = false;
    int g_orbWaitResult = -1;
    int g_orbScanFrom = 0;
    afterdav::timing::DupGuard g_orbPressGuard;
    afterdav::timing::TickEstimator g_tickEstimator;
    afterdav::timing::Motion g_motionP1;
    afterdav::timing::Motion g_motionP2;
    int g_teleportTick = -1000000;
    unsigned g_teleportCount = 0;
    void const* g_lastPortalP1 = nullptr;
    void const* g_lastPortalP2 = nullptr;

    unsigned g_orbSearchFrame = 0;
    double g_orbSearchFrameMs = 0.0;
    constexpr double BUDGET_REFERENCE_FRAME_MS = 1000.0 / 60.0;
    constexpr double WORK_FLOOR_CAP_MS = 24.0;
    constexpr double WORK_FLOOR_FACTOR = 6.0;
    constexpr double ORB_FLOOR_CAP_MS = 5.0;
    double g_simTickMs = 0.0;
    double g_workFloorMs = 0.0;

    unsigned g_floorFrame = 0;
    double g_floorSpentMs = 0.0;
    int g_floorDepth = 0;

    unsigned floorFrameNow() {
        auto* frameDirector = CCDirector::get();
        return frameDirector ? static_cast<unsigned>(frameDirector->getTotalFrames()) : 0u;
    }

    void floorSyncFrame() {
        unsigned const frame = floorFrameNow();
        if (frame != g_floorFrame) {
            g_floorFrame = frame;
            g_floorSpentMs = 0.0;
        }
    }

    void setWorkFloor(int horizonTicks) {
        floorSyncFrame();
        double const full = afterdav::timing::workFloorMs(g_simTickMs, horizonTicks, WORK_FLOOR_FACTOR, WORK_FLOOR_CAP_MS);
        g_workFloorMs = std::max(full * 0.25, full - g_floorSpentMs);
    }

    struct WorkFloorReset {
        std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
        WorkFloorReset() {
            ++g_floorDepth;
        }
        ~WorkFloorReset() {
            g_workFloorMs = 0.0;
            if (--g_floorDepth == 0) {
                floorSyncFrame();
                g_floorSpentMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
            }
        }
    };

    double g_assistCostMs = 0.0;
    double g_frameEmaMs = 0.0;
    double g_assistRefDt = 1.0 / 60.0;
    double g_assistDebt = 0.0;

    struct AssistCost {
        std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
        ~AssistCost() {
            g_assistCostMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        }
    };

    void rearmAssist();
    bool ensureGhosts(PlayLayer* gameLayer);
    bool intercept(GJBaseGameLayer* baseGameLayer, bool isDown, bool isFirstPlayer);
    void recordRealInput(bool isDown, PlayerObject* player1);
    void sweepGhostLayer();
    int pathAction(PlayLayer* playLayer, PlayerObject* player, SpamMode mode);
    void pathWarm(PlayLayer* playLayer, PlayerObject* player);

    constexpr double LADDER_REFERENCE_WORK = 1408.0;

    struct SearchAdvantage {
        double budgetScale;
        double frameCap;
        double floorCapMs;
    };

    double ladderWork(int ticks) {
        double sims = static_cast<double>(ticks);
        return sims * static_cast<double>(ticks + 12);
    }

    std::vector<SearchAdvantage> const& advantageTable() {
        static std::vector<SearchAdvantage> const table = [] {
            std::vector<SearchAdvantage> built;
            built.reserve(CUSTOM_TICKS_MAX + 1);
            for (int ticks = 0; ticks <= CUSTOM_TICKS_MAX; ++ticks) {
                double const t = static_cast<double>(ticks) / static_cast<double>(CUSTOM_TICKS_MAX);
                SearchAdvantage entry;
                double const curve = 1.0 + 11.0 * std::pow(t, 1.8);
                double const needed = 1.1 * ladderWork(ticks) / LADDER_REFERENCE_WORK;
                entry.budgetScale = std::clamp(std::max(curve, needed), 1.0, 150.0);
                if (!built.empty()) {
                    entry.budgetScale = std::max(entry.budgetScale, built.back().budgetScale);
                }
                entry.frameCap = 0.85 + 6.5 * std::pow(t, 1.4);
                entry.floorCapMs = 6.0 + 494.0 * std::pow(t, 1.4);
                built.push_back(entry);
            }
            return built;
        }();
        return table;
    }

    SearchAdvantage const& advantageAt(int ticks) {
        return advantageTable()[static_cast<size_t>(std::clamp(ticks, 0, CUSTOM_TICKS_MAX))];
    }

    void showHighTicksPopup() {
        bool const es = Mod::get()->getSettingValue<std::string>("ui-language") == "es";
        std::string message = es ? fmt::format(
            "retrasos de mas de {0} ticks pueden dar lag o funcionar peor que {0}.\n"
            "tu juego puede trabarse o la etapa puede portarse raro.",
            CUSTOM_TICKS_SAFE
        ) : fmt::format(
            "delays over {0} ticks may lag or work worse than {0}.\n"
            "your game might stutter or the stage might act weird.",
            CUSTOM_TICKS_SAFE
        );
        FLAlertLayer::create(es ? "advertencia" : "warning", message.c_str(), es ? "entendido" : "ok i understand")->show();
    }

    void loadCustomStages() {
        if (g_customStagesLoaded) {
            return;
        }
        g_customStagesLoaded = true;
        g_customStages.clear();
        std::string raw = Mod::get()->getSavedValue<std::string>("custom-stages", "");
        size_t start = 0;
        while (start <= raw.size()) {
            size_t end = raw.find(';', start);
            if (end == std::string::npos) {
                end = raw.size();
            }
            std::string piece = raw.substr(start, end - start);
            if (!piece.empty() && static_cast<int>(g_customStages.size()) < CUSTOM_STAGE_LIMIT) {
                int ticksAll = 0;
                int ticksWave = 0;
                if (std::sscanf(piece.c_str(), "%d:%d", &ticksAll, &ticksWave) == 2) {
                    g_customStages.push_back({ clampCustomTicks(ticksAll), clampCustomTicks(ticksWave) });
                }
                else {
                    g_customStages.push_back({ 8, 8 });
                }
            }
            start = end + 1;
        }
    }

    void saveCustomStages() {
        std::string raw;
        for (size_t index = 0; index < g_customStages.size(); ++index) {
            if (index > 0) { raw += ';'; }
            raw += fmt::format("{}:{}", g_customStages[index].ticksAll, g_customStages[index].ticksWave);
        }
        Mod::get()->setSavedValue<std::string>("custom-stages", raw);
        (void)Mod::get()->saveData();
    }

    CustomStage* customStageFor(int stageIndex) {
        loadCustomStages();
        int custom = stageIndex - STAGE_TABLE_SIZE;
        if (custom >= 0 && custom < static_cast<int>(g_customStages.size())) {
            return &g_customStages[custom];
        }
        return nullptr;
    }

    int stageTotalCount() {
        loadCustomStages();
        return STAGE_TABLE_SIZE + static_cast<int>(g_customStages.size());
    }

    bool stageEnabledAt(int index) {
        if (index >= 0 && index < STAGE_TABLE_SIZE) {
            return STAGE_TABLE[index].isEnabled;
        }
        loadCustomStages();
        return index >= STAGE_TABLE_SIZE && index < stageTotalCount();
    }

    struct DhtStage {
        char const* name;
        int horizon;
        float ahead;
        float maxError;
        int stride;
    };

    constexpr DhtStage DHT_STAGES[] = {
        { "tight", 30, 600.f, 3.f, 2 },
        { "quick", 60, 600.f, 3.f, 2 },
        { "steady", 90, 900.f, 2.5f, 1 },
        { "flow", 120, 900.f, 3.f, 1 },
        { "deep", 180, 900.f, 3.f, 1 },
        { "wide", 240, 1200.f, 3.f, 1 },
        { "max", MAX_DELAY_TICKS, 1200.f, 3.f, 1 },
        { "ultra", MAX_DELAY_TICKS, 1200.f, 1.5f, 1 },
        { "raw", 0, 0.f, 0.f, 1 },
    };
    constexpr int DHT_STAGE_COUNT = sizeof(DHT_STAGES) / sizeof(DHT_STAGES[0]);

    struct DhtConfig {
        bool loaded = false;
        bool enabled = true;
        int stage = 6;

        DhtStage const& profile() const {
            return DHT_STAGES[stage];
        }

        bool active() const {
            return enabled && profile().horizon > 0;
        }
    };

    dvdht::Tracker g_dht(384);

    DhtConfig& dhtConfig() {
        static DhtConfig config;
        if (!config.loaded) {
            config.loaded = true;
            auto* mod = Mod::get();
            config.enabled = mod->getSavedValue<bool>("dht-enabled", true);
            int64_t const horizon = mod->getSavedValue<int64_t>("dht-horizon", MAX_DELAY_TICKS);
            int64_t const quality = mod->getSavedValue<int64_t>("dht-quality", 1);
            int const migrated = horizon <= 30 ? 0 : horizon <= 60 ? 1 : horizon <= 120 ? 3 : horizon <= 240 ? 5 : quality >= 2 ? 7 : 6;
            config.stage = static_cast<int>(std::clamp<int64_t>(mod->getSavedValue<int64_t>("dht-stage", migrated), 0, DHT_STAGE_COUNT - 1));
        }
        return config;
    }

    void setDhtEnabled(bool enabled) {
        auto& config = dhtConfig();
        if (config.enabled == enabled) {
            return;
        }
        config.enabled = enabled;
        Mod::get()->setSavedValue<bool>("dht-enabled", enabled);
        g_dht.clear();
    }

    void setDhtStage(int stage) {
        auto& config = dhtConfig();
        stage = std::clamp(stage, 0, DHT_STAGE_COUNT - 1);
        if (config.stage == stage) {
            return;
        }
        config.stage = stage;
        Mod::get()->setSavedValue<int64_t>("dht-stage", stage);
        g_dht.clear();
    }

    int g_modeTicks[MODE_TICK_COUNT] = {};
    bool g_modeTicksLoaded = false;

    int clampModeTicks(int value) {
        return std::clamp(value, 0, CUSTOM_TICKS_MAX);
    }

    void loadModeTicks() {
        if (g_modeTicksLoaded) {
            return;
        }
        g_modeTicksLoaded = true;
        for (int index = 0; index < MODE_TICK_COUNT; ++index) {
            g_modeTicks[index] = 0;
        }
        std::string raw = Mod::get()->getSavedValue<std::string>("mode-ticks", "");
        size_t start = 0;
        int slot = 0;
        while (start <= raw.size() && slot < MODE_TICK_COUNT) {
            size_t end = raw.find(',', start);
            if (end == std::string::npos) {
                end = raw.size();
            }
            if (end > start) {
                int value = 0;
                bool found = false;
                for (size_t index = start; index < end; ++index) {
                    char character = raw[index];
                    if (character >= '0' && character <= '9') {
                        value = value * 10 + (character - '0');
                        found = true;
                    }
                }
                if (found) {
                    g_modeTicks[slot] = clampModeTicks(value);
                }
                ++slot;
            }
            start = end + 1;
        }
    }

    void saveModeTicks() {
        std::string raw;
        for (int index = 0; index < MODE_TICK_COUNT; ++index) {
            if (index > 0) {
                raw += ',';
            }
            raw += std::to_string(g_modeTicks[index]);
        }
        Mod::get()->setSavedValue<std::string>("mode-ticks", raw);
        (void)Mod::get()->saveData();
    }

    int modeTicksAt(int mode) {
        loadModeTicks();
        if (mode < 0 || mode >= MODE_TICK_COUNT) {
            return 0;
        }
        return g_modeTicks[mode];
    }

    void setModeTicksAt(int mode, int value) {
        loadModeTicks();
        if (mode < 0 || mode >= MODE_TICK_COUNT) {
            return;
        }
        g_modeTicks[mode] = clampModeTicks(value);
        saveModeTicks();
        rearmAssist();
    }

    int clearModeTicks() {
        loadModeTicks();
        int cleared = 0;
        for (int index = 0; index < MODE_TICK_COUNT; ++index) {
            if (g_modeTicks[index] > 0) {
                ++cleared;
            }
            g_modeTicks[index] = 0;
        }
        saveModeTicks();
        return cleared;
    }

    struct QueuedInput {
        int ticksRemaining;
        bool isDown;
        float subTick = 0.f;
    };

    struct ObjSnapshot {
        GameObject* gameObject;
        bool isObjectActivated;
        EffectGameObject* effectObject;
        bool isActivatedByEffect;
        bool byPlayer1;
        bool byPlayer2;
        bool animationTriggered = false;
    };

    struct ProbeOrb {
        RingObject* ringObject = nullptr;
        PlayerObject* playerObject = nullptr;
        float touchDistanceSquared = 0.f;
        float closeDistanceSquared = 0.f;
        int touchSampleTick = -1;
        int closeSampleTick = -1;
    };

    struct HoldStats {
        int holdSamples[HOLD_SAMPLE_COUNT] = {};
        int sampleCount = 0;
        int nextSampleIndex = 0;

        void add(int tickCount) {
            holdSamples[nextSampleIndex] = std::clamp(tickCount, 1, CUSTOM_TICKS_MAX);
            nextSampleIndex = (nextSampleIndex + 1) % HOLD_SAMPLE_COUNT;
            sampleCount = std::min(sampleCount + 1, HOLD_SAMPLE_COUNT);
        }

        int pick(int fallbackValue, int percentile) const {
            if (sampleCount == 0) {
                return fallbackValue;
            }
            int scratchSamples[HOLD_SAMPLE_COUNT];
            std::copy(holdSamples, holdSamples + sampleCount, scratchSamples);
            int sampleIndex = std::min(sampleCount - 1, sampleCount * percentile / 100);
            std::nth_element(scratchSamples, scratchSamples + sampleIndex, scratchSamples + sampleCount);
            return scratchSamples[sampleIndex];
        }
    };

    enum class InputKind { Tap, Wave, Robot, Other };

    struct Buffer {

        PlayerObject* ghostPlayer1 = nullptr;
        PlayerObject* ghostPlayer2 = nullptr;
        CCLayer* ghostRenderLayer = nullptr;
        PlayLayer* ghostOwner = nullptr;
        unsigned ghostLayerBaseIndex = 0;
        bool performanceMode = false;
        double userBudgetMilliseconds = 6.0;
        bool automaticBudget = true;
        int keyStates[6] = { 0, 0, 0, 0, 0, 0 };
        std::unordered_set<GameObject*> simulationDisabledObjects;

        bool isSimulating = false;
        bool isInjecting = false;
        bool hasGhostDied = false;
        bool hasGhostHitPortal = false;
        bool hasRealInput = false;
        bool hasAppliedInput = false;
        bool isFirstPlayer = true;

        bool isEnabled = true;
        int stageIndex = 0;
        int ticksAllModes = 2;
        int ticksWaveMode = 2;

        std::deque<QueuedInput> queuedInputs;
        bool orbArmed = false;
        bool orbArmedInside = false;
        void* lastPressedRing = nullptr;
        int lastPressedRingTicks = 0;
        int armedOrbTicks = 0;
        int inputShiftTicks = 0;

        float tickLengthSeconds = TICK_DURATION;
        afterdav::timing::TickClock tickClock;
        float pressFraction = 0.f;
        bool cbfSeen = false;
        bool splitPending = false;
        bool splitDown = false;
        float splitSeconds = 0.f;
        int ticksSinceInput = 999;
        int rapidInputTicks = 0;

        bool smartEnabled = true;
        bool consoleEnabled = false;
        double budgetMilliseconds = 6.0;
        bool practiceModeOnly = true;
        int groundHorizonTicks = 130;
        int releaseShiftTicks = 0;
        int waveHorizonTicks = 65;
        bool assumeOrbHits = true;
        bool isHeld1 = false, isHeld2 = false;
        bool isAuto1 = false, isAuto2 = false;
        bool orbTimingEnabled = true;
        int orbClickDelayTicks = 0;
        int autoReleaseTick1 = -1, autoReleaseTick2 = -1;
        bool wasOrbTiming = false;
        bool tryBothOrbCandidates = true;
        bool orbClickEnabled = true;
        bool hasTouchedOrb = false;
        bool skipPressHandling = false;
        bool avoidMovingObjects = true;
        bool hasSeenMover = false;
        bool trackMovingObjects = false;
        bool autoReleaseEnabled = false;
        int autoReleaseWindowTicks = 6;
        bool wasAutoReleased = false;
        int spamGapTicks = 16;
        bool waveMarginEnabled = true;
        bool waveVersion46Mode = false;
        bool orbAlignEnabled = true;
        bool orbAlignToGround = false;
        bool ignoreTouchingObjects = true;
        bool hasRealRectangle = false;
        CCRect realRectanglePlayer1, realRectanglePlayer2;
        std::unordered_set<uintptr_t> harmlessObjects;
        std::unordered_set<uintptr_t> speedPortalsDone;
        bool pathPlanning = false;
        bool pathPortals = false;
        bool ghostSwitched = false;
        float startOffset = 0.f;
        float lastRealSpeed = 0.f;
        int speedChangeTick = -100000;
        int baseEscapeTicks = -1;
        int baseCrashTicks = -1;

        bool lowLatencyMode = false;
        bool explainEnabled = false;
        bool deathLogEnabled = false;
        bool captureKillerObject = false;
        bool hasBaseTouchedDown = false;
        bool hasSeenKiller = false;
        int killerCollisionTick = -1;
        int killerObjectId = 0, killerObjectType = -1;
        bool killerWithoutTouch = false, isKillerDisabled = false;
        CCRect killerRectangle, ghostDeathRectangle;
        bool robustSaveMode = true;
        float ghostHorizontalShift = 0.f;
        int lateCrashTicks = 90;
        bool predictMovingObjects = false;
        bool shipBufferEnabled = false;
        int shipSpamGapTicks = 6;
        int shipMaxDelayTicks = 2;

        bool performanceLogEnabled = false;
        int simulationRunCount = 0;
        long simulatedTickCount = 0;
        bool clickBetweenFramesSync = true;
        float firstStepScale = 1.f;
        bool isInRealUpdate = false;
        float tickStartPositionX = 0.f;
        float tickStartPositionY = 0.f;
        float tickDeltaX = 0.f;
        float tickDeltaDt = 0.f;
        float tickDeltaSpeed = 0.f;
        float tickStartSpeed = 0.f;
        bool sawSpeedChange = false;
        std::vector<std::pair<int, bool>> simReplay;
        bool dashAutoReleaseEnabled = false;
        bool autoDashEnabled = false;
        std::unordered_set<uintptr_t> usedOrbs;
        std::unordered_set<uintptr_t> simulationPlayerUsed;
        bool moreTimeEnabled = true;
        bool ballSmartEnabled = true;
        bool swingSmartEnabled = true;
        bool trainingMode = false;
        bool perLevelStats = true;
        bool heatmapEnabled = true;

        CCLabelBMFont* hintTextLabel = nullptr;
        CCDrawNode* heatmapNode = nullptr;
        bool ufoSmartEnabled = true;
        bool spiderSmartEnabled = true;
        int retapTick = -1;
        bool robotSmartEnabled = true;
        bool robotAutoReleaseEnabled = false;
        bool autoNormalRunsEnabled = false;
        CCLabelBMFont* autoTagLabel = nullptr;
        CCLabelBMFont* watermarkLabel = nullptr;
        bool wasUsedThisAttempt = false;
        bool learningEnabled = true;
        bool fullSimulationState = true;

        int orbWindowTicks = 6;
        bool orbBufferEnabled = false;
        int orbBufferTicks = 16;
        bool probeFull = false;
        int simulationTick = 0;
        int firstOrbTouchTick = -1;
        int orbUseTick = -1;
        RingObject* firstOrbRingObject = nullptr;
        PlayerObject* firstOrbPlayerObject = nullptr;
        int orbCloseSampleTick = -1;
        float orbTouchDistanceSquared = 0.f;
        float orbCloseDistanceSquared = 0.f;
        RingObject* intendedOrbObject = nullptr;
        RingObject* pressOrbRingObject = nullptr;
        int inputTickIndex = 0;
        std::vector<ProbeOrb> probeOrbCandidates;
        bool isProbing = false;
        bool driftCheckEnabled = false;
        std::vector<CCPoint>* recordedPath = nullptr;
        bool showPathEnabled = false;
        CCDrawNode* pathDrawNode = nullptr;
        int pathHoldUntilTick = 0;

        std::unordered_set<GameObject*> simulationUsedObjects;
        std::vector<ObjSnapshot> objectSnapshots;
        std::unordered_set<GameObject*> boostedOrbs;
        bool inOrbBoost = false;
        bool orbBoostAllowed = false;
    } state;

    uintptr_t playerKey(void const* object, PlayerObject const* player) {
        return reinterpret_cast<uintptr_t>(object) + (player != nullptr && player == state.ghostPlayer2 ? 1u : 0u);
    }

    HoldStats tapHoldHistory, robotHoldHistory;
    int currentTick = 0;
    int lastPressTick = -1;
    InputKind lastPressKind = InputKind::Other;
    std::chrono::steady_clock::time_point clickStartTime;
    std::chrono::steady_clock::time_point searchStartTime;
    int debugBestDelay = 0;
    int debugBestResult = -1;
    int robotUsedHoldTicks = -1;
    bool isQuickScore = false;
    bool isMarginUsed = false;
    bool g_inEditor = false;
    bool g_stageKeyCapture = false;
    CCScene* g_currentScene = nullptr;
    bool g_currentSceneIsEditor = false;

    void cycleStage(int direction);
    void setStageIndex(int stageIndex);
    void toggleTerminal();
    void toggleAfterdavPanel();
    std::string stageText();

    float stepScale() {
        float deltaTime = state.tickLengthSeconds;
        if (!(deltaTime > 0.001f && deltaTime < 2.f)) {
            return 1.f;
        }
        return std::clamp(TICK_DURATION / deltaTime, 0.25f, 10.f);
    }

    int st(int ticksAt240Hz) {
        if (ticksAt240Hz <= 0) {
            return ticksAt240Hz;
        }
        return std::max(1, static_cast<int>(std::lround(ticksAt240Hz * stepScale())));
    }

    bool cbfLoaded() {
        static int cached = -1;
        if (cached < 0) {
            auto* loader = Loader::get();
            cached = loader && (loader->isModLoaded("syzzi.click_between_frames")) ? 1 : 0;
        }
        return cached == 1;
    }

    bool subTickReady() {
        return (cbfLoaded() || state.cbfSeen) && state.tickLengthSeconds > 0.0001f;
    }

    int activeModeIndex() {
        auto* manager = GameManager::get();
        if (!manager || !manager->m_playLayer) {
            return -1;
        }
        auto* player = manager->m_playLayer->m_player1;
        if (!player) {
            return -1;
        }
        if (player->m_isShip) { return 1; }
        if (player->m_isBall) { return 2; }
        if (player->m_isBird) { return 3; }
        if (player->m_isDart) { return 4; }
        if (player->m_isRobot) { return 5; }
        if (player->m_isSpider) { return 6; }
        if (player->m_isSwing) { return 7; }
        return 0;
    }

    int stageTicksForMode(int mode) {
        if (mode == 4) {
            return state.ticksWaveMode;
        }
        if (mode == 1) {
            return std::clamp(state.shipMaxDelayTicks, 0, 16);
        }
        return state.ticksAllModes;
    }
    std::string wineUser() {
        if (auto* userName = std::getenv("USER"); userName && *userName) {
            return userName;
        }
        if (auto* logName = std::getenv("LOGNAME"); logName && *logName) {
            return logName;
        }
        return "unknown";
    }

    std::filesystem::path wineRuntimeDir() {
        static std::filesystem::path const runtimeDirectory = [] {
            std::string user = wineUser();
            std::error_code errorCode;
            auto sharedMemoryRoot = std::filesystem::path("Z:\\dev\\shm");
            auto sharedMemoryDirectory = sharedMemoryRoot / ("afterdav-" + user);
            if (std::filesystem::is_directory(sharedMemoryRoot, errorCode)) {
                std::filesystem::create_directories(sharedMemoryDirectory, errorCode);
                if (!errorCode) {
                    return sharedMemoryDirectory;
                }
            }
            auto fallbackDirectory = std::filesystem::path("Z:\\tmp") / ("afterdav-" + user);
            std::filesystem::create_directories(fallbackDirectory, errorCode);
            return fallbackDirectory;
        }();
        return runtimeDirectory;
    }

    enum class HostOS {
        Windows,
        Linux,
        Mac,
        Android,
        IOS,
    };

    bool isMobileHost() {
#ifdef GEODE_IS_MOBILE
        return true;
#else
        return false;
#endif
    }

    bool potatoMode() {
        return Mod::get()->getSettingValue<bool>("potato-mode");
    }

    float animTime(float seconds) {
        return potatoMode() ? 0.f : seconds;
    }

    bool getLauncherGlass() {
        if (!isMobileHost() || potatoMode()) {
            return false;
        }
        return Mod::get()->getSettingValue<bool>("mobile-launcher-glass");
    }

    bool longPhoneMode() {
        if (!isMobileHost()) {
            return false;
        }
        return Mod::get()->getSettingValue<bool>("mobile-long-phone-mode");
    }

    CCRect buttonArea(CCRect const& safeArea) {
        if (!longPhoneMode()) {
            return safeArea;
        }
        auto winSize = CCDirector::get()->getWinSize();
        return CCRect(0.f, 0.f, winSize.width, winSize.height);
    }

    bool showFloatingLauncher() {
        if (!isMobileHost()) {
            return false;
        }
        return Mod::get()->getSettingValue<bool>("mobile-floating-button");
    }

    HostOS hostOS() {
#if defined(GEODE_IS_ANDROID)
        return HostOS::Android;
#elif defined(GEODE_IS_IOS)
        return HostOS::IOS;
#elif defined(GEODE_IS_MACOS)
        return HostOS::Mac;
#else
        static HostOS const hostOperatingSystem = geode::utils::platform::isWine() ? HostOS::Linux : HostOS::Windows;
        return hostOperatingSystem;
#endif
    }

    char const* hostOSName() {
        switch (hostOS()) {
            case HostOS::Linux: return "linux";
            case HostOS::Mac: return "macos";
            case HostOS::Android: return "android";
            case HostOS::IOS: return "ios";
            default: return "windows";
        }
    }

    char const* hostOSDescription() {
        switch (hostOS()) {
            case HostOS::Linux: return "proton/wine";
            case HostOS::Mac: return "native";
            case HostOS::Android: return "mobile";
            case HostOS::IOS: return "mobile";
            default: return "native";
        }
    }

    void ensureWineRuntimeDir() {
        if (hostOS() != HostOS::Linux) {
            return;
        }
        auto runtimeDirectory = wineRuntimeDir();
        std::error_code errorCode;
        std::filesystem::create_directories(runtimeDirectory, errorCode);
        std::filesystem::permissions(
            runtimeDirectory,
            std::filesystem::perms::owner_all,
            std::filesystem::perm_options::replace,
            errorCode
        );
    }

    std::filesystem::path tempDirectory() {
        std::error_code errorCode;
        auto directory = std::filesystem::temp_directory_path(errorCode);
        if (errorCode || directory.empty()) {
            return {};
        }
        return directory;
    }

    std::filesystem::path macRuntimeDir() {
        static std::filesystem::path const runtimeDirectory = [] {
            auto directory = tempDirectory();
            auto name = "afterdav-" + wineUser();
            return directory.empty() ? std::filesystem::path(name) : directory / name;
        }();
        return runtimeDirectory;
    }

    void ensureMacRuntimeDir() {
        if (hostOS() != HostOS::Mac) {
            return;
        }
        auto runtimeDirectory = macRuntimeDir();
        std::error_code errorCode;
        std::filesystem::create_directories(runtimeDirectory, errorCode);
        std::filesystem::permissions(
            runtimeDirectory,
            std::filesystem::perms::owner_all,
            std::filesystem::perm_options::replace,
            errorCode
        );
    }

    std::string shellQuote(std::string const& value) {
        std::string result = "'";
        for (char character : value) {
            if (character == '\'') {
                result += "'\\''";
            }
            else {
                result += character;
            }
        }
        result += '\'';
        return result;
    }

    bool isTerminalEnabled() {
        if (isMobileHost()) {
            return false;
        }
        if (Mod::get()->getSettingValue<bool>("terminal-disable")) {
            return false;
        }
        return Mod::get()->getSettingValue<bool>("terminal-enabled");
    }

    bool logsDisabled() {
        auto* mod = Mod::get();
        return mod && mod->hasSetting("terminal-disable") && mod->getSettingValue<bool>("terminal-disable");
    }

    ccColor3B getUIPrimaryColor() {
        return Mod::get()->getSettingValue<ccColor3B>("ui-primary-color");
    }

    ccColor3B getUISecondaryColor() {
        return Mod::get()->getSettingValue<ccColor3B>("ui-secondary-color");
    }

    ccColor3B getUISurfaceColor() {
        return Mod::get()->getSettingValue<ccColor3B>("ui-surface-color");
    }

    ccColor3B getUITextColor() {
        return Mod::get()->getSettingValue<ccColor3B>("ui-text-color");
    }

    bool getUIGlow() {
        return !potatoMode() && Mod::get()->getSettingValue<bool>("ui-glow");
    }

    bool getUIGlass() {
        return !potatoMode() && Mod::get()->getSettingValue<bool>("ui-glass");
    }

    bool pcLayoutOn() {
        return Mod::get()->getSettingValue<bool>("ui-pc-layout");
    }

    bool bgBlurOn() {
        return !potatoMode() && Mod::get()->getSettingValue<bool>("ui-bg-blur");
    }

    std::string panelPosition() {
        if (pcLayoutOn()) {
            return "left";
        }
        return Mod::get()->getSettingValue<std::string>("ui-panel-position");
    }

    constexpr float PANEL_SCALE_MIN = 0.4f;
    constexpr float PANEL_SCALE_MAX = 1.2f;
    constexpr float FONT_SCALE_MIN = 0.8f;
    constexpr float FONT_SCALE_MAX = 2.0f;

    float getUIPanelScale() {
        float const value = static_cast<float>(Mod::get()->getSettingValue<double>("ui-panel-scale"));
        return std::clamp(value, PANEL_SCALE_MIN, PANEL_SCALE_MAX);
    }

    constexpr float FONT_SCALE_BOOST = 1.0f;
    constexpr float MOBILE_FONT_BOOST = 0.93f;

    float getUIFontScale() {
        float boost = FONT_SCALE_BOOST * (isMobileHost() ? MOBILE_FONT_BOOST : 1.f);
        float const value = static_cast<float>(Mod::get()->getSettingValue<double>("ui-font-scale"));
        return std::clamp(value, FONT_SCALE_MIN, FONT_SCALE_MAX) * boost;
    }

    std::filesystem::path macTerminalCommandPath() {
        return macRuntimeDir() / "afterdav-terminal.command";
    }

    std::filesystem::path macTerminalPidPath() {
        return macRuntimeDir() / "terminal.pid";
    }

    std::filesystem::path macTerminalClosePath() {
        return macRuntimeDir() / "close";
    }

    std::filesystem::path terminalEnabledFlagPath() {
        return wineRuntimeDir() / "terminal-enabled";
    }

    void writeTerminalFlags() {
        if (hostOS() != HostOS::Linux) {
            return;
        }
        ensureWineRuntimeDir();
        std::ofstream terminalEnabledFile(terminalEnabledFlagPath(), std::ios::trunc);
        if (terminalEnabledFile) {
            terminalEnabledFile << (isTerminalEnabled() ? "1\n" : "0\n");
        }
    }

    std::filesystem::path terminalLogPath() {
        if (hostOS() == HostOS::Linux) {
            return wineRuntimeDir() / "terminal.log";
        }
        if (hostOS() == HostOS::Mac) {
            return macRuntimeDir() / "terminal.log";
        }
        auto directory = tempDirectory();
#ifdef _WIN32
        auto fileName = g_windowsTerminalLogFileName;
#else
        std::string fileName = "afterdav-terminal.log";
#endif
        return directory.empty() ? std::filesystem::path(fileName) : directory / fileName;
    }

    std::filesystem::path windowsTerminalScriptPath() {
        auto directory = tempDirectory();
        return directory.empty() ? std::filesystem::path("afterdav-terminal.vbs") : directory / "afterdav-terminal.vbs";
    }

    std::filesystem::path windowsTerminalLegacyBatchPath() {
        auto directory = tempDirectory();
        return directory.empty() ? std::filesystem::path("afterdav-terminal.bat") : directory / "afterdav-terminal.bat";
    }

    std::filesystem::path windowsTerminalPowerShellPath() {
        auto directory = tempDirectory();
        return directory.empty() ? std::filesystem::path("afterdav-terminal.ps1") : directory / "afterdav-terminal.ps1";
    }

    std::filesystem::path windowsTerminalPidPath() {
        auto directory = tempDirectory();
        return directory.empty() ? std::filesystem::path("afterdav-terminal.pid") : directory / "afterdav-terminal.pid";
    }

    std::filesystem::path windowsTerminalClosePath() {
        auto directory = tempDirectory();
        return directory.empty() ? std::filesystem::path("afterdav-terminal.close") : directory / "afterdav-terminal.close";
    }

#ifdef _WIN32
    std::filesystem::path windowsTerminalErrorPath() {
        auto directory = tempDirectory();
        return directory.empty() ? std::filesystem::path("afterdav-terminal.error") : directory / "afterdav-terminal.error";
    }
#endif

    std::filesystem::path terminalScriptPath() {
        if (hostOS() == HostOS::Linux) {
            return wineRuntimeDir() / "terminal.sh";
        }
        if (hostOS() == HostOS::Mac) {
            return macTerminalCommandPath();
        }
        return windowsTerminalScriptPath();
    }

    std::filesystem::path cycleTriggerPath() {
        if (hostOS() == HostOS::Linux) {
            return wineRuntimeDir() / "cycle-stage";
        }
        if (hostOS() == HostOS::Mac) {
            return macRuntimeDir() / "cycle-stage";
        }
        auto directory = tempDirectory();
        return directory.empty() ? std::filesystem::path("afterdav-cycle-stage") : directory / "afterdav-cycle-stage";
    }

    void writeWineTerminalScript() {
        ensureWineRuntimeDir();
        std::ofstream outputFile(terminalScriptPath(), std::ios::trunc | std::ios::binary);
        if (!outputFile) {
            return;
        }
        outputFile << R"SH(#!/usr/bin/env bash
set -u
export PATH="/usr/local/bin:/usr/bin:/bin:${PATH:-}"
RUNDIR="/dev/shm/afterdav-$(id -un)"
if [ ! -d /dev/shm ] || [ ! -w /dev/shm ]; then
    RUNDIR="/tmp/afterdav-$(id -un)"
fi
mkdir -p "$RUNDIR" 2>/dev/null || true
chmod 700 "$RUNDIR" 2>/dev/null || true
LOG="$RUNDIR/terminal.log"
CLOSE="$RUNDIR/close"
PIDFILE="$RUNDIR/kitty.pid"
CYCLE="$RUNDIR/cycle-stage"
CYCLE_HELPER="$RUNDIR/cycle-helper.sh"
KITTY_CONF="$RUNDIR/kitty.conf"
CLASS="afterdav"

if [ "${1:-}" = "--inside" ]; then
    clear
    rm -f "$CLOSE"
    printf '\n\033[1;38;5;141mAfter Dav\033[0m  predictive input buffer\n\n'
    stty -echo -icanon min 1 time 0 2>/dev/null || true
    tail -n 12 -F "$LOG" &
    TAIL_PID=$!
    cleanup() {
        kill "$TAIL_PID" 2>/dev/null || true
        wait "$TAIL_PID" 2>/dev/null || true
        rm -f "$CLOSE"
        stty echo icanon 2>/dev/null || true
    }
    trap 'exit 0' INT TERM HUP
    trap cleanup EXIT
    while true; do
        if [ -e "$CLOSE" ]; then
            rm -f "$CLOSE"
            exit 0
        fi
        if ! IFS= read -rsn1 -t 0.25 ch; then
            continue
        fi
        if [ "$ch" = $'\e' ]; then
            seq="$ch"
            while IFS= read -rsn1 -t 0.15 c; do
                seq+="$c"
                case "$seq" in
                    $'\e[17~'|$'\e[17u'|$'\e[17;'*'~'|$'\e[17;'*'u')
                        printf 'cycle\n' > "$CYCLE"
                        break
                        ;;
                    $'\e[20~'|$'\e[20;'*'~'|$'\e[20u'|$'\e[20;'*'u')
                        exit 0
                        ;;
                esac
                [ "${#seq}" -ge 16 ] && break
            done
        fi
    done
fi

cd "$HOME" 2>/dev/null || cd /tmp

printf '#!/bin/sh\nprintf "cycle\\n" > "%s"\n' "$CYCLE" > "$CYCLE_HELPER" 2>/dev/null || true
chmod 700 "$CYCLE_HELPER" 2>/dev/null || true
: > "$KITTY_CONF" 2>/dev/null || true
KITTY_USER_CONF="${KITTY_CONFIG_DIRECTORY:-$HOME/.config/kitty}/kitty.conf"
if [ -f "$KITTY_USER_CONF" ]; then
    printf 'include %s\n' "$KITTY_USER_CONF" >> "$KITTY_CONF" 2>/dev/null || true
fi
printf 'map f6 launch --type=background /bin/sh %s\n' "$CYCLE_HELPER" >> "$KITTY_CONF" 2>/dev/null || true

raise_window() {
    command -v hyprctl >/dev/null 2>&1 || return 0
    local ws
    if command -v jq >/dev/null 2>&1; then
        ws="$(hyprctl activeworkspace -j 2>/dev/null | jq -r '.id // empty' | head -n 1)"
    fi
    if [ -z "${ws:-}" ]; then
        ws="$(hyprctl activeworkspace -j 2>/dev/null | sed -n 's/.*"id": *\([0-9][0-9]*\).*/\1/p' | head -n 1)"
    fi
    [ -n "${ws:-}" ] || ws=1
    local cls
    for cls in afterdav afterdav-nocapture; do
        hyprctl dispatch "hl.dsp.window.move({ workspace = $ws, window = \"class:$cls\" })" >/dev/null 2>&1 || true
        hyprctl dispatch "hl.dsp.window.center({ window = \"class:$cls\" })" >/dev/null 2>&1 || true
        hyprctl dispatch "hl.dsp.window.bring_to_top({ window = \"class:$cls\" })" >/dev/null 2>&1 || true
        hyprctl dispatch "hl.dsp.window.alter_zorder({ mode = \"top\", window = \"class:$cls\" })" >/dev/null 2>&1 || true
        hyprctl dispatch "hl.dsp.focus({ window = \"class:$cls\" })" >/dev/null 2>&1 || true
    done
}

terminal_running() {
    if command -v hyprctl >/dev/null 2>&1; then
        if hyprctl clients -j 2>/dev/null | grep -q '"class": "afterdav'; then
            return 0
        fi
    fi
    if [ -r "$PIDFILE" ]; then
        local pid
        pid="$(cat "$PIDFILE" 2>/dev/null || true)"
        if [ -n "${pid:-}" ] && kill -0 "$pid" 2>/dev/null; then
            local args
            args="$(ps -p "$pid" -o args= 2>/dev/null || true)"
            case "$args" in
                *--class*afterdav*|*afterdav-terminal.sh*) return 0 ;;
            esac
        fi
        rm -f "$PIDFILE"
    fi
    return 1
}

if terminal_running; then
    if command -v jq >/dev/null 2>&1; then
        active_ws="$(hyprctl activeworkspace -j 2>/dev/null | jq -r '.id // empty' | head -n 1)"
        active_addr="$(hyprctl activewindow -j 2>/dev/null | jq -r '.address // empty' | head -n 1)"
        terminal_info="$(hyprctl clients -j 2>/dev/null | jq -r '.[] | select(.class == "afterdav" or .class == "afterdav-nocapture") | "\(.address) \(.workspace.id)"' | head -n 1)"
        terminal_addr="${terminal_info%% *}"
        terminal_ws="${terminal_info##* }"
        if [ -n "${terminal_addr:-}" ] && { [ "$terminal_addr" != "${active_addr:-}" ] || [ "$terminal_ws" != "${active_ws:-}" ]; }; then
            raise_window
            exit 0
        fi
    fi
    : > "$CLOSE"
    exit 0
fi

KITTY="$(command -v kitty || true)"
if [ -z "$KITTY" ]; then
    echo "kitty not found on path" >"$RUNDIR/kitty.log"
    exit 1
fi
nohup "$KITTY" --config "$KITTY_CONF" --title "After Dav" --class "$CLASS" --instance-group afterdav \
    -o confirm_os_window_close=0 -o close_on_child_death=yes \
    -o initial_window_width=100c -o initial_window_height=30c -o remember_window_size=no \
    /bin/bash "$0" --inside >"$RUNDIR/kitty.log" 2>&1 &
KITTY_PID=$!
printf '%s\n' "$KITTY_PID" > "$PIDFILE"
sleep 0.4

if command -v hyprctl >/dev/null 2>&1; then
    ( sleep 0.4; raise_window; sleep 0.7; raise_window ) &
fi
)SH";
    }

    void writeMacTerminalScript() {
        ensureMacRuntimeDir();
        std::ofstream outputFile(macTerminalCommandPath(), std::ios::trunc | std::ios::binary);
        if (!outputFile) {
            return;
        }

        std::string script = R"SH(#!/usr/bin/env bash
set -u

export PATH="/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin:${PATH:-}"

RUNDIR="__AFTERDAV_RUNDIR__"
LOG="$RUNDIR/terminal.log"
CLOSE="$RUNDIR/close"
PIDFILE="$RUNDIR/terminal.pid"
CYCLE="$RUNDIR/cycle-stage"

mkdir -p "$RUNDIR" 2>/dev/null || true
chmod 700 "$RUNDIR" 2>/dev/null || true
printf '%s\n' "$$" > "$PIDFILE"

clear
rm -f "$CLOSE"
printf '\033]0;After Dav\007'
printf '\n\033[1;38;5;141mAfter Dav\033[0m  predictive input buffer\n\n'

stty -echo -icanon min 1 time 0 2>/dev/null || true
tail -n 12 -F "$LOG" &
TAIL_PID=$!

cleanup() {
    kill "$TAIL_PID" 2>/dev/null || true
    wait "$TAIL_PID" 2>/dev/null || true
    rm -f "$CLOSE" "$PIDFILE"
    stty echo icanon 2>/dev/null || true
    osascript -e 'tell application "Terminal" to close (every window whose name contains "After Dav")' >/dev/null 2>&1 || true
}
trap 'exit 0' INT TERM HUP
trap cleanup EXIT

while true; do
    if [ -e "$CLOSE" ]; then
        rm -f "$CLOSE"
        exit 0
    fi
    if ! IFS= read -rsn1 -t 1 ch; then
        continue
    fi
    if [ "$ch" = $'\e' ]; then
        seq="$ch"
        while IFS= read -rsn1 -t 1 c; do
            seq+="$c"
            case "$seq" in
                $'\e[17~'|$'\e[17u'|$'\e[17;'*'~'|$'\e[17;'*'u')
                    printf 'cycle\n' > "$CYCLE"
                    break
                    ;;
                $'\e[20~'|$'\e[20;'*'~'|$'\e[20u'|$'\e[20;'*'u')
                    exit 0
                    ;;
            esac
            [ "${#seq}" -ge 16 ] && break
        done
    fi
done
)SH";

        std::string marker = "RUNDIR=\"__AFTERDAV_RUNDIR__\"";
        auto replacement = "RUNDIR=" + shellQuote(macRuntimeDir().string());
        auto markerPosition = script.find(marker);
        if (markerPosition != std::string::npos) {
            script.replace(markerPosition, marker.size(), replacement);
        }
        outputFile << script;
        outputFile.close();

        std::error_code errorCode;
        std::filesystem::permissions(
            macTerminalCommandPath(),
            std::filesystem::perms::owner_all,
            std::filesystem::perm_options::replace,
            errorCode
        );
    }

    void writeWindowsTerminalPowerShell() {
        std::ofstream outputFile(windowsTerminalPowerShellPath(), std::ios::trunc | std::ios::binary);
        if (!outputFile) {
            return;
        }
        std::string script = R"PS($ErrorActionPreference = 'Stop'

$log = Join-Path $PSScriptRoot 'afterdav-terminal.log'
$trigger = Join-Path $PSScriptRoot 'afterdav-cycle-stage'
$pidFile = Join-Path $PSScriptRoot 'afterdav-terminal.pid'
$closeFile = Join-Path $PSScriptRoot 'afterdav-terminal.close'
$errorFile = Join-Path $PSScriptRoot 'afterdav-terminal.error'
$script:lastCycleAt = [DateTime]::MinValue
$script:closing = $false
$script:triggerPaths = @($trigger)
if ($env:TEMP) {
    $script:triggerPaths += (Join-Path $env:TEMP 'afterdav-cycle-stage')
}
$script:triggerPaths = @($script:triggerPaths | Select-Object -Unique)

Remove-Item -LiteralPath $closeFile -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $errorFile -Force -ErrorAction SilentlyContinue
Set-Content -LiteralPath $pidFile -Value $PID -Encoding ASCII -NoNewline

$timer = $null
$form = $null
try {
    Add-Type -AssemblyName System.Windows.Forms
    Add-Type -AssemblyName System.Drawing

    [System.Windows.Forms.Application]::EnableVisualStyles()

    $form = New-Object System.Windows.Forms.Form
    $form.Text = 'After Dav'
    $form.StartPosition = [System.Windows.Forms.FormStartPosition]::CenterScreen
    $form.Size = New-Object System.Drawing.Size(1000, 700)
    $form.MinimumSize = New-Object System.Drawing.Size(480, 280)
    $form.BackColor = [System.Drawing.Color]::FromArgb(16, 17, 22)
    $form.ForeColor = [System.Drawing.Color]::FromArgb(230, 230, 235)
    $form.Font = New-Object System.Drawing.Font('Consolas', 11)
    $form.KeyPreview = $true
    $form.TopMost = $true
    $form.ShowInTaskbar = $true
    $form.WindowState = [System.Windows.Forms.FormWindowState]::Normal

    $text = New-Object System.Windows.Forms.RichTextBox
    $text.Dock = [System.Windows.Forms.DockStyle]::Fill
    $text.ReadOnly = $true
    $text.BorderStyle = [System.Windows.Forms.BorderStyle]::None
    $text.BackColor = [System.Drawing.Color]::FromArgb(16, 17, 22)
    $text.ForeColor = [System.Drawing.Color]::FromArgb(210, 235, 215)
    $text.Font = New-Object System.Drawing.Font('Consolas', 11)
    $text.WordWrap = $false
    $text.DetectUrls = $false
    $text.ScrollBars = [System.Windows.Forms.RichTextBoxScrollBars]::Vertical
    $text.TabStop = $true
    $form.Controls.Add($text)

    $text.Text = "After Dav  predictive input buffer`r`n`r`n"

    $script:lastLength = 0
    $script:share = [System.IO.FileShare]::ReadWrite -bor [System.IO.FileShare]::Delete

    $keyHandler = {
        param($sender, $eventArgs)
        if ($eventArgs.KeyCode -eq [System.Windows.Forms.Keys]::F6) {
            $eventArgs.SuppressKeyPress = $true
            $eventArgs.Handled = $true
            $now = [DateTime]::UtcNow
            if (($now - $script:lastCycleAt).TotalMilliseconds -ge 120) {
                $script:lastCycleAt = $now
                foreach ($path in $script:triggerPaths) {
                    try {
                        [System.IO.File]::WriteAllText($path, 'cycle', [System.Text.Encoding]::ASCII)
                    }
                    catch {
                    }
                }
            }
        }
        elseif ($eventArgs.KeyCode -eq [System.Windows.Forms.Keys]::F9) {
            $eventArgs.SuppressKeyPress = $true
            $eventArgs.Handled = $true
            if (-not $script:closing) {
                $script:closing = $true
                $form.Close()
            }
        }
    }

    $previewKeyHandler = {
        param($sender, $eventArgs)
        if ($eventArgs.KeyCode -eq [System.Windows.Forms.Keys]::F6 -or $eventArgs.KeyCode -eq [System.Windows.Forms.Keys]::F9) {
            $eventArgs.IsInputKey = $true
        }
    }

    $form.Add_KeyDown($keyHandler)
    $form.Add_PreviewKeyDown($previewKeyHandler)
    $text.Add_KeyDown($keyHandler)
    $text.Add_PreviewKeyDown($previewKeyHandler)

    $timer = New-Object System.Windows.Forms.Timer
    $timer.Interval = 100
    $timer.Add_Tick({
        if (Test-Path -LiteralPath $closeFile) {
            Remove-Item -LiteralPath $closeFile -Force -ErrorAction SilentlyContinue
            $form.Close()
            return
        }

        if (-not (Test-Path -LiteralPath $log)) {
            return
        }

        $item = Get-Item -LiteralPath $log -ErrorAction SilentlyContinue
        if (-not $item) {
            return
        }
        if ($item.Length -lt $script:lastLength) {
            $script:lastLength = 0
        }
        if ($item.Length -eq $script:lastLength) {
            return
        }

        try {
            $stream = [System.IO.File]::Open($log, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, $script:share)
        }
        catch {
            return
        }
        try {
            [void]$stream.Seek($script:lastLength, [System.IO.SeekOrigin]::Begin)
            $count = [int][Math]::Min([int64]($item.Length - $script:lastLength), [int64]65536)
            if ($count -le 0) {
                return
            }
            $buffer = New-Object byte[] $count
            $read = $stream.Read($buffer, 0, $count)
            if ($read -le 0) {
                return
            }
            $script:lastLength += $read
            $chunk = [System.Text.Encoding]::UTF8.GetString($buffer, 0, $read)
            if ($chunk.Length -gt 0) {
                $text.AppendText($chunk)
                $text.SelectionStart = $text.TextLength
                $text.ScrollToCaret()
            }
        }
        catch {
            return
        }
        finally {
            $stream.Dispose()
        }
    })
    $timer.Start()

    $form.Add_Shown({
        [void]$form.Activate()
        $form.BringToFront()
        [void]$text.Focus()
    })

    [System.Windows.Forms.Application]::Run($form)
}
catch {
    $_ | Out-String | Set-Content -LiteralPath $errorFile -Encoding UTF8 -ErrorAction SilentlyContinue
}
finally {
    if ($timer) {
        $timer.Stop()
    }
    Remove-Item -LiteralPath $pidFile -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $closeFile -Force -ErrorAction SilentlyContinue
}
)PS";

#ifdef _WIN32
        auto logName = "'" + g_windowsTerminalLogFileName + "'";
        auto logPosition = script.find("'afterdav-terminal.log'");
        if (logPosition != std::string::npos) {
            script.replace(logPosition, std::string("'afterdav-terminal.log'").size(), logName);
        }
#endif
        outputFile << script;
    }

    void writeWindowsTerminalScript() {
        writeWindowsTerminalPowerShell();

        std::error_code legacyErrorCode;
        std::filesystem::remove(windowsTerminalLegacyBatchPath(), legacyErrorCode);

        std::ofstream outputFile(windowsTerminalScriptPath(), std::ios::trunc | std::ios::binary);
        if (!outputFile) {
            return;
        }

        outputFile << "Set fso = CreateObject(\"Scripting.FileSystemObject\")\r\n"
                      "scriptDir = fso.GetParentFolderName(WScript.ScriptFullName)\r\n"
                      "ps = fso.BuildPath(fso.GetSpecialFolder(1).Path, \"WindowsPowerShell\\v1.0\\powershell.exe\")\r\n"
                      "q = Chr(34)\r\n"
                      "command = q & ps & q & \" -NoLogo -NoProfile -STA -ExecutionPolicy Bypass -File \" & q & scriptDir & \"\\afterdav-terminal.ps1\" & q\r\n"
                      "CreateObject(\"WScript.Shell\").Run command, 0, False\r\n";
    }

    void writeTerminalScript() {
        if (hostOS() == HostOS::Linux) {
            writeWineTerminalScript();
        }
        else if (hostOS() == HostOS::Mac) {
            writeMacTerminalScript();
        }
        else {
            writeWindowsTerminalScript();
        }
    }

#ifdef _WIN32
    void closeTerminalLog() {
        std::lock_guard<std::mutex> ioLock(g_terminalLogIoMutex);
        if (g_terminalLogHandle != INVALID_HANDLE_VALUE) {
            CloseHandle(g_terminalLogHandle);
            g_terminalLogHandle = INVALID_HANDLE_VALUE;
        }
    }
#endif

    void removeLegacyTerminalLogs() {
        if (isMobileHost()) {
            return;
        }
        if (hostOS() == HostOS::Mac) {
            return;
        }
        if (hostOS() == HostOS::Windows) {
            auto directory = tempDirectory();
            if (!directory.empty()) {
                std::error_code errorCode;
                std::filesystem::remove(directory / "afterdav-terminal.log", errorCode);
            }
            return;
        }
        auto legacyRuntimeDirectory = std::filesystem::path("Z:\\tmp") / ("afterdav-" + wineUser());
        if (wineRuntimeDir() == legacyRuntimeDirectory) {
            return;
        }
        for (auto const* fileName : { "terminal.log", "watch.log", "kitty.log" }) {
            std::error_code errorCode;
            std::filesystem::remove(legacyRuntimeDirectory / fileName, errorCode);
        }
    }

#ifdef _WIN32
    void resetWindowsTerminalState() {
        std::error_code errorCode;
        std::filesystem::remove(windowsTerminalPidPath(), errorCode);
        std::filesystem::remove(windowsTerminalClosePath(), errorCode);
        std::filesystem::remove(windowsTerminalErrorPath(), errorCode);
    }
#endif

    void resetTerminalLog() {
        if (isMobileHost()) {
            return;
        }
        {
            auto& worker = logWorker();
            std::lock_guard<std::mutex> lock(worker.mutex);
            worker.path.clear();
            if (logsDisabled()) {
                worker.pending.clear();
            }
        }
        writeTerminalFlags();
        if (logsDisabled()) {
#ifdef _WIN32
            closeTerminalLog();
#endif
            return;
        }
        if (hostOS() == HostOS::Linux) {
            ensureWineRuntimeDir();
            auto logPath = terminalLogPath();
            std::ofstream outputFile(logPath, std::ios::trunc);
            outputFile.close();
            std::error_code errorCode;
            std::filesystem::permissions(
                logPath,
                std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                std::filesystem::perm_options::replace,
                errorCode
            );
        }
        else if (hostOS() == HostOS::Mac) {
            ensureMacRuntimeDir();
            auto logPath = terminalLogPath();
            std::ofstream outputFile(logPath, std::ios::trunc);
            outputFile.close();
            std::error_code errorCode;
            std::filesystem::permissions(
                logPath,
                std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                std::filesystem::perm_options::replace,
                errorCode
            );
        }
        else {
#ifdef _WIN32
            g_windowsTerminalLogFileName = fmt::format("afterdav-terminal-{}.log", GetCurrentProcessId());
            closeTerminalLog();
            resetWindowsTerminalState();
            auto logPath = terminalLogPath().wstring();
            HANDLE const logHandle = CreateFileW(
                logPath.c_str(),
                GENERIC_WRITE | DELETE,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                nullptr,
                CREATE_ALWAYS,
                FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,
                nullptr
            );
            {
                std::lock_guard<std::mutex> ioLock(g_terminalLogIoMutex);
                g_terminalLogHandle = logHandle;
            }
            if (logHandle == INVALID_HANDLE_VALUE) {
                log::warn("could not create volatile terminal log (error {})", GetLastError());
            }
#endif
        }

        writeTerminalScript();
    }

    void pushRecentLog(std::string const& message) {
        std::lock_guard<std::mutex> lock(g_recentLogMutex);
        g_recentLog.push_back(message);
        while (g_recentLog.size() > RECENT_LOG_CAPACITY) {
            g_recentLog.pop_front();
        }
    }

    void clearRecentLog() {
        std::lock_guard<std::mutex> lock(g_recentLogMutex);
        g_recentLog.clear();
    }

    std::vector<std::string> recentLogSnapshot() {
        std::lock_guard<std::mutex> lock(g_recentLogMutex);
        return std::vector<std::string>(g_recentLog.begin(), g_recentLog.end());
    }

    void writeLogChunk(std::string const& chunk) {
        if (hostOS() == HostOS::Linux || hostOS() == HostOS::Mac) {
            std::filesystem::path path;
            {
                auto& worker = logWorker();
                std::lock_guard<std::mutex> lock(worker.mutex);
                path = worker.path;
            }
            if (path.empty()) {
                return;
            }
            std::ofstream outputFile(path, std::ios::app);
            if (outputFile) {
                outputFile << chunk << std::flush;
            }
            return;
        }

#ifdef _WIN32
        std::lock_guard<std::mutex> ioLock(g_terminalLogIoMutex);
        if (g_terminalLogHandle == INVALID_HANDLE_VALUE) {
            return;
        }
        DWORD bytesWritten = 0;
        WriteFile(g_terminalLogHandle, chunk.data(), static_cast<DWORD>(chunk.size()), &bytesWritten, nullptr);
#endif
    }

    void logWorkerLoop() {
        auto& worker = logWorker();
        std::vector<std::string> batch;
        for (;;) {
            {
                std::unique_lock<std::mutex> lock(worker.mutex);
                worker.wake.wait(lock, [&] { return !worker.pending.empty(); });
                batch.swap(worker.pending);
            }
            std::string chunk;
            for (auto const& line : batch) {
                chunk += "[after dav] ";
                chunk += line;
                chunk += '\n';
            }
            batch.clear();
            writeLogChunk(chunk);
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
        }
    }

    void appendTerminalLog(std::string const& message) {
        if (logsDisabled()) {
            return;
        }
        pushRecentLog(message);
        if (isMobileHost()) {
            return;
        }
        auto& worker = logWorker();
        std::lock_guard<std::mutex> lock(worker.mutex);
        if (worker.path.empty() && (hostOS() == HostOS::Linux || hostOS() == HostOS::Mac)) {
            worker.path = terminalLogPath();
        }
        if (!worker.started) {
            worker.started = true;
            std::thread(logWorkerLoop).detach();
        }
        if (worker.pending.size() > 2000) {
            worker.pending.erase(worker.pending.begin(), worker.pending.begin() + 1000);
        }
        worker.pending.push_back(message);
        worker.wake.notify_one();
    }

    template <class... Args>
    void say(fmt::format_string<Args...> formatString, Args&&... arguments) {
        if (logsDisabled()) {
            return;
        }
        auto message = fmt::format(formatString, std::forward<Args>(arguments)...);
        appendTerminalLog(message);
    }

    std::string keybindList(std::string_view settingName) {
        auto keybinds = Mod::get()->getSettingValue<std::vector<Keybind>>(settingName);
        if (keybinds.empty()) {
            return "unbound";
        }
        std::string outputText;
        for (auto const& keybind : keybinds) {
            if (!outputText.empty()) {
                outputText += " / ";
            }
            outputText += keybind.toString();
        }
        return outputText;
    }

    std::string lowercaseText(std::string text) {
        for (auto& character : text) {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }
        return text;
    }

    std::string stageKey() {
        return lowercaseText(keybindList(KEYBIND_STAGE));
    }

    std::string panelKey() {
        return lowercaseText(keybindList(KEYBIND_TERMINAL));
    }

    void finishKeybindIntro() {
        Mod::get()->setSavedValue(KEYBIND_INTRO_DONE, true);
        (void)Mod::get()->saveData();
    }

    bool showKeybindIntro() {
        if (Mod::get()->getSavedValue<bool>(KEYBIND_INTRO_DONE, false)) {
            return false;
        }
        auto* menuScene = CCScene::get();
        if (!menuScene || !childByType<MenuLayer>(menuScene)) {
            return false;
        }

        if (childByType<FLAlertLayer>(menuScene)) {
            static bool isWaiting = false;
            static int attemptCount = 0;
            if (!isWaiting && attemptCount < 20) {
                isWaiting = true;
                ++attemptCount;
                menuScene->runAction(CCSequence::create(
                    CCDelayTime::create(0.75f),
                    CallFuncExt::create([] {
                        isWaiting = false;
                        showKeybindIntro();
                    }),
                    nullptr
                ));
            }
            return false;
        }

        bool const es = Mod::get()->getSettingValue<std::string>("ui-language") == "es";
        std::string contentText;
        if (isMobileHost()) {
            contentText = es
                ? "Toca el logo flotante de AfterDav para abrir el panel de control.\n\n"
                  "Usa las flechas de etapa o los segmentos numerados para cambiar de etapa.\n\n"
                  "Arrastra el logo de AfterDav para moverlo a donde quieras."
                : "Tap the floating AfterDav logo to open the control deck.\n\n"
                  "Use the stage arrows or numbered segments to change stages.\n\n"
                  "Drag the AfterDav logo anywhere to move it.";
        }
        else {
            contentText = es
                ? fmt::format(
                    "AfterDav usa los atajos de Geode, asi que ambos controles se pueden cambiar.\n\n"
                    "{}  abrir el panel de control\n{}  cambiar de etapa\n\n"
                    "Puedes configurarlos en los ajustes del panel de AfterDav.",
                    panelKey(),
                    stageKey())
                : fmt::format(
                    "AfterDav uses Geode keybinds, so both controls can be changed.\n\n"
                    "{}  open control deck\n{}  cycle stage\n\n"
                    "You can set these in the AfterDav panel settings.",
                    panelKey(),
                    stageKey());
        }
        createQuickPopup(
            es ? "Controles de AfterDav" : "AfterDav controls",
            contentText,
            es ? "Esta bien asi" : "Defaults are fine",
            es ? "Abrir panel" : "Open panel",
            [](FLAlertLayer*, bool openSettingsOnStart) {
                finishKeybindIntro();
                if (openSettingsOnStart) {
                    Loader::get()->queueInMainThread([] {
                        toggleAfterdavPanel();
                    });
                }
            }
        );
        return true;
    }

    void setupKeybinds() {
        listenForKeybindSettingPresses(KEYBIND_STAGE, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (isDown && !isRepeat) {
                cycleStage(1);
            }
            return true;
        });
        listenForKeybindSettingPresses(KEYBIND_SPAM, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (isDown && !isRepeat) {
                spamToggle();
            }
            return true;
        });
        listenForKeybindSettingPresses(KEYBIND_PATH, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (isDown && !isRepeat) {
                pathToggle();
            }
            return true;
        });
        listenForKeybindSettingPresses(KEYBIND_TERMINAL, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (isDown && !isRepeat) {
                toggleAfterdavPanel();
            }
            return true;
        });
    }

    constexpr char const* RELEASES_API_URL =
        "https://api.github.com/repos/awita543-cpu/Afterdav/releases?per_page=30";
    constexpr char const* RELEASE_URL_PREFIX =
        "https://github.com/awita543-cpu/Afterdav/releases/tag/";
    constexpr char const* RELEASE_DOWNLOAD_PREFIX =
        "https://github.com/awita543-cpu/Afterdav/releases/download/";
    constexpr char const* RELEASE_LATEST_DOWNLOAD =
        "https://github.com/awita543-cpu/Afterdav/releases/latest/download/";
#if GEODE_COMP_GD_VERSION >= 22091
    constexpr char const* UPDATE_ASSET_NAME = "after.dav.geode";
#else
    constexpr char const* UPDATE_ASSET_NAME = "after.dav-2.2081.geode";
#endif

    std::string g_updateTag;

    std::string cleanVersion(std::string versionText) {
        auto isWhitespace = [](char character) {
            return std::isspace(static_cast<unsigned char>(character)) != 0;
        };
        while (!versionText.empty() && isWhitespace(versionText.front())) {
            versionText.erase(versionText.begin());
        }
        while (!versionText.empty() && isWhitespace(versionText.back())) {
            versionText.pop_back();
        }
        versionText = versionText.substr(0, versionText.find_first_of(" \t\r\n"));
        if (!versionText.empty() && (versionText.front() == 'v' || versionText.front() == 'V')) {
            versionText.erase(versionText.begin());
        }
        for (auto& character : versionText) {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }
        return versionText;
    }

    std::string padVersion(std::string version) {
        auto dots = std::count(version.begin(), version.end(), '.');
        for (; dots < 2; ++dots) {
            version += ".0";
        }
        return version;
    }

    bool isNewerVersion(std::string const& latestVersion, std::string const& installedVersion) {
        bool const latestOfficial = latestVersion.find('-') == std::string::npos;
        bool const installedOfficial = installedVersion.find('-') == std::string::npos;
        if (latestOfficial != installedOfficial) {
            return latestOfficial;
        }
        auto parsedLatestVersion = VersionInfo::parse(padVersion(latestVersion));
        auto parsedInstalledVersion = VersionInfo::parse(padVersion(installedVersion));
        if (!parsedLatestVersion.isOk() || !parsedInstalledVersion.isOk()) {
            return false;
        }
        return parsedInstalledVersion.unwrap() < parsedLatestVersion.unwrap();
    }

    constexpr char const* SKIPPED_UPDATE_KEY = "skipped-update";

    constexpr float UPDATE_PANEL_WIDTH = 520.f;
    constexpr float UPDATE_PANEL_HEIGHT = 156.f;
    constexpr float UPDATE_BAR_WIDTH = 420.f;
    constexpr float UPDATE_BAR_HEIGHT = 16.f;
    constexpr float UPDATE_BAR_Y = -18.f;

    class UpdateOverlayLayer : public cocos2d::CCLayerColor {
    public:
        static UpdateOverlayLayer* create() {
            auto layer = new UpdateOverlayLayer();
            if (layer && layer->init()) {
                layer->autorelease();
                return layer;
            }
            CC_SAFE_DELETE(layer);
            return nullptr;
        }

        bool init() override {
            if (!CCLayerColor::initWithColor(ccc4(6, 8, 12, 210))) {
                return false;
            }
            this->setTouchEnabled(true);
            this->setKeypadEnabled(true);
            return true;
        }

        void registerWithTouchDispatcher() override {
            cocos2d::CCTouchDispatcher::get()->addTargetedDelegate(this, -500, true);
        }
        bool ccTouchBegan(cocos2d::CCTouch*, cocos2d::CCEvent*) override { return true; }
        void ccTouchMoved(cocos2d::CCTouch*, cocos2d::CCEvent*) override {}
        void ccTouchEnded(cocos2d::CCTouch*, cocos2d::CCEvent*) override {}
        void ccTouchCancelled(cocos2d::CCTouch*, cocos2d::CCEvent*) override {}
        void keyBackClicked() override {}
    };

    struct UpdateOverlayState {
        UpdateOverlayLayer* layer = nullptr;
        cocos2d::CCLabelBMFont* statusLabel = nullptr;
        cocos2d::CCLabelBMFont* hintLabel = nullptr;
        cocos2d::CCDrawNode* barFill = nullptr;
        bool isActive = false;
        std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
    } updateOverlay;

    void setUpdateOverlayText(std::string const& text) {
        if (updateOverlay.statusLabel) {
            updateOverlay.statusLabel->setString(text.c_str());
        }
    }

    void setUpdateBar(float fraction) {
        if (!updateOverlay.barFill) {
            return;
        }
        float clamped = std::max(0.f, std::min(1.f, fraction));
        updateOverlay.barFill->clear();
        float filledWidth = UPDATE_BAR_WIDTH * clamped;
        if (filledWidth > 0.5f) {
            updateOverlay.barFill->drawRect(
                cocos2d::CCRect(0.f, -UPDATE_BAR_HEIGHT * 0.5f, filledWidth, UPDATE_BAR_HEIGHT),
                ccc4f(0.52f, 0.84f, 0.72f, 1.f),
                0.f,
                ccc4f(0.f, 0.f, 0.f, 0.f)
            );
        }
    }

    void hideUpdateOverlay() {
        updateOverlay.isActive = false;
        if (updateOverlay.layer) {
            updateOverlay.layer->removeFromParentAndCleanup(true);
        }
        updateOverlay.layer = nullptr;
        updateOverlay.statusLabel = nullptr;
        updateOverlay.hintLabel = nullptr;
        updateOverlay.barFill = nullptr;
    }

    void failUpdateDownload(std::string const& message) {
        hideUpdateOverlay();
        log::warn("after dav update failed: {}", message);
        FLAlertLayer::create("update failed", message.c_str(), "ok")->show();
    }

    void showUpdateOverlay() {
        auto* scene = cocos2d::CCScene::get();
        if (!scene || typeinfo_cast<CCTransitionScene*>(scene) || updateOverlay.layer) {
            return;
        }
        auto* layer = UpdateOverlayLayer::create();
        if (!layer) {
            return;
        }
        updateOverlay.layer = layer;

        auto winSize = cocos2d::CCDirector::get()->getWinSize();
        layer->setContentSize(winSize);
        layer->ignoreAnchorPointForPosition(false);
        layer->setAnchorPoint(CCPoint(0.f, 0.f));
        layer->setPosition(CCPoint(0.f, 0.f));
        scene->addChild(layer, 9999);

        auto* root = cocos2d::CCNode::create();
        root->setPosition(CCPoint(winSize.width * 0.5f, winSize.height * 0.5f));
        layer->addChild(root, 1);

        if (auto* panel = cocos2d::CCDrawNode::create()) {
            panel->drawRect(
                cocos2d::CCRect(
                    -UPDATE_PANEL_WIDTH * 0.5f,
                    -UPDATE_PANEL_HEIGHT * 0.5f,
                    UPDATE_PANEL_WIDTH,
                    UPDATE_PANEL_HEIGHT
                ),
                ccc4f(0.09f, 0.11f, 0.15f, 0.97f),
                0.f,
                ccc4f(0.f, 0.f, 0.f, 0.f)
            );
            root->addChild(panel, 1);
        }

        auto* title = cocos2d::CCLabelBMFont::create("updating AfterDav", "bigFont.fnt");
        if (title) {
            title->setScale(0.62f);
            title->setPosition(CCPoint(0.f, 46.f));
            root->addChild(title, 2);
        }

        updateOverlay.statusLabel = cocos2d::CCLabelBMFont::create("Preparing download...", "bigFont.fnt");
        if (updateOverlay.statusLabel) {
            updateOverlay.statusLabel->setScale(0.44f);
            updateOverlay.statusLabel->setPosition(CCPoint(0.f, 8.f));
            root->addChild(updateOverlay.statusLabel, 2);
        }

        if (auto* track = cocos2d::CCDrawNode::create()) {
            track->drawRect(
                cocos2d::CCRect(-UPDATE_BAR_WIDTH * 0.5f, -UPDATE_BAR_HEIGHT * 0.5f, UPDATE_BAR_WIDTH, UPDATE_BAR_HEIGHT),
                ccc4f(1.f, 1.f, 1.f, 0.12f),
                0.f,
                ccc4f(0.f, 0.f, 0.f, 0.f)
            );
            track->setPosition(CCPoint(0.f, UPDATE_BAR_Y));
            root->addChild(track, 2);
        }

        updateOverlay.barFill = cocos2d::CCDrawNode::create();
        if (updateOverlay.barFill) {
            updateOverlay.barFill->setPosition(CCPoint(-UPDATE_BAR_WIDTH * 0.5f, UPDATE_BAR_Y));
            root->addChild(updateOverlay.barFill, 3);
        }

        updateOverlay.hintLabel = cocos2d::CCLabelBMFont::create("do not close the game", "goldFont.fnt");
        if (updateOverlay.hintLabel) {
            updateOverlay.hintLabel->setScale(0.46f);
            updateOverlay.hintLabel->setPosition(CCPoint(0.f, -52.f));
            root->addChild(updateOverlay.hintLabel, 2);
        }

        setUpdateBar(0.f);
    }

    void updateUpdateOverlay(size_t downloaded, size_t total) {
        if (!updateOverlay.isActive) {
            return;
        }
        double elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - updateOverlay.startTime
        ).count();
        double downloadedMb = static_cast<double>(downloaded) / (1024.0 * 1024.0);
        double totalMb = static_cast<double>(total) / (1024.0 * 1024.0);
        double speed = elapsed > 0.25 ? downloadedMb / elapsed : 0.0;
        float percent = total > 0
            ? static_cast<float>(downloaded) * 100.f / static_cast<float>(total)
            : 0.f;

        setUpdateOverlayText(fmt::format(
            "Downloading: {:.0f}% ({:.1f} MB / {:.1f} MB) @ {:.1f} MB/s",
            percent,
            downloadedMb,
            totalMb,
            speed
        ));
        setUpdateBar(total > 0
            ? static_cast<float>(downloaded) / static_cast<float>(total)
            : 0.f);
    }

    void startUpdateDownload(std::string const& latestVersion) {
        if (updateOverlay.isActive) {
            return;
        }
        updateOverlay.isActive = true;
        updateOverlay.startTime = std::chrono::steady_clock::now();
        showUpdateOverlay();

        std::string assetUrl = g_updateTag.empty()
            ? fmt::format("{}{}", RELEASE_LATEST_DOWNLOAD, UPDATE_ASSET_NAME)
            : fmt::format("{}{}/{}", RELEASE_DOWNLOAD_PREFIX, g_updateTag, UPDATE_ASSET_NAME);
        say("downloading update from {} (target v{})", assetUrl, latestVersion);

        auto request = web::WebRequest();
        request.userAgent("Afterdav-Updater");
#ifdef AFTERDAV_LEGACY_GEODE
        request.timeout(std::chrono::seconds(120));
#else
        request.timeout(asp::Duration::fromSecs(120));
#endif
        request.onProgress([](web::WebProgress const& progress) {
            size_t downloaded = progress.downloaded();
            size_t total = progress.downloadTotal();
            geode::queueInMainThread([downloaded, total] {
                updateUpdateOverlay(downloaded, total);
            });
        });

        async::spawn(
            request.get(assetUrl),
            [latestVersion](web::WebResponse response) {
                if (!response.ok()) {
                    int code = response.code();
                    geode::queueInMainThread([code] {
                        failUpdateDownload(fmt::format("download failed (http {})", code));
                    });
                    return;
                }

                ByteVector bytes = response.data();
                if (bytes.empty()) {
                    geode::queueInMainThread([] {
                        failUpdateDownload("download failed: empty response");
                    });
                    return;
                }

                geode::queueInMainThread([bytes, latestVersion] {
                    setUpdateOverlayText("Installing... Please wait.");
                    setUpdateBar(1.f);

                    auto packagePath = Mod::get()->getPackagePath();
                    auto writeResult = geode::utils::file::writeBinarySafe(packagePath, bytes);
                    if (!writeResult.isOk()) {
                        failUpdateDownload(fmt::format("could not write update file: {}", writeResult.unwrapErr()));
                        return;
                    }

                    Mod::get()->setSavedValue<std::string>(SKIPPED_UPDATE_KEY, latestVersion);
                    (void)Mod::get()->saveData();

                    setUpdateOverlayText("Update complete! Restarting in 3 seconds...");
                    if (updateOverlay.hintLabel) {
                        updateOverlay.hintLabel->setString("the game will reopen");
                    }
                    if (updateOverlay.layer) {
                        updateOverlay.layer->runAction(CCSequence::create(
                            cocos2d::CCDelayTime::create(3.f),
                            CallFuncExt::create([] {
                                geode::utils::game::restart(true);
                            }),
                            nullptr
                        ));
                    }
                });
            }
        );
    }



    bool updateSpanish() {
        return Mod::get()->getSettingValue<std::string>("ui-language") == "es";
    }


    struct LastSession {
        bool crashed = false;
        bool noticeShown = false;
        std::string crashLogName;
        std::string crashLogHead;
    } lastSession;

    std::string readFileHead(std::filesystem::path const& path, int maxLines, size_t maxLineChars) {
        std::ifstream file(path);
        std::string result;
        std::string line;
        for (int count = 0; count < maxLines && std::getline(file, line); ++count) {
            if (line.size() > maxLineChars) {
                line.resize(maxLineChars);
            }
            result += line;
            result += '\n';
        }
        return result;
    }

    void detectLastSessionCrash() {
        auto* mod = Mod::get();
        auto const nowSeconds = static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count());
        auto const previousLaunch = mod->getSavedValue<int64_t>("last-launch-time", 0);
        mod->setSavedValue<int64_t>("last-launch-time", nowSeconds);
        (void)mod->saveData();
        if (previousLaunch <= 0 || previousLaunch > nowSeconds) {
            return;
        }
        std::error_code errorCode;
        std::filesystem::path directory;
        try {
            directory = std::filesystem::path(dirs::getCrashlogsDir().string());
        }
        catch (...) {
            return;
        }
        if (!std::filesystem::is_directory(directory, errorCode)) {
            return;
        }
        auto const windowSeconds = nowSeconds - previousLaunch;
        auto const fileNow = std::filesystem::file_time_type::clock::now();
        int64_t newestAge = -1;
        std::filesystem::path newestPath;
        for (auto const& entry : std::filesystem::directory_iterator(directory, errorCode)) {
            std::error_code entryError;
            if (!entry.is_regular_file(entryError)) {
                continue;
            }
            auto const written = std::filesystem::last_write_time(entry.path(), entryError);
            if (entryError) {
                continue;
            }
            auto const age = static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(fileNow - written).count());
            if (age < 0 || age > windowSeconds) {
                continue;
            }
            if (newestAge < 0 || age < newestAge) {
                newestAge = age;
                newestPath = entry.path();
            }
        }
        if (newestAge < 0) {
            return;
        }
        lastSession.crashed = true;
        try {
            lastSession.crashLogName = newestPath.filename().string();
        }
        catch (...) {
            lastSession.crashLogName = "crash log";
        }
        lastSession.crashLogHead = readFileHead(newestPath, 30, 220);
        log::warn("after dav: the last session ended in a crash ({})", lastSession.crashLogName);
    }

    std::string buildDiagnostics() {
        auto* mod = Mod::get();
        std::string out;
        out += "after dav diagnostics\n";
        out += fmt::format("after dav: v{}\n", mod->getVersion().toVString());
        out += fmt::format("geode: {} | game: {}\n", Loader::get()->getVersion().toVString(), Loader::get()->getGameVersion());
#ifdef GEODE_PLATFORM_NAME
        out += fmt::format("platform: {} | host: {} ({})\n", GEODE_PLATFORM_NAME, hostOSName(), hostOSDescription());
#else
        out += fmt::format("host: {} ({})\n", hostOSName(), hostOSDescription());
#endif
        if (auto* cocosDirector = CCDirector::get()) {
            auto const winSize = cocosDirector->getWinSize();
            auto const pixelSize = cocosDirector->getWinSizeInPixels();
            double const interval = afterdav::unlock::frameInterval(cocosDirector);
            out += fmt::format(
                "screen: {:.0f}x{:.0f} pts, {:.0f}x{:.0f} px | target {:.0f} fps\n",
                winSize.width, winSize.height, pixelSize.width, pixelSize.height,
                interval > 0.0 ? 1.0 / interval : 0.0
            );
        }
        out += fmt::format("frame lateness: {:.2f} | protection scale: {:.2f}\n", frameGuard.lateness, frameGuard.scale);
        out += fmt::format("last session: {}\n", lastSession.crashed ? "crashed" : "ok");
        out += fmt::format("stage: {} | orb buffer: {} ({}t)\n", stageText(), state.orbBufferEnabled ? "on" : "off", state.orbBufferTicks);

        out += "settings:\n";
        auto addBool = [&](char const* key) {
            out += fmt::format("  {}: {}\n", key, mod->getSettingValue<bool>(key) ? "on" : "off");
        };
        auto addInt = [&](char const* key) {
            out += fmt::format("  {}: {}\n", key, mod->getSettingValue<int64_t>(key));
        };
        auto addNumber = [&](char const* key) {
            out += fmt::format("  {}: {:g}\n", key, mod->getSettingValue<double>(key));
        };
        auto addText = [&](char const* key) {
            out += fmt::format("  {}: {}\n", key, mod->getSettingValue<std::string>(key));
        };
        for (auto const* key : { "spam-enabled", "path-enabled", "path-human", "path-safe", "path-quick-start", "path-deep", "spam-quick-start", "spam-match-speed", "spam-go-straight", "spam-ufo-straight",
                                 "ui-sounds", "ui-glow", "ui-glass", "ui-pc-layout", "ui-bg-blur", "potato-mode", "mini-mode", "perf-protection", "update-check",
                                 "click-sound-enabled", "click-sound-release",
                                 "simple-mode", "simple-particles-player", "simple-particles-effects", "simple-particles-level",
                                 "simple-trail-icon", "simple-trail-fade", "simple-wave", "simple-rings", "simple-impacts",
                                 "simple-spawn", "simple-culling" }) {
            addBool(key);
        }
        for (auto const* key : { "spam-trigger-cps", "spam-hold-percent", "spam-wave-angle", "path-strength", "path-tremble", "path-jitter", "path-budget", "path-trigger-cps", "path-cps-wave", "path-cps-ship", "path-cps-ufo", "path-cps-swing", "click-sound" }) {
            addInt(key);
        }
        for (auto const* key : { "ui-panel-scale", "ui-font-scale", "mini-opacity", "ui-sounds-volume", "click-sound-volume" }) {
            addNumber(key);
        }
        for (auto const* key : { "ui-language", "spam-wave-path", "path-wall" }) {
            addText(key);
        }
        if (isMobileHost()) {
            for (auto const* key : { "mobile-floating-button", "mobile-launcher-glass", "mobile-launcher-glow",
                                     "mobile-long-phone-mode", "mobile-hide-pause-button", "mobile-button-all-modes" }) {
                addBool(key);
            }
            addNumber("mobile-launcher-opacity");
            addNumber("mobile-launcher-size");
        }
        else {
            out += fmt::format("  terminal-enabled: {}\n", isTerminalEnabled() ? "on" : "off");
        }
        out += fmt::format("  skipped update: {}\n", mod->getSavedValue<std::string>(SKIPPED_UPDATE_KEY, "none").empty()
            ? "none" : mod->getSavedValue<std::string>(SKIPPED_UPDATE_KEY, "none"));

        {
            size_t enabledCount = 0;
            std::string list;
            for (auto* other : Loader::get()->getAllMods()) {
                if (!other || !other->isLoaded()) {
                    continue;
                }
                ++enabledCount;
                if (enabledCount <= 80) {
                    list += fmt::format("  {} {}\n", other->getID(), other->getVersion().toVString());
                }
            }
            out += fmt::format("enabled mods ({}):\n{}", enabledCount, list);
            if (enabledCount > 80) {
                out += "  ...\n";
            }
        }

        if (lastSession.crashed) {
            out += fmt::format("last crash log: {}\n{}", lastSession.crashLogName, lastSession.crashLogHead);
        }

        auto logs = recentLogSnapshot();
        constexpr size_t LOG_TAIL_LINES = 60;
        size_t const first = logs.size() > LOG_TAIL_LINES ? logs.size() - LOG_TAIL_LINES : 0;
        out += fmt::format("recent log ({} lines):\n", logs.size() - first);
        for (size_t index = first; index < logs.size(); ++index) {
            out += logs[index];
            out += '\n';
        }
        return out;
    }

    bool copyDiagnosticsToClipboard() {
        auto text = buildDiagnostics();
        bool const ok = geode::utils::clipboard::write(text.c_str());
        say("diagnostics {} ({} chars)", ok ? "copied" : "copy failed", text.size());
        return ok;
    }

    bool showCrashNotice() {
        if (!lastSession.crashed || lastSession.noticeShown) {
            return false;
        }
        auto* menuScene = CCScene::get();
        if (!menuScene || !childByType<MenuLayer>(menuScene) || childByType<FLAlertLayer>(menuScene)) {
            return false;
        }
        lastSession.noticeShown = true;
        bool const es = updateSpanish();
        createQuickPopup(
            "AfterDav",
            es ? "la ultima vez el juego se cerro por un crash.\n\nsi quieres ayuda, toca copiar y manda el diagnostico al desarrollador (version, dispositivo, ajustes y ultimas lineas del registro)."
               : "the game crashed the last time it was open.\n\nif you want help, press copy and send the diagnostics to the developer (version, device, settings and the last log lines).",
            es ? "cerrar" : "close",
            es ? "copiar" : "copy",
            [](FLAlertLayer*, bool doCopy) {
                if (doCopy) {
                    copyDiagnosticsToClipboard();
                }
                if (auto* menuScene = CCScene::get()) {
                    menuScene->runAction(CCSequence::create(
                        CCDelayTime::create(0.3f),
                        CallFuncExt::create([] { showKeybindIntro(); }),
                        nullptr
                    ));
                }
            }
        );
        return true;
    }

    void showStartupNotice() {
        if (!showCrashNotice()) {
            showKeybindIntro();
        }
    }

    struct UpdateNotice {
        bool isShown = false;
        std::string urlText;
        std::string installedVersion;
        std::string latestVersion;
        std::string notes;
    } pendingUpdateNotice;

    bool updateChecksEnabled() {
        return Mod::get()->getSettingValue<bool>("update-check");
    }

    std::string cleanReleaseNotes(std::string const& raw) {
        std::vector<std::string> lines;
        {
            size_t at = 0;
            while (at <= raw.size()) {
                size_t next = raw.find('\n', at);
                if (next == std::string::npos) {
                    next = raw.size();
                }
                lines.push_back(raw.substr(at, next - at));
                at = next + 1;
            }
        }
        auto trim = [](std::string& text) {
            while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
                text.pop_back();
            }
            size_t first = 0;
            while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first]))) {
                ++first;
            }
            text.erase(0, first);
        };
        auto eraseAll = [](std::string& text, std::string const& piece) {
            size_t found = 0;
            while ((found = text.find(piece, found)) != std::string::npos) {
                text.erase(found, piece.size());
            }
        };

        std::string output;
        bool lastWasBlank = true;
        for (auto& line : lines) {
            trim(line);
            if (line.rfind("```", 0) == 0 || line.rfind("---", 0) == 0 || line.rfind("***", 0) == 0) {
                continue;
            }
            size_t hashes = 0;
            while (hashes < line.size() && line[hashes] == '#') {
                ++hashes;
            }
            if (hashes > 0) {
                line.erase(0, hashes);
                trim(line);
            }
            if (line.size() > 1 && (line[0] == '*' || line[0] == '+') && line[1] == ' ') {
                line[0] = '-';
            }
            for (size_t open = line.find('['); open != std::string::npos; open = line.find('[', open)) {
                size_t const middle = line.find("](", open);
                size_t const close = middle == std::string::npos ? std::string::npos : line.find(')', middle);
                if (close == std::string::npos) {
                    break;
                }
                line = line.substr(0, open) + line.substr(open + 1, middle - open - 1) + line.substr(close + 1);
            }
            for (size_t open = line.find('<'); open != std::string::npos; open = line.find('<', open)) {
                size_t const close = line.find('>', open);
                if (close == std::string::npos) {
                    break;
                }
                line.erase(open, close - open + 1);
            }
            eraseAll(line, "**");
            eraseAll(line, "__");
            eraseAll(line, "`");
            line.erase(std::remove(line.begin(), line.end(), '<'), line.end());
            line.erase(std::remove(line.begin(), line.end(), '>'), line.end());
            trim(line);

            if (line.empty()) {
                if (!lastWasBlank) {
                    output += '\n';
                }
                lastWasBlank = true;
                continue;
            }
            output += line;
            output += '\n';
            lastWasBlank = false;
        }
        trim(output);

        constexpr size_t MAX_NOTES_CHARS = 2400;
        if (output.size() > MAX_NOTES_CHARS) {
            size_t cut = output.rfind('\n', MAX_NOTES_CHARS);
            if (cut == std::string::npos || cut < MAX_NOTES_CHARS / 2) {
                cut = MAX_NOTES_CHARS;
            }
            output.erase(cut);
            trim(output);
            output += "\n...";
        }
        return output;
    }

    void followUpAfterUpdatePopup() {
        if (auto* menuScene = CCScene::get()) {
            menuScene->runAction(CCSequence::create(
                CCDelayTime::create(0.3f),
                CallFuncExt::create([] { showStartupNotice(); }),
                nullptr
            ));
        }
    }

    void skipUpdateVersion(std::string const& version) {
        Mod::get()->setSavedValue<std::string>(SKIPPED_UPDATE_KEY, version);
        (void)Mod::get()->saveData();
        say("update v{} skipped, you will be told when a newer one is out", version);
    }

    class UpdateAlertDelegate : public FLAlertLayerProtocol {
    public:
        void FLAlert_Clicked(FLAlertLayer*, bool isUpdate) override {
            if (isUpdate) {
                startUpdateDownload(pendingUpdateNotice.latestVersion);
            }
            followUpAfterUpdatePopup();
        }
    };

    UpdateAlertDelegate g_updateAlertDelegate;

    bool showUpdatePopup() {
        if (pendingUpdateNotice.isShown || pendingUpdateNotice.urlText.empty()) {
            return false;
        }
        auto* menuScene = CCScene::get();
        if (!menuScene || !childByType<MenuLayer>(menuScene)) {
            return false;
        }
        pendingUpdateNotice.isShown = true;

        bool const es = updateSpanish();
        std::string body = es
            ? fmt::format("tienes la v{}, la ultima es la {}.\n\nnovedades:\n", pendingUpdateNotice.installedVersion, pendingUpdateNotice.latestVersion)
            : fmt::format("v{} installed, latest is {}.\n\nwhat is new:\n", pendingUpdateNotice.installedVersion, pendingUpdateNotice.latestVersion);
        if (pendingUpdateNotice.notes.empty()) {
            body += es ? "esta version no trae notas." : "this release has no notes.";
        }
        else {
            body += pendingUpdateNotice.notes;
        }

        constexpr float POPUP_WIDTH = 440.f;
        auto* alert = FLAlertLayer::create(
            &g_updateAlertDelegate,
            es ? "AfterDav desactualizado" : "AfterDav out of date",
            body.c_str(),
            es ? "luego" : "later",
            es ? "actualizar" : "update",
            POPUP_WIDTH,
            true,
            280.f,
            1.f
        );
        if (!alert) {
            pendingUpdateNotice.isShown = false;
            return false;
        }

        if (alert->m_buttonMenu && alert->m_buttonMenu->getChildrenCount() >= 2) {
            std::vector<CCNode*> buttons;
            for (auto* child : CCArrayExt<CCNode*>(alert->m_buttonMenu->getChildren())) {
                buttons.push_back(child);
            }
            std::sort(buttons.begin(), buttons.end(), [](CCNode* a, CCNode* b) {
                return a->getPositionX() < b->getPositionX();
            });
            if (buttons.size() >= 2) {
                float const rowY = buttons[0]->getPositionY();
                buttons[0]->setPosition(CCPoint(-POPUP_WIDTH * 0.33f, rowY));
                buttons[1]->setPosition(CCPoint(POPUP_WIDTH * 0.33f, rowY));

                auto* caption = ButtonSprite::create(es ? "omitir" : "skip", 70, true, "bigFont.fnt", "GJ_button_04.png", 30.f, 0.8f);
                Ref<FLAlertLayer> alertRef = alert;
                auto skipVersion = pendingUpdateNotice.latestVersion;
                auto* skipButton = CCMenuItemExt::createSpriteExtra(caption, [alertRef, skipVersion](CCMenuItemSpriteExtra*) {
                    skipUpdateVersion(skipVersion);
                    Loader::get()->queueInMainThread([alertRef] {
                        alertRef->removeFromParentAndCleanup(true);
                        followUpAfterUpdatePopup();
                    });
                });
                skipButton->setPosition(CCPoint(0.f, rowY));
                alert->m_buttonMenu->addChild(skipButton);
            }
        }
        alert->show();
        return true;
    }

    void announceUpdate(bool isLoud, std::string const& installedVersion, std::string const& latestVersion, std::string const& notes) {
        if (Mod::get()->getSavedValue<std::string>(SKIPPED_UPDATE_KEY, "") == latestVersion) {
            say("update {} is available but you skipped it", latestVersion);
            return;
        }
        auto updateUrlText = fmt::format("{}{}", RELEASE_URL_PREFIX, g_updateTag.empty() ? latestVersion : g_updateTag);
        say("out of date: v{} installed, latest is {}", installedVersion, latestVersion);
        say("update at {}", updateUrlText);
        log::warn("after dav is out of date: v{} installed, latest is {}", installedVersion, latestVersion);
        log::warn("update at {}", updateUrlText);

        pendingUpdateNotice.installedVersion = installedVersion;
        pendingUpdateNotice.latestVersion = latestVersion;
        pendingUpdateNotice.urlText = updateUrlText;
        pendingUpdateNotice.notes = cleanReleaseNotes(notes);
        showUpdatePopup();
    }

    constexpr bool UPDATES_ENABLED = true;

    void checkForUpdates(bool isLoud) {
        if (!UPDATES_ENABLED) {
            return;
        }
        if (!updateChecksEnabled()) {
            static bool hasSaidOff = false;
            if (!hasSaidOff) {
                hasSaidOff = true;
                say("update check is off (mod settings -> check for updates)");
            }
            return;
        }
        static bool hasChecked = false;
        static auto lastCheckTime = std::chrono::steady_clock::now() - std::chrono::minutes(11);
        auto currentTime = std::chrono::steady_clock::now();
        if (hasChecked && currentTime - lastCheckTime < std::chrono::minutes(10)) {
            return;
        }
        hasChecked = true;
        lastCheckTime = currentTime;

        auto installedVersion = cleanVersion(Mod::get()->getVersion().toVString());
        async::spawn(
            web::WebRequest()
                .header("Accept", "application/vnd.github+json")
                .userAgent("Afterdav-Updater")
                .get(RELEASES_API_URL),
            [isLoud, installedVersion](web::WebResponse webResponse) {
                if (!webResponse.ok()) {
                    if (isLoud) {
                        say("update check failed: http {} (v{})", webResponse.code(), installedVersion);
                        log::warn("after dav update check failed: http {}", webResponse.code());
                    }
                    return;
                }

                auto json = webResponse.json();
                if (!json.isOk()) {
                    if (isLoud) {
                        say("version check failed: bad response");
                    }
                    return;
                }

                auto list = json.unwrap().asArray();
                if (!list.isOk()) {
                    if (isLoud) {
                        say("version check failed: bad release list");
                    }
                    return;
                }

                std::string latestVersion;
                std::string latestTag;
                std::string notes;
                for (auto const& release : list.unwrap()) {
                    auto draft = release["draft"].asBool();
                    if (draft.isOk() && draft.unwrap()) {
                        continue;
                    }
                    auto tag = release["tag_name"].asString();
                    if (!tag.isOk()) {
                        continue;
                    }
                    auto candidate = cleanVersion(tag.unwrap());
                    if (candidate.empty() || candidate.find("-alpha") != std::string::npos || !isNewerVersion(candidate, installedVersion)) {
                        continue;
                    }
                    if (!latestVersion.empty() && !isNewerVersion(candidate, latestVersion)) {
                        continue;
                    }
                    latestVersion = candidate;
                    latestTag = tag.unwrap();
                    auto body = release["body"].asString();
                    notes = body.isOk() ? body.unwrap() : std::string();
                }

                if (latestVersion.empty()) {
                    if (isLoud) {
                        say("version check: up to date (v{})", installedVersion);
                    }
                    return;
                }

                if (!isNewerVersion(latestVersion, installedVersion)) {
                    if (isLoud) {
                        say("version check: up to date (v{})", installedVersion);
                    }
                    return;
                }

                geode::queueInMainThread([isLoud, installedVersion, latestVersion, latestTag, notes] {
                    g_updateTag = latestTag;
                    announceUpdate(isLoud, installedVersion, latestVersion, notes);
                });
            }
        );
    }

#ifdef _WIN32

    std::filesystem::path windowsPowerShellExecutablePath() {
        wchar_t systemDirectory[MAX_PATH] = {};
        UINT systemDirectoryLength = GetSystemDirectoryW(systemDirectory, MAX_PATH);
        if (systemDirectoryLength > 0 && systemDirectoryLength < MAX_PATH) {
            auto powerShellPath = std::filesystem::path(systemDirectory) / "WindowsPowerShell" / "v1.0" / "powershell.exe";
            std::error_code errorCode;
            if (std::filesystem::exists(powerShellPath, errorCode)) {
                return powerShellPath;
            }
        }

        for (auto const* executableName : { L"powershell.exe", L"pwsh.exe" }) {
            wchar_t foundPath[MAX_PATH] = {};
            DWORD foundLength = SearchPathW(nullptr, executableName, nullptr, MAX_PATH, foundPath, nullptr);
            if (foundLength > 0 && foundLength < MAX_PATH) {
                return std::filesystem::path(foundPath);
            }
        }

        return {};
    }

    void bringWindowsTerminalToFront(HWND terminalWindow) {
        if (!terminalWindow) {
            return;
        }
        if (IsIconic(terminalWindow)) {
            ShowWindow(terminalWindow, SW_RESTORE);
        }
        else {
            ShowWindow(terminalWindow, SW_SHOW);
        }
        SetWindowPos(
            terminalWindow,
            HWND_TOPMOST,
            0,
            0,
            0,
            0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW
        );
        SetForegroundWindow(terminalWindow);
    }

    void focusWindowsTerminalWhenReady(DWORD processId) {
        std::thread([processId] {
            for (int attempt = 0; attempt < 50; ++attempt) {
                Sleep(100);
                HWND terminalWindow = FindWindowW(nullptr, L"After Dav");
                if (!terminalWindow) {
                    continue;
                }
                DWORD windowProcessId = 0;
                GetWindowThreadProcessId(terminalWindow, &windowProcessId);
                if (windowProcessId == processId) {
                    bringWindowsTerminalToFront(terminalWindow);
                    return;
                }
            }
        }).detach();
    }

    void monitorWindowsTerminalProcess(DWORD processId) {
        std::thread([processId] {
            HANDLE processHandle = OpenProcess(
                SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId
            );
            if (!processHandle) {
                return;
            }
            DWORD waitResult = WaitForSingleObject(processHandle, 5000);
            CloseHandle(processHandle);
            if (waitResult != WAIT_OBJECT_0) {
                return;
            }

            std::ifstream errorFile(windowsTerminalErrorPath());
            std::string errorLine;
            if (!std::getline(errorFile, errorLine) || errorLine.empty()) {
                return;
            }
            log::warn("terminal process exited: {}", errorLine);
            geode::queueInMainThread([errorLine] {
                say("terminal failed to open: {}", errorLine);
            });
        }).detach();
    }

    bool launchWindowsTerminal() {
        writeWindowsTerminalPowerShell();

        auto powerShellPath = windowsPowerShellExecutablePath();
        if (powerShellPath.empty()) {
            log::warn("could not find powershell.exe or pwsh.exe");
            return false;
        }

        auto scriptPath = windowsTerminalPowerShellPath();
        std::error_code errorCode;
        if (!std::filesystem::exists(scriptPath, errorCode)) {
            log::warn("terminal script was not created: {}", scriptPath.string());
            return false;
        }

        auto commandLine = L"\"" + powerShellPath.wstring()
            + L"\" -NoLogo -NoProfile -STA -ExecutionPolicy Bypass -File \""
            + scriptPath.wstring() + L"\"";
        auto workingDirectory = scriptPath.parent_path().wstring();

        STARTUPINFOW startupInfo = {};
        startupInfo.cb = sizeof(startupInfo);
        PROCESS_INFORMATION processInfo = {};
        BOOL created = CreateProcessW(
            powerShellPath.c_str(),
            commandLine.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_NO_WINDOW,
            nullptr,
            workingDirectory.empty() ? nullptr : workingDirectory.c_str(),
            &startupInfo,
            &processInfo
        );
        if (!created) {
            log::warn("could not start powershell terminal (error {})", GetLastError());
            return false;
        }

        {
            std::ofstream pidFile(windowsTerminalPidPath(), std::ios::trunc);
            if (pidFile) {
                pidFile << processInfo.dwProcessId;
            }
        }

        log::info("started terminal process {}", processInfo.dwProcessId);
        focusWindowsTerminalWhenReady(processInfo.dwProcessId);
        monitorWindowsTerminalProcess(processInfo.dwProcessId);
        CloseHandle(processInfo.hThread);
        CloseHandle(processInfo.hProcess);
        return true;
    }

    bool launchWindowsTerminalWithWScript() {
        writeWindowsTerminalScript();

        auto scriptPath = windowsTerminalScriptPath();
        std::error_code errorCode;
        if (!std::filesystem::exists(scriptPath, errorCode)) {
            log::warn("terminal launcher was not created: {}", scriptPath.string());
            return false;
        }

        auto workingDirectory = scriptPath.parent_path().wstring();
        auto parameters = L"\"" + scriptPath.wstring() + L"\"";
        auto shellResult = ShellExecuteW(
            nullptr,
            L"open",
            L"wscript.exe",
            parameters.c_str(),
            workingDirectory.empty() ? nullptr : workingDirectory.c_str(),
            SW_HIDE
        );
        auto shellResultCode = reinterpret_cast<INT_PTR>(shellResult);
        if (shellResultCode <= 32) {
            log::warn("could not open terminal launcher (shell execute returned {})", shellResultCode);
            return false;
        }
        return true;
    }

    bool windowsTerminalRunning() {
        std::ifstream inputFile(windowsTerminalPidPath());
        unsigned long processId = 0;
        if (!(inputFile >> processId) || processId == 0) {
            return false;
        }

        HANDLE processHandle = OpenProcess(
            PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, static_cast<DWORD>(processId)
        );
        if (!processHandle) {
            std::error_code processErrorCode;
            std::filesystem::remove(windowsTerminalPidPath(), processErrorCode);
            return false;
        }

        DWORD waitResult = WaitForSingleObject(processHandle, 0);
        wchar_t imagePath[MAX_PATH] = {};
        DWORD imagePathLength = MAX_PATH;
        bool hasImagePath = QueryFullProcessImageNameW(processHandle, 0, imagePath, &imagePathLength) != 0;
        CloseHandle(processHandle);

        std::wstring processName(imagePath, hasImagePath ? imagePathLength : 0);
        for (auto& character : processName) {
            character = static_cast<wchar_t>(std::towlower(character));
        }
        bool isPowerShellProcess = processName.find(L"powershell.exe") != std::wstring::npos
            || processName.find(L"pwsh.exe") != std::wstring::npos;
        if (waitResult == WAIT_TIMEOUT && isPowerShellProcess) {
            return true;
        }

        std::error_code cleanupErrorCode;
        std::filesystem::remove(windowsTerminalPidPath(), cleanupErrorCode);
        return false;
    }
#endif

#ifdef GEODE_IS_MACOS
    bool macTerminalRunning() {
        std::ifstream inputFile(macTerminalPidPath());
        long processId = 0;
        if (!(inputFile >> processId) || processId <= 0) {
            return false;
        }
        if (kill(static_cast<pid_t>(processId), 0) == 0) {
            return true;
        }

        std::error_code errorCode;
        std::filesystem::remove(macTerminalPidPath(), errorCode);
        return false;
    }
#endif

    void closeTerminal() {
        if (isMobileHost()) {
            return;
        }
        if (hostOS() == HostOS::Linux) {
            ensureWineRuntimeDir();
            auto closePath = wineRuntimeDir() / "close";
            std::ofstream closeFile(closePath, std::ios::trunc);
            if (closeFile) {
                closeFile << "close\n";
            }
            else {
                log::warn("could not write terminal close trigger {}", closePath.string());
            }

            std::error_code errorCode;
            std::filesystem::remove(wineRuntimeDir() / "open-kitty", errorCode);
            return;
        }

        if (hostOS() == HostOS::Mac) {
#ifdef GEODE_IS_MACOS
            if (!macTerminalRunning()) {
                return;
            }
            std::ofstream closeFile(macTerminalClosePath(), std::ios::trunc);
            if (closeFile) {
                closeFile << "close\n";
            }
            else {
                log::warn("could not write terminal close trigger");
            }
#endif
            return;
        }

#ifdef _WIN32
        if (windowsTerminalRunning()) {
            std::ofstream closeFile(windowsTerminalClosePath(), std::ios::trunc);
            if (closeFile) {
                closeFile << "close\n";
            }
            else {
                log::warn("could not write terminal close trigger");
            }
        }

        if (HWND terminalWindow = FindWindowW(nullptr, L"After Dav")) {
            PostMessageW(terminalWindow, WM_CLOSE, 0, 0);
        }
#endif
    }

    void toggleTerminal() {
        if (!isTerminalEnabled()) {
            log::info("terminal toggle ignored (disabled)");
            return;
        }

        std::error_code errorCode;
        if (!std::filesystem::exists(terminalScriptPath(), errorCode)) {
            writeTerminalScript();
        }

        if (hostOS() == HostOS::Linux) {
            ensureWineRuntimeDir();
            std::error_code cleanupErrorCode;
            std::filesystem::remove(wineRuntimeDir() / "close", cleanupErrorCode);

            auto openTriggerPath = wineRuntimeDir() / "open-kitty";
            std::ofstream triggerFile(openTriggerPath, std::ios::trunc);
            if (triggerFile) {
                triggerFile << "toggle\n";
                log::info("wrote kitty trigger {}", openTriggerPath.string());
            }
            else {
                log::warn("could not write kitty trigger {}", openTriggerPath.string());
            }
            return;
        }

        if (hostOS() == HostOS::Mac) {
#ifdef GEODE_IS_MACOS
            ensureMacRuntimeDir();
            if (macTerminalRunning()) {
                std::ofstream closeFile(macTerminalClosePath(), std::ios::trunc);
                if (closeFile) {
                    closeFile << "close\n";
                }
                else {
                    log::warn("could not write terminal close trigger");
                }
                return;
            }

            auto command = "/usr/bin/open -a Terminal " + shellQuote(terminalScriptPath().string());
            int openResult = std::system(command.c_str());
            if (openResult != 0) {
                log::warn("could not open terminal launcher (open returned {})", openResult);
            }
#else
            log::warn("mac terminal is only available on macos");
#endif
            return;
        }

#ifdef _WIN32
        if (HWND terminalWindow = FindWindowW(nullptr, L"After Dav")) {
            if (GetForegroundWindow() != terminalWindow) {
                bringWindowsTerminalToFront(terminalWindow);
                return;
            }
            closeTerminal();
            return;
        }

        if (windowsTerminalRunning()) {
            closeTerminal();
            return;
        }

        if (!launchWindowsTerminal() && !launchWindowsTerminalWithWScript()) {
            say("terminal failed to open");
        }
#else
        log::warn("terminal is not available on this platform");
#endif
    }

    bool isGhost(PlayerObject* playerObject) {
        return playerObject && (playerObject == state.ghostPlayer1 || playerObject == state.ghostPlayer2);
    }

    void resetPending() {
        g_orbWaitDelay = -1;
        g_orbScanFrom = 0;
        state.queuedInputs.clear();
        state.orbArmed = false;
        state.orbArmedInside = false;
        state.armedOrbTicks = 0;
        state.inputShiftTicks = 0;
        state.releaseShiftTicks = 0;
#ifdef GEODE_IS_WINDOWS
        state.splitPending = false;
#endif
    }

    void readSettings() {
        state.smartEnabled = true;
        state.budgetMilliseconds = 6.0;
        state.automaticBudget = false;
        state.practiceModeOnly = false;
        state.groundHorizonTicks = 130;
        state.waveHorizonTicks = 65;
        state.assumeOrbHits = true;
        state.orbClickEnabled = true;
        state.tryBothOrbCandidates = true;
        state.avoidMovingObjects = false;
        state.autoReleaseEnabled = false;
        state.autoReleaseWindowTicks = 6;
        state.driftCheckEnabled = false;
        state.spamGapTicks = 16;
        state.orbAlignEnabled = true;
        state.orbTimingEnabled = true;
        state.orbAlignToGround = false;
        state.fullSimulationState = true;
        state.learningEnabled = false;
        state.robotSmartEnabled = true;
        state.spiderSmartEnabled = true;
        state.ufoSmartEnabled = true;
        state.ballSmartEnabled = true;
        state.swingSmartEnabled = true;
        state.trainingMode = false;
        state.perLevelStats = false;
        state.heatmapEnabled = false;
        state.moreTimeEnabled = false;
        state.dashAutoReleaseEnabled = false;
        state.performanceLogEnabled = false;
        state.shipBufferEnabled = true;
        state.lateCrashTicks = 90;
        state.robustSaveMode = false;
        state.ignoreTouchingObjects = true;
        state.deathLogEnabled = false;
        state.explainEnabled = false;
        state.lowLatencyMode = false;
        state.predictMovingObjects = false;
        state.shipMaxDelayTicks = 4;
        state.shipSpamGapTicks = 6;
        state.clickBetweenFramesSync = true;
        state.robotAutoReleaseEnabled = false;
        state.autoNormalRunsEnabled = false;
        state.waveVersion46Mode = false;
        state.waveMarginEnabled = true;
        state.orbWindowTicks = 6;
        state.performanceMode = false;
        state.userBudgetMilliseconds = 6.0;
        state.wasAutoReleased = false;
        state.consoleEnabled = false;
        state.showPathEnabled = false;
    }

    int advantageDisplayTicks();

    double frameLagScale() {
        auto* cocosDirector = CCDirector::get();
        if (!cocosDirector) {
            return 1.0;
        }
        double const interval = std::max(afterdav::unlock::frameInterval(cocosDirector) * 1000.0, BUDGET_REFERENCE_FRAME_MS);
        double const duration = cocosDirector->getDeltaTime() * 1000.0;
        if (!(duration > interval * 1.5)) {
            return 1.0;
        }
        return std::clamp(interval * 1.5 / duration, 0.35, 1.0);
    }

    double budgetCeiling() {
        auto* cocosDirector = CCDirector::get();
        double frameMilliseconds = cocosDirector ? afterdav::unlock::frameInterval(cocosDirector) * 1000.0 : 16.6;
        if (!(frameMilliseconds > 1.0 && frameMilliseconds < 100.0)) {
            frameMilliseconds = 16.6;
        }
        frameMilliseconds = std::max(frameMilliseconds, BUDGET_REFERENCE_FRAME_MS);
        auto const& advantage = advantageAt(g_advantageTicks);
        double ceiling = std::clamp(frameMilliseconds * 0.4, 3.0, 7.0) * advantage.budgetScale;
        if (g_advantageTicks > SEARCH_SCALE_START_TICKS) {
            ceiling = std::min(ceiling, std::max(frameMilliseconds * advantage.frameCap, advantage.floorCapMs));
        }
        double const stallReach = std::pow(std::clamp(static_cast<double>(g_advantageTicks - SEARCH_SCALE_START_TICKS) / static_cast<double>(CUSTOM_TICKS_MAX - SEARCH_SCALE_START_TICKS), 0.0, 1.0), 0.8);
        ceiling = std::min(ceiling, std::clamp(frameMilliseconds * (0.5 + 2.0 * stallReach), 3.0, 45.0));
        if (potatoMode()) {
            ceiling = std::min(ceiling, POTATO_CEILING_MS);
        }
        if (isMobileHost()) {
            double const reach = std::clamp(static_cast<double>(g_advantageTicks - SEARCH_SCALE_START_TICKS) / static_cast<double>(CUSTOM_TICKS_MAX - SEARCH_SCALE_START_TICKS), 0.0, 1.0);
            double cap = std::clamp(frameMilliseconds * (0.25 + 0.25 * reach), 3.0, 12.0);
            if (g_frameEmaMs > frameMilliseconds * 1.2) {
                cap = std::max(2.5, cap * 0.7);
            }
            ceiling = std::min(ceiling, cap);
        }
        if (!potatoMode()) {
            ceiling *= 1.0 + 0.1 * stallReach;
        }
        return std::max(ceiling, g_workFloorMs);
    }

    void clickBudget() {
        double budgetScale = std::clamp(static_cast<double>(stepScale()), 1.0, 1.5);
        double budgetMilliseconds = state.userBudgetMilliseconds * budgetScale;
        if (auto* cocosDirector = CCDirector::get()) {
            double frameInterval = afterdav::unlock::frameInterval(cocosDirector) * 1000.0;
            double frameDuration = cocosDirector->getDeltaTime() * 1000.0;
            frameInterval = frameInterval > 0.0 ? std::max(frameInterval, BUDGET_REFERENCE_FRAME_MS) : frameInterval;
            if (frameInterval > 0.0 && frameDuration > frameInterval * 1.5 && advantageDisplayTicks() <= SEARCH_SCALE_START_TICKS) {
                double const slowCut = frameDuration > frameInterval * 4.0 ? std::clamp(frameDuration * 0.04, 3.0, 8.0) : 3.0;
                budgetMilliseconds = std::min(budgetMilliseconds, slowCut);
            }
        }
        if (potatoMode()) {
            budgetMilliseconds = std::min(budgetMilliseconds, POTATO_BUDGET_MS);
        }
        if (perfProtectionOn() && frameGuard.scale < 1.0) {
            double guardScale = frameGuard.scale;
            int const window = advantageDisplayTicks();
            if (window > SEARCH_SCALE_START_TICKS) {
                double const reach = std::clamp(static_cast<double>(window - SEARCH_SCALE_START_TICKS) / static_cast<double>(CUSTOM_TICKS_MAX - SEARCH_SCALE_START_TICKS), 0.0, 1.0);
                guardScale = std::max(guardScale, 0.45 + 0.5 * reach);
            }
            budgetMilliseconds = std::max(budgetMilliseconds * guardScale, GUARD_MIN_BUDGET_MS);
        }
        budgetMilliseconds = std::min(budgetMilliseconds, budgetCeiling());
        if (isMobileHost()) {
            budgetMilliseconds = std::max(1.5, budgetMilliseconds - g_assistCostMs);
        }
        state.budgetMilliseconds = budgetMilliseconds;
    }

    bool orbBufferLocked() {
        return state.stageIndex >= 0 && state.stageIndex < STAGE_TABLE_SIZE;
    }

    void loadStageOrb();

    void applyStage() {
        if (state.stageIndex >= 0 && state.stageIndex < STAGE_TABLE_SIZE) {
            auto const& stageDefinition = STAGE_TABLE[state.stageIndex];
            state.isEnabled = stageDefinition.isEnabled;
            state.ticksAllModes = stageDefinition.ticksAllModes;
            state.ticksWaveMode = stageDefinition.ticksWaveMode;
        } else if (auto* custom = customStageFor(state.stageIndex)) {
            state.isEnabled = true;
            state.ticksAllModes = custom->ticksAll;
            state.ticksWaveMode = custom->ticksWave;
        } else {
            state.isEnabled = true;
            state.ticksAllModes = 2;
            state.ticksWaveMode = 2;
        }
        loadStageOrb();
    }

    int stageOrbTicks(int index) {
        if (index >= 0 && index < STAGE_TABLE_SIZE) {
            return STAGE_TABLE[index].orbTicks;
        }
        if (auto* custom = customStageFor(index)) {
            return std::clamp(custom->ticksAll, 0, CUSTOM_TICKS_SAFE);
        }
        return -1;
    }

    std::string stageOrbKey(char const* name, int index) {
        return fmt::format("{}-s{}", name, index);
    }

    void loadStageOrb() {
        auto* mod = Mod::get();
        int const index = state.stageIndex;
        int ticks = orbBufferLocked() ? -1 : mod->getSavedValue<int>(stageOrbKey("orb-ticks", index), -1);
        if (ticks < 0) {
            ticks = stageOrbTicks(index);
        }
        state.orbBufferTicks = std::clamp(ticks < 0 ? ORB_BUFFER_DEFAULT : ticks, 0, ORB_BUFFER_MAX);
        int const on = mod->getSavedValue<int>(stageOrbKey("orb-on", index), -1);
        state.orbBufferEnabled = on < 0 ? mod->getSavedValue<bool>("orb-buffer-on", false) : on != 0;
    }

    void storeOrbBuffer() {
        auto* mod = Mod::get();
        mod->setSavedValue<int>(stageOrbKey("orb-on", state.stageIndex), state.orbBufferEnabled ? 1 : 0);
        if (!orbBufferLocked()) {
            mod->setSavedValue<int>(stageOrbKey("orb-ticks", state.stageIndex), state.orbBufferTicks);
        }
    }

    void loadOrbBuffer() {
        auto* mod = Mod::get();
        state.stageIndex = mod->getSavedValue<int>("stage", state.stageIndex);
        if (!mod->getSavedValue<bool>("orb-stage-migrated", false)) {
            mod->setSavedValue<bool>("orb-stage-migrated", true);
            int const legacy = mod->getSavedValue<int>("orb-buffer-ticks", -1);
            if (legacy >= 0 && !orbBufferLocked()) {
                mod->setSavedValue<int>(stageOrbKey("orb-ticks", state.stageIndex), legacy);
            }
        }
        loadStageOrb();
    }

    void saveOrbBuffer() {
        storeOrbBuffer();
        (void)Mod::get()->saveData();
    }

    void setOrbBufferTicks(int value) {
        state.orbBufferTicks = std::clamp(value, 0, ORB_BUFFER_MAX);
        storeOrbBuffer();
        rearmAssist();
    }

    void setOrbBufferEnabled(bool enabled) {
        if (state.orbBufferEnabled == enabled) {
            return;
        }
        state.orbBufferEnabled = enabled;
        resetPending();
        rearmAssist();
        saveOrbBuffer();
        say("orb buffer {} ({}t)", enabled ? "on" : "off", state.orbBufferTicks);
    }

    std::string stageText() {
        if (!state.isEnabled) {
            return "off (raw input)";
        }
        return fmt::format("{}t all / {}t wave", state.ticksAllModes, state.ticksWaveMode);
    }

    std::string stageBanner() {
        if (!state.isEnabled) {
            return "stage off (100% raw input)";
        }
        return fmt::format("stage {}: {} ticks all | {} ticks wave ({:g}f all | {:g}f wave @ 60fps)",
            state.stageIndex + 1, state.ticksAllModes, state.ticksWaveMode, state.ticksAllModes / 4.f, state.ticksWaveMode / 4.f);
    }


    SpamConfig g_spamCfg;
    dvspam::Meter g_spamMeter;
    dvspam::Pulse g_spamPulse;
    dvspam::Hover g_spamHover;
    dvspam::Slope g_spamSlope;
    dvpath::Config g_pathCfg;
    dvpath::Controller g_pathCtl;
    double g_pathMuteUntil = 0.0;
    double g_pathBudgetMs = 3.0;
    int g_pathScale = 100;
    int g_pathCalm = 0;
    bool g_pathLight = true;
    bool g_pathPortals = true;
    bool g_pathOrbs = true;
    int g_pathWaveSight = 100;
    int g_pathShipSight = 130;
    int g_pathExtraGap = 0;
    int g_pathBand = 6;
    unsigned g_pathLastTick = 0;
    bool g_pathAnchorSet = false;
    double g_pathAnchorY = 0.0;
    double g_pathLastY = 0.0;
    double g_pathSpentMs = 0.0;
    unsigned g_pathFrame = 0;
    unsigned g_pathCalls = 0;
    constexpr double PATH_PLAN_BUDGET_MIN_MS = 0.75;
    constexpr double PATH_MUTE_SECONDS = 1.0;
    bool g_spamActive = false;
    bool g_pathArm = true;
    bool g_pathPrewarm = true;
    bool g_pathMax = false;
    bool g_pathKeep = true;
    int g_pathEarly = 0;
    int g_pathArmClicks = 1;
    int g_pathGraceMs = 500;
    int g_pathRetryMs = 1000;
    int g_pathTurnGap = 0;
    int g_pathSeenMode = -1;
    double g_pathModeSince = -1e9;
    double g_pathGraceUntil = 0.0;
    void const* g_pathWarmed = nullptr;
    bool g_spamDown = false;
    bool g_spamSending = false;
    bool g_spamUserHeld = false;
    bool g_spamUserFirst = true;
    double g_spamCps = 0.0;
    double g_spamSince = 0.0;
    double g_spamStopped = -1e9;
    int g_spamClicks = 0;
    int g_spamLastMode = -1;

    double spamNow() {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    double g_spamCfgStamp = -1e9;

    SpamMode spamModeOf(PlayerObject* player) {
        if (player->m_isShip) return SM_SHIP;
        if (player->m_isBall) return SM_BALL;
        if (player->m_isBird) return SM_UFO;
        if (player->m_isDart) return SM_WAVE;
        if (player->m_isRobot) return SM_ROBOT;
        if (player->m_isSpider) return SM_SPIDER;
        if (player->m_isSwing) return SM_SWING;
        return SM_CUBE;
    }

    bool spamIsFlying(SpamMode mode) {
        return mode == SM_SHIP || mode == SM_WAVE || mode == SM_UFO || mode == SM_SWING;
    }

    std::string spamKey(char const* prefix, SpamMode mode) {
        return std::string(prefix) + SPAM_MODE_KEYS[mode];
    }

    void spamReadSettings() {
        auto* mod = Mod::get();
        auto& cfg = g_spamCfg;
        cfg.enabled = mod->getSettingValue<bool>("spam-enabled");
        cfg.quick = mod->getSettingValue<bool>("spam-quick-start");
        cfg.straight = mod->getSettingValue<bool>("spam-go-straight");
        cfg.match = mod->getSettingValue<bool>("spam-match-speed");
        cfg.ufoStraight = mod->getSettingValue<bool>("spam-ufo-straight");
        cfg.trigger = static_cast<double>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("spam-trigger-cps"), SPAM_TRIGGER_MIN, SPAM_TRIGGER_MAX));
        cfg.hold = std::clamp<int64_t>(mod->getSettingValue<int64_t>("spam-hold-percent"), 10, 90) / 100.0;
        auto path = mod->getSettingValue<std::string>("spam-wave-path");
        cfg.path = path == "up" ? 1 : (path == "down" ? -1 : 0);
        cfg.angle = static_cast<double>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("spam-wave-angle"), 5, 35));
        for (int mode = 0; mode < SM_COUNT; ++mode) {
            cfg.on[mode] = mod->getSettingValue<bool>(spamKey("spam-mode-", static_cast<SpamMode>(mode)));
            cfg.cps[mode] = static_cast<double>(std::clamp<int64_t>(
                mod->getSettingValue<int64_t>(spamKey("spam-cps-", static_cast<SpamMode>(mode))), SPAM_CPS_MIN, SPAM_CPS_MAX));
        }
        auto& pathCfg = g_pathCfg;
        pathCfg.enabled = mod->getSettingValue<bool>("path-enabled");
        pathCfg.strength = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-strength"), dvpath::STRENGTH_MIN, dvpath::STRENGTH_MAX));
        pathCfg.on[SM_WAVE] = mod->getSettingValue<bool>("path-mode-wave");
        pathCfg.on[SM_SHIP] = mod->getSettingValue<bool>("path-mode-ship");
        pathCfg.on[SM_UFO] = mod->getSettingValue<bool>("path-mode-ufo");
        pathCfg.on[SM_SWING] = mod->getSettingValue<bool>("path-mode-swing");
        pathCfg.safe = mod->getSettingValue<bool>("path-safe");
        pathCfg.trigger = static_cast<double>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-trigger-cps"), dvpath::TRIGGER_MIN, dvpath::TRIGGER_MAX));
        pathCfg.style.deep = mod->getSettingValue<bool>("path-deep");
        g_pathLight = mod->getSettingValue<bool>("path-light");
        g_pathPortals = mod->getSettingValue<bool>("path-portals");
        g_pathOrbs = mod->getSettingValue<bool>("path-orbs");
        auto const number = [mod](char const* key, int low, int high) {
            return static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>(key), low, high));
        };
        g_pathArm = mod->getSettingValue<bool>("path-arm");
        g_pathPrewarm = mod->getSettingValue<bool>("path-prewarm");
        g_pathMax = mod->getSettingValue<bool>("path-max");
        g_pathKeep = mod->getSettingValue<bool>("path-keep");
        g_pathEarly = number("path-early", -20, 30);
        g_pathArmClicks = number("path-arm-clicks", 1, 4);
        g_pathGraceMs = number("path-grace", 100, 2000);
        g_pathRetryMs = number("path-retry", 100, 2000);
        g_pathTurnGap = number("path-turn-gap", 0, 6);
        g_pathWaveSight = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-wave-sight"), 50, 200));
        g_pathShipSight = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-ship-sight"), 50, 200));
        g_pathExtraGap = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-extra-gap"), 0, 10));
        g_pathBand = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-level-band"), 2, 40));
        pathCfg.style.steady = mod->getSettingValue<bool>("path-steady");
        g_pathBudgetMs = static_cast<double>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-budget"), 1, 8));
        pathCfg.quick = mod->getSettingValue<bool>("path-quick-start");
        pathCfg.style.human = mod->getSettingValue<bool>("path-human");
        pathCfg.style.tremble = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-tremble"), 0, dvpath::TREMBLE_MAX));
        pathCfg.style.jitter = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-jitter"), 0, dvpath::JITTER_MAX));
        auto const wall = mod->getSettingValue<std::string>("path-wall");
        pathCfg.style.wall = wall == "close" ? dvpath::WALL_CLOSE : (wall == "far" ? dvpath::WALL_FAR : dvpath::WALL_NORMAL);
        pathCfg.cps[SM_WAVE] = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-cps-wave"), dvpath::CPS_MIN, dvpath::CPS_MAX));
        pathCfg.cps[SM_SHIP] = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-cps-ship"), dvpath::CPS_MIN, dvpath::CPS_MAX));
        pathCfg.cps[SM_UFO] = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-cps-ufo"), dvpath::CPS_MIN, dvpath::CPS_MAX));
        pathCfg.cps[SM_SWING] = static_cast<int>(std::clamp<int64_t>(mod->getSettingValue<int64_t>("path-cps-swing"), dvpath::CPS_MIN, dvpath::CPS_MAX));
    }

    void spamRefreshSettings() {
        double const now = spamNow();
        if (now - g_spamCfgStamp < 0.5) {
            return;
        }
        g_spamCfgStamp = now;
        spamReadSettings();
    }

    void spamSend(GJBaseGameLayer* layer, bool down) {
        g_spamDown = down;
        state.hasAppliedInput = down;
        g_spamClicks += down ? 1 : 0;
        g_spamSending = true;
        layer->handleButton(down, 1, g_spamUserFirst);
        g_spamSending = false;
    }

    void spamStop(GJBaseGameLayer* layer, char const* why) {
        if (!g_spamActive) {
            return;
        }
        g_spamActive = false;
        g_spamStopped = spamNow();
        appendTerminalLog(fmt::format("spam assist: handed back{} after {:.1f}s, {} clicks", why, spamNow() - g_spamSince, g_spamClicks));
        if (g_spamDown != g_spamUserHeld) {
            spamSend(layer, g_spamUserHeld);
        }
        state.hasAppliedInput = g_spamUserHeld;
    }

    double spamCpsFor(SpamMode mode) {
        return g_spamCfg.match ? std::clamp(g_spamMeter.rate(5), static_cast<double>(SPAM_CPS_MIN), static_cast<double>(SPAM_CPS_MAX)) : g_spamCfg.cps[mode];
    }

    int spamTiltOf(SpamMode mode) {
        return mode == SM_WAVE ? g_spamCfg.path : 0;
    }

    bool pathWanted(SpamMode mode, PlayLayer* playLayer) {
        return g_pathCfg.enabled && g_pathCfg.on[mode] && playLayer && !playLayer->m_isPlatformer && spamNow() >= g_pathMuteUntil;
    }

    int spamStepOnce(PlayerObject* player, unsigned tick) {
        SpamMode const mode = spamModeOf(player);
        double const up = player->m_isUpsideDown ? -1.0 : 1.0;
        double const x = player->getPositionX();
        double const y = player->getPositionY();
        double const period = dvspam::ticksPerSecond / g_spamCps;
        if (int tilt = spamTiltOf(mode)) {
            g_spamSlope.observe(x, y);
            g_spamPulse.syncHeld(g_spamDown, tick);
            double const slope = tilt * std::tan(g_spamCfg.angle * 3.14159265358979323846 / 180.0);
            return g_spamPulse.step(tick, g_spamCps, g_spamSlope.hold(slope, up));
        }
        bool const levels = g_spamCfg.straight && spamIsFlying(mode) && (mode != SM_UFO || g_spamCfg.ufoStraight);
        if (levels) {
            g_spamHover.held = g_spamDown;
            int const half = std::max(1, static_cast<int>(std::lround(period / 2.0)));
            int const gap = std::max(2, static_cast<int>(std::lround(period)));
            switch (mode) {
                case SM_SHIP: return g_spamHover.hold(y, up, 10.0, half);
                case SM_WAVE: return g_spamHover.center(y, up, 1.0, half);
                case SM_UFO: return g_spamHover.tap(y, up, 12.0, gap);
                default: return g_spamHover.swing(y, player->m_isUpsideDown, 1.5, std::max(2, gap / 2));
            }
        }
        g_spamPulse.syncHeld(g_spamDown, tick);
        return g_spamPulse.step(tick, g_spamCps, g_spamCfg.hold);
    }

    bool spamTakeOver(GJBaseGameLayer* layer, PlayLayer* playLayer, bool down, bool first) {
        g_spamUserHeld = down;
        g_spamUserFirst = first;
        if (!down) {
            g_spamMeter.release(spamNow());
            return g_spamActive;
        }
        spamRefreshSettings();
        double const now = spamNow();
        g_spamMeter.press(now);
        SpamMode const mode = spamModeOf(playLayer->m_player1);
        bool const pathQuick = g_pathCfg.enabled && g_pathCfg.quick && g_pathCfg.on[mode];
        int const needed = (g_spamCfg.quick || pathQuick || now - g_spamStopped < 0.4) ? 2 : 3;
        if (g_spamActive) {
            return true;
        }
        bool const spamOn = g_spamCfg.enabled && g_spamCfg.on[mode];
        bool const pathOn = pathWanted(mode, playLayer) && ensureGhosts(playLayer);
        double const trigger = pathOn ? g_pathCfg.trigger : g_spamCfg.trigger;
        if ((!spamOn && !pathOn) || !g_spamMeter.spamming(trigger, needed)) {
            return false;
        }
        unsigned const tick = static_cast<unsigned>(currentTick);
        g_spamActive = true;
        g_spamCps = spamCpsFor(mode);
        g_spamPulse.start(tick);
        g_spamHover.start(playLayer->m_player1->getPositionY());
        g_spamSlope.start(playLayer->m_player1->getPositionX(), playLayer->m_player1->getPositionY());
        g_spamSince = now;
        g_spamClicks = 0;
        g_spamLastMode = mode;
        g_pathCtl.start(true);
        g_pathAnchorSet = false;
        g_pathScale = 100;
        g_pathCalm = 0;
        resetPending();
        int const first_action = spamStepOnce(playLayer->m_player1, tick);
        g_spamHover.held = true;
        g_spamHover.dwell = 0;
        if (pathOn) {
            spamSend(layer, true);
        }
        else {
            spamSend(layer, true);
        }
        (void)first_action;
        if (pathOn) {
            appendTerminalLog(fmt::format("path assist: took over ({}, strength {})", SPAM_MODE_KEYS[mode], g_pathCfg.strength));
        }
        else {
            appendTerminalLog(fmt::format("spam assist: took over at {:.0f} cps ({})", g_spamMeter.rate(needed), SPAM_MODE_KEYS[mode]));
        }
        return true;
    }

    void spamTick(PlayLayer* playLayer, PlayerObject* player, unsigned tick) {
        SpamMode const mode = spamModeOf(player);
        bool const pathOn = pathWanted(mode, playLayer);
        if (!g_spamCfg.enabled && !pathOn) {
            spamStop(playLayer, ", switched off");
        }
        else if (!g_spamCfg.on[mode] && !pathOn) {
            spamStop(playLayer, ", mode off");
        }
        else if (!g_spamMeter.alive(spamNow(), pathOn ? g_pathCfg.trigger : g_spamCfg.trigger) && !(pathOn && spamNow() < g_pathGraceUntil)) {
            spamStop(playLayer, "");
        }
        else {
            g_spamCps = spamCpsFor(mode);
            if (static_cast<int>(mode) != g_spamLastMode) {
                g_spamLastMode = mode;
                g_spamHover.start(player->getPositionY());
                g_pathCtl.start(g_spamDown);
                g_pathAnchorSet = false;
            }
            int const action = pathOn ? pathAction(playLayer, player, mode) : spamStepOnce(player, tick);
            if (action == dvpath::ACTION_ABORT) {
                if (!g_pathKeep) {
                    g_pathMuteUntil = spamNow() + g_pathRetryMs / 1000.0;
                    spamStop(playLayer, ", path assist could not plan");
                }
                else {
                    g_pathCtl.start(g_spamDown);
                    g_pathCtl.urgent = true;
                }
            }
            else if (action) {
                if (pathOn) {
                    spamSend(playLayer, action > 0);
                }
                else {
                    spamSend(playLayer, action > 0);
                }
            }
        }
    }

    void pathAutoStart(PlayLayer* playLayer, PlayerObject* player) {
        if (!playLayer || !player || player->m_isDead || state.isSimulating) {
            return;
        }
        spamRefreshSettings();
        if (!g_pathCfg.enabled) {
            return;
        }
        double const now = spamNow();
        SpamMode const mode = spamModeOf(player);
        if (static_cast<int>(mode) != g_pathSeenMode) {
            g_pathModeSince = g_pathSeenMode < 0 ? -1e9 : now;
            g_pathSeenMode = mode;
        }
        if (!g_pathArm || !pathWanted(mode, playLayer)) {
            return;
        }
        bool const entering = now - g_pathModeSince < 0.3
            && g_spamMeter.count >= g_pathArmClicks
            && now - std::max(g_spamMeter.lastPress, g_spamMeter.lastRelease) <= g_pathGraceMs / 1000.0;
        bool const spamming = g_spamMeter.spamming(g_pathCfg.trigger, 2) && g_spamMeter.alive(now, g_pathCfg.trigger);
        if (!(entering || spamming) || !ensureGhosts(playLayer)) {
            return;
        }
        g_spamActive = true;
        g_spamDown = g_spamUserHeld;
        state.hasAppliedInput = g_spamUserHeld;
        g_spamCps = spamCpsFor(mode);
        g_spamSince = now;
        g_spamClicks = 0;
        g_spamLastMode = mode;
        g_pathCtl.start(g_spamDown);
        g_pathCtl.urgent = true;
        g_pathAnchorSet = false;
        g_pathScale = 100;
        g_pathGraceUntil = now + g_pathGraceMs / 1000.0;
        resetPending();
        appendTerminalLog(fmt::format("path assist: auto start ({})", SPAM_MODE_KEYS[mode]));
    }

    void spamReset() {
        g_pathSeenMode = -1;
        g_pathGraceUntil = 0.0;
        g_spamActive = false;
        g_spamDown = false;
        g_spamPulse.held = false;
        g_spamMeter.reset();
        g_pathCtl.start(false);
        g_pathAnchorSet = false;
        g_pathScale = 100;
        g_pathCalm = 0;
        g_pathCtl.reseed(static_cast<std::uint32_t>(spamNow() * 1000003.0) | 1u);
        g_pathMuteUntil = 0.0;
        g_spamCfgStamp = -1e9;
        spamRefreshSettings();
    }

    struct SpamView {
        bool active = false;
        double cps = 0.0;
        double yourCps = 0.0;
        char const* mode = "";
        bool inLevel = false;
    };

    SpamView spamView() {
        SpamView view;
        view.active = g_spamActive;
        view.cps = g_spamCps;
        view.yourCps = g_spamMeter.alive(spamNow(), 1.0) ? g_spamMeter.rate(5) : 0.0;
        if (auto* playLayer = PlayLayer::get()) {
            view.inLevel = true;
            view.mode = SPAM_MODE_KEYS[spamModeOf(playLayer->m_player1)];
        }
        return view;
    }

    void spamToggle() {
        bool const next = !Mod::get()->getSettingValue<bool>("spam-enabled");
        Mod::get()->setSettingValue<bool>("spam-enabled", next);
        g_spamCfg.enabled = next;
        appendTerminalLog(next ? "spam assist on" : "spam assist off");
    }

    void pathToggle() {
        bool const next = !Mod::get()->getSettingValue<bool>("path-enabled");
        Mod::get()->setSettingValue<bool>("path-enabled", next);
        g_pathCfg.enabled = next;
        appendTerminalLog(next ? "path assist on" : "path assist off");
    }

    int spamIntSetting(char const* key) {
        return static_cast<int>(Mod::get()->getSettingValue<int64_t>(key));
    }

    constexpr int PANEL_TOUCH_PRIORITY = -2500;
    constexpr float SIDEBAR_WIDTH = 156.f;
    constexpr float DECK_WIDTH = 860.f + SIDEBAR_WIDTH;
    constexpr float DECK_HEIGHT = 460.f;
    constexpr float BLUR_REFRESH_INTERVAL = 1.f / 30.f;
    constexpr float DECK_EXTRA = 84.f;
    constexpr float DECK_BOTTOM = 14.f - DECK_EXTRA;
    constexpr float DECK_VIEW_HEIGHT = DECK_HEIGHT - DECK_BOTTOM;
#ifdef GEODE_IS_MOBILE
    constexpr float DECK_RADIUS = 17.f;
#else
    constexpr float DECK_RADIUS = 9.f;
#endif
    constexpr float MARGIN = 24.f;
    constexpr float CONTENT_X = MARGIN + SIDEBAR_WIDTH;
    constexpr float CONTENT_WIDTH = DECK_WIDTH - MARGIN * 2.f - SIDEBAR_WIDTH;
    constexpr float CONTENT_RIGHT = CONTENT_X + CONTENT_WIDTH;

    constexpr float HEADER_Y = 428.f;
    constexpr float STATUS_HEIGHT = 28.f;

    constexpr int TAB_COUNT = 8;
    constexpr float SIDEBAR_CARD_W = SIDEBAR_WIDTH - 12.f;
    constexpr float SIDEBAR_CARD_TOP = 404.f;
    constexpr float TAB_ITEM_X = MARGIN + 6.f;
    constexpr float TAB_ITEM_W = SIDEBAR_CARD_W - 12.f;
    constexpr float TAB_ITEM_H = 38.f;
    constexpr float TAB_PITCH = 44.f;
    constexpr float TAB_TOP = SIDEBAR_CARD_TOP - 12.f;
    constexpr float TAB_LABEL_SCALE = 0.5f;
    constexpr float TAB_DRAG_SLOP = 9.f;
    constexpr float TAB_IND_WIDTH = 104.f;

    constexpr float CARD_TOP = 350.f;
    constexpr float CARD_BOTTOM = 60.f - DECK_EXTRA;
    constexpr float CARD_HEIGHT = CARD_TOP - CARD_BOTTOM;
#ifdef GEODE_IS_MOBILE
    constexpr float CARD_RADIUS = 13.f;
#else
    constexpr float CARD_RADIUS = 6.f;
#endif

    constexpr float LOG_X = CONTENT_X;
    constexpr float LOG_Y = CARD_BOTTOM;
    constexpr float LOG_WIDTH = CONTENT_WIDTH;
    constexpr float LOG_HEIGHT = CARD_HEIGHT;
    constexpr float LOG_HEADER_Y = 320.f;
    constexpr float SETTINGS_HEADER_Y = 330.f;
    constexpr float PAGE_TITLE_SCALE = 0.18f;
    constexpr float LOG_DIVIDER_Y = 302.f;
    constexpr float LOG_LINE_START_Y = 282.f;
    constexpr float LOG_LINE_STEP = 44.f;
    constexpr int LOG_LINE_COUNT = 5;

    constexpr float STAGE_NAME_Y = 308.f;
    constexpr float STAGE_META_Y = 274.f;

    constexpr float STAGE_TRACK_X = CONTENT_X + 20.f;
    constexpr float STAGE_TRACK_Y = 212.f;
    constexpr float STAGE_TRACK_WIDTH = CONTENT_WIDTH - 40.f;
    constexpr float STAGE_TRACK_HEIGHT = 36.f;
    constexpr float STAGE_TRACK_PADDING = 4.f;
    constexpr float STAGE_TRACK_GAP = 3.f;
    float stageSlotWidth() {
        int count = stageTotalCount();
        if (count < 1) { count = 1; }
        return (STAGE_TRACK_WIDTH - STAGE_TRACK_PADDING * 2.f
            - STAGE_TRACK_GAP * static_cast<float>(count - 1)) / static_cast<float>(count);
    }
    constexpr float STAGE_CELL_HEIGHT = 28.f;
    constexpr float STAGE_LABEL_Y = STAGE_TRACK_Y + STAGE_TRACK_HEIGHT * 0.5f;

    constexpr float STAGE_TIMING_ALL_Y = 172.f;
    constexpr float STAGE_TIMING_WAVE_Y = 132.f;
    constexpr float STAGE_TIMING_ORB_Y = 90.f;
    constexpr float STAGE_TIMING_DHT_Y = 46.f;
    constexpr float STAGE_HINT_Y = 6.f;
    constexpr float STAGE_BAR_X = CONTENT_X + 406.f;
    constexpr float STAGE_BAR_WIDTH = CONTENT_RIGHT - 22.f - STAGE_BAR_X;

    constexpr float TICK_BTN_W = 42.f;
    constexpr float TICK_BTN_H = 30.f;
    constexpr float TICK_BTN_X[4] = { CONTENT_X + 122.f, CONTENT_X + 168.f, CONTENT_X + 300.f, CONTENT_X + 346.f };
    constexpr float TICK_VALUE_X = CONTENT_X + 214.f;
    constexpr float TICK_VALUE_W = 80.f;
    constexpr float TICK_LABEL_MAX_WIDTH = 92.f;
    constexpr float ADVANTAGE_LABEL_WIDTH = 150.f;
    constexpr double ADVANTAGE_TICKS_PER_SECOND = 240.0;

    int advantageDisplayTicks() {
        int best = 0;
        if (state.isEnabled) {
            best = std::max(state.ticksAllModes, state.ticksWaveMode);
        }
        if (state.orbBufferEnabled) {
            best = std::max(best, state.orbBufferTicks);
        }
        for (int mode = 0; mode < MODE_TICK_COUNT; ++mode) {
            best = std::max(best, modeTicksAt(mode));
        }
        return std::clamp(best, 0, CUSTOM_TICKS_MAX);
    }

    constexpr float COPY_X = CONTENT_RIGHT - 20.f - 74.f;
    constexpr float COPY_Y = SETTINGS_HEADER_Y - 16.f;
    constexpr float COPY_WIDTH = 74.f;
    constexpr float COPY_HEIGHT = 32.f;

    constexpr float LOG_EXPAND_WIDTH = 86.f;
    constexpr float LOG_EXPAND_X = COPY_X - 10.f - LOG_EXPAND_WIDTH;
    constexpr float LOG_EXPAND_HEIGHT = COPY_HEIGHT;
    constexpr float SAFE_MODE_WIDTH = 150.f;
    constexpr float SAFE_MODE_HEIGHT = 42.f;
    constexpr float SAFE_MODE_X = LOG_EXPAND_X - 10.f - SAFE_MODE_WIDTH;
    constexpr float LOG_PANE_TOP = LOG_DIVIDER_Y - 8.f;
    constexpr float LOG_PANE_BOTTOM = CARD_BOTTOM + 6.f;

    constexpr int LOG_VIEW_LINE_COUNT = 12;
    constexpr float LOG_VIEW_LINE_STEP = 29.f;
    constexpr float LOG_VIEW_LINE_SCALE = 0.62f;
    constexpr float LOG_VIEW_CARD_X = 14.f;
    constexpr float LOG_VIEW_CARD_Y = DECK_BOTTOM + 14.f;
    constexpr float LOG_VIEW_CARD_WIDTH = DECK_WIDTH - 28.f;
    constexpr float LOG_VIEW_CARD_HEIGHT = DECK_VIEW_HEIGHT - 28.f;

    constexpr float DISMISS_X = CONTENT_RIGHT - 34.f;
    constexpr float DISMISS_Y = HEADER_Y - 17.f;
    constexpr float DISMISS_WIDTH = 34.f;
    constexpr float DISMISS_HEIGHT = 34.f;
    constexpr float HELP_W = 34.f;
    constexpr float HELP_X = DISMISS_X - 8.f - HELP_W;
    constexpr float HELP_Y = DISMISS_Y;
    constexpr float FOOT_Y = CARD_BOTTOM + 10.f;
    constexpr float FOOT_H = 30.f;
    constexpr float FOOT_GAP = 6.f;
    constexpr float FOOT_MINI_W = 44.f;
    constexpr float FOOT_CONF_W = 44.f;
    constexpr float LANG_W = TAB_ITEM_W - FOOT_MINI_W - FOOT_CONF_W - FOOT_GAP * 2.f;
    constexpr float LANG_X = TAB_ITEM_X + FOOT_MINI_W + FOOT_CONF_W + FOOT_GAP * 2.f;

    constexpr int THEME_ROW_COUNT = 2;
    constexpr int THEMES_PER_ROW = (THEME_COUNT + THEME_ROW_COUNT - 1) / THEME_ROW_COUNT;
    constexpr float SWATCH_PITCH = (CONTENT_WIDTH - 48.f) / static_cast<float>(THEMES_PER_ROW);
    constexpr float SWATCH_RADIUS = 12.f;
    constexpr float SWATCH_HIT = 32.f;
    constexpr float SWATCH_ROW_PITCH = 36.f;
    constexpr float SWATCH_X = CONTENT_X + CONTENT_WIDTH * 0.5f - static_cast<float>(THEMES_PER_ROW - 1) * SWATCH_PITCH * 0.5f;
    constexpr float SWATCH_Y = 278.f;
    constexpr float THEME_LABEL_Y = 308.f;
    constexpr float SETTINGS_DIVIDER_TOP = 218.f;
    constexpr float SETTINGS_DIVIDER_BOTTOM = 80.f;

    constexpr float CREDITS_CARD_WIDTH = 452.f;
    constexpr float CREDITS_CARD_HEIGHT = 262.f;
    constexpr float SOUND_CARD_WIDTH = 452.f;
    constexpr float SOUND_CARD_HEIGHT = 500.f;
    constexpr float SOUND_VOLUME_STEP = 0.05f;
    constexpr int SOUND_COLUMNS = 7;
    constexpr float SOUND_CELL_GAP = 6.f;
    constexpr float SOUND_CELL_PITCH = 32.f;
    constexpr float SOUND_CELL_H = 27.f;
    constexpr int SOUND_BAR_SLICES = 48;
    constexpr float SETTINGS_ROW_Y[2] = { 176.f, 116.f };
    constexpr float SETTINGS_NAME_SCALE = 0.40f;
    constexpr float SETTINGS_VALUE_SCALE = 0.40f;
    constexpr float SETTINGS_STEP_SCALE = 0.40f;
    constexpr float SETTINGS_CAPTION_SCALE = 0.26f;
    constexpr float SETTINGS_BUTTON_SCALE = 0.40f;
    constexpr int SETTINGS_CELL_COUNT = 4;
    constexpr float SETTINGS_CELL_GAP = 10.f;
    constexpr float SETTINGS_CELL_WIDTH = (CONTENT_WIDTH - 32.f - SETTINGS_CELL_GAP) * 0.5f;
    constexpr int SETTINGS_STEP_CELL_COUNT = 3;

    constexpr int MODE_ICON_COUNT = 8;
    constexpr float MODE_ICON_STEP = 32.f;
    constexpr float MODE_ICON_SIZE = 28.f;
    constexpr float MODE_ICON_X =
        CONTENT_X + (CONTENT_WIDTH - MODE_ICON_STEP * static_cast<float>(MODE_ICON_COUNT)) * 0.5f;
    constexpr float MODE_ICON_Y = 240.f;

    constexpr float CONFIG_BUTTON_Y = 56.f;
    constexpr float CONFIG_BUTTON_WIDTH = 120.f;
    constexpr float CONFIG_BUTTON_HEIGHT = 34.f;
    constexpr float CONFIG_BUTTON_X = CONTENT_X + 16.f;
    constexpr float CONFIG_BUTTON_GAP = 10.f;
    constexpr float CONFIG_EXPORT_X = CONFIG_BUTTON_X + CONFIG_BUTTON_WIDTH + CONFIG_BUTTON_GAP;

    constexpr int CHIP_COUNT = 3;
    constexpr float CHIP_WIDTH = 118.f;
    constexpr float CHIP_HEIGHT = 30.f;
    constexpr float CHIP_GAP = 3.f;
    constexpr float CHIP_Y = 22.f - DECK_EXTRA;
    constexpr float CHIP_X = CONTENT_X;
    constexpr float TERMINAL_Y = 22.f - DECK_EXTRA;
    constexpr float TERMINAL_WIDTH = 118.f;
    constexpr float TERMINAL_HEIGHT = 30.f;
    constexpr float TERMINAL_X = CONTENT_RIGHT - TERMINAL_WIDTH;

    ccColor4F color4(int red, int green, int blue, int alpha = 255) {
        return ccc4f(red / 255.f, green / 255.f, blue / 255.f, alpha / 255.f);
    }

    ccColor3B color3(int red, int green, int blue) {
        return ccc3(static_cast<GLubyte>(red), static_cast<GLubyte>(green), static_cast<GLubyte>(blue));
    }

    ccColor4F color4(ccColor3B color, int alpha = 255) {
        return ccc4f(color.r / 255.f, color.g / 255.f, color.b / 255.f, alpha / 255.f);
    }

    ccColor3B hexColor(int rgb) {
        return color3((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
    }

    bool jsonInt(std::string const& json, char const* key, int& out) {
        std::string needle = std::string("\"") + key + "\"";
        size_t pos = json.find(needle);
        if (pos == std::string::npos) {
            return false;
        }
        pos = json.find(':', pos + needle.size());
        if (pos == std::string::npos) {
            return false;
        }
        ++pos;
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n' || json[pos] == '\r')) {
            ++pos;
        }
        bool negative = false;
        if (pos < json.size() && (json[pos] == '-' || json[pos] == '+')) {
            negative = json[pos] == '-';
            ++pos;
        }
        if (pos >= json.size() || !std::isdigit(static_cast<unsigned char>(json[pos]))) {
            return false;
        }
        long long value = 0;
        while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos]))) {
            value = value * 10 + static_cast<long long>(json[pos] - '0');
            ++pos;
            if (value > 10000000) {
                break;
            }
        }
        out = static_cast<int>(negative ? -value : value);
        return true;
    }

    ccColor3B accentColor() {
        return getUIPrimaryColor();
    }

    float launcherOpacity() {
        if (!isMobileHost()) {
            return 1.f;
        }
        return std::clamp(static_cast<float>(Mod::get()->getSettingValue<double>("mobile-launcher-opacity")), 0.1f, 1.f);
    }

    float launcherSize() {
        if (!isMobileHost()) {
            return 1.f;
        }
        return std::clamp(static_cast<float>(Mod::get()->getSettingValue<double>("mobile-launcher-size")), 0.5f, 2.f);
    }

    bool launcherGlow() {
        if (potatoMode()) {
            return false;
        }
        if (!isMobileHost()) {
            return true;
        }
        return Mod::get()->getSettingValue<bool>("mobile-launcher-glow");
    }

    ccColor3B launcherColor() {
        return ccColor3B(229, 35, 43);
    }

    char const* floatToggleText() {
        return showFloatingLauncher() ? "button on" : "button off";
    }


    ccColor3B secondaryColor() {
        return getUISecondaryColor();
    }

    ccColor3B warningColor() {
        return color3(255, 176, 102);
    }

    ccColor3B blendTextColor(float factor) {
        ccColor3B base = getUITextColor();
        return color3(static_cast<int>(base.r * factor), static_cast<int>(base.g * factor), static_cast<int>(base.b * factor));
    }

    ccColor3B mixColor(ccColor3B from, ccColor3B to, float t) {
        t = std::clamp(t, 0.f, 1.f);
        auto blend = [t](unsigned char a, unsigned char b) {
            return static_cast<unsigned char>(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t);
        };
        return color3(blend(from.r, to.r), blend(from.g, to.g), blend(from.b, to.b));
    }

    ccColor3B softTextColor() {
        return blendTextColor(0.68f);
    }

    ccColor3B soundVolumeColor(float volume) {
        float const position = std::clamp(volume / SOUND_VOLUME_MAX, 0.f, 1.f);
        ccColor3B const yellow = color3(255, 214, 64);
        ccColor3B const red = color3(255, 58, 48);
        if (position <= 0.5f) {
            return mixColor(accentColor(), yellow, position * 2.f);
        }
        return mixColor(yellow, red, (position - 0.5f) * 2.f);
    }

    int soundVolumeAlpha(float volume) {
        float const level = std::clamp(volume, 0.f, 1.f);
        return static_cast<int>(std::lround(128.f + 127.f * level));
    }

    ccColor3B logTextColor() {
        return getUITextColor();
    }

    ccColor3B faintTextColor() {
        return blendTextColor(0.46f);
    }

    bool lightSurface() {
        ccColor3B surface = getUISurfaceColor();
        float const luminance = 0.299f * surface.r + 0.587f * surface.g + 0.114f * surface.b;
        return luminance > 145.f;
    }

    ccColor4F panelTint(int alpha) {
        return lightSurface() ? color4(0, 0, 0, alpha) : color4(255, 255, 255, alpha);
    }

    ccColor3B onSurfaceStrong() {
        return lightSurface() ? color3(24, 25, 30) : color3(244, 245, 250);
    }

    char const* displayFont() {
        static char const* font = geode::cocos::fileExistsInSearchPaths("afterdav-display.fnt"_spr) ? "afterdav-display.fnt"_spr : "bigFont.fnt";
        return font;
    }

    char const* bodyFont() {
        static char const* font = geode::cocos::fileExistsInSearchPaths("afterdav-body.fnt"_spr) ? "afterdav-body.fnt"_spr : "bigFont.fnt";
        return font;
    }

    bool uiSpanish() {
        return Mod::get()->getSettingValue<std::string>("ui-language") == "es";
    }

    void showShadowWarning() {
        bool const es = uiSpanish();
        FLAlertLayer::create(
            es ? "advertencia" : "warning",
            es ? "shadow mode deja solo el layout del nivel: obstáculos negros puros sobre fondo blanco, sin decoración.\nesto podría no estar permitido: pasarte niveles con esta opción activada no está permitido.\nsi lo haces, esas son tus consecuencias."
               : "shadow mode keeps only the layout of the level: pure black obstacles on a white background, with no decoration.\nthis may not be allowed: beating levels with this option on is not allowed.\nif you do it, those are your consequences.",
            es ? "entendido" : "ok i understand")->show();
    }


    std::string tr2(char const* en, char const* es) {
        return uiSpanish() ? std::string(es) : std::string(en);
    }

    std::string loc(std::string const& text) {
        if (text.empty() || !uiSpanish()) {
            return text;
        }
        static std::unordered_map<std::string, std::string> const tableES = {
            {"0 events", "0 eventos"}, {"events", "eventos"}, {"event", "evento"},
            {"activity log", "registro de actividad"}, {"all auto", "todo auto"}, {"all modes", "todos los modos"},
            {"appearance", "apariencia"}, {"assist off", "asistencia apagada"},
            {"buffer off", "buffer apagado"}, {"buffer on", "buffer activo"}, {"button look", "estilo de botón"},
            {"click sound off", "sonido de clic apagado"}, {"click sound on", "sonido de clic activo"},
            {"release sound off", "sonido al soltar apagado"}, {"release sound on", "sonido al soltar activo"},
            {"clipboard is empty", "el portapapeles está vacío"}, {"clipboard is not a config", "el portapapeles no tiene una configuración"},
            {"console", "consola"}, {"control panel", "panel de control"}, {"copied", "copiado"}, {"copy", "copiar"},
            {"credits", "créditos"}, {"custom click sounds", "sonidos de clic"}, {"custom stage limit reached", "límite de etapas personalizadas"},
            {"custom stages", "etapas personalizadas"}, {"cycle stages", "cambiar etapa"}, {"done", "listo"}, {"down", "abajo"},
            {"drag or scroll to move - tap the list to jump back to latest", "arrastra o desplaza para moverte - toca la lista para volver al final"},
            {"every mode follows the stage again", "todos los modos siguen la etapa otra vez"}, {"expand", "ampliar"},
            {"export", "exportar"}, {"export failed", "error al exportar"}, {"exported to clipboard", "exportado al portapapeles"},
            {"failed", "falló"}, {"font", "texto"}, {"glass", "cristal"}, {"glow", "brillo"}, {"go straight", "ir recto"},
            {"hold per click", "duración por clic"}, {"idle", "en espera"}, {"import", "importar"},
            {"key capture cancelled", "captura de tecla cancelada"}, {"key tap", "tocar tecla"}, {"key unbound", "tecla sin asignar"},
            {"level", "nivel"}, {"log", "registro"}, {"match speed", "igualar velocidad"}, {"modes", "modos"}, {"versions", "versiones"}, {"next", "siguiente"},
            {"no known keys found", "no se encontraron teclas"}, {"off", "no"}, {"on", "sí"}, {"orb buffer", "orb buffer"},
            {"panel", "panel"}, {"path", "ruta"}, {"player 1 click", "clic jugador 1"}, {"player 2 click", "clic jugador 2"},
            {"previous stage", "etapa anterior"}, {"quick start", "inicio rápido"},
            {"raw input / stage disabled", "entrada directa / etapa desactivada"}, {"raw input, nothing is buffered", "entrada directa, sin buffer"},
            {"remove", "quitar"}, {"settings", "ajustes"}, {"skip", "saltar"}, {"sounds", "sonidos"},
            {"spam assist", "asistente de spam"}, {"stage", "etapa"}, {"human tremble", "temblor humano"}, {"extra safe", "extra seguro"}, {"look ahead", "mirar adelante"}, {"tremble", "temblor"},
            {"reaction jitter", "variación de reacción"}, {"human shake", "movimiento humano"}, {"look further", "ver más lejos"}, {"fast start", "inicio rápido"}, {"starts at", "se activa a"}, {"sees ahead", "cuánto anticipa"}, {"shake amount", "cuánto tiembla"}, {"shake delay", "retraso humano"}, {"wall space", "espacio con paredes"}, {"wall distance", "distancia a paredes"}, {"close", "cerca"}, {"normal", "normal"}, {"far", "lejos"},
            {"path assist - new in 5.0", "path assist - nuevo en 5.0"},
            {"tap a mode to turn it on or off, -10 - + +10 set its max cps", "toca un modo para activarlo o apagarlo, -10 - + +10 cambian sus cps máximos"}, {"style", "estilo"}, {"theme", "tema"},
            {"tap + custom to make an editable copy of this stage", "toca + custom para crear una copia editable de esta etapa"},
            {"tap a mode to turn it on or off, - / + sets its cps", "toca un modo para activarlo o apagarlo, - / + cambia sus cps"},
            {"tap a mode to turn it on or off, -10 - + +10 set its cps", "toca un modo para activarlo o apagarlo, -10 - + +10 cambian sus cps"},
            {"tap a sound to hear it and pick it", "toca un sonido para oírlo y elegirlo"},
            {"tap a stage above to apply it", "toca una etapa arriba para aplicarla"},
            {"ticks per mode", "ticks por modo"}, {"toggle click sound", "activar sonido de clic"},
            {"top row -5 / +5, bottom row - / +, tap the tile for auto", "arriba -5 / +5, abajo - / +, toca el recuadro para auto"},
            {"trigger cps", "cps de activación"}, {"unbound", "sin asignar"}, {"unknown", "desconocido"}, {"up", "arriba"},
            {"version check", "versión"}, {"volume", "volumen"}, {"waiting for key press...", "esperando una tecla..."},
            {"waiting for key press...  esc cancels, backspace clears", "esperando una tecla...  esc cancela, retroceso borra"},
            {"waiting for your spam", "esperando tu spam"}, {"wave angle", "ángulo del wave"}, {"wave path", "ruta del wave"},
            {"85 clicks for every device, press and release, volume up to 200%", "85 clics para cualquier dispositivo, al presionar y soltar, volumen hasta 200%"},
            {"mobile - 20 sounds", "móvil - 20 sonidos"}, {"pc - 20 sounds", "pc - 20 sonidos"},
            {"help", "ayuda"}, {"about this panel", "acerca de este panel"}, {"tap to open help", "toca para abrir ayuda"},
            {"AfterDav - who put it together", "AfterDav - quiénes lo hicieron"},
            {"original creator - built the mod", "creador original - hizo el mod"},
            {"modified version - changed limits and more", "versión modificada - límites y más"},
            {"Helper - gives good ideas", "Ayudante - da buenas ideas"},
            {"baller.w21 - mobile support and a ton of stuff", "baller.w21 - soporte móvil y muchísimo más"},
            {"nyxx6_1 - a ton of ideas", "nyxx6_1 - un montón de ideas"},
            {"the liquid glass style - port of the community fork", "el estilo liquid glass - port del fork de la comunidad"},
            {"helping", "ayudando"}, {"host os", "sistema"}, {"drop", "gota"},
            {"preferences", "preferencias"}, {"look", "aspecto"}, {"colors", "colores"}, {"keys", "teclas"}, {"stages", "etapas"},
            {"system", "sistema"}, {"classic", "clásico"}, {"glass", "cristal"}, {"glow", "brillo"},
            {"interface sounds", "sonidos de interfaz"}, {"panel scale", "tamaño del panel"}, {"font scale", "tamaño del texto"},
            {"performance protection", "protección de rendimiento"}, {"terminal", "terminal"},
            {"check for updates", "buscar actualizaciones"}, {"release sound", "sonido al soltar"},
            {"click sound", "sonido de clic"}, {"pulse", "pulso"}, {"deep pulse", "pulso hondo"}, {"crisp pulse", "pulso nítido"}, {"soft pulse", "pulso suave"}, {"wood pulse", "pulso madera"}, {"floating button", "botón flotante"}, {"cycle stages", "cambiar etapa"},
            {"press a key...", "pulsa una tecla..."},
            {"tap a row, then press a key. esc cancels, backspace clears", "toca una fila y pulsa una tecla. esc cancela, retroceso borra"},
            {"tap a color to apply it", "toca un color para aplicarlo"},
            {"safe mode", "modo seguro"}, {"safe mode on", "modo seguro activo"}, {"safe mode off", "modo seguro apagado"},
            {"potato", "patata"}, {"copy diagnostics", "copiar diagnóstico"}, {"diagnostics", "diagnóstico"},
            {"diagnostics copied", "diagnóstico copiado"}, {"diagnostics failed", "error al copiar"},
            {"blurry", "borroso"}, {"pixelated", "pixelado"}, {"mixed", "mixto"}, {"resolution", "resolución"},
            {"msaa 4x on", "msaa 4x activo"}, {"msaa 4x off", "msaa 4x apagado"}, {"msaa 4x n/a", "msaa 4x no disponible"},
            {"full resolution", "resolución completa"},
            {"pick a render mode, set the resolution with - / + or tap a preset", "elige un modo de render, ajusta la resolución con - / + o toca un preset"},
        };
        auto it = tableES.find(text);
        if (it != tableES.end()) return it->second;

        static std::pair<char const*, char const*> const prefixes[] = {
            {"key ", "tecla "}, {"stage: ", "etapa: "}, {"custom ", "personalizada "}, {"spamming ", "spam a "},
            {"you ", "tú "}, {"imported ", "importados "}, {"floating button glass ", "cristal del botón flotante "},
        };
        for (auto const& [from, to] : prefixes) {
            size_t const length = std::char_traits<char>::length(from);
            if (text.compare(0, length, from) == 0) {
                std::string out = std::string(to) + text.substr(length);
                size_t const values = out.rfind(" values");
                if (values != std::string::npos && values + 7 == out.size()) {
                    out.replace(values, 7, " valores");
                }
                return out;
            }
        }
        return text;
    }

    template <class L>
    void locSet(L* label, char const* text) {
        auto const next = loc(text ? text : "");
        auto const current = label->getString();
        if (std::string_view(current) != next) {
            label->setString(next.c_str());
        }
    }

    template <class L>
    void locSet(L* label, std::string const& text) {
        auto const next = loc(text);
        auto const current = label->getString();
        if (std::string_view(current) != next) {
            label->setString(next.c_str());
        }
    }

    void showTabHelp(int tab) {
        bool const es = uiSpanish();
        char const* titles[2][8] = {
            { "log", "stage", "settings", "modes", "spam assist", "fps", "versions", "path assist" },
            { "registro", "etapa", "ajustes", "modos", "asistente de spam", "fps", "versiones", "path assist" },
        };
        char const* bodies[2][8] = {
            {
                "A live feed of everything AfterDav does: stage changes, saved clicks, predictions and update checks.\nCOPY puts the log on your clipboard.\nEXPAND opens a bigger log view you can scroll.\nSAFE MODE keeps the levels you pass from counting as completed.\nTERMINAL opens the log in its own window (PC only).",
                "A stage is how many ticks AfterDav may hold a click back to fix it. 4 ticks is one frame at 60 fps.\nHigher stages fix earlier clicks but cost more performance.\nThe last stage (raw) turns the assist off and sends your clicks untouched.\n+ custom copies the selected stage so you can edit its delay, up to 4 custom stages.",
                "Theme: 46 colors for the whole panel, red is the default.\nGlow, style (glass, classic or potato), panel size and font size.\nSounds picks your click sound. Click sound, button look and button on/off are in the top row.\nExport copies your setup as text, import loads it back.\nTutorial replays the quick tour. Diagnostics copies version, device, settings and the last log lines for a bug report.\nCredits shows who made the mod.",
                "Ticks per mode lets each vehicle (cube, ship, ball, ufo, wave, robot, spider, swing) use its own delay instead of the stage one.\nAuto means that mode follows the stage.\nTop row -5 / +5, bottom row - / +, tap a tile to go back to auto.",
                "Hold your spam and the mod clicks for you at a steady, even rate. Stop and you get the button back.\nTrigger cps: how fast you must spam to start it (3 to 50).\nQuick start: takes over after 2 clicks instead of 3.\nGo straight: ship, wave, ufo and swing keep their height.\nMatch speed: copies your own spam speed.\nEach mode tile turns it on or off and sets its cps.",
                "<cy>RESOLUTION</c>\n\nDraws the whole game at a lower resolution to gain fps, then stretches it to your screen. The panel stays sharp.\n\nResolution goes from 100% (normal) down to 20%. Use - / + or tap a preset.\n\nBlurry smooths the stretched image. Pixelated keeps hard square pixels. Mixed blends both looks.\n\nMSAA 4x smooths jagged edges (Windows only).\n\nBelow the controls you can see how many pixels the game is really drawing.\n\nThe buttons at the bottom switch between the resolution, simple mode, bismuth, boost and extra pages.\n\n<cy>SIMPLE MODE</c>\n\nThe big button turns it on or off. Then pick what to remove: player, effect and level particles, icon trail, fade trail, rings, impacts, spawn effect, the wave trail and more. Each option works alone or together.\n\nBetter culling skips drawing particles outside the screen. The wave trail stays visible unless you hide it. ALL BUT WAVE picks everything except the wave, NONE clears every option.\n\n<cr>SHADOW MODE</c> is the last button of this page. It is off by default. It turns the level into a real layout: decorations are hidden, every block and hazard is built in black over a white background and the wave trail stays visible. It is not a filter drawn on top, so it does not add lag. Beating levels with it on is not allowed, and the game warns you when you turn it on.\n\n<cy>BISMUTH</c>\n\nHeavy level fps module. It is off by default and every option can be turned on or off on its own.\n\n<cg>Draw divide:</c> the game logic and your input run on every turn but only 1 of every N frames is really drawn. The - / + buttons pick N (2x to 24x). The frames in between cost almost nothing. On phones the reused frames keep their GPU state cached and tolerate faster camera and icon movement, and the auto ratio climbs faster up to 24x.\n\n<cg>Only when slow:</c> divides only while the game is under its target fps and picks the ratio by itself.\n\n<cg>Unlock fps:</c> removes the frame limit while bismuth is on. It can heat the device.\n\n<cg>Trim effects:</c> thins the particles and updates trails and the progress bar less often. It never changes the resolution.\n\n<cg>Hard culling:</c> pauses the particles outside and near the screen.\n\n<cg>Sharp player:</c> draws the player area in full on the frames in between.\n\n<cg>Remove duplicates:</c> when a level starts, identical stacked blocks, hazards and decorations are reduced to one, and decorations of the same kind that are almost on top of each other are thinned by about half (more when very crowded), keeping the biggest ones. Obstacles, triggers, orbs, portals and grouped objects are never touched, except exact copies.\n\n<cg>No glow:</c> turns off the glow of every object when a level starts. It saves a lot of drawing in decorated levels.\n\n<cg>Auto ratio:</c> picks the draw divide ratio by itself from how long drawing takes compared to the game logic. On phones it measures a full frame against a reused frame and moves the ratio by itself.\n\n<cg>Thin particles:</c> cuts the particle emission to half while bismuth is on.\n\n<cg>Freeze far particles:</c> pauses the particles that are far outside the screen until they come back.\n\n<cg>Aggressive mode:</c> when a level starts or restarts it hides up to 80% of the redundant decoration without collision, even grouped or animated, and stops the processing of the hidden objects. The gear next to it sets the strength, ignoring groups, animated decoration, nearby objects of different groups and the processing stop. Obstacles, hitboxes, triggers, orbs, portals and physics are never touched.\n\n<cg>Light:</c> stops the idle animations of keys, mini coins, pickups and portals, hides pickups the moment you collect them, removes the portal entry rings and draws only one of each group of equal portals or stacked pickups. Hitboxes, activation and counters stay the same. Secret and user coins are not touched.\\n\\n<cg>Aggressive VSync:</c> independent from bismuth, with its own switch next to the bismuth switch. It keeps the swap interval locked to the screen refresh and removes the game frame cap, so every refresh of your screen (60, 90, 120 Hz or whatever it supports) shows a new frame. It does not unlock fps and while it is on it takes over from Unlock fps. If the driver ignores vsync it falls back to the screen refresh. It can add a little latency.\n\n<cg>Free textures:</c> frees textures nobody uses when you leave a level. Saves memory on phones.\n\n<cg>Steady ratio:</c> auto ratio moves one step at a time and only after the game stayed slow for a while, so frame time stops jumping.\n\n<cg>Recheck:</c> how often the hidden objects are checked again: every 1, 2 or 4 frames.\n\n<cg>Fast reset:</c> off by default. On restart it only re-hides the discarded objects near the player and finishes the rest as the player gets close, instead of walking every discarded object. It also stops pausing the schedulers again on every restart. Helps heavy levels with many discarded objects. These options live behind the gear, next to aggressive mode.\n\nRESET puts every bismuth option back to its default.\n\n<cy>BOOST</c>\n\n<cg>Frame extrapolation:</c> skips drawing some frames and shows the last one moved with the camera. RATIO says how many frames share one real frame and AUTO does it only when the game is slow.\n\n<cg>Dynamic res:</c> lowers the resolution by itself under load and raises it back. The resolution of the first page is its maximum and FLOOR its minimum.\n\n<cg>Particle budget:</c> draws only LIMIT particle systems per frame and skips the ones far outside the screen.\n\n<cg>Auto lite:</c> hides particles, trails, rings, impacts and spawn effects while the game is slow and brings them back after. The wave trail is never touched.\n\n<cy>UNLOCK FPS</c>\n\nRemoves the frame limit of the game on PC, Mac, Android and iOS and turns vsync off where the system allows it. On iOS the limit is your screen refresh rate. The gear opens the limits: 60, 120, 144, 240, 360, no limit or extreme. Below them the lock box accepts any limit from 10 to 99999: type it and it applies when you stop typing. Extreme forces the highest possible rate and can heat the device and drain the battery, so it asks you to tap it twice.",
                "Opens the list of versions so you can update or go back to an older one.",
                "PATH ASSIST: the mod steers while you spam, in wave, ship, ufo and swing.\nPAGE 1: path assist on/off. Human shake: moves like a person. Look further: plans ahead more. Fast start: 2 clicks. Starts at: cps that activates it. Sees ahead: reaction distance. Shake amount and delay. Wall space. Modes and max cps.\nPAGE 2: Portals: keeps helping after portals. Stay level: avoids drifting up or down. Light mode: more fps. See orbs: avoids deadly orbs. Wave and ship sight: how far it looks. Extra gap: more room from spikes. Level range: allowed drift. Work per frame: more is precise, less gives fps. Tight spots: extra moves in narrow places.\nPAGE 3: Portal start: helps right at the portal if you were clicking. Preload: less stutter. Max precision: never skips planning. Never give up. React early. Portal clicks and wait. Retry after. Turn pause.\nTap the bottom box to change page.",
            },
            {
                "Registro en vivo de todo lo que hace AfterDav: cambios de etapa, clics guardados, predicciones y búsqueda de actualizaciones.\nCOPIAR pasa el registro al portapapeles.\nAMPLIAR abre una vista más grande con desplazamiento.\nSAFE MODE evita que los niveles que pases cuenten como completados.\nTERMINAL abre el registro en su propia ventana (solo PC).",
                "Una etapa es cuántos ticks puede retener AfterDav un clic para corregirlo. 4 ticks es un frame a 60 fps.\nLas etapas altas corrigen clics más adelantados pero gastan más rendimiento.\nLa última etapa (raw) apaga la asistencia y manda tus clics sin tocar.\n+ custom copia la etapa elegida para que edites su retraso, hasta 4 etapas personalizadas.",
                "Tema: 46 colores para todo el panel, el rojo es el de fábrica.\nBrillo, estilo (cristal, clásico o patata), tamaño del panel y del texto.\nSonidos elige el sonido de tu clic. El sonido de clic, el estilo del botón y el botón flotante están en la fila de arriba.\nExportar copia tu configuración como texto, importar la carga de nuevo.\nTutorial repite el recorrido rápido. Diagnóstico copia versión, dispositivo, ajustes y las últimas líneas del registro para reportar un fallo.\nCréditos muestra quién hizo el mod.",
                "Ticks por modo deja que cada vehículo (cube, nave, ball, ufo, wave, robot, spider, swing) use su propio retraso en vez del de la etapa.\nAuto significa que ese modo sigue la etapa.\nFila de arriba -5 / +5, abajo - / +, toca un recuadro para volver a auto.",
                "Mantén tu spam y el mod clickea por ti a un ritmo constante y parejo. Cuando paras, recuperas el botón.\nCps de activación: qué tan rápido debes spamear para que empiece (3 a 50).\nInicio rápido: toma el control tras 2 clics en vez de 3.\nIr recto: nave, wave, ufo y swing mantienen su altura.\nIgualar velocidad: copia tu propia velocidad de spam.\nCada recuadro de modo lo activa o apaga y fija sus cps.",
                "<cy>RESOLUCIÓN</c>\n\nDibuja todo el juego a menor resolución para ganar fps y lo estira a tu pantalla. El panel se ve nítido igual.\n\nLa resolución va de 100% (normal) a 20%. Usa - / + o toca un preset.\n\nBorroso suaviza la imagen estirada. Pixelado deja píxeles cuadrados duros. Mixto combina ambos looks.\n\nMSAA 4x suaviza los bordes dentados (solo Windows).\n\nDebajo de los controles ves cuántos píxeles dibuja realmente el juego.\n\nLos botones de abajo cambian entre las páginas de resolución, modo simple, bismuth, boost y extra.\n\n<cy>MODO SIMPLE</c>\n\nEl botón grande lo activa o apaga. Luego elige qué quitar: partículas del jugador, de efectos y del nivel, trail del icono, trail fade, anillos, impactos, efecto de spawn, el trail del wave y más. Cada opción funciona sola o junto a otras.\n\nMejor culling evita dibujar partículas fuera de la pantalla. El trail del wave se queda visible salvo que lo ocultes. TODO MENOS WAVE elige todo menos el wave, NINGUNO limpia todas las opciones.\n\n<cr>SHADOW MODE</c> es el último botón de esta página. Viene apagado por defecto. Convierte el nivel en un layout real: las decoraciones se ocultan, cada bloque y pincho se construye en negro sobre un fondo blanco y el trail del wave se sigue viendo. No es un filtro dibujado encima, así que no mete lag. Pasarse niveles con él activado no está permitido, y el juego te avisa al activarlo.\n\n<cy>BISMUTH</c>\n\nMódulo de fps para niveles pesados. Viene apagado por defecto y cada opción se activa o apaga por separado.\n\n<cg>Draw divide:</c> la lógica del juego y tus clics corren en cada vuelta pero solo 1 de cada N frames se dibuja de verdad. Los botones - / + eligen N (de 2x a 24x). Los frames intermedios casi no cuestan. En celular los frames reutilizados guardan su estado de GPU y toleran más movimiento de cámara e icono, y el ratio auto sube más rápido hasta 24x.\n\n<cg>Solo si hay lag:</c> divide solo mientras el juego va por debajo de sus fps objetivo y elige el ratio solo.\n\n<cg>Desbloquear fps:</c> quita el límite de fps mientras bismuth está activo. Puede calentar el equipo.\n\n<cg>Recorte de efectos:</c> adelgaza las partículas y actualiza los trails y la barra de progreso menos seguido. Nunca cambia la resolución.\n\n<cg>Culling agresivo:</c> pausa las partículas fuera y cerca de la pantalla.\n\n<cg>Jugador nítido:</c> dibuja completa el área del jugador en los frames intermedios.\n\n<cg>Quitar duplicados:</c> al empezar el nivel, los bloques, pinchos y decoraciones idénticos apilados se reducen a uno, y las decoraciones del mismo tipo casi superpuestas se reducen a la mitad (más si hay mucha concentración), conservando las más grandes. Los obstáculos, triggers, orbes, portales y objetos con grupos nunca se tocan, salvo copias exactas.\n\n<cg>Sin glow:</c> apaga el brillo de todos los objetos al empezar el nivel. Ahorra mucho dibujo en niveles decorados.\n\n<cg>Ratio auto:</c> elige solo el ratio de draw divide según lo que tarda el dibujo comparado con la lógica del juego. En celular mide un frame completo contra uno reutilizado y mueve el ratio solo.\n\n<cg>Partículas finas:</c> reduce a la mitad la emisión de partículas mientras bismuth está activo.\n\n<cg>Congelar partículas lejanas:</c> pausa las partículas que están muy fuera de la pantalla hasta que vuelven.\n\n<cg>Modo agresivo:</c> al empezar o reiniciar el nivel oculta hasta el 80% de la decoración redundante sin colisión, incluso con grupos o animada, y detiene el procesamiento de los objetos ocultos. La tuerca al lado ajusta la fuerza, ignorar grupos, decoración animada, objetos cercanos de distintos grupos y la detención del proceso. Obstáculos, hitboxes, triggers, orbes, portales y físicas nunca se tocan.\n\n<cg>Light:</c> detiene las animaciones de llaves, mini coins, piezas y portales, oculta lo que recoges al instante, quita los anillos de entrada de los portales y dibuja solo uno de cada grupo de portales iguales o piezas apiladas. Hitboxes, activación y contadores no cambian. Las monedas secretas y de usuario no se tocan.\\n\\n<cg>VSync agresivo:</c> independiente de bismuth, con su propio interruptor junto al de bismuth. Mantiene el intervalo de intercambio fijo a la frecuencia de la pantalla y quita el límite de fps del juego, así que cada refresco de tu pantalla (60, 90, 120 Hz o lo que soporte) muestra un frame nuevo. No desbloquea fps y mientras está activo reemplaza a Desbloquear fps. Si el driver ignora el vsync vuelve a la frecuencia de la pantalla. Puede añadir algo de latencia.\n\n<cg>Liberar texturas:</c> libera las texturas que nadie usa al salir de un nivel. Ahorra memoria en celular.\n\n<cg>Ratio estable:</c> el ratio auto se mueve de a un paso y solo después de que el juego siga lento un rato, para que el tiempo de frame no salte.\n\n<cg>Revisar:</c> cada cuánto se revisan los objetos ocultos: cada 1, 2 o 4 frames.\n\n<cg>Reinicio rápido:</c> viene apagado. Al reiniciar solo vuelve a ocultar los objetos descartados cerca del jugador y completa el resto cuando el jugador se acerca, en vez de recorrer todos. Además deja de pausar los schedulers de nuevo en cada reinicio. Ayuda en niveles pesados con muchos objetos descartados. Estas opciones están tras la tuerca, junto al modo agresivo.\n\nRESTABLECER devuelve cada opción de bismuth a su valor por defecto.\n\n<cy>BOOST</c>\n\n<cg>Extrapolación de frames:</c> omite dibujar algunos frames y muestra el último movido con la cámara. RATIO dice cuántos frames comparten un frame real y AUTO lo hace solo cuando el juego va lento.\n\n<cg>Res dinámica:</c> baja la resolución sola bajo carga y la sube de nuevo. La resolución de la primera página es su máximo y MÍNIMO su piso.\n\n<cg>Límite de partículas:</c> dibuja solo TOPE sistemas por frame y omite los que están lejos de la pantalla.\n\n<cg>Auto lite:</c> oculta partículas, trails, anillos, impactos y efectos de spawn mientras el juego va lento y los devuelve después. El trail del wave nunca se toca.\n\n<cy>DESBLOQUEAR FPS</c>\n\nQuita el límite de fps del juego en PC, Mac, Android e iOS y apaga el vsync donde el sistema lo permite. En iOS el tope es la frecuencia de tu pantalla. El engranaje abre los límites: 60, 120, 144, 240, 360, sin límite o extremo. Debajo hay una caja de bloqueo que acepta cualquier límite de 10 a 99999: escríbelo y se aplica cuando dejas de escribir. Extremo fuerza el máximo posible y puede calentar el equipo y gastar batería, por eso pide tocarlo dos veces.",
                "Abre la lista de versiones para actualizar o volver a una anterior.",
                "PATH ASSIST: el mod dirige mientras spameas, en wave, nave, ufo y swing.\nPÁGINA 1: activar o apagar. Movimiento humano: se mueve como persona. Ver más lejos: anticipa más. Inicio rápido: 2 clics. Se activa a: cps que lo encienden. Anticipación: con cuánto adelanto reacciona. Cuánto y cuándo tiembla. Distancia a paredes. Modos y cps máximos.\nPÁGINA 2: Portales: sigue ayudando tras un portal. Mantener nivel: evita subir o bajar de más. Modo ligero: más fps. Ver orbes: evita orbes mortales. Alcance wave y nave: cuánto mira. Espacio extra: más lejos de pinchos. Margen de nivel: desvío permitido. Cálculo por frame: más precisa, menos da fps. Pasillos estrechos: movimientos extra.\nPÁGINA 3: Inicio en portal: ayuda al entrar si venías clickeando. Precargar: menos tirón. Máx. precisión: nunca salta cálculos. No rendirse. Girar antes. Clics y espera de portal. Reintento. Pausa al girar.\nToca el cuadro de abajo para cambiar de página.",
            },
        };
        int const index = std::clamp(tab, 0, 7);
        std::string const title = titles[es ? 1 : 0][index];
        std::string const body = bodies[es ? 1 : 0][index];
        FLAlertLayer::create(nullptr, title.c_str(), body.c_str(), es ? "Entendido" : "Got it", nullptr, 400.f, true, 240.f, 1.f)->show();
    }

    CCLabelBMFont* makeLabel(std::string const& text, bool isDisplay, float scale, ccColor3B color) {
        auto* label = CCLabelBMFont::create(loc(text).c_str(), isDisplay ? displayFont() : bodyFont());
        if (!label) {
            label = CCLabelBMFont::create(loc(text).c_str(), "bigFont.fnt");
        }
        if (!label) {
            return nullptr;
        }
        label->setScale(scale * getUIFontScale());
        label->setColor(color);
        if (auto* texture = label->getTexture()) {
            texture->setAntiAliasTexParameters();
        }
        return label;
    }

    CCDrawNode* makeDrawNode() {
        auto* node = CCDrawNode::create();
        if (node) {
            node->setBlendFunc({ GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA });
        }
        return node;
    }

    class ThemedLogo : public CCSprite {
    public:
        static ThemedLogo* create() {
            auto* node = new ThemedLogo();
            if (node && node->init()) {
                node->autorelease();
                return node;
            }
            CC_SAFE_DELETE(node);
            return nullptr;
        }

        bool init() override {
            if (!CCSprite::initWithFile("afterdav-logo-base.png"_spr)) {
                return false;
            }
            m_detail = CCSprite::create("afterdav-logo-detail.png"_spr);
            if (m_detail) {
                m_detail->setAnchorPoint(CCPoint(0.f, 0.f));
                m_detail->setPosition(CCPoint(0.f, 0.f));
                this->addChild(m_detail, 1);
            }
            return true;
        }

        void setOverrideColor(ccColor3B color) {
            m_override = color;
            m_hasOverride = true;
        }

        void draw() override {
            setColor(m_hasOverride ? m_override : getUIPrimaryColor());
            if (m_detail) {
                m_detail->setOpacity(getOpacity());
                m_detail->setBlendFunc(getBlendFunc());
            }
            CCSprite::draw();
        }

    private:
        CCSprite* m_detail = nullptr;
        ccColor3B m_override = ccColor3B(255, 255, 255);
        bool m_hasOverride = false;
    };

    CCSprite* makeLogoMark(float size, ccColor3B const* overrideColor = nullptr) {
        CCSprite* sprite = ThemedLogo::create();
        if (!sprite) {
            sprite = CCSprite::create("afterdav-logo.png"_spr);
        }
        if (!sprite) {
            return nullptr;
        }
        if (overrideColor) {
            if (auto* themed = typeinfo_cast<ThemedLogo*>(sprite)) {
                themed->setOverrideColor(*overrideColor);
            }
        }
        auto content = sprite->getContentSize();
        float longestSide = std::max(content.width, content.height);
        if (longestSide > 0.f) {
            sprite->setScale(size / longestSide);
        }
        return sprite;
    }

    CCNode* makeGlowingLogo(float size, float opacity = 1.f, ccColor3B const* tint = nullptr, bool withGlow = true) {
        auto* node = CCNode::create();
        node->setContentSize(CCSize(size, size));
        node->setAnchorPoint(CCPoint(0.5f, 0.5f));
        ccColor3B const glowColor = tint ? *tint : getUIPrimaryColor();
        if (auto* glow = withGlow ? makeDrawNode() : nullptr) {
            for (int ring = 4; ring >= 1; --ring) {
                float const spread = size * 0.06f * static_cast<float>(ring);
                int const alpha = static_cast<int>((8 + (4 - ring) * 5) * opacity);
                glow->drawCircle(
                    CCPoint(size * 0.5f, size * 0.5f),
                    size * 0.5f + spread,
                    color4(glowColor, alpha),
                    0.f,
                    color4(0, 0, 0, 0),
                    40
                );
            }
            node->addChild(glow, 0);
        }
        if (auto* sprite = makeLogoMark(size, tint)) {
            sprite->setPosition(CCPoint(size * 0.5f, size * 0.5f));
            sprite->setOpacity(static_cast<GLubyte>(255.f * opacity));
            node->addChild(sprite, 1);
        }
        return node;
    }

    CCNode* makeBrandWordmark(std::string const& text, float scale) {
        auto* root = CCNode::create();
        ccColor3B const from = getUIPrimaryColor();
        ccColor3B const to = getUISecondaryColor();
        ccColor3B const surface = getUISurfaceColor();
        float const surfaceLuma = 0.299f * surface.r + 0.587f * surface.g + 0.114f * surface.b;
        float cursor = 0.f;
        int const count = static_cast<int>(text.size());
        for (int index = 0; index < count; ++index) {
            float const t = count > 1 ? static_cast<float>(index) / static_cast<float>(count - 1) : 0.f;
            ccColor3B letter = mixColor(from, to, t);
            float const letterLuma = 0.299f * letter.r + 0.587f * letter.g + 0.114f * letter.b;
            if (std::abs(letterLuma - surfaceLuma) < 60.f) {
                letter = mixColor(letter, onSurfaceStrong(), 0.6f);
            }
            std::string const glyph(1, text[static_cast<size_t>(index)]);
            auto* main = makeLabel(glyph, true, scale, letter);
            if (!main) {
                continue;
            }
            float const width = main->getContentSize().width * main->getScale();
            float const centerX = cursor + width * 0.5f;
            main->setAnchorPoint(CCPoint(0.5f, 0.5f));
            main->setPosition(CCPoint(centerX, 0.f));
            if (auto* wideGlow = makeLabel(glyph, true, scale * 1.18f, accentColor())) {
                wideGlow->setAnchorPoint(CCPoint(0.5f, 0.5f));
                wideGlow->setPosition(CCPoint(centerX, 0.f));
                wideGlow->setOpacity(26);
                root->addChild(wideGlow, 0);
            }
            if (auto* nearGlow = makeLabel(glyph, true, scale * 1.08f, accentColor())) {
                nearGlow->setAnchorPoint(CCPoint(0.5f, 0.5f));
                nearGlow->setPosition(CCPoint(centerX, 0.f));
                nearGlow->setOpacity(64);
                root->addChild(nearGlow, 1);
            }
            root->addChild(main, 2);
            cursor += width;
        }
        return root;
    }

    bool g_keepRound = false;

    void drawCurvedRectFlat(CCDrawNode* node, CCRect const& rect, float radius, ccColor4F fill, ccColor4F border, float borderWidth) {
        if (!node || rect.size.width <= 0.f || rect.size.height <= 0.f) {
            return;
        }
        if (!g_keepRound) {
            float const half = std::min(rect.size.width, rect.size.height) * 0.5f;
            if (half > 6.f) {
                radius = radius >= half - 0.5f ? std::max(6.f, half * 0.5f) : radius * 0.55f;
            }
        }
        float left = rect.getMinX();
        float right = rect.getMaxX();
        float bottom = rect.getMinY();
        float top = rect.getMaxY();
        radius = std::clamp(radius, 0.f, std::min(rect.size.width, rect.size.height) * 0.5f);
        if (radius <= 0.01f) {
            CCPoint points[4] = {
                CCPoint(left, bottom),
                CCPoint(right, bottom),
                CCPoint(right, top),
                CCPoint(left, top),
            };
            node->drawPolygon(points, 4, fill, borderWidth, border);
            return;
        }

        if (!g_keepRound) {
            float const cut = std::min(radius, std::min(rect.size.width, rect.size.height) * 0.4f);
            CCPoint blade[6] = {
                CCPoint(left, bottom),
                CCPoint(right - cut, bottom),
                CCPoint(right, bottom + cut),
                CCPoint(right, top),
                CCPoint(left + cut, top),
                CCPoint(left, top - cut),
            };
            node->drawPolygon(blade, 6, fill, borderWidth, border);
            return;
        }

        constexpr int SEGMENTS = 12;
        constexpr float PI = 3.14159265358979323846f;
        CCPoint points[4 * (SEGMENTS + 1)];
        int count = 0;
        auto addArc = [&](float centerX, float centerY, float startAngle, float endAngle) {
            for (int index = 0; index <= SEGMENTS; ++index) {
                float angle = startAngle + (endAngle - startAngle) * static_cast<float>(index) / static_cast<float>(SEGMENTS);
                points[count++] = CCPoint(centerX + std::cos(angle) * radius, centerY + std::sin(angle) * radius);
            }
        };
        addArc(right - radius, bottom + radius, -PI * 0.5f, 0.f);
        addArc(right - radius, top - radius, 0.f, PI * 0.5f);
        addArc(left + radius, top - radius, PI * 0.5f, PI);
        addArc(left + radius, bottom + radius, PI, PI * 1.5f);
        CCPoint filtered[4 * (SEGMENTS + 1)];
        int filteredCount = 0;
        auto isNear = [](CCPoint const& first, CCPoint const& second) {
            return std::abs(first.x - second.x) < 0.05f && std::abs(first.y - second.y) < 0.05f;
        };
        for (int index = 0; index < count; ++index) {
            if (filteredCount == 0 || !isNear(points[index], filtered[filteredCount - 1])) {
                filtered[filteredCount++] = points[index];
            }
        }
        if (filteredCount > 1 && isNear(filtered[0], filtered[filteredCount - 1])) {
            --filteredCount;
        }
        if (filteredCount < 3) {
            return;
        }
        node->drawPolygon(filtered, static_cast<unsigned int>(filteredCount), fill, borderWidth, border);
    }

    namespace glass {
        constexpr float POWER = 3.f;
        constexpr float BLUR_RADIUS = 2.f;
        constexpr float DOWNSCALE = 0.5f;
        constexpr int BLUR_ITERATIONS = 3;
        constexpr int BATCH_TAG = 0x61A55;

        GLuint g_lensProgram = 0;
        GLuint g_blurProgram = 0;
        bool g_programsFailed = false;
        CCRenderTexture* g_backdrop = nullptr;

        char const* const BLUR_VERTEX =
            "attribute vec4 a_position;\n"
            "attribute vec2 a_texCoord;\n"
            "varying vec2 v_uv;\n"
            "void main() { gl_Position = vec4(a_position.xy, 0.0, 1.0); v_uv = a_texCoord; }\n";
        char const* const BLUR_FRAGMENT =
            "#ifdef GL_ES\nprecision highp float;\n#endif\n"
            "varying vec2 v_uv;\n"
            "uniform sampler2D u_texture;\n"
            "uniform vec2 u_direction;\nuniform vec2 u_resolution;\n"
            "void main() {\n"
            "  vec2 off1 = vec2(1.411764705882353) * u_direction / u_resolution;\n"
            "  vec2 off2 = vec2(3.2941176470588234) * u_direction / u_resolution;\n"
            "  vec2 off3 = vec2(5.176470588235294) * u_direction / u_resolution;\n"
            "  vec4 c = texture2D(u_texture, v_uv) * 0.1964825501511404;\n"
            "  c += texture2D(u_texture, v_uv + off1) * 0.2969069646728344;\n"
            "  c += texture2D(u_texture, v_uv - off1) * 0.2969069646728344;\n"
            "  c += texture2D(u_texture, v_uv + off2) * 0.09447039785044732;\n"
            "  c += texture2D(u_texture, v_uv - off2) * 0.09447039785044732;\n"
            "  c += texture2D(u_texture, v_uv + off3) * 0.010381362401148057;\n"
            "  c += texture2D(u_texture, v_uv - off3) * 0.010381362401148057;\n"
            "  gl_FragColor = vec4(c.rgb, 1.0);\n"
            "}\n";

        char const* const LENS_VERTEX =
            "attribute vec4 a_position;\n"
            "uniform mat4 u_mvp;\n"
            "uniform vec2 u_origin;\nuniform vec2 u_size;\n"
            "varying vec2 v_local;\nvarying vec2 v_screen;\nvarying vec2 v_center;\n"
            "void main() {\n"
            "  vec4 pos = u_mvp * vec4(a_position.xy, 0.0, 1.0);\n"
            "  gl_Position = pos;\n"
            "  v_local = a_position.xy - u_origin;\n"
            "  v_screen = pos.xy / pos.w * 0.5 + 0.5;\n"
            "  vec4 c = u_mvp * vec4(u_origin + u_size * 0.5, 0.0, 1.0);\n"
            "  v_center = c.xy / c.w * 0.5 + 0.5;\n"
            "}\n";
        char const* const LENS_FRAGMENT =
            "#ifdef GL_ES\nprecision highp float;\n#endif\n"
            "varying vec2 v_local;\nvarying vec2 v_screen;\nvarying vec2 v_center;\n"
            "uniform sampler2D u_texture;\n"
            "uniform vec2 u_size;\nuniform float u_radius;\nuniform float u_pixel;\n"
            "uniform vec4 u_tint;\nuniform vec2 u_look;\nuniform vec2 u_uvPerLocal;\nuniform float u_adapt;\nuniform float u_light;\n"
            "uniform vec3 u_floorColor;\nuniform float u_floor;\n"
            "const float POWER = 3.0;\n"
            "const float A = 0.7; const float B = 2.3; const float C = 5.2; const float D = 6.9; const float FPOW = 1.0;\n"
            "const float NOISE = 0.0;\n"
            "const float GLOW_WEIGHT = 0.3; const float GLOW_BIAS = 0.0; const float GLOW_EDGE0 = 0.06; const float GLOW_EDGE1 = 0.0;\n"
            "float sdSuperellipse(vec2 p, float n, float r) {\n"
            "  vec2 a = abs(p);\n"
            "  float num = pow(a.x, n) + pow(a.y, n) - pow(r, n);\n"
            "  float den = n * sqrt(pow(a.x, 2.0 * n - 2.0) + pow(a.y, 2.0 * n - 2.0)) + 0.00001;\n"
            "  return num / den;\n"
            "}\n"
            "float sdShape(vec2 p) {\n"
            "  vec2 q = abs(p) - (u_size * 0.5 - vec2(u_radius));\n"
            "  if (q.x > 0.0 && q.y > 0.0) return sdSuperellipse(q, POWER, u_radius);\n"
            "  return max(q.x, q.y) - u_radius;\n"
            "}\n"
            "float f(float x) { return 1.0 - B * pow(C * 2.718281828459045, -D * x - A); }\n"
            "float rand(vec2 co) { return fract(sin(dot(co, vec2(12.9898, 78.233))) * 43758.5453); }\n"
            "void main() {\n"
            "  vec2 p = v_local - u_size * 0.5;\n"
            "  float sd = sdShape(p);\n"
            "  float alpha = clamp(0.5 - sd * u_pixel, 0.0, 1.0);\n"
            "  if (alpha <= 0.0) discard;\n"
            "  float halfMin = 0.5 * min(u_size.x, u_size.y);\n"
            "  float dist = max(-sd, 0.0) / halfMin;\n"
            "  float bend = pow(clamp(f(dist), 0.0, 1.0), FPOW);\n"
            "  vec2 g = vec2(sdShape(p + vec2(0.5, 0.0)) - sdShape(p - vec2(0.5, 0.0)), sdShape(p + vec2(0.0, 0.5)) - sdShape(p - vec2(0.0, 0.5)));\n"
            "  vec2 n = g / (length(g) + 0.0001);\n"
            "  float push = min((1.0 - bend) * halfMin * 0.9, 16.0);\n"
            "  float zoom = mix(0.88, 1.0, clamp((0.5 * max(u_size.x, u_size.y) - 20.0) / 80.0, 0.0, 1.0));\n"
            "  vec2 uv = v_screen + (v_screen - v_center) * (zoom - 1.0) - n * push * u_uvPerLocal;\n"
            "  uv = clamp(uv, vec2(0.001), vec2(0.999));\n"
            "  vec3 col = texture2D(u_texture, uv).rgb + vec3(rand(gl_FragCoord.xy * 1e-3) - 0.5) * NOISE;\n"
            "  float lum = dot(col, vec3(0.299, 0.587, 0.114));\n"
            "  col = u_adapt > 0.0 ? col * (1.0 - 0.62 * smoothstep(0.28, 0.95, lum))\n"
            "                      : mix(col, vec3(1.0), 0.55 * (1.0 - smoothstep(0.05, 0.6, lum)));\n"
            "  col = mix(col, u_floorColor, u_floor);\n"
            "  float angle = atan(p.y / u_size.y, p.x / u_size.x);\n"
            "  col *= sin(angle - u_light) * GLOW_WEIGHT * smoothstep(GLOW_EDGE0, GLOW_EDGE1, dist) + 1.0 + GLOW_BIAS;\n"
            "  col = mix(col, u_tint.rgb, u_tint.a) + u_look.y + (1.0 - bend) * 0.22;\n"
            "  float rim = clamp(1.0 - (-sd * u_pixel) / 1.6, 0.0, 1.0);\n"
            "  col += rim * u_look.x * (0.2 + 0.8 * abs(sin(angle - u_light)));\n"
            "  gl_FragColor = vec4(col, alpha);\n"
            "}\n";

        GLuint compileShader(GLenum type, char const* source, char const* label) {
            GLuint shader = glCreateShader(type);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint ok = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (!ok) {
                char message[2048] = {};
                glGetShaderInfoLog(shader, sizeof(message) - 1, nullptr, message);
                log::error("liquid glass: {} shader failed: {}", label, message);
                glDeleteShader(shader);
                return 0;
            }
            return shader;
        }

        GLuint buildProgram(char const* vertex, char const* fragment, char const* label) {
            GLuint vs = compileShader(GL_VERTEX_SHADER, vertex, label);
            GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragment, label);
            if (!vs || !fs) {
                if (vs) glDeleteShader(vs);
                if (fs) glDeleteShader(fs);
                return 0;
            }
            GLuint program = glCreateProgram();
            glAttachShader(program, vs);
            glAttachShader(program, fs);
            glBindAttribLocation(program, kCCVertexAttrib_Position, "a_position");
            glBindAttribLocation(program, kCCVertexAttrib_TexCoords, "a_texCoord");
            glLinkProgram(program);
            glDeleteShader(vs);
            glDeleteShader(fs);
            GLint ok = 0;
            glGetProgramiv(program, GL_LINK_STATUS, &ok);
            if (!ok) {
                char message[2048] = {};
                glGetProgramInfoLog(program, sizeof(message) - 1, nullptr, message);
                log::error("liquid glass: {} program failed to link: {}", label, message);
                glDeleteProgram(program);
                return 0;
            }
            return program;
        }

        bool ensurePrograms() {
            if (g_lensProgram && g_blurProgram) {
                if (glIsProgram(g_lensProgram) && glIsProgram(g_blurProgram)) {
                    return true;
                }
                g_lensProgram = 0;
                g_blurProgram = 0;
                g_programsFailed = false;
            }
            if (g_programsFailed) {
                return false;
            }
            g_blurProgram = buildProgram(BLUR_VERTEX, BLUR_FRAGMENT, "blur");
            g_lensProgram = buildProgram(LENS_VERTEX, LENS_FRAGMENT, "lens");
            if (!g_blurProgram || !g_lensProgram) {
                g_programsFailed = true;
                log::warn("after dav: liquid glass shaders failed to build, using the flat fallback");
                return false;
            }
            return true;
        }

        struct CachedTarget {
            CCRenderTexture* texture = nullptr;
            int width = 0;
            int height = 0;
        };

        CachedTarget g_snapshotTarget;
        CachedTarget g_blurTargetA;
        CachedTarget g_blurTargetB;

        bool targetAlive(CCRenderTexture* target) {
            return target && target->getSprite() && target->getSprite()->getTexture()
                && glIsTexture(target->getSprite()->getTexture()->getName());
        }

        CCRenderTexture* acquireTarget(CachedTarget& slot, int width, int height) {
            if (slot.texture && (slot.width != width || slot.height != height || !targetAlive(slot.texture))) {
                slot.texture->release();
                slot = CachedTarget();
            }
            if (!slot.texture) {
                auto* created = CCRenderTexture::create(width, height);
                if (!created) {
                    return nullptr;
                }
                created->retain();
                slot.texture = created;
                slot.width = width;
                slot.height = height;
            }
            return slot.texture;
        }

        bool blurPass(CCRenderTexture* target, CCTexture2D* source, float dirX, float dirY) {
            if (!target || !source || !target->getSprite() || !target->getSprite()->getTexture()) {
                return false;
            }
            auto* texture = target->getSprite()->getTexture();
            source->setAntiAliasTexParameters();
            target->begin();
            ccGLUseProgram(g_blurProgram);
            glUniform1i(glGetUniformLocation(g_blurProgram, "u_texture"), 0);
            glUniform2f(glGetUniformLocation(g_blurProgram, "u_direction"), dirX * BLUR_RADIUS, dirY * BLUR_RADIUS);
            glUniform2f(
                glGetUniformLocation(g_blurProgram, "u_resolution"),
                static_cast<float>(texture->getPixelsWide()),
                static_cast<float>(texture->getPixelsHigh())
            );
            ccGLBindTexture2D(source->getName());
            ccGLBlendFunc(GL_ONE, GL_ZERO);
            ccGLEnableVertexAttribs(kCCVertexAttribFlag_Position | kCCVertexAttribFlag_TexCoords);
            static constexpr GLfloat quad[8] = { -1.f, -1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f };
            static constexpr GLfloat uvs[8] = { 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f };
            glVertexAttribPointer(kCCVertexAttrib_Position, 2, GL_FLOAT, GL_FALSE, 0, quad);
            glVertexAttribPointer(kCCVertexAttrib_TexCoords, 2, GL_FLOAT, GL_FALSE, 0, uvs);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            target->end();
            texture->setAntiAliasTexParameters();
            return true;
        }

        void keepBackdrop(CCRenderTexture* texture) {
            if (texture) {
                texture->retain();
            }
            if (g_backdrop) {
                g_backdrop->release();
            }
            g_backdrop = texture;
        }

        void captureBackdrop(CCNode* hidden, bool force = false) {
            if (!force && !getUIGlass()) {
                return;
            }
            auto* scene = CCDirector::get()->getRunningScene();
            if (!scene || typeinfo_cast<CCTransitionScene*>(scene) || !ensurePrograms()) {
                return;
            }
            auto win = CCDirector::get()->getWinSize();
            if (win.width < 8.f || win.height < 8.f) {
                return;
            }
            bool wasVisible = hidden && hidden->isVisible();
            if (hidden) {
                hidden->setVisible(false);
            }
            auto* snapshot = acquireTarget(g_snapshotTarget, static_cast<int>(win.width), static_cast<int>(win.height));
            if (snapshot) {
                fps::suspend(true);
                snapshot->beginWithClear(0.08f, 0.08f, 0.10f, 1.f);
                scene->visit();
                snapshot->end();
                fps::suspend(false);
            }
            if (hidden) {
                hidden->setVisible(wasVisible);
            }
            if (!snapshot) {
                return;
            }
            int const width = static_cast<int>(std::max(8.f, win.width * DOWNSCALE));
            int const height = static_cast<int>(std::max(8.f, win.height * DOWNSCALE));
            auto* blurA = acquireTarget(g_blurTargetA, width, height);
            auto* blurB = acquireTarget(g_blurTargetB, width, height);
            if (!blurA || !blurB || !snapshot->getSprite() || !snapshot->getSprite()->getTexture()) {
                return;
            }
            CCTexture2D* source = snapshot->getSprite()->getTexture();
            for (int pass = 0; pass < BLUR_ITERATIONS; ++pass) {
                if (!blurPass(blurA, source, 1.f, 0.f)) {
                    return;
                }
                if (!blurPass(blurB, blurA->getSprite()->getTexture(), 0.f, 1.f)) {
                    return;
                }
                source = blurB->getSprite()->getTexture();
            }
            keepBackdrop(blurB);
        }

        void dropTargets(bool contextAlive) {
            CachedTarget* slots[3] = { &g_snapshotTarget, &g_blurTargetA, &g_blurTargetB };
            if (contextAlive) {
                if (g_backdrop) {
                    g_backdrop->release();
                }
                for (auto* slot : slots) {
                    if (slot->texture) {
                        slot->texture->release();
                    }
                }
            }
            g_backdrop = nullptr;
            for (auto* slot : slots) {
                *slot = CachedTarget();
            }
        }

        void enterBackground() {
            dropTargets(true);
        }

        void enterForeground() {
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
            dropTargets(false);
            g_lensProgram = 0;
            g_blurProgram = 0;
#else
            dropTargets(true);
#endif
            g_programsFailed = false;
        }

        bool ready() {
            return g_backdrop && g_backdrop->getSprite() && g_backdrop->getSprite()->getTexture()
                && glIsTexture(g_backdrop->getSprite()->getTexture()->getName()) && ensurePrograms();
        }

        CCTexture2D* backdropTexture() {
            return ready() ? g_backdrop->getSprite()->getTexture() : nullptr;
        }

        CCPoint g_pressPoint;
        float g_press = 0.f;
        float g_pressVelocity = 0.f;
        float g_pressTarget = 0.f;
        float g_pressedArea = 1e30f;
        float g_pressedAreaNext = 1e30f;

        bool isControl(float w, float h) {
            return std::min(w, h) <= 64.f && w <= h * 6.f && h <= w * 6.f;
        }

        CCPoint g_mouse = CCPoint(-1e6f, -1e6f);
        float g_lightX = 0.f;
        float g_lightY = 1.f;
        float g_light = 0.5f;
        float g_liveTimer = 0.f;

        void steerLight(CCPoint mouse, CCPoint center, float dt) {
            g_mouse = mouse;
            float dx = mouse.x - center.x;
            float dy = mouse.y - center.y;
            float length = std::sqrt(dx * dx + dy * dy);
            if (length < 1.f) {
                return;
            }
            float ease = 1.f - std::exp(-6.f * dt);
            g_lightX += (dx / length - g_lightX) * ease;
            g_lightY += (dy / length - g_lightY) * ease;
            g_light = std::atan2(g_lightY, g_lightX) - 1.5707963f;
        }

        void pressAt(CCPoint worldPoint) {
            g_pressPoint = worldPoint;
            g_pressTarget = 1.f;
        }

        void release() {
            g_pressTarget = 0.f;
        }

        void step(float dt) {
            g_pressedArea = g_pressedAreaNext;
            g_pressedAreaNext = 1e30f;
            constexpr float STIFFNESS = 420.f;
            constexpr float DAMPING = 18.f;
            g_pressVelocity += ((g_pressTarget - g_press) * STIFFNESS - g_pressVelocity * DAMPING) * dt;
            g_press += g_pressVelocity * dt;
            if (g_pressTarget == 0.f && std::abs(g_press) < 0.001f && std::abs(g_pressVelocity) < 0.01f) {
                g_press = 0.f;
                g_pressVelocity = 0.f;
            }
        }

        struct Shape {
            CCRect rect;
            float radius;
            ccColor4F tint;
            float rim;
            float lift;
            float floor;
        };

        class Batch : public CCNode {
        public:
            std::vector<Shape> shapes;

            static Batch* create() {
                auto* batch = new Batch();
                if (batch->init()) {
                    batch->autorelease();
                    return batch;
                }
                delete batch;
                return nullptr;
            }

            void draw() override {
                if (shapes.empty() || !ready()) {
                    return;
                }
                GLuint const program = g_lensProgram;
                ccGLUseProgram(program);
                kmMat4 projection;
                kmMat4 modelView;
                kmMat4 mvp;
                kmGLGetMatrix(KM_GL_PROJECTION, &projection);
                kmGLGetMatrix(KM_GL_MODELVIEW, &modelView);
                kmMat4Multiply(&mvp, &projection, &modelView);
                glUniformMatrix4fv(glGetUniformLocation(program, "u_mvp"), 1, GL_FALSE, mvp.mat);
                glUniform1i(glGetUniformLocation(program, "u_texture"), 0);
                auto transform = nodeToWorldTransform();
                float worldScale = std::sqrt(transform.a * transform.a + transform.b * transform.b);
                float pixel = worldScale * CCDirector::get()->getOpenGLView()->getScaleX();
                GLint const origin = glGetUniformLocation(program, "u_origin");
                GLint const size = glGetUniformLocation(program, "u_size");
                GLint const radius = glGetUniformLocation(program, "u_radius");
                GLint const tint = glGetUniformLocation(program, "u_tint");
                GLint const look = glGetUniformLocation(program, "u_look");
                GLint const floorColor = glGetUniformLocation(program, "u_floorColor");
                GLint const floorAmount = glGetUniformLocation(program, "u_floor");
                ccColor3B const surfaceColor = getUISurfaceColor();
                glUniform3f(floorColor, surfaceColor.r / 255.f, surfaceColor.g / 255.f, surfaceColor.b / 255.f);
                glUniform1f(glGetUniformLocation(program, "u_pixel"), std::max(pixel, 0.1f));
                auto win = CCDirector::get()->getWinSize();
                glUniform2f(glGetUniformLocation(program, "u_uvPerLocal"), worldScale / win.width, worldScale / win.height);
                glUniform1f(glGetUniformLocation(program, "u_adapt"), lightSurface() ? -1.f : 1.f);
                glUniform1f(glGetUniformLocation(program, "u_light"), g_light);
                ccGLBindTexture2D(g_backdrop->getSprite()->getTexture()->getName());
                ccGLBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                ccGLEnableVertexAttribs(kCCVertexAttribFlag_Position);
                bool const pressing = std::abs(g_press) > 0.002f;
                CCRect container;
                bool inContainer = false;
                CCPoint localPress = CCPointZero;
                if (pressing) {
                    localPress = CCPointApplyAffineTransform(g_pressPoint, worldToNodeTransform());
                    for (auto const& shape : shapes) {
                        if (!isControl(shape.rect.size.width, shape.rect.size.height) && std::min(shape.rect.size.width, shape.rect.size.height) <= 64.f
                            && shape.rect.containsPoint(localPress)) {
                            container = shape.rect;
                            inContainer = true;
                        }
                    }
                }
                for (auto const& shape : shapes) {
                    float x = shape.rect.origin.x;
                    float y = shape.rect.origin.y;
                    float w = shape.rect.size.width;
                    float h = shape.rect.size.height;
                    float lift = shape.lift;
                    float rim = shape.rim;
                    if (isControl(w, h) && CCRectApplyAffineTransform(shape.rect, transform).containsPoint(g_mouse)) {
                        lift += 0.045f;
                        rim = std::min(rim + 0.12f, 0.5f);
                    }
                    if (pressing && isControl(w, h)) {
                        auto world = CCRectApplyAffineTransform(shape.rect, transform);
                        float area = world.size.width * world.size.height;
                        if (world.containsPoint(g_pressPoint)) {
                            g_pressedAreaNext = std::min(g_pressedAreaNext, area);
                            if (area <= g_pressedArea * 1.01f) {
                                float grow = w * 0.10f * g_press;
                                float squash = h * 0.08f * g_press;
                                x -= grow * 0.5f;
                                w += grow;
                                y += squash * 0.5f;
                                h -= squash;
                                lift += 0.07f * g_press;
                            }
                        }
                        else if (inContainer && g_pressedArea > 1e29f && container.containsPoint(CCPoint(shape.rect.getMidX(), shape.rect.getMidY()))) {
                            float pull = std::clamp((localPress.x - shape.rect.getMidX()) * 0.08f, -12.f, 12.f) * g_press;
                            float stretch = std::abs(pull) * 0.8f;
                            x += pull - stretch * (pull > 0.f ? 0.f : 1.f);
                            w += stretch;
                            float squash = h * 0.05f * std::abs(g_press);
                            y += squash * 0.5f;
                            h -= squash;
                            lift += 0.04f * g_press;
                        }
                    }
                    glUniform2f(origin, x, y);
                    glUniform2f(size, w, h);
                    glUniform1f(radius, std::clamp(shape.radius, 1.f, std::min(w, h) * 0.5f));
                    glUniform4f(tint, shape.tint.r, shape.tint.g, shape.tint.b, shape.tint.a);
                    glUniform1f(floorAmount, std::clamp(shape.floor, 0.f, 1.f));
                    glUniform2f(look, rim, lift);
                    GLfloat const quad[8] = { x, y, x + w, y, x, y + h, x + w, y + h };
                    glVertexAttribPointer(kCCVertexAttrib_Position, 2, GL_FLOAT, GL_FALSE, 0, quad);
                    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                }
#if !defined(GEODE_IS_MACOS) && !defined(GEODE_IS_IOS)
                CC_INCREMENT_GL_DRAWS(1);
#endif
            }
        };

        Batch* batchFor(CCDrawNode* node) {
            if (auto* existing = typeinfo_cast<Batch*>(node->getChildByTag(BATCH_TAG))) {
                return existing;
            }
            auto* batch = Batch::create();
            if (batch) {
                node->addChild(batch, -1, BATCH_TAG);
            }
            return batch;
        }

        void clear(CCDrawNode* node) {
            if (!node) {
                return;
            }
            node->clear();
            if (auto* batch = typeinfo_cast<Batch*>(node->getChildByTag(BATCH_TAG))) {
                batch->shapes.clear();
            }
        }
    }

    void drawGlassFallback(CCDrawNode* node, CCRect const& rect, float radius, ccColor4F fill, ccColor4F border, float borderWidth) {
        float const x = rect.origin.x;
        float const y = rect.origin.y;
        float const w = rect.size.width;
        float const h = rect.size.height;
        float const minSide = std::min(w, h);
        float const r = g_keepRound ? std::clamp(std::max(radius, minSide * 0.34f), 0.f, minSide * 0.5f) : std::clamp(std::min(radius, minSide * 0.22f), 0.f, minSide * 0.5f);
        ccColor4F const none = { 0.f, 0.f, 0.f, 0.f };
        float const weight = std::clamp(fill.a * 6.f, 0.55f, 1.f);

        drawCurvedRectFlat(node, rect, r, fill, none, 0.f);
        if (minSide >= 16.f) {
            drawCurvedRectFlat(node, CCRect(x + 1.5f, y + 1.5f, w - 3.f, h * 0.46f), std::max(r - 1.5f, 0.f), { 0.f, 0.f, 0.f, 0.10f * weight }, none, 0.f);
            node->drawSegment(
                CCPoint(x + r * 0.9f, y + h - 0.9f),
                CCPoint(x + w - r * 0.9f, y + h - 0.9f),
                1.4f,
                { 1.f, 1.f, 1.f, 0.34f * weight }
            );
            float const bands[3] = { 0.52f, 0.30f, 0.13f };
            for (float band : bands) {
                float bandHeight = h * band;
                drawCurvedRectFlat(
                    node,
                    CCRect(x + 1.5f, y + h - 1.5f - bandHeight, w - 3.f, bandHeight),
                    std::min(std::max(r - 1.5f, 0.f), bandHeight * 0.5f),
                    { 1.f, 1.f, 1.f, 0.055f * weight },
                    none,
                    0.f
                );
            }
        }
        float const rimAlpha = std::clamp(border.a * 1.15f + 0.10f, 0.20f, 0.85f);
        ccColor4F rim = { border.r * 0.45f + 0.55f, border.g * 0.45f + 0.55f, border.b * 0.45f + 0.55f, rimAlpha };
        drawCurvedRectFlat(node, rect, r, none, rim, std::max(borderWidth, 1.f));
        if (minSide >= 24.f) {
            drawCurvedRectFlat(node, CCRect(x + 2.4f, y + 2.4f, w - 4.8f, h - 4.8f), std::max(r - 2.4f, 0.f), none, { 1.f, 1.f, 1.f, 0.06f }, 1.f);
        }
        if (w >= 40.f && h >= 20.f) {
            node->drawSegment(CCPoint(x + r * 0.9f, y + h - 1.4f), CCPoint(x + w * 0.55f, y + h - 1.4f), 0.7f, { 1.f, 1.f, 1.f, 0.30f * weight });
            auto edge = secondaryColor();
            node->drawSegment(
                CCPoint(x + w * 0.52f, y + 1.4f),
                CCPoint(x + w - r * 0.9f, y + 1.4f),
                0.7f,
                { edge.r / 255.f, edge.g / 255.f, edge.b / 255.f, 0.28f * weight }
            );
        }
    }

    void drawCurvedRect(CCDrawNode* node, CCRect const& rect, float radius, ccColor4F fill, ccColor4F border, float borderWidth, float floorAmount = -1.f) {
        if (fill.a <= 0.001f || fill.a > 0.97f || (border.a <= 0.001f && fill.a <= 0.08f)) {
            drawCurvedRectFlat(node, rect, radius, fill, border, borderWidth);
            return;
        }
        float const minSide = std::min(rect.size.width, rect.size.height);
        bool const control = minSide <= 64.f;
        if (control || !getUIGlass() || !glass::ensurePrograms()) {
            drawCurvedRectFlat(node, rect, radius, fill, border, borderWidth);
            if (control && minSide >= 16.f && getUIGlass()) {
                float const inset = std::min(std::max(radius, 3.f), rect.size.width * 0.25f);
                float const left = rect.getMinX() + inset;
                float const right = rect.getMaxX() - inset;
                drawCurvedRectFlat(node, CCRect(rect.origin.x + 1.5f, rect.getMidY(), rect.size.width - 3.f, rect.size.height * 0.5f - 1.5f), std::min(radius, rect.size.height * 0.25f), { 1.f, 1.f, 1.f, 0.07f }, { 0.f, 0.f, 0.f, 0.f }, 0.f);
                node->drawSegment(CCPoint(left, rect.getMaxY() - 1.2f), CCPoint(right, rect.getMaxY() - 1.2f), 0.8f, { 1.f, 1.f, 1.f, 0.38f });
                node->drawSegment(CCPoint(left, rect.getMinY() - 1.f), CCPoint(right, rect.getMinY() - 1.f), 1.f, { 0.f, 0.f, 0.f, 0.3f });
            }
            return;
        }
        glass::Shape shape;
        shape.rect = rect;
        shape.radius = 3.f;
        shape.floor = floorAmount >= 0.f ? std::clamp(floorAmount, 0.f, 1.f) : 0.48f;
        ccColor3B const accent = accentColor();
        float const accentMix = 0.28f;
        shape.tint = {
            (fill.r + (accent.r - fill.r) * accentMix) / 255.f,
            (fill.g + (accent.g - fill.g) * accentMix) / 255.f,
            (fill.b + (accent.b - fill.b) * accentMix) / 255.f,
            std::clamp(fill.a * 0.8f, 0.03f, 0.9f)
        };
        shape.rim = std::clamp(border.a * 1.2f + 0.2f, 0.2f, 0.8f);
        shape.lift = 0.f;
        if (auto* batch = glass::batchFor(node)) {
            batch->shapes.push_back(shape);
        }
    }

    void drawLauncherGlass(CCDrawNode* node, CCRect const& rect, bool live, float opacity, ccColor3B const& accent) {
        if (!node) {
            return;
        }
        glass::clear(node);
        float const radius = std::min(rect.size.width, rect.size.height) * 0.5f;
        struct KeepRound {
            KeepRound() { g_keepRound = true; }
            ~KeepRound() { g_keepRound = false; }
        } keepRound;
        if (live && glass::ensurePrograms()) {
            glass::Shape shape;
            shape.rect = rect;
            shape.radius = radius;
            shape.floor = 0.f;
            shape.tint = { accent.r / 255.f, accent.g / 255.f, accent.b / 255.f, 0.16f * opacity };
            shape.rim = 0.34f * opacity;
            shape.lift = 0.045f * opacity;
            if (auto* batch = glass::batchFor(node)) {
                batch->shapes.push_back(shape);
            }
        }
        else {
            drawGlassFallback(node, rect, radius, color4(accent, static_cast<int>(46 * opacity)), color4(255, 255, 255, static_cast<int>(120 * opacity)), 1.5f);
        }
        node->drawCircle(rect.origin + CCPoint(rect.size.width * 0.5f, rect.size.height * 0.5f), radius - 0.6f,
            color4(0, 0, 0, 0), 1.2f, color4(255, 255, 255, static_cast<int>(105 * opacity)), 48);
    }

    CCRect customAddRect() {
        return CCRect(CONTENT_RIGHT - 22.f - 104.f, STAGE_META_Y - 15.f, 104.f, 30.f);
    }

    CCRect configsRect() {
        return CCRect(CONTENT_RIGHT - 22.f - 104.f - 8.f - 88.f, STAGE_META_Y - 15.f, 88.f, 30.f);
    }

    CCRect customRemoveRect() {
        return CCRect(CONTENT_RIGHT - 22.f - 104.f - 8.f - 88.f - 8.f - 88.f, STAGE_META_Y - 15.f, 88.f, 30.f);
    }

    CCRect dhtCardRect() {
        return CCRect(LOG_X + 12.f, STAGE_TIMING_DHT_Y - 19.f, CONTENT_WIDTH - 24.f, 38.f);
    }

    CCRect dhtStageRect(int index) {
        float const left = CONTENT_X + 122.f;
        float const width = (CONTENT_RIGHT - 22.f - left - 4.f * (DHT_STAGE_COUNT - 1)) / DHT_STAGE_COUNT;
        return CCRect(left + index * (width + 4.f), STAGE_TIMING_DHT_Y - 13.f, width, 26.f);
    }

    CCRect yesNoRect(float centerY, int cell) {
        return CCRect(LOG_X + 20.f + static_cast<float>(cell) * 47.f, centerY - 17.f, 46.f, 17.f);
    }

    void drawYesNo(CCDrawNode* node, float centerY, bool on, ccColor3B tint) {
        for (int cell = 0; cell < 2; ++cell) {
            bool const selected = (cell == 0) == on;
            ccColor3B const color = cell == 0 ? tint : warningColor();
            auto const rect = yesNoRect(centerY, cell);
            drawCurvedRect(node, rect, 7.f, selected ? color4(color, 245) : panelTint(8), selected ? color4(color, 255) : panelTint(45), 1.f);
            if (selected) {
                drawCurvedRect(node, CCRect(rect.origin.x, rect.origin.y - 2.5f, rect.size.width, 2.f), 0.f, color4(color, 255), color4(color, 0), 0.f);
            }
        }
    }

    ccColor3B yesNoInk(bool selected) {
        return selected ? ccColor3B{ 16, 8, 10 } : softTextColor();
    }

    CCRect stageKeyRect() {
        return CCRect(CONTENT_RIGHT - 22.f - 104.f - 8.f - 88.f - 8.f - 88.f - 8.f - 110.f, STAGE_META_Y - 15.f, 110.f, 30.f);
    }

    float tickRowY(int row) {
        return row == 0 ? STAGE_TIMING_ALL_Y : (row == 1 ? STAGE_TIMING_WAVE_Y : STAGE_TIMING_ORB_Y);
    }

    CCRect orbCardRect() {
        return CCRect(LOG_X + 12.f, STAGE_TIMING_ORB_Y - 19.f, CONTENT_WIDTH - 24.f, 38.f);
    }

    CCRect tickButtonRect(int row, int which) {
        return CCRect(TICK_BTN_X[which], tickRowY(row) - TICK_BTN_H * 0.5f, TICK_BTN_W, TICK_BTN_H);
    }

    CCRect tickValueRect(int row) {
        return CCRect(TICK_VALUE_X, tickRowY(row) - TICK_BTN_H * 0.5f, TICK_VALUE_W, TICK_BTN_H);
    }

    CCRect tickSliderRect(int row) {
        return CCRect(STAGE_BAR_X - 10.f, tickRowY(row) - 15.f, STAGE_BAR_WIDTH + 20.f, 30.f);
    }

    CCRect stageSlotRect(int index) {
        return CCRect(
            STAGE_TRACK_X + STAGE_TRACK_PADDING + static_cast<float>(index) * (stageSlotWidth() + STAGE_TRACK_GAP),
            STAGE_TRACK_Y,
            stageSlotWidth(),
            STAGE_TRACK_HEIGHT
        );
    }

    CCRect stageCellRect(int index) {
        auto slot = stageSlotRect(index);
        return CCRect(
            slot.getMinX(),
            STAGE_TRACK_Y + (STAGE_TRACK_HEIGHT - STAGE_CELL_HEIGHT) * 0.5f,
            slot.size.width,
            STAGE_CELL_HEIGHT
        );
    }

    CCRect chipRect(int index) {
        return CCRect(CHIP_X + static_cast<float>(index) * (CHIP_WIDTH + CHIP_GAP), CHIP_Y, CHIP_WIDTH, CHIP_HEIGHT);
    }

    char const* chipName(int index) {
        static char const* names[CHIP_COUNT] = { "console", "wave", "path" };
        if (index < 0 || index >= CHIP_COUNT) {
            return "";
        }
        return names[index];
    }

    CCRect tabSlotRect(int index) {
        return CCRect(
            TAB_ITEM_X,
            TAB_TOP - static_cast<float>(index + 1) * TAB_PITCH + (TAB_PITCH - TAB_ITEM_H) * 0.5f,
            TAB_ITEM_W,
            TAB_ITEM_H
        );
    }

    char const* tabName(int index) {
        static char const* names[TAB_COUNT] = { "log", "stage", "settings", "modes", "spam", "fps", "versions", "path assist" };
        if (index < 0 || index >= TAB_COUNT) {
            return "";
        }
        return names[index];
    }


    constexpr int SPAM_CHIP_COUNT = 4;
    constexpr int SPAM_STEP_COUNT = 4;
    constexpr float SPAM_INNER_X = CONTENT_X + 16.f;
    constexpr float SPAM_INNER_W = CONTENT_WIDTH - 32.f;
    constexpr float SPAM_COL_GAP = 10.f;
    constexpr float SPAM_COL_W = (SPAM_INNER_W - SPAM_COL_GAP * 3.f) / 4.f;
    constexpr float SPAM_CHIP_Y = 284.f;
    constexpr float SPAM_CHIP_H = 30.f;
    constexpr float SPAM_STEP_Y = 240.f;
    constexpr float SPAM_STEP_H = 32.f;
    constexpr float SPAM_HINT_Y = 226.f;
    constexpr float SPAM_TILE_H = 84.f;
    constexpr float SPAM_TILE_Y[2] = { 126.f, 28.f };

    float spamColX(int column) {
        return SPAM_INNER_X + static_cast<float>(column) * (SPAM_COL_W + SPAM_COL_GAP);
    }
    CCRect spamChipRect(int index) { return CCRect(spamColX(index), SPAM_CHIP_Y, SPAM_COL_W, SPAM_CHIP_H); }
    CCRect spamStepCellRect(int index) { return CCRect(spamColX(index), SPAM_STEP_Y, SPAM_COL_W, SPAM_STEP_H); }
    CCRect spamStepBtnRect(int index, bool plus) {
        auto cell = spamStepCellRect(index);
        return CCRect(plus ? cell.getMaxX() - 34.f : cell.getMinX() + 4.f, cell.getMinY() + 3.f, 30.f, SPAM_STEP_H - 6.f);
    }
    CCRect spamTileRect(int index) { return CCRect(spamColX(index % 4), SPAM_TILE_Y[index / 4], SPAM_COL_W, SPAM_TILE_H); }
    CCRect spamTileStepRect(int index, int which) {
        auto tile = spamTileRect(index);
        float const gap = 4.f;
        float const width = (tile.size.width - 12.f - gap * 3.f) / 4.f;
        return CCRect(tile.getMinX() + 6.f + static_cast<float>(which) * (width + gap), tile.getMinY() + 6.f, width, 24.f);
    }
    CCRect spamTileBtnRect(int index, bool plus) {
        auto tile = spamTileRect(index);
        return spamTileStepRect(index, plus ? 2 : 1);
    }
    constexpr int SPAM_TILE_STEPS = 4;
    constexpr int SPAM_TILE_STEP_SIZE[SPAM_TILE_STEPS] = { -10, -1, 1, 10 };
    constexpr char const* SPAM_TILE_STEP_TEXT[SPAM_TILE_STEPS] = { "-10", "-", "+", "+10" };
    constexpr int SPAM_LAG_CPS = 50;
    CCRect spamWarnRect() { return CCRect(CONTENT_X + CONTENT_WIDTH * 0.5f - 250.f, 36.f, 500.f, 176.f); }
    CCRect spamWarnOkRect() { auto card = spamWarnRect(); return CCRect(card.getMidX() - 90.f, card.getMinY() + 14.f, 180.f, 32.f); }

    constexpr int PATH_CHIP_COUNT = 4;
    constexpr int PATH_STEP_COUNT = 5;
    constexpr float PATH_COL_W = (SPAM_INNER_W - SPAM_COL_GAP * 4.f) / 5.f;
    constexpr int PATH_MODE_COUNT = 4;
    constexpr SpamMode PATH_MODE_OF[PATH_MODE_COUNT] = { SM_WAVE, SM_SHIP, SM_UFO, SM_SWING };
    constexpr float PATH_BANNER_Y = 318.f;
    constexpr float PATH_BANNER_H = 28.f;
    constexpr float PATH_INFO_Y = 28.f;
    constexpr float PATH_INFO_H = 84.f;
    CCRect pathBannerRect() { return CCRect(SPAM_INNER_X, PATH_BANNER_Y, SPAM_INNER_W, PATH_BANNER_H); }
    CCRect pathInfoRect() { return CCRect(SPAM_INNER_X, PATH_INFO_Y, SPAM_INNER_W, PATH_INFO_H); }
    CCRect pathChipRect(int index) { auto rect = spamChipRect(index); return CCRect(rect.origin.x, rect.origin.y + 6.f, rect.size.width, rect.size.height - 6.f); }
    CCRect pathStepCellRect(int index) { return CCRect(SPAM_INNER_X + static_cast<float>(index) * (PATH_COL_W + SPAM_COL_GAP), SPAM_STEP_Y - 8.f, PATH_COL_W, SPAM_STEP_H); }
    CCRect pathStepBtnRect(int index, bool plus) {
        auto cell = pathStepCellRect(index);
        return CCRect(plus ? cell.getMaxX() - 34.f : cell.getMinX() + 4.f, cell.getMinY() + 3.f, 30.f, SPAM_STEP_H - 6.f);
    }
    CCRect pathTileRect(int index) { return spamTileRect(index); }
    CCRect pathTileStepRect(int index, int which) { return spamTileStepRect(index, which); }
    std::string pathModeSetting(char const* prefix, int index) { return std::string(prefix) + SPAM_MODE_KEYS[PATH_MODE_OF[index]]; }

    constexpr int FPS_CHIP_COUNT = 4;
    constexpr int FPS_PRESET_COUNT = 8;
    constexpr int FPS_PRESETS[FPS_PRESET_COUNT] = { 20, 30, 40, 50, 60, 70, 80, 100 };
    constexpr float FPS_DESC_Y = 269.f;
    constexpr float FPS_RES_Y = 192.f;
    constexpr float FPS_RES_H = 40.f;
    constexpr float FPS_PRESET_ROW0_Y = 136.f;
    constexpr float FPS_PRESET_ROW1_Y = 84.f;
    constexpr float FPS_PRESET_H = 40.f;
    constexpr float FPS_HINT_Y = 58.f;
    constexpr float FPS_TIP_Y = 68.f;
    constexpr float FPS_SWITCH_Y = -10.f;
    constexpr float FPS_SWITCH_H = 36.f;
    constexpr int SIMPLE_OPT_COUNT = afterdav::simple::OPT_COUNT;
    constexpr int SIMPLE_ROW_COUNT = (SIMPLE_OPT_COUNT + 3) / 4;
    constexpr float SIMPLE_TOP_Y = 284.f;
    constexpr float SIMPLE_TOP_H = 32.f;
    constexpr float SIMPLE_ROW_Y[SIMPLE_ROW_COUNT] = { 253.f, 220.f, 187.f, 154.f, 121.f };
    constexpr float SIMPLE_ROW_H = 28.f;
    constexpr float SIMPLE_SHADOW_Y = 86.f;
    constexpr float SIMPLE_SHADOW_H = 28.f;
    constexpr float SIMPLE_INFO_Y[3] = { 112.f, 86.f, 60.f };
    constexpr float SIMPLE_PANE_INFO_Y[3] = { 68.f, 52.f, 36.f };
    static_assert(SIMPLE_ROW_COUNT == 5, "simple mode layout expects 5 rows of 4 options");

    CCRect fpsChipRect(int index) { return spamChipRect(index); }
    CCRect fpsResRect() { return CCRect(spamColX(0), FPS_RES_Y, SPAM_COL_W * 2.f + SPAM_COL_GAP, FPS_RES_H); }
    CCRect fpsResBtnRect(bool plus) {
        auto cell = fpsResRect();
        return CCRect(plus ? cell.getMaxX() - 34.f : cell.getMinX() + 4.f, cell.getMinY() + 3.f, 30.f, FPS_RES_H - 6.f);
    }
    constexpr int FPS_PAGE_COUNT = 5;
    constexpr int FPS_PAGE_ORDER[FPS_PAGE_COUNT] = { 0, 1, 4, 2, 3 };
    constexpr int BISMUTH_TILE_COUNT = 19;
    constexpr int BISMUTH_VSYNC_TILE = 17;
    constexpr int BISMUTH_LIGHT_TILE = 18;
    constexpr int BISMUTH_AGGR_TILE = 15;
    constexpr int BISMUTH_GEAR_TILE = 16;
    constexpr int BISMUTH_ROW[BISMUTH_TILE_COUNT] = { 0, 0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 4, 6, 6, 7, 7, 7, 0, 8 };
    constexpr int BISMUTH_SPAN[BISMUTH_TILE_COUNT] = { 2, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 4 };
    constexpr int BISMUTH_COL[BISMUTH_TILE_COUNT] = { 0, 3, 0, 2, 0, 2, 0, 2, 0, 0, 2, 2, 0, 2, 0, 2, 3, 2, 0 };
    constexpr float BISMUTH_ROW_Y[9] = { 290.f, 265.f, 240.f, 215.f, 190.f, 165.f, 140.f, 115.f, 90.f };
    constexpr float BISMUTH_ROW_H = 22.f;
    constexpr float BISMUTH_INFO_Y[3] = { 76.f, 58.f, 40.f };
    constexpr int BOOST_TILE_COUNT = 20;
    constexpr int BOOST_GEAR = 12;
    constexpr int BOOST_CAP_FIRST = 13;
    constexpr int CAP_VALUES[7] = { 60, 120, 144, 240, 360, 0, -1 };
    constexpr float BOOST_ROW_Y[5] = { 284.f, 246.f, 208.f, 170.f, 132.f };
    constexpr float BOOST_ROW_H = 34.f;
    constexpr int BOOST_ROW[BOOST_TILE_COUNT] = { 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 4, 4 };
    constexpr int BOOST_COL[BOOST_TILE_COUNT] = { 0, 2, 3, 0, 2, 3, 0, 2, 3, 0, 2, 0, 3 };
    constexpr int BOOST_SPAN[BOOST_TILE_COUNT] = { 2, 1, 1, 2, 1, 1, 2, 1, 1, 2, 2, 3, 1 };
    constexpr bool BOOST_INFO[BOOST_TILE_COUNT] = { false, false, false, false, false, true, false, false, true, false, true, false, false };
    constexpr int BOOST_LIMITS[6] = { 4, 8, 16, 32, 64, 128 };
    constexpr int EXTRA_ROW_COUNT = 30;
    constexpr int EXTRA_VISIBLE = 5;
    constexpr float EXTRA_TOP_Y = 272.f;
    constexpr float EXTRA_PITCH = 47.f;
    int g_extraScroll = 0;
    constexpr int EXTRA_TILE_COUNT = EXTRA_ROW_COUNT * 2;
    constexpr float EXTRA_ROW_H = 42.f;
    constexpr int EXTRA_MIN[EXTRA_ROW_COUNT] = { extra::THIN_MIN, extra::FREEZE_MIN, extra::CLEAN_MIN, fps::DYNAMIC_FLOOR_MIN, turbo::BUDGET_MIN, 0, phone::COOL_MIN, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    constexpr int EXTRA_MAX[EXTRA_ROW_COUNT] = { extra::THIN_MAX, extra::FREEZE_MAX, extra::CLEAN_MAX, fps::DYNAMIC_FLOOR_MAX, turbo::BUDGET_MAX, 0, phone::COOL_MAX, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    constexpr int EXTRA_STEP[EXTRA_ROW_COUNT] = { extra::THIN_STEP, extra::FREEZE_STEP, extra::CLEAN_STEP, fps::DYNAMIC_FLOOR_STEP, 2, 1, phone::COOL_STEP, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    constexpr float EXTRA_TRACK_PAD = 12.f;

    CCRect extraTileRect(int index) {
        int const row = index / 2;
        int const slot = row - g_extraScroll;
        if (slot < 0 || slot >= EXTRA_VISIBLE) {
            return CCRect(-10000.f, -10000.f, 0.f, 0.f);
        }
        bool const slider = (index % 2) == 1;
        float const width = SPAM_COL_W * 2.f + SPAM_COL_GAP;
        return CCRect(spamColX(slider ? 2 : 0), EXTRA_TOP_Y - static_cast<float>(slot) * EXTRA_PITCH, width, EXTRA_ROW_H);
    }

    bool extraScrollBy(int rows) {
        int const next = std::clamp(g_extraScroll + rows, 0, EXTRA_ROW_COUNT - EXTRA_VISIBLE);
        if (next == g_extraScroll) {
            return false;
        }
        g_extraScroll = next;
        return true;
    }

    void slideIn(CCNode* node, float dx, float dy) {
        if (!node) {
            return;
        }
        node->stopAllActions();
        if (potatoMode()) {
            node->setPosition(CCPoint(0.f, 0.f));
            return;
        }
        node->setPosition(CCPoint(dx, dy));
        node->runAction(CCEaseExponentialOut::create(CCMoveTo::create(animTime(0.28f), CCPoint(0.f, 0.f))));
    }

    int extraSliderStep(int row, int value, bool up) {
        int const step = EXTRA_STEP[row];
        int next = value + (up ? step : -step);
        return std::clamp(next, EXTRA_MIN[row], EXTRA_MAX[row]);
    }

    bool extraRowOn(int row) {
        switch (row) {
            case 0: return extra::thinOn();
            case 1: return extra::freezeOn();
            case 2: return extra::cleanOn();
            case 3: return fps::dynamicResolution();
            case 4: return turbo::budgetOn();
            case 5: return phone::texturesOn();
            case 6: return phone::coolOn();
            case 7: return phone::bufferOn();
            default: return afterdav::boost::on(row - 8);
        }
    }

    void extraRowToggle(int row) {
        switch (row) {
            case 0: extra::setThin(!extra::thinOn()); break;
            case 1: extra::setFreeze(!extra::freezeOn()); break;
            case 2: extra::setClean(!extra::cleanOn()); break;
            case 3: fps::setDynamicResolution(!fps::dynamicResolution()); break;
            case 4: turbo::setBudget(!turbo::budgetOn()); break;
            case 5: phone::setTextures(!phone::texturesOn()); break;
            case 6: phone::setCool(!phone::coolOn()); break;
            case 7: phone::setBuffer(!phone::bufferOn()); break;
            default: afterdav::boost::toggle(row - 8); break;
        }
    }

    int extraRowValue(int row) {
        switch (row) {
            case 0: return extra::thinPercent();
            case 1: return extra::freezeMargin();
            case 2: return extra::cleanDelay();
            case 3: return fps::dynamicFloor();
            case 4: return turbo::budgetLimit();
            case 6: return phone::coolFps();
            default: return 0;
        }
    }

    void extraRowSet(int row, int value) {
        value = std::clamp(value, EXTRA_MIN[row], EXTRA_MAX[row]);
        switch (row) {
            case 0: extra::setThinPercent(value); break;
            case 1: extra::setFreezeMargin(value); break;
            case 2: extra::setCleanDelay(value); break;
            case 3: fps::setDynamicFloor(value); break;
            case 4: turbo::setBudgetLimit(value); break;
            case 6: phone::setCoolFps(value); break;
            default: break;
        }
    }

    CCRect fpsSwitchRect(int index) {
        float const total = SPAM_COL_W * 4.f + SPAM_COL_GAP * 3.f;
        float const width = (total - SPAM_COL_GAP * static_cast<float>(FPS_PAGE_COUNT - 1)) / static_cast<float>(FPS_PAGE_COUNT);
        int position = index;
        for (int slot = 0; slot < FPS_PAGE_COUNT; ++slot) {
            if (FPS_PAGE_ORDER[slot] == index) {
                position = slot;
                break;
            }
        }
        return CCRect(spamColX(0) + static_cast<float>(position) * (width + SPAM_COL_GAP), FPS_SWITCH_Y, width, FPS_SWITCH_H);
    }
    CCRect bismuthTileRect(int index) {
        float const width = SPAM_COL_W * static_cast<float>(BISMUTH_SPAN[index]) + SPAM_COL_GAP * static_cast<float>(BISMUTH_SPAN[index] - 1);
        return CCRect(spamColX(BISMUTH_COL[index]), BISMUTH_ROW_Y[BISMUTH_ROW[index]], width, BISMUTH_ROW_H);
    }
    CCRect capInputRect() {
        return CCRect(spamColX(2), 60.f, SPAM_COL_W * 2.f + SPAM_COL_GAP, 22.f);
    }
    CCRect boostTileRect(int index) {
        if (index >= BOOST_CAP_FIRST) {
            float const total = SPAM_COL_W * 4.f + SPAM_COL_GAP * 3.f;
            float const cell = (total - 6.f * 4.f) / 7.f;
            return CCRect(spamColX(0) + static_cast<float>(index - BOOST_CAP_FIRST) * (cell + 4.f), 86.f, cell, BOOST_ROW_H);
        }
        float const width = static_cast<float>(BOOST_SPAN[index]) * SPAM_COL_W + static_cast<float>(BOOST_SPAN[index] - 1) * SPAM_COL_GAP;
        return CCRect(spamColX(BOOST_COL[index]), BOOST_ROW_Y[BOOST_ROW[index]], width, BOOST_ROW_H);
    }
    CCRect simpleMasterRect() { return CCRect(spamColX(0), SIMPLE_TOP_Y, SPAM_COL_W * 2.f + SPAM_COL_GAP, SIMPLE_TOP_H); }
    CCRect simpleBulkRect(int which) { return CCRect(spamColX(2 + which), SIMPLE_TOP_Y, SPAM_COL_W, SIMPLE_TOP_H); }
    CCRect simpleShadowRect() { return CCRect(spamColX(0), SIMPLE_SHADOW_Y, SPAM_COL_W * 4.f + SPAM_COL_GAP * 3.f, SIMPLE_SHADOW_H); }
    CCRect simpleOptRect(int index) { return CCRect(spamColX(index % 4), SIMPLE_ROW_Y[index / 4], SPAM_COL_W, SIMPLE_ROW_H); }
    CCRect fpsPresetRect(int index) {
        return CCRect(spamColX(index % 4), index < 4 ? FPS_PRESET_ROW0_Y : FPS_PRESET_ROW1_Y, SPAM_COL_W, FPS_PRESET_H);
    }

    constexpr float MODE_TICK_TILE_W = 150.f;
    constexpr float MODE_TICK_TILE_H = 100.f;
    constexpr float MODE_TICK_TILE_GAP = 10.f;
    constexpr float MODE_TICK_ROW_TOP = 290.f;
    constexpr float MODE_TICKS_HINT_Y = 308.f;

    CCRect modeTickCellRect(int index) {
        int const column = index % 4;
        int const row = index / 4;
        float const totalWidth = MODE_TICK_TILE_W * 4.f + MODE_TICK_TILE_GAP * 3.f;
        float const startX = CONTENT_X + (CONTENT_WIDTH - totalWidth) * 0.5f;
        return CCRect(
            startX + static_cast<float>(column) * (MODE_TICK_TILE_W + MODE_TICK_TILE_GAP),
            MODE_TICK_ROW_TOP - static_cast<float>(row) * (MODE_TICK_TILE_H + MODE_TICK_TILE_GAP) - MODE_TICK_TILE_H,
            MODE_TICK_TILE_W,
            MODE_TICK_TILE_H
        );
    }

    CCRect modeTickStepRect(int index, int which) {
        auto cell = modeTickCellRect(index);
        float const boxW = 42.f;
        float const boxH = 20.f;
        float const gapX = 16.f;
        float const totalWidth = boxW * 2.f + gapX;
        float const startX = cell.getMinX() + (cell.size.width - totalWidth) * 0.5f;
        float const x = startX + ((which % 2) == 0 ? 0.f : boxW + gapX);
        float const y = which < 2 ? cell.getMinY() + 30.f : cell.getMinY() + 6.f;
        return CCRect(x, y, boxW, boxH);
    }

    CCRect modeTickIconRect(int index) {
        auto cell = modeTickCellRect(index);
        return CCRect(cell.getMidX() - 9.f, cell.getMaxY() - 35.f, 18.f, 18.f);
    }

    CCRect modeTicksAutoRect() {
        return CCRect(CONTENT_RIGHT - 96.f, SETTINGS_HEADER_Y - 12.f, 96.f, 24.f);
    }

    CCRect logExpandRect() {
        return CCRect(LOG_EXPAND_X, COPY_Y, LOG_EXPAND_WIDTH, LOG_EXPAND_HEIGHT);
    }

    CCRect safeModeRect() {
        return CCRect(SAFE_MODE_X, COPY_Y - (SAFE_MODE_HEIGHT - COPY_HEIGHT) * 0.5f, SAFE_MODE_WIDTH, SAFE_MODE_HEIGHT);
    }

    CCRect logPaneRect() {
        return CCRect(LOG_X + 8.f, LOG_PANE_BOTTOM, LOG_WIDTH - 16.f, LOG_PANE_TOP - LOG_PANE_BOTTOM);
    }

    CCRect logViewCardRect() {
        return CCRect(LOG_VIEW_CARD_X, LOG_VIEW_CARD_Y, LOG_VIEW_CARD_WIDTH, LOG_VIEW_CARD_HEIGHT);
    }

    constexpr float CLOSE_HIT_GROW = 12.f;

    CCRect grownRect(CCRect const& rect, float amount) {
        return CCRect(rect.origin.x - amount, rect.origin.y - amount, rect.size.width + amount * 2.f, rect.size.height + amount * 2.f);
    }

    CCRect logViewCloseRect() {
        auto card = logViewCardRect();
        return CCRect(card.getMaxX() - 42.f, card.getMaxY() - 42.f, 28.f, 28.f);
    }

    CCRect logViewCloseHit() {
        return grownRect(logViewCloseRect(), CLOSE_HIT_GROW);
    }

    CCRect logViewListRect() {
        auto card = logViewCardRect();
        return CCRect(card.getMinX() + 8.f, card.getMinY() + 10.f, card.size.width - 16.f, card.size.height - 78.f);
    }

    CCRect creditsRect() {
        return CCRect(CONTENT_RIGHT - 20.f - 68.f, SETTINGS_HEADER_Y - 14.f, 68.f, 28.f);
    }

    CCRect floatToggleRect() {
        return CCRect(CONTENT_RIGHT - 20.f - 68.f - 8.f - 96.f, SETTINGS_HEADER_Y - 14.f, 96.f, 28.f);
    }

    CCRect floatLookRect() {
        return CCRect(CONTENT_RIGHT - 20.f - 68.f - 8.f - 96.f - 8.f - 84.f, SETTINGS_HEADER_Y - 14.f, 84.f, 28.f);
    }

    CCRect clickSoundRect() {
        float const right = isMobileHost() ? floatLookRect().getMinX() : CONTENT_RIGHT - 20.f - 68.f;
        return CCRect(right - 8.f - 110.f, SETTINGS_HEADER_Y - 14.f, 110.f, 28.f);
    }

    CCRect soundLibraryRect() {
        return CCRect(clickSoundRect().getMinX() - 8.f - 78.f, SETTINGS_HEADER_Y - 14.f, 78.f, 28.f);
    }

    CCRect creditsCardRect() {
        return CCRect(
            (DECK_WIDTH - CREDITS_CARD_WIDTH) * 0.5f,
            DECK_BOTTOM + (DECK_VIEW_HEIGHT - CREDITS_CARD_HEIGHT) * 0.5f,
            CREDITS_CARD_WIDTH,
            CREDITS_CARD_HEIGHT
        );
    }

    CCRect creditsCloseRect() {
        auto card = creditsCardRect();
        return CCRect(card.getMaxX() - 46.f, card.getMaxY() - 46.f, 30.f, 30.f);
    }

    CCRect creditsCloseHit() {
        return grownRect(creditsCloseRect(), CLOSE_HIT_GROW);
    }

    CCRect soundCardRect() {
        return CCRect(
            (DECK_WIDTH - SOUND_CARD_WIDTH) * 0.5f,
            DECK_BOTTOM + (DECK_VIEW_HEIGHT - SOUND_CARD_HEIGHT) * 0.5f,
            SOUND_CARD_WIDTH,
            SOUND_CARD_HEIGHT
        );
    }

    CCRect soundCloseRect() {
        auto card = soundCardRect();
        return CCRect(card.getMaxX() - 46.f, card.getMaxY() - 46.f, 30.f, 30.f);
    }

    CCRect soundCloseHit() {
        return grownRect(soundCloseRect(), CLOSE_HIT_GROW);
    }

    CCRect soundBarRect() {
        auto card = soundCardRect();
        return CCRect(card.getMinX() + 96.f, card.getMaxY() - 131.f, 196.f, 14.f);
    }

    CCRect soundBarHitRect() {
        auto bar = soundBarRect();
        return CCRect(bar.getMinX() - 10.f, bar.getMinY() - 12.f, bar.size.width + 20.f, bar.size.height + 24.f);
    }

    CCRect soundMinusRect() {
        auto card = soundCardRect();
        return CCRect(card.getMaxX() - 82.f, card.getMaxY() - 138.f, 28.f, 28.f);
    }

    CCRect soundPlusRect() {
        auto card = soundCardRect();
        return CCRect(card.getMaxX() - 48.f, card.getMaxY() - 138.f, 28.f, 28.f);
    }

    CCRect soundReleaseRect() {
        auto card = soundCardRect();
        return CCRect(card.getMinX() + 20.f, card.getMinY() + 11.f, 150.f, 26.f);
    }

    CCPoint soundValueCenter() {
        auto card = soundCardRect();
        return CCPoint(card.getMinX() + 331.f, card.getMaxY() - 124.f);
    }

    CCRect soundTabRect(int set) {
        auto card = soundCardRect();
        float const half = (SOUND_CARD_WIDTH - 40.f) * 0.5f;
        return CCRect(card.getMinX() + 20.f + static_cast<float>(set) * half, card.getMaxY() - 186.f, half, 32.f);
    }

    CCRect soundCellRect(int index) {
        auto card = soundCardRect();
        float const cellWidth = (SOUND_CARD_WIDTH - 40.f - SOUND_CELL_GAP * static_cast<float>(SOUND_COLUMNS - 1)) / static_cast<float>(SOUND_COLUMNS);
        int const column = index % SOUND_COLUMNS;
        int const row = index / SOUND_COLUMNS;
        return CCRect(
            card.getMinX() + 20.f + static_cast<float>(column) * (cellWidth + SOUND_CELL_GAP),
            card.getMaxY() - 228.f - static_cast<float>(row) * SOUND_CELL_PITCH,
            cellWidth,
            SOUND_CELL_H
        );
    }

    CCRect soundPulseRect(int pack) {
        auto card = soundCardRect();
        float const width = (SOUND_CARD_WIDTH - 40.f - SOUND_CELL_GAP * static_cast<float>(PULSE_PACKS - 1)) / static_cast<float>(PULSE_PACKS);
        return CCRect(card.getMinX() + 20.f + static_cast<float>(pack) * (width + SOUND_CELL_GAP), card.getMaxY() - 428.f, width, 32.f);
    }

    CCRect configButtonRect(int index) {
        float const inner = CONTENT_WIDTH - 32.f;
        float const statusWidth = 190.f;
        float const width = (inner - statusWidth - 3.f * CONFIG_BUTTON_GAP) / 4.f;
        float const x = CONTENT_X + 16.f + static_cast<float>(index) * (width + CONFIG_BUTTON_GAP);
        return CCRect(x, CONFIG_BUTTON_Y - CONFIG_BUTTON_HEIGHT * 0.5f, width, CONFIG_BUTTON_HEIGHT);
    }

    CCRect swatchRect(int index) {
        int const column = index % THEMES_PER_ROW;
        int const row = index / THEMES_PER_ROW;
        float const centerX = SWATCH_X + static_cast<float>(column) * SWATCH_PITCH;
        float const centerY = SWATCH_Y - static_cast<float>(row) * SWATCH_ROW_PITCH;
        return CCRect(
            centerX - SWATCH_HIT * 0.5f,
            centerY - SWATCH_HIT * 0.5f,
            SWATCH_HIT,
            SWATCH_HIT
        );
    }

    CCRect settingsCellRect(int index) {
        float const innerWidth = CONTENT_WIDTH - 32.f;
        if (index == 0 || index == 3) {
            float const width = (innerWidth - SETTINGS_CELL_GAP) * 0.5f;
            float const x = CONTENT_X + 16.f + (index == 3 ? width + SETTINGS_CELL_GAP : 0.f);
            return CCRect(x, SETTINGS_ROW_Y[0] - 22.f, width, 44.f);
        }
        int const column = index - 1;
        return CCRect(
            CONTENT_X + 16.f + static_cast<float>(column) * (SETTINGS_CELL_WIDTH + SETTINGS_CELL_GAP),
            SETTINGS_ROW_Y[1] - 22.f,
            SETTINGS_CELL_WIDTH,
            44.f
        );
    }

    CCRect settingsStepRect(int cell, bool plus) {
        auto rect = settingsCellRect(cell);
        float const size = 26.f;
        float const right = rect.getMaxX() - 14.f;
        float x = plus ? right - size : right - size * 2.f - 8.f;
        return CCRect(x, rect.getMidY() - size * 0.5f, size, size);
    }

    char const* stageName(int index) {
        static char const* names[STAGE_TABLE_SIZE] = {
            "tight", "quick", "steady", "flow", "deep", "wide", "max", "ultra", "raw",
        };
        if (index < 0 || index >= STAGE_TABLE_SIZE) {
            return "unknown";
        }
        return names[index];
    }

    char const* stageLabelAt(int index) {
        if (index >= 0 && index < STAGE_TABLE_SIZE) {
            return stageName(index);
        }
        static char const* customNames[CUSTOM_STAGE_LIMIT] = { "c1", "c2", "c3", "c4" };
        loadCustomStages();
        int custom = index - STAGE_TABLE_SIZE;
        if (custom >= 0 && custom < static_cast<int>(g_customStages.size()) && custom < CUSTOM_STAGE_LIMIT) {
            return customNames[custom];
        }
        return "?";
    }

    std::string stageTitleAt(int index) {
        if (index >= STAGE_TABLE_SIZE) {
            return fmt::format("custom {}", index - STAGE_TABLE_SIZE + 1);
        }
        return stageLabelAt(index);
    }

    std::string stageKeySetting(int stageIndex) {
        if (stageIndex >= 0 && stageIndex < STAGE_TABLE_SIZE) {
            return fmt::format("keybind-stage-{}", stageName(stageIndex));
        }
        int customIndex = stageIndex - STAGE_TABLE_SIZE;
        if (customIndex >= 0 && customIndex < CUSTOM_STAGE_LIMIT) {
            return fmt::format("keybind-stage-c{}", customIndex + 1);
        }
        return {};
    }

    std::string stageKeyText(int stageIndex) {
        auto settingName = stageKeySetting(stageIndex);
        if (settingName.empty()) {
            return "unbound";
        }
        return lowercaseText(keybindList(settingName));
    }

    bool keybindOnSetting(std::string_view settingName, Keybind const& candidate) {
        auto keybinds = Mod::get()->getSettingValue<std::vector<Keybind>>(settingName);
        for (auto const& keybind : keybinds) {
            if (keybind == candidate) {
                return true;
            }
        }
        return false;
    }

    std::string keybindOwnerName(Keybind const& candidate, std::string const& ignoredSetting) {
        if (ignoredSetting != KEYBIND_STAGE && keybindOnSetting(KEYBIND_STAGE, candidate)) {
            return "cycle stages";
        }
        if (ignoredSetting != KEYBIND_TERMINAL && keybindOnSetting(KEYBIND_TERMINAL, candidate)) {
            return "control panel";
        }
        constexpr std::pair<char const*, char const*> extraKeybinds[] = {
            { KEYBIND_CLICK_P1, "player 1 click" },
            { KEYBIND_CLICK_P2, "player 2 click" },
            { KEYBIND_STAGE_PREV, "previous stage" },
            { KEYBIND_CLICK_SOUND, "toggle click sound" },
            { KEYBIND_PERF_PROTECTION, "toggle performance protection" },
            { KEYBIND_SPAM, "toggle spam assist" },
            { KEYBIND_PATH, "toggle path assist" },
        };
        for (auto const& [settingName, ownerName] : extraKeybinds) {
            if (ignoredSetting != settingName && keybindOnSetting(settingName, candidate)) {
                return ownerName;
            }
        }
        for (int stageIndex = 0; stageIndex < STAGE_TABLE_SIZE + CUSTOM_STAGE_LIMIT; ++stageIndex) {
            auto settingName = stageKeySetting(stageIndex);
            if (settingName.empty() || settingName == ignoredSetting) {
                continue;
            }
            if (keybindOnSetting(settingName, candidate)) {
                return fmt::format("stage: {}", stageTitleAt(stageIndex));
            }
        }
        return {};
    }

    void fitLabelToWidth(CCLabelBMFont* label, float maxWidth) {
        if (!label || maxWidth <= 0.f) {
            return;
        }
        float width = label->getContentSize().width * label->getScale();
        if (width > maxWidth && width > 0.f) {
            label->setScale(label->getScale() * maxWidth / width);
        }
    }
    void spamSetText(CCLabelBMFont* label, std::string const& text, float baseScale, float maxWidth, float maxHeight = 0.f) {
        if (!label) {
            return;
        }
        std::string const shown = loc(text);
        if (shown == label->getString()) {
            return;
        }
        label->setString(shown.c_str());
        label->setScale(baseScale * getUIFontScale());
        fitLabelToWidth(label, maxWidth);
        if (maxHeight > 0.f) {
            float const height = label->getContentSize().height * label->getScale();
            if (height > maxHeight && height > 0.f) {
                label->setScale(label->getScale() * maxHeight / height);
            }
        }
    }
    CCNode* makeDeckButton(CCNode* parent, CCRect const& rect, std::string const& text, bool isFilled, bool useDisplayFont, float fontScale, bool isTinted = false) {
        auto* button = CCNode::create();
        button->setContentSize(CCSize(rect.size.width, rect.size.height));
        button->setAnchorPoint(CCPoint(0.5f, 0.5f));
        button->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));

        ccColor4F transparent = color4(0, 0, 0, 0);
        auto* background = makeDrawNode();
        float radius = std::min(rect.size.height * 0.25f, 7.f);
        if (isFilled) {
            drawCurvedRect(background, CCRect(0.f, 0.f, rect.size.width, rect.size.height), radius, color4(accentColor(), 238), panelTint(44), 1.f);
        }
        else if (isTinted) {
            drawCurvedRect(background, CCRect(0.f, 0.f, rect.size.width, rect.size.height), radius, color4(accentColor(), 18), color4(accentColor(), 112), 1.f);
        }
        else {
            drawCurvedRect(background, CCRect(0.f, 0.f, rect.size.width, rect.size.height), radius, panelTint(6), panelTint(20), 1.f);
        }
        button->addChild(background);

        ccColor3B labelTint = softTextColor();
        if (isFilled) {
            labelTint = secondaryColor();
        }
        else if (isTinted) {
            labelTint = lightSurface() ? accentColor() : secondaryColor();
        }
        if (auto* label = makeLabel(text, useDisplayFont, fontScale, labelTint)) {
            fitLabelToWidth(label, rect.size.width - 10.f);
            float const labelHeight = label->getContentSize().height * label->getScale();
            float const maxHeight = rect.size.height - 6.f;
            if (labelHeight > maxHeight && labelHeight > 0.f) {
                label->setScale(label->getScale() * maxHeight / labelHeight);
            }
            label->setPosition(CCPoint(rect.size.width * 0.5f, rect.size.height * 0.5f));
            button->addChild(label);
        }
        parent->addChild(button, 4);
        return button;
    }

    float perceivedLight(ccColor3B color) {
        return 0.299f * color.r + 0.587f * color.g + 0.114f * color.b;
    }

    ccColor3B helpFill() {
        ccColor3B const accent = accentColor();
        float const surface = perceivedLight(getUISurfaceColor());
        if (std::abs(perceivedLight(accent) - surface) >= 90.f) {
            return accent;
        }
        float const goal = surface < 128.f ? 255.f : 0.f;
        auto const mix = [goal](GLubyte value) {
            return static_cast<GLubyte>(value + (goal - value) * 0.6f);
        };
        return ccColor3B{ mix(accent.r), mix(accent.g), mix(accent.b) };
    }

    ccColor3B helpInk() {
        return perceivedLight(helpFill()) > 140.f ? ccColor3B{ 12, 12, 16 } : ccColor3B{ 255, 255, 255 };
    }

    void highlightHelp(CCNode* button) {
        if (!button) {
            return;
        }
        CCSize const size = button->getContentSize();
        ccColor3B const fill = helpFill();
        ccColor4F const none = { 0.f, 0.f, 0.f, 0.f };
        bool const glassStyle = getUIGlass();
        auto* disc = makeDrawNode();
        drawCurvedRectFlat(disc, CCRect(0.f, 0.f, size.width, size.height), 10.f, color4(fill, glassStyle ? 222 : 255), glassStyle ? color4(255, 255, 255, 190) : color4(fill, 255), 1.f);
        if (glassStyle) {
            disc->drawSegment(CCPoint(8.f, size.height - 3.f), CCPoint(size.width - 8.f, size.height - 3.f), 1.f, { 1.f, 1.f, 1.f, 0.55f });
        }
        button->addChild(disc, 1);
        auto* ring = makeDrawNode();
        float const halfW = size.width * 0.5f + 2.f;
        float const halfH = size.height * 0.5f + 2.f;
        drawCurvedRectFlat(ring, CCRect(-halfW, -halfH, halfW * 2.f, halfH * 2.f), 12.f, none, color4(fill, 210), 1.5f);
        ring->setPosition(CCPoint(size.width * 0.5f, size.height * 0.5f));
        button->addChild(ring, 1);
        if (!potatoMode()) {
            ring->runAction(CCRepeatForever::create(CCSequence::create(
                CCEaseSineInOut::create(CCScaleTo::create(0.7f, 1.08f)),
                CCEaseSineInOut::create(CCScaleTo::create(0.7f, 1.f)),
                nullptr
            )));
        }
        if (auto* mark = makeLabel("?", true, 0.7f, helpInk())) {
            mark->setPosition(CCPoint(size.width * 0.5f, size.height * 0.5f));
            button->addChild(mark, 2);
        }
    }

    constexpr int HEADER_BACK_TAG = 77;

    void styleHeaderButton(CCNode* button, CCLabelBMFont* label, bool on) {
        if (!button) {
            return;
        }
        if (auto* back = typeinfo_cast<CCDrawNode*>(button->getChildByTag(HEADER_BACK_TAG))) {
            glass::clear(back);
            CCRect const local(0.f, 0.f, button->getContentSize().width, button->getContentSize().height);
            if (on) {
                drawCurvedRect(back, local, 12.f, color4(accentColor(), 56), color4(accentColor(), 210), 1.f);
            }
            else {
                drawCurvedRect(back, local, 12.f, panelTint(10), panelTint(30), 1.f);
            }
        }
        if (label) {
            label->setColor(on ? accentColor() : softTextColor());
        }
    }

    void styleSafeModeButton(CCNode* button, CCLabelBMFont* label, bool on) {
        if (!button) {
            return;
        }
        if (auto* back = typeinfo_cast<CCDrawNode*>(button->getChildByTag(HEADER_BACK_TAG))) {
            glass::clear(back);
            CCRect const local(0.f, 0.f, button->getContentSize().width, button->getContentSize().height);
            if (on) {
                drawCurvedRect(back, local, 14.f, color4(accentColor(), 120), color4(accentColor(), 255), 2.5f);
            }
            else {
                drawCurvedRect(back, local, 14.f, color4(warningColor(), 40), color4(warningColor(), 230), 2.f);
            }
        }
        if (label) {
            label->setColor(on ? accentColor() : warningColor());
        }
    }

    CCNode* makeToggleButton(CCNode* parent, CCRect const& rect, char const* text, CCLabelBMFont** labelOut, bool on) {
        auto* button = CCNode::create();
        button->setContentSize(CCSize(rect.size.width, rect.size.height));
        button->setAnchorPoint(CCPoint(0.5f, 0.5f));
        button->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
        auto* back = makeDrawNode();
        button->addChild(back, 0, HEADER_BACK_TAG);
        CCLabelBMFont* made = nullptr;
        if (auto* label = makeLabel(text, false, SETTINGS_BUTTON_SCALE, softTextColor())) {
            label->setPosition(CCPoint(rect.size.width * 0.5f, rect.size.height * 0.5f));
            fitLabelToWidth(label, rect.size.width - 14.f);
            button->addChild(label, 1);
            made = label;
            if (labelOut) {
                *labelOut = label;
            }
        }
        parent->addChild(button, 4);
        styleHeaderButton(button, made, on);
        return button;
    }

    CCNode* makeStepButton(CCNode* parent, CCRect const& rect, bool pointsForward) {
        auto* button = CCNode::create();
        button->setContentSize(CCSize(rect.size.width, rect.size.height));
        button->setAnchorPoint(CCPoint(0.5f, 0.5f));
        button->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));

        auto* background = makeDrawNode();

        float midX = rect.size.width * 0.5f;
        float midY = rect.size.height * 0.5f;
        drawCurvedRect(
            background,
            CCRect(0.f, 0.f, rect.size.width, rect.size.height),
            6.f,
            panelTint(6),
            panelTint(18),
            1.f
        );

        CCPoint top = CCPoint(pointsForward ? midX - 3.5f : midX + 3.5f, midY + 8.f);
        CCPoint tip = CCPoint(pointsForward ? midX + 4.5f : midX - 4.5f, midY);
        CCPoint bottom = CCPoint(pointsForward ? midX - 3.5f : midX + 3.5f, midY - 8.f);
        background->drawSegment(top, tip, 2.f, color4(softTextColor(), 245));
        background->drawSegment(tip, bottom, 2.f, color4(softTextColor(), 245));
        button->addChild(background);
        parent->addChild(button, 4);
        return button;
    }

    std::string singleLineLog(std::string text) {
        for (auto& character : text) {
            if (character == '\n' || character == '\r' || character == '\t') {
                character = ' ';
            }
        }
        constexpr size_t MAX_LENGTH = 30;
        if (text.size() > MAX_LENGTH) {
            text.resize(MAX_LENGTH - 3);
            text += "...";
        }
        return text;
    }

    std::string fitLogLine(CCLabelBMFont* label, std::string text, float maxWidth) {
        if (!label) {
            return text;
        }
        label->setString(text.c_str());
        if (label->getContentSize().width * label->getScale() <= maxWidth) {
            return text;
        }
        while (text.size() > 3) {
            text.pop_back();
            std::string candidate = text + "...";
            label->setString(candidate.c_str());
            if (label->getContentSize().width * label->getScale() <= maxWidth) {
                return candidate;
            }
        }
        label->setString("");
        return {};
    }

    void renderLogRows(
        CCLabelBMFont* const* labels,
        int rowCount,
        std::vector<std::string> const& logs,
        int scroll,
        float maxWidth,
        float baseScale,
        bool markLatest
    ) {
        int const newest = static_cast<int>(logs.size()) - 1 - scroll;
        for (int row = 0; row < rowCount; ++row) {
            auto* label = labels[row];
            if (!label) {
                continue;
            }
            int const entry = newest - (rowCount - 1 - row);
            if (entry < 0 || entry >= static_cast<int>(logs.size())) {
                label->setString("");
                continue;
            }
            std::string text = singleLineLog(logs[static_cast<size_t>(entry)]);
            bool const isLatest = markLatest && scroll <= 0 && row == rowCount - 1;
            text = (isLatest ? "> " : "  ") + text;
            fitLogLine(label, text, maxWidth);
            bool lowPriority = text.find("host os") != std::string::npos
                || text.find("loader") != std::string::npos
                || text.find("version check") != std::string::npos;
            label->setScale(isLatest ? baseScale : (lowPriority ? baseScale * 0.88f : baseScale * 0.97f));
            label->setColor(isLatest ? (lightSurface() ? accentColor() : secondaryColor()) : logTextColor());
            label->setOpacity(isLatest ? 255 : (lowPriority ? 150 : 232));
        }
    }

    void drawLogScrollbar(CCDrawNode* node, CCRect const& track, int total, int visible, float scroll) {
        if (!node || total <= visible || track.size.height <= 4.f) {
            return;
        }
        float const top = track.getMaxY();
        float const bottom = track.getMinY();
        float const height = top - bottom;
        float const thumbH = std::max(14.f, height * static_cast<float>(visible) / static_cast<float>(total));
        int const maxScroll = std::max(0, total - visible);
        float const progress = maxScroll > 0 ? std::clamp(scroll / static_cast<float>(maxScroll), 0.f, 1.f) : 0.f;
        float const thumbTop = top - (height - thumbH) * (1.f - progress);
        float const x = track.getMidX();
        node->drawSegment(CCPoint(x, bottom), CCPoint(x, top), 3.f, panelTint(20));
        node->drawSegment(CCPoint(x, thumbTop - thumbH), CCPoint(x, thumbTop), 3.f, color4(accentColor(), 150));
    }

    template <class T>
    T* findDescendant(CCNode* node) {
        if (!node) {
            return nullptr;
        }
        if (auto* match = childByType<T>(node)) {
            return match;
        }
        if (auto* children = node->getChildren()) {
            for (unsigned int index = 0; index < children->count(); ++index) {
                auto* child = static_cast<CCNode*>(children->objectAtIndex(index));
                if (!child) {
                    continue;
                }
                if (auto* match = findDescendant<T>(child)) {
                    return match;
                }
            }
        }
        return nullptr;
    }

    bool editorSceneActive(CCScene* scene) {
        if (!scene) {
            return false;
        }
        if (scene == g_currentScene) {
            return g_currentSceneIsEditor;
        }
        return findDescendant<LevelEditorLayer>(scene) != nullptr;
    }

    bool inEditor() {
        if (g_inEditor) {
            return true;
        }
        auto* manager = GameManager::get();
        if (manager && manager->m_playLayer) {
            return false;
        }
        return editorSceneActive(CCScene::get());
    }

    constexpr char const* TUTORIAL_DONE_KEY = "tutorial-done";
    constexpr float TUTORIAL_CARD_W = 540.f;

    constexpr int TF_NONE = -1;
    constexpr int TF_LOGO = 0;
    constexpr int TF_HEADER = 1;
    constexpr int TF_DISMISS = 2;
    constexpr int TF_TAB0 = 3;
    constexpr int TF_TAB1 = 4;
    constexpr int TF_TAB2 = 5;
    constexpr int TF_LOGPANE = 6;
    constexpr int TF_COPY = 7;
    constexpr int TF_STAGETRACK = 8;
    constexpr int TF_CUSTOM = 9;
    constexpr int TF_SLIDER = 10;
    constexpr int TF_SWATCHES = 11;
    constexpr int TF_CONFIG = 12;
    constexpr int TF_TAB3 = 13;
    constexpr int TF_TAB4 = 14;
    constexpr int TF_HELP = 15;
    constexpr int TF_LANG = 16;
    constexpr int TF_SIDEBAR = 17;
    constexpr int TF_TAB5 = 18;
    constexpr int TF_FOOTER = 19;
    constexpr int TF_FPSBOX = 20;
    constexpr int TF_SIMPLEBOX = 21;
    constexpr int TF_BOOSTBOX = 22;
    constexpr int TF_SWITCHES = 23;

    int tutorialTabFor(int kind) {
        if (kind >= TF_TAB0 && kind <= TF_TAB2) { return kind - TF_TAB0; }
        if (kind == TF_TAB3) { return 3; }
        if (kind == TF_TAB4) { return 4; }
        if (kind == TF_TAB5) { return 5; }
        return -1;
    }

    enum class DemoKind { Button, Active, Switch, Bar, Colors };

    struct Demo {
        DemoKind kind;
        std::string caption;
        std::string note;
        float value = 0.f;
    };

    constexpr int DEMO_COLUMNS = 4;
    constexpr float DEMO_ROW_H = 54.f;

    struct TutorialStep {
        std::string title;
        int tab;
        std::vector<std::string> lines;
        int cursor;
        bool tap;
        int focus;
        int cursor2;
        std::vector<Demo> demos {};
    };

    float tutorialDemoHeight(size_t count) {
        return count == 0 ? 0.f : DEMO_ROW_H * static_cast<float>((count + DEMO_COLUMNS - 1) / DEMO_COLUMNS) + 8.f;
    }

    std::vector<TutorialStep> tutorialSteps() {
        bool const mobile = isMobileHost();
        std::string const lang = Mod::get()->getSettingValue<std::string>("ui-language");
        bool const es = lang == "es";
                auto T = [es](char const* en, char const* sp) { return es ? std::string(sp) : std::string(en); };
        std::vector<TutorialStep> steps;
        steps.push_back({ T("welcome to AfterDav", "bienvenido a AfterDav"), -1, {
            T("AfterDav fixes your early clicks so they land", "AfterDav corrige tus clics adelantados para que"),
            T("accurately. this quick tour follows the menu on the", "caigan con precisión. este recorrido sigue el menú de la"),
            T("left, one section at a time. you can skip it now.", "izquierda, sección por sección. puedes saltarlo ahora."),
            T("new: frame extrapolation and three turbo modules in the fps tab.", "nuevo: extrapolación de frames y tres módulos turbo en la pestaña fps."),
        }, TF_NONE, false, TF_LOGO, TF_NONE });
        steps.push_back({ T("the side menu", "el menú lateral"), -1, {
            T("every section of AfterDav lives in the menu on the left.", "cada sección de AfterDav está en el menú de la izquierda."),
            T("tap a name to open it, or drag along the menu to switch.", "toca un nombre para abrirla, o arrastra por el menú para cambiar."),
            T("order: stage, modes, spam, fps, log and settings.", "orden: etapa, modos, spam, fps, registro y ajustes."),
            T("the tour goes through them in that same order.", "este recorrido las explica en ese mismo orden."),
        }, TF_NONE, false, TF_SIDEBAR, TF_NONE });
        steps.back().demos = {
            { DemoKind::Active, "stage", T("selected section", "sección abierta") },
            { DemoKind::Button, "modes", T("tap to open", "toca para abrir") },
            { DemoKind::Button, "fps", T("performance", "rendimiento") },
            { DemoKind::Button, "settings", T("look and sound", "aspecto y sonido") },
        };
        steps.push_back({ T("quick buttons", "botones rápidos"), -1, {
            T("three buttons sit at the bottom of the side menu.", "tres botones están al fondo del menú lateral."),
            T("mini shrinks the panel into a small floating card.", "mini encoge el panel en una tarjeta flotante."),
            T("conf opens the full customization window.", "conf abre la ventana completa de personalización."),
            T("EN / ES switches the language of the whole panel.", "EN / ES cambia el idioma de todo el panel."),
        }, TF_NONE, false, TF_FOOTER, TF_NONE });
        steps.back().demos = {
            { DemoKind::Button, "mini", T("small card", "tarjeta pequeña") },
            { DemoKind::Button, "conf", T("customize", "personalizar") },
            { DemoKind::Button, es ? "EN" : "ES", T("language", "idioma") },
        };
        steps.push_back({ T("the panel", "el panel"), -1, {
            T("the game pauses while this panel is open.", "el juego se pausa mientras este panel está abierto."),
            mobile ? T("close it any time with the x in the top right.", "ciérralo cuando quieras con la x de arriba a la derecha.")
                   : (es ? fmt::format("ciérralo con la x o con {}.", panelKey()) : fmt::format("close it with the x or {}.", panelKey())),
            T("the pill up top shows whether the buffer is on.", "la etiqueta de arriba indica si el buffer está activo."),
            T("? explains the section you are on.", "? explica la sección en la que estás."),
            T("tap the AfterDav logo any time to replay this tour.", "toca el logo de AfterDav para repetir este recorrido."),
        }, TF_DISMISS, false, TF_HEADER, TF_NONE });
        steps.back().demos = {
            { DemoKind::Active, "buffer on", T("buffer status", "estado del buffer") },
            { DemoKind::Active, "?", T("section help", "ayuda de la sección") },
            { DemoKind::Button, "x", T("close panel", "cerrar panel") },
        };
        steps.push_back({ T("stage", "etapa"), -1, {
            T("a stage is how far AfterDav may delay a click to fix it.", "una etapa es cuánto puede retrasar AfterDav un clic para corregirlo."),
            T("the numbers are ticks: 4 ticks is one frame at 60 fps.", "los números son ticks: 4 ticks es un frame a 60 fps."),
            T("a higher stage can correct earlier clicks.", "una etapa más alta corrige clics más adelantados."),
            mobile ? T("tap a stage to switch to it.", "toca una etapa para cambiar a ella.")
                   : (es ? fmt::format("toca una etapa para cambiar, o pulsa {} para rotar.", stageKey()) : fmt::format("tap a stage to switch, or press {} to cycle.", stageKey())),
            T("the last stage is off, so your clicks are left untouched.", "la última etapa está apagada: tus clics no se tocan."),
        }, TF_TAB1, true, TF_STAGETRACK, TF_NONE });
        steps.back().demos = {
            { DemoKind::Button, "tight", T("low delay", "poco retraso") },
            { DemoKind::Active, "flow", T("selected", "elegida") },
            { DemoKind::Button, "ultra", T("high delay", "mucho retraso") },
            { DemoKind::Button, "raw", T("last stage", "última etapa") },
        };
        steps.push_back({ T("custom stages", "etapas personalizadas"), 1, {
            T("tap + custom to copy the selected stage (up to 4).", "toca + custom para copiar la etapa elegida (hasta 4)."),
            T("then drag the slider, tap the number and type, or use", "luego arrastra la barra, toca el número y escribe, o usa"),
            T("-5 / -1 / +1 / +5 to set the delay for all and wave.", "-5 / -1 / +1 / +5 para fijar el retraso de todos y de wave."),
            T("remove deletes the selected custom stage.", "quitar borra la etapa personalizada elegida."),
            T("going over 120 ticks may lag or work worse.", "pasar de 120 ticks puede dar lag o funcionar peor."),
        }, TF_CUSTOM, false, TF_CUSTOM, TF_SLIDER });
        steps.back().demos = {
            { DemoKind::Button, "+ custom", T("new stage", "nueva etapa") },
            { DemoKind::Button, "remove", T("delete it", "la borra") },
            { DemoKind::Button, "-5", T("less ticks", "menos ticks") },
            { DemoKind::Button, "+5", T("more ticks", "más ticks") },
            { DemoKind::Bar, "", T("drag to set", "arrastra para fijar"), 0.4f },
        };
        steps.push_back({ T("orb buffer and hazard", "orb buffer y peligros"), 1, {
            T("each switch has YES and NO: the filled one is active.", "cada interruptor tiene SÍ y NO: el relleno es el activo."),
            T("orb buffer holds its own delay: set it with the bar or -5 / +5.", "orb buffer tiene su propio retraso: usa la barra o -5 / +5."),
            T("hazard tracking predicts hazards that are moving.", "hazard predice los peligros que se mueven."),
            T("pick tight to ultra to set how far it looks. raw does not predict.", "elige de tight a ultra cuánto mira. raw no predice."),
        }, TF_NONE, false, TF_SWITCHES, TF_NONE });
        steps.back().demos = {
            { DemoKind::Switch, "", T("on", "encendido"), 1.f },
            { DemoKind::Switch, "", T("off", "apagado") },
            { DemoKind::Bar, "", T("orb ticks", "ticks de orb"), 0.25f },
            { DemoKind::Active, "flow", T("hazard stage", "etapa de hazard") },
        };
        steps.push_back({ T("modes", "modos"), 3, {
            T("ticks per mode lets each vehicle use its own delay.", "ticks por modo deja que cada vehículo use su propio retraso."),
            T("cube, ship, ball, ufo, wave, robot, spider and swing.", "cube, nave, ball, ufo, wave, robot, spider y swing."),
            T("auto means it follows the current stage.", "auto significa que sigue la etapa actual."),
            T("top row -5 / +5, bottom row - / +, tap a tile for auto.", "arriba -5 / +5, abajo - / +, toca un recuadro para auto."),
        }, TF_NONE, false, TF_TAB3, TF_NONE });
        steps.back().demos = {
            { DemoKind::Button, "cube", T("auto: follows", "auto: sigue etapa") },
            { DemoKind::Active, "wave", T("own delay", "retraso propio") },
            { DemoKind::Button, "-5", T("top row", "fila de arriba") },
            { DemoKind::Button, "+", T("bottom row", "fila de abajo") },
        };
        TutorialStep spamStep{ T("spam assist", "asistente de spam"), 4, {
            T("spam assist clicks for you at a steady, even rate.", "el asistente de spam clickea por ti a un ritmo constante."),
            T("hold your spam and it takes over. stop and you", "mantén tu spam y toma el control. al parar,"),
            T("get the button back right away.", "recuperas el botón al instante."),
            T("trigger cps is how fast you must spam to start it (3 to 50).", "cps de activación: qué tan rápido debes spamear para iniciarlo (3 a 50)."),
            T("each mode tile turns it on or off and sets its cps.", "cada recuadro de modo lo activa o apaga y fija sus cps."),
        }, TF_NONE, false, TF_TAB4, TF_NONE };
        spamStep.demos = {
            { DemoKind::Active, "wave", T("filled: on", "relleno: activo") },
            { DemoKind::Button, "ship", T("off", "apagado") },
            { DemoKind::Bar, "", T("trigger cps", "cps de activación"), 0.3f },
        };
        if (!mobile) {
            spamStep.lines.push_back(T("f7 (default) turns spam assist on or off anywhere.", "f7 (por defecto) activa o apaga el spam assist en cualquier lugar."));
        }
        steps.push_back(spamStep);
        steps.push_back({ T("fps: resolution", "fps: resolución"), -1, {
            T("this section helps the game run smoother on weak devices.", "esta sección ayuda a que el juego corra más fluido en equipos flojos."),
            T("it has three pages. the buttons at the bottom switch them.", "tiene tres páginas. los botones de abajo cambian entre ellas."),
            T("resolution draws the game smaller, from 100% down to 20%.", "resolución dibuja el juego más pequeño, de 100% a 20%."),
            T("use - / + or a preset. fewer pixels means more fps.", "usa - / + o un preset. menos píxeles significa más fps."),
            T("blurry smooths it, pixelated keeps hard pixels, mixed blends.", "borroso suaviza, pixelado deja píxeles duros, mixto combina."),
            T("msaa 4x smooths jagged edges (pc only). 100% changes nothing.", "msaa 4x suaviza bordes dentados (solo pc). 100% no cambia nada."),
        }, TF_TAB5, true, TF_FPSBOX, TF_NONE });
        steps.back().demos = {
            { DemoKind::Button, "-", T("lower", "bajar") },
            { DemoKind::Bar, "", T("resolution 70%", "resolución 70%"), 0.62f },
            { DemoKind::Button, "+", T("raise", "subir") },
            { DemoKind::Button, "50%", T("preset", "preset") },
            { DemoKind::Active, "blurry", T("smooth", "suaviza") },
            { DemoKind::Button, "pixelated", T("hard pixels", "píxeles duros") },
            { DemoKind::Button, "mixed", T("both", "combina") },
            { DemoKind::Button, "msaa 4x", T("pc only", "solo pc") },
        };
        steps.push_back({ T("fps: simple mode", "fps: modo simple"), 5, {
            T("simple mode removes what you do not need, to gain fps.", "el modo simple quita lo que no necesitas para ganar fps."),
            T("the big button turns it on or off. while it is off nothing changes.", "el botón grande lo activa o apaga. apagado no cambia nada."),
            T("pick what to remove: player, effect or level particles, icon or fade trail, rings, impacts, spawn fx.", "elige qué quitar: partículas de jugador, efectos o nivel, trail de icono o fade, anillos, impactos, spawn fx."),
            T("better culling skips drawing effects that are off screen.", "mejor culling evita dibujar efectos que están fuera de pantalla."),
            T("the wave trail stays visible. hide wave trail removes it if you want.", "el trail del wave se queda visible. ocultar wave lo quita si quieres."),
            T("all but wave picks everything except the wave. none clears all.", "todo menos wave elige todo menos el wave. ninguno limpia todo."),
            T("every option works alone, so you can pick only one.", "cada opción funciona sola, así que puedes elegir solo una."),
        }, TF_NONE, false, TF_SIMPLEBOX, TF_NONE });
        steps.back().demos = {
            { DemoKind::Active, T("simple mode", "modo simple"), T("main switch", "botón principal") },
            { DemoKind::Button, T("all but wave", "todo menos wave"), T("select all", "elegir todo") },
            { DemoKind::Button, T("none", "ninguno"), T("clear", "limpiar") },
            { DemoKind::Active, T("better culling", "mejor culling"), T("filled: on", "relleno: activo") },
            { DemoKind::Button, T("hide wave trail", "ocultar wave"), T("off", "apagado") },
            { DemoKind::Button, "shadow mode", T("layout view", "vista layout") },
        };
        steps.push_back({ T("fps: boost", "fps: boost"), 5, {
            T("boost has the heavy level tools. every tile works alone.", "boost tiene las herramientas para niveles pesados. cada recuadro funciona solo."),
            T("frame extrapolation skips drawing some frames and moves the last one with the camera.", "la extrapolación de frames omite dibujar algunos frames y mueve el último con la cámara."),
            T("ratio sets how many frames share one real frame. auto does it only when the game is slow.", "ratio fija cuántos frames comparten un frame real. auto lo hace solo cuando el juego va lento."),
            T("dynamic res lowers the resolution by itself under load and raises it back. floor is its lowest value.", "res dinámica baja la resolución sola bajo carga y la sube de nuevo. mínimo es su valor más bajo."),
            T("particle budget draws only a few particle systems per frame. limit sets how many.", "el límite de partículas dibuja solo unos pocos sistemas por frame. tope fija cuántos."),
            T("auto lite hides effects by itself when the game is slow and brings them back after.", "auto lite oculta efectos solo cuando el juego va lento y los devuelve después."),
        }, TF_NONE, false, TF_BOOSTBOX, TF_NONE });
        steps.back().demos = {
            { DemoKind::Active, T("extrapolation", "extrapolación"), T("on", "activo") },
            { DemoKind::Button, T("dynamic resolution", "resolución dinámica"), T("off", "apagado") },
            { DemoKind::Button, "auto lite", T("off", "apagado") },
            { DemoKind::Bar, "", T("ratio / floor / limit", "ratio / mínimo / tope"), 0.5f },
        };
        TutorialStep logStep{ T("log", "registro"), -1, {
            T("a live feed of what AfterDav is doing:", "un registro en vivo de lo que hace AfterDav:"),
            T("stage changes, predictions and update checks.", "cambios de etapa, predicciones y actualizaciones."),
            T("copy puts the whole log on your clipboard.", "copiar pasa todo el registro al portapapeles."),
            T("the chips at the bottom show which extras are on:", "las etiquetas de abajo muestran qué extras están activos:"),
            T("console, wave and path.", "consola, wave y ruta."),
        }, TF_TAB0, true, TF_LOGPANE, TF_COPY };
        logStep.demos = {
            { DemoKind::Button, "copy", T("copy the log", "copia el registro") },
            { DemoKind::Active, "console", T("extra on", "extra activo") },
            { DemoKind::Button, "wave", T("extra off", "extra apagado") },
            { DemoKind::Button, "path", T("extra off", "extra apagado") },
        };
        if (!mobile) {
            logStep.lines.push_back(T("terminal opens the log in its own window.", "terminal abre el registro en su propia ventana."));
        }
        steps.push_back(logStep);
        steps.push_back({ T("settings", "ajustes"), -1, {
            T("pick a theme to change the panel colors. red is the default.", "elige un tema para cambiar los colores del panel. el rojo es el de fábrica."),
            T("glow, style, panel size and font size are right below.", "brillo, estilo, tamaño del panel y del texto están justo debajo."),
            T("sounds picks your click sound.", "sonidos elige el sonido de tu clic."),
            T("credits (top right) shows who helped make this.", "créditos (arriba a la derecha) muestra quién ayudó."),
            T("export copies your tuning as json, import loads it back.", "exportar copia tu ajuste como json, importar lo carga."),
        }, TF_TAB2, true, TF_SWATCHES, TF_CONFIG });
        steps.back().demos = {
            { DemoKind::Colors, "", T("theme colors", "colores del tema") },
            { DemoKind::Button, "glass", T("style", "estilo") },
            { DemoKind::Button, "sounds", T("click sound", "sonido del clic") },
            { DemoKind::Button, "export", T("copy setup", "copia ajustes") },
            { DemoKind::Button, "import", T("load setup", "carga ajustes") },
            { DemoKind::Button, "credits", T("authors", "autores") },
        };
        steps.push_back({ T("you're all set", "¡todo listo!"), -1, {
            T("that's everything.", "eso es todo."),
            T("tap ? any time for help on the section you are in.", "toca ? cuando quieras para ver ayuda de la sección actual."),
            T("interface sounds can be turned off in the mod settings.", "los sonidos de interfaz se apagan en los ajustes del mod."),
            T("tap the AfterDav logo to see this tour again.", "toca el logo de AfterDav para ver este recorrido otra vez."),
        }, TF_HELP, false, TF_LOGO, TF_FOOTER });
        steps.back().demos = {
            { DemoKind::Active, "?", T("help any time", "ayuda siempre") },
        };
        return steps;
    }

    float tutorialCardHeight(size_t lineCount, size_t demoCount) {
        return 142.f + 22.f * static_cast<float>(lineCount) + tutorialDemoHeight(demoCount);
    }

    CCRect tutorialSkipRect(CCPoint const& origin) {
        return CCRect(origin.x + 22.f, origin.y + 16.f, 100.f, 32.f);
    }

    CCRect tutorialNextRect(CCPoint const& origin) {
        return CCRect(origin.x + TUTORIAL_CARD_W - 22.f - 120.f, origin.y + 16.f, 120.f, 32.f);
    }

    CCRect logoRect() {
        return CCRect(MARGIN, HEADER_Y - 20.f, 150.f, 40.f);
    }

    CCRect tutorialRectFor(int kind, int const* tabOrder) {
        switch (kind) {
            case TF_LOGO: return logoRect();
            case TF_HEADER: return CCRect(CONTENT_RIGHT - 250.f, HEADER_Y - 18.f, 250.f, 36.f);
            case TF_FOOTER: return CCRect(TAB_ITEM_X - 3.f, FOOT_Y - 4.f, TAB_ITEM_W + 6.f, FOOT_H + 8.f);
            case TF_FPSBOX: return CCRect(SPAM_INNER_X - 4.f, FPS_SWITCH_Y - 4.f, SPAM_INNER_W + 8.f, SPAM_CHIP_Y + SPAM_CHIP_H - FPS_SWITCH_Y + 10.f);
            case TF_BOOSTBOX: return CCRect(SPAM_INNER_X - 4.f, BOOST_ROW_Y[4] - 6.f, SPAM_INNER_W + 8.f, BOOST_ROW_Y[0] + BOOST_ROW_H - BOOST_ROW_Y[4] + 12.f);
            case TF_SIMPLEBOX: return CCRect(SPAM_INNER_X - 4.f, SIMPLE_SHADOW_Y - 6.f, SPAM_INNER_W + 8.f, SIMPLE_TOP_Y + SIMPLE_TOP_H - SIMPLE_SHADOW_Y + 12.f);
            case TF_SWITCHES: return CCRect(LOG_X + 12.f, STAGE_TIMING_DHT_Y - 19.f, CONTENT_WIDTH - 24.f, STAGE_TIMING_ORB_Y - STAGE_TIMING_DHT_Y + 38.f);
            case TF_HELP: return CCRect(HELP_X, HELP_Y, HELP_W, DISMISS_HEIGHT);
            case TF_LANG: return CCRect(LANG_X, FOOT_Y, LANG_W, FOOT_H);
            case TF_DISMISS: return CCRect(DISMISS_X, DISMISS_Y, DISMISS_WIDTH, DISMISS_HEIGHT);
            case TF_TAB0:
            case TF_TAB1:
            case TF_TAB2:
            case TF_TAB3:
            case TF_TAB4:
            case TF_TAB5: {
                int const id = tutorialTabFor(kind);
                int slot = id;
                if (tabOrder) {
                    for (int index = 0; index < TAB_COUNT; ++index) {
                        if (tabOrder[index] == id) {
                            slot = index;
                            break;
                        }
                    }
                }
                return tabSlotRect(slot);
            }
            case TF_SIDEBAR: return CCRect(MARGIN, CARD_BOTTOM, SIDEBAR_CARD_W, SIDEBAR_CARD_TOP - CARD_BOTTOM);
            case TF_LOGPANE: return CCRect(LOG_X, 250.f, LOG_WIDTH, CARD_TOP - 250.f);
            case TF_COPY: return CCRect(COPY_X, COPY_Y, COPY_WIDTH, COPY_HEIGHT);
            case TF_STAGETRACK: return CCRect(STAGE_TRACK_X, STAGE_TRACK_Y, STAGE_TRACK_WIDTH, STAGE_TRACK_HEIGHT);
            case TF_CUSTOM: return customAddRect();
            case TF_SLIDER: return CCRect(
                STAGE_BAR_X - 2.f, STAGE_TIMING_WAVE_Y - 20.f,
                STAGE_BAR_WIDTH + 14.f, STAGE_TIMING_ALL_Y - STAGE_TIMING_WAVE_Y + 40.f
            );
            case TF_SWATCHES: return CCRect(
                SWATCH_X - SWATCH_HIT * 0.5f,
                SWATCH_Y - static_cast<float>(THEME_ROW_COUNT - 1) * SWATCH_ROW_PITCH - SWATCH_HIT * 0.5f,
                static_cast<float>(THEMES_PER_ROW - 1) * SWATCH_PITCH + SWATCH_HIT,
                static_cast<float>(THEME_ROW_COUNT - 1) * SWATCH_ROW_PITCH + SWATCH_HIT
            );
            case TF_CONFIG: {
                auto first = configButtonRect(0);
                auto second = configButtonRect(1);
                float left = std::min(first.getMinX(), second.getMinX());
                float right = std::max(first.getMaxX(), second.getMaxX());
                return CCRect(left, first.getMinY(), right - left, first.size.height);
            }
            default: return CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT);
        }
    }

    CCRect padRect(CCRect const& rect, float pad) {
        return CCRect(rect.origin.x - pad, rect.origin.y - pad, rect.size.width + pad * 2.f, rect.size.height + pad * 2.f);
    }

    float rectOverlapArea(CCRect const& first, CCRect const& second) {
        float width = std::min(first.getMaxX(), second.getMaxX()) - std::max(first.getMinX(), second.getMinX());
        float height = std::min(first.getMaxY(), second.getMaxY()) - std::max(first.getMinY(), second.getMinY());
        return (width > 0.f && height > 0.f) ? width * height : 0.f;
    }

    CCPoint tutorialPickCardOrigin(float height, std::vector<CCRect> const& avoid, bool centered) {
        float const xs[3] = { (DECK_WIDTH - TUTORIAL_CARD_W) * 0.5f, 12.f, DECK_WIDTH - 12.f - TUTORIAL_CARD_W };
        if (centered) {
            return CCPoint(xs[0], DECK_BOTTOM + (DECK_VIEW_HEIGHT - height) * 0.5f);
        }
        float const ys[2] = { DECK_BOTTOM + 10.f, DECK_HEIGHT - 10.f - height };
        CCPoint best(xs[0], ys[0]);
        float bestScore = 1e9f;
        for (float y : ys) {
            for (float x : xs) {
                CCRect card(x, y, TUTORIAL_CARD_W, height);
                float score = 0.f;
                for (auto const& rect : avoid) {
                    score += rectOverlapArea(card, padRect(rect, 4.f));
                }
                if (score < bestScore - 0.5f) {
                    bestScore = score;
                    best = CCPoint(x, y);
                }
            }
        }
        return best;
    }

    enum class PrefAction { Page, Style, Toggle, Step, Theme, Key, Close };

    struct PrefHit {
        CCRect rect;
        PrefAction action;
        std::string key;
        int arg;
    };

    constexpr float PREFS_W = 720.f;
    constexpr float PREFS_H = 380.f;
    constexpr int PREFS_PAGE_COUNT = 6;
    constexpr float MINI_BUTTON_W = FOOT_MINI_W;
    constexpr float MINI_BUTTON_X = TAB_ITEM_X;
    constexpr float PREFS_BUTTON_W = FOOT_CONF_W;
    constexpr float PREFS_BUTTON_X = MINI_BUTTON_X + MINI_BUTTON_W + FOOT_GAP;

    CCRect prefsCardRect() {
        return CCRect((DECK_WIDTH - PREFS_W) * 0.5f, DECK_BOTTOM + (DECK_VIEW_HEIGHT - PREFS_H) * 0.5f, PREFS_W, PREFS_H);
    }

    CCRect prefsButtonRect() {
        return CCRect(PREFS_BUTTON_X, FOOT_Y, PREFS_BUTTON_W, FOOT_H);
    }

    CCRect miniButtonRect() {
        return CCRect(MINI_BUTTON_X, FOOT_Y, MINI_BUTTON_W, FOOT_H);
    }

    CCRect langButtonRect() {
        return CCRect(LANG_X, FOOT_Y, LANG_W, FOOT_H);
    }

    constexpr int SHEET_TAG = 9173;

    void placeSheet(CCNode* sheet, CCRect const& card) {
        sheet->setContentSize(card.size);
        sheet->ignoreAnchorPointForPosition(false);
        sheet->setAnchorPoint(CCPoint(0.5f, 0.5f));
        sheet->setPosition(CCPoint(card.getMidX(), card.getMidY()));
        sheet->setTag(SHEET_TAG);
    }

    void sheetOpenAnimation(CCNode* sheet, CCRect const& card) {
        sheet->stopAllActions();
        sheet->setScale(0.8f);
        sheet->setPosition(CCPoint(card.getMidX(), card.getMidY() - 26.f));
        sheet->runAction(CCSpawn::create(
            CCEaseBackOut::create(CCScaleTo::create(animTime(0.36f), 1.f)),
            CCEaseExponentialOut::create(CCMoveTo::create(animTime(0.32f), CCPoint(card.getMidX(), card.getMidY()))),
            nullptr
        ));
    }

    void sheetPopAnimation(CCNode* sheet, CCRect const& card, float from) {
        if (!sheet) {
            return;
        }
        sheet->stopAllActions();
        sheet->setPosition(CCPoint(card.getMidX(), card.getMidY()));
        sheet->setScale(from);
        sheet->runAction(CCEaseBackOut::create(CCScaleTo::create(animTime(0.24f), 1.f)));
    }

    void dismissSheetLayer(CCNode* layer) {
        if (!layer) {
            return;
        }
        if (auto* sheet = layer->getChildByTag(SHEET_TAG)) {
            sheet->stopAllActions();
            sheet->runAction(CCSpawn::create(
                CCEaseIn::create(CCScaleTo::create(animTime(0.15f), 0.88f), 1.6f),
                CCEaseIn::create(CCMoveBy::create(animTime(0.15f), CCPoint(0.f, -18.f)), 1.6f),
                nullptr
            ));
        }
        layer->runAction(CCSequence::create(
            CCDelayTime::create(animTime(0.15f)),
            CallFuncExt::create([layer] {
                layer->removeFromParentAndCleanup(true);
            }),
            nullptr
        ));
    }

    class AfterdavMini;

    class AfterdavOverlay : public CCLayer {
    public:
        static AfterdavOverlay* create();
        ~AfterdavOverlay() override;
        bool init() override;
        void onEnter() override;
        void onExit() override;
        void refresh();
        void refreshSpam();
        void refreshPath();
        void refreshFps();
        void refreshFpsSwitch();
        void refreshSimple();
        void refreshBismuth();
        void refreshBoost();
        void refreshExtra();
        void setExtraFromX(float x);
        void rebuildDeck();
        void restyle();
        void rebuildLauncher();
        void openPanel();
        void closePanel();
        void togglePanel();
        void requestOpenPanel();
        void syncMini();
        void openPrefsFromMini();
        void showHelp();

    protected:
        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override;
        void ccTouchMoved(CCTouch* touch, CCEvent* event) override;
        void ccTouchEnded(CCTouch* touch, CCEvent* event) override;
        void ccTouchCancelled(CCTouch* touch, CCEvent* event) override;
        void registerWithTouchDispatcher() override;
        bool handleScrollWheel(float y);
        void keyBackClicked() override {
            if (m_isOpen && !isMobileHost()) {
                closePanel();
            }
        }
#ifdef AFTERDAV_LEGACY_GEODE
        void scrollWheel(float y, float x) override;
#else
        bool scrollWheel(float y, float x) override;
#endif

    private:
        enum class HitTarget {
            None,
            Outside,
            Dismiss,
            StageBack,
            StageForward,
            CopyLog,
            LogExpand,
            SafeMode,
            Prefs,
            LogPane,
            Terminal,
            StageSlot,
            Tab,
            Chip,
            Theme,
            SettingsRow,
            SettingsStep,
            ImportConfig,
            ExportConfig,
            CopyDiagnostics,
            ModeTick,
            ModeTickReset,
            ModeTicksAuto,
            SpamChip,
            SpamStep,
            SpamTile,
            SpamTileStep,
            PathChip,
            PathStep,
            PathTile,
            PathTileStep,
            PathPage,
            SpamWarnOk,
            SpamWarnCard,
            FpsChip,
            FpsRes,
            FpsPreset,
            FpsPage,
            SimpleMaster,
            SimpleBulk,
            SimpleOpt,
            BismuthTile,
            BoostTile,
            ExtraToggle,
            ExtraSlider,
            ReplayTutorial,
            Credits,
            FloatToggle,
            FloatLook,
            ClickSoundToggle,
            SoundLibrary,
            ModeIcon,
            ModeIconAdd,
            StageAdd,
            Configs,
            CustomRemove,
            StageKey,
            TickAdjust,
            TickField,
            TickSlider,
            OrbToggle,
            TutorialSkip,
            TutorialNext,
            Lang,
            Help,
            Mini,
            Logo,
            Dht
        };

        void buildDeck();
        void applyTab();
        void applyChip();
        void applyTheme(int index);
        void buildCreditsLayer();
        void closeCreditsLayer();
        void buildPrefsLayer(int animation = 0);
        void closePrefsLayer();
        void dismissPrefsLayer();
        void reopenPrefs(int animation = 0);
        void handlePrefsTap(CCPoint const& point);
        void beginPrefCapture(std::string const& setting);
        void cancelPrefCapture();
        void applyPrefKey(Keybind const& keybind, bool clear);
        void buildSoundLayer(bool animate = false);
        void closeSoundLayer();
        void dismissSoundLayer();
        void drawSoundVolume();
        void drawSoundCells();
        void setSoundVolume(float volume);
        void setSoundVolumeFromX(float x);
        void pickSound(bool touchSet, int variant);
        void handleSoundTap(CCPoint const& point);
        void buildLogLayer();
        void closeLogLayer();
        void exportConfig();
        void importConfig();
        void updateModeIcons();
        void setConfigStatus(std::string const& text, bool ok);
        void layout();
        void animateSide(bool show);
        CCPoint defaultLauncherPosition() const;
        CCPoint clampLauncherPosition(CCPoint const& position) const;
        void saveLauncherPosition();
        void redrawLauncherGlass();
        void launcherGlassTick(float dt);
        void launcherHoldTick(float dt);
        HitTarget hitTest(CCPoint const& point, int* stageSlot = nullptr) const;
        CCNode* nodeForTarget(HitTarget target) const;
        void pressTarget(HitTarget target, CCPoint const& world);
        void restorePressed();
        void performTarget(HitTarget target);
        void startTutorial();
        void showTutorialStep();
        void advanceTutorial();
        void finishTutorial();
        void buildTutorialLayer();
        void beginTutorialMotion(TutorialStep const& step);
        void tutorialFrame(float dt);
        void clearTutorialLayer();
        void drawTabIndicator();
        int tabSlotOfId(int id) const;
        int tabSlotAtY(float y) const;
        void layoutTabLabels();
        void animTick(float dt);
        HitTarget tutorialHit(CCPoint const& point) const;
        void beginTickEdit(int row);
        void endTickEdit();
        void onTickInput(int row, std::string const& text);
        void onCapInput(std::string const& text);
        void applyCapPending();
        void setSliderFromX(float x);
        void copyLog();
        void pauseForPanel();
        void resumeFromPanel();
        void removePauseLayers();
        void updateHints();
        void beginStageKeyCapture();
        void cancelStageKeyCapture();
        void applyStageKey(Keybind const& keybind, bool clear);
        void tickRefresh(float dt);
        void popupTick(float dt);

        CCLayerColor* m_scrim = nullptr;
        CCLayerColor* m_sideBack = nullptr;
        CCLayerColor* m_sideEdge = nullptr;
        std::string m_sideStyle;
        CCNodeRGBA* m_deck = nullptr;
        CCNode* m_launcher = nullptr;
        CCDrawNode* m_launcherGlass = nullptr;
        CCDrawNode* m_shell = nullptr;
        CCDrawNode* m_stageTrack = nullptr;
        CCDrawNode* m_logHighlight = nullptr;
        CCDrawNode* m_statusBeacon = nullptr;
        CCLabelBMFont* m_statusLabel = nullptr;
        CCLabelBMFont* m_statusDetailLabel = nullptr;
        CCLabelBMFont* m_stageIndexLabel = nullptr;
        CCLabelBMFont* m_stageNameLabel = nullptr;
        CCLabelBMFont* m_stageDescriptionLabel = nullptr;
        CCLabelBMFont* m_stagePlaceholderLabel = nullptr;
        CCLabelBMFont* m_activityLabel = nullptr;
        CCLabelBMFont* m_activityCountLabel = nullptr;
        CCLabelBMFont* m_activityLines[LOG_LINE_COUNT] = {};
        CCLabelBMFont* m_stageNameLabels[STAGE_MAX_STAGES] = {};
        CCLabelBMFont* m_stageHintKeyLabel = nullptr;
        CCLabelBMFont* m_stageHintLabel = nullptr;
        CCLabelBMFont* m_panelHintKeyLabel = nullptr;
        CCLabelBMFont* m_panelHintLabel = nullptr;
        CCLabelBMFont* m_copyLabel = nullptr;
        CCDrawNode* m_tabBar = nullptr;
        CCLabelBMFont* m_tabLabels[TAB_COUNT] = {};
        CCNode* m_logPane = nullptr;
        CCNode* m_stagePane = nullptr;
        CCNode* m_modeTicksPane = nullptr;
        CCNode* m_fpsPane = nullptr;
        std::string m_fpsSignature;
        CCDrawNode* m_fpsBar = nullptr;
        CCLabelBMFont* m_fpsStatusLabel = nullptr;
        CCLabelBMFont* m_fpsHintLabel = nullptr;
        CCLabelBMFont* m_fpsDescLabel = nullptr;
        CCLabelBMFont* m_fpsTipLabel = nullptr;
        CCLabelBMFont* m_fpsChipLabels[FPS_CHIP_COUNT] = {};
        CCLabelBMFont* m_fpsResName = nullptr;
        CCLabelBMFont* m_fpsResValue = nullptr;
        CCLabelBMFont* m_fpsResGlyphs[2] = {};
        CCLabelBMFont* m_fpsPresetLabels[FPS_PRESET_COUNT] = {};
        int m_fpsPage = 0;
        bool m_capOpen = false;
        bool m_capArmed = false;
        TextInput* m_capInput = nullptr;
        int m_capPending = 0;
        bool m_capSuppress = false;
        std::chrono::steady_clock::time_point m_capPendingAt{};
        std::string m_fpsSwitchSignature;
        CCDrawNode* m_fpsSwitchBar = nullptr;
        CCLabelBMFont* m_fpsSwitchLabels[FPS_PAGE_COUNT] = {};
        CCNode* m_boostPane = nullptr;
        CCNode* m_extraPane = nullptr;
        CCDrawNode* m_extraBar = nullptr;
        CCLabelBMFont* m_extraLabels[EXTRA_TILE_COUNT] = {};
        CCLabelBMFont* m_extraInfoLabel = nullptr;
        std::string m_extraSignature;
        bool m_draggingExtra = false;
        int m_extraRow = -1;
        std::string m_boostSignature;
        CCDrawNode* m_boostBar = nullptr;
        CCLabelBMFont* m_boostLabels[BOOST_TILE_COUNT] = {};
        CCLabelBMFont* m_boostInfoLabels[3] = {};
        CCNode* m_simplePane = nullptr;
        std::string m_simpleSignature;
        CCDrawNode* m_simpleBar = nullptr;
        CCLabelBMFont* m_simpleMasterLabel = nullptr;
        CCLabelBMFont* m_simpleBulkLabels[2] = {};
        CCLabelBMFont* m_simpleOptLabels[SIMPLE_OPT_COUNT] = {};
        CCLabelBMFont* m_simpleShadowLabel = nullptr;
        CCLabelBMFont* m_simpleInfoLabels[3] = {};
        CCNode* m_bismuthPane = nullptr;
        std::string m_bismuthSignature;
        bool m_bismuthCfg = false;
        CCDrawNode* m_bismuthBar = nullptr;
        CCLabelBMFont* m_bismuthLabels[BISMUTH_TILE_COUNT] = {};
        CCLabelBMFont* m_bismuthInfoLabels[3] = {};
        CCNode* m_pathPane = nullptr;
        std::string m_pathSignature;
        int m_pathPage = 0;
        CCDrawNode* m_pathBar = nullptr;
        CCLabelBMFont* m_pathStatusLabel = nullptr;
        CCLabelBMFont* m_pathTitleLabel = nullptr;
        CCLabelBMFont* m_pathHintLabel = nullptr;
        CCLabelBMFont* m_pathChipLabels[PATH_CHIP_COUNT] = {};
        CCLabelBMFont* m_pathStepNames[PATH_STEP_COUNT] = {};
        CCLabelBMFont* m_pathStepValues[PATH_STEP_COUNT] = {};
        CCLabelBMFont* m_pathStepGlyphs[PATH_STEP_COUNT * 2] = {};
        CCLabelBMFont* m_pathTileNames[PATH_MODE_COUNT] = {};
        CCLabelBMFont* m_pathTileStates[PATH_MODE_COUNT] = {};
        CCLabelBMFont* m_pathTileValues[PATH_MODE_COUNT] = {};
        CCLabelBMFont* m_pathTileGlyphs[PATH_MODE_COUNT * 4] = {};
        CCLabelBMFont* m_pathInfoLabels[3] = {};
        CCNode* m_spamPane = nullptr;
        std::string m_spamSignature;
        CCDrawNode* m_spamBar = nullptr;
        CCLabelBMFont* m_spamStatusLabel = nullptr;
        CCLabelBMFont* m_spamHintLabel = nullptr;
        CCLabelBMFont* m_spamChipLabels[SPAM_CHIP_COUNT] = {};
        CCLabelBMFont* m_spamStepNames[SPAM_STEP_COUNT] = {};
        CCLabelBMFont* m_spamStepValues[SPAM_STEP_COUNT] = {};
        CCLabelBMFont* m_spamStepGlyphs[SPAM_STEP_COUNT * 2] = {};
        CCLabelBMFont* m_spamTileNames[SM_COUNT] = {};
        CCLabelBMFont* m_spamTileStates[SM_COUNT] = {};
        CCLabelBMFont* m_spamTileValues[SM_COUNT] = {};
        CCLabelBMFont* m_spamTileGlyphs[SM_COUNT * 4] = {};
        CCNode* m_spamWarn = nullptr;
        CCDrawNode* m_spamWarnBar = nullptr;
        CCLabelBMFont* m_spamWarnTitle = nullptr;
        CCLabelBMFont* m_spamWarnLines[4] = {};
        CCLabelBMFont* m_spamWarnOk = nullptr;
        bool m_spamWarnOpen = false;
        void openSpamWarn(int cps);
        void closeSpamWarn();
        CCDrawNode* m_modeTicksBar = nullptr;
        CCLabelBMFont* m_modeTicksHeaderLabel = nullptr;
        CCLabelBMFont* m_modeTicksHintLabel = nullptr;
        CCLabelBMFont* m_modeTickNameLabels[MODE_TICK_COUNT] = {};
        CCLabelBMFont* m_modeTickValueLabels[MODE_TICK_COUNT] = {};
        CCLabelBMFont* m_modeTickBtnLabels[MODE_TICK_COUNT * 4] = {};
        CCLabelBMFont* m_modeTicksAutoLabel = nullptr;
        SimplePlayer* m_modeTickIcons[MODE_TICK_COUNT] = {};
        CCNode* m_modesPane = nullptr;
        CCNode* m_toolsPane = nullptr;
        CCLabelBMFont* m_modesWaveLabel = nullptr;
        CCLabelBMFont* m_modesStageLabel = nullptr;
        CCLabelBMFont* m_modesNameLabels[4] = {};
        CCLabelBMFont* m_modesValueLabels[4] = {};
        CCLabelBMFont* m_toolsTitleLabels[3] = {};
        CCLabelBMFont* m_toolsDescLabels[3] = {};
        CCLabelBMFont* m_stageTimingLabels[4] = {};
        CCLabelBMFont* m_stageKeyLabel = nullptr;
        CCLabelBMFont* m_tickBtnLabels[12] = {};
        CCLabelBMFont* m_tickValueLabels[3] = {};
        CCLabelBMFont* m_orbNameLabel = nullptr;
        CCLabelBMFont* m_orbSwitchLabel = nullptr;
        CCLabelBMFont* m_dhtLabels[12] = {};
        CCLabelBMFont* m_orbNoLabel = nullptr;
        CCNode* m_tutorialLayer = nullptr;
        int m_tutorialStep = -1;
        CCDrawNode* m_tutShade = nullptr;
        CCDrawNode* m_tutFx = nullptr;
        CCDrawNode* m_tutCursor = nullptr;
        CCDrawNode* m_tutProgress = nullptr;
        CCNode* m_tutCard = nullptr;
        CCRect m_tutSpot = CCRect(0.f, 0.f, 0.f, 0.f);
        CCRect m_tutSpotTarget = CCRect(0.f, 0.f, 0.f, 0.f);
        CCPoint m_tutCardTarget = CCPoint(0.f, 0.f);
        CCPoint m_tutCursorPos = CCPoint(0.f, 0.f);
        float m_tutCardH = 200.f;
        float m_tutTime = 0.f;
        float m_tutAlpha = 0.f;
        float m_tutCursorVis = 0.f;
        float m_tutProgShown = 0.f;
        float m_tutRippleT = -1.f;
        float m_tutPhaseTime = 0.f;
        int m_tutPhase = 2;
        int m_tutKindNow = -1;
        int m_tutFocusNow = -1;
        int m_tutKind2 = -1;
        int m_tutTotal = 1;
        bool m_tutTapNow = false;
        bool m_tutActionDone = false;
        bool m_tutClosing = false;
        float m_tabIndY = -1.f;
        float m_tabIndTarget = 0.f;
        int m_lastAppliedTab = -1;
        float m_barShown[3] = { -1.f, -1.f, -1.f };
        float m_barTarget[3] = { 0.f, 0.f, 0.f };
        TextInput* m_tickInputs[3] = {};
        int m_editingRow = -1;
        bool m_suppressTickInput = false;
        bool m_draggingSlider = false;
        CCNode* m_scaleNode = nullptr;
        float m_scaleBase = 1.f;
        bool m_sliderStartedOver = false;
        int m_sliderRow = -1;
        CCLabelBMFont* m_customAddLabel = nullptr;
        CCLabelBMFont* m_configsLabel = nullptr;
        CCLabelBMFont* m_customRemoveLabel = nullptr;
        CCLabelBMFont* m_settingsHeaderLabel = nullptr;
        CCLabelBMFont* m_pageTitleLabel = nullptr;
        CCLabelBMFont* m_themeCaptionLabel = nullptr;
        CCLabelBMFont* m_themeValueLabel = nullptr;
        CCLabelBMFont* m_settingsNameLabels[SETTINGS_CELL_COUNT] = {};
        CCLabelBMFont* m_settingsValueLabels[SETTINGS_CELL_COUNT] = {};
        CCLabelBMFont* m_settingsStepLabels[4] = {};
        CCLabelBMFont* m_settingsHintLabel = nullptr;
        CCLabelBMFont* m_settingsThemeLabels[THEME_COUNT] = {};
        CCDrawNode* m_settingsBar = nullptr;
        CCDrawNode* m_themeSwatches = nullptr;
        CCDrawNode* m_glow = nullptr;
        CCNode* m_modeIconContainer = nullptr;
        std::vector<SimplePlayer*> m_modeIcons;
        std::vector<int>& modeSlots();
        void saveModeSlots();
        std::vector<int> m_modeSlots;
        bool m_modeSlotsLoaded = false;
        CCLabelBMFont* m_configStatusLabel = nullptr;
        CCNode* m_importButton = nullptr;
        CCNode* m_exportButton = nullptr;
        CCNode* m_tutorialButton = nullptr;
        CCNode* m_diagnosticsButton = nullptr;
        CCNode* m_creditsButton = nullptr;
        CCNode* m_floatToggleButton = nullptr;
        CCNode* m_floatLookButton = nullptr;
        CCLabelBMFont* m_floatToggleLabel = nullptr;
        CCNode* m_clickSoundButton = nullptr;
        CCNode* m_soundLibraryButton = nullptr;
        CCLabelBMFont* m_clickSoundLabel = nullptr;
        CCNode* m_creditsLayer = nullptr;
        CCNode* m_prefsLayer = nullptr;
        CCNode* m_prefsButton = nullptr;
        int m_prefsPage = 0;
        std::vector<PrefHit> m_prefHits;
        std::string m_prefCapture;
        CCNode* m_soundLayer = nullptr;
        CCNode* m_soundBarNode = nullptr;
        CCNode* m_soundCellsNode = nullptr;
        bool m_soundDragging = false;
        int m_soundSet = 0;
        CCNode* m_logLayer = nullptr;
        CCNode* m_logExpandButton = nullptr;
        CCNode* m_safeModeButton = nullptr;
        CCLabelBMFont* m_safeModeLabel = nullptr;
        CCLabelBMFont* m_logViewLines[LOG_VIEW_LINE_COUNT] = {};
        CCLabelBMFont* m_logViewTitleLabel = nullptr;
        CCLabelBMFont* m_logViewCountLabel = nullptr;
        CCDrawNode* m_logViewBar = nullptr;
        float m_logScroll = 0.f;
        float m_logViewScroll = 0.f;
        size_t m_logLastCount = 0;
        bool m_logDragging = false;
        bool m_logDragMoved = false;
        float m_logDragStartY = 0.f;
        float m_logDragBase = 0.f;
        bool m_logViewDragging = false;
        bool m_logViewDragMoved = false;
        float m_logViewDragStartY = 0.f;
        float m_logViewDragBase = 0.f;
        int m_activeTab = 0;
        int const m_tabOrder[TAB_COUNT] = { 1, 3, 4, 5, 0, 2, 6, 7 };
        int m_tabDragSlot = -1;
        bool m_tabDragActive = false;
        float m_tabDragStartY = 0.f;
        float m_tabDragY = 0.f;
        CCDrawNode* m_chipBar = nullptr;
        CCLabelBMFont* m_chipLabels[CHIP_COUNT] = {};
        CCNode* m_stageBackButton = nullptr;
        CCNode* m_stageForwardButton = nullptr;
        CCNode* m_copyButton = nullptr;
        CCNode* m_dismissButton = nullptr;
        CCNode* m_langButton = nullptr;
        CCNode* m_miniButton = nullptr;
        AfterdavMini* m_mini = nullptr;
        CCNode* m_helpButton = nullptr;
        CCNode* m_terminalButton = nullptr;
        CCRect m_safeArea;
        CCPoint m_launcherPosition;
        CCPoint m_launcherDragStart;
        CCPoint m_launcherDragOffset;
        float m_deckScale = 1.f;
        float m_deckScaleY = 1.f;
        CCPoint m_deckTarget;
        CCSprite* m_blurBg = nullptr;
        CCDrawNode* m_pcCard = nullptr;
        void animateCard(bool show, bool instant = false);
        void syncCard();
        float m_cardScale = 0.f;
        CCSize m_layoutWinSize;
        CCRect m_layoutSafeArea;
        void refreshBlurBg(bool fadeIn);
        float m_launcherScale = 1.f;
        bool m_isOpen = false;
        bool m_popupHidden = false;
        bool m_didPauseForPanel = false;
        bool m_openQueued = false;
        bool m_isDraggingLauncher = false;
        bool m_launcherMoved = false;
        bool m_launcherLongPressed = false;
        bool m_launcherGlassLive = false;
        HitTarget m_pressedTarget = HitTarget::None;
        int m_pressedStageSlot = -1;
        CCNode* m_pressedNode = nullptr;
    };

    constexpr float MINI_WIDTH = 216.f;
    constexpr float MINI_HEADER = 32.f;
    constexpr float MINI_PAD = 9.f;
    constexpr float MINI_CELL_H = 26.f;
    constexpr float MINI_GAP = 5.f;
    constexpr float MINI_ICON = 24.f;
    constexpr float MINI_BOTTOM = 18.f;
    constexpr float MINI_HANDLE = 26.f;
    constexpr float MINI_DRAG_SLOP = 8.f;
    constexpr float MINI_SCALE_MIN = 0.5f;
    constexpr float MINI_SCALE_MAX = 2.4f;
    constexpr float MINI_OPACITY_MIN = 0.3f;
    constexpr int MINI_COLUMNS = 4;
    constexpr float HUD_WIDTH = 188.f;
    constexpr float HUD_HEIGHT = 122.f;
    constexpr float HUD_THRESHOLD = 0.701f;
    constexpr int MINI_SWATCH_COLUMNS = 10;
    constexpr float MINI_PI = 3.14159265f;
    constexpr char const* MINI_MODE_KEY = "mini-mode";
    constexpr char const* MINI_OPACITY_KEY = "mini-opacity";
    constexpr char const* MINI_X_KEY = "mini-x";
    constexpr char const* MINI_Y_KEY = "mini-y";
    constexpr char const* MINI_SCALE_KEY = "mini-scale";

    bool miniRequested() {
        return Mod::get()->getSettingValue<bool>(MINI_MODE_KEY);
    }

    float miniOpacity() {
        float const value = static_cast<float>(Mod::get()->getSettingValue<double>(MINI_OPACITY_KEY));
        return std::clamp(value, MINI_OPACITY_MIN, 1.f);
    }

    ccColor3B miniInkOn(ccColor3B color) {
        float const luminance = 0.299f * color.r + 0.587f * color.g + 0.114f * color.b;
        return luminance > 150.f ? color3(18, 19, 24) : color3(250, 250, 252);
    }

    bool miniLite() {
        if (potatoMode()) {
            return true;
        }
        auto* manager = GameManager::get();
        return manager && manager->m_playLayer;
    }

    std::string miniUpper(std::string text) {
        for (auto& character : text) {
            character = static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
        }
        return text;
    }

    int miniStyleIndex() {
        return potatoMode() ? 2 : (getUIGlass() ? 1 : 0);
    }

    CCRect miniPlayArea() {
        auto winSize = CCDirector::get()->getWinSize();
        auto area = geode::utils::getSafeAreaRect();
        if (area.size.width <= 1.f || area.size.height <= 1.f) {
            area = CCRect(0.f, 0.f, winSize.width, winSize.height);
        }
        return area;
    }

    class AfterdavMini : public CCLayer {
    public:
        static AfterdavMini* create(AfterdavOverlay* owner) {
            auto* mini = new AfterdavMini();
            if (mini && mini->init(owner)) {
                mini->autorelease();
                return mini;
            }
            delete mini;
            return nullptr;
        }

        bool init(AfterdavOverlay* owner) {
            if (!CCLayer::init()) {
                return false;
            }
            m_owner = owner;
            setAnchorPoint(CCPoint(0.f, 0.f));
            setPosition(CCPoint(0.f, 0.f));
            setTouchMode(kCCTouchesOneByOne);
            setTouchPriority(-1001);
            setTouchEnabled(true);
            setVisible(false);

            m_shadow = makeDrawNode();
            m_bg = makeDrawNode();
            m_content = CCNode::create();
            m_root = CCNode::create();
            if (!m_shadow || !m_bg || !m_content || !m_root) {
                return false;
            }
            m_root->setAnchorPoint(CCPoint(0.f, 0.f));
            m_root->addChild(m_shadow, 0);
            m_root->addChild(m_bg, 1);
            m_root->addChild(m_content, 2);
            addChild(m_root);

            m_scale = defaultScale();
            loadGeometry();
            return true;
        }

        bool shown() const {
            return m_shown;
        }

        void setShown(bool shown) {
            if (shown == m_shown) {
                return;
            }
            m_shown = shown;
            setVisible(shown);
            resetGesture();
            unschedule(schedule_selector(AfterdavMini::glassTick));
            unschedule(schedule_selector(AfterdavMini::fpsTick));
            stopHud();
            if (!shown) {
                return;
            }
            afterdav::hud::reset();
            m_signature.clear();
            loadGeometry();
            rebuild();
            refreshBackdrop();
            schedule(schedule_selector(AfterdavMini::glassTick), 0.5f);
            schedule(schedule_selector(AfterdavMini::fpsTick), 0.5f);
        }

        void refresh() {
            if (!m_shown || !m_root) {
                return;
            }
            if (signature() == m_signature) {
                return;
            }
            rebuild();
        }

        void onExit() override {
            resetGesture();
            unschedule(schedule_selector(AfterdavMini::glassTick));
            unschedule(schedule_selector(AfterdavMini::fpsTick));
            stopHud();
            CCLayer::onExit();
        }

    protected:
        void registerWithTouchDispatcher() override {
            CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -1001, true);
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
            if (!touch || !touchable()) {
                return false;
            }
            CCPoint const world = touch->getLocation();
            if (m_touchA >= 0) {
                if (m_touchB >= 0 || !worldPanelRect(40.f).containsPoint(world)) {
                    return false;
                }
                m_touchB = touch->getID();
                m_posB = world;
                beginPinch();
                return true;
            }
            CCPoint const local = m_root->convertToNodeSpace(world);
            bool const onHandle = handleRect().containsPoint(local);
            if (!onHandle && !CCRect(0.f, 0.f, viewWidth(), m_height).containsPoint(local)) {
                return false;
            }
            m_touchA = touch->getID();
            m_posA = world;
            m_startWorld = world;
            m_gestureTopLeft = m_topLeft;
            m_gestureScale = m_scale;
            m_pressedItem = -1;
            if (onHandle) {
                m_gesture = Gesture::Resize;
                return true;
            }
            m_gesture = Gesture::Press;
            m_pressedItem = itemAt(local);
            if (m_pressedItem >= 0) {
                drawBackground();
            }
            return true;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent*) override {
            if (!touch) {
                return;
            }
            int const id = touch->getID();
            CCPoint const world = touch->getLocation();
            if (id == m_touchB) {
                m_posB = world;
                if (m_gesture == Gesture::Pinch) {
                    updatePinch();
                }
                return;
            }
            if (id != m_touchA) {
                return;
            }
            m_posA = world;
            switch (m_gesture) {
                case Gesture::Pinch:
                    updatePinch();
                    break;
                case Gesture::Press: {
                    float const dx = world.x - m_startWorld.x;
                    float const dy = world.y - m_startWorld.y;
                    if (dx * dx + dy * dy < MINI_DRAG_SLOP * MINI_DRAG_SLOP) {
                        break;
                    }
                    m_gesture = Gesture::Drag;
                    if (m_pressedItem >= 0) {
                        m_pressedItem = -1;
                        drawBackground();
                    }
                    dragTo(world);
                    break;
                }
                case Gesture::Drag:
                    dragTo(world);
                    break;
                case Gesture::Resize: {
                    CCPoint const anchor = m_gestureTopLeft;
                    float const startLength = std::max(12.f, distance(m_startWorld, anchor));
                    float const nowLength = distance(world, anchor);
                    m_scale = clampScale(m_gestureScale * nowLength / startLength);
                    m_topLeft = anchor;
                    clampTopLeft();
                    applyTransform();
                    break;
                }
                default:
                    break;
            }
        }

        void ccTouchEnded(CCTouch* touch, CCEvent*) override {
            finishTouch(touch, true);
        }

        void ccTouchCancelled(CCTouch* touch, CCEvent*) override {
            finishTouch(touch, false);
        }

    private:
        enum class Hit {
            None,
            Stage,
            Gear,
            Expand,
            Close,
            Orb,
            Spam,
            Theme,
            Style,
            SizeDown,
            SizeUp,
            OpacityDown,
            OpacityUp,
            Language,
            More,
            FpsPage,
            Module,
            Help,
        };

        enum class Look {
            Chip,
            Toggle,
            Button,
            Swatch,
            Minus,
            Plus,
            Caption,
            Value,
            Icon,
        };

        enum class Gesture {
            None,
            Press,
            Drag,
            Resize,
            Pinch,
            Spent,
        };

        enum class Page {
            Modes,
            Settings,
            Fps,
        };

        struct Item {
            Hit hit = Hit::None;
            Look look = Look::Caption;
            int index = 0;
            float top = 0.f;
            CCRect rect = CCRect(0.f, 0.f, 0.f, 0.f);
            std::string text;
            bool on = false;
            bool warn = false;
            bool left = false;
            ccColor3B tint = { 255, 255, 255 };
        };

        AfterdavOverlay* m_owner = nullptr;
        CCNode* m_root = nullptr;
        CCNode* m_content = nullptr;
        CCDrawNode* m_shadow = nullptr;
        CCDrawNode* m_bg = nullptr;
        std::vector<Item> m_items;
        std::string m_signature;
        Page m_page = Page::Modes;
        Gesture m_gesture = Gesture::None;
        CCPoint m_topLeft = CCPoint(0.f, 0.f);
        CCPoint m_startWorld = CCPoint(0.f, 0.f);
        CCPoint m_gestureTopLeft = CCPoint(0.f, 0.f);
        CCPoint m_posA = CCPoint(0.f, 0.f);
        CCPoint m_posB = CCPoint(0.f, 0.f);
        float m_scale = 1.f;
        float m_gestureScale = 1.f;
        float m_pinchStart = 1.f;
        float m_height = 120.f;
        float m_opacity = 1.f;
        int m_touchA = -1;
        int m_touchB = -1;
        int m_pressedItem = -1;
        bool m_shown = false;
        CCLabelBMFont* m_fpsLabel = nullptr;
        int m_fpsShown = -1;
        bool m_hud = false;
        PlayLayer* m_hudLevel = nullptr;
        CCDrawNode* m_hudGraph = nullptr;
        CCLabelBMFont* m_hudFps = nullptr;
        CCLabelBMFont* m_hudTemp = nullptr;
        CCLabelBMFont* m_hudMs = nullptr;
        CCLabelBMFont* m_hudState = nullptr;
        CCLabelBMFont* m_hudValues[4] = {};

        static constexpr int MODULE_COUNT = 13;

        static bool inGame() {
            auto* manager = GameManager::get();
            return manager && manager->m_playLayer;
        }

        static char const* moduleName(int index) {
            static char const* const names[MODULE_COUNT] = {
                "DRAW LESS", "LITE", "BUDGET", "THIN FX", "FREEZE", "CLEAN", "TEX 16", "COOL", "BUFFER 16", "DYN RES", "NO FX", "NO TRAIL", "NO BG"
            };
            return names[index];
        }

        static bool moduleOn(int index) {
            switch (index) {
                case 0: return afterdav::simple::masterOn();
                case 1: return afterdav::turbo::liteOn();
                case 2: return afterdav::turbo::budgetOn();
                case 3: return afterdav::extra::thinOn();
                case 4: return afterdav::extra::freezeOn();
                case 5: return afterdav::extra::cleanOn();
                case 6: return afterdav::phone::texturesOn();
                case 7: return afterdav::phone::coolOn();
                case 8: return afterdav::phone::bufferOn();
                case 9: return afterdav::fps::dynamicResolution();
                default: return afterdav::boost::on(index - 10);
            }
        }

        static void toggleModule(int index) {
            bool const next = !moduleOn(index);
            switch (index) {
                case 0: afterdav::simple::setMaster(next); break;
                case 1: afterdav::turbo::setLite(next); break;
                case 2: afterdav::turbo::setBudget(next); break;
                case 3: afterdav::extra::setThin(next); break;
                case 4: afterdav::extra::setFreeze(next); break;
                case 5: afterdav::extra::setClean(next); break;
                case 6: afterdav::phone::setTextures(next); break;
                case 7: afterdav::phone::setCool(next); break;
                case 8: afterdav::phone::setBuffer(next); break;
                case 9: afterdav::fps::setDynamicResolution(next); break;
                default: afterdav::boost::toggle(index - 10); break;
            }
        }

        void fpsTick(float) {
            if (!m_fpsLabel || !m_shown) {
                return;
            }
            int const value = afterdav::turbo::fpsNow();
            if (value == m_fpsShown) {
                return;
            }
            m_fpsShown = value;
            m_fpsLabel->setString(fmt::format("{} FPS", value).c_str());
        }

        float viewWidth() const {
            return m_hud ? HUD_WIDTH : MINI_WIDTH;
        }

        float viewScale() const {
            return m_hud ? (isMobileHost() ? 0.85f : 1.f) : m_scale;
        }

        void stopHud() {
            unschedule(schedule_selector(AfterdavMini::hudFrame));
            unschedule(schedule_selector(AfterdavMini::hudTick));
        }

        void startHud() {
            stopHud();
            schedule(schedule_selector(AfterdavMini::hudFrame));
            schedule(schedule_selector(AfterdavMini::hudTick), 0.25f);
        }

        void hudFrame(float) {
            auto* play = PlayLayer::get();
            if (play != m_hudLevel) {
                m_hudLevel = play;
                afterdav::hud::reset();
            }
            afterdav::hud::frame();
        }

        CCLabelBMFont* hudLabel(float x, float y, float scale, ccColor3B color, bool left) {
            return addLabel("-", false, scale, color, CCPoint(x, y), left, HUD_WIDTH);
        }

        void buildHud() {
            float const h = HUD_HEIGHT;
            m_hudFps = hudLabel(10.f, h - 20.f, 0.95f, onSurfaceStrong(), true);
            addLabel("FPS", true, 0.36f, softTextColor(), CCPoint(78.f, h - 24.f), true, 30.f);
            m_hudTemp = hudLabel(HUD_WIDTH - 36.f, h - 15.f, 0.52f, onSurfaceStrong(), false);
            m_hudMs = hudLabel(HUD_WIDTH - 36.f, h - 30.f, 0.38f, softTextColor(), false);
            static char const* const names[4] = { "MIN", "MAX", "AVG", "1% LOW" };
            for (int index = 0; index < 4; ++index) {
                float const x = 10.f + 42.f * static_cast<float>(index) + 21.f;
                addLabel(names[index], true, 0.28f, softTextColor(), CCPoint(x, 43.f), false, 40.f);
                m_hudValues[index] = hudLabel(x, 30.f, 0.5f, onSurfaceStrong(), false);
            }
            m_hudState = hudLabel(10.f, 10.f, 0.36f, softTextColor(), true);
            updateHud();
        }

        void setHudText(CCLabelBMFont* label, std::string const& text) {
            if (label && text != label->getString()) {
                label->setString(text.c_str());
            }
        }

        void updateHud() {
            if (!m_hud || !m_hudFps || !m_hudGraph) {
                return;
            }
            auto const data = afterdav::hud::snapshot();
            auto* director = CCDirector::sharedDirector();
            double const interval = afterdav::unlock::frameInterval(director);
            float const target = interval > 0.0 ? static_cast<float>(1.0 / interval) : 60.f;
            auto rate = [target](float fps) {
                if (fps >= target * 0.92f) {
                    return color3(80, 220, 130);
                }
                if (fps >= target * 0.7f) {
                    return color3(250, 196, 70);
                }
                return color3(245, 88, 88);
            };
            setHudText(m_hudFps, fmt::format("{}", data.fps));
            m_hudFps->setColor(rate(static_cast<float>(data.fps)));
            int const temp = afterdav::phone::temperatureCelsius();
            setHudText(m_hudTemp, temp >= 0 ? fmt::format("{} C", temp) : std::string("-- C"));
            m_hudTemp->setColor(temp >= 45 ? color3(245, 88, 88) : (temp >= 39 ? color3(250, 196, 70) : onSurfaceStrong()));
            setHudText(m_hudMs, fmt::format("{:.1f} ms", data.frameMs));
            setHudText(m_hudValues[0], fmt::format("{}", data.low));
            setHudText(m_hudValues[1], fmt::format("{}", data.high));
            setHudText(m_hudValues[2], fmt::format("{}", data.average));
            setHudText(m_hudValues[3], fmt::format("{}", data.onePercent));
            std::string const verdict = data.onePercent >= target * 0.85f
                ? tr2("smooth", "fluido")
                : (data.onePercent >= target * 0.55f ? tr2("stable", "estable") : tr2("choppy", "tirones"));
            CCSize const size = director->getOpenGLView()->getFrameSize();
            setHudText(m_hudState, fmt::format(
                "{}  |  {} {}  |  {}x{}", verdict, data.stutters, tr2("drops", "bajones"),
                static_cast<int>(size.width), static_cast<int>(size.height)
            ));
            fit(m_hudState, HUD_WIDTH - 20.f);

            m_hudGraph->clear();
            auto const& values = afterdav::hud::history();
            int const head = afterdav::hud::historyHead();
            float const step = (HUD_WIDTH - 20.f) / static_cast<float>(afterdav::hud::HISTORY);
            float const base = 53.f;
            for (int index = 0; index < afterdav::hud::HISTORY; ++index) {
                float const value = values[(head + index) % afterdav::hud::HISTORY];
                if (value <= 0.f) {
                    continue;
                }
                float const x = 10.f + step * (static_cast<float>(index) + 0.5f);
                float const height = 30.f * std::clamp(value / target, 0.05f, 1.f);
                m_hudGraph->drawSegment(
                    CCPoint(x, base), CCPoint(x, base + height), step * 0.32f,
                    color4(rate(value), static_cast<int>(230.f * m_opacity))
                );
            }
        }

        void hudTick(float) {
            updateHud();
        }

        static float distance(CCPoint const& a, CCPoint const& b) {
            float const dx = a.x - b.x;
            float const dy = a.y - b.y;
            return std::sqrt(dx * dx + dy * dy);
        }

        static float defaultScale() {
            return isMobileHost() ? 0.85f : 1.f;
        }

        void dragTo(CCPoint const& world) {
            m_topLeft = CCPoint(
                m_gestureTopLeft.x + (world.x - m_startWorld.x),
                m_gestureTopLeft.y + (world.y - m_startWorld.y)
            );
            clampTopLeft();
            applyTransform();
        }

        bool touchable() {
            if (!m_shown || !m_root || !isRunning()) {
                return false;
            }
            for (CCNode* node = this; node; node = node->getParent()) {
                if (!node->isVisible()) {
                    return false;
                }
            }
            return true;
        }

        CCRect handleRect() const {
            return CCRect(viewWidth() - MINI_HANDLE, -6.f, MINI_HANDLE + 6.f, MINI_HANDLE + 6.f);
        }

        CCRect worldPanelRect(float margin) const {
            float const width = viewWidth() * viewScale();
            float const height = m_height * viewScale();
            return CCRect(m_topLeft.x - margin, m_topLeft.y - height - margin, width + margin * 2.f, height + margin * 2.f);
        }

        float maxScale() const {
            auto const area = miniPlayArea();
            float const fitWidth = (area.size.width - 4.f) / MINI_WIDTH;
            float const fitHeight = (area.size.height - 4.f) / std::max(m_height, 1.f);
            return std::max(MINI_SCALE_MIN, std::min({ MINI_SCALE_MAX, fitWidth, fitHeight }));
        }

        float clampScale(float value) const {
            return std::clamp(value, MINI_SCALE_MIN, maxScale());
        }

        void clampTopLeft() {
            auto const area = miniPlayArea();
            float const width = viewWidth() * viewScale();
            float const height = m_height * viewScale();
            float const minX = area.getMinX() + 2.f;
            float const maxX = std::max(minX, area.getMaxX() - width - 2.f);
            float const minY = area.getMinY() + height + 2.f;
            float const maxY = std::max(minY, area.getMaxY() - 2.f);
            m_topLeft.x = std::clamp(m_topLeft.x, minX, maxX);
            m_topLeft.y = std::clamp(m_topLeft.y, minY, maxY);
        }

        void applyTransform() {
            if (!m_root) {
                return;
            }
            m_root->setScale(viewScale());
            m_root->setPosition(CCPoint(m_topLeft.x, m_topLeft.y - m_height * viewScale()));
        }

        void loadGeometry() {
            auto const area = miniPlayArea();
            auto* mod = Mod::get();
            double const savedX = mod->getSavedValue<double>(MINI_X_KEY, -1.0);
            double const savedY = mod->getSavedValue<double>(MINI_Y_KEY, -1.0);
            double const savedScale = mod->getSavedValue<double>(MINI_SCALE_KEY, -1.0);
            m_scale = savedScale > 0.0 ? static_cast<float>(savedScale) : defaultScale();
            m_scale = clampScale(m_scale);
            m_hud = m_scale <= HUD_THRESHOLD;
            if (m_hud) {
                m_height = HUD_HEIGHT;
            }
            if (savedX >= 0.0 && savedX <= 1.0 && savedY >= 0.0 && savedY <= 1.5) {
                m_topLeft = CCPoint(
                    area.getMinX() + static_cast<float>(savedX) * area.size.width,
                    area.getMinY() + static_cast<float>(savedY) * area.size.height
                );
            }
            else {
                m_topLeft = CCPoint(area.getMaxX() - MINI_WIDTH * m_scale - 14.f, area.getMaxY() - 64.f);
            }
            clampTopLeft();
        }

        void saveGeometry() {
            auto const area = miniPlayArea();
            auto* mod = Mod::get();
            mod->setSavedValue<double>(MINI_X_KEY, (m_topLeft.x - area.getMinX()) / std::max(1.f, area.size.width));
            mod->setSavedValue<double>(MINI_Y_KEY, (m_topLeft.y - area.getMinY()) / std::max(1.f, area.size.height));
            mod->setSavedValue<double>(MINI_SCALE_KEY, m_scale);
        }

        void resetGesture() {
            m_gesture = Gesture::None;
            m_touchA = -1;
            m_touchB = -1;
            if (m_pressedItem >= 0) {
                m_pressedItem = -1;
                if (m_bg && m_shown) {
                    drawBackground();
                }
            }
        }

        void beginPinch() {
            m_gesture = Gesture::Pinch;
            if (m_pressedItem >= 0) {
                m_pressedItem = -1;
                drawBackground();
            }
            m_pinchStart = std::max(12.f, distance(m_posA, m_posB));
            m_gestureScale = m_scale;
            m_gestureTopLeft = m_topLeft;
            m_startWorld = CCPoint((m_posA.x + m_posB.x) * 0.5f, (m_posA.y + m_posB.y) * 0.5f);
        }

        void updatePinch() {
            CCPoint const center((m_posA.x + m_posB.x) * 0.5f, (m_posA.y + m_posB.y) * 0.5f);
            float const ratio = distance(m_posA, m_posB) / m_pinchStart;
            if (m_hud) {
                m_scale = clampScale(m_gestureScale * ratio);
                dragTo(center);
                return;
            }
            CCPoint const origin(m_gestureTopLeft.x, m_gestureTopLeft.y - m_height * m_gestureScale);
            CCPoint const pivot(
                (m_startWorld.x - origin.x) / m_gestureScale,
                (m_startWorld.y - origin.y) / m_gestureScale
            );
            float const nextScale = clampScale(m_gestureScale * ratio);
            CCPoint const nextOrigin(center.x - pivot.x * nextScale, center.y - pivot.y * nextScale);
            m_scale = nextScale;
            m_topLeft = CCPoint(nextOrigin.x, nextOrigin.y + m_height * nextScale);
            clampTopLeft();
            applyTransform();
        }

        void finishTouch(CCTouch* touch, bool allowAction) {
            if (!touch) {
                return;
            }
            int const id = touch->getID();
            if (id == m_touchB) {
                m_touchB = -1;
                if (m_gesture == Gesture::Pinch) {
                    m_gesture = Gesture::Spent;
                    saveGeometry();
                    rebuild();
                    refreshBackdrop();
                }
                return;
            }
            if (id != m_touchA) {
                return;
            }
            Gesture const gesture = m_gesture;
            int const pressed = m_pressedItem;
            m_touchA = -1;
            m_touchB = -1;
            m_gesture = Gesture::None;
            m_pressedItem = -1;
            switch (gesture) {
                case Gesture::Press: {
                    drawBackground();
                    if (allowAction && m_hud) {
                        playUiSound("afterdav-ui-tap.wav");
                        m_scale = 1.f;
                        rebuild();
                        saveGeometry();
                        break;
                    }
                    if (!allowAction || pressed < 0 || pressed >= static_cast<int>(m_items.size())) {
                        break;
                    }
                    CCPoint const local = m_root->convertToNodeSpace(touch->getLocation());
                    if (itemAt(local) != pressed) {
                        break;
                    }
                    Item const item = m_items[pressed];
                    act(item.hit, item.index);
                    break;
                }
                case Gesture::Drag:
                    saveGeometry();
                    refreshBackdrop();
                    break;
                case Gesture::Resize:
                case Gesture::Pinch:
                    saveGeometry();
                    rebuild();
                    refreshBackdrop();
                    break;
                default:
                    break;
            }
        }

        int itemAt(CCPoint const& local) const {
            for (int index = static_cast<int>(m_items.size()) - 1; index >= 0; --index) {
                auto const& item = m_items[index];
                if (item.hit == Hit::None) {
                    continue;
                }
                if (item.rect.containsPoint(local)) {
                    return index;
                }
            }
            return -1;
        }

        void refreshBackdrop() {
            if (m_shown && getUIGlass()) {
                glass::captureBackdrop(this);
            }
        }

        void glassTick(float) {
            if (m_gesture == Gesture::None) {
                refresh();
            }
        }

        std::string signature() const {
            ccColor3B const primary = getUIPrimaryColor();
            ccColor3B const surface = getUISurfaceColor();
            ccColor3B const text = getUITextColor();
            int modules = inGame() ? 1 : 0;
            if (m_page == Page::Fps) {
                for (int index = 0; index < MODULE_COUNT; ++index) {
                    modules |= moduleOn(index) ? (2 << index) : 0;
                }
            }
            return fmt::format(
                "{}|{}|{}|{}|{}|{}|{}|{}|{:.2f}|{}|{:.2f}|{}|{:02x}{:02x}{:02x}|{:02x}{:02x}{:02x}|{:02x}{:02x}{:02x}|{}",
                state.stageIndex, stageTotalCount(), state.isEnabled, state.orbBufferEnabled,
                Mod::get()->getSettingValue<bool>("spam-enabled"), static_cast<int>(m_page), miniStyleIndex(),
                uiSpanish(), miniOpacity(), getUIGlow(), getUIFontScale(), miniLite(),
                primary.r, primary.g, primary.b, surface.r, surface.g, surface.b, text.r, text.g, text.b, modules
            );
        }

        void buildItems() {
            m_items.clear();
            if (m_hud) {
                m_height = HUD_HEIGHT;
                return;
            }
            float const width = MINI_WIDTH;
            float cursor = MINI_HEADER + 2.f;
            float const iconTop = (MINI_HEADER - MINI_ICON) * 0.5f;
            bool const settingsPage = m_page == Page::Settings;

            auto push = [this](Item item) {
                m_items.push_back(std::move(item));
            };

            Item close;
            close.hit = Hit::Close;
            close.look = Look::Icon;
            close.top = iconTop;
            close.rect = CCRect(width - MINI_PAD - MINI_ICON, 0.f, MINI_ICON, MINI_ICON);
            push(close);

            Item expand;
            expand.hit = Hit::Expand;
            expand.look = Look::Icon;
            expand.top = iconTop;
            expand.rect = CCRect(width - MINI_PAD - MINI_ICON * 2.f - 4.f, 0.f, MINI_ICON, MINI_ICON);
            push(expand);

            Item gear;
            gear.hit = Hit::Gear;
            gear.look = Look::Icon;
            gear.top = iconTop;
            gear.on = settingsPage;
            gear.rect = CCRect(width - MINI_PAD - MINI_ICON * 3.f - 8.f, 0.f, MINI_ICON, MINI_ICON);
            push(gear);

            float const innerWidth = width - MINI_PAD * 2.f;

            if (m_page == Page::Modes) {
                int const total = stageTotalCount();
                int const rows = (total + MINI_COLUMNS - 1) / MINI_COLUMNS;
                float const cellWidth = (innerWidth - MINI_GAP * static_cast<float>(MINI_COLUMNS - 1)) / static_cast<float>(MINI_COLUMNS);
                for (int index = 0; index < total; ++index) {
                    int const row = index / MINI_COLUMNS;
                    int const column = index % MINI_COLUMNS;
                    Item chip;
                    chip.hit = Hit::Stage;
                    chip.look = Look::Chip;
                    chip.index = index;
                    chip.top = cursor + static_cast<float>(row) * (MINI_CELL_H + MINI_GAP);
                    chip.rect = CCRect(MINI_PAD + static_cast<float>(column) * (cellWidth + MINI_GAP), 0.f, cellWidth, MINI_CELL_H);
                    chip.text = miniUpper(stageLabelAt(index));
                    chip.on = index == state.stageIndex;
                    chip.warn = !stageEnabledAt(index);
                    push(chip);
                }
                cursor += static_cast<float>(rows) * (MINI_CELL_H + MINI_GAP) + 3.f;

                float const half = (innerWidth - MINI_GAP * 2.f) / 3.f;
                Item orb;
                orb.hit = Hit::Orb;
                orb.look = Look::Toggle;
                orb.top = cursor;
                orb.rect = CCRect(MINI_PAD, 0.f, half, MINI_CELL_H);
                orb.text = "ORB";
                orb.on = state.orbBufferEnabled;
                push(orb);

                Item spam;
                spam.hit = Hit::Spam;
                spam.look = Look::Toggle;
                spam.top = cursor;
                spam.rect = CCRect(MINI_PAD + half + MINI_GAP, 0.f, half, MINI_CELL_H);
                spam.text = "SPAM";
                spam.on = Mod::get()->getSettingValue<bool>("spam-enabled");
                push(spam);

                Item boost;
                boost.hit = Hit::FpsPage;
                boost.look = Look::Button;
                boost.top = cursor;
                boost.rect = CCRect(MINI_PAD + (half + MINI_GAP) * 2.f, 0.f, half, MINI_CELL_H);
                boost.text = "FPS";
                push(boost);
                cursor += MINI_CELL_H + 8.f;

                Item caption;
                caption.look = Look::Caption;
                caption.top = cursor;
                caption.left = true;
                caption.rect = CCRect(MINI_PAD, 0.f, innerWidth, 12.f);
                caption.text = stageText();
                caption.warn = !state.isEnabled;
                push(caption);
                cursor += 14.f;
            }
            else if (m_page == Page::Fps) {
                float const half = (innerWidth - MINI_GAP) * 0.5f;
                for (int index = 0; index < MODULE_COUNT; ++index) {
                    Item module;
                    module.hit = Hit::Module;
                    module.look = Look::Toggle;
                    module.index = index;
                    module.top = cursor + static_cast<float>(index / 2) * (MINI_CELL_H + MINI_GAP);
                    module.rect = CCRect(MINI_PAD + static_cast<float>(index % 2) * (half + MINI_GAP), 0.f, half, MINI_CELL_H);
                    module.text = moduleName(index);
                    module.on = moduleOn(index);
                    push(module);
                }
                cursor += static_cast<float>((MODULE_COUNT + 1) / 2) * (MINI_CELL_H + MINI_GAP);

                Item back;
                back.hit = Hit::FpsPage;
                back.look = Look::Button;
                back.top = cursor;
                back.rect = CCRect(MINI_PAD, 0.f, innerWidth, MINI_CELL_H);
                back.text = tr2("back", "volver");
                push(back);
                cursor += MINI_CELL_H + 4.f;
            }
            else {
                int const styleNow = miniStyleIndex();
                static char const* const styleEn[3] = { "classic", "glass", "potato" };
                static char const* const styleEs[3] = { "clásico", "cristal", "patata" };

                Item styleCaption;
                styleCaption.look = Look::Caption;
                styleCaption.left = true;
                styleCaption.top = cursor + 7.f;
                styleCaption.rect = CCRect(MINI_PAD, 0.f, 60.f, 12.f);
                styleCaption.text = tr2("style", "estilo");
                push(styleCaption);

                Item styleButton;
                styleButton.hit = Hit::Style;
                styleButton.look = Look::Button;
                styleButton.top = cursor;
                styleButton.rect = CCRect(MINI_PAD + 64.f, 0.f, innerWidth - 64.f, MINI_CELL_H);
                styleButton.text = uiSpanish() ? styleEs[styleNow] : styleEn[styleNow];
                push(styleButton);
                cursor += MINI_CELL_H + 7.f;

                Item colorCaption;
                colorCaption.look = Look::Caption;
                colorCaption.left = true;
                colorCaption.top = cursor;
                colorCaption.rect = CCRect(MINI_PAD, 0.f, innerWidth, 12.f);
                colorCaption.text = tr2("color", "color");
                push(colorCaption);
                cursor += 15.f;

                ccColor3B const currentPrimary = getUIPrimaryColor();
                float const pitch = innerWidth / static_cast<float>(MINI_SWATCH_COLUMNS);
                int const swatchRows = (THEME_COUNT + MINI_SWATCH_COLUMNS - 1) / MINI_SWATCH_COLUMNS;
                for (int index = 0; index < THEME_COUNT; ++index) {
                    int const row = index / MINI_SWATCH_COLUMNS;
                    int const column = index % MINI_SWATCH_COLUMNS;
                    ccColor3B const themePrimary = hexColor(THEMES[index].primary);
                    Item swatch;
                    swatch.hit = Hit::Theme;
                    swatch.look = Look::Swatch;
                    swatch.index = index;
                    swatch.top = cursor + static_cast<float>(row) * 22.f;
                    swatch.rect = CCRect(MINI_PAD + static_cast<float>(column) * pitch, 0.f, pitch, 22.f);
                    swatch.tint = themePrimary;
                    swatch.on = themePrimary.r == currentPrimary.r && themePrimary.g == currentPrimary.g && themePrimary.b == currentPrimary.b;
                    push(swatch);
                }
                cursor += static_cast<float>(swatchRows) * 22.f + 6.f;

                auto stepper = [&](std::string const& caption, std::string const& value, Hit down, Hit up) {
                    Item label;
                    label.look = Look::Caption;
                    label.left = true;
                    label.top = cursor + 7.f;
                    label.rect = CCRect(MINI_PAD, 0.f, 60.f, 12.f);
                    label.text = caption;
                    push(label);

                    float const buttonSize = 26.f;
                    Item minus;
                    minus.hit = down;
                    minus.look = Look::Minus;
                    minus.top = cursor;
                    minus.rect = CCRect(MINI_PAD + 64.f, 0.f, buttonSize, MINI_CELL_H);
                    push(minus);

                    Item plus;
                    plus.hit = up;
                    plus.look = Look::Plus;
                    plus.top = cursor;
                    plus.rect = CCRect(width - MINI_PAD - buttonSize, 0.f, buttonSize, MINI_CELL_H);
                    push(plus);

                    Item number;
                    number.look = Look::Value;
                    number.top = cursor;
                    number.rect = CCRect(MINI_PAD + 64.f + buttonSize, 0.f, innerWidth - 64.f - buttonSize * 2.f, MINI_CELL_H);
                    number.text = value;
                    push(number);
                    cursor += MINI_CELL_H + 5.f;
                };

                stepper(
                    tr2("size", "tamaño"),
                    fmt::format("{}%", static_cast<int>(std::lround(m_scale * 100.f))),
                    Hit::SizeDown, Hit::SizeUp
                );
                stepper(
                    tr2("opacity", "opacidad"),
                    fmt::format("{}%", static_cast<int>(std::lround(miniOpacity() * 100.f))),
                    Hit::OpacityDown, Hit::OpacityUp
                );

                float const half = (innerWidth - MINI_GAP) * 0.5f;
                Item language;
                language.hit = Hit::Language;
                language.look = Look::Button;
                language.top = cursor + 2.f;
                language.rect = CCRect(MINI_PAD, 0.f, half, MINI_CELL_H);
                language.text = uiSpanish() ? "EN" : "ES";
                push(language);

                Item more;
                more.hit = Hit::More;
                more.look = Look::Button;
                more.top = cursor + 2.f;
                more.rect = CCRect(MINI_PAD + half + MINI_GAP, 0.f, half * 0.65f, MINI_CELL_H);
                more.text = "conf";
                push(more);

                Item help;
                help.hit = Hit::Help;
                help.look = Look::Button;
                help.top = cursor + 2.f;
                help.rect = CCRect(MINI_PAD + half + MINI_GAP + half * 0.65f + MINI_GAP * 0.5f, 0.f, half * 0.35f - MINI_GAP * 0.5f, MINI_CELL_H);
                help.text = tr2("?", "?");
                push(help);
                cursor += MINI_CELL_H + 4.f;
            }

            m_height = cursor + MINI_BOTTOM;
            for (auto& item : m_items) {
                item.rect.origin.y = m_height - item.top - item.rect.size.height;
            }
        }

        void drawGear(CCPoint const& center, float radius, ccColor4F color) {
            for (int tooth = 0; tooth < 8; ++tooth) {
                float const angle = static_cast<float>(tooth) * MINI_PI * 0.25f;
                CCPoint const direction(std::cos(angle), std::sin(angle));
                m_bg->drawSegment(
                    ccpAdd(center, ccpMult(direction, radius * 0.66f)),
                    ccpAdd(center, ccpMult(direction, radius)),
                    1.5f,
                    color
                );
            }
            m_bg->drawCircle(center, radius * 0.7f, color4(0, 0, 0, 0), 1.6f, color, 22);
            m_bg->drawCircle(center, radius * 0.24f, color, 0.f, color4(0, 0, 0, 0), 14);
        }

        void drawExpand(CCPoint const& center, float reach, ccColor4F color) {
            CCPoint const a(center.x - reach, center.y - reach);
            CCPoint const b(center.x + reach, center.y + reach);
            m_bg->drawSegment(a, b, 1.3f, color);
            float const head = 4.5f;
            m_bg->drawSegment(b, CCPoint(b.x - head, b.y), 1.3f, color);
            m_bg->drawSegment(b, CCPoint(b.x, b.y - head), 1.3f, color);
            m_bg->drawSegment(a, CCPoint(a.x + head, a.y), 1.3f, color);
            m_bg->drawSegment(a, CCPoint(a.x, a.y + head), 1.3f, color);
        }

        void drawCross(CCPoint const& center, float reach, ccColor4F color) {
            m_bg->drawSegment(CCPoint(center.x - reach, center.y - reach), CCPoint(center.x + reach, center.y + reach), 1.4f, color);
            m_bg->drawSegment(CCPoint(center.x - reach, center.y + reach), CCPoint(center.x + reach, center.y - reach), 1.4f, color);
        }

        void drawBackground() {
            if (!m_bg || !m_shadow) {
                return;
            }
            glass::clear(m_bg);
            m_shadow->clear();
            m_opacity = miniOpacity();
            float const op = m_opacity;
            auto A = [op](int alpha) {
                return std::clamp(static_cast<int>(static_cast<float>(alpha) * op), 0, 255);
            };
            ccColor4F const none = color4(0, 0, 0, 0);
            bool const lite = miniLite() || inGame();
            int style = miniStyleIndex();
            if (lite && style == 1) {
                style = 0;
            }
            ccColor3B const surface = getUISurfaceColor();
            ccColor3B const shellTint = color3(
                static_cast<int>(surface.r * 0.88f),
                static_cast<int>(surface.g * 0.88f),
                static_cast<int>(surface.b * 0.92f)
            );
            float const width = viewWidth();
            float const radius = style == 2 ? 8.f : 16.f;
            CCRect const full(0.f, 0.f, width, m_height);

            if (style != 2 && !lite) {
                if (getUIGlow()) {
                    for (int ring = 4; ring >= 1; --ring) {
                        float const spread = 3.f * static_cast<float>(ring);
                        drawCurvedRectFlat(
                            m_shadow,
                            CCRect(-spread, -spread, width + spread * 2.f, m_height + spread * 2.f),
                            radius + spread,
                            color4(accentColor(), A(5)),
                            none,
                            0.f
                        );
                    }
                }
                drawCurvedRectFlat(m_shadow, CCRect(-3.f, -6.f, width + 6.f, m_height + 6.f), radius + 3.f, color4(0, 0, 0, A(78)), none, 0.f);
            }

            if (style == 1) {
                drawCurvedRectFlat(m_shadow, full, radius, color4(shellTint, A(120)), none, 0.f);
                drawCurvedRect(m_bg, full, radius, color4(shellTint, A(205)), color4(255, 255, 255, A(90)), 1.f);
            }
            else if (style == 0) {
                drawCurvedRectFlat(m_bg, full, radius, color4(shellTint, A(252)), color4(accentColor(), A(120)), 1.f);
            }
            else {
                drawCurvedRectFlat(m_bg, full, radius, color4(shellTint, A(255)), panelTint(A(40)), 1.f);
            }

            float const itemRadius = style == 2 ? 4.f : 8.f;
            for (int index = 0; index < static_cast<int>(m_items.size()); ++index) {
                auto const& item = m_items[index];
                bool const pressed = index == m_pressedItem;
                CCRect const rect = item.rect;
                CCPoint const center(rect.getMidX(), rect.getMidY());
                switch (item.look) {
                    case Look::Chip: {
                        if (item.on) {
                            ccColor3B const fill = item.warn ? warningColor() : accentColor();
                            drawCurvedRectFlat(m_bg, rect, itemRadius, color4(fill, A(pressed ? 255 : 238)), panelTint(A(60)), 1.f);
                        }
                        else {
                            drawCurvedRectFlat(m_bg, rect, itemRadius, panelTint(A(pressed ? 40 : 14)), panelTint(A(42)), 1.f);
                        }
                        break;
                    }
                    case Look::Toggle: {
                        float const dotX = rect.getMinX() + 11.f;
                        if (item.on) {
                            drawCurvedRectFlat(m_bg, rect, itemRadius, color4(accentColor(), A(pressed ? 90 : 54)), color4(accentColor(), A(210)), 1.f);
                            m_bg->drawCircle(CCPoint(dotX, center.y), 4.f, color4(accentColor(), A(255)), 0.f, none, 16);
                        }
                        else {
                            drawCurvedRectFlat(m_bg, rect, itemRadius, panelTint(A(pressed ? 30 : 10)), panelTint(A(38)), 1.f);
                            m_bg->drawCircle(CCPoint(dotX, center.y), 3.f, panelTint(A(80)), 0.f, none, 16);
                        }
                        break;
                    }
                    case Look::Button:
                        if (item.hit == Hit::Help) {
                            drawCurvedRectFlat(m_bg, rect, itemRadius, color4(helpFill(), A(pressed ? 190 : 255)), color4(255, 255, 255, A(style == 1 ? 190 : 90)), 1.5f);
                            break;
                        }
                        drawCurvedRectFlat(m_bg, rect, itemRadius, color4(accentColor(), A(pressed ? 70 : 32)), color4(accentColor(), A(130)), 1.f);
                        break;
                    case Look::Minus:
                    case Look::Plus: {
                        drawCurvedRectFlat(m_bg, rect, itemRadius, panelTint(A(pressed ? 34 : 12)), panelTint(A(40)), 1.f);
                        ccColor4F const glyph = color4(softTextColor(), A(255));
                        m_bg->drawSegment(CCPoint(center.x - 5.f, center.y), CCPoint(center.x + 5.f, center.y), 1.3f, glyph);
                        if (item.look == Look::Plus) {
                            m_bg->drawSegment(CCPoint(center.x, center.y - 5.f), CCPoint(center.x, center.y + 5.f), 1.3f, glyph);
                        }
                        break;
                    }
                    case Look::Swatch: {
                        m_bg->drawCircle(center, 7.f, color4(item.tint, A(255)), 1.f, panelTint(A(60)), 22);
                        if (item.on) {
                            m_bg->drawCircle(center, 9.4f, none, 1.6f, color4(onSurfaceStrong(), A(240)), 26);
                        }
                        break;
                    }
                    case Look::Icon: {
                        bool const lit = item.on || pressed;
                        if (lit) {
                            drawCurvedRectFlat(m_bg, rect, itemRadius, color4(accentColor(), A(item.on ? 70 : 40)), color4(accentColor(), A(180)), 1.f);
                        }
                        else {
                            drawCurvedRectFlat(m_bg, rect, itemRadius, panelTint(A(10)), panelTint(A(30)), 1.f);
                        }
                        ccColor4F const glyph = color4(lit ? accentColor() : softTextColor(), A(255));
                        if (item.hit == Hit::Gear) {
                            drawGear(center, 7.f, glyph);
                        }
                        else if (item.hit == Hit::Expand) {
                            drawExpand(center, 4.5f, glyph);
                        }
                        else if (item.hit == Hit::Close) {
                            drawCross(center, 4.2f, glyph);
                        }
                        break;
                    }
                    default:
                        break;
                }
            }

            ccColor4F const grip = color4(softTextColor(), A(150));
            for (int line = 0; line < 3; ++line) {
                float const offset = 5.f + static_cast<float>(line) * 4.f;
                m_bg->drawSegment(CCPoint(width - 4.f, 4.f + offset), CCPoint(width - 4.f - offset, 4.f), 1.1f, grip);
            }
        }

        void fit(CCLabelBMFont* label, float maxWidth) {
            if (!label) {
                return;
            }
            float const labelWidth = label->getContentSize().width * label->getScale();
            if (labelWidth > maxWidth && labelWidth > 0.f) {
                label->setScale(label->getScale() * maxWidth / labelWidth);
            }
        }

        CCLabelBMFont* addLabel(std::string const& text, bool display, float scale, ccColor3B color, CCPoint const& position, bool leftAligned, float maxWidth) {
            auto* label = makeLabel(text, display, scale / std::max(0.1f, getUIFontScale()), color);
            if (!label) {
                return nullptr;
            }
            label->setOpacity(static_cast<GLubyte>(255.f * m_opacity));
            fit(label, maxWidth);
            label->setAnchorPoint(CCPoint(leftAligned ? 0.f : 0.5f, 0.5f));
            label->setPosition(position);
            m_content->addChild(label);
            return label;
        }

        void buildLabels() {
            if (!m_content) {
                return;
            }
            m_content->removeAllChildrenWithCleanup(true);
            m_fpsLabel = nullptr;
            m_hudFps = nullptr;
            m_hudGraph = nullptr;
            if (m_hud) {
                m_hudGraph = makeDrawNode();
                if (m_hudGraph) {
                    m_content->addChild(m_hudGraph);
                }
                buildHud();
                return;
            }
            m_fpsShown = afterdav::turbo::fpsNow();
            m_fpsLabel = addLabel(
                fmt::format("{} FPS", m_fpsShown), false, 0.5f, onSurfaceStrong(),
                CCPoint(MINI_PAD, 9.f), true, 90.f
            );
            float const headerY = m_height - MINI_HEADER * 0.5f;
            if (auto* mark = makeLogoMark(17.f)) {
                mark->setPosition(CCPoint(MINI_PAD + 9.f, headerY));
                mark->setOpacity(static_cast<GLubyte>(235.f * m_opacity));
                m_content->addChild(mark);
            }
            std::string title = m_page == Page::Settings
                ? tr2("settings", "ajustes")
                : (m_page == Page::Fps ? std::string("FPS") : miniUpper(stageLabelAt(state.stageIndex)));
            addLabel(
                title, true, 0.5f,
                (m_page == Page::Modes && !state.isEnabled) ? warningColor() : onSurfaceStrong(),
                CCPoint(MINI_PAD + 24.f, headerY), true, 82.f
            );

            for (auto const& item : m_items) {
                if (item.text.empty()) {
                    continue;
                }
                CCPoint const center(item.rect.getMidX(), item.rect.getMidY());
                switch (item.look) {
                    case Look::Chip: {
                        ccColor3B color = softTextColor();
                        if (item.on) {
                            color = miniInkOn(item.warn ? warningColor() : accentColor());
                        }
                        addLabel(item.text, true, 0.42f, color, center, false, item.rect.size.width - 6.f);
                        break;
                    }
                    case Look::Toggle: {
                        addLabel(
                            item.text, true, 0.4f, item.on ? onSurfaceStrong() : softTextColor(),
                            CCPoint(item.rect.getMinX() + 21.f, center.y), true, item.rect.size.width - 26.f
                        );
                        break;
                    }
                    case Look::Button:
                        addLabel(item.text, true, item.hit == Hit::Help ? 0.55f : 0.42f, item.hit == Hit::Help ? helpInk() : (lightSurface() ? accentColor() : secondaryColor()), center, false, item.rect.size.width - 8.f);
                        break;
                    case Look::Value:
                        addLabel(item.text, false, 0.6f, onSurfaceStrong(), center, false, item.rect.size.width - 6.f);
                        break;
                    case Look::Caption:
                        addLabel(
                            item.text, false, 0.56f, item.warn ? warningColor() : softTextColor(),
                            CCPoint(item.rect.getMinX(), center.y), item.left, item.rect.size.width
                        );
                        break;
                    default:
                        break;
                }
            }
        }

        void rebuild() {
            if (!m_root) {
                return;
            }
            m_signature = signature();
            m_opacity = miniOpacity();
            bool const wasHud = m_hud;
            m_hud = m_scale <= HUD_THRESHOLD;
            buildItems();
            m_scale = clampScale(m_scale);
            if (m_shown && m_hud) {
                if (!wasHud) {
                    afterdav::hud::reset();
                }
                startHud();
            }
            else {
                stopHud();
            }
            clampTopLeft();
            drawBackground();
            buildLabels();
            applyTransform();
        }

        void act(Hit hit, int index) {
            auto* mod = Mod::get();
            switch (hit) {
                case Hit::Stage:
                    playUiSound("afterdav-ui-tap.wav");
                    setStageIndex(index);
                    refresh();
                    break;
                case Hit::Orb:
                    playUiSound("afterdav-ui-tap.wav");
                    setOrbBufferEnabled(!state.orbBufferEnabled);
                    rebuild();
                    break;
                case Hit::Spam:
                    playUiSound("afterdav-ui-tap.wav");
                    spamToggle();
                    rebuild();
                    break;
                case Hit::Gear:
                    playUiSound("afterdav-ui-tab.wav");
                    m_page = m_page == Page::Settings ? Page::Modes : Page::Settings;
                    rebuild();
                    refreshBackdrop();
                    break;
                case Hit::FpsPage:
                    playUiSound("afterdav-ui-tab.wav");
                    m_page = m_page == Page::Fps ? Page::Modes : Page::Fps;
                    rebuild();
                    refreshBackdrop();
                    break;
                case Hit::Module:
                    playUiSound("afterdav-ui-tap.wav");
                    toggleModule(index);
                    rebuild();
                    break;
                case Hit::Expand: {
                    Ref<AfterdavOverlay> owner = m_owner;
                    if (owner) {
                        owner->openPanel();
                    }
                    break;
                }
                case Hit::Close: {
                    playUiSound("afterdav-ui-close.wav");
                    mod->setSettingValue<bool>(MINI_MODE_KEY, false);
                    if (m_owner) {
                        m_owner->syncMini();
                    }
                    break;
                }
                case Hit::Style: {
                    playUiSound("afterdav-ui-tap.wav");
                    int const next = (miniStyleIndex() + 1) % 3;
                    mod->setSettingValue<bool>("potato-mode", next == 2);
                    if (next != 2) {
                        mod->setSettingValue<bool>("ui-glass", next == 1);
                    }
                    if (next == 1) {
                        glass::captureBackdrop(this);
                    }
                    say("style: {}", next == 2 ? "potato" : (next == 1 ? "glass" : "classic"));
                    if (m_owner) {
                        m_owner->rebuildDeck();
                    }
                    rebuild();
                    refreshBackdrop();
                    break;
                }
                case Hit::Theme: {
                    if (index < 0 || index >= THEME_COUNT) {
                        break;
                    }
                    playUiSound("afterdav-ui-tap.wav");
                    auto const& theme = THEMES[index];
                    mod->setSettingValue<ccColor3B>("ui-primary-color", hexColor(theme.primary));
                    mod->setSettingValue<ccColor3B>("ui-secondary-color", hexColor(theme.secondary));
                    mod->setSettingValue<ccColor3B>("ui-surface-color", hexColor(theme.surface));
                    mod->setSettingValue<ccColor3B>("ui-text-color", hexColor(theme.text));
                    if (m_owner) {
                        m_owner->rebuildDeck();
                    }
                    rebuild();
                    refreshBackdrop();
                    break;
                }
                case Hit::SizeDown:
                case Hit::SizeUp: {
                    playUiSound("afterdav-ui-tap.wav");
                    float const step = hit == Hit::SizeUp ? 0.1f : -0.1f;
                    m_scale = clampScale(std::round((m_scale + step) * 10.f) / 10.f);
                    rebuild();
                    saveGeometry();
                    break;
                }
                case Hit::OpacityDown:
                case Hit::OpacityUp: {
                    playUiSound("afterdav-ui-tap.wav");
                    float const step = hit == Hit::OpacityUp ? 0.05f : -0.05f;
                    float const next = std::clamp(std::round((miniOpacity() + step) * 20.f) / 20.f, MINI_OPACITY_MIN, 1.f);
                    mod->setSettingValue<double>(MINI_OPACITY_KEY, static_cast<double>(next));
                    rebuild();
                    break;
                }
                case Hit::Language: {
                    playUiSound("afterdav-ui-tap.wav");
                    std::string const current = Mod::get()->getSettingValue<std::string>("ui-language");
                    std::string next = current == "en" ? "es" : "en";
                    mod->setSettingValue<std::string>("ui-language", next);
                    if (m_owner) {
                        m_owner->rebuildDeck();
                    }
                    rebuild();
                    break;
                }
                case Hit::More: {
                    playUiSound("afterdav-ui-tap.wav");
                    if (m_owner) {
                        m_owner->openPrefsFromMini();
                    }
                    break;
                }
                case Hit::Help: {
                    playUiSound("afterdav-ui-tap.wav");
                    if (m_owner) {
                        m_owner->showHelp();
                    }
                    break;
                }
                default:
                    break;
            }
        }
    };

    AfterdavOverlay* AfterdavOverlay::create() {
        auto* overlay = new AfterdavOverlay();
        if (overlay && overlay->init()) {
            overlay->autorelease();
            return overlay;
        }
        delete overlay;
        return nullptr;
    }

    bool AfterdavOverlay::init() {
        if (!CCLayer::init()) {
            return false;
        }
        auto winSize = CCDirector::get()->getWinSize();
        setContentSize(winSize);
        setAnchorPoint(CCPoint(0.f, 0.f));
        setPosition(CCPoint(0.f, 0.f));
        setTouchMode(kCCTouchesOneByOne);
        setTouchPriority(PANEL_TOUCH_PRIORITY);
        setTouchEnabled(isMobileHost());

        m_scrim = CCLayerColor::create(ccc4(0, 0, 0, 255), winSize.width, winSize.height);
        m_scrim->setOpacity(0);
        m_scrim->setVisible(false);
        addChild(m_scrim, 0);

        m_deck = CCNodeRGBA::create();
        m_deck->setContentSize(CCSize(DECK_WIDTH, DECK_HEIGHT));
        m_deck->setAnchorPoint(CCPoint(0.5f, 0.5f));
        m_deck->setVisible(false);
        addChild(m_deck, 1);

        buildDeck();

        addEventListener(KeyboardInputEvent(), [this](KeyboardInputData& data) {
            if (!g_stageKeyCapture) {
                return false;
            }
            if (!m_prefCapture.empty()) {
                if (data.action != KeyboardInputData::Action::Press) {
                    return true;
                }
                if (data.key == KEY_Escape) {
                    cancelPrefCapture();
                    return true;
                }
                if (data.key == KEY_Delete || data.key == KEY_Backspace) {
                    applyPrefKey(Keybind(), true);
                    return true;
                }
                if (data.key == KEY_None || data.key == KEY_Unknown) {
                    return true;
                }
                Keybind candidate(data.key, data.modifiers);
                auto ownerName = keybindOwnerName(candidate, m_prefCapture);
                if (!ownerName.empty()) {
                    say("{} is already used by {}", lowercaseText(candidate.toString()), ownerName);
                    return true;
                }
                applyPrefKey(candidate, false);
                return true;
            }
            if (data.action != KeyboardInputData::Action::Press) {
                return true;
            }
            if (data.key == KEY_Escape) {
                cancelStageKeyCapture();
                return true;
            }
            if (data.key == KEY_Delete || data.key == KEY_Backspace) {
                applyStageKey(Keybind(), true);
                return true;
            }
            if (data.key == KEY_None || data.key == KEY_Unknown) {
                return true;
            }
            Keybind candidate(data.key, data.modifiers);
            auto settingName = stageKeySetting(state.stageIndex);
            auto ownerName = keybindOwnerName(candidate, settingName);
            if (!ownerName.empty()) {
                say("{} is already used by {}", lowercaseText(candidate.toString()), ownerName);
                refresh();
                return true;
            }
            applyStageKey(candidate, false);
            return true;
        });

        m_launcher = CCNode::create();
        m_launcher->setContentSize(CCSize(68.f, 68.f));
        m_launcher->setAnchorPoint(CCPoint(0.5f, 0.5f));

        m_launcher->setVisible(false);
        addChild(m_launcher, 2);
        rebuildLauncher();

        m_mini = AfterdavMini::create(this);
        if (m_mini) {
            addChild(m_mini, 3);
        }

        layout();
        refresh();
        syncMini();
        return true;
    }

    void AfterdavOverlay::buildDeck() {
        ccColor4F none = color4(0, 0, 0, 0);

        m_shell = nullptr;
        m_stageTrack = nullptr;
        m_logHighlight = nullptr;
        m_statusBeacon = nullptr;
        m_statusLabel = nullptr;
        m_statusDetailLabel = nullptr;
        m_stageIndexLabel = nullptr;
        m_stageNameLabel = nullptr;
        m_stageDescriptionLabel = nullptr;
        m_stagePlaceholderLabel = nullptr;
        m_activityLabel = nullptr;
        m_activityCountLabel = nullptr;
        m_stageHintKeyLabel = nullptr;
        m_stageKeyLabel = nullptr;
        m_stageHintLabel = nullptr;
        m_panelHintKeyLabel = nullptr;
        m_panelHintLabel = nullptr;
        m_copyLabel = nullptr;
        m_tabBar = nullptr;
        m_logPane = nullptr;
        m_stagePane = nullptr;
        m_modeTicksPane = nullptr;
        m_fpsPane = nullptr;
        m_fpsSignature.clear();
        m_fpsBar = nullptr;
        m_fpsStatusLabel = nullptr;
        m_fpsHintLabel = nullptr;
        m_fpsDescLabel = nullptr;
        m_fpsTipLabel = nullptr;
        m_fpsResName = nullptr;
        m_fpsResValue = nullptr;
        m_fpsResGlyphs[0] = nullptr;
        m_fpsResGlyphs[1] = nullptr;
        for (int index = 0; index < FPS_CHIP_COUNT; ++index) { m_fpsChipLabels[index] = nullptr; }
        for (int index = 0; index < FPS_PRESET_COUNT; ++index) { m_fpsPresetLabels[index] = nullptr; }
        m_fpsSwitchSignature.clear();
        m_fpsSwitchBar = nullptr;
        for (int index = 0; index < FPS_PAGE_COUNT; ++index) { m_fpsSwitchLabels[index] = nullptr; }
        m_extraPane = nullptr;
        m_extraBar = nullptr;
        m_extraInfoLabel = nullptr;
        m_extraSignature.clear();
        m_draggingExtra = false;
        m_extraRow = -1;
        for (int index = 0; index < EXTRA_TILE_COUNT; ++index) { m_extraLabels[index] = nullptr; }
        m_boostPane = nullptr;
        m_boostSignature.clear();
        m_boostBar = nullptr;
        for (int index = 0; index < BOOST_TILE_COUNT; ++index) { m_boostLabels[index] = nullptr; }
        for (int index = 0; index < 3; ++index) { m_boostInfoLabels[index] = nullptr; }
        m_capInput = nullptr;
        m_capPending = 0;
        m_simplePane = nullptr;
        m_simpleSignature.clear();
        m_simpleBar = nullptr;
        m_simpleMasterLabel = nullptr;
        m_simpleBulkLabels[0] = nullptr;
        m_simpleBulkLabels[1] = nullptr;
        for (int index = 0; index < SIMPLE_OPT_COUNT; ++index) { m_simpleOptLabels[index] = nullptr; }
        m_simpleShadowLabel = nullptr;
        for (int index = 0; index < 3; ++index) { m_simpleInfoLabels[index] = nullptr; }
        m_bismuthPane = nullptr;
        m_bismuthSignature.clear();
        m_bismuthCfg = false;
        m_bismuthBar = nullptr;
        for (int index = 0; index < BISMUTH_TILE_COUNT; ++index) { m_bismuthLabels[index] = nullptr; }
        for (int index = 0; index < 3; ++index) { m_bismuthInfoLabels[index] = nullptr; }
        m_pathPane = nullptr;
        m_pathSignature.clear();
        m_pathBar = nullptr;
        m_pathStatusLabel = nullptr;
        m_pathTitleLabel = nullptr;
        m_pathHintLabel = nullptr;
        for (int index = 0; index < PATH_CHIP_COUNT; ++index) { m_pathChipLabels[index] = nullptr; }
        for (int index = 0; index < PATH_STEP_COUNT; ++index) {
            m_pathStepNames[index] = nullptr;
            m_pathStepValues[index] = nullptr;
            m_pathStepGlyphs[index * 2] = nullptr;
            m_pathStepGlyphs[index * 2 + 1] = nullptr;
        }
        for (int index = 0; index < PATH_MODE_COUNT; ++index) {
            m_pathTileNames[index] = nullptr;
            m_pathTileStates[index] = nullptr;
            m_pathTileValues[index] = nullptr;
            for (int which = 0; which < 4; ++which) { m_pathTileGlyphs[index * 4 + which] = nullptr; }
        }
        for (int index = 0; index < 3; ++index) { m_pathInfoLabels[index] = nullptr; }
        m_spamPane = nullptr;
        m_spamSignature.clear();
        m_spamBar = nullptr;
        m_spamStatusLabel = nullptr;
        m_spamHintLabel = nullptr;
        for (int index = 0; index < SPAM_CHIP_COUNT; ++index) { m_spamChipLabels[index] = nullptr; }
        for (int index = 0; index < SPAM_STEP_COUNT; ++index) {
            m_spamStepNames[index] = nullptr;
            m_spamStepValues[index] = nullptr;
            m_spamStepGlyphs[index * 2] = nullptr;
            m_spamStepGlyphs[index * 2 + 1] = nullptr;
        }
        for (int index = 0; index < SM_COUNT; ++index) {
            m_spamTileNames[index] = nullptr;
            m_spamTileStates[index] = nullptr;
            m_spamTileValues[index] = nullptr;
            for (int which = 0; which < 4; ++which) { m_spamTileGlyphs[index * 4 + which] = nullptr; }
        }
        m_spamWarn = nullptr;
        m_spamWarnBar = nullptr;
        m_spamWarnTitle = nullptr;
        for (auto*& line : m_spamWarnLines) { line = nullptr; }
        m_spamWarnOk = nullptr;
        m_spamWarnOpen = false;
        m_modeTicksBar = nullptr;
        m_modeTicksHeaderLabel = nullptr;
        m_modeTicksHintLabel = nullptr;
        m_modeTicksAutoLabel = nullptr;
        for (int index = 0; index < MODE_TICK_COUNT; ++index) {
            m_modeTickNameLabels[index] = nullptr;
            m_modeTickValueLabels[index] = nullptr;
            m_modeTickIcons[index] = nullptr;
        }
        for (int index = 0; index < MODE_TICK_COUNT * 4; ++index) { m_modeTickBtnLabels[index] = nullptr; }
        m_modesPane = nullptr;
        m_toolsPane = nullptr;
        m_modesWaveLabel = nullptr;
        m_modesStageLabel = nullptr;
        m_chipBar = nullptr;
        m_stageBackButton = nullptr;
        m_stageForwardButton = nullptr;
        m_copyButton = nullptr;
        m_dismissButton = nullptr;
        m_langButton = nullptr;
        m_miniButton = nullptr;
        m_prefsButton = nullptr;
        m_helpButton = nullptr;
        m_terminalButton = nullptr;
        m_settingsHeaderLabel = nullptr;
        m_pageTitleLabel = nullptr;
        m_settingsHintLabel = nullptr;
        m_settingsBar = nullptr;
        m_themeSwatches = nullptr;
        m_glow = nullptr;
        m_modeIconContainer = nullptr;
        m_configStatusLabel = nullptr;
        m_importButton = nullptr;
        m_exportButton = nullptr;
        m_tutorialButton = nullptr;
        m_diagnosticsButton = nullptr;
        m_creditsButton = nullptr;
        m_floatToggleButton = nullptr;
        m_floatLookButton = nullptr;
        m_floatToggleLabel = nullptr;
        m_clickSoundButton = nullptr;
        m_soundLibraryButton = nullptr;
        m_clickSoundLabel = nullptr;
        m_creditsLayer = nullptr;
        m_prefsLayer = nullptr;
        m_soundLayer = nullptr;
        m_soundBarNode = nullptr;
        m_soundCellsNode = nullptr;
        m_soundDragging = false;
        m_logExpandButton = nullptr;
        m_safeModeButton = nullptr;
        m_safeModeLabel = nullptr;
        m_logLayer = nullptr;
        m_logViewTitleLabel = nullptr;
        m_logViewCountLabel = nullptr;
        m_logViewBar = nullptr;
        for (int index = 0; index < LOG_VIEW_LINE_COUNT; ++index) { m_logViewLines[index] = nullptr; }
        m_modeIcons.clear();
        for (int index = 0; index < LOG_LINE_COUNT; ++index) { m_activityLines[index] = nullptr; }
        for (int index = 0; index < STAGE_MAX_STAGES; ++index) { m_stageNameLabels[index] = nullptr; }
        for (int index = 0; index < 12; ++index) { m_tickBtnLabels[index] = nullptr; }
        for (int index = 0; index < 3; ++index) { m_tickValueLabels[index] = nullptr; }
        for (int index = 0; index < 3; ++index) { m_tickInputs[index] = nullptr; }
        m_orbNameLabel = nullptr;
        m_orbSwitchLabel = nullptr;
        for (auto*& label : m_dhtLabels) { label = nullptr; }
        m_orbNoLabel = nullptr;
        m_tutorialLayer = nullptr;
        m_tutShade = nullptr;
        m_tutFx = nullptr;
        m_tutCursor = nullptr;
        m_tutProgress = nullptr;
        m_tutCard = nullptr;
        m_tutClosing = false;
        m_tabIndY = -1.f;
        m_lastAppliedTab = -1;
        m_barShown[0] = -1.f;
        m_barShown[1] = -1.f;
        m_barShown[2] = -1.f;
        m_editingRow = -1;
        m_draggingSlider = false;
        m_customAddLabel = nullptr;
        m_configsLabel = nullptr;
        m_customRemoveLabel = nullptr;
        for (int index = 0; index < TAB_COUNT; ++index) { m_tabLabels[index] = nullptr; }
        for (int index = 0; index < CHIP_COUNT; ++index) { m_chipLabels[index] = nullptr; }
        for (int index = 0; index < 4; ++index) {
            m_stageTimingLabels[index] = nullptr;
            m_modesNameLabels[index] = nullptr;
            m_modesValueLabels[index] = nullptr;
        }
        for (int index = 0; index < 3; ++index) {
            m_toolsTitleLabels[index] = nullptr;
            m_toolsDescLabels[index] = nullptr;
        }
        m_themeCaptionLabel = nullptr;
        m_themeValueLabel = nullptr;
        for (int index = 0; index < THEME_COUNT; ++index) { m_settingsThemeLabels[index] = nullptr; }
        for (int index = 0; index < SETTINGS_CELL_COUNT; ++index) { m_settingsNameLabels[index] = nullptr; }
        for (int index = 0; index < SETTINGS_CELL_COUNT; ++index) { m_settingsValueLabels[index] = nullptr; }
        for (int index = 0; index < 4; ++index) { m_settingsStepLabels[index] = nullptr; }
        ccColor3B surface = getUISurfaceColor();
        ccColor3B shellTint = color3(
            static_cast<int>(surface.r * 0.88f),
            static_cast<int>(surface.g * 0.88f),
            static_cast<int>(surface.b * 0.92f)
        );

        m_glow = makeDrawNode();
        m_deck->addChild(m_glow, 0);
        if (getUIGlow()) {
            for (int ring = 5; ring >= 1; --ring) {
                float spread = 3.5f * static_cast<float>(ring);
                drawCurvedRect(
                    m_glow,
                    CCRect(-spread, DECK_BOTTOM - spread, DECK_WIDTH + spread * 2.f, DECK_VIEW_HEIGHT + spread * 2.f),
                    DECK_RADIUS + spread,
                    color4(accentColor(), 3),
                    none,
                    0.f
                );
            }
        }

        m_shell = makeDrawNode();
        m_deck->addChild(m_shell, 1);
        drawCurvedRectFlat(m_shell, CCRect(-12.f, DECK_BOTTOM - 22.f, DECK_WIDTH + 24.f, DECK_VIEW_HEIGHT + 22.f), DECK_RADIUS + 6.f, color4(0, 0, 0, 72), none, 0.f);
        if (getUIGlass()) {
            drawCurvedRect(m_shell, CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT), DECK_RADIUS, color4(shellTint, 198), color4(255, 255, 255, 80), 1.f);
            drawCurvedRect(m_shell, CCRect(CONTENT_X, CARD_BOTTOM, CONTENT_WIDTH, CARD_HEIGHT), CARD_RADIUS, color4(surface, lightSurface() ? 228 : 210), panelTint(48), 1.f);
            drawCurvedRect(m_shell, CCRect(MARGIN, CARD_BOTTOM, SIDEBAR_CARD_W, SIDEBAR_CARD_TOP - CARD_BOTTOM), CARD_RADIUS, color4(surface, lightSurface() ? 228 : 210), panelTint(48), 1.f);
        }
        else {
            drawCurvedRect(m_shell, CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT), DECK_RADIUS, color4(shellTint, 252), panelTint(26), 1.f);
            drawCurvedRect(m_shell, CCRect(CONTENT_X, CARD_BOTTOM, CONTENT_WIDTH, CARD_HEIGHT), CARD_RADIUS, color4(surface, 255), panelTint(18), 1.f);
            drawCurvedRect(m_shell, CCRect(MARGIN, CARD_BOTTOM, SIDEBAR_CARD_W, SIDEBAR_CARD_TOP - CARD_BOTTOM), CARD_RADIUS, color4(surface, 255), panelTint(18), 1.f);
        }
        m_shell->drawSegment(
            CCPoint(TAB_ITEM_X + 6.f, FOOT_Y + FOOT_H + 9.f),
            CCPoint(TAB_ITEM_X + TAB_ITEM_W - 6.f, FOOT_Y + FOOT_H + 9.f),
            0.6f,
            panelTint(30)
        );

        m_tabBar = makeDrawNode();
        m_deck->addChild(m_tabBar, 2);
        for (int tabSlot = 0; tabSlot < TAB_COUNT; ++tabSlot) {
            auto slot = tabSlotRect(tabSlot);
            if (auto* tabLabel = makeLabel(tabName(m_tabOrder[tabSlot]), true, TAB_LABEL_SCALE, faintTextColor())) {
                tabLabel->setAnchorPoint(CCPoint(0.5f, 0.5f));
                tabLabel->setPosition(CCPoint(slot.getMidX(), slot.getMidY()));
                fitLabelToWidth(tabLabel, TAB_ITEM_W - 12.f);
                m_deck->addChild(tabLabel, 3);
                m_tabLabels[tabSlot] = tabLabel;
            }
        }

        if (auto* mark = makeGlowingLogo(34.f)) {
            mark->setPosition(CCPoint(MARGIN + 17.f, HEADER_Y));
            m_deck->addChild(mark, 3);
        }

        if (auto* brandName = makeBrandWordmark("AfterDav 6.0", 0.74f)) {
            brandName->setPosition(CCPoint(MARGIN + 42.f, HEADER_Y));
            m_deck->addChild(brandName, 3);
        }

        m_statusBeacon = makeDrawNode();
        m_deck->addChild(m_statusBeacon, 2);

        m_statusLabel = makeLabel("buffer on", false, 0.68f, lightSurface() ? softTextColor() : secondaryColor());

        m_statusLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_statusLabel->setPosition(CCPoint(CONTENT_RIGHT - 290.f, HEADER_Y));
        m_deck->addChild(m_statusLabel, 3);

        m_dismissButton = makeDeckButton(
            m_deck,
            CCRect(DISMISS_X, DISMISS_Y, DISMISS_WIDTH, DISMISS_HEIGHT),
            "x",
            false,
            true,
            0.62f
        );
        m_helpButton = makeDeckButton(m_deck, CCRect(HELP_X, HELP_Y, HELP_W, DISMISS_HEIGHT), "?", false, true, 0.62f, true);
        highlightHelp(m_helpButton);
        m_langButton = makeDeckButton(m_deck, langButtonRect(), uiSpanish() ? "EN" : "ES", false, true, 0.56f, true);
        m_prefsButton = makeDeckButton(m_deck, prefsButtonRect(), "conf", false, true, 0.56f, true);
        m_miniButton = makeDeckButton(m_deck, miniButtonRect(), "mini", false, true, 0.56f, true);

        m_logHighlight = makeDrawNode();
        m_deck->addChild(m_logHighlight, 1);

        m_activityLabel = makeLabel("log", true, 0.68f, logTextColor());

        m_activityLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_activityLabel->setPosition(CCPoint(LOG_X + 22.f, LOG_HEADER_Y));
        m_deck->addChild(m_activityLabel, 3);

        float activityWidth = m_activityLabel->getContentSize().width * m_activityLabel->getScale();
        m_activityCountLabel = makeLabel("/ 0 events", false, 0.62f, softTextColor());
        m_activityCountLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_activityCountLabel->setPosition(CCPoint(LOG_X + 22.f + activityWidth + 10.f, LOG_HEADER_Y));
        m_deck->addChild(m_activityCountLabel, 3);

        m_copyButton = makeDeckButton(
            m_deck,
            CCRect(COPY_X, COPY_Y, COPY_WIDTH, COPY_HEIGHT),
            "copy",
            false,
            false,
            0.60f
        );
        m_copyLabel = childByType<CCLabelBMFont>(m_copyButton);

        m_logExpandButton = makeDeckButton(m_deck, logExpandRect(), "expand", false, false, 0.44f);
        if (m_logExpandButton) {
            if (auto* label = childByType<CCLabelBMFont>(m_logExpandButton)) {
                fitLabelToWidth(label, LOG_EXPAND_WIDTH - 16.f);
            }
        }

        m_safeModeButton = makeToggleButton(m_deck, safeModeRect(), safeModeText(), &m_safeModeLabel, safeModeOn());
        if (m_safeModeLabel) {
            locSet(m_safeModeLabel, safeModeText());
            m_safeModeLabel->setScale(SETTINGS_BUTTON_SCALE * 1.45f);
            fitLabelToWidth(m_safeModeLabel, SAFE_MODE_WIDTH - 16.f);
        }
        styleSafeModeButton(m_safeModeButton, m_safeModeLabel, safeModeOn());

        for (int index = 0; index < LOG_LINE_COUNT; ++index) {
            auto* line = makeLabel("", false, 0.96f, logTextColor());
            line->setAnchorPoint(CCPoint(0.f, 0.5f));
            line->setPosition(CCPoint(LOG_X + 22.f, LOG_LINE_START_Y - static_cast<float>(index) * LOG_LINE_STEP));
            m_deck->addChild(line, 3);
            m_activityLines[index] = line;
        }

        m_stageNameLabel = makeLabel("tight", true, 0.62f, onSurfaceStrong());

        m_stageNameLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_stageNameLabel->setPosition(CCPoint(LOG_X + 22.f, STAGE_NAME_Y));
        m_deck->addChild(m_stageNameLabel, 3);

        m_stageIndexLabel = makeLabel("01/08", true, 0.58f, accentColor());

        m_stageIndexLabel->setAnchorPoint(CCPoint(1.f, 0.5f));
        m_stageIndexLabel->setPosition(CCPoint(CONTENT_RIGHT - 22.f, STAGE_NAME_Y));
        m_deck->addChild(m_stageIndexLabel, 3);

        m_stageDescriptionLabel = makeLabel("", false, 0.74f, softTextColor());

        m_stageDescriptionLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_stageDescriptionLabel->setPosition(CCPoint(LOG_X + 22.f, STAGE_META_Y));
        m_deck->addChild(m_stageDescriptionLabel, 3);

        m_stageTrack = makeDrawNode();
        m_deck->addChild(m_stageTrack, 1);
        for (int index = 0; index < stageTotalCount() && index < STAGE_MAX_STAGES; ++index) {
            auto cell = stageCellRect(index);
            auto* nameLabel = makeLabel(stageLabelAt(index), false, 0.58f, softTextColor());
            if (!nameLabel) {
                continue;
            }
            float natural = nameLabel->getContentSize().width * nameLabel->getScale();
            if (natural > cell.size.width - 8.f && natural > 0.f) {
                nameLabel->setScale(nameLabel->getScale() * (cell.size.width - 8.f) / natural);
            }
            nameLabel->setPosition(CCPoint(cell.getMidX(), STAGE_LABEL_Y));
            m_deck->addChild(nameLabel, 3);
            m_stageNameLabels[index] = nameLabel;
        }

        if (auto* allLabel = makeLabel("all modes", false, 0.66f, softTextColor())) {
            fitLabelToWidth(allLabel, TICK_LABEL_MAX_WIDTH);
            allLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
            allLabel->setPosition(CCPoint(LOG_X + 22.f, STAGE_TIMING_ALL_Y));
            m_deck->addChild(allLabel, 3);
            m_stageTimingLabels[0] = allLabel;
        }
        if (auto* waveLabel = makeLabel("wave", false, 0.66f, softTextColor())) {
            fitLabelToWidth(waveLabel, TICK_LABEL_MAX_WIDTH);
            waveLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
            waveLabel->setPosition(CCPoint(LOG_X + 22.f, STAGE_TIMING_WAVE_Y));
            m_deck->addChild(waveLabel, 3);
            m_stageTimingLabels[1] = waveLabel;
        }
        if (auto* hint = makeLabel("tap a stage above to apply it", false, 0.60f, faintTextColor())) {
            hint->setAnchorPoint(CCPoint(0.f, 0.5f));
            hint->setPosition(CCPoint(LOG_X + 22.f, STAGE_HINT_Y));
            m_deck->addChild(hint, 3);
            m_stageTimingLabels[2] = hint;
        }
        if (auto* gainLabel = makeLabel("advantage 0.00s", false, 0.72f, ccColor3B{ 255, 205, 70 })) {
            gainLabel->setAnchorPoint(CCPoint(1.f, 0.5f));
            gainLabel->setPosition(CCPoint(CONTENT_RIGHT - 22.f, STAGE_HINT_Y));
            m_deck->addChild(gainLabel, 4);
            m_stageTimingLabels[3] = gainLabel;
        }
        if (!isMobileHost()) {
            if (auto* keyLabel = makeLabel("key unbound", false, 0.58f, accentColor())) {
                auto keyRect = stageKeyRect();
                fitLabelToWidth(keyLabel, keyRect.size.width - 16.f);
                keyLabel->setPosition(CCPoint(keyRect.getMidX(), keyRect.getMidY()));
                m_deck->addChild(keyLabel, 3);
                m_stageKeyLabel = keyLabel;
            }
        }

        if (auto* orbLabel = makeLabel("orb buffer", false, 0.66f, accentColor())) {
            fitLabelToWidth(orbLabel, 92.f);
            orbLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
            orbLabel->setPosition(CCPoint(LOG_X + 22.f, STAGE_TIMING_ORB_Y + 10.f));
            m_deck->addChild(orbLabel, 4);
            m_orbNameLabel = orbLabel;
        }
        for (int cell = 0; cell < 2; ++cell) {
            if (auto* label = makeLabel("no", true, 0.40f, softTextColor())) {
                auto const rect = yesNoRect(STAGE_TIMING_ORB_Y, cell);
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_deck->addChild(label, 4);
                (cell == 0 ? m_orbSwitchLabel : m_orbNoLabel) = label;
            }
        }

        for (int row = 0; row < 3; ++row) {
            auto valueRect = tickValueRect(row);
            if (auto* valueLabel = makeLabel("0t", true, 0.62f, onSurfaceStrong())) {
                valueLabel->setPosition(CCPoint(valueRect.getMidX(), valueRect.getMidY()));
                m_deck->addChild(valueLabel, 3);
                m_tickValueLabels[row] = valueLabel;
            }
            if (auto* tickInput = TextInput::create(TICK_VALUE_W - 6.f, "ticks")) {
                tickInput->setFilter("0123456789");
                tickInput->setMaxCharCount(4);
                tickInput->setPosition(CCPoint(valueRect.getMidX(), valueRect.getMidY()));
                tickInput->setVisible(false);
                tickInput->setCallback([this, row](std::string const& text) {
                    this->onTickInput(row, text);
                });
                m_deck->addChild(tickInput, 4);
                m_tickInputs[row] = tickInput;
            }
            static char const* glyphs[4] = { "-5", "-1", "+1", "+5" };
            for (int which = 0; which < 4; ++which) {
                auto buttonRect = tickButtonRect(row, which);
                if (auto* glyph = makeLabel(glyphs[which], false, 0.62f, accentColor())) {
                    fitLabelToWidth(glyph, TICK_BTN_W - 8.f);
                    glyph->setPosition(CCPoint(buttonRect.getMidX(), buttonRect.getMidY()));
                    m_deck->addChild(glyph, 3);
                    m_tickBtnLabels[row * 4 + which] = glyph;
                }
            }
        }
        for (int index = 0; index < 3 + DHT_STAGE_COUNT; ++index) {
            auto const rect = index == 1 || index == 2 ? yesNoRect(STAGE_TIMING_DHT_Y, index - 1) : index > 2 ? dhtStageRect(index - 3) : CCRect(LOG_X + 22.f, STAGE_TIMING_DHT_Y + 10.f, 0.f, 0.f);
            if (auto* label = makeLabel("dht", index != 0, index == 0 ? 0.52f : 0.42f, softTextColor())) {
                if (index == 0) {
                    label->setAnchorPoint(CCPoint(0.f, 0.5f));
                    label->setPosition(rect.origin);
                }
                else {
                    label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                }
                m_deck->addChild(label, 4);
                m_dhtLabels[index] = label;
            }
        }
        if (auto* addLabel = makeLabel("+ custom", false, 0.62f, accentColor())) {
            auto addRect = customAddRect();
            fitLabelToWidth(addLabel, addRect.size.width - 12.f);
            addLabel->setPosition(CCPoint(addRect.getMidX(), addRect.getMidY()));
            m_deck->addChild(addLabel, 3);
            m_customAddLabel = addLabel;
        }
        if (auto* configsLabel = makeLabel("configs", false, 0.62f, accentColor())) {
            auto configRect = configsRect();
            fitLabelToWidth(configsLabel, configRect.size.width - 12.f);
            configsLabel->setPosition(CCPoint(configRect.getMidX(), configRect.getMidY()));
            m_deck->addChild(configsLabel, 3);
            m_configsLabel = configsLabel;
        }
        if (auto* removeLabel = makeLabel("remove", false, 0.62f, warningColor())) {
            auto removeRect = customRemoveRect();
            fitLabelToWidth(removeLabel, removeRect.size.width - 12.f);
            removeLabel->setPosition(CCPoint(removeRect.getMidX(), removeRect.getMidY()));
            m_deck->addChild(removeLabel, 3);
            m_customRemoveLabel = removeLabel;
        }

        m_settingsHeaderLabel = makeLabel("appearance", true, 0.58f, faintTextColor());

        m_settingsHeaderLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_settingsHeaderLabel->setPosition(CCPoint(LOG_X + 22.f, SETTINGS_HEADER_Y));
        m_deck->addChild(m_settingsHeaderLabel, 3);

        m_pageTitleLabel = makeLabel("log", true, PAGE_TITLE_SCALE, faintTextColor());

        m_pageTitleLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
        m_pageTitleLabel->setPosition(CCPoint(LOG_X + 22.f, SETTINGS_HEADER_Y));
        fitLabelToWidth(m_pageTitleLabel, TAB_IND_WIDTH);
        m_deck->addChild(m_pageTitleLabel, 3);

        m_settingsBar = makeDrawNode();
        m_deck->addChild(m_settingsBar, 1);
        for (int cell = 0; cell < SETTINGS_CELL_COUNT; ++cell) {
            drawCurvedRect(m_settingsBar, settingsCellRect(cell), 14.f, panelTint(13), panelTint(30), 1.f);
        }
        for (int cell = 1; cell < SETTINGS_STEP_CELL_COUNT; ++cell) {
            for (int which = 0; which < 2; ++which) {
                drawCurvedRect(m_settingsBar, settingsStepRect(cell, which == 1), 10.f, panelTint(16), panelTint(34), 1.f);
            }
        }

        drawCurvedRectFlat(m_settingsBar, CCRect(CONTENT_X + 20.f, SETTINGS_DIVIDER_TOP, CONTENT_WIDTH - 40.f, 1.f), 0.5f, panelTint(18), panelTint(18), 0.f);
        drawCurvedRectFlat(m_settingsBar, CCRect(CONTENT_X + 20.f, SETTINGS_DIVIDER_BOTTOM, CONTENT_WIDTH - 40.f, 1.f), 0.5f, panelTint(18), panelTint(18), 0.f);

        if (auto* themeLabel = makeLabel("theme", true, SETTINGS_CAPTION_SCALE, faintTextColor())) {
            themeLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
            themeLabel->setPosition(CCPoint(CONTENT_X + 20.f, THEME_LABEL_Y));
            m_deck->addChild(themeLabel, 3);
            m_themeCaptionLabel = themeLabel;
        }
        if (auto* themeName = makeLabel("", false, SETTINGS_VALUE_SCALE, accentColor())) {
            themeName->setAnchorPoint(CCPoint(1.f, 0.5f));
            themeName->setPosition(CCPoint(CONTENT_RIGHT - 20.f, THEME_LABEL_Y));
            m_deck->addChild(themeName, 3);
            m_themeValueLabel = themeName;
        }

        m_themeSwatches = makeDrawNode();
        m_deck->addChild(m_themeSwatches, 1);
        ccColor3B currentPrimary = getUIPrimaryColor();
        for (int index = 0; index < THEME_COUNT; ++index) {
            auto rect = swatchRect(index);
            CCPoint const center(rect.getMidX(), rect.getMidY());
            ccColor3B themePrimary = hexColor(THEMES[index].primary);
            bool selected = themePrimary.r == currentPrimary.r
                && themePrimary.g == currentPrimary.g
                && themePrimary.b == currentPrimary.b;
            m_themeSwatches->drawCircle(center, SWATCH_RADIUS, color4(themePrimary, 255), 1.f, panelTint(52), 28);
            if (selected) {
                m_themeSwatches->drawCircle(center, SWATCH_RADIUS + 3.f, color4(0, 0, 0, 0), 2.f, color4(accentColor(), 240), 32);
            }
        }

        char const* settingsNames[SETTINGS_CELL_COUNT] = { "glow", "panel", "font", "style" };
        for (int cell = 0; cell < SETTINGS_CELL_COUNT; ++cell) {
            auto rect = settingsCellRect(cell);
            if (auto* name = makeLabel(settingsNames[cell], false, SETTINGS_NAME_SCALE, softTextColor())) {
                name->setAnchorPoint(CCPoint(0.f, 0.5f));
                name->setPosition(CCPoint(rect.getMinX() + 16.f, rect.getMidY()));
                m_deck->addChild(name, 3);
                m_settingsNameLabels[cell] = name;
            }
            float const valueRight = (cell == 1 || cell == 2)
                ? settingsStepRect(cell, false).getMinX() - 10.f
                : rect.getMaxX() - 16.f;
            if (auto* value = makeLabel("", false, SETTINGS_VALUE_SCALE, logTextColor())) {
                value->setAnchorPoint(CCPoint(1.f, 0.5f));
                value->setPosition(CCPoint(valueRight, rect.getMidY()));
                m_deck->addChild(value, 3);
                m_settingsValueLabels[cell] = value;
            }
        }
        for (int cell = 1; cell < SETTINGS_STEP_CELL_COUNT; ++cell) {
            for (int which = 0; which < 2; ++which) {
                auto rect = settingsStepRect(cell, which == 1);
                if (auto* glyph = makeLabel(which == 1 ? "+" : "-", false, SETTINGS_STEP_SCALE, softTextColor())) {
                    glyph->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                    m_deck->addChild(glyph, 3);
                    m_settingsStepLabels[(cell - 1) * 2 + which] = glyph;
                }
            }
        }

        m_importButton = makeDeckButton(m_deck, configButtonRect(0), "import", false, false, SETTINGS_BUTTON_SCALE);
        m_exportButton = makeDeckButton(m_deck, configButtonRect(1), "export", false, false, SETTINGS_BUTTON_SCALE);
        m_tutorialButton = makeDeckButton(m_deck, configButtonRect(2), "tutorial", false, false, SETTINGS_BUTTON_SCALE, true);
        m_diagnosticsButton = makeDeckButton(m_deck, configButtonRect(3), "diagnostics", false, false, SETTINGS_BUTTON_SCALE);
        if (m_diagnosticsButton) {
            if (auto* label = childByType<CCLabelBMFont>(m_diagnosticsButton)) {
                fitLabelToWidth(label, configButtonRect(3).size.width - 12.f);
            }
        }

        m_configStatusLabel = makeLabel("", false, SETTINGS_NAME_SCALE, faintTextColor());

        m_configStatusLabel->setAnchorPoint(CCPoint(1.f, 0.5f));
        m_configStatusLabel->setPosition(CCPoint(CONTENT_RIGHT - 18.f, CONFIG_BUTTON_Y));
        m_deck->addChild(m_configStatusLabel, 3);

        m_modeTicksPane = CCNode::create();
        m_modeTicksPane->setPosition(CCPoint(0.f, 0.f));
        m_deck->addChild(m_modeTicksPane, 3);

        m_modeTicksBar = makeDrawNode();
        m_modeTicksPane->addChild(m_modeTicksBar, 1);
        for (int index = 0; index < MODE_TICK_COUNT; ++index) {
            drawCurvedRect(m_modeTicksBar, modeTickCellRect(index), 7.f, panelTint(8), panelTint(34), 1.f, 0.82f);
            for (int which = 0; which < 4; ++which) {
                drawCurvedRect(
                    m_modeTicksBar,
                    modeTickStepRect(index, which),
                    6.f,
                    color4(accentColor(), 34),
                    color4(accentColor(), 130),
                    1.f
                );
            }
        }
        drawCurvedRect(m_modeTicksBar, modeTicksAutoRect(), 7.f, panelTint(10), panelTint(28), 1.f);
        if (auto* header = makeLabel("ticks per mode", true, 0.62f, logTextColor())) {
            header->setAnchorPoint(CCPoint(0.f, 0.5f));
            header->setPosition(CCPoint(LOG_X + 22.f, SETTINGS_HEADER_Y));
            m_modeTicksPane->addChild(header, 2);
            m_modeTicksHeaderLabel = header;
        }
        if (auto* hint = makeLabel("top row -5 / +5, bottom row - / +, tap the tile for auto", false, 0.58f, faintTextColor())) {
            fitLabelToWidth(hint, CONTENT_WIDTH - 44.f);
            hint->setAnchorPoint(CCPoint(0.f, 0.5f));
            hint->setPosition(CCPoint(LOG_X + 22.f, MODE_TICKS_HINT_Y));
            m_modeTicksPane->addChild(hint, 2);
            m_modeTicksHintLabel = hint;
        }

        {
            auto* manager = GameManager::get();
            int modeFrames[MODE_TICK_COUNT] = {};
            IconType modeTypes[MODE_TICK_COUNT] = {
                IconType::Cube, IconType::Ship, IconType::Ball, IconType::Ufo,
                IconType::Wave, IconType::Robot, IconType::Spider, IconType::Swing,
            };
            ccColor3B modePrimary = color3(255, 255, 255);
            ccColor3B modeSecondary = color3(255, 255, 255);
            if (manager) {
                modeFrames[0] = manager->getPlayerFrame();
                modeFrames[1] = manager->getPlayerShip();
                modeFrames[2] = manager->getPlayerBall();
                modeFrames[3] = manager->getPlayerBird();
                modeFrames[4] = manager->getPlayerDart();
                modeFrames[5] = manager->getPlayerRobot();
                modeFrames[6] = manager->getPlayerSpider();
                modeFrames[7] = manager->getPlayerSwing();
                modePrimary = manager->colorForIdx(manager->getPlayerColor());
                modeSecondary = manager->colorForIdx(manager->getPlayerColor2());
            }

            for (int index = 0; index < MODE_TICK_COUNT; ++index) {
                auto cell = modeTickCellRect(index);
                auto iconRect = modeTickIconRect(index);
                if (manager) {
                    auto* icon = SimplePlayer::create(1);
                    if (icon) {
                        icon->updatePlayerFrame(modeFrames[index], modeTypes[index]);
                        icon->setColors(modePrimary, modeSecondary);
                        icon->setScale(iconRect.size.width / 40.f);
                        icon->setPosition(CCPoint(iconRect.getMidX(), iconRect.getMidY()));
                        icon->setOpacity(150);
                        m_modeTicksPane->addChild(icon, 2);
                        m_modeTickIcons[index] = icon;
                    }
                }
                if (auto* name = makeLabel(MODE_TICK_NAMES[index], true, 0.56f, softTextColor())) {
                    fitLabelToWidth(name, MODE_TICK_TILE_W - 20.f);
                    name->setAnchorPoint(CCPoint(0.5f, 0.5f));
                    name->setPosition(CCPoint(cell.getMidX(), cell.getMaxY() - 10.f));
                    m_modeTicksPane->addChild(name, 2);
                    m_modeTickNameLabels[index] = name;
                }
                if (auto* value = makeLabel("auto", false, 0.54f, faintTextColor())) {
                    value->setAnchorPoint(CCPoint(0.5f, 0.5f));
                    value->setPosition(CCPoint(cell.getMidX(), cell.getMaxY() - 46.f));
                    m_modeTicksPane->addChild(value, 2);
                    m_modeTickValueLabels[index] = value;
                }
                static char const* stepText[4] = { "-5", "+5", "-", "+" };
                for (int which = 0; which < 4; ++which) {
                    auto stepRect = modeTickStepRect(index, which);
                    if (auto* glyph = makeLabel(stepText[which], false, 0.56f, accentColor())) {
                        fitLabelToWidth(glyph, stepRect.size.width - 6.f);
                        glyph->setPosition(CCPoint(stepRect.getMidX(), stepRect.getMidY()));
                        m_modeTicksPane->addChild(glyph, 2);
                        m_modeTickBtnLabels[index * 4 + which] = glyph;
                    }
                }
            }
        }
        if (auto* autoLabel = makeLabel("all auto", false, 0.60f, accentColor())) {
            auto rect = modeTicksAutoRect();
            fitLabelToWidth(autoLabel, rect.size.width - 12.f);
            autoLabel->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
            m_modeTicksPane->addChild(autoLabel, 2);
            m_modeTicksAutoLabel = autoLabel;
        }


        m_pathPane = CCNode::create();
        m_pathPane->setPosition(CCPoint(0.f, 0.f));
        m_deck->addChild(m_pathPane, 3);
        m_pathBar = makeDrawNode();
        m_pathPane->addChild(m_pathBar, 1);
        {
            auto banner = pathBannerRect();
            if (auto* title = makeLabel("path assist", true, 0.50f, accentColor())) {
                title->setAnchorPoint(CCPoint(0.f, 0.5f));
                title->setPosition(CCPoint(banner.getMinX() + 14.f, banner.getMidY()));
                fitLabelToWidth(title, banner.size.width * 0.5f);
                m_pathPane->addChild(title, 2);
                m_pathTitleLabel = title;
            }
            if (auto* status = makeLabel("idle", false, 0.56f, faintTextColor())) {
                status->setAnchorPoint(CCPoint(1.f, 0.5f));
                status->setPosition(CCPoint(banner.getMaxX() - 14.f, banner.getMidY()));
                m_pathPane->addChild(status, 2);
                m_pathStatusLabel = status;
            }
        }
        if (auto* hint = makeLabel("tap a mode to turn it on or off, -10 - + +10 set its max cps", false, 0.56f, faintTextColor())) {
            fitLabelToWidth(hint, SPAM_INNER_W);
            hint->setAnchorPoint(CCPoint(0.f, 0.5f));
            hint->setPosition(CCPoint(SPAM_INNER_X + 2.f, SPAM_HINT_Y - 6.f));
            m_pathPane->addChild(hint, 2);
            m_pathHintLabel = hint;
        }
        for (int index = 0; index < PATH_CHIP_COUNT; ++index) {
            auto rect = pathChipRect(index);
            if (auto* label = makeLabel("-", false, 0.60f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_pathPane->addChild(label, 2);
                m_pathChipLabels[index] = label;
            }
        }
        for (int index = 0; index < PATH_STEP_COUNT; ++index) {
            auto cell = pathStepCellRect(index);
            if (auto* name = makeLabel("-", false, 0.48f, faintTextColor())) {
                name->setPosition(CCPoint(cell.getMidX(), cell.getMaxY() + 9.f));
                m_pathPane->addChild(name, 2);
                m_pathStepNames[index] = name;
            }
            if (auto* value = makeLabel("-", true, 0.52f, onSurfaceStrong())) {
                value->setPosition(CCPoint(cell.getMidX(), cell.getMidY()));
                m_pathPane->addChild(value, 2);
                m_pathStepValues[index] = value;
            }
            for (int which = 0; which < 2; ++which) {
                auto rect = pathStepBtnRect(index, which == 1);
                if (auto* glyph = makeLabel(which == 1 ? "+" : "-", false, 0.70f, accentColor())) {
                    glyph->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                    m_pathPane->addChild(glyph, 2);
                    m_pathStepGlyphs[index * 2 + which] = glyph;
                }
            }
        }
        for (int index = 0; index < PATH_MODE_COUNT; ++index) {
            auto tile = pathTileRect(index);
            if (auto* name = makeLabel(SPAM_MODE_KEYS[PATH_MODE_OF[index]], true, 0.50f, softTextColor())) {
                name->setPosition(CCPoint(tile.getMidX(), tile.getMaxY() - 13.f));
                fitLabelToWidth(name, SPAM_COL_W - 16.f);
                m_pathPane->addChild(name, 2);
                m_pathTileNames[index] = name;
            }
            if (auto* stateLabel = makeLabel("off", false, 0.46f, faintTextColor())) {
                stateLabel->setPosition(CCPoint(tile.getMidX(), tile.getMaxY() - 34.f));
                m_pathPane->addChild(stateLabel, 2);
                m_pathTileStates[index] = stateLabel;
            }
            if (auto* value = makeLabel("60 cps", false, 0.54f, onSurfaceStrong())) {
                value->setPosition(CCPoint(tile.getMidX(), tile.getMinY() + 41.f));
                m_pathPane->addChild(value, 2);
                m_pathTileValues[index] = value;
            }
            for (int which = 0; which < SPAM_TILE_STEPS; ++which) {
                auto rect = pathTileStepRect(index, which);
                if (auto* glyph = makeLabel(SPAM_TILE_STEP_TEXT[which], false, which == 0 || which == 3 ? 0.46f : 0.62f, accentColor())) {
                    glyph->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                    fitLabelToWidth(glyph, rect.size.width - 4.f);
                    m_pathPane->addChild(glyph, 2);
                    m_pathTileGlyphs[index * 4 + which] = glyph;
                }
            }
        }
        for (int line = 0; line < 3; ++line) {
            auto info = pathInfoRect();
            if (auto* label = makeLabel("-", false, line == 0 ? 0.58f : 0.48f, line == 0 ? onSurfaceStrong() : faintTextColor())) {
                label->setAnchorPoint(CCPoint(0.f, 0.5f));
                label->setPosition(CCPoint(info.getMinX() + 20.f, info.getMaxY() - 20.f - static_cast<float>(line) * 22.f));
                m_pathPane->addChild(label, 2);
                m_pathInfoLabels[line] = label;
            }
        }

        m_spamPane = CCNode::create();
        m_spamPane->setPosition(CCPoint(0.f, 0.f));
        m_deck->addChild(m_spamPane, 3);
        m_spamBar = makeDrawNode();
        m_spamPane->addChild(m_spamBar, 1);
        if (auto* status = makeLabel("idle", false, 0.58f, faintTextColor())) {
            status->setAnchorPoint(CCPoint(1.f, 0.5f));
            status->setPosition(CCPoint(CONTENT_RIGHT - 22.f, SETTINGS_HEADER_Y));
            m_spamPane->addChild(status, 2);
            m_spamStatusLabel = status;
        }
        if (auto* hint = makeLabel("tap a mode to turn it on or off, -10 - + +10 set its cps", false, 0.56f, faintTextColor())) {
            fitLabelToWidth(hint, SPAM_INNER_W);
            hint->setAnchorPoint(CCPoint(0.f, 0.5f));
            hint->setPosition(CCPoint(SPAM_INNER_X + 2.f, SPAM_HINT_Y));
            m_spamPane->addChild(hint, 2);
            m_spamHintLabel = hint;
        }
        for (int index = 0; index < SPAM_CHIP_COUNT; ++index) {
            auto rect = spamChipRect(index);
            if (auto* label = makeLabel("-", false, 0.60f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_spamPane->addChild(label, 2);
                m_spamChipLabels[index] = label;
            }
        }
        for (int index = 0; index < SPAM_STEP_COUNT; ++index) {
            auto cell = spamStepCellRect(index);
            if (auto* name = makeLabel("-", false, 0.48f, faintTextColor())) {
                name->setAnchorPoint(CCPoint(0.5f, 0.5f));
                name->setPosition(CCPoint(cell.getMidX(), cell.getMaxY() + 9.f));
                m_spamPane->addChild(name, 2);
                m_spamStepNames[index] = name;
            }
            if (auto* value = makeLabel("-", true, 0.52f, onSurfaceStrong())) {
                value->setPosition(CCPoint(cell.getMidX(), cell.getMidY()));
                m_spamPane->addChild(value, 2);
                m_spamStepValues[index] = value;
            }
            for (int which = 0; which < 2; ++which) {
                auto rect = spamStepBtnRect(index, which == 1);
                if (auto* glyph = makeLabel(which == 1 ? "+" : "-", false, 0.70f, accentColor())) {
                    glyph->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                    m_spamPane->addChild(glyph, 2);
                    m_spamStepGlyphs[index * 2 + which] = glyph;
                }
            }
        }
        for (int index = 0; index < SM_COUNT; ++index) {
            auto tile = spamTileRect(index);
            if (auto* name = makeLabel(SPAM_MODE_KEYS[index], true, 0.50f, softTextColor())) {
                name->setPosition(CCPoint(tile.getMidX(), tile.getMaxY() - 13.f));
                fitLabelToWidth(name, SPAM_COL_W - 16.f);
                m_spamPane->addChild(name, 2);
                m_spamTileNames[index] = name;
            }
            if (auto* stateLabel = makeLabel("off", false, 0.46f, faintTextColor())) {
                stateLabel->setPosition(CCPoint(tile.getMidX(), tile.getMaxY() - 30.f));
                m_spamPane->addChild(stateLabel, 2);
                m_spamTileStates[index] = stateLabel;
            }
            if (auto* value = makeLabel("10 cps", false, 0.54f, onSurfaceStrong())) {
                value->setPosition(CCPoint(tile.getMidX(), tile.getMinY() + 41.f));
                m_spamPane->addChild(value, 2);
                m_spamTileValues[index] = value;
            }
            for (int which = 0; which < SPAM_TILE_STEPS; ++which) {
                auto rect = spamTileStepRect(index, which);
                if (auto* glyph = makeLabel(SPAM_TILE_STEP_TEXT[which], false, which == 0 || which == 3 ? 0.46f : 0.62f, accentColor())) {
                    glyph->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                    fitLabelToWidth(glyph, rect.size.width - 4.f);
                    m_spamPane->addChild(glyph, 2);
                    m_spamTileGlyphs[index * 4 + which] = glyph;
                }
            }
        }
        m_spamWarn = CCNode::create();
        m_spamWarn->setVisible(false);
        m_spamPane->addChild(m_spamWarn, 20);
        m_spamWarnBar = makeDrawNode();
        m_spamWarn->addChild(m_spamWarnBar, 1);
        {
            auto card = spamWarnRect();
            if (auto* title = makeLabel("-", true, 0.62f, warningColor())) {
                title->setPosition(CCPoint(card.getMidX(), card.getMaxY() - 24.f));
                m_spamWarn->addChild(title, 2);
                m_spamWarnTitle = title;
            }
            for (int line = 0; line < 4; ++line) {
                if (auto* text = makeLabel("-", false, 0.48f, line == 3 ? faintTextColor() : softTextColor())) {
                    text->setPosition(CCPoint(card.getMidX(), card.getMaxY() - 54.f - static_cast<float>(line) * 19.f));
                    m_spamWarn->addChild(text, 2);
                    m_spamWarnLines[line] = text;
                }
            }
            auto ok = spamWarnOkRect();
            if (auto* text = makeLabel("-", false, 0.56f, onSurfaceStrong())) {
                text->setPosition(CCPoint(ok.getMidX(), ok.getMidY()));
                m_spamWarn->addChild(text, 2);
                m_spamWarnOk = text;
            }
        }

        m_fpsPane = CCNode::create();
        m_fpsPane->setPosition(CCPoint(0.f, 0.f));
        m_deck->addChild(m_fpsPane, 3);
        m_fpsBar = makeDrawNode();
        m_fpsPane->addChild(m_fpsBar, 1);
        if (auto* status = makeLabel("-", false, 0.58f, faintTextColor())) {
            status->setAnchorPoint(CCPoint(1.f, 0.5f));
            status->setPosition(CCPoint(CONTENT_RIGHT - 22.f, SETTINGS_HEADER_Y));
            m_fpsPane->addChild(status, 2);
            m_fpsStatusLabel = status;
        }
        if (auto* desc = makeLabel("-", false, 0.44f, softTextColor())) {
            desc->setAnchorPoint(CCPoint(0.f, 0.5f));
            desc->setPosition(CCPoint(SPAM_INNER_X + 2.f, FPS_DESC_Y));
            m_fpsPane->addChild(desc, 2);
            m_fpsDescLabel = desc;
        }
        if (auto* tip = makeLabel("-", false, 0.44f, faintTextColor())) {
            tip->setAnchorPoint(CCPoint(0.f, 0.5f));
            tip->setPosition(CCPoint(SPAM_INNER_X + 2.f, FPS_TIP_Y));
            m_fpsPane->addChild(tip, 2);
            m_fpsTipLabel = tip;
        }
        if (auto* hint = makeLabel("pick a render mode, set the resolution with - / + or tap a preset", false, 0.44f, faintTextColor())) {
            fitLabelToWidth(hint, SPAM_INNER_W);
            hint->setAnchorPoint(CCPoint(0.f, 0.5f));
            hint->setPosition(CCPoint(SPAM_INNER_X + 2.f, FPS_HINT_Y));
            m_fpsPane->addChild(hint, 2);
            m_fpsHintLabel = hint;
        }
        for (int index = 0; index < FPS_CHIP_COUNT; ++index) {
            auto rect = fpsChipRect(index);
            if (auto* label = makeLabel("-", false, 0.60f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_fpsPane->addChild(label, 2);
                m_fpsChipLabels[index] = label;
            }
        }
        {
            auto cell = fpsResRect();
            if (auto* name = makeLabel("resolution", false, 0.48f, faintTextColor())) {
                name->setPosition(CCPoint(cell.getMidX(), cell.getMaxY() + 12.f));
                m_fpsPane->addChild(name, 2);
                m_fpsResName = name;
            }
            if (auto* value = makeLabel("-", true, 0.52f, onSurfaceStrong())) {
                value->setPosition(CCPoint(cell.getMidX(), cell.getMidY()));
                m_fpsPane->addChild(value, 2);
                m_fpsResValue = value;
            }
            for (int which = 0; which < 2; ++which) {
                auto rect = fpsResBtnRect(which == 1);
                if (auto* glyph = makeLabel(which == 1 ? "+" : "-", false, 0.70f, accentColor())) {
                    glyph->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                    m_fpsPane->addChild(glyph, 2);
                    m_fpsResGlyphs[which] = glyph;
                }
            }
        }
        for (int index = 0; index < FPS_PRESET_COUNT; ++index) {
            auto rect = fpsPresetRect(index);
            if (auto* label = makeLabel(fmt::format("{}%", FPS_PRESETS[index]), false, 0.60f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_fpsPane->addChild(label, 2);
                m_fpsPresetLabels[index] = label;
            }
        }
        if (m_fpsHintLabel) {
            m_fpsHintLabel->setVisible(false);
        }
        m_fpsSwitchBar = makeDrawNode();
        m_fpsPane->addChild(m_fpsSwitchBar, 1);
        for (int index = 0; index < FPS_PAGE_COUNT; ++index) {
            auto rect = fpsSwitchRect(index);
            if (auto* label = makeLabel("-", false, 0.56f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_fpsPane->addChild(label, 2);
                m_fpsSwitchLabels[index] = label;
            }
        }
        m_simplePane = CCNode::create();
        m_simplePane->setPosition(CCPoint(0.f, 0.f));
        m_simplePane->setVisible(false);
        m_fpsPane->addChild(m_simplePane, 1);
        m_simpleBar = makeDrawNode();
        m_simplePane->addChild(m_simpleBar, 1);
        if (auto* label = makeLabel("-", false, 0.62f, softTextColor())) {
            auto rect = simpleMasterRect();
            label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
            m_simplePane->addChild(label, 2);
            m_simpleMasterLabel = label;
        }
        for (int which = 0; which < 2; ++which) {
            auto rect = simpleBulkRect(which);
            if (auto* label = makeLabel("-", false, 0.56f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_simplePane->addChild(label, 2);
                m_simpleBulkLabels[which] = label;
            }
        }
        for (int index = 0; index < SIMPLE_OPT_COUNT; ++index) {
            auto rect = simpleOptRect(index);
            if (auto* label = makeLabel("-", false, 0.56f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_simplePane->addChild(label, 2);
                m_simpleOptLabels[index] = label;
            }
        }
        if (auto* label = makeLabel("-", false, 0.56f, softTextColor())) {
            auto rect = simpleShadowRect();
            label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
            m_simplePane->addChild(label, 2);
            m_simpleShadowLabel = label;
        }
        for (int index = 0; index < 3; ++index) {
            if (auto* label = makeLabel("-", false, 0.44f, index == 0 ? softTextColor() : faintTextColor())) {
                label->setAnchorPoint(CCPoint(0.f, 0.5f));
                label->setPosition(CCPoint(SPAM_INNER_X + 2.f, SIMPLE_PANE_INFO_Y[index]));
                m_simplePane->addChild(label, 2);
                m_simpleInfoLabels[index] = label;
            }
        }
        m_bismuthPane = CCNode::create();
        m_bismuthPane->setPosition(CCPoint(0.f, 0.f));
        m_bismuthPane->setVisible(false);
        m_fpsPane->addChild(m_bismuthPane, 1);
        m_bismuthBar = makeDrawNode();
        m_bismuthPane->addChild(m_bismuthBar, 1);
        for (int index = 0; index < BISMUTH_TILE_COUNT; ++index) {
            auto rect = bismuthTileRect(index);
            if (auto* label = makeLabel("-", false, index == 0 ? 0.62f : 0.56f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_bismuthPane->addChild(label, 2);
                m_bismuthLabels[index] = label;
            }
        }
        for (int index = 0; index < 3; ++index) {
            if (auto* label = makeLabel("-", false, 0.44f, index == 0 ? softTextColor() : faintTextColor())) {
                label->setAnchorPoint(CCPoint(0.f, 0.5f));
                label->setPosition(CCPoint(SPAM_INNER_X + 2.f, BISMUTH_INFO_Y[index]));
                m_bismuthPane->addChild(label, 2);
                m_bismuthInfoLabels[index] = label;
            }
        }
        m_extraPane = CCNode::create();
        m_extraPane->setPosition(CCPoint(0.f, 0.f));
        m_extraPane->setVisible(false);
        m_fpsPane->addChild(m_extraPane, 1);
        m_extraBar = makeDrawNode();
        m_extraPane->addChild(m_extraBar, 1);
        for (int index = 0; index < EXTRA_TILE_COUNT; ++index) {
            auto rect = extraTileRect(index);
            if (auto* label = makeLabel("-", false, 0.52f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_extraPane->addChild(label, 2);
                m_extraLabels[index] = label;
            }
        }
        if (auto* label = makeLabel("-", false, 0.44f, faintTextColor())) {
            label->setAnchorPoint(CCPoint(0.f, 0.5f));
            label->setPosition(CCPoint(SPAM_INNER_X + 2.f, 44.f));
            m_extraPane->addChild(label, 2);
            m_extraInfoLabel = label;
        }
        m_boostPane = CCNode::create();
        m_boostPane->setPosition(CCPoint(0.f, 0.f));
        m_boostPane->setVisible(false);
        m_fpsPane->addChild(m_boostPane, 1);
        m_boostBar = makeDrawNode();
        m_boostPane->addChild(m_boostBar, 1);
        for (int index = 0; index < BOOST_TILE_COUNT; ++index) {
            auto rect = boostTileRect(index);
            if (auto* label = makeLabel("-", false, 0.56f, softTextColor())) {
                label->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
                m_boostPane->addChild(label, 2);
                m_boostLabels[index] = label;
            }
        }
        for (int index = 0; index < 3; ++index) {
            if (auto* label = makeLabel("-", false, 0.44f, index == 0 ? softTextColor() : faintTextColor())) {
                label->setAnchorPoint(CCPoint(0.f, 0.5f));
                label->setPosition(CCPoint(SPAM_INNER_X + 2.f, SIMPLE_PANE_INFO_Y[index]));
                m_boostPane->addChild(label, 2);
                m_boostInfoLabels[index] = label;
            }
        }
        if (auto* capInput = TextInput::create(SPAM_COL_W * 2.f - 6.f, "fps")) {
            capInput->setFilter("0123456789");
            capInput->setMaxCharCount(5);
            auto const rect = capInputRect();
            capInput->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
            capInput->setVisible(false);
            capInput->setCallback([this](std::string const& text) {
                this->onCapInput(text);
            });
            m_boostPane->addChild(capInput, 4);
            m_capInput = capInput;
        }

        {
            auto rect = creditsRect();
            auto* button = CCNode::create();
            button->setContentSize(CCSize(rect.size.width, rect.size.height));
            button->setAnchorPoint(CCPoint(0.5f, 0.5f));
            button->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
            auto* back = makeDrawNode();
            drawCurvedRect(back, CCRect(0.f, 0.f, rect.size.width, rect.size.height), 6.f, panelTint(6), panelTint(18), 1.f);
            button->addChild(back);
            if (auto* label = makeLabel("credits", false, SETTINGS_BUTTON_SCALE, softTextColor())) {
                label->setPosition(CCPoint(rect.size.width * 0.5f, rect.size.height * 0.5f));
                fitLabelToWidth(label, rect.size.width - 10.f);
                button->addChild(label);
            }
            m_deck->addChild(button, 4);
            m_creditsButton = button;
        }

        auto const makeHeaderButton = [this](CCRect const& rect, char const* text, CCLabelBMFont** labelOut, bool on) -> CCNode* {
            auto* button = CCNode::create();
            button->setContentSize(CCSize(rect.size.width, rect.size.height));
            button->setAnchorPoint(CCPoint(0.5f, 0.5f));
            button->setPosition(CCPoint(rect.getMidX(), rect.getMidY()));
            auto* back = makeDrawNode();
            button->addChild(back, 0, HEADER_BACK_TAG);
            CCLabelBMFont* made = nullptr;
            if (auto* label = makeLabel(text, false, SETTINGS_BUTTON_SCALE, softTextColor())) {
                label->setPosition(CCPoint(rect.size.width * 0.5f, rect.size.height * 0.5f));
                fitLabelToWidth(label, rect.size.width - 14.f);
                button->addChild(label, 1);
                made = label;
                if (labelOut) {
                    *labelOut = label;
                }
            }
            m_deck->addChild(button, 4);
            styleHeaderButton(button, made, on);
            return button;
        };
        m_clickSoundButton = makeHeaderButton(clickSoundRect(), clickSoundText(), &m_clickSoundLabel, clickSoundOn());
        m_soundLibraryButton = makeHeaderButton(soundLibraryRect(), "sounds", nullptr, false);
        if (isMobileHost()) {
            m_floatToggleButton = makeHeaderButton(floatToggleRect(), floatToggleText(), &m_floatToggleLabel, showFloatingLauncher());
            m_floatLookButton = makeHeaderButton(floatLookRect(), "button look", nullptr, false);
        }

        applyTab();
        buildTutorialLayer();
    }

    void AfterdavOverlay::rebuildDeck() {
        if (!m_deck) {
            return;
        }
        endTickEdit();
        m_pressedTarget = HitTarget::None;
        m_pressedNode = nullptr;
        m_scaleNode = nullptr;
        m_creditsLayer = nullptr;
        m_prefsLayer = nullptr;
        m_soundLayer = nullptr;
        m_soundBarNode = nullptr;
        m_soundCellsNode = nullptr;
        m_soundDragging = false;
        m_logLayer = nullptr;
        m_deck->removeAllChildrenWithCleanup(true);
        buildDeck();
        rebuildLauncher();
        layout();
        refresh();
        if (m_isOpen) {
            m_deck->setVisible(true);
        }
    }

    void AfterdavOverlay::layout() {
        auto winSize = CCDirector::get()->getWinSize();
        setContentSize(winSize);
        if (m_scrim) {
            m_scrim->changeWidthAndHeight(winSize.width, winSize.height);
        }

        auto safeArea = geode::utils::getSafeAreaRect();
        if (safeArea.size.width <= 1.f || safeArea.size.height <= 1.f) {
            safeArea = CCRect(0.f, 0.f, winSize.width, winSize.height);
        }
        m_safeArea = safeArea;
        m_layoutWinSize = winSize;
        m_layoutSafeArea = safeArea;
        float const previousScale = m_deckScale;

        bool const mobile = isMobileHost();
        float const fitMargin = mobile ? 0.99f : 0.98f;
        float const comfortCap = mobile ? 1.4f : 0.82f;
        float fitScale = std::min(fitMargin * safeArea.size.width / DECK_WIDTH, fitMargin * safeArea.size.height / DECK_VIEW_HEIGHT);
        float comfortableScale = std::min(fitScale, comfortCap);
        auto const alignment = panelPosition();
        bool const sideStyle = alignment == "left" || alignment == "right";
        float const halfWidth = safeArea.size.width * 0.5f;
        constexpr float PC_MARGIN = 16.f;
        constexpr float PC_PAD = 10.f;
        bool const pcCard = pcLayoutOn();
        if (pcCard) {
            constexpr float PC_SCREEN_FILL = 0.97f;
            float const availWidth = safeArea.size.width * PC_SCREEN_FILL - (PC_MARGIN + PC_PAD) * 2.f;
            float const availHeight = safeArea.size.height * PC_SCREEN_FILL - (PC_MARGIN + PC_PAD) * 2.f;
            float const maxFit = std::min(availWidth / DECK_WIDTH, availHeight / DECK_VIEW_HEIGHT);
            m_deckScale = std::max(maxFit * (getUIPanelScale() / PANEL_SCALE_MAX), 0.15f);
            m_deckScale = std::min(m_deckScale, maxFit);
        }
        else if (sideStyle) {
            float const sideFit = std::min(0.98f * (halfWidth - 14.f) / DECK_WIDTH, fitScale);
            m_deckScale = std::min(std::max(sideFit * getUIPanelScale(), 0.15f), fitScale);
        }
        else {
            m_deckScale = std::min(std::max(comfortableScale * getUIPanelScale(), 0.2f), fitScale);
        }
        float const tallScale = fitMargin * safeArea.size.height / DECK_VIEW_HEIGHT;
        (void)tallScale;
        m_deckScaleY = m_deckScale;
        if (m_isOpen && std::abs(previousScale - m_deckScale) > 0.001f) {
            m_deck->stopAllActions();
        }
        bool const styleChanged = m_sideStyle != alignment;
        if (styleChanged && m_isOpen && !m_sideStyle.empty()) {
            m_deck->stopActionByTag(7411042);
            auto* rescale = CCEaseExponentialOut::create(CCScaleTo::create(animTime(0.28f), m_deckScale, m_deckScaleY));
            rescale->setTag(7411042);
            m_deck->runAction(rescale);
        }
        else if (!m_deck->getActionByTag(7411042)) {
            m_deck->setScaleX(m_deckScale);
            m_deck->setScaleY(m_deckScaleY);
        }
        m_sideStyle = alignment;
        float deckX = safeArea.getMidX();
        if (pcCard) {
            deckX = safeArea.getMidX();
        }
        else if (alignment == "left") {
            deckX = safeArea.getMinX() + halfWidth * 0.5f;
        }
        else if (alignment == "right") {
            deckX = safeArea.getMaxX() - halfWidth * 0.5f;
        }
        CCPoint const deckTarget(deckX, safeArea.getMidY() - DECK_BOTTOM * 0.5f * m_deckScaleY);
        m_deckTarget = deckTarget;
        CCPoint const deckCurrent = m_deck->getPosition();
        if (std::abs(deckCurrent.x - deckTarget.x) > 0.5f || std::abs(deckCurrent.y - deckTarget.y) > 0.5f) {
            m_deck->stopActionByTag(7411041);
            if (m_isOpen && deckCurrent.x > 0.f && deckCurrent.y > 0.f) {
                auto* move = CCEaseExponentialOut::create(CCMoveTo::create(animTime(0.22f), deckTarget));
                move->setTag(7411041);
                m_deck->runAction(move);
            }
            else {
                m_deck->setPosition(deckTarget);
            }
        }

        if (pcCard && m_isOpen && m_pcCard && m_pcCard->isVisible()) {
            animateCard(true, true);
        }

        m_launcherScale = std::clamp(getUIPanelScale(), 0.75f, 1.25f) * launcherSize();
        if (m_launcher) {
            m_launcher->setScale(m_isDraggingLauncher ? m_launcherScale * 1.08f : m_launcherScale);
        }

        auto const area = buttonArea(safeArea);
        double savedX = Mod::get()->getSavedValue<double>("ui-button-x", -1.0);
        double savedY = Mod::get()->getSavedValue<double>("ui-button-y", -1.0);
        if (savedX >= 0.0 && savedX <= 1.0 && savedY >= 0.0 && savedY <= 1.0) {
            m_launcherPosition = CCPoint(
                area.getMinX() + static_cast<float>(savedX) * area.size.width,
                area.getMinY() + static_cast<float>(savedY) * area.size.height
            );
        }
        else {
            m_launcherPosition = defaultLauncherPosition();
        }
        m_launcherPosition = clampLauncherPosition(m_launcherPosition);
        if (m_launcher) {
            m_launcher->setPosition(m_launcherPosition);
        }
    }

    void AfterdavOverlay::refreshBlurBg(bool fadeIn) {
        if (!bgBlurOn() || !m_isOpen) {
            if (m_blurBg) {
                m_blurBg->setVisible(false);
            }
            return;
        }
        auto* texture = glass::backdropTexture();
        if (!texture) {
            return;
        }
        auto const winSize = CCDirector::get()->getWinSize();
        if (m_blurBg && m_blurBg->getTexture() != texture) {
            m_blurBg->removeFromParentAndCleanup(true);
            m_blurBg = nullptr;
        }
        bool created = false;
        if (!m_blurBg) {
            m_blurBg = CCSprite::createWithTexture(texture);
            if (!m_blurBg) {
                return;
            }
            m_blurBg->setAnchorPoint(CCPoint(0.f, 0.f));
            m_blurBg->setPosition(CCPoint(0.f, 0.f));
            m_blurBg->setFlipY(true);
            m_blurBg->setOpacity(fadeIn ? 0 : 255);
            addChild(m_blurBg, -1);
            created = true;
        }
        auto const size = m_blurBg->getContentSize();
        if (size.width < 1.f || size.height < 1.f) {
            return;
        }
        m_blurBg->setScaleX(winSize.width / size.width);
        m_blurBg->setScaleY(winSize.height / size.height);
        bool const wasHidden = !m_blurBg->isVisible();
        m_blurBg->setVisible(true);
        if (!created && (fadeIn || wasHidden)) {
            m_blurBg->stopAllActions();
            m_blurBg->setOpacity(0);
            m_blurBg->runAction(CCEaseOut::create(CCFadeTo::create(animTime(0.32f), 255), 2.f));
        }
        else if (created && fadeIn) {
            m_blurBg->runAction(CCEaseOut::create(CCFadeTo::create(animTime(0.32f), 255), 2.f));
        }
    }

    void AfterdavOverlay::animateCard(bool show, bool) {
        constexpr float PAD = 10.f;
        float const width = DECK_WIDTH * m_deckScale + PAD * 2.f;
        float const height = DECK_VIEW_HEIGHT * m_deckScale + PAD * 2.f;
        if (!m_pcCard) {
            m_pcCard = makeDrawNode();
            if (!m_pcCard) {
                return;
            }
            m_pcCard->setVisible(false);
            addChild(m_pcCard, 0);
        }
        m_pcCard->stopAllActions();
        if (!show) {
            if (!m_pcCard->isVisible()) {
                return;
            }
            m_pcCard->runAction(CCSequence::create(
                CCEaseIn::create(CCMoveBy::create(animTime(0.16f), CCPoint(-24.f * m_deckScale, 0.f)), 1.6f),
                CallFuncExt::create([this] {
                    if (m_pcCard) {
                        m_pcCard->setVisible(false);
                    }
                }),
                nullptr
            ));
            return;
        }
        m_pcCard->clear();
        ccColor4F const none = { 0.f, 0.f, 0.f, 0.f };
        for (int ring = 4; ring >= 1; --ring) {
            float const spread = 3.f * static_cast<float>(ring);
            drawCurvedRectFlat(m_pcCard, CCRect(-spread, -spread - 2.f, width + spread * 2.f, height + spread * 2.f), 12.f + spread, color4(0, 0, 0, 20), none, 0.f);
        }
        auto const surface = getUISurfaceColor();
        drawCurvedRectFlat(m_pcCard, CCRect(0.f, 0.f, width, height), 12.f, color4(surface, bgBlurOn() ? 214 : 238), color4(accentColor(), 120), 1.f);
        m_cardScale = m_deckScale;
        m_pcCard->setVisible(true);
        syncCard();
    }

    void AfterdavOverlay::syncCard() {
        if (!m_isOpen || !m_deck || !m_pcCard || !m_pcCard->isVisible() || m_cardScale <= 0.f) {
            return;
        }
        constexpr float PAD = 10.f;
        float const ratio = m_deck->getScaleX() / m_cardScale;
        CCPoint const center = convertToNodeSpace(
            m_deck->convertToWorldSpace(CCPoint(DECK_WIDTH * 0.5f, DECK_BOTTOM + DECK_VIEW_HEIGHT * 0.5f))
        );
        CCSize const half(
            (DECK_WIDTH * m_cardScale * 0.5f + PAD) * ratio,
            (DECK_VIEW_HEIGHT * m_cardScale * 0.5f + PAD) * ratio
        );
        m_pcCard->setScale(ratio);
        m_pcCard->setPosition(center - CCPoint(half.width, half.height));
    }

    void AfterdavOverlay::animateSide(bool show) {
        if (pcLayoutOn()) {
            if (m_sideBack) {
                m_sideBack->setVisible(false);
            }
            if (m_sideEdge) {
                m_sideEdge->setVisible(false);
            }
            animateCard(show);
            return;
        }
        if (m_pcCard) {
            m_pcCard->setVisible(false);
        }
        auto const winSize = CCDirector::get()->getWinSize();
        auto const alignment = panelPosition();
        bool const left = alignment == "left";
        bool const side = left || alignment == "right";
        constexpr float edgeWidth = 2.f;
        float const panelWidth = winSize.width * 0.5f;
        if (!m_sideBack) {
            m_sideBack = CCLayerColor::create(ccc4(0, 0, 0, 255), panelWidth, winSize.height);
            m_sideBack->setVisible(false);
            addChild(m_sideBack, 0);
            m_sideEdge = CCLayerColor::create(ccc4(255, 255, 255, 255), edgeWidth, winSize.height);
            m_sideEdge->setVisible(false);
            addChild(m_sideEdge, 0);
        }
        m_sideBack->changeWidthAndHeight(panelWidth, winSize.height);
        m_sideEdge->changeWidthAndHeight(edgeWidth, winSize.height);
        m_sideBack->setColor(getUISurfaceColor());
        m_sideEdge->setColor(getUIPrimaryColor());
        float const backOn = left ? 0.f : panelWidth;
        float const backOff = left ? -panelWidth : winSize.width;
        float const edgeOn = left ? panelWidth - edgeWidth : panelWidth;
        float const edgeOff = left ? -edgeWidth : winSize.width;
        m_sideBack->stopAllActions();
        m_sideEdge->stopAllActions();
        if (!show || !side) {
            if (!m_sideBack->isVisible()) {
                return;
            }
            m_sideBack->runAction(CCSequence::create(
                CCEaseIn::create(CCMoveTo::create(animTime(0.14f), CCPoint(backOff, 0.f)), 1.5f),
                CallFuncExt::create([this] {
                    if (m_sideBack) {
                        m_sideBack->setVisible(false);
                    }
                }),
                nullptr
            ));
            m_sideEdge->runAction(CCSequence::create(
                CCEaseIn::create(CCMoveTo::create(animTime(0.14f), CCPoint(edgeOff, 0.f)), 1.5f),
                CallFuncExt::create([this] {
                    if (m_sideEdge) {
                        m_sideEdge->setVisible(false);
                    }
                }),
                nullptr
            ));
            return;
        }
        m_sideBack->setVisible(true);
        m_sideEdge->setVisible(true);
        m_sideEdge->setOpacity(190);
        if (m_sideBack->getPositionX() == backOn && m_sideEdge->getPositionX() == edgeOn) {
            return;
        }
        float const startBack = m_sideBack->getPositionX() > -panelWidth * 0.5f && m_sideBack->getPositionX() < winSize.width * 0.9f && m_sideStyle == alignment ? m_sideBack->getPositionX() : backOff;
        float const startEdge = startBack == backOff ? edgeOff : m_sideEdge->getPositionX();
        m_sideBack->setPosition(CCPoint(startBack, 0.f));
        m_sideEdge->setPosition(CCPoint(startEdge, 0.f));
        GLubyte const backAlpha = bgBlurOn() ? 226 : 240;
        m_sideBack->setOpacity(startBack == backOff ? 0 : backAlpha);
        m_sideBack->runAction(CCSpawn::create(
            CCEaseExponentialOut::create(CCMoveTo::create(animTime(0.38f), CCPoint(backOn, 0.f))),
            CCFadeTo::create(animTime(0.28f), backAlpha),
            nullptr
        ));
        m_sideEdge->runAction(CCEaseExponentialOut::create(CCMoveTo::create(animTime(0.38f), CCPoint(edgeOn, 0.f))));
    }

    void AfterdavOverlay::restyle() {
        if (!m_deck) {
            return;
        }
        if (m_isOpen) {
            if (m_sideBack) {
                m_sideBack->setPosition(CCPoint(-4000.f, 0.f));
            }
            if (m_sideEdge) {
                m_sideEdge->setPosition(CCPoint(-4000.f, 0.f));
            }
        }
        layout();
        animateSide(m_isOpen);
        if (m_isOpen) {
            glass::captureBackdrop(this, bgBlurOn());
            refreshBlurBg(true);
        }
        else if (m_blurBg) {
            m_blurBg->setVisible(false);
        }
        refresh();
    }

    void AfterdavOverlay::rebuildLauncher() {
        if (!m_launcher) {
            return;
        }
        m_launcher->removeAllChildrenWithCleanup(true);
        m_launcherGlass = nullptr;
        if (isMobileHost() && Mod::get()->getSettingValue<bool>("mobile-hide-pause-button")) {
            return;
        }
        if (getLauncherGlass()) {
            m_launcherGlass = makeDrawNode();
            if (m_launcherGlass) {
                m_launcher->addChild(m_launcherGlass, 0);
                redrawLauncherGlass();
            }
            ccColor3B const markColor = launcherColor();
            if (auto* mark = makeLogoMark(36.f, &markColor)) {
                mark->setPosition(CCPoint(34.f, 34.f));
                mark->setOpacity(static_cast<GLubyte>(215.f * launcherOpacity()));
                m_launcher->addChild(mark, 1);
            }
        }
        else {
            ccColor3B const markColor = launcherColor();
            if (auto* launcherGlowNode = makeGlowingLogo(56.f, launcherOpacity(), &markColor, launcherGlow())) {
                launcherGlowNode->setPosition(CCPoint(34.f, 34.f));
                m_launcher->addChild(launcherGlowNode);
            }
        }
    }

    void AfterdavOverlay::redrawLauncherGlass() {
        if (!m_launcherGlass) {
            return;
        }
        auto* manager = GameManager::get();
        bool const inLevel = manager && manager->m_playLayer;
        m_launcherGlassLive = !inLevel && glass::ensurePrograms();
        drawLauncherGlass(m_launcherGlass, CCRect(3.f, 3.f, 62.f, 62.f), m_launcherGlassLive, launcherOpacity(), launcherColor());
    }

    void AfterdavOverlay::launcherGlassTick(float) {
        if (!isMobileHost() || !m_launcher || !m_launcher->isVisible() || m_isOpen || !m_launcherGlass || !getLauncherGlass()) {
            return;
        }
        auto* manager = GameManager::get();
        bool const inLevel = manager && manager->m_playLayer;
        bool const wantLive = !inLevel && glass::ensurePrograms();
        if (wantLive != m_launcherGlassLive) {
            redrawLauncherGlass();
        }
        if (wantLive) {
            auto* cocosDirector = CCDirector::get();
            double const interval = afterdav::unlock::frameInterval(cocosDirector);
            bool const slowFrame = interval > 0.0 && cocosDirector->getDeltaTime() > interval * 1.4 && glass::ready();
            if (!slowFrame) {
                glass::captureBackdrop(this, true);
            }
        }
    }

    void AfterdavOverlay::launcherHoldTick(float) {
        if (!m_isDraggingLauncher || m_launcherMoved || !m_launcher) {
            return;
        }
        m_launcherLongPressed = true;
        if (potatoMode()) {
            say("potato mode keeps the floating button glass off");
            return;
        }
        bool const glassOn = !getLauncherGlass();
        Mod::get()->setSettingValue<bool>("mobile-launcher-glass", glassOn);
        rebuildLauncher();
        if (glassOn) {
            glass::captureBackdrop(this, true);
        }
        m_launcher->stopAllActions();
        m_launcher->runAction(CCSequence::create(
            CCScaleTo::create(animTime(0.07f), m_launcherScale * 1.22f),
            CCScaleTo::create(animTime(0.12f), m_launcherScale * 1.08f),
            nullptr
        ));
        say("floating button glass {}", glassOn ? "on" : "off");
    }

    CCPoint AfterdavOverlay::defaultLauncherPosition() const {
        return CCPoint(m_safeArea.getMaxX() - 44.f, m_safeArea.getMaxY() - 104.f);
    }

    CCPoint AfterdavOverlay::clampLauncherPosition(CCPoint const& position) const {
        auto const area = buttonArea(m_safeArea);
        float const margin = 34.f * m_launcherScale + (longPhoneMode() ? 0.f : 2.f);
        float minX = area.getMinX() + margin;
        float maxX = area.getMaxX() - margin;
        float minY = area.getMinY() + margin;
        float maxY = area.getMaxY() - margin;
        if (maxX < minX) {
            minX = maxX = area.getMidX();
        }
        if (maxY < minY) {
            minY = maxY = area.getMidY();
        }
        return CCPoint(std::clamp(position.x, minX, maxX), std::clamp(position.y, minY, maxY));
    }

    void AfterdavOverlay::saveLauncherPosition() {
        auto const area = buttonArea(m_safeArea);
        float width = std::max(1.f, area.size.width);
        float height = std::max(1.f, area.size.height);
        double normalizedX = (m_launcherPosition.x - area.getMinX()) / width;
        double normalizedY = (m_launcherPosition.y - area.getMinY()) / height;
        Mod::get()->setSavedValue("ui-button-x", normalizedX);
        Mod::get()->setSavedValue("ui-button-y", normalizedY);
    }

    void AfterdavOverlay::applyTheme(int index) {
        if (index < 0 || index >= THEME_COUNT) {
            return;
        }
        auto const& theme = THEMES[index];
        Mod::get()->setSettingValue<ccColor3B>("ui-primary-color", hexColor(theme.primary));
        Mod::get()->setSettingValue<ccColor3B>("ui-secondary-color", hexColor(theme.secondary));
        Mod::get()->setSettingValue<ccColor3B>("ui-surface-color", hexColor(theme.surface));
        Mod::get()->setSettingValue<ccColor3B>("ui-text-color", hexColor(theme.text));
        rebuildDeck();
    }

    void AfterdavOverlay::buildCreditsLayer() {
        if (!m_deck || m_creditsLayer) {
            return;
        }
        auto const card = creditsCardRect();
        float const width = card.size.width;
        float const height = card.size.height;

        m_creditsLayer = CCNode::create();
        m_creditsLayer->setContentSize(CCSize(DECK_WIDTH, DECK_HEIGHT));
        m_deck->addChild(m_creditsLayer, 40);

        if (auto* shade = makeDrawNode()) {
            shade->drawRect(
                CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT),
                color4(4, 5, 8, getUIGlass() ? 120 : 196),
                0.f,
                color4(0, 0, 0, 0)
            );
            m_creditsLayer->addChild(shade, 0);
        }

        auto* sheet = CCNode::create();
        sheet->setPosition(card.origin);
        m_creditsLayer->addChild(sheet, 1);

        if (auto* glow = makeDrawNode()) {
            drawCurvedRect(
                glow,
                CCRect(-5.f, -5.f, width + 10.f, height + 10.f),
                18.f,
                color4(accentColor(), 18),
                color4(0, 0, 0, 0),
                0.f
            );
            sheet->addChild(glow, 0);
        }

        if (auto* back = makeDrawNode()) {
            if (getUIGlass()) {
                drawCurvedRect(
                    back,
                    CCRect(0.f, 0.f, width, height),
                    14.f,
                    color4(getUISurfaceColor(), lightSurface() ? 228 : 210),
                    color4(accentColor(), 96),
                    1.f
                );
            }
            else {
                drawCurvedRect(
                    back,
                    CCRect(0.f, 0.f, width, height),
                    14.f,
                    color4(getUISurfaceColor(), 252),
                    color4(accentColor(), 96),
                    1.f
                );
            }
            back->drawSegment(
                CCPoint(20.f, height - 92.f),
                CCPoint(width - 20.f, height - 92.f),
                1.f,
                panelTint(24)
            );
            sheet->addChild(back, 1);
        }

        if (auto* title = makeLabel("credits", true, 0.88f, accentColor())) {
            title->setAnchorPoint(CCPoint(0.f, 0.5f));
            title->setPosition(CCPoint(22.f, height - 38.f));
            sheet->addChild(title, 2);
        }
        if (auto* subtitle = makeLabel("AfterDav - who put it together", false, 0.44f, faintTextColor())) {
            subtitle->setAnchorPoint(CCPoint(0.f, 0.5f));
            subtitle->setPosition(CCPoint(22.f, height - 64.f));
            sheet->addChild(subtitle, 2);
        }

        {
            auto close = creditsCloseRect();
            CCPoint local(close.getMinX() - card.getMinX(), close.getMinY() - card.getMinY());
            auto* closeBack = makeDrawNode();
            drawCurvedRect(closeBack, CCRect(0.f, 0.f, close.size.width, close.size.height), 6.f,
                panelTint(10), panelTint(34), 1.f);
            closeBack->setPosition(local);
            sheet->addChild(closeBack, 2);
            if (auto* x = makeLabel("x", false, 0.58f, softTextColor())) {
                x->setPosition(CCPoint(close.size.width * 0.5f, close.size.height * 0.5f));
                closeBack->addChild(x);
            }
        }

        struct CreditRow {
            char const* badge;
            char const* name;
            char const* role;
        };
        CreditRow const rows[3] = {
            { "da", "Dav", "modified version - changed limits and more" },
            { "al", "Ale", "Bug Reporter" },
            { "my", "Myzix_ig", "Helper - gives good ideas" },
        };
        float const rowX = 20.f;
        float const rowW = width - 40.f;
        float const rowH = 40.f;
        float const rowGap = 6.f;
        float const rowTop = height - 92.f - 16.f;
        for (int index = 0; index < 3; ++index) {
            float const y = rowTop - rowH - static_cast<float>(index) * (rowH + rowGap);
            CCRect const rect(rowX, y, rowW, rowH);
            auto* rowBack = makeDrawNode();
            if (!rowBack) {
                continue;
            }
            bool const mine = index == 0;
            ccColor3B const davRed = color3(255, 52, 60);
            ccColor3B const davRedSoft = color3(255, 150, 152);
            ccColor3B const rowTint = mine ? davRed : softTextColor();
            if (mine) {
                drawCurvedRect(rowBack, rect, 9.f, color4(davRed, 46), color4(davRed, 230), 1.6f);
            }
            else {
                drawCurvedRect(rowBack, rect, 9.f, panelTint(8), panelTint(22), 1.f);
            }
            CCPoint const badge(rect.getMinX() + 30.f, rect.getMidY());
            rowBack->drawCircle(badge, 13.f, color4(rowTint, mine ? 70 : 30), 1.f, color4(rowTint, mine ? 255 : 150), 26);
            rowBack->drawSegment(
                CCPoint(rect.getMinX() + 0.5f, rect.getMinY() + 12.f),
                CCPoint(rect.getMinX() + 0.5f, rect.getMaxY() - 12.f),
                mine ? 3.f : 2.f,
                color4(rowTint, mine ? 255 : 120)
            );
            sheet->addChild(rowBack, 2);

            if (auto* badgeLabel = makeLabel(rows[index].badge, false, 0.42f, rowTint)) {
                badgeLabel->setPosition(badge);
                sheet->addChild(badgeLabel, 3);
            }
            if (auto* name = makeLabel(rows[index].name, false, mine ? 0.7f : 0.6f, mine ? davRed : logTextColor())) {
                name->setAnchorPoint(CCPoint(0.f, 0.5f));
                name->setPosition(CCPoint(rect.getMinX() + 56.f, rect.getMidY() + 9.f));
                fitLabelToWidth(name, rect.size.width - 76.f);
                sheet->addChild(name, 3);
            }
            if (auto* role = makeLabel(rows[index].role, false, 0.4f, mine ? davRedSoft : softTextColor())) {
                role->setAnchorPoint(CCPoint(0.f, 0.5f));
                role->setPosition(CCPoint(rect.getMinX() + 56.f, rect.getMidY() - 10.f));
                fitLabelToWidth(role, rect.size.width - 76.f);
                sheet->addChild(role, 3);
            }
        }
    }

    void AfterdavOverlay::closeCreditsLayer() {
        if (m_creditsLayer) {
            m_creditsLayer->removeFromParentAndCleanup(true);
            m_creditsLayer = nullptr;
        }
    }

    void AfterdavOverlay::closePrefsLayer() {
        if (m_prefsLayer) {
            m_prefsLayer->removeFromParentAndCleanup(true);
            m_prefsLayer = nullptr;
        }
        m_prefHits.clear();
    }

    void AfterdavOverlay::dismissPrefsLayer() {
        auto* layer = m_prefsLayer;
        m_prefsLayer = nullptr;
        m_prefHits.clear();
        dismissSheetLayer(layer);
    }

    void AfterdavOverlay::reopenPrefs(int animation) {
        closePrefsLayer();
        buildPrefsLayer(animation);
    }

    void AfterdavOverlay::beginPrefCapture(std::string const& setting) {
        if (setting.empty()) {
            return;
        }
        endTickEdit();
        restorePressed();
        m_prefCapture = setting;
        g_stageKeyCapture = true;
        say("waiting for key press...");
        reopenPrefs();
    }

    void AfterdavOverlay::cancelPrefCapture() {
        if (m_prefCapture.empty()) {
            return;
        }
        m_prefCapture.clear();
        g_stageKeyCapture = false;
        say("key capture cancelled");
        reopenPrefs();
    }

    void AfterdavOverlay::applyPrefKey(Keybind const& keybind, bool clear) {
        auto const settingName = m_prefCapture;
        m_prefCapture.clear();
        g_stageKeyCapture = false;
        if (!settingName.empty()) {
            std::vector<Keybind> bindings;
            if (!clear) {
                bindings.push_back(keybind);
            }
            if (auto setting = geode::cast::typeinfo_pointer_cast<KeybindSettingV3>(Mod::get()->getSetting(settingName))) {
                setting->setValue(bindings);
            }
            (void)Mod::get()->saveData();
            if (clear) {
                say("{} key cleared", settingName);
            }
            else {
                say("{} -> {}", lowercaseText(keybind.toString()), settingName);
            }
        }
        reopenPrefs();
    }

    void AfterdavOverlay::handlePrefsTap(CCPoint const& point) {
        auto const card = prefsCardRect();
        if (!card.containsPoint(point)) {
            m_prefCapture.clear();
            g_stageKeyCapture = false;
            dismissPrefsLayer();
            return;
        }
        for (auto const& hit : m_prefHits) {
            if (!hit.rect.containsPoint(point)) {
                continue;
            }
            playUiSound("afterdav-ui-tap.wav");
            if (hit.action != PrefAction::Key && !m_prefCapture.empty()) {
                m_prefCapture.clear();
                g_stageKeyCapture = false;
            }
            auto const key = hit.key;
            int const arg = hit.arg;
            switch (hit.action) {
                case PrefAction::Close: {
                    dismissPrefsLayer();
                    return;
                }
                case PrefAction::Page: {
                    m_prefsPage = arg;
                    reopenPrefs(2);
                    return;
                }
                case PrefAction::Key: {
                    if (m_prefCapture == key) {
                        cancelPrefCapture();
                    }
                    else {
                        beginPrefCapture(key);
                    }
                    return;
                }
                case PrefAction::Style: {
                    auto* mod = Mod::get();
                    if (arg == 0) {
                        mod->setSettingValue<bool>("potato-mode", false);
                        mod->setSettingValue<bool>("ui-glass", false);
                    }
                    else if (arg == 1) {
                        mod->setSettingValue<bool>("potato-mode", false);
                        mod->setSettingValue<bool>("ui-glass", true);
                        glass::captureBackdrop(this);
                    }
                    else {
                        mod->setSettingValue<bool>("potato-mode", true);
                    }
                    say("style: {}", potatoMode() ? "potato" : (getUIGlass() ? "glass" : "classic"));
                    reopenPrefs();
                    return;
                }
                case PrefAction::Toggle: {
                    if (key == "open-geode-settings") {
                        closePanel();
                        geode::openSettingsPopup(Mod::get());
                        return;
                    }
                    if (key == "safe-mode") {
                        bool const next = !safeModeOn();
                        setSafeMode(next);
                        if (m_safeModeLabel) {
                            locSet(m_safeModeLabel, safeModeText());
                            m_safeModeLabel->setScale(SETTINGS_BUTTON_SCALE * 1.45f);
                            fitLabelToWidth(m_safeModeLabel, SAFE_MODE_WIDTH - 16.f);
                        }
                        styleSafeModeButton(m_safeModeButton, m_safeModeLabel, next);
                        say("safe mode {}", next ? "on" : "off");
                    }
                    else {
                        bool const next = !Mod::get()->getSettingValue<bool>(key);
                        Mod::get()->setSettingValue<bool>(key, next);
                    }
                    reopenPrefs();
                    return;
                }
                case PrefAction::Step: {
                    bool const isPanel = key == "ui-panel-scale";
                    double const low = isPanel ? PANEL_SCALE_MIN : FONT_SCALE_MIN;
                    double const high = isPanel ? PANEL_SCALE_MAX : FONT_SCALE_MAX;
                    double value = Mod::get()->getSettingValue<double>(key) + (arg > 0 ? 0.05 : -0.05);
                    value = std::round(std::clamp(value, low, high) * 100.0) / 100.0;
                    Mod::get()->setSettingValue<double>(key, value);
                    reopenPrefs();
                    return;
                }
                case PrefAction::Theme: {
                    applyTheme(arg);
                    reopenPrefs();
                    return;
                }
            }
            return;
        }
    }

    void AfterdavOverlay::buildPrefsLayer(int animation) {
        if (!m_deck || m_prefsLayer) {
            return;
        }
        auto const card = prefsCardRect();
        float const width = card.size.width;
        float const height = card.size.height;
        m_prefHits.clear();
        m_prefsPage = std::clamp(m_prefsPage, 0, PREFS_PAGE_COUNT - 1);

        m_prefsLayer = CCNode::create();
        m_prefsLayer->setContentSize(CCSize(DECK_WIDTH, DECK_HEIGHT));
        m_deck->addChild(m_prefsLayer, 41);

        if (auto* shade = makeDrawNode()) {
            shade->drawRect(
                CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT),
                color4(4, 5, 8, getUIGlass() ? 120 : 196),
                0.f,
                color4(0, 0, 0, 0)
            );
            m_prefsLayer->addChild(shade, 0);
        }

        auto* sheet = CCNode::create();
        placeSheet(sheet, card);
        m_prefsLayer->addChild(sheet, 1);
        if (animation == 1) {
            sheetOpenAnimation(sheet, card);
        }
        else if (animation == 2) {
            sheetPopAnimation(sheet, card, 0.97f);
        }

        if (auto* glow = makeDrawNode()) {
            drawCurvedRect(
                glow,
                CCRect(-5.f, -5.f, width + 10.f, height + 10.f),
                18.f,
                color4(accentColor(), 18),
                color4(0, 0, 0, 0),
                0.f
            );
            sheet->addChild(glow, 0);
        }

        if (auto* back = makeDrawNode()) {
            drawCurvedRect(
                back,
                CCRect(0.f, 0.f, width, height),
                14.f,
                color4(getUISurfaceColor(), getUIGlass() ? (lightSurface() ? 206 : 176) : 252),
                color4(accentColor(), 96),
                1.f
            );
            back->drawSegment(
                CCPoint(20.f, height - 104.f),
                CCPoint(width - 20.f, height - 104.f),
                1.f,
                panelTint(24)
            );
            sheet->addChild(back, 1);
        }

        if (auto* title = makeLabel("preferences", true, 0.88f, accentColor())) {
            title->setAnchorPoint(CCPoint(0.f, 0.5f));
            title->setPosition(CCPoint(22.f, height - 40.f));
            sheet->addChild(title, 2);
        }

        auto const toDeck = [&card](CCRect const& local) {
            return CCRect(card.origin.x + local.origin.x, card.origin.y + local.origin.y, local.size.width, local.size.height);
        };
        auto const addHit = [this, &toDeck](CCRect const& local, PrefAction action, std::string const& key, int arg) {
            m_prefHits.push_back(PrefHit{ toDeck(local), action, key, arg });
        };

        {
            CCRect const closeRect(width - 50.f, height - 56.f, 30.f, 30.f);
            auto* closeBack = makeDrawNode();
            drawCurvedRect(closeBack, CCRect(0.f, 0.f, closeRect.size.width, closeRect.size.height), 6.f, panelTint(10), panelTint(34), 1.f);
            closeBack->setPosition(closeRect.origin);
            sheet->addChild(closeBack, 2);
            if (auto* x = makeLabel("x", false, 0.58f, softTextColor())) {
                x->setPosition(CCPoint(closeRect.size.width * 0.5f, closeRect.size.height * 0.5f));
                closeBack->addChild(x);
            }
            addHit(grownRect(closeRect, CLOSE_HIT_GROW), PrefAction::Close, "", 0);
        }

        char const* const pageNames[PREFS_PAGE_COUNT] = { "look", "colors", "keys", "stages", "system", "mod" };
        for (int index = 0; index < PREFS_PAGE_COUNT; ++index) {
            CCRect const rect(22.f + static_cast<float>(index) * ((width - 44.f + 8.f) / PREFS_PAGE_COUNT), height - 94.f, (width - 44.f + 8.f) / PREFS_PAGE_COUNT - 8.f, 32.f);
            makeToggleButton(sheet, rect, pageNames[index], nullptr, index == m_prefsPage);
            addHit(rect, PrefAction::Page, "", index);
        }

        float const top = height - 116.f;
        float const colWidth = (width - 54.f) * 0.5f;
        auto const colX = [colWidth](int column) {
            return 22.f + static_cast<float>(column) * (colWidth + 10.f);
        };

        auto const addRow = [sheet](CCRect const& local, std::string const& name, std::string const& value, bool on, float valueInset) {
            auto* rowBack = makeDrawNode();
            if (!rowBack) {
                return;
            }
            rowBack->setPosition(local.origin);
            if (on) {
                drawCurvedRect(rowBack, CCRect(0.f, 0.f, local.size.width, local.size.height), 9.f, color4(accentColor(), 40), color4(accentColor(), 170), 1.f);
            }
            else {
                drawCurvedRect(rowBack, CCRect(0.f, 0.f, local.size.width, local.size.height), 9.f, panelTint(8), panelTint(24), 1.f);
            }
            sheet->addChild(rowBack, 2);
            if (auto* nameLabel = makeLabel(name, false, 0.46f, onSurfaceStrong())) {
                nameLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
                nameLabel->setPosition(CCPoint(14.f, local.size.height * 0.5f));
                fitLabelToWidth(nameLabel, local.size.width * 0.58f - 14.f);
                rowBack->addChild(nameLabel);
            }
            if (auto* valueLabel = makeLabel(value, false, 0.46f, on ? accentColor() : softTextColor())) {
                valueLabel->setAnchorPoint(CCPoint(1.f, 0.5f));
                valueLabel->setPosition(CCPoint(local.size.width - 14.f - valueInset, local.size.height * 0.5f));
                fitLabelToWidth(valueLabel, local.size.width * 0.4f - valueInset);
                rowBack->addChild(valueLabel);
            }
        };

        auto const addHint = [sheet](std::string const& text, float y) {
            if (auto* hint = makeLabel(text, false, 0.38f, faintTextColor())) {
                hint->setAnchorPoint(CCPoint(0.f, 0.5f));
                hint->setPosition(CCPoint(22.f, y));
                sheet->addChild(hint, 2);
            }
        };

        auto const onOff = [](bool on) -> std::string {
            return on ? "on" : "off";
        };

        if (m_prefsPage == 0) {
            if (auto* label = makeLabel("style", false, 0.42f, faintTextColor())) {
                label->setAnchorPoint(CCPoint(0.f, 0.5f));
                label->setPosition(CCPoint(22.f, top - 6.f));
                sheet->addChild(label, 2);
            }
            int const styleNow = potatoMode() ? 2 : (getUIGlass() ? 1 : 0);
            char const* const styleNames[3] = { "classic", "glass", "potato" };
            float const segWidth = (width - 44.f - 20.f) / 3.f;
            for (int index = 0; index < 3; ++index) {
                CCRect const rect(22.f + static_cast<float>(index) * (segWidth + 10.f), top - 62.f, segWidth, 44.f);
                makeToggleButton(sheet, rect, styleNames[index], nullptr, index == styleNow);
                addHit(rect, PrefAction::Style, "", index);
            }

            CCRect const glowRect(colX(0), top - 116.f, colWidth, 44.f);
            addRow(glowRect, "glow", onOff(getUIGlow()), getUIGlow(), 0.f);
            addHit(glowRect, PrefAction::Toggle, "ui-glow", 0);

            bool const soundsOn = Mod::get()->getSettingValue<bool>("ui-sounds");
            CCRect const soundsRect(colX(1), top - 116.f, colWidth, 44.f);
            addRow(soundsRect, "interface sounds", onOff(soundsOn), soundsOn, 0.f);
            addHit(soundsRect, PrefAction::Toggle, "ui-sounds", 0);

            char const* const scaleKeys[2] = { "ui-panel-scale", "ui-font-scale" };
            char const* const scaleNames[2] = { "panel scale", "font scale" };
            for (int index = 0; index < 2; ++index) {
                CCRect const rect(colX(index), top - 170.f, colWidth, 44.f);
                double const value = Mod::get()->getSettingValue<double>(scaleKeys[index]);
                float const inset = 26.f * 2.f + 8.f + 10.f;
                addRow(rect, scaleNames[index], fmt::format("{}%", static_cast<int>(std::lround(value * 100.0))), false, inset);
                CCRect const minusRect(rect.getMaxX() - 14.f - 26.f * 2.f - 8.f, rect.getMidY() - 13.f, 26.f, 26.f);
                CCRect const plusRect(rect.getMaxX() - 14.f - 26.f, rect.getMidY() - 13.f, 26.f, 26.f);
                makeDeckButton(sheet, minusRect, "-", false, false, 0.6f, true);
                makeDeckButton(sheet, plusRect, "+", false, false, 0.6f, true);
                addHit(minusRect, PrefAction::Step, scaleKeys[index], -1);
                addHit(plusRect, PrefAction::Step, scaleKeys[index], 1);
            }
        }
        else if (m_prefsPage == 1) {
            constexpr int PREFS_THEMES_PER_ROW = 12;
            float const pitch = (width - 44.f) / static_cast<float>(PREFS_THEMES_PER_ROW);
            auto const current = getUIPrimaryColor();
            auto* swatches = makeDrawNode();
            if (swatches) {
                sheet->addChild(swatches, 2);
            }
            for (int index = 0; index < THEME_COUNT; ++index) {
                int const column = index % PREFS_THEMES_PER_ROW;
                int const row = index / PREFS_THEMES_PER_ROW;
                CCPoint const center(22.f + pitch * (static_cast<float>(column) + 0.5f), top - 40.f - static_cast<float>(row) * 50.f);
                auto const color = hexColor(THEMES[index].primary);
                bool const selected = color.r == current.r && color.g == current.g && color.b == current.b;
                if (swatches) {
                    swatches->drawCircle(
                        center,
                        15.f,
                        color4(color, 255),
                        selected ? 2.5f : 1.f,
                        selected ? color4(onSurfaceStrong(), 255) : panelTint(60),
                        32
                    );
                }
                addHit(CCRect(center.x - pitch * 0.5f, center.y - 24.f, pitch, 48.f), PrefAction::Theme, "", index);
            }
            addHint("tap a color to apply it", 40.f);
        }
        else if (m_prefsPage == 2) {
            struct KeyRow {
                char const* setting;
                char const* name;
            };
            KeyRow const rows[9] = {
                { KEYBIND_TERMINAL, "panel" },
                { KEYBIND_STAGE, "cycle stages" },
                { KEYBIND_STAGE_PREV, "previous stage" },
                { KEYBIND_SPAM, "spam assist" },
                { KEYBIND_CLICK_P1, "player 1 click" },
                { KEYBIND_CLICK_P2, "player 2 click" },
                { KEYBIND_CLICK_SOUND, "click sound" },
                { KEYBIND_PERF_PROTECTION, "performance protection" },
                { KEYBIND_PATH, "path assist" },
            };
            for (int index = 0; index < 9; ++index) {
                CCRect const rect(colX(index % 2), top - 44.f - static_cast<float>(index / 2) * 50.f, colWidth, 44.f);
                bool const capturing = m_prefCapture == rows[index].setting;
                addRow(rect, rows[index].name, capturing ? std::string("press a key...") : lowercaseText(keybindList(rows[index].setting)), capturing, 0.f);
                addHit(rect, PrefAction::Key, rows[index].setting, 0);
            }
            addHint("tap a row, then press a key. esc cancels, backspace clears", 24.f);
        }
        else if (m_prefsPage == 5) {
            struct ModRow {
                char const* name;
                char const* key;
            };
            ModRow const rows[] = {
                { "potato mode", "potato-mode" },
                { "mini mode", "mini-mode" },
                { "simple mode", "simple-mode" },
                { "dynamic resolution", "fps-dynres" },
                { "frame extrapolation", "fps-extrap" },
                { "auto lite", "turbo-lite" },
                { "cool mode", "turbo-cool" },
                { "16 bit textures", "turbo-tex16" },
            };
            for (int index = 0; index < 8; ++index) {
                CCRect const rect(colX(index % 2), top - 34.f - static_cast<float>(index / 2) * 44.f, colWidth, 38.f);
                bool const on = Mod::get()->getSettingValue<bool>(rows[index].key);
                addRow(rect, rows[index].name, onOff(on), on, 0.f);
                addHit(rect, PrefAction::Toggle, rows[index].key, 0);
            }
            CCRect const allRect(22.f, top - 214.f, width - 44.f, 38.f);
            makeToggleButton(sheet, allRect, "all geode settings", nullptr, true);
            addHit(allRect, PrefAction::Toggle, "open-geode-settings", 0);
        }
        else if (m_prefsPage == 3) {
            int placed = 0;
            for (int index = 0; index < STAGE_TABLE_SIZE + CUSTOM_STAGE_LIMIT; ++index) {
                auto const setting = stageKeySetting(index);
                if (setting.empty()) {
                    continue;
                }
                CCRect const rect(colX(placed % 2), top - 30.f - static_cast<float>(placed / 2) * 34.f, colWidth, 30.f);
                bool const capturing = m_prefCapture == setting;
                addRow(rect, stageTitleAt(index), capturing ? std::string("press a key...") : lowercaseText(keybindList(setting)), capturing, 0.f);
                addHit(rect, PrefAction::Key, setting, 0);
                ++placed;
            }
            addHint("tap a row, then press a key. esc cancels, backspace clears", 14.f);
        }
        else {
            struct ToggleRow {
                char const* name;
                char const* key;
            };
            std::vector<ToggleRow> rows = {
                { "performance protection", "perf-protection" },
                { "safe mode", "safe-mode" },
                { "terminal", "terminal-enabled" },
                { "check for updates", "update-check" },
                { "spam assist", "spam-enabled" },
                { "click sound", "click-sound-enabled" },
                { "release sound", "click-sound-release" },
            };
            if (isMobileHost()) {
                rows.push_back({ "floating button", "mobile-floating-button" });
            }
            rows.push_back({ "path assist", "path-enabled" });
            float const rowPitch = rows.size() > 8 ? 50.f : 54.f;
            for (size_t index = 0; index < rows.size(); ++index) {
                CCRect const rect(colX(static_cast<int>(index % 2)), top - 44.f - static_cast<float>(index / 2) * rowPitch, colWidth, 44.f);
                bool const on = std::string(rows[index].key) == "safe-mode" ? safeModeOn() : Mod::get()->getSettingValue<bool>(rows[index].key);
                addRow(rect, rows[index].name, onOff(on), on, 0.f);
                addHit(rect, PrefAction::Toggle, rows[index].key, 0);
            }
        }
    }

    char const* const SOUND_NAMES[2][SOUND_VARIANTS] = {
        {
            "mouse", "gaming", "old mouse", "blue", "red", "brown", "membrane", "laptop", "thock", "topre",
            "silver", "cream", "tactile", "typewriter", "low", "trackpad", "button", "dome", "bar", "optical",
            "pink", "green", "purple", "yellow", "white", "black", "orange", "teal", "jade", "amber",
            "bamboo", "hybrid", "ceramic", "glass", "metal", "chalk", "rubber", "soft tap", "crisp", "snap",
        },
        {
            "deep mouse", "heavy mouse", "soft key", "clicky", "muted", "felt", "foam", "gasket", "poron", "lubed",
            "heavy blue", "heavy red", "heavy brown", "low thock", "deep thock", "thud", "knock", "tap", "wood tap", "desk",
            "air tap", "glass tap", "pebble", "bubble", "pop", "tick", "soft click", "flick", "pluck", "drum",
            "bell", "chime", "clap", "cork", "cap", "latch", "switch", "zip", "stone", "spring",
        },
    };

    void AfterdavOverlay::buildSoundLayer(bool animate) {
        if (!m_deck || m_soundLayer) {
            return;
        }
        auto const card = soundCardRect();
        float const width = card.size.width;
        float const height = card.size.height;

        m_soundSet = clickSoundChoice() > SOUND_VARIANTS ? 1 : 0;
        m_soundLayer = CCNode::create();
        m_soundLayer->setContentSize(CCSize(DECK_WIDTH, DECK_HEIGHT));
        m_deck->addChild(m_soundLayer, 40);

        if (auto* shade = makeDrawNode()) {
            shade->drawRect(
                CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT),
                color4(4, 5, 8, getUIGlass() ? 120 : 196),
                0.f,
                color4(0, 0, 0, 0)
            );
            m_soundLayer->addChild(shade, 0);
        }

        auto* sheet = CCNode::create();
        placeSheet(sheet, card);
        m_soundLayer->addChild(sheet, 1);
        if (animate) {
            sheetOpenAnimation(sheet, card);
        }

        if (auto* glow = makeDrawNode()) {
            drawCurvedRect(
                glow,
                CCRect(-5.f, -5.f, width + 10.f, height + 10.f),
                18.f,
                color4(accentColor(), 18),
                color4(0, 0, 0, 0),
                0.f
            );
            sheet->addChild(glow, 0);
        }

        if (auto* back = makeDrawNode()) {
            drawCurvedRect(
                back,
                CCRect(0.f, 0.f, width, height),
                14.f,
                color4(getUISurfaceColor(), getUIGlass() ? (lightSurface() ? 206 : 176) : 252),
                color4(accentColor(), 96),
                1.f
            );
            back->drawSegment(
                CCPoint(20.f, height - 92.f),
                CCPoint(width - 20.f, height - 92.f),
                1.f,
                panelTint(24)
            );
            sheet->addChild(back, 1);
        }

        if (auto* title = makeLabel("custom click sounds", true, 0.88f, accentColor())) {
            title->setAnchorPoint(CCPoint(0.f, 0.5f));
            title->setPosition(CCPoint(22.f, height - 38.f));
            fitLabelToWidth(title, width - 90.f);
            sheet->addChild(title, 2);
        }
        if (auto* subtitle = makeLabel("85 clicks for every device, press and release, volume up to 200%", false, 0.44f, faintTextColor())) {
            subtitle->setAnchorPoint(CCPoint(0.f, 0.5f));
            subtitle->setPosition(CCPoint(22.f, height - 64.f));
            fitLabelToWidth(subtitle, width - 44.f);
            sheet->addChild(subtitle, 2);
        }

        auto const addButton = [sheet, &card](CCRect const& rect, char const* text, float scale) {
            auto* back = makeDrawNode();
            if (!back) {
                return;
            }
            drawCurvedRect(back, CCRect(0.f, 0.f, rect.size.width, rect.size.height), 6.f, panelTint(10), panelTint(34), 1.f);
            back->setPosition(CCPoint(rect.getMinX() - card.getMinX(), rect.getMinY() - card.getMinY()));
            sheet->addChild(back, 2);
            if (auto* label = makeLabel(text, false, scale, softTextColor())) {
                label->setPosition(CCPoint(rect.size.width * 0.5f, rect.size.height * 0.5f));
                fitLabelToWidth(label, rect.size.width - 6.f);
                back->addChild(label);
            }
        };
        addButton(soundCloseRect(), "x", 0.58f);
        addButton(soundMinusRect(), "-", 0.7f);
        addButton(soundPlusRect(), "+", 0.7f);

        if (auto* volumeLabel = makeLabel("volume", false, 0.5f, softTextColor())) {
            volumeLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
            volumeLabel->setPosition(CCPoint(22.f, height - 124.f));
            fitLabelToWidth(volumeLabel, 66.f);
            sheet->addChild(volumeLabel, 2);
        }

        if (auto* footer = makeLabel("tap a sound to hear it and pick it", false, 0.4f, faintTextColor())) {
            footer->setAnchorPoint(CCPoint(1.f, 0.5f));
            footer->setPosition(CCPoint(width - 22.f, 24.f));
            fitLabelToWidth(footer, width - 220.f);
            sheet->addChild(footer, 2);
        }

        m_soundBarNode = CCNode::create();
        sheet->addChild(m_soundBarNode, 3);
        m_soundCellsNode = CCNode::create();
        sheet->addChild(m_soundCellsNode, 3);
        drawSoundVolume();
        drawSoundCells();
    }

    void AfterdavOverlay::closeSoundLayer() {
        m_soundDragging = false;
        m_soundBarNode = nullptr;
        m_soundCellsNode = nullptr;
        if (m_soundLayer) {
            m_soundLayer->removeFromParentAndCleanup(true);
            m_soundLayer = nullptr;
        }
    }

    void AfterdavOverlay::dismissSoundLayer() {
        m_soundDragging = false;
        m_soundBarNode = nullptr;
        m_soundCellsNode = nullptr;
        auto* layer = m_soundLayer;
        m_soundLayer = nullptr;
        dismissSheetLayer(layer);
    }

    void AfterdavOverlay::drawSoundVolume() {
        if (!m_soundBarNode) {
            return;
        }
        m_soundBarNode->removeAllChildrenWithCleanup(true);
        auto const card = soundCardRect();
        auto const bar = soundBarRect();
        float const x = bar.getMinX() - card.getMinX();
        float const y = bar.getMinY() - card.getMinY();
        float const volume = clickSoundVolume();
        float const fillWidth = bar.size.width * (volume / SOUND_VOLUME_MAX);
        ccColor3B const tip = soundVolumeColor(volume);

        if (auto* draw = makeDrawNode()) {
            drawCurvedRect(draw, CCRect(x, y, bar.size.width, bar.size.height), 4.f, panelTint(14), panelTint(34), 1.f);
            float const slice = bar.size.width / static_cast<float>(SOUND_BAR_SLICES);
            for (int index = 0; index < SOUND_BAR_SLICES; ++index) {
                float const left = slice * static_cast<float>(index);
                if (left >= fillWidth) {
                    break;
                }
                float const right = std::min(slice * static_cast<float>(index + 1), fillWidth);
                float const sample = (left + right) * 0.5f / bar.size.width * SOUND_VOLUME_MAX;
                draw->drawRect(
                    CCRect(x + left, y + 1.f, right - left, bar.size.height - 2.f),
                    color4(soundVolumeColor(sample), soundVolumeAlpha(sample)),
                    0.f,
                    color4(0, 0, 0, 0)
                );
            }
            float const markX = x + bar.size.width * 0.5f;
            draw->drawSegment(CCPoint(markX, y - 4.f), CCPoint(markX, y + bar.size.height + 4.f), 0.75f, panelTint(70));
            draw->drawCircle(
                CCPoint(x + fillWidth, y + bar.size.height * 0.5f),
                8.f,
                color4(tip, 255),
                1.5f,
                color4(onSurfaceStrong(), 230),
                24
            );
            m_soundBarNode->addChild(draw, 0);
        }

        int const percent = static_cast<int>(std::lround(volume * 100.f));
        if (auto* value = makeLabel(std::to_string(percent) + "%", false, 0.62f, tip)) {
            auto const center = soundValueCenter();
            value->setPosition(CCPoint(center.x - card.getMinX(), center.y - card.getMinY()));
            fitLabelToWidth(value, 58.f);
            m_soundBarNode->addChild(value, 1);
        }
    }

    void AfterdavOverlay::drawSoundCells() {
        if (!m_soundCellsNode) {
            return;
        }
        m_soundCellsNode->removeAllChildrenWithCleanup(true);
        auto const card = soundCardRect();
        {
            auto const rect = soundReleaseRect();
            bool const on = clickReleaseOn();
            if (auto* back = makeDrawNode()) {
                CCRect const local(0.f, 0.f, rect.size.width, rect.size.height);
                if (on) {
                    drawCurvedRect(back, local, 7.f, color4(accentColor(), 58), color4(accentColor(), 210), 1.f);
                }
                else {
                    drawCurvedRect(back, local, 7.f, panelTint(8), panelTint(24), 1.f);
                }
                back->setPosition(CCPoint(rect.getMinX() - card.getMinX(), rect.getMinY() - card.getMinY()));
                m_soundCellsNode->addChild(back, 0);
                if (auto* label = makeLabel(on ? "release sound on" : "release sound off", false, 0.4f, on ? accentColor() : softTextColor())) {
                    label->setPosition(CCPoint(
                        rect.getMinX() - card.getMinX() + rect.size.width * 0.5f,
                        rect.getMinY() - card.getMinY() + rect.size.height * 0.5f
                    ));
                    fitLabelToWidth(label, rect.size.width - 10.f);
                    m_soundCellsNode->addChild(label, 1);
                }
            }
        }
        for (int set = 0; set < 2; ++set) {
            auto const rect = soundTabRect(set);
            bool const active = m_soundSet == set;
            if (auto* back = makeDrawNode()) {
                CCRect const local(0.f, 0.f, rect.size.width - 4.f, rect.size.height);
                if (active) {
                    drawCurvedRect(back, local, 12.f, color4(accentColor(), 70), color4(accentColor(), 220), 1.f);
                }
                else {
                    drawCurvedRect(back, local, 12.f, panelTint(8), panelTint(26), 1.f);
                }
                back->setPosition(CCPoint(rect.getMinX() - card.getMinX() + 2.f, rect.getMinY() - card.getMinY()));
                m_soundCellsNode->addChild(back, 0);
            }
            std::string const text = set == 1 ? "mobile - 40 sounds" : "pc - 40 sounds";
            if (auto* label = makeLabel(text, false, 0.46f, active ? accentColor() : softTextColor())) {
                label->setPosition(CCPoint(
                    rect.getMinX() - card.getMinX() + rect.size.width * 0.5f,
                    rect.getMinY() - card.getMinY() + rect.size.height * 0.5f
                ));
                fitLabelToWidth(label, rect.size.width - 22.f);
                m_soundCellsNode->addChild(label, 1);
            }
        }
        bool const touchSet = m_soundSet == 1;
        int const chosen = clickSoundChoice() - (touchSet ? SOUND_VARIANTS : 0);
        for (int index = 0; index < SOUND_VARIANTS; ++index) {
            auto const rect = soundCellRect(index);
            bool const selected = chosen == index + 1;
            auto* back = makeDrawNode();
            if (!back) {
                continue;
            }
            CCRect const local(0.f, 0.f, rect.size.width, rect.size.height);
            if (selected) {
                drawCurvedRect(back, local, 10.f, color4(accentColor(), 70), color4(accentColor(), 230), 1.f);
            }
            else {
                drawCurvedRect(back, local, 10.f, panelTint(8), panelTint(24), 1.f);
            }
            back->setPosition(CCPoint(rect.getMinX() - card.getMinX(), rect.getMinY() - card.getMinY()));
            m_soundCellsNode->addChild(back, 0);
            char const* const soundName = SOUND_NAMES[m_soundSet][index];
            if (auto* label = makeLabel(soundName ? soundName : "?", false, 0.42f, selected ? accentColor() : softTextColor())) {
                label->setPosition(CCPoint(
                    rect.getMinX() - card.getMinX() + rect.size.width * 0.5f,
                    rect.getMinY() - card.getMinY() + rect.size.height * 0.5f
                ));
                fitLabelToWidth(label, rect.size.width - 10.f);
                m_soundCellsNode->addChild(label, 1);
            }
        }
        static char const* const PULSE_NAMES[PULSE_PACKS] = { "pulse", "deep pulse", "crisp pulse", "soft pulse", "wood pulse" };
        for (int pack = 0; pack < PULSE_PACKS; ++pack) {
            auto const rect = soundPulseRect(pack);
            bool const picked = clickSoundChoice() == SOUND_VARIANTS * 2 + 1 + pack;
            auto* back = makeDrawNode();
            if (!back) {
                continue;
            }
            CCRect const local(0.f, 0.f, rect.size.width, rect.size.height);
            if (picked) {
                drawCurvedRect(back, local, 10.f, color4(accentColor(), 70), color4(accentColor(), 230), 1.f);
            }
            else {
                drawCurvedRect(back, local, 10.f, panelTint(8), panelTint(24), 1.f);
            }
            back->setPosition(CCPoint(rect.getMinX() - card.getMinX(), rect.getMinY() - card.getMinY()));
            m_soundCellsNode->addChild(back, 0);
            if (auto* label = makeLabel(PULSE_NAMES[pack], false, 0.42f, picked ? accentColor() : softTextColor())) {
                label->setPosition(CCPoint(
                    rect.getMinX() - card.getMinX() + rect.size.width * 0.5f,
                    rect.getMinY() - card.getMinY() + rect.size.height * 0.5f
                ));
                fitLabelToWidth(label, rect.size.width - 8.f);
                m_soundCellsNode->addChild(label, 1);
            }
        }
    }

    void AfterdavOverlay::setSoundVolume(float volume) {
        long const steps = std::clamp(
            std::lround(volume / SOUND_VOLUME_STEP),
            0L,
            std::lround(SOUND_VOLUME_MAX / SOUND_VOLUME_STEP)
        );
        double const value = static_cast<double>(steps * 5) / 100.0;
        if (std::abs(value - static_cast<double>(clickSoundVolume())) < 0.001) {
            return;
        }
        Mod::get()->setSettingValue<double>("click-sound-volume", value);
        drawSoundVolume();
    }

    void AfterdavOverlay::setSoundVolumeFromX(float x) {
        auto const bar = soundBarRect();
        float const ratio = std::clamp((x - bar.getMinX()) / bar.size.width, 0.f, 1.f);
        setSoundVolume(ratio * SOUND_VOLUME_MAX);
    }

    void AfterdavOverlay::pickSound(bool touchSet, int variant) {
        Mod::get()->setSettingValue<int64_t>("click-sound", static_cast<int64_t>(variant + (touchSet ? SOUND_VARIANTS : 0)));
        drawSoundCells();
        if (m_soundLayer) {
            sheetPopAnimation(m_soundLayer->getChildByTag(SHEET_TAG), soundCardRect(), 0.985f);
        }
        playSoundVariant(touchSet, variant, clickSoundVolume());
        if (clickReleaseOn()) {
            Loader::get()->queueInMainThread([touchSet, variant] {
                playSoundVariant(touchSet, variant, clickSoundVolume(), true);
            });
        }
    }

    void AfterdavOverlay::handleSoundTap(CCPoint const& point) {
        if (soundCloseHit().containsPoint(point) || !soundCardRect().containsPoint(point)) {
            dismissSoundLayer();
            return;
        }
        if (soundMinusRect().containsPoint(point) || soundPlusRect().containsPoint(point)) {
            float const direction = soundPlusRect().containsPoint(point) ? 1.f : -1.f;
            setSoundVolume(clickSoundVolume() + direction * SOUND_VOLUME_STEP);
            playChosenSound(clickSoundVolume());
            return;
        }
        if (soundReleaseRect().containsPoint(point)) {
            bool const next = !clickReleaseOn();
            Mod::get()->setSettingValue<bool>("click-sound-release", next);
            drawSoundCells();
            if (next) {
                playChosenSound(clickSoundVolume(), true);
            }
            return;
        }
        for (int set = 0; set < 2; ++set) {
            if (soundTabRect(set).containsPoint(point)) {
                if (m_soundSet != set) {
                    m_soundSet = set;
                    drawSoundCells();
                    if (m_soundLayer) {
                        sheetPopAnimation(m_soundLayer->getChildByTag(SHEET_TAG), soundCardRect(), 0.97f);
                    }
                }
                return;
            }
        }
        for (int index = 0; index < SOUND_VARIANTS; ++index) {
            if (soundCellRect(index).containsPoint(point)) {
                pickSound(m_soundSet == 1, index + 1);
                return;
            }
        }
        for (int pack = 0; pack < PULSE_PACKS; ++pack) {
            if (soundPulseRect(pack).containsPoint(point)) {
                pickSound(true, SOUND_VARIANTS + 1 + pack);
                return;
            }
        }
    }

    void AfterdavOverlay::buildLogLayer() {
        if (!m_deck || m_logLayer) {
            return;
        }
        auto const card = logViewCardRect();
        float const width = card.size.width;
        float const height = card.size.height;

        m_logViewScroll = 0.f;
        m_logLayer = CCNode::create();
        m_logLayer->setContentSize(CCSize(DECK_WIDTH, DECK_HEIGHT));
        m_deck->addChild(m_logLayer, 40);

        if (auto* shade = makeDrawNode()) {
            shade->drawRect(
                CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT),
                color4(4, 5, 8, 196),
                0.f,
                color4(0, 0, 0, 0)
            );
            m_logLayer->addChild(shade, 0);
        }

        auto* sheet = CCNode::create();
        sheet->setPosition(card.origin);
        m_logLayer->addChild(sheet, 1);

        if (auto* glow = makeDrawNode()) {
            drawCurvedRect(
                glow,
                CCRect(-5.f, -5.f, width + 10.f, height + 10.f),
                18.f,
                color4(accentColor(), 18),
                color4(0, 0, 0, 0),
                0.f
            );
            sheet->addChild(glow, 0);
        }

        if (auto* back = makeDrawNode()) {
            drawCurvedRect(
                back,
                CCRect(0.f, 0.f, width, height),
                14.f,
                color4(getUISurfaceColor(), 252),
                color4(accentColor(), 96),
                1.f
            );
            back->drawSegment(
                CCPoint(20.f, height - 56.f),
                CCPoint(width - 20.f, height - 56.f),
                1.f,
                panelTint(24)
            );
            sheet->addChild(back, 1);
        }

        m_logViewTitleLabel = makeLabel("activity log", true, 0.82f, accentColor());
        if (m_logViewTitleLabel) {
            m_logViewTitleLabel->setAnchorPoint(CCPoint(0.f, 0.5f));
            m_logViewTitleLabel->setPosition(CCPoint(24.f, height - 32.f));
            sheet->addChild(m_logViewTitleLabel, 2);
        }

        m_logViewCountLabel = makeLabel("0 events", false, 0.52f, faintTextColor());
        if (m_logViewCountLabel) {
            m_logViewCountLabel->setAnchorPoint(CCPoint(1.f, 0.5f));
            m_logViewCountLabel->setPosition(CCPoint(width - 60.f, height - 32.f));
            fitLabelToWidth(m_logViewCountLabel, 220.f);
            sheet->addChild(m_logViewCountLabel, 2);
        }

        {
            auto close = logViewCloseRect();
            CCPoint local(close.getMinX() - card.getMinX(), close.getMinY() - card.getMinY());
            auto* closeBack = makeDrawNode();
            drawCurvedRect(closeBack, CCRect(0.f, 0.f, close.size.width, close.size.height), 6.f,
                panelTint(10), panelTint(34), 1.f);
            closeBack->setPosition(local);
            sheet->addChild(closeBack, 2);
            if (auto* x = makeLabel("x", false, 0.58f, softTextColor())) {
                x->setPosition(CCPoint(close.size.width * 0.5f, close.size.height * 0.5f));
                closeBack->addChild(x);
            }
        }

        for (int row = 0; row < LOG_VIEW_LINE_COUNT; ++row) {
            auto* line = makeLabel("", false, LOG_VIEW_LINE_SCALE, logTextColor());
            if (!line) {
                continue;
            }
            line->setAnchorPoint(CCPoint(0.f, 0.5f));
            line->setPosition(CCPoint(26.f, height - 74.f - static_cast<float>(row) * LOG_VIEW_LINE_STEP));
            sheet->addChild(line, 3);
            m_logViewLines[row] = line;
        }

        if (auto* hint = makeLabel("drag or scroll to move - tap the list to jump back to latest", false, 0.4f, faintTextColor())) {
            hint->setAnchorPoint(CCPoint(0.5f, 0.5f));
            hint->setPosition(CCPoint(width * 0.5f, 12.f));
            fitLabelToWidth(hint, width - 40.f);
            sheet->addChild(hint, 3);
        }

        m_logViewBar = makeDrawNode();
        sheet->addChild(m_logViewBar, 2);

        refresh();
    }

    void AfterdavOverlay::closeLogLayer() {
        m_logViewDragging = false;
        m_logViewDragMoved = false;
        if (m_logLayer) {
            m_logLayer->removeFromParentAndCleanup(true);
            m_logLayer = nullptr;
        }
        for (int row = 0; row < LOG_VIEW_LINE_COUNT; ++row) {
            m_logViewLines[row] = nullptr;
        }
        m_logViewTitleLabel = nullptr;
        m_logViewCountLabel = nullptr;
        m_logViewBar = nullptr;
    }

    void AfterdavOverlay::applyChip() {
        if (!m_chipBar) {
            return;
        }
        glass::clear(m_chipBar);
        bool values[CHIP_COUNT] = { state.consoleEnabled, state.waveMarginEnabled, state.showPathEnabled };
        for (int index = 0; index < CHIP_COUNT; ++index) {
            auto cell = chipRect(index);
            float dotX = cell.getMinX() + 12.f;
            float dotY = cell.getMidY();
            bool isOn = values[index];
            float radius = 5.f;
            if (isOn) {
                drawCurvedRect(m_chipBar, cell, radius, color4(accentColor(), 34), color4(accentColor(), 120), 1.f);
                m_chipBar->drawCircle(CCPoint(dotX, dotY), 4.f, color4(accentColor(), 255), 0.f, color4(0, 0, 0, 0), 18);
            }
            else {
                drawCurvedRect(m_chipBar, cell, radius, panelTint(8), panelTint(26), 1.f);
                m_chipBar->drawCircle(CCPoint(dotX, dotY), 3.f, panelTint(70), 0.f, color4(0, 0, 0, 0), 18);
            }
            if (m_chipLabels[index]) {
                m_chipLabels[index]->setColor(isOn ? logTextColor() : softTextColor());
                m_chipLabels[index]->setOpacity(isOn ? 255 : 190);
            }
        }
    }

    void AfterdavOverlay::applyTab() {
        if (m_activeTab < 0) { m_activeTab = 0; }
        if (m_activeTab >= TAB_COUNT) { m_activeTab = TAB_COUNT - 1; }

        if (m_tabBar) {
            auto slot = tabSlotRect(tabSlotOfId(m_activeTab));
            m_tabIndTarget = slot.origin.y;
            if (m_tabIndY < 0.f || !m_isOpen || potatoMode()) {
                m_tabIndY = m_tabIndTarget;
            }
            drawTabIndicator();
        }

        layoutTabLabels();
        if (auto* active = m_tabLabels[tabSlotOfId(m_activeTab)]) {
            if (m_lastAppliedTab >= 0 && m_lastAppliedTab != m_activeTab && m_isOpen) {
                active->setOpacity(110);
                active->runAction(CCFadeTo::create(animTime(0.22f), 255));
            }
        }
        m_lastAppliedTab = m_activeTab;
        if (m_pageTitleLabel) {
            locSet(m_pageTitleLabel, tabName(m_activeTab));
            m_pageTitleLabel->setScale(PAGE_TITLE_SCALE * getUIFontScale());
            fitLabelToWidth(m_pageTitleLabel, TAB_IND_WIDTH);
        }
        if (m_modeTicksPane) { m_modeTicksPane->setVisible(m_activeTab == 3); }
        if (m_spamPane) { m_spamPane->setVisible(m_activeTab == 4); }
        if (m_activeTab == 4) { refreshSpam(); }
        if (m_pathPane) { m_pathPane->setVisible(m_activeTab == 7); }
        if (m_activeTab == 7) { refreshPath(); }
        if (m_fpsPane) { m_fpsPane->setVisible(m_activeTab == 5); }
        if (m_capInput && m_activeTab != 5 && m_capInput->isVisible()) { m_capInput->setVisible(false); }
        if (m_activeTab == 5) { refreshFps(); }

        if (m_modeTicksBar) { m_modeTicksBar->setVisible(true); }
        for (int index = 0; index < MODE_TICK_COUNT; ++index) {
            if (m_modeTickNameLabels[index]) { m_modeTickNameLabels[index]->setVisible(true); }
            if (m_modeTickValueLabels[index]) { m_modeTickValueLabels[index]->setVisible(true); }
            if (m_modeTickIcons[index]) { m_modeTickIcons[index]->setVisible(true); }
        }
        for (int index = 0; index < MODE_TICK_COUNT * 4; ++index) {
            if (m_modeTickBtnLabels[index]) { m_modeTickBtnLabels[index]->setVisible(true); }
        }
        if (m_modeTicksHeaderLabel) {
            locSet(m_modeTicksHeaderLabel, "ticks per mode");
            m_modeTicksHeaderLabel->setVisible(false);
        }
        if (m_modeTicksHintLabel) {
            locSet(m_modeTicksHintLabel, "top row -5 / +5, bottom row - / +, tap the tile for auto");
        }
        bool const showLog = m_activeTab == 0;
        bool const showStage = m_activeTab == 1;
        bool const showSettings = m_activeTab == 2;

        if (m_activityLabel) { m_activityLabel->setVisible(false); }
        if (m_activityCountLabel) {
            m_activityCountLabel->setVisible(showLog);
            if (showLog && m_pageTitleLabel) {
                float const titleWidth = m_pageTitleLabel->getContentSize().width * m_pageTitleLabel->getScale();
                m_activityCountLabel->setPosition(CCPoint(LOG_X + 22.f + titleWidth + 10.f, SETTINGS_HEADER_Y));
            }
        }
        for (int i = 0; i < static_cast<int>(sizeof(m_activityLines) / sizeof(m_activityLines[0])); ++i) {
            if (m_activityLines[i]) { m_activityLines[i]->setVisible(showLog); }
        }
        if (m_logHighlight) { m_logHighlight->setVisible(showLog); }
        if (m_copyButton) { m_copyButton->setVisible(showLog); }
        if (m_logExpandButton) { m_logExpandButton->setVisible(showLog); }
        if (m_safeModeButton) { m_safeModeButton->setVisible(showLog); }

        if (m_stageNameLabel) { m_stageNameLabel->setVisible(showStage); }
        if (m_stageIndexLabel) { m_stageIndexLabel->setVisible(showStage); }
        if (m_stageDescriptionLabel) { m_stageDescriptionLabel->setVisible(showStage); }
        for (int i = 0; i < static_cast<int>(sizeof(m_stageNameLabels) / sizeof(m_stageNameLabels[0])); ++i) {
            if (m_stageNameLabels[i]) { m_stageNameLabels[i]->setVisible(showStage); }
        }
        for (int i = 0; i < static_cast<int>(sizeof(m_stageTimingLabels) / sizeof(m_stageTimingLabels[0])); ++i) {
            if (m_stageTimingLabels[i]) { m_stageTimingLabels[i]->setVisible(showStage); }
        }
        if (m_stageTrack) { m_stageTrack->setVisible(showStage); }
        for (int i = 0; i < 3; ++i) {
            bool customShown = showStage && (i == 2 || customStageFor(state.stageIndex));
            if (m_tickValueLabels[i]) { m_tickValueLabels[i]->setVisible(showStage && !customShown); }
            if (m_tickInputs[i]) { m_tickInputs[i]->setVisible(customShown); }
        }
        for (int i = 0; i < 12; ++i) {
            if (m_tickBtnLabels[i]) { m_tickBtnLabels[i]->setVisible(showStage && (i >= 8 || customStageFor(state.stageIndex))); }
        }
        if (m_orbNameLabel) { m_orbNameLabel->setVisible(showStage); }
        if (m_orbSwitchLabel) { m_orbSwitchLabel->setVisible(showStage); }
        for (auto* label : m_dhtLabels) { if (label) { label->setVisible(showStage); } }
        if (m_orbNoLabel) { m_orbNoLabel->setVisible(showStage); }
        if (m_customAddLabel) { m_customAddLabel->setVisible(showStage); }
        if (m_configsLabel) { m_configsLabel->setVisible(showStage); }
        if (m_customRemoveLabel) { m_customRemoveLabel->setVisible(showStage && customStageFor(state.stageIndex)); }
        if (m_stageBackButton) { m_stageBackButton->setVisible(false); }
        if (m_stageForwardButton) { m_stageForwardButton->setVisible(false); }

        if (m_settingsHeaderLabel) { m_settingsHeaderLabel->setVisible(false); }
        if (m_settingsBar) { m_settingsBar->setVisible(showSettings); }
        if (m_themeSwatches) { m_themeSwatches->setVisible(showSettings); }
        if (m_settingsHintLabel) { m_settingsHintLabel->setVisible(showSettings); }
        if (m_themeCaptionLabel) { m_themeCaptionLabel->setVisible(showSettings); }
        if (m_themeValueLabel) { m_themeValueLabel->setVisible(showSettings); }
        if (m_modeIconContainer) { m_modeIconContainer->setVisible(showSettings); }
        if (m_importButton) { m_importButton->setVisible(showSettings); }
        if (m_exportButton) { m_exportButton->setVisible(showSettings); }
        if (m_tutorialButton) { m_tutorialButton->setVisible(showSettings); }
        if (m_diagnosticsButton) { m_diagnosticsButton->setVisible(showSettings); }
        if (m_creditsButton) { m_creditsButton->setVisible(showSettings); }
        if (m_floatToggleButton) { m_floatToggleButton->setVisible(showSettings); }
        if (m_floatLookButton) { m_floatLookButton->setVisible(showSettings); }
        if (m_clickSoundButton) { m_clickSoundButton->setVisible(showSettings); }
        if (m_soundLibraryButton) { m_soundLibraryButton->setVisible(showSettings); }
        if (m_configStatusLabel) { m_configStatusLabel->setVisible(showSettings); }
        for (int i = 0; i < SETTINGS_CELL_COUNT; ++i) {
            if (m_settingsNameLabels[i]) { m_settingsNameLabels[i]->setVisible(showSettings); }
            if (m_settingsValueLabels[i]) { m_settingsValueLabels[i]->setVisible(showSettings); }
        }
        for (int i = 0; i < 4; ++i) {
            if (m_settingsStepLabels[i]) { m_settingsStepLabels[i]->setVisible(showSettings); }
        }
        for (int i = 0; i < THEME_COUNT; ++i) {
            if (m_settingsThemeLabels[i]) { m_settingsThemeLabels[i]->setVisible(showSettings); }
        }

        if (m_terminalButton) { m_terminalButton->setVisible(false); }
    }

    void AfterdavOverlay::openSpamWarn(int cps) {
        if (!m_spamWarn || !m_spamWarnBar) {
            return;
        }
        bool const es = Mod::get()->getSettingValue<std::string>("ui-language") == "es";
        glass::clear(m_spamWarnBar);
        auto card = spamWarnRect();
        drawCurvedRect(m_spamWarnBar, CCRect(CONTENT_X + 6.f, 20.f, CONTENT_WIDTH - 12.f, 300.f), 12.f, color4(0, 0, 0, 120), color4(0, 0, 0, 0), 0.f);
        drawCurvedRect(m_spamWarnBar, card, 14.f, color4(warningColor(), 40), color4(warningColor(), 200), 1.5f);
        drawCurvedRect(m_spamWarnBar, CCRect(card.getMinX() + 18.f, card.getMaxY() - 40.f, card.size.width - 36.f, 1.f), 0.5f, color4(warningColor(), 120), color4(warningColor(), 0), 0.f);
        drawCurvedRect(m_spamWarnBar, spamWarnOkRect(), 9.f, color4(accentColor(), 70), color4(accentColor(), 210), 1.f);
        std::string const lines[4] = {
            es ? fmt::format("pusiste {} cps. desde {} cps en adelante el juego puede dar lag.", cps, SPAM_LAG_CPS)
               : fmt::format("you set {} cps. from {} cps and up the game can lag.", cps, SPAM_LAG_CPS),
            es ? "los números altos meten muchos clics por segundo y pueden bajar los fps,"
               : "high numbers push a lot of clicks per second and can drop your fps,",
            es ? "sobre todo en teléfonos o con muchos mods. si notas tirones, bájalo."
               : "mostly on phones or with many mods. if it stutters, turn it down.",
            es ? fmt::format("el límite es {} cps. los botones -10 / +10 cambian de 10 en 10.", SPAM_CPS_MAX)
               : fmt::format("the limit is {} cps. the -10 / +10 buttons change it by 10.", SPAM_CPS_MAX),
        };
        if (m_spamWarnTitle) {
            m_spamWarnTitle->setString(es ? "cuidado: cps altos" : "careful: high cps");
            fitLabelToWidth(m_spamWarnTitle, card.size.width - 40.f);
        }
        for (int line = 0; line < 4; ++line) {
            if (m_spamWarnLines[line]) {
                m_spamWarnLines[line]->setString(lines[line].c_str());
                fitLabelToWidth(m_spamWarnLines[line], card.size.width - 36.f);
            }
        }
        if (m_spamWarnOk) {
            m_spamWarnOk->setString(es ? "entendido" : "got it");
        }
        m_spamWarn->setVisible(true);
        m_spamWarnOpen = true;
    }

    void AfterdavOverlay::closeSpamWarn() {
        m_spamWarnOpen = false;
        if (m_spamWarn) {
            m_spamWarn->setVisible(false);
        }
    }

    void AfterdavOverlay::refreshSpam() {
        if (!m_spamBar || !m_spamPane || m_activeTab != 4) {
            return;
        }
        auto* mod = Mod::get();
        bool const masterOn = mod->getSettingValue<bool>("spam-enabled");
        bool const chipOn[SPAM_CHIP_COUNT] = {
            masterOn,
            mod->getSettingValue<bool>("spam-quick-start"),
            mod->getSettingValue<bool>("spam-go-straight"),
            mod->getSettingValue<bool>("spam-match-speed"),
        };
        char const* const chipText[SPAM_CHIP_COUNT] = { "spam assist", "quick start", "go straight", "match speed" };
        std::string signature;
        for (int index = 0; index < SPAM_CHIP_COUNT; ++index) { signature += chipOn[index] ? '1' : '0'; }
        for (char const* key : { "spam-trigger-cps", "spam-hold-percent", "spam-wave-angle" }) { signature += fmt::format("|{}", spamIntSetting(key)); }
        signature += "|" + mod->getSettingValue<std::string>("spam-wave-path");
        for (int index = 0; index < SM_COUNT; ++index) {
            auto const mode = static_cast<SpamMode>(index);
            signature += fmt::format("|{}{}", mod->getSettingValue<bool>(spamKey("spam-mode-", mode)) ? 'y' : 'n', spamIntSetting(spamKey("spam-cps-", mode).c_str()));
        }
        bool const redraw = signature != m_spamSignature;
        if (redraw) {
            m_spamSignature = signature;
            glass::clear(m_spamBar);
        }
        for (int index = 0; index < SPAM_CHIP_COUNT; ++index) {
            bool const on = chipOn[index];
            auto tint = (index == 0 && !on) ? warningColor() : accentColor();
            if (redraw) {
                drawCurvedRect(m_spamBar, spamChipRect(index), 8.f,
                    on ? color4(tint, 52) : panelTint(8), on ? color4(tint, 170) : panelTint(26), 1.f);
            }
            spamSetText(m_spamChipLabels[index], fmt::format("{} {}", chipText[index], on ? "on" : "off"), 0.56f, SPAM_COL_W - 14.f);
            if (m_spamChipLabels[index] && redraw) {
                m_spamChipLabels[index]->setColor(on ? onSurfaceStrong() : (index == 0 ? warningColor() : softTextColor()));
            }
        }

        auto const path = mod->getSettingValue<std::string>("spam-wave-path");
        std::string const stepNames[SPAM_STEP_COUNT] = { "trigger cps", "hold per click", "wave angle", "wave path" };
        std::string const stepValues[SPAM_STEP_COUNT] = {
            fmt::format("{} cps", spamIntSetting("spam-trigger-cps")),
            fmt::format("{}%", spamIntSetting("spam-hold-percent")),
            fmt::format("{} deg", spamIntSetting("spam-wave-angle")),
            path,
        };
        for (int index = 0; index < SPAM_STEP_COUNT; ++index) {
            if (redraw) {
                drawCurvedRect(m_spamBar, spamStepCellRect(index), 8.f, panelTint(8), panelTint(26), 1.f);
                for (int which = 0; which < 2; ++which) {
                    drawCurvedRect(m_spamBar, spamStepBtnRect(index, which == 1), 6.f, color4(accentColor(), 34), color4(accentColor(), 130), 1.f);
                }
            }
            spamSetText(m_spamStepNames[index], stepNames[index], 0.48f, SPAM_COL_W - 10.f);
            spamSetText(m_spamStepValues[index], stepValues[index], 0.52f, SPAM_COL_W - 84.f);
        }

        for (int index = 0; index < SM_COUNT; ++index) {
            auto const mode = static_cast<SpamMode>(index);
            bool const on = mod->getSettingValue<bool>(spamKey("spam-mode-", mode));
            if (redraw) {
                drawCurvedRect(m_spamBar, spamTileRect(index), 8.f,
                    on ? color4(accentColor(), 30) : panelTint(7), on ? color4(accentColor(), 120) : panelTint(26), 1.f);
                for (int which = 0; which < SPAM_TILE_STEPS; ++which) {
                    bool const big = which == 0 || which == 3;
                    drawCurvedRect(m_spamBar, spamTileStepRect(index, which), 6.f, color4(accentColor(), big ? 52 : 34), color4(accentColor(), big ? 170 : 130), 1.f);
                }
            }
            if (m_spamTileNames[index] && redraw) {
                m_spamTileNames[index]->setColor(on ? onSurfaceStrong() : softTextColor());
            }
            if (m_spamTileStates[index] && redraw) {
                locSet(m_spamTileStates[index], on ? "helping" : "off");
                m_spamTileStates[index]->setColor(on ? accentColor() : faintTextColor());
            }
            int const tileCps = spamIntSetting(spamKey("spam-cps-", mode).c_str());
            spamSetText(m_spamTileValues[index], tileCps >= SPAM_LAG_CPS ? fmt::format("{} cps !", tileCps) : fmt::format("{} cps", tileCps), 0.54f, SPAM_COL_W - 20.f);
            if (m_spamTileValues[index] && redraw) {
                m_spamTileValues[index]->setColor(tileCps >= SPAM_LAG_CPS ? warningColor() : onSurfaceStrong());
            }
        }

        if (m_spamStatusLabel) {
            auto view = spamView();
            std::string text;
            ccColor3B color = faintTextColor();
            if (!masterOn) {
                text = "assist off";
                color = warningColor();
            }
            else if (view.active) {
                text = fmt::format("spamming {:.0f} cps / {}", view.cps, view.mode);
                color = accentColor();
            }
            else if (view.yourCps > 0.5) {
                text = fmt::format("you {:.0f} cps", view.yourCps);
                color = softTextColor();
            }
            else {
                text = "waiting for your spam";
            }
            spamSetText(m_spamStatusLabel, text, 0.58f, 300.f);
            if (m_spamStatusLabel->getColor().r != color.r || m_spamStatusLabel->getColor().g != color.g || m_spamStatusLabel->getColor().b != color.b) {
                m_spamStatusLabel->setColor(color);
            }
        }
    }

    std::string pathText(std::string const& text) {
        static std::pair<char const*, char const*> const table[] = {
            {"path assist", "ayuda de ruta"},
            {"human shake", "mov. humano"},
            {"look further", "ver más lejos"},
            {"fast start", "inicio rápido"},
            {"portals", "portales"},
            {"stay level", "mantener nivel"},
            {"light mode", "modo ligero"},
            {"see orbs", "ver orbes"},
            {"starts at", "se activa a"},
            {"sees ahead", "anticipación"},
            {"shake amount", "temblor"},
            {"shake delay", "retraso"},
            {"wall space", "paredes"},
            {"wave sight", "alcance wave"},
            {"ship sight", "alcance nave"},
            {"extra gap", "espacio extra"},
            {"level range", "margen nivel"},
            {"work per frame", "cálculo/frame"},
            {"portal start", "inicio en portal"},
            {"preload", "precargar"},
            {"max precision", "máx. precisión"},
            {"never give up", "no rendirse"},
            {"react early", "girar antes"},
            {"portal clicks", "clics portal"},
            {"portal wait", "espera portal"},
            {"retry after", "reintento"},
            {"turn pause", "pausa al girar"},
            {"tight spots", "pasillos estrechos"},
            {"tap to change", "toca para cambiar"},
            {"helping", "ayudando"},
            {"off", "no"},
            {"on", "sí"},
            {"close", "cerca"},
            {"far", "lejos"},
            {"waiting for your spam", "esperando tu spam"},
        };
        if (uiSpanish()) {
            for (auto const& entry : table) {
                if (text == entry.first) {
                    return entry.second;
                }
            }
        }
        return text;
    }

    void AfterdavOverlay::refreshPath() {
        if (!m_pathBar || !m_pathPane || m_activeTab != 7) {
            return;
        }
        auto* mod = Mod::get();
        bool const masterOn = mod->getSettingValue<bool>("path-enabled");
        bool const human = mod->getSettingValue<bool>("path-human");
        bool const more = m_pathPage != 0;
        bool const third = m_pathPage == 2;
        static char const* const mainKeys[PATH_CHIP_COUNT] = { "path-enabled", "path-human", "path-safe", "path-quick-start" };
        static char const* const mainText[PATH_CHIP_COUNT] = { "path assist", "human shake", "look further", "fast start" };
        static char const* const moreKeys[PATH_CHIP_COUNT] = { "path-portals", "path-steady", "path-light", "path-orbs" };
        static char const* const moreText[PATH_CHIP_COUNT] = { "portals", "stay level", "light mode", "see orbs" };
        static char const* const lastKeys[PATH_CHIP_COUNT] = { "path-arm", "path-prewarm", "path-max", "path-keep" };
        static char const* const lastText[PATH_CHIP_COUNT] = { "portal start", "preload", "max precision", "never give up" };
        auto const* chipKeys = third ? lastKeys : (more ? moreKeys : mainKeys);
        auto const* chipText = third ? lastText : (more ? moreText : mainText);
        std::string signature = third ? "c" : (more ? "b" : "a");
        for (char const* key : { "path-early", "path-arm-clicks", "path-grace", "path-retry", "path-turn-gap" }) { signature += fmt::format("|{}", spamIntSetting(key)); }
        signature += mod->getSettingValue<bool>("path-deep") ? '1' : '0';
        for (int index = 0; index < PATH_CHIP_COUNT; ++index) { signature += mod->getSettingValue<bool>(chipKeys[index]) ? '1' : '0'; }
        for (char const* key : { "path-trigger-cps", "path-strength", "path-tremble", "path-jitter", "path-wave-sight", "path-ship-sight", "path-extra-gap", "path-level-band", "path-budget" }) { signature += fmt::format("|{}", spamIntSetting(key)); }
        signature += "|" + mod->getSettingValue<std::string>("path-wall");
        for (int index = 0; index < PATH_MODE_COUNT; ++index) {
            signature += fmt::format("|{}{}", mod->getSettingValue<bool>(pathModeSetting("path-mode-", index)) ? 'y' : 'n', spamIntSetting(pathModeSetting("path-cps-", index).c_str()));
        }
        bool const redraw = signature != m_pathSignature;
        if (redraw) {
            m_pathSignature = signature;
            glass::clear(m_pathBar);
            auto banner = pathBannerRect();
            drawCurvedRect(m_pathBar, CCRect(banner.origin.x - 3.f, banner.origin.y - 3.f, banner.size.width + 6.f, banner.size.height + 6.f), 13.f, color4(accentColor(), 16), color4(accentColor(), 0), 0.f);
            drawCurvedRect(m_pathBar, banner, 10.f, color4(accentColor(), 46), color4(accentColor(), 210), 1.5f);
            auto info = pathInfoRect();
            drawCurvedRect(m_pathBar, info, 10.f, color4(accentColor(), 14), color4(accentColor(), 90), 1.2f);
            drawCurvedRect(m_pathBar, CCRect(info.getMinX() + 8.f, info.getMinY() + 12.f, 3.f, info.size.height - 24.f), 1.5f, color4(accentColor(), 230), color4(accentColor(), 0), 0.f);
        }
        for (int index = 0; index < PATH_CHIP_COUNT; ++index) {
            bool const on = mod->getSettingValue<bool>(chipKeys[index]);
            auto tint = (!more && index == 0 && !on) ? warningColor() : accentColor();
            if (redraw) {
                drawCurvedRect(m_pathBar, pathChipRect(index), 8.f,
                    on ? color4(tint, 64) : panelTint(8), on ? color4(tint, 215) : panelTint(26), on ? 1.5f : 1.f);
            }
            spamSetText(m_pathChipLabels[index], fmt::format("{} {}", pathText(chipText[index]), pathText(on ? "on" : "off")), 0.56f, SPAM_COL_W - 14.f);
            if (m_pathChipLabels[index] && redraw) {
                m_pathChipLabels[index]->setColor(on ? onSurfaceStrong() : (!more && index == 0 ? warningColor() : softTextColor()));
            }
        }

        auto const wall = mod->getSettingValue<std::string>("path-wall");
        std::string stepNames[PATH_STEP_COUNT] = { "starts at", "sees ahead", "shake amount", "shake delay", "wall space" };
        std::string stepValues[PATH_STEP_COUNT] = {
            fmt::format("{} cps", spamIntSetting("path-trigger-cps")),
            fmt::format("{} / {}", spamIntSetting("path-strength"), dvpath::STRENGTH_MAX),
            human ? fmt::format("{}%", spamIntSetting("path-tremble")) : fmt::format("{}% off", spamIntSetting("path-tremble")),
            fmt::format("{} ticks", spamIntSetting("path-jitter")),
            wall,
        };
        if (more) {
            static char const* const names[PATH_STEP_COUNT] = { "wave sight", "ship sight", "extra gap", "level range", "work per frame" };
            static char const* const keys[PATH_STEP_COUNT] = { "path-wave-sight", "path-ship-sight", "path-extra-gap", "path-level-band", "path-budget" };
            static char const* const units[PATH_STEP_COUNT] = { "%", "%", " px", " px", " ms" };
            for (int index = 0; index < PATH_STEP_COUNT; ++index) {
                stepNames[index] = names[index];
                stepValues[index] = fmt::format("{}{}", spamIntSetting(keys[index]), units[index]);
            }
        }
        if (third) {
            static char const* const names[PATH_STEP_COUNT] = { "react early", "portal clicks", "portal wait", "retry after", "turn pause" };
            static char const* const keys[PATH_STEP_COUNT] = { "path-early", "path-arm-clicks", "path-grace", "path-retry", "path-turn-gap" };
            static char const* const units[PATH_STEP_COUNT] = { "%", "", " ms", " ms", "" };
            for (int index = 0; index < PATH_STEP_COUNT; ++index) {
                stepNames[index] = names[index];
                stepValues[index] = fmt::format("{}{}", spamIntSetting(keys[index]), units[index]);
            }
        }
        for (int index = 0; index < PATH_STEP_COUNT; ++index) {
            if (redraw) {
                drawCurvedRect(m_pathBar, pathStepCellRect(index), 8.f, panelTint(8), color4(accentColor(), 70), 1.f);
                for (int which = 0; which < 2; ++which) {
                    drawCurvedRect(m_pathBar, pathStepBtnRect(index, which == 1), 6.f, color4(accentColor(), 40), color4(accentColor(), 150), 1.f);
                }
            }
            spamSetText(m_pathStepNames[index], pathText(stepNames[index]), 0.44f, PATH_COL_W - 10.f);
            spamSetText(m_pathStepValues[index], pathText(stepValues[index]), 0.52f, PATH_COL_W - 76.f);
        }

        for (int index = 0; index < PATH_MODE_COUNT; ++index) {
            for (auto* label : { m_pathTileNames[index], m_pathTileStates[index], m_pathTileValues[index] }) {
                if (label) { label->setVisible(true); }
            }
            for (int which = 0; which < SPAM_TILE_STEPS; ++which) {
                if (auto* glyph = m_pathTileGlyphs[index * 4 + which]) { glyph->setVisible(!more); }
            }
            static char const* const cardKeys[2][PATH_MODE_COUNT] = {
                { "path-deep", "path-steady", "path-light", "path-orbs" },
                { "path-arm", "path-prewarm", "path-max", "path-keep" },
            };
            static char const* const cardNames[2][PATH_MODE_COUNT] = {
                { "tight spots", "stay level", "light mode", "see orbs" },
                { "portal start", "preload", "max precision", "never give up" },
            };
            std::string const cardHints[2][PATH_MODE_COUNT] = {
                {
                    tr2("extra moves in gaps", "más giros en huecos"),
                    tr2("avoids drifting up/down", "evita subir o bajar"),
                    tr2("plans less, more fps", "planea menos, más fps"),
                    tr2("dodges deadly orbs", "esquiva orbs mortales"),
                },
                {
                    tr2("helps at the portal", "ayuda en el portal"),
                    tr2("less stutter at start", "menos tirón al inicio"),
                    tr2("never skips planning", "nunca omite planear"),
                    tr2("keeps trying if stuck", "sigue intentando"),
                },
            };
            int const page = third ? 1 : 0;
            bool const on = mod->getSettingValue<bool>(more ? std::string(cardKeys[page][index]) : pathModeSetting("path-mode-", index));
            if (redraw) {
                drawCurvedRect(m_pathBar, pathTileRect(index), 8.f,
                    on ? color4(accentColor(), 38) : panelTint(7), on ? color4(accentColor(), 170) : panelTint(26), on ? 1.5f : 1.f);
                for (int which = 0; which < SPAM_TILE_STEPS && !more; ++which) {
                    bool const big = which == 0 || which == 3;
                    drawCurvedRect(m_pathBar, pathTileStepRect(index, which), 6.f, color4(accentColor(), big ? 56 : 38), color4(accentColor(), big ? 180 : 140), 1.f);
                }
            }
            if (m_pathTileNames[index] && redraw) {
                spamSetText(m_pathTileNames[index], more ? pathText(cardNames[page][index]) : std::string(SPAM_MODE_KEYS[PATH_MODE_OF[index]]), 0.50f, SPAM_COL_W - 16.f);
                m_pathTileNames[index]->setColor(on ? onSurfaceStrong() : softTextColor());
            }
            if (m_pathTileStates[index] && redraw) {
                locSet(m_pathTileStates[index], more ? (on ? "on" : "off") : (on ? "helping" : "off"));
                m_pathTileStates[index]->setColor(on ? accentColor() : faintTextColor());
            }
            spamSetText(m_pathTileValues[index], more ? cardHints[page][index] : fmt::format("{} cps max", spamIntSetting(pathModeSetting("path-cps-", index).c_str())), 0.50f, SPAM_COL_W - 14.f);
            if (m_pathTileValues[index] && redraw) {
                m_pathTileValues[index]->setColor(on ? onSurfaceStrong() : softTextColor());
            }
        }

        auto view = spamView();
        bool steering = false;
        if (auto* playLayer = PlayLayer::get()) {
            auto const mode = spamModeOf(playLayer->m_player1);
            steering = view.active && g_pathCfg.enabled && g_pathCfg.on[mode];
        }
        std::string status;
        ccColor3B color = faintTextColor();
        if (!masterOn) {
            status = "assist off";
            color = warningColor();
        }
        else if (steering) {
            status = fmt::format("steering {} / {}", view.mode, tr2("up to ", "hasta ") + fmt::format("{} cps", static_cast<int>(view.cps)));
            color = accentColor();
        }
        else {
            status = "waiting for your spam";
        }
        spamSetText(m_pathStatusLabel, status, 0.56f, pathBannerRect().size.width * 0.45f);
        if (m_pathStatusLabel) {
            auto current = m_pathStatusLabel->getColor();
            if (current.r != color.r || current.g != color.g || current.b != color.b) {
                m_pathStatusLabel->setColor(color);
            }
        }
        std::string const lines[3] = {
            std::string(third ? tr2("tap this box for page 1", "toca este cuadro para la página 1") : (more ? tr2("tap this box for page 3", "toca este cuadro para la página 3") : tr2("tap this box for more options", "toca este cuadro para más opciones"))),
            std::string(third
                ? tr2("page 3: how it starts at portals, waits, retries after a death and never gives up.", "página 3: cómo arranca en portales, espera, reintenta tras morir y no se rinde.")
                : (more
                    ? tr2("page 2: keeps the line steady, avoids orbs and decides how far it looks ahead.", "página 2: mantiene la línea estable, evita orbs y decide cuánto mira adelante.")
                    : tr2("works in wave, ship, ufo and swing copter. not in platformer levels.", "funciona en wave, nave, ufo y swing copter. no en niveles de plataforma."))),
            std::string(third
                ? tr2("portal clicks and wait set how many clicks it arms and how long it waits before helping.", "clics y espera de portal fijan cuántos clics arma y cuánto espera antes de ayudar.")
                : (more
                    ? tr2("higher sight and work per frame are more precise but cost fps.", "más alcance y trabajo por frame son más precisos pero cuestan fps.")
                    : tr2("page 1 of 3: tap a mode to turn it on or off.", "página 1 de 3: toca un modo para activarlo o apagarlo."))),
        };
        if (m_pathHintLabel) { m_pathHintLabel->setVisible(!more); }
        for (int line = 0; line < 3; ++line) {
            spamSetText(m_pathInfoLabels[line], lines[line], line == 0 ? 0.56f : 0.46f, SPAM_INNER_W - 40.f);
        }
    }

    void AfterdavOverlay::refreshFps() {
        if (!m_fpsBar || !m_fpsPane || m_activeTab != 5) {
            return;
        }
        refreshFpsSwitch();
        bool const simplePage = m_fpsPage == 1;
        bool const boostPage = m_fpsPage == 2;
        bool const extraPage = m_fpsPage == 3;
        bool const bismuthPage = m_fpsPage == 4;
        bool const mainShown = !simplePage && !boostPage && !extraPage && !bismuthPage;
        if (m_fpsBar->isVisible() != mainShown) { m_fpsBar->setVisible(mainShown); }
        if (m_fpsStatusLabel && m_fpsStatusLabel->isVisible() != true) { m_fpsStatusLabel->setVisible(true); }
        if (m_fpsDescLabel) { m_fpsDescLabel->setVisible(mainShown); }
        if (m_fpsTipLabel) { m_fpsTipLabel->setVisible(mainShown); }
        if (m_fpsResName) { m_fpsResName->setVisible(mainShown); }
        if (m_fpsResValue) { m_fpsResValue->setVisible(mainShown); }
        for (int index = 0; index < 2; ++index) { if (m_fpsResGlyphs[index]) { m_fpsResGlyphs[index]->setVisible(mainShown); } }
        for (int index = 0; index < FPS_CHIP_COUNT; ++index) { if (m_fpsChipLabels[index]) { m_fpsChipLabels[index]->setVisible(mainShown); } }
        for (int index = 0; index < FPS_PRESET_COUNT; ++index) { if (m_fpsPresetLabels[index]) { m_fpsPresetLabels[index]->setVisible(mainShown); } }
        if (m_simplePane && m_simplePane->isVisible() != simplePage) { m_simplePane->setVisible(simplePage); }
        if (m_boostPane && m_boostPane->isVisible() != boostPage) { m_boostPane->setVisible(boostPage); }
        if (m_capInput) {
            bool const showCap = boostPage && m_capOpen;
            if (m_capInput->isVisible() != showCap) { m_capInput->setVisible(showCap); }
        }
        if (m_extraPane && m_extraPane->isVisible() != extraPage) { m_extraPane->setVisible(extraPage); }
        if (m_bismuthPane && m_bismuthPane->isVisible() != bismuthPage) { m_bismuthPane->setVisible(bismuthPage); }
        if (bismuthPage) {
            refreshBismuth();
            return;
        }
        if (extraPage) {
            refreshExtra();
            return;
        }
        if (simplePage) {
            refreshSimple();
            return;
        }
        if (boostPage) {
            refreshBoost();
            return;
        }
        int const percent = fps::resolution();
        auto const mode = fps::filter();
        bool const msaaOn = fps::msaa();
        bool const msaaOk = fps::msaaSupported();
        std::string const signature = fmt::format("{}|{}|{}|{}", percent, static_cast<int>(mode), msaaOn, msaaOk);
        bool const redraw = signature != m_fpsSignature;
        if (redraw) {
            m_fpsSignature = signature;
            glass::clear(m_fpsBar);
        }

        for (int index = 0; index < FPS_CHIP_COUNT; ++index) {
            bool const isMsaa = index == 3;
            bool const on = isMsaa ? msaaOn : static_cast<int>(mode) == index;
            std::string text = isMsaa
                ? std::string(!msaaOk ? "msaa 4x n/a" : (msaaOn ? "msaa 4x on" : "msaa 4x off"))
                : std::string(fps::filterName(static_cast<fps::Filter>(index)));
            if (redraw) {
                drawCurvedRect(m_fpsBar, fpsChipRect(index), 8.f,
                    on ? color4(accentColor(), 52) : panelTint(8), on ? color4(accentColor(), 170) : panelTint(26), 1.f);
            }
            spamSetText(m_fpsChipLabels[index], text, 0.56f, SPAM_COL_W - 14.f);
            if (m_fpsChipLabels[index] && redraw) {
                m_fpsChipLabels[index]->setColor(on ? onSurfaceStrong() : softTextColor());
            }
        }

        if (redraw) {
            drawCurvedRect(m_fpsBar, fpsResRect(), 8.f, panelTint(8), panelTint(26), 1.f);
            for (int which = 0; which < 2; ++which) {
                drawCurvedRect(m_fpsBar, fpsResBtnRect(which == 1), 6.f, color4(accentColor(), 34), color4(accentColor(), 130), 1.f);
            }
        }
        spamSetText(m_fpsResName, "resolution", 0.48f, SPAM_COL_W * 2.f);
        spamSetText(m_fpsResValue, fmt::format("{}%", percent), 0.52f, SPAM_COL_W * 2.f - 84.f);

        for (int index = 0; index < FPS_PRESET_COUNT; ++index) {
            bool const on = percent == FPS_PRESETS[index];
            if (redraw) {
                drawCurvedRect(m_fpsBar, fpsPresetRect(index), 8.f,
                    on ? color4(accentColor(), 52) : panelTint(8), on ? color4(accentColor(), 170) : panelTint(26), 1.f);
                if (m_fpsPresetLabels[index]) {
                    m_fpsPresetLabels[index]->setColor(on ? onSurfaceStrong() : softTextColor());
                }
            }
        }

        if (m_fpsDescLabel) {
            bool const es = uiSpanish();
            char const* text = "";
            switch (mode) {
                case fps::Filter::Pixelated:
                    text = es ? "pixelado: píxeles duros y bordes nítidos, look retro" : "pixelated: hard square pixels and sharp edges, retro look";
                    break;
                case fps::Filter::Mixed:
                    text = es ? "mixto: combina la imagen suave con los píxeles duros" : "mixed: blends the smooth image with hard pixels";
                    break;
                default:
                    text = es ? "borroso: suaviza la imagen de baja resolución, se ve más limpia" : "blurry: smooths the low resolution image so it looks cleaner";
                    break;
            }
            spamSetText(m_fpsDescLabel, text, 0.44f, SPAM_INNER_W - 4.f);
        }
        if (m_fpsTipLabel) {
            bool const es = uiSpanish();
            int const pixels = percent * percent / 100;
            std::string tip = percent >= fps::RESOLUTION_MAX
                ? std::string(es ? "calidad completa: no se reduce nada" : "full quality: nothing is lowered")
                : (es ? fmt::format("dibujando {}% de los píxeles: menos píxeles, más fps", pixels)
                      : fmt::format("drawing {}% of the pixels: fewer pixels, more fps", pixels));
            spamSetText(m_fpsTipLabel, tip, 0.44f, SPAM_INNER_W - 4.f);
        }

        if (m_fpsStatusLabel) {
            std::string text;
            ccColor3B color = faintTextColor();
            if (percent >= fps::RESOLUTION_MAX && !msaaOn) {
                text = "full resolution";
            }
            else {
                text = fmt::format("{}% / {}{}", percent, loc(fps::filterName(mode)), msaaOn ? " / msaa 4x" : "");
                color = accentColor();
            }
            spamSetText(m_fpsStatusLabel, text, 0.58f, 300.f);
            auto const current = m_fpsStatusLabel->getColor();
            if (current.r != color.r || current.g != color.g || current.b != color.b) {
                m_fpsStatusLabel->setColor(color);
            }
        }
    }

    void AfterdavOverlay::refreshFpsSwitch() {
        if (!m_fpsSwitchBar) {
            return;
        }
        bool const es = uiSpanish();
        bool const master = simple::masterOn();
        int const boostCount = (fps::extrapolation() ? 1 : 0) + (fps::dynamicResolution() ? 1 : 0)
            + (turbo::budgetOn() ? 1 : 0) + (turbo::liteOn() ? 1 : 0) + (afterdav::unlock::on() ? 1 : 0);
        int const extraCount = (extra::thinOn() ? 1 : 0) + (extra::freezeOn() ? 1 : 0) + (extra::cleanOn() ? 1 : 0)
            + (phone::texturesOn() ? 1 : 0) + (phone::coolOn() ? 1 : 0) + (phone::bufferOn() ? 1 : 0)
            + afterdav::boost::activeCount();
        bool const bismuthMaster = bismuth::masterOn();
        std::string const signature = fmt::format("{}|{}|{}|{}|{}|{}", m_fpsPage, master, es, boostCount, extraCount, bismuthMaster);
        bool const redraw = signature != m_fpsSwitchSignature;
        if (redraw) {
            m_fpsSwitchSignature = signature;
            glass::clear(m_fpsSwitchBar);
            for (int index = 0; index < FPS_PAGE_COUNT; ++index) {
                bool const on = m_fpsPage == index;
                drawCurvedRect(m_fpsSwitchBar, fpsSwitchRect(index), 8.f,
                    on ? color4(accentColor(), 52) : panelTint(8), on ? color4(accentColor(), 170) : panelTint(26), 1.f);
                if (m_fpsSwitchLabels[index]) {
                    m_fpsSwitchLabels[index]->setColor(on ? onSurfaceStrong() : softTextColor());
                }
            }
        }
        float const switchWidth = fpsSwitchRect(0).size.width - 14.f;
        spamSetText(m_fpsSwitchLabels[0], es ? "resolución" : "resolution", 0.54f, switchWidth);
        std::string const simpleText = es
            ? (master ? "modo simple: on" : "modo simple: off")
            : (master ? "simple mode: on" : "simple mode: off");
        spamSetText(m_fpsSwitchLabels[1], simpleText, 0.54f, switchWidth);
        spamSetText(m_fpsSwitchLabels[2], fmt::format("boost: {}/5", boostCount), 0.54f, switchWidth);
        spamSetText(m_fpsSwitchLabels[3], fmt::format("extra: {}/15", extraCount), 0.54f, switchWidth);
        spamSetText(m_fpsSwitchLabels[4], bismuthMaster ? "bismuth: on" : "bismuth", 0.54f, switchWidth);
    }

    void AfterdavOverlay::refreshSimple() {
        if (!m_simpleBar || !m_simplePane) {
            return;
        }
        bool const es = uiSpanish();
        bool const master = simple::masterOn();
        bool const shadowOn = shadow::on();
        std::string signature = fmt::format("{}|{}|{}", master, es, shadowOn);
        for (int index = 0; index < SIMPLE_OPT_COUNT; ++index) {
            signature += simple::optionOn(index) ? '1' : '0';
        }
        bool const redraw = signature != m_simpleSignature;
        if (redraw) {
            m_simpleSignature = signature;
            glass::clear(m_simpleBar);
            drawCurvedRect(m_simpleBar, simpleMasterRect(), 8.f,
                master ? color4(accentColor(), 70) : panelTint(8), master ? color4(accentColor(), 200) : panelTint(26), 1.f);
            for (int which = 0; which < 2; ++which) {
                drawCurvedRect(m_simpleBar, simpleBulkRect(which), 8.f, color4(accentColor(), 34), color4(accentColor(), 130), 1.f);
            }
            drawCurvedRect(m_simpleBar, simpleShadowRect(), 8.f,
                shadowOn ? color4(accentColor(), 70) : panelTint(8), shadowOn ? color4(accentColor(), 200) : panelTint(26), 1.f);
            if (m_simpleShadowLabel) {
                m_simpleShadowLabel->setColor(shadowOn ? onSurfaceStrong() : softTextColor());
            }
            for (int index = 0; index < SIMPLE_OPT_COUNT; ++index) {
                bool const on = simple::optionOn(index);
                drawCurvedRect(m_simpleBar, simpleOptRect(index), 8.f,
                    on ? color4(accentColor(), master ? 52 : 24) : panelTint(8),
                    on ? color4(accentColor(), master ? 170 : 90) : panelTint(26), 1.f);
                if (m_simpleOptLabels[index]) {
                    m_simpleOptLabels[index]->setColor(on ? onSurfaceStrong() : softTextColor());
                }
            }
            if (m_simpleMasterLabel) {
                m_simpleMasterLabel->setColor(master ? onSurfaceStrong() : softTextColor());
            }
            for (int which = 0; which < 2; ++which) {
                if (m_simpleBulkLabels[which]) {
                    m_simpleBulkLabels[which]->setColor(onSurfaceStrong());
                }
            }
        }

        static char const* const namesEn[SIMPLE_OPT_COUNT] = {
            "no player particles", "no effect particles", "no level particles", "no icon trail", "no fade trail",
            "hide wave trail", "no rings", "no impacts", "no spawn fx", "better culling",
            "no coin particles", "no star particles", "no portal particles", "no pad particles", "no orb particles",
            "no death particles", "no checkpoint fx", "no complete fx", "hide grid lines", "hide border",
        };
        static char const* const namesEs[SIMPLE_OPT_COUNT] = {
            "sin partículas jugador", "sin partículas efectos", "sin partículas nivel", "sin trail icono", "sin trail fade",
            "ocultar wave", "sin anillos", "sin impactos", "sin spawn fx", "mejor culling",
            "sin partículas moneda", "sin partículas estrella", "sin partículas portal", "sin partículas pad", "sin partículas orbe",
            "sin partículas muerte", "sin fx checkpoint", "sin fx completar", "ocultar cuadrícula", "ocultar borde",
        };
        spamSetText(m_simpleShadowLabel, es ? (shadowOn ? "shadow mode (no permitido en niveles): sí" : "shadow mode (no permitido en niveles): no")
                                            : (shadowOn ? "shadow mode (not allowed on levels): on" : "shadow mode (not allowed on levels): off"), 0.52f, SPAM_COL_W * 4.f + SPAM_COL_GAP * 3.f - 16.f);
        spamSetText(m_simpleMasterLabel, es ? (master ? "modo simple: on" : "modo simple: off")
                                            : (master ? "simple mode: on" : "simple mode: off"), 0.62f, SPAM_COL_W * 2.f - 16.f);
        spamSetText(m_simpleBulkLabels[0], es ? "todo menos wave" : "all but wave", 0.54f, SPAM_COL_W - 12.f);
        spamSetText(m_simpleBulkLabels[1], es ? "ninguno" : "none", 0.54f, SPAM_COL_W - 12.f);
        for (int index = 0; index < SIMPLE_OPT_COUNT; ++index) {
            bool const on = simple::optionOn(index);
            std::string const state = es ? (on ? " sí" : " no") : (on ? " on" : " off");
            char const* const optName = es ? namesEs[index] : namesEn[index];
            spamSetText(m_simpleOptLabels[index], std::string(optName ? optName : "?") + ":" + state, 0.52f, SPAM_COL_W - 12.f);
        }

        int const active = simple::optionsOnCount();
        bool const waveHidden = simple::optionOn(static_cast<int>(simple::Opt::WaveTrail));
        std::string line1;
        if (master) {
            line1 = es ? fmt::format("modo simple activo: {} de {} opciones se aplican mientras juegas", active, SIMPLE_OPT_COUNT)
                       : fmt::format("simple mode is on: {} of {} options apply while you play", active, SIMPLE_OPT_COUNT);
        }
        else {
            line1 = es ? "modo simple apagado: actívalo arriba para aplicar las opciones elegidas"
                       : "simple mode is off: turn it on above to apply the options you picked";
        }
        std::string const line2 = waveHidden
            ? std::string(es ? "el trail del wave está oculto: toca ocultar wave otra vez para verlo"
                             : "the wave trail is hidden: tap hide wave trail again to see it")
            : std::string(es ? "el trail del wave se queda visible porque es muy útil para jugar"
                             : "the wave trail stays visible because it is very useful to play");
        std::string const line3 = es ? "cada opción se activa sola o junto a otras. las partículas vuelven al reiniciar el nivel"
                                     : "every option works alone or together. particles come back when you restart the level";
        spamSetText(m_simpleInfoLabels[0], line1, 0.44f, SPAM_INNER_W - 4.f);
        spamSetText(m_simpleInfoLabels[1], line2, 0.44f, SPAM_INNER_W - 4.f);
        spamSetText(m_simpleInfoLabels[2], line3, 0.44f, SPAM_INNER_W - 4.f);

        if (m_fpsStatusLabel) {
            std::string const text = master
                ? fmt::format("{} {}/{}", es ? "modo simple" : "simple mode", active, SIMPLE_OPT_COUNT)
                : std::string(es ? "modo simple apagado" : "simple mode off");
            spamSetText(m_fpsStatusLabel, text, 0.58f, 300.f);
            ccColor3B const color = master ? accentColor() : faintTextColor();
            auto const current = m_fpsStatusLabel->getColor();
            if (current.r != color.r || current.g != color.g || current.b != color.b) {
                m_fpsStatusLabel->setColor(color);
            }
        }
    }

    void drawBismuthGear(CCDrawNode* node, CCPoint const& center, float radius, ccColor4F color) {
        for (int tooth = 0; tooth < 8; ++tooth) {
            float const angle = static_cast<float>(tooth) * 0.78539816f;
            CCPoint const direction(std::cos(angle), std::sin(angle));
            node->drawSegment(
                ccpAdd(center, ccpMult(direction, radius * 0.66f)),
                ccpAdd(center, ccpMult(direction, radius)),
                1.5f,
                color
            );
        }
        node->drawCircle(center, radius * 0.7f, color4(0, 0, 0, 0), 1.6f, color, 22);
        node->drawCircle(center, radius * 0.24f, color, 0.f, color4(0, 0, 0, 0), 14);
    }

    void AfterdavOverlay::refreshBismuth() {
        if (!m_bismuthBar || !m_bismuthPane) {
            return;
        }
        bool const es = uiSpanish();
        bool const master = bismuth::masterOn();
        bool const cfg = m_bismuthCfg;
        int const ratio = bismuth::ratio();
        int const shown = bismuth::effectiveRatio();
        int const strength = bismuth::aggressiveStrength();
        bool on[BISMUTH_TILE_COUNT] = {};
        bool hidden[BISMUTH_TILE_COUNT] = {};
        on[0] = master;
        on[2] = bismuth::optionOn(bismuth::Opt::Divide);
        on[3] = bismuth::optionOn(bismuth::Opt::Smart);
        on[4] = bismuth::optionOn(bismuth::Opt::Uncap);
        on[5] = bismuth::optionOn(bismuth::Opt::Trim);
        on[6] = bismuth::optionOn(bismuth::Opt::Cull);
        on[7] = bismuth::reportOn();
        on[8] = bismuth::optionOn(bismuth::Opt::Dedupe);
        on[11] = bismuth::optionOn(bismuth::Opt::Glow);
        on[12] = bismuth::optionOn(bismuth::Opt::AutoRatio);
        on[13] = bismuth::optionOn(bismuth::Opt::Thin);
        on[14] = bismuth::optionOn(bismuth::Opt::Freeze);
        on[BISMUTH_AGGR_TILE] = bismuth::aggressiveOn();
        on[BISMUTH_VSYNC_TILE] = afterdav::unlock::vsyncOn();
        on[BISMUTH_LIGHT_TILE] = bismuth::optionOn(bismuth::Opt::Light);
        int const recheckLevel = bismuth::recheck();
        if (cfg) {
            for (int index = 0; index < BISMUTH_TILE_COUNT; ++index) {
                hidden[index] = !(index <= 5 || index == 9 || index == 10 || index == 6 || index == 7 || index == 8 || index == 11);
                on[index] = false;
            }
            on[0] = bismuth::aggressiveOn();
            on[2] = bismuth::aggressiveFlag(bismuth::Aggr::Groups);
            on[3] = bismuth::aggressiveFlag(bismuth::Aggr::Animated);
            on[4] = bismuth::aggressiveFlag(bismuth::Aggr::Nearby);
            on[5] = bismuth::aggressiveFlag(bismuth::Aggr::Deep);
            on[6] = bismuth::tuneOn(bismuth::Tune::Textures);
            on[7] = bismuth::tuneOn(bismuth::Tune::Steady);
            on[11] = bismuth::tuneOn(bismuth::Tune::Reset);
        }
        std::string signature = fmt::format("{}|{}|{}|{}|{}|{}|{}", es, master, ratio, shown, cfg, strength, recheckLevel);
        for (int index = 0; index < BISMUTH_TILE_COUNT; ++index) {
            signature += on[index] ? '1' : '0';
        }
        bool const redraw = signature != m_bismuthSignature;
        if (redraw) {
            m_bismuthSignature = signature;
            glass::clear(m_bismuthBar);
            for (int index = 0; index < BISMUTH_TILE_COUNT; ++index) {
                if (hidden[index]) {
                    continue;
                }
                bool const action = cfg ? (index == 1 || index == 8 || index == 9 || index == 10) : (index == 1 || index == 9 || index == 10 || index == BISMUTH_GEAR_TILE);
                bool const lit = on[index];
                if (action) {
                    drawCurvedRect(m_bismuthBar, bismuthTileRect(index), 8.f, color4(accentColor(), 34), color4(accentColor(), 130), 1.f);
                }
                else if (index == 0 || (!cfg && index == BISMUTH_VSYNC_TILE)) {
                    drawCurvedRect(m_bismuthBar, bismuthTileRect(index), 8.f,
                        lit ? color4(accentColor(), 70) : panelTint(8), lit ? color4(accentColor(), 200) : panelTint(26), 1.f);
                }
                else {
                    drawCurvedRect(m_bismuthBar, bismuthTileRect(index), 8.f,
                        lit ? color4(accentColor(), master ? 52 : 24) : panelTint(8),
                        lit ? color4(accentColor(), master ? 170 : 90) : panelTint(26), 1.f);
                }
                if (m_bismuthLabels[index]) {
                    m_bismuthLabels[index]->setColor(action ? onSurfaceStrong() : (lit ? onSurfaceStrong() : softTextColor()));
                }
            }
            if (!cfg) {
                auto const gearRect = bismuthTileRect(BISMUTH_GEAR_TILE);
                drawBismuthGear(m_bismuthBar, CCPoint(gearRect.getMidX(), gearRect.getMidY()), 7.f, color4(onSurfaceStrong(), 235));
            }
        }

        float const labelWidth = SPAM_COL_W * 2.f - 14.f;
        auto const state = [es](bool value) { return std::string(es ? (value ? "sí" : "no") : (value ? "on" : "off")); };
        if (cfg) {
            for (int index = 0; index < BISMUTH_TILE_COUNT; ++index) {
                if (hidden[index]) {
                    spamSetText(m_bismuthLabels[index], " ", 0.5f, labelWidth);
                }
            }
            spamSetText(m_bismuthLabels[0], fmt::format("{}: {}", es ? "modo agresivo" : "aggressive mode", state(on[0])), 0.56f, labelWidth);
            spamSetText(m_bismuthLabels[1], es ? "volver" : "back", 0.52f, SPAM_COL_W - 10.f);
            spamSetText(m_bismuthLabels[2], fmt::format("{}: {}", es ? "ignorar grupos" : "ignore groups", state(on[2])), 0.52f, labelWidth);
            spamSetText(m_bismuthLabels[3], fmt::format("{}: {}", es ? "ocultar animada" : "hide animated", state(on[3])), 0.52f, labelWidth);
            spamSetText(m_bismuthLabels[4], fmt::format("{}: {}", es ? "cercanos entre grupos" : "nearby across groups", state(on[4])), 0.52f, labelWidth);
            spamSetText(m_bismuthLabels[5], fmt::format("{}: {}", es ? "congelar proceso" : "stop processing", state(on[5])), 0.52f, labelWidth);
            spamSetText(m_bismuthLabels[6], fmt::format("{}: {}", es ? "liberar texturas" : "free textures", state(on[6])), 0.52f, labelWidth);
            spamSetText(m_bismuthLabels[7], fmt::format("{}: {}", es ? "ratio estable" : "steady ratio", state(on[7])), 0.52f, labelWidth);
            spamSetText(m_bismuthLabels[8], es ? fmt::format("revisar cada {} frames", bismuth::recheckFrames()) : fmt::format("recheck every {} frames", bismuth::recheckFrames()), 0.52f, labelWidth);
            spamSetText(m_bismuthLabels[11], fmt::format("{}: {}", es ? "reinicio rápido" : "fast reset", state(on[11])), 0.52f, labelWidth);
            spamSetText(m_bismuthLabels[9], fmt::format("- {} ({}%)", es ? "fuerza" : "strength", strength), 0.56f, labelWidth);
            spamSetText(m_bismuthLabels[10], fmt::format("+ {} ({}%)", es ? "fuerza" : "strength", strength), 0.56f, labelWidth);
            std::string const cfgLine1 = es
                ? fmt::format("modo agresivo: oculta hasta el {}% de la decoración redundante sin colisión", strength)
                : fmt::format("aggressive mode: hides up to {}% of the redundant decoration without collision", strength);
            std::string const cfgLine2 = es
                ? "nunca toca obstáculos, hitboxes, colisiones, triggers, orbes, portales ni físicas. se aplica al empezar o reiniciar el nivel"
                : "it never touches obstacles, hitboxes, collisions, triggers, orbs, portals or physics. it applies when the level starts or restarts";
            std::string const cfgLine3 = es
                ? fmt::format("objetos ocultos: {}", bismuth::dedupeRemoved())
                : fmt::format("hidden objects: {}", bismuth::dedupeRemoved());
            spamSetText(m_bismuthInfoLabels[0], cfgLine1, 0.44f, SPAM_INNER_W - 4.f);
            spamSetText(m_bismuthInfoLabels[1], cfgLine2, 0.44f, SPAM_INNER_W - 4.f);
            spamSetText(m_bismuthInfoLabels[2], cfgLine3, 0.44f, SPAM_INNER_W - 4.f);
            return;
        }
        spamSetText(m_bismuthLabels[0], es ? (master ? "bismuth: on" : "bismuth: off")
                                           : (master ? "bismuth: on" : "bismuth: off"), 0.62f, labelWidth);
        spamSetText(m_bismuthLabels[1], es ? "restablecer" : "reset", 0.46f, SPAM_COL_W - 10.f);
        spamSetText(m_bismuthLabels[BISMUTH_VSYNC_TILE], fmt::format("{}: {}", es ? "vsync agr." : "aggr. vsync", state(on[BISMUTH_VSYNC_TILE])), 0.46f, SPAM_COL_W - 10.f);
        spamSetText(m_bismuthLabels[2], fmt::format("draw divide {}x: {}", shown, state(on[2])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[3], fmt::format("{}: {}", es ? "solo si hay lag" : "only when slow", state(on[3])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[4], fmt::format("{}: {}", es ? "desbloquear fps" : "unlock fps", state(on[4])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[5], fmt::format("{}: {}", es ? "recorte de efectos" : "trim effects", state(on[5])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[6], fmt::format("{}: {}", es ? "culling agresivo" : "hard culling", state(on[6])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[7], fmt::format("{}: {}", es ? "informe en log" : "log report", state(on[7])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[8], fmt::format("{}: {}", es ? "quitar duplicados" : "remove duplicates", state(on[8])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[11], fmt::format("{}: {}", es ? "sin glow" : "no glow", state(on[11])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[12], fmt::format("{}: {}", es ? "ratio auto" : "auto ratio", state(on[12])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[13], fmt::format("{}: {}", es ? "partículas finas" : "thin particles", state(on[13])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[14], fmt::format("{}: {}", es ? "congelar partículas lejanas" : "freeze far particles", state(on[14])), 0.52f, labelWidth);
        spamSetText(m_bismuthLabels[BISMUTH_AGGR_TILE], fmt::format("{}: {}", es ? "agresivo" : "aggressive", state(on[BISMUTH_AGGR_TILE])), 0.46f, SPAM_COL_W - 10.f);
        spamSetText(m_bismuthLabels[BISMUTH_LIGHT_TILE], fmt::format("light: {}", state(on[BISMUTH_LIGHT_TILE])), 0.52f, SPAM_INNER_W - 14.f);
        spamSetText(m_bismuthLabels[BISMUTH_GEAR_TILE], " ", 0.5f, SPAM_COL_W - 10.f);
        spamSetText(m_bismuthLabels[9], fmt::format("- draw ratio ({}x)", ratio), 0.56f, labelWidth);
        spamSetText(m_bismuthLabels[10], fmt::format("+ draw ratio ({}x)", ratio), 0.56f, labelWidth);

        int const active = bismuth::optionsOnCount();
        std::string line1;
        if (master && !on[2]) {
            line1 = es ? fmt::format("bismuth activo: {} de {} opciones, dibuja todos los frames", active, bismuth::OPT_COUNT - 1)
                       : fmt::format("bismuth is on: {} of {} options, it draws every frame", active, bismuth::OPT_COUNT - 1);
        }
        else if (master) {
            line1 = es ? fmt::format("bismuth activo: {} de {} opciones, dibuja 1 de cada {} frames", active, bismuth::OPT_COUNT - 1, shown)
                       : fmt::format("bismuth is on: {} of {} options, it draws 1 of every {} frames", active, bismuth::OPT_COUNT - 1, shown);
        }
        else {
            line1 = es ? "bismuth apagado: actívalo arriba para aplicar las opciones elegidas"
                       : "bismuth is off: turn it on above to apply the options you picked";
        }
        std::string const line2 = es
            ? "draw divide: la lógica y el input corren cada vuelta del loop, el dibujo solo cada cierto número. en celular se reutiliza el último frame y la barra de progreso se queda quieta"
            : "draw divide: logic and input run on every loop turn, drawing only happens every few turns. on phones the last frame is reused and the progress bar stays still";
        auto const& diag = bismuth::diag();
        std::string const line3 = es
            ? fmt::format("duplicados quitados: {}. completos {} reutilizados {} lógica {:.2f}ms dibujo {:.2f}ms presentación {:.2f}ms", bismuth::dedupeRemoved(), diag.full, diag.reused, diag.logicMs, diag.drawMs, diag.presentMs)
            : fmt::format("duplicates removed: {}. full {} reused {} logic {:.2f}ms draw {:.2f}ms present {:.2f}ms", bismuth::dedupeRemoved(), diag.full, diag.reused, diag.logicMs, diag.drawMs, diag.presentMs);
        spamSetText(m_bismuthInfoLabels[0], line1, 0.44f, SPAM_INNER_W - 4.f);
        spamSetText(m_bismuthInfoLabels[1], line2, 0.44f, SPAM_INNER_W - 4.f);
        spamSetText(m_bismuthInfoLabels[2], line3, 0.44f, SPAM_INNER_W - 4.f);

        if (m_fpsStatusLabel) {
            std::string const text = master
                ? fmt::format("bismuth {}/{}", active, bismuth::OPT_COUNT - 1)
                : std::string(es ? "bismuth apagado" : "bismuth off");
            spamSetText(m_fpsStatusLabel, text, 0.58f, 300.f);
            ccColor3B const color = master ? accentColor() : faintTextColor();
            auto const current = m_fpsStatusLabel->getColor();
            if (current.r != color.r || current.g != color.g || current.b != color.b) {
                m_fpsStatusLabel->setColor(color);
            }
        }
    }

    void AfterdavOverlay::refreshExtra() {
        if (!m_extraBar || !m_extraPane) {
            return;
        }
        bool const es = uiSpanish();
        bool on[EXTRA_ROW_COUNT];
        int value[EXTRA_ROW_COUNT];
        std::string signature;
        signature.reserve(static_cast<size_t>(EXTRA_ROW_COUNT) * 6 + 16);
        auto const put = [&signature](int number) {
            signature.append(reinterpret_cast<char const*>(&number), sizeof(number));
        };
        put(es ? 1 : 0);
        put(m_extraRow);
        put(g_extraScroll);
        for (int row = 0; row < EXTRA_ROW_COUNT; ++row) {
            on[row] = extraRowOn(row);
            value[row] = extraRowValue(row);
            put(on[row] ? value[row] * 2 + 1 : value[row] * 2);
        }
        if (signature != m_extraSignature) {
            m_extraSignature = signature;
            glass::clear(m_extraBar);
            for (int row = 0; row < EXTRA_ROW_COUNT; ++row) {
                auto const toggle = extraTileRect(row * 2);
                if (toggle.size.width <= 0.f) {
                    continue;
                }
                drawCurvedRect(m_extraBar, toggle, 8.f,
                    on[row] ? color4(accentColor(), 70) : panelTint(8),
                    on[row] ? color4(accentColor(), 200) : panelTint(26), 1.f);
                auto const track = extraTileRect(row * 2 + 1);
                drawCurvedRect(m_extraBar, track, 8.f, panelTint(8), panelTint(26), 1.f);
                if (EXTRA_MAX[row] <= EXTRA_MIN[row]) {
                    if (m_extraLabels[row * 2]) {
                        m_extraLabels[row * 2]->setColor(on[row] ? onSurfaceStrong() : softTextColor());
                    }
                    if (m_extraLabels[row * 2 + 1]) {
                        m_extraLabels[row * 2 + 1]->setColor(on[row] ? onSurfaceStrong() : softTextColor());
                    }
                    continue;
                }
                float const span = static_cast<float>(EXTRA_MAX[row] - EXTRA_MIN[row]);
                float const ratio = span > 0.f ? std::clamp(static_cast<float>(value[row] - EXTRA_MIN[row]) / span, 0.f, 1.f) : 0.f;
                float const left = track.getMinX() + EXTRA_TRACK_PAD;
                float const width = track.size.width - EXTRA_TRACK_PAD * 2.f;
                float const barY = track.getMinY() + 8.f;
                CCRect const rail(left, barY, width, 4.f);
                drawCurvedRect(m_extraBar, rail, 2.f, panelTint(26), panelTint(26), 1.f);
                CCRect const fill(left, barY, std::max(4.f, width * ratio), 4.f);
                drawCurvedRect(m_extraBar, fill, 2.f, color4(accentColor(), on[row] ? 230 : 130), color4(accentColor(), on[row] ? 230 : 130), 1.f);
                CCRect const knob(left + width * ratio - 5.f, barY - 3.f, 10.f, 10.f);
                drawCurvedRect(m_extraBar, knob, 5.f, color4(accentColor(), 255), color4(accentColor(), 255), 1.f);
                if (m_extraLabels[row * 2]) {
                    m_extraLabels[row * 2]->setColor(on[row] ? onSurfaceStrong() : softTextColor());
                }
                if (m_extraLabels[row * 2 + 1]) {
                    m_extraLabels[row * 2 + 1]->setColor(on[row] ? onSurfaceStrong() : softTextColor());
                }
            }
        }
        auto onOff = [es](bool flag) { return std::string(es ? (flag ? "sí" : "no") : (flag ? "on" : "off")); };
        std::string names[EXTRA_ROW_COUNT];
        names[0] = std::string(es ? "densidad de partículas: " : "particle density: ") + onOff(on[0]);
        names[1] = std::string(es ? "congelar lejanas: " : "offscreen freeze: ") + onOff(on[1]);
        names[2] = std::string(es ? "limpiar texturas: " : "texture cleaner: ") + onOff(on[2]);
        names[3] = std::string(es ? "resolución dinámica: " : "dynamic resolution: ") + onOff(on[3]);
        names[4] = std::string(es ? "límite de partículas: " : "particle budget: ") + onOff(on[4]);
        names[5] = std::string(es ? "texturas 16 bits: " : "16 bit textures: ") + onOff(on[5]);
        names[6] = std::string(es ? "modo frío: " : "cool mode: ") + onOff(on[6]);
        names[7] = std::string(es ? "buffer ligero: " : "light buffer: ") + onOff(on[7]);
        names[8] = std::string(es ? "sin partículas: " : "no particles: ") + onOff(on[8]);
        names[9] = std::string(es ? "sin estelas: " : "no trails: ") + onOff(on[9]);
        names[10] = std::string(es ? "sin fondo: " : "no background: ") + onOff(on[10]);
        std::string values[EXTRA_ROW_COUNT];
        values[8] = es ? "solo dentro del nivel" : "only inside levels";
        values[9] = es ? "oculta las estelas" : "hides motion trails";
        values[10] = es ? "oculta el fondo del nivel" : "hides the level background";
        names[11] = std::string(es ? "sin brillo: " : "no glow: ") + onOff(on[11]);
        names[12] = std::string(es ? "sin suelo: " : "no ground: ") + onOff(on[12]);
        names[13] = std::string(es ? "sin fondo medio: " : "no middleground: ") + onOff(on[13]);
        names[14] = std::string(es ? "sin efecto de muerte: " : "no death effect: ") + onOff(on[14]);
        names[15] = std::string(es ? "sin temblor: " : "no screen shake: ") + onOff(on[15]);
        names[16] = std::string(es ? "menús sin partículas: " : "no menu particles: ") + onOff(on[16]);
        names[17] = std::string(es ? "sin destellos: " : "no shine: ") + onOff(on[17]);
        names[18] = std::string(es ? "sin anillos de orbes: " : "no orb rings: ") + onOff(on[18]);
        names[19] = std::string(es ? "sin rastro de spider: " : "no spider dash: ") + onOff(on[19]);
        names[20] = std::string(es ? "sin estela de wave: " : "no wave trail: ") + onOff(on[20]);
        names[21] = std::string(es ? "sin barra de progreso: " : "no progress bar: ") + onOff(on[21]);
        names[22] = std::string(es ? "sin círculos del jugador: " : "no player circles: ") + onOff(on[22]);
        names[23] = std::string(es ? "sin círculo de escala: " : "no scale circle: ") + onOff(on[23]);
        names[24] = std::string(es ? "sin rebote de pads: " : "no bump effect: ") + onOff(on[24]);
        names[25] = std::string(es ? "sin efecto de aparición: " : "no spawn effect: ") + onOff(on[25]);
        names[26] = std::string(es ? "sin efecto de victoria: " : "no complete effect: ") + onOff(on[26]);
        names[27] = std::string(es ? "sin estela de salida wave: " : "no dart streak: ") + onOff(on[27]);
        names[28] = std::string(es ? "sin estela de desvanecer: " : "no fade streak: ") + onOff(on[28]);
        names[29] = std::string(es ? "sin carrera de spider: " : "no spider run: ") + onOff(on[29]);
        values[22] = es ? "menos círculos al cambiar" : "fewer circles on switches";
        values[23] = es ? "sin pulso de escala" : "no scale pulse";
        values[24] = es ? "sin chispas al rebotar" : "no sparks on bumps";
        values[25] = es ? "sin animación al aparecer" : "no spawn animation";
        values[26] = es ? "sin animación al ganar" : "no win animation";
        values[27] = es ? "menos dibujo en el wave" : "less wave drawing";
        values[28] = es ? "menos estelas al soltar" : "fewer streaks on release";
        values[29] = es ? "menos animación de spider" : "less spider animation";
        values[17] = es ? "menos efectos al dibujar" : "fewer effects to draw";
        values[18] = es ? "sin pulsos en orbes" : "no pulses on orbs";
        values[19] = es ? "menos dibujo del spider" : "less spider drawing";
        values[20] = es ? "menos vértices por cuadro" : "fewer vertices per frame";
        values[21] = es ? "oculta barra y porcentaje" : "hides bar and percentage";
        values[11] = es ? "se aplica al reiniciar el nivel" : "applies on level restart";
        values[12] = es ? "menos sobredibujado" : "less overdraw";
        values[13] = es ? "quita la capa intermedia" : "removes the middle layer";
        values[14] = es ? "sin tirón al morir" : "no hitch on death";
        values[15] = es ? "cámara estable" : "steady camera";
        values[16] = es ? "menús más ligeros" : "lighter menus";
        values[0] = fmt::format("{} {}%", es ? "se mantiene" : "kept", value[0]);
        values[1] = fmt::format("{} {}", es ? "distancia" : "distance", value[1]);
        values[2] = fmt::format("{} {} s", es ? "espera" : "delay", value[2]);
        values[3] = fmt::format("{} {}%", es ? "mínimo" : "floor", value[3]);
        values[4] = fmt::format("{} {}", es ? "tope" : "limit", value[4]);
        values[5] = es ? "aplica al reiniciar el juego" : "applies after a game restart";
        values[6] = fmt::format("{} {} fps", es ? "menús y pausa" : "menus and pause", value[6]);
        values[7] = es ? "color 16 bits, sin dither" : "16 bit color, no dither";
        for (int row = 0; row < EXTRA_ROW_COUNT; ++row) {
            float const width = SPAM_COL_W * 2.f + SPAM_COL_GAP - 16.f;
            spamSetText(m_extraLabels[row * 2], names[row], 0.58f, width, EXTRA_ROW_H - 8.f);
            auto const track = extraTileRect(row * 2 + 1);
            bool const shown = track.size.width > 0.f;
            for (int part = 0; part < 2; ++part) {
                if (auto* label = m_extraLabels[row * 2 + part]) {
                    label->setVisible(shown);
                }
            }
            if (!shown) {
                continue;
            }
            m_extraLabels[row * 2]->setPosition(CCPoint(extraTileRect(row * 2).getMidX(), track.getMidY()));
            if (m_extraLabels[row * 2 + 1]) {
                bool const bar = EXTRA_MAX[row] > EXTRA_MIN[row];
                m_extraLabels[row * 2 + 1]->setPosition(CCPoint(track.getMidX(), bar ? track.getMaxY() - 14.f : track.getMidY()));
            }
            spamSetText(m_extraLabels[row * 2 + 1], values[row], 0.48f, width, EXTRA_MAX[row] > EXTRA_MIN[row] ? 20.f : EXTRA_ROW_H - 8.f);
        }
        int const first = g_extraScroll + 1;
        int const last = g_extraScroll + EXTRA_VISIBLE;
        std::string const line = isMobileHost()
            ? fmt::format("{} {}-{} / {}", es ? "desliza para ver más:" : "swipe for more:", first, last, EXTRA_ROW_COUNT)
            : fmt::format("{} {}-{} / {}", es ? "usa la rueda para ver más:" : "scroll the wheel for more:", first, last, EXTRA_ROW_COUNT);
        spamSetText(m_extraInfoLabel, line, 0.44f, SPAM_INNER_W - 4.f, 22.f);
        if (m_fpsStatusLabel) {
            int count = 0;
            for (int row = 0; row < EXTRA_ROW_COUNT; ++row) {
                count += on[row] ? 1 : 0;
            }
            spamSetText(m_fpsStatusLabel, count > 0 ? fmt::format("extra {}/{}", count, EXTRA_ROW_COUNT) : std::string(es ? "extra apagado" : "extra off"), 0.58f, 300.f);
            ccColor3B const color = count > 0 ? accentColor() : faintTextColor();
            auto const current = m_fpsStatusLabel->getColor();
            if (current.r != color.r || current.g != color.g || current.b != color.b) {
                m_fpsStatusLabel->setColor(color);
            }
        }
    }

    void AfterdavOverlay::setExtraFromX(float x) {
        if (m_extraRow < 0 || m_extraRow >= EXTRA_ROW_COUNT) {
            return;
        }
        auto const track = extraTileRect(m_extraRow * 2 + 1);
        float const left = track.getMinX() + EXTRA_TRACK_PAD;
        float const width = track.size.width - EXTRA_TRACK_PAD * 2.f;
        float const ratio = std::clamp((x - left) / std::max(1.f, width), 0.f, 1.f);
        int const low = EXTRA_MIN[m_extraRow];
        int const high = EXTRA_MAX[m_extraRow];
        int const step = EXTRA_STEP[m_extraRow];
        if (high <= low) {
            return;
        }
        int raw = low + static_cast<int>(std::lround(ratio * static_cast<float>(high - low)));
        raw = low + ((raw - low + step / 2) / step) * step;
        raw = std::clamp(raw, low, high);
        if (raw != extraRowValue(m_extraRow)) {
            extraRowSet(m_extraRow, raw);
            refreshExtra();
        }
    }

    void AfterdavOverlay::refreshBoost() {
        if (!m_boostBar || !m_boostPane) {
            return;
        }
        bool const es = uiSpanish();
        bool const extrap = fps::extrapolation();
        int const ratio = fps::extrapolationRatio();
        bool const extrapAuto = fps::extrapolationAuto();
        bool const dyn = fps::dynamicResolution();
        int const floorValue = fps::dynamicFloor();
        bool const budget = turbo::budgetOn();
        int const limit = turbo::budgetLimit();
        bool const lite = turbo::liteOn();
        bool const liteNow = turbo::liteActive();
        bool const unlockOn = afterdav::unlock::on();
        int const cap = afterdav::unlock::cap();

        bool const enabled[BOOST_TILE_COUNT] = { extrap, extrap, extrap && extrapAuto, dyn, dyn, dyn, budget, budget, budget, lite, lite, unlockOn };
        bool const master[BOOST_TILE_COUNT] = { true, false, false, true, false, false, true, false, false, true, false, true };
        std::string signature = fmt::format("{}|{}|{}|{}|{}|{}|{}|{}|{}|{}|{}|{}|{}|{}", m_capOpen, m_capArmed, cap, unlockOn, es, extrap, ratio, extrapAuto, dyn, floorValue, budget, limit, lite, liteNow);
        bool const redraw = signature != m_boostSignature;
        if (redraw) {
            m_boostSignature = signature;
            glass::clear(m_boostBar);
            for (int index = 0; index < BOOST_TILE_COUNT; ++index) {
                if (m_boostLabels[index]) {
                    m_boostLabels[index]->setVisible(index < BOOST_CAP_FIRST || m_capOpen);
                }
                if (index >= BOOST_CAP_FIRST && !m_capOpen) {
                    continue;
                }
                bool const info = BOOST_INFO[index];
                bool const on = index >= BOOST_CAP_FIRST ? CAP_VALUES[index - BOOST_CAP_FIRST] == cap
                    : (index == BOOST_GEAR ? m_capOpen : enabled[index]);
                ccColor4F fill = panelTint(8);
                ccColor4F edge = panelTint(26);
                if (info) {
                    fill = panelTint(4);
                    edge = panelTint(14);
                }
                else if (master[index]) {
                    fill = on ? color4(accentColor(), 70) : panelTint(8);
                    edge = on ? color4(accentColor(), 200) : panelTint(26);
                }
                else {
                    fill = on ? color4(accentColor(), 40) : panelTint(8);
                    edge = on ? color4(accentColor(), 130) : panelTint(26);
                }
                drawCurvedRect(m_boostBar, boostTileRect(index), 8.f, fill, edge, 1.f);
                if (m_boostLabels[index]) {
                    m_boostLabels[index]->setColor(info ? faintTextColor() : (on || master[index] ? onSurfaceStrong() : softTextColor()));
                }
                if (index == BOOST_GEAR) {
                    CCRect const tile = boostTileRect(index);
                    CCPoint const center = CCPoint(tile.getMidX(), tile.getMidY());
                    for (int tooth = 0; tooth < 8; ++tooth) {
                        float const angle = static_cast<float>(tooth) * 0.7853982f;
                        drawCurvedRect(m_boostBar, CCRect(center.x + std::cos(angle) * 9.f - 3.f, center.y + std::sin(angle) * 9.f - 3.f, 6.f, 6.f),
                            2.f, color4(accentColor(), 255), color4(accentColor(), 255), 0.5f);
                    }
                    drawCurvedRect(m_boostBar, CCRect(center.x - 9.f, center.y - 9.f, 18.f, 18.f), 9.f, color4(accentColor(), 255), color4(accentColor(), 255), 0.5f);
                    drawCurvedRect(m_boostBar, CCRect(center.x - 4.f, center.y - 4.f, 8.f, 8.f), 4.f, panelTint(255), panelTint(255), 0.5f);
                }
            }
        }

        auto onOff = [es](bool value) { return std::string(es ? (value ? "sí" : "no") : (value ? "on" : "off")); };
        std::string texts[BOOST_TILE_COUNT];
        texts[0] = std::string(es ? "extrapolación de frames: " : "frame extrapolation: ") + onOff(extrap);
        texts[1] = fmt::format("{}: {}x", es ? "ratio" : "ratio", ratio);
        texts[2] = std::string("auto: ") + onOff(extrapAuto);
        texts[3] = std::string(es ? "resolución dinámica: " : "dynamic resolution: ") + onOff(dyn);
        texts[4] = fmt::format("{}: {}%", es ? "mínimo" : "floor", floorValue);
        texts[5] = dyn ? fmt::format("{} {}%", es ? "ahora" : "now", fps::dynamicPercent()) : std::string("-");
        texts[6] = std::string(es ? "límite de partículas: " : "particle budget: ") + onOff(budget);
        texts[7] = fmt::format("{}: {}", es ? "tope" : "limit", limit);
        texts[8] = budget ? fmt::format("{} {} / {} {}", es ? "dibujadas" : "drawn", turbo::budgetDrawn(), es ? "omitidas" : "skipped", turbo::budgetSkipped()) : std::string("-");
        texts[9] = std::string("auto lite: ") + onOff(lite);
        if (!lite) {
            texts[10] = "-";
        }
        else {
            texts[10] = liteNow ? std::string(es ? "lite activo: efectos ocultos" : "lite active: effects hidden")
                                : std::string(es ? "lite en espera: el juego va fluido" : "lite waiting: the game is smooth");
        }
        texts[11] = std::string(es ? "desbloquear fps: " : "unlock fps: ") + onOff(unlockOn);
        texts[BOOST_GEAR] = " ";
        for (int option = 0; option < 7; ++option) {
            int const value = CAP_VALUES[option];
            texts[BOOST_CAP_FIRST + option] = value > 0 ? fmt::format("{}", value)
                : (value == 0 ? std::string(es ? "sin límite" : "no limit") : std::string(es ? "agresivo" : "extreme"));
        }
        for (int index = 0; index < BOOST_TILE_COUNT; ++index) {
            spamSetText(m_boostLabels[index], texts[index], 0.52f, boostTileRect(index).size.width - 12.f);
        }

        std::string line1;
        if (extrap) {
            int const share = fps::extrapolationShare();
            line1 = es ? fmt::format("extrapolación activa: {}% de los frames se predicen con el movimiento de la cámara", share)
                       : fmt::format("extrapolation is on: {}% of the frames are predicted from the camera movement", share);
        }
        else {
            line1 = es ? "extrapolación apagada: actívala para que algunos frames reusen el anterior con la cámara movida"
                       : "extrapolation is off: turn it on so some frames reuse the last one moved with the camera";
        }
        int const fpsNow = turbo::fpsNow();
        std::string line2 = es ? fmt::format("el juego va a {} fps. la resolución dinámica y auto lite reaccionan cuando baja del límite", fpsNow)
                               : fmt::format("the game runs at {} fps. dynamic resolution and auto lite react when it drops below its limit", fpsNow);
        std::string const line3 = es ? "nada de esto toca la lógica del juego ni el trail del wave. cada módulo funciona solo"
                                     : "none of this touches the game logic or the wave trail. every module works alone";
        std::string warning = line3;
        if (m_capOpen) {
            line1 = es ? "locker de fps (10 a 99999):" : "fps locker (10 to 99999):";
            line2 = es ? fmt::format("elige el máximo de fps o escribe el tuyo. ahora: {}", cap > 0 ? fmt::format("{}", cap) : std::string(cap == 0 ? "sin límite" : "agresivo"))
                       : fmt::format("choose the frame limit or type your own. now: {}", cap > 0 ? fmt::format("{}", cap) : std::string(cap == 0 ? "no limit" : "extreme"));
            warning = m_capArmed
                ? std::string(es ? "cuidado: puede calentar el equipo. toca agresivo otra vez" : "warning: your device may heat up. tap extreme again")
                : (cap == afterdav::unlock::CAP_AGGRESSIVE
                    ? std::string(es ? "modo agresivo: puede calentar el equipo y gastar batería" : "extreme mode: it may heat your device and drain battery")
                    : std::string(es ? "agresivo fuerza el máximo posible" : "extreme forces the highest possible rate"));
        }
        spamSetText(m_boostInfoLabels[0], m_capOpen ? std::string() : std::string(line1), 0.44f, SPAM_INNER_W - 4.f);
        spamSetText(m_boostInfoLabels[1], line2, 0.44f, SPAM_INNER_W - 4.f);
        spamSetText(m_boostInfoLabels[2], warning, 0.44f, SPAM_INNER_W - 4.f);

        if (m_fpsStatusLabel) {
            int const count = (extrap ? 1 : 0) + (dyn ? 1 : 0) + (budget ? 1 : 0) + (lite ? 1 : 0) + (unlockOn ? 1 : 0);
            std::string const text = count > 0 ? fmt::format("boost {}/5", count) : std::string(es ? "boost apagado" : "boost off");
            spamSetText(m_fpsStatusLabel, text, 0.58f, 300.f);
            ccColor3B const color = count > 0 ? accentColor() : faintTextColor();
            auto const current = m_fpsStatusLabel->getColor();
            if (current.r != color.r || current.g != color.g || current.b != color.b) {
                m_fpsStatusLabel->setColor(color);
            }
        }
    }

    void AfterdavOverlay::refresh() {
        if (!m_deck) {
            return;
        }
        refreshSpam();
        refreshPath();
        refreshFps();
        if (m_mini) {
            m_mini->refresh();
        }

        ccColor3B live = state.isEnabled ? accentColor() : warningColor();

        if (m_stageIndexLabel) {
            locSet(m_stageIndexLabel, fmt::format("{:02}/{:02}", state.stageIndex + 1, stageTotalCount()).c_str());
            m_stageIndexLabel->setColor(live);
        }
        if (m_stageNameLabel) {
            locSet(m_stageNameLabel, stageTitleAt(state.stageIndex).c_str());
            m_stageNameLabel->setColor(state.isEnabled ? onSurfaceStrong() : warningColor());
        }
        if (m_stageDescriptionLabel) {
            auto description = state.isEnabled
                ? fmt::format("{} ticks all  /  {} ticks wave", state.ticksAllModes, state.ticksWaveMode)
                : std::string("raw input / stage disabled");
            locSet(m_stageDescriptionLabel, description.c_str());
            m_stageDescriptionLabel->setColor(state.isEnabled ? softTextColor() : warningColor());
        }

        if (m_statusLabel) {
            locSet(m_statusLabel, state.isEnabled ? "buffer on" : "buffer off");
            m_statusLabel->setColor(state.isEnabled ? (lightSurface() ? softTextColor() : secondaryColor()) : warningColor());

            float labelWidth = m_statusLabel->getContentSize().width * m_statusLabel->getScale();
            float pillWidth = labelWidth + 36.f;
            float pillX = HELP_X - 12.f - pillWidth;
            float centerY = HEADER_Y;
            m_statusLabel->setPosition(CCPoint(pillX + 24.f, centerY));

            if (m_statusBeacon) {
                glass::clear(m_statusBeacon);
                drawCurvedRect(
                    m_statusBeacon,
                    CCRect(pillX, centerY - STATUS_HEIGHT * 0.5f, pillWidth, STATUS_HEIGHT),
                    7.f,
                    panelTint(8),
                    panelTint(20),
                    1.f
                );
                m_statusBeacon->drawCircle(CCPoint(pillX + 13.f, centerY), 6.f, color4(live, 34), 0.f, color4(0, 0, 0, 0), 18);
                m_statusBeacon->drawCircle(CCPoint(pillX + 13.f, centerY), 3.4f, color4(live, 255), 0.f, color4(0, 0, 0, 0), 16);
            }
        }

        if (m_stageTrack) {
            glass::clear(m_stageTrack);
            drawCurvedRect(
                m_stageTrack,
                CCRect(STAGE_TRACK_X, STAGE_TRACK_Y, STAGE_TRACK_WIDTH, STAGE_TRACK_HEIGHT),
                8.f,
                panelTint(7),
                panelTint(14),
                1.f
            );

            bool selectedAvailable = stageEnabledAt(state.stageIndex);
            ccColor3B selectedTint = selectedAvailable ? accentColor() : warningColor();
            drawCurvedRect(
                m_stageTrack,
                stageCellRect(state.stageIndex),
                6.f,
                color4(selectedTint, 48),
                color4(selectedTint, 150),
                1.f
            );

            for (int index = 0; index < stageTotalCount(); ++index) {
                auto* nameLabel = m_stageNameLabels[index];
                if (!nameLabel) {
                    continue;
                }
                bool isSelected = index == state.stageIndex;
                bool isAvailable = stageEnabledAt(index);
                nameLabel->setColor(isSelected ? onSurfaceStrong() : (isAvailable ? softTextColor() : warningColor()));
                nameLabel->setOpacity(isSelected ? 255 : 205);
            }

            auto* customStage = customStageFor(state.stageIndex);
            bool const isCustomSelected = customStage != nullptr;
            bool const showStageTab = m_activeTab == 1;

            int shownAll = state.isEnabled ? state.ticksAllModes : 0;
            int shownWave = state.isEnabled ? state.ticksWaveMode : 0;
            int barMax = isCustomSelected ? CUSTOM_TICKS_MAX : std::max({ 40, shownAll, shownWave });

            float const barHeight = 8.f;
            m_barTarget[0] = static_cast<float>(shownAll);
            m_barTarget[1] = static_cast<float>(shownWave);
            for (int barIndex = 0; barIndex < 2; ++barIndex) {
                if (m_barShown[barIndex] < 0.f || m_draggingSlider || !m_isOpen) {
                    m_barShown[barIndex] = m_barTarget[barIndex];
                }
            }
            auto drawBar = [&](int barIndex, float y, ccColor3B tint) {
                float const ticks = m_barShown[barIndex];
                drawCurvedRect(
                    m_stageTrack,
                    CCRect(STAGE_BAR_X, y - barHeight * 0.5f, STAGE_BAR_WIDTH, barHeight),
                    3.5f,
                    color4(0, 0, 0, 70),
                    panelTint(22),
                    1.f
                );
                if (ticks > 0.5f) {
                    float ratio = std::clamp(ticks / static_cast<float>(barMax), 0.03f, 1.f);
                    if (isCustomSelected) {
                        ratio = std::clamp(
                            (ticks - static_cast<float>(CUSTOM_TICKS_MIN)) / static_cast<float>(CUSTOM_TICKS_MAX - CUSTOM_TICKS_MIN),
                            0.f, 1.f
                        );
                    }
                    float fillWidth = std::max(8.f, STAGE_BAR_WIDTH * ratio);
                    drawCurvedRect(
                        m_stageTrack,
                        CCRect(STAGE_BAR_X - 1.5f, y - barHeight * 0.5f - 2.5f, fillWidth + 3.f, barHeight + 5.f),
                        5.f,
                        color4(tint, 38),
                        color4(0, 0, 0, 0),
                        0.f
                    );
                    drawCurvedRect(
                        m_stageTrack,
                        CCRect(STAGE_BAR_X, y - barHeight * 0.5f, fillWidth, barHeight),
                        3.5f,
                        color4(tint, 255),
                        color4(tint, 255),
                        1.f
                    );
                    if (fillWidth > 10.f) {
                        drawCurvedRect(
                            m_stageTrack,
                            CCRect(STAGE_BAR_X + 3.f, y - 1.25f, fillWidth - 6.f, 2.5f),
                            1.2f,
                            color4(255, 255, 255, 120),
                            color4(0, 0, 0, 0),
                            0.f
                        );
                    }
                    if (isCustomSelected) {
                        float knobX = STAGE_BAR_X + STAGE_BAR_WIDTH * ratio;
                        drawCurvedRect(
                            m_stageTrack,
                            CCRect(knobX - 5.f, y - 11.f, 10.f, 22.f),
                            4.f,
                            color4(tint, 55),
                            color4(0, 0, 0, 0),
                            0.f
                        );
                        drawCurvedRect(
                            m_stageTrack,
                            CCRect(knobX - 3.f, y - 9.f, 6.f, 18.f),
                            2.8f,
                            color4(235, 255, 250, 255),
                            color4(tint, 255),
                            1.f
                        );
                    }
                }
            };
            drawBar(0, STAGE_TIMING_ALL_Y, live);
            drawBar(1, STAGE_TIMING_WAVE_Y, live);

            for (int row = 0; row < 2; ++row) {
                drawCurvedRect(
                    m_stageTrack,
                    tickValueRect(row),
                    6.f,
                    panelTint(8),
                    panelTint(24),
                    1.f
                );
                if (m_tickValueLabels[row]) {
                    int ticks = row == 0 ? shownAll : shownWave;
                    m_tickValueLabels[row]->setScale(0.62f * getUIFontScale());
                    locSet(m_tickValueLabels[row], state.isEnabled ? fmt::format("{}t", ticks).c_str() : "off");
                    m_tickValueLabels[row]->setColor(state.isEnabled ? onSurfaceStrong() : warningColor());
                    fitLabelToWidth(m_tickValueLabels[row], TICK_VALUE_W - 10.f);
                    m_tickValueLabels[row]->setVisible(showStageTab && !isCustomSelected);
                }
                if (auto* tickInput = m_tickInputs[row]) {
                    bool inputShown = showStageTab && isCustomSelected;
                    tickInput->setVisible(inputShown);
                    if (inputShown && row != m_editingRow) {
                        auto wanted = fmt::format("{}", row == 0 ? customStage->ticksAll : customStage->ticksWave);
                        if (tickInput->getString() != wanted) {
                            m_suppressTickInput = true;
                            locSet(tickInput, wanted);
                            m_suppressTickInput = false;
                        }
                    }
                    if (!inputShown && m_editingRow == row) {
                        endTickEdit();
                    }
                }
            }

            for (int row = 0; row < 2; ++row) {
                int ticks = isCustomSelected ? (row == 0 ? customStage->ticksAll : customStage->ticksWave) : 0;
                for (int which = 0; which < 4; ++which) {
                    auto* glyph = m_tickBtnLabels[row * 4 + which];
                    if (glyph) {
                        glyph->setVisible(showStageTab && isCustomSelected);
                    }
                    if (!isCustomSelected) {
                        continue;
                    }
                    bool atLimit = (which < 2) ? ticks <= CUSTOM_TICKS_MIN : ticks >= CUSTOM_TICKS_MAX;
                    drawCurvedRect(
                        m_stageTrack,
                        tickButtonRect(row, which),
                        6.f,
                        color4(accentColor(), atLimit ? 8 : 30),
                        color4(accentColor(), atLimit ? 40 : 95),
                        1.f
                    );
                    if (glyph) {
                        glyph->setOpacity(atLimit ? 90 : 255);
                    }
                }
            }

            {
                ccColor3B const orbTint = live;
                bool const orbSwitchOn = state.orbBufferEnabled;
                float const orbLive = state.isEnabled ? 1.f : 0.45f;
                auto orbAlpha = [&](int value) { return static_cast<int>(static_cast<float>(value) * orbLive); };
                int const orbTicks = state.orbBufferTicks;
                bool const orbLocked = orbBufferLocked();

                m_barTarget[2] = static_cast<float>(orbTicks);
                if (m_barShown[2] < 0.f || m_draggingSlider || !m_isOpen) {
                    m_barShown[2] = m_barTarget[2];
                }

                drawCurvedRect(
                    m_stageTrack,
                    orbCardRect(),
                    10.f,
                    panelTint(8),
                    panelTint(24),
                    1.f
                );

                drawYesNo(m_stageTrack, STAGE_TIMING_ORB_Y, orbSwitchOn, orbTint);
                for (int cell = 0; cell < 2; ++cell) {
                    if (auto* label = cell == 0 ? m_orbSwitchLabel : m_orbNoLabel) {
                        label->setVisible(showStageTab);
                        label->setString(cell == 0 ? tr2("YES", "S\u00cd").c_str() : "NO");
                        label->setColor(yesNoInk((cell == 0) == orbSwitchOn));
                    }
                }
                if (m_orbNameLabel) {
                    m_orbNameLabel->setColor(orbSwitchOn ? orbTint : softTextColor());
                    m_orbNameLabel->setOpacity(static_cast<GLubyte>(orbSwitchOn ? 255 : 210));
                }

                float const orbBarHeight = 8.f;
                float const orbY = STAGE_TIMING_ORB_Y;
                drawCurvedRect(
                    m_stageTrack,
                    CCRect(STAGE_BAR_X, orbY - orbBarHeight * 0.5f, STAGE_BAR_WIDTH, orbBarHeight),
                    3.5f,
                    color4(0, 0, 0, 70),
                    panelTint(22),
                    1.f
                );
                float const orbRatio = std::clamp(m_barShown[2] / static_cast<float>(orbLocked ? std::max(40, orbTicks) : ORB_BUFFER_MAX), 0.f, 1.f);
                float const orbFill = std::max(6.f, STAGE_BAR_WIDTH * orbRatio);
                int const fillAlpha = orbSwitchOn ? 255 : 150;
                drawCurvedRect(
                    m_stageTrack,
                    CCRect(STAGE_BAR_X - 1.5f, orbY - orbBarHeight * 0.5f - 2.5f, orbFill + 3.f, orbBarHeight + 5.f),
                    5.f,
                    color4(orbTint, orbAlpha(38)),
                    color4(0, 0, 0, 0),
                    0.f
                );
                drawCurvedRect(
                    m_stageTrack,
                    CCRect(STAGE_BAR_X, orbY - orbBarHeight * 0.5f, orbFill, orbBarHeight),
                    3.5f,
                    color4(orbTint, orbAlpha(fillAlpha)),
                    color4(orbTint, orbAlpha(fillAlpha)),
                    1.f
                );
                if (orbFill > 10.f) {
                    drawCurvedRect(
                        m_stageTrack,
                        CCRect(STAGE_BAR_X + 3.f, orbY - 1.25f, orbFill - 6.f, 2.5f),
                        1.2f,
                        color4(255, 255, 255, orbAlpha(120)),
                        color4(0, 0, 0, 0),
                        0.f
                    );
                }
                if (!orbLocked) {
                    float const orbKnobX = STAGE_BAR_X + STAGE_BAR_WIDTH * orbRatio;
                    drawCurvedRect(
                        m_stageTrack,
                        CCRect(orbKnobX - 5.f, orbY - 11.f, 10.f, 22.f),
                        4.f,
                        color4(orbTint, orbAlpha(55)),
                        color4(0, 0, 0, 0),
                        0.f
                    );
                    drawCurvedRect(
                        m_stageTrack,
                        CCRect(orbKnobX - 3.f, orbY - 9.f, 6.f, 18.f),
                        2.8f,
                        color4(235, 255, 250, orbAlpha(255)),
                        color4(orbTint, orbAlpha(255)),
                        1.f
                    );
                }

                drawCurvedRect(
                    m_stageTrack,
                    tickValueRect(2),
                    6.f,
                    panelTint(8),
                    orbLocked ? panelTint(24) : color4(orbTint, orbAlpha(orbSwitchOn ? 150 : 60)),
                    1.f
                );
                if (m_tickValueLabels[2]) {
                    m_tickValueLabels[2]->setScale(0.62f * getUIFontScale());
                    locSet(m_tickValueLabels[2], state.isEnabled ? fmt::format("{}t", orbTicks).c_str() : "off");
                    m_tickValueLabels[2]->setColor(state.isEnabled ? onSurfaceStrong() : warningColor());
                    fitLabelToWidth(m_tickValueLabels[2], TICK_VALUE_W - 10.f);
                    m_tickValueLabels[2]->setVisible(showStageTab && orbLocked);
                }
                if (auto* orbInput = m_tickInputs[2]) {
                    orbInput->setVisible(showStageTab && !orbLocked);
                    if (showStageTab && !orbLocked && m_editingRow != 2) {
                        auto wanted = fmt::format("{}", orbTicks);
                        if (orbInput->getString() != wanted) {
                            m_suppressTickInput = true;
                            locSet(orbInput, wanted);
                            m_suppressTickInput = false;
                        }
                    }
                    if ((!showStageTab || orbLocked) && m_editingRow == 2) {
                        endTickEdit();
                    }
                }
                for (int which = 0; which < 4; ++which) {
                    if (orbLocked) {
                        if (auto* glyph = m_tickBtnLabels[8 + which]) {
                            glyph->setVisible(false);
                        }
                        continue;
                    }
                    bool const atLimit = (which < 2) ? orbTicks <= 0 : orbTicks >= ORB_BUFFER_MAX;
                    drawCurvedRect(
                        m_stageTrack,
                        tickButtonRect(2, which),
                        6.f,
                        color4(orbTint, orbAlpha(atLimit ? 8 : (orbSwitchOn ? 44 : 20))),
                        color4(orbTint, orbAlpha(atLimit ? 40 : (orbSwitchOn ? 160 : 75))),
                        1.f
                    );
                    if (auto* glyph = m_tickBtnLabels[8 + which]) {
                        glyph->setVisible(showStageTab);
                        glyph->setColor(orbTint);
                        glyph->setOpacity(static_cast<GLubyte>(atLimit ? 90 : (orbSwitchOn ? 255 : 170)));
                    }
                }
            }

            auto const& dht = dhtConfig();
            if (showStageTab) {
                drawCurvedRect(m_stageTrack, dhtCardRect(), 10.f, panelTint(8), panelTint(24), 1.f);
                drawYesNo(m_stageTrack, STAGE_TIMING_DHT_Y, dht.enabled, accentColor());
                for (int stage = 0; stage < DHT_STAGE_COUNT; ++stage) {
                    bool const selected = stage == dht.stage;
                    int const alpha = dht.enabled ? 235 : 80;
                    drawCurvedRect(m_stageTrack, dhtStageRect(stage), 7.f,
                        selected ? color4(accentColor(), alpha) : panelTint(10),
                        selected ? color4(accentColor(), 255) : panelTint(30), 1.f);
                }
            }
            for (int index = 0; index < 3 + DHT_STAGE_COUNT; ++index) {
                auto* label = m_dhtLabels[index];
                if (!label) {
                    continue;
                }
                label->setVisible(showStageTab);
                if (!showStageTab) {
                    continue;
                }
                std::string text;
                float width = 92.f;
                if (index == 0) {
                    int const horizon = dht.profile().horizon;
                    text = horizon > 0 ? fmt::format("hazard {}t", horizon) : std::string("hazard raw");
                    label->setColor(dht.active() ? accentColor() : softTextColor());
                }
                else if (index < 3) {
                    text = index == 1 ? tr2("YES", "S\u00cd") : std::string("NO");
                    width = 40.f;
                    label->setColor(yesNoInk((index == 1) == dht.enabled));
                }
                else {
                    text = DHT_STAGES[index - 3].name;
                    width = dhtStageRect(index - 3).size.width - 6.f;
                    label->setColor(index - 3 == dht.stage && dht.enabled ? yesNoInk(true) : softTextColor());
                }
                label->setString(text.c_str());
                label->setScale((index == 0 ? 0.52f : 0.42f) * getUIFontScale());
                fitLabelToWidth(label, width);
            }

            bool canAddCustom = stageTotalCount() - STAGE_TABLE_SIZE < CUSTOM_STAGE_LIMIT;
            drawCurvedRect(
                m_stageTrack,
                customAddRect(),
                6.f,
                color4(accentColor(), canAddCustom ? 30 : 8),
                color4(accentColor(), canAddCustom ? 95 : 40),
                1.f
            );
            if (m_customAddLabel) {
                m_customAddLabel->setOpacity(canAddCustom ? 255 : 90);
                m_customAddLabel->setVisible(showStageTab);
            }
            drawCurvedRect(
                m_stageTrack,
                configsRect(),
                6.f,
                color4(accentColor(), 30),
                color4(accentColor(), 95),
                1.f
            );
            if (m_configsLabel) {
                m_configsLabel->setVisible(showStageTab);
            }
            if (isCustomSelected) {
                drawCurvedRect(
                    m_stageTrack,
                    customRemoveRect(),
                    6.f,
                    color4(warningColor(), 26),
                    color4(warningColor(), 95),
                    1.f
                );
            }
            if (m_customRemoveLabel) {
                m_customRemoveLabel->setVisible(showStageTab && isCustomSelected);
            }
            if (showStageTab && !isMobileHost()) {
                drawCurvedRect(
                    m_stageTrack,
                    stageKeyRect(),
                    6.f,
                    color4(accentColor(), g_stageKeyCapture ? 52 : 16),
                    color4(accentColor(), g_stageKeyCapture ? 190 : 90),
                    1.f
                );
            }
            if (m_stageKeyLabel) {
                m_stageKeyLabel->setVisible(showStageTab && !isMobileHost());
                m_stageKeyLabel->setScale(0.58f * getUIFontScale());
                locSet(m_stageKeyLabel, fmt::format("key {}", stageKeyText(state.stageIndex)).c_str());
                fitLabelToWidth(m_stageKeyLabel, stageKeyRect().size.width - 16.f);
            }

            if (m_stageTimingLabels[2]) {
                bool const overSafeTicks = (isCustomSelected
                    && (customStage->ticksAll > CUSTOM_TICKS_SAFE || customStage->ticksWave > CUSTOM_TICKS_SAFE))
                    || (state.orbBufferEnabled && state.orbBufferTicks > CUSTOM_TICKS_SAFE);
                m_stageTimingLabels[2]->setColor(overSafeTicks ? warningColor() : faintTextColor());
                if (g_stageKeyCapture) {
                    m_stageTimingLabels[2]->setColor(accentColor());
                    locSet(m_stageTimingLabels[2], "waiting for key press...  esc cancels, backspace clears");
                }
                else if (!state.isEnabled) {
                    locSet(m_stageTimingLabels[2], "raw input, nothing is buffered");
                }
                else if (overSafeTicks) {
                    locSet(m_stageTimingLabels[2], fmt::format("warning: over {} ticks may lag or work worse than {}", CUSTOM_TICKS_SAFE, CUSTOM_TICKS_SAFE).c_str());
                }
                else if (isCustomSelected) {
                    locSet(m_stageTimingLabels[2], fmt::format("tune each delay with -5 / -1 / +1 / +5, up to {} ticks", CUSTOM_TICKS_MAX).c_str());
                }
                else if (canAddCustom) {
                    locSet(m_stageTimingLabels[2], "tap + custom to make an editable copy of this stage");
                }
                else {
                    locSet(m_stageTimingLabels[2], "custom stage limit reached");
                }
                m_stageTimingLabels[2]->setScale(0.60f * getUIFontScale());
                float const hintRight = CONTENT_RIGHT - 22.f - ADVANTAGE_LABEL_WIDTH - 10.f;
                fitLabelToWidth(m_stageTimingLabels[2], hintRight - (LOG_X + 22.f));
            }

            if (m_stageTimingLabels[3]) {
                int const gainTicks = advantageDisplayTicks();
                bool const gainOver = gainTicks > CUSTOM_TICKS_SAFE;
                m_stageTimingLabels[3]->setVisible(showStageTab);
                m_stageTimingLabels[3]->setColor(gainOver ? warningColor() : live);
                m_stageTimingLabels[3]->setScale(0.72f * getUIFontScale());
                locSet(m_stageTimingLabels[3], fmt::format("{} {:.2f}s", tr2("advantage", "ventaja"), static_cast<double>(gainTicks) / ADVANTAGE_TICKS_PER_SECOND));
                fitLabelToWidth(m_stageTimingLabels[3], ADVANTAGE_LABEL_WIDTH);
            }
        }

        if (m_stageTimingLabels[0]) {
            m_stageTimingLabels[0]->setColor(state.isEnabled ? softTextColor() : warningColor());
        }
        if (m_stageTimingLabels[1]) {
            m_stageTimingLabels[1]->setColor(state.isEnabled ? softTextColor() : warningColor());
        }

        auto logs = recentLogSnapshot();
        if (logs.size() != m_logLastCount) {
            float const delta = static_cast<float>(logs.size()) - static_cast<float>(m_logLastCount);
            if (m_logScroll > 0.f) {
                m_logScroll = std::max(0.f, m_logScroll + delta);
            }
            if (m_logViewScroll > 0.f) {
                m_logViewScroll = std::max(0.f, m_logViewScroll + delta);
            }
            m_logLastCount = logs.size();
        }
        int const logTotal = static_cast<int>(logs.size());
        int const paneMax = std::max(0, logTotal - LOG_LINE_COUNT);
        m_logScroll = std::clamp(m_logScroll, 0.f, static_cast<float>(paneMax));
        int const paneScroll = static_cast<int>(std::lround(m_logScroll));
        int const viewMax = std::max(0, logTotal - LOG_VIEW_LINE_COUNT);
        m_logViewScroll = std::clamp(m_logViewScroll, 0.f, static_cast<float>(viewMax));
        int const viewScroll = static_cast<int>(std::lround(m_logViewScroll));

        if (m_activityCountLabel) {
            m_activityCountLabel->setScale(0.62f * getUIFontScale());
            auto entryWord = logs.size() == 1 ? "event" : "events";
            std::string countText = fmt::format("/ {} {}", logs.size(), entryWord);
            if (paneScroll > 0) {
                countText += fmt::format(" - back {}", paneScroll);
            }
            locSet(m_activityCountLabel, countText.c_str());
            float natural = m_activityCountLabel->getContentSize().width * m_activityCountLabel->getScale();
            float right = m_activityCountLabel->getPositionX() + natural;
            float const limit = SAFE_MODE_X - 12.f;
            if (right > limit && natural > 0.f) {
                float available = limit - m_activityCountLabel->getPositionX();
                if (available > 8.f) {
                    m_activityCountLabel->setScale(m_activityCountLabel->getScale() * available / natural);
                }
            }
        }

        if (m_logHighlight) {
            glass::clear(m_logHighlight);
            if (!logs.empty() && paneScroll == 0) {
                float latestY = LOG_LINE_START_Y - static_cast<float>(LOG_LINE_COUNT - 1) * LOG_LINE_STEP;
                drawCurvedRect(
                    m_logHighlight,
                    CCRect(LOG_X + 8.f, latestY - 10.f, LOG_WIDTH - 16.f, 20.f),
                    4.f,
                    color4(accentColor(), 16),
                    color4(0, 0, 0, 0),
                    0.f
                );
            }
            drawLogScrollbar(
                m_logHighlight,
                CCRect(LOG_X + LOG_WIDTH - 15.f, LOG_PANE_BOTTOM + 2.f, 3.f, LOG_PANE_TOP - LOG_PANE_BOTTOM - 4.f),
                logTotal,
                LOG_LINE_COUNT,
                m_logScroll
            );
        }

        renderLogRows(m_activityLines, LOG_LINE_COUNT, logs, paneScroll, LOG_WIDTH - 130.f, 0.96f * getUIFontScale(), true);
        if (logs.empty() && m_activityLines[0]) {
            auto* line = m_activityLines[0];
            fitLogLine(line, "> no activity yet / inputs will appear here", LOG_WIDTH - 130.f);
            line->setColor(faintTextColor());
        }

        if (m_logLayer) {
            renderLogRows(m_logViewLines, LOG_VIEW_LINE_COUNT, logs, viewScroll, LOG_VIEW_CARD_WIDTH - 70.f, LOG_VIEW_LINE_SCALE * getUIFontScale(), true);
            if (logs.empty() && m_logViewLines[0]) {
                auto* line = m_logViewLines[0];
                fitLogLine(line, "> no activity yet / inputs will appear here", LOG_VIEW_CARD_WIDTH - 70.f);
                line->setColor(faintTextColor());
            }
            if (m_logViewCountLabel) {
                auto entryWord = logs.size() == 1 ? "event" : "events";
                std::string countText = fmt::format("{} {}", logs.size(), entryWord);
                if (viewScroll > 0) {
                    countText += fmt::format(" - back {}", viewScroll);
                }
                locSet(m_logViewCountLabel, countText.c_str());
            }
            if (m_logViewBar) {
                glass::clear(m_logViewBar);
                drawLogScrollbar(
                    m_logViewBar,
                    CCRect(LOG_VIEW_CARD_WIDTH - 20.f, 20.f, 3.f, LOG_VIEW_CARD_HEIGHT - 100.f),
                    logTotal,
                    LOG_VIEW_LINE_COUNT,
                    m_logViewScroll
                );
            }
        }

        bool const glowOn = getUIGlow();
        bool const glassOn = getUIGlass();
        bool const potatoOn = potatoMode();
        if (m_settingsValueLabels[0]) {
            locSet(m_settingsValueLabels[0], glowOn ? "on" : "off");
            m_settingsValueLabels[0]->setColor(glowOn ? accentColor() : faintTextColor());
        }
        if (m_settingsValueLabels[1]) {
            locSet(m_settingsValueLabels[1], fmt::format("{}%", std::lround(getUIPanelScale() * 100.f)).c_str());
            m_settingsValueLabels[1]->setColor(onSurfaceStrong());
        }
        if (m_settingsValueLabels[2]) {
            locSet(m_settingsValueLabels[2], fmt::format("{}%", std::lround(std::clamp(
                static_cast<float>(Mod::get()->getSettingValue<double>("ui-font-scale")), FONT_SCALE_MIN, FONT_SCALE_MAX) * 100.f)).c_str());
            m_settingsValueLabels[2]->setColor(onSurfaceStrong());
        }
        if (m_settingsValueLabels[3]) {
            locSet(m_settingsValueLabels[3], potatoOn ? "potato" : (glassOn ? "glass" : "classic"));
            m_settingsValueLabels[3]->setColor((potatoOn || glassOn) ? accentColor() : faintTextColor());
        }
        if (m_themeValueLabel) {
            ccColor3B const primary = getUIPrimaryColor();
            char const* themeName = "";
            for (int index = 0; index < THEME_COUNT; ++index) {
                ccColor3B const candidate = hexColor(THEMES[index].primary);
                if (candidate.r == primary.r && candidate.g == primary.g && candidate.b == primary.b) {
                    themeName = THEMES[index].name ? THEMES[index].name : "";
                    break;
                }
            }
            locSet(m_themeValueLabel, themeName);
            m_themeValueLabel->setColor(themeName[0] ? accentColor() : faintTextColor());
        }

        int const modeNow = activeModeIndex();
        for (int index = 0; index < MODE_TICK_COUNT; ++index) {
            int const ticks = modeTicksAt(index);
            if (m_modeTickValueLabels[index]) {
                locSet(m_modeTickValueLabels[index], ticks > 0 ? fmt::format("{}t", ticks).c_str() : "auto");
                m_modeTickValueLabels[index]->setColor(ticks > 0 ? onSurfaceStrong() : faintTextColor());
            }
            if (auto* icon = m_modeTickIcons[index]) {
                bool const isActive = index == modeNow;
                float const baseScale = modeTickIconRect(index).size.width / 40.f;
                icon->setOpacity(isActive ? 255 : 150);
                icon->setScale(baseScale * (isActive ? 1.14f : 1.f));
            }
        }

        int activeMode = -1;
        if (auto* manager = GameManager::get()) {
            if (auto* playLayer = manager->m_playLayer) {
                if (auto* player = playLayer->m_player1) {
                    if (player->m_isShip) { activeMode = 1; }
                    else if (player->m_isBall) { activeMode = 2; }
                    else if (player->m_isBird) { activeMode = 3; }
                    else if (player->m_isDart) { activeMode = 4; }
                    else if (player->m_isRobot) { activeMode = 5; }
                    else if (player->m_isSpider) { activeMode = 6; }
                    else if (player->m_isSwing) { activeMode = 7; }
                    else { activeMode = 0; }
                }
            }
        }
        for (int index = 0; index < static_cast<int>(m_modeIcons.size()); ++index) {
            auto* icon = m_modeIcons[index];
            if (!icon) {
                continue;
            }
            bool isActive = index < static_cast<int>(m_modeSlots.size()) && m_modeSlots[index] == activeMode;
            float baseScale = MODE_ICON_SIZE / 40.f;
            float targetScale = (activeMode < 0) ? baseScale : (isActive ? baseScale : baseScale * 0.8f);
            int targetOpacity = (activeMode < 0) ? 150 : (isActive ? 255 : 100);
            icon->setScale(targetScale);
            icon->setOpacity(targetOpacity);
        }

        updateHints();
    }

    void AfterdavOverlay::updateHints() {
        if (m_stageHintKeyLabel) { m_stageHintKeyLabel->setVisible(false); }
        if (m_stageHintLabel) { m_stageHintLabel->setVisible(false); }
        if (m_panelHintKeyLabel) { m_panelHintKeyLabel->setVisible(false); }
        if (m_panelHintLabel) { m_panelHintLabel->setVisible(false); }
    }
    void AfterdavOverlay::tickRefresh(float) {
        if (m_isOpen) {
            refresh();
        }
    }

    void AfterdavOverlay::openPanel() {
        if (m_isOpen) {
            return;
        }
        m_isOpen = true;
        syncMini();
        playUiSound("afterdav-ui-open.wav");
        m_logScroll = 0.f;
        m_logViewScroll = 0.f;
        m_logLastCount = 0;
        if (!isMobileHost()) {
            setTouchEnabled(true);
            setMouseEnabled(true);
            setKeypadEnabled(true);
        }
        if (m_launcher) {
            m_launcher->setVisible(false);
        }
        pauseForPanel();
        layout();
        animateSide(true);
        refresh();
        runAction(CCSequence::create(
            CCDelayTime::create(0.03f),
            CallFuncExt::create([this] {
                if (m_isOpen) {
                    glass::captureBackdrop(this, bgBlurOn());
                    refreshBlurBg(true);
                    refresh();
                }
            }),
            nullptr
        ));
        schedule(schedule_selector(AfterdavOverlay::tickRefresh), potatoMode() ? 0.5f : 0.2f);
        schedule(schedule_selector(AfterdavOverlay::animTick));

        m_scrim->stopAllActions();
        m_scrim->setVisible(true);
        m_scrim->setOpacity(0);
        m_scrim->runAction(CCEaseOut::create(CCFadeTo::create(animTime(0.3f), bgBlurOn() ? 96 : 150), 2.f));

        m_deck->stopAllActions();
        m_deck->setVisible(true);
        {
            auto const position = panelPosition();
            float const direction = position == "left" ? -1.f : (position == "right" ? 1.f : 0.f);
            float const slide = 52.f * m_deckScale;
            m_deck->setPosition(m_deckTarget + CCPoint(direction * slide, direction == 0.f ? -18.f * m_deckScale : 0.f));
            m_deck->setScaleX(m_deckScale * 0.94f);
            m_deck->setScaleY(m_deckScaleY * 0.94f);
            m_deck->runAction(CCSpawn::create(
                CCEaseExponentialOut::create(CCMoveTo::create(animTime(0.42f), m_deckTarget)),
                CCEaseExponentialOut::create(CCScaleTo::create(animTime(0.42f), m_deckScale, m_deckScaleY)),
                nullptr
            ));
        }

        if (m_tutorialStep < 0 && !Mod::get()->getSavedValue<bool>(TUTORIAL_DONE_KEY, false)) {
            startTutorial();
        }
    }

    void AfterdavOverlay::closePanel() {
        if (!m_isOpen) {
            return;
        }
        if (!isMobileHost()) {
            setKeypadEnabled(false);
        }
        glass::release();
        closeCreditsLayer();
        closeSoundLayer();
        closeLogLayer();
        m_prefCapture.clear();
        closePrefsLayer();
        endTickEdit();
        g_stageKeyCapture = false;
        if (!isMobileHost()) {
            setMouseEnabled(false);
        }
        m_logDragging = false;
        m_logDragMoved = false;
        m_isOpen = false;
        unschedule(schedule_selector(AfterdavOverlay::tickRefresh));
        unschedule(schedule_selector(AfterdavOverlay::animTick));

        m_deck->stopAllActions();
        if (m_blurBg) {
            m_blurBg->stopAllActions();
            m_blurBg->runAction(CCSequence::create(
                CCFadeTo::create(animTime(0.16f), 0),
                CallFuncExt::create([this] {
                    if (!m_isOpen && m_blurBg) {
                        m_blurBg->setVisible(false);
                    }
                }),
                nullptr
            ));
        }
        m_deck->runAction(CCSequence::create(
            CCSpawn::create(
                CCEaseIn::create(CCScaleTo::create(animTime(0.16f), m_deckScale * 0.97f, m_deckScaleY * 0.97f), 1.6f),
                CCEaseIn::create(CCMoveBy::create(animTime(0.16f), CCPoint(panelPosition() == "left" ? -24.f * m_deckScale : (panelPosition() == "right" ? 24.f * m_deckScale : 0.f), 0.f)), 1.6f),
                nullptr
            ),
            CallFuncExt::create([this] {
                if (!m_isOpen && m_deck) {
                    m_deck->setVisible(false);
                }
            }),
            nullptr
        ));

        animateSide(false);
        m_scrim->stopAllActions();
        m_scrim->runAction(CCSequence::create(
            CCFadeTo::create(animTime(0.12f), 0),
            CallFuncExt::create([this] {
                if (!m_isOpen && m_scrim) {
                    m_scrim->setVisible(false);
                }
            }),
            nullptr
        ));

        resumeFromPanel();

        if (isMobileHost()) {
            if (m_launcher) {
                m_launcher->setVisible(showFloatingLauncher() && !miniRequested());
                m_launcher->setScale(m_launcherScale);
            }
        }
        else {
            runAction(CCSequence::create(
                CCDelayTime::create(0.16f),
                CallFuncExt::create([this] {
                    if (!m_isOpen && !isMobileHost()) {
                        setTouchEnabled(false);
                    }
                }),
                nullptr
            ));
        }
        syncMini();
    }

    void AfterdavOverlay::requestOpenPanel() {
        if (m_isOpen || m_openQueued) {
            return;
        }
        m_openQueued = true;
        Ref<AfterdavOverlay> self = this;
        Loader::get()->queueInMainThread([self] {
            self->m_openQueued = false;
            auto* scene = CCScene::get();
            if (!scene || typeinfo_cast<CCTransitionScene*>(scene) || self->getParent() != scene || self->m_isOpen) {
                return;
            }
            self->openPanel();
        });
    }

    void AfterdavOverlay::togglePanel() {
        if (g_stageKeyCapture) {
            cancelStageKeyCapture();
            return;
        }
        if (m_isOpen) {
            closePanel();
        }
        else {
            openPanel();
        }
    }

    void AfterdavOverlay::syncMini() {
        bool const wanted = miniRequested() && !m_isOpen && !inEditor();
        if (m_mini && m_mini->shown() != wanted) {
            m_mini->setShown(wanted);
        }
        if (m_launcher && !m_isOpen) {
            m_launcher->setVisible(showFloatingLauncher() && !miniRequested());
        }
    }

    void AfterdavOverlay::openPrefsFromMini() {
        openPanel();
        if (m_isOpen && m_tutorialStep < 0 && !m_prefsLayer) {
            buildPrefsLayer(1);
        }
    }

    void AfterdavOverlay::showHelp() {
        FLAlertLayer::create(
            tr2("help", "ayuda").c_str(),
            tr2(
                "AfterDav v6.0.5\n\n"
                "F6 - cycle stages\n"
                "F9 - open panel\n"
                "F7 - toggle spam\n\n"
                "Panel tabs:\n"
                "Modes - stages, orb buffer, spam\n"
                "FPS - resolution, extrapolation, turbo, simple, bismuth\n"
                "Settings - style, themes, colors, sounds\n\n"
                "Mini mode: drag to move, pinch to resize (70% or less: FPS HUD)\n"
                "When minimized (<70%): shows FPS, resolution, temperature\n\n"
                "Click sounds: 85 choices (40 PC + 40 Touch + 5 Pulse packs)\n"
                "Spam CPS: 2-200 per mode\n"
                "Wave assist: scales 0-1200 ticks\n\n"
                "14 Boost modules: No Glow, Ground, Middleground, Death FX,\n"
                "Shake, Menu Particles, Background, No Particles, No Trails,\n"
                "Shine, Orb Rings, Spider Dash, Wave Trail, Progress Bar",
                "AfterDav v6.0.5\n\n"
                "F6 - cambiar etapa\n"
                "F9 - abrir panel\n"
                "F7 - alternar spam\n\n"
                "Pestañas del panel:\n"
                "Modos - etapas, orb buffer, spam\n"
                "FPS - resolución, extrapolación, turbo, simple, bismuth\n"
                "Ajustes - estilo, temas, colores, sonidos\n\n"
                "Mini mode: arrastra para mover, pellizca para redimensionar (70% o menos: HUD de FPS)\n"
                "Al minimizar (<70%): muestra FPS, resolución, temperatura\n\n"
                "Sonidos de clic: 85 opciones (40 PC + 40 Touch + 5 paquetes Pulso)\n"
                "Spam CPS: 2-200 por modo\n"
                "Asistencia wave: escala 0-1200 ticks\n\n"
                "14 módulos Boost: Sin Brillo, Suelo, Intermedio, Muerte FX,\n"
                "Temblor, Partículas Menú, Fondo, Sin Partículas, Sin Estelas,\n"
                "Destellos, Anillos, Rastro Spider, Estela Wave, Barra Progreso"
            ).c_str(),
            "OK"
        )->show();
    }

    void AfterdavOverlay::popupTick(float) {
        auto const currentWinSize = CCDirector::get()->getWinSize();
        auto const currentSafeArea = geode::utils::getSafeAreaRect();
        bool const safeChanged = currentSafeArea.size.width > 1.f && currentSafeArea.size.height > 1.f
            && !currentSafeArea.equals(m_layoutSafeArea);
        if (m_deck && (!currentWinSize.equals(m_layoutWinSize) || safeChanged)) {
            layout();
            if (m_isOpen) {
                animateSide(true);
                glass::captureBackdrop(this, bgBlurOn());
                refreshBlurBg(false);
            }
        }
        syncMini();
        auto* scene = CCScene::get();
        bool popupOpen = false;
        if (scene) {
            auto* children = scene->getChildren();
            for (unsigned int index = 0; children && index < children->count(); ++index) {
                auto* node = typeinfo_cast<CCNode*>(children->objectAtIndex(index));
                if (node && node != this && node->isVisible() && typeinfo_cast<FLAlertLayer*>(node)) {
                    popupOpen = true;
                    break;
                }
            }
        }
        if (popupOpen == m_popupHidden) {
            return;
        }
        m_popupHidden = popupOpen;
        setVisible(!popupOpen);
        if (!isMobileHost()) {
            setMouseEnabled(!popupOpen && m_isOpen);
        }
    }

    void AfterdavOverlay::onEnter() {
        if (!isMobileHost()) {
            setMouseEnabled(m_isOpen);
        }
        CCLayer::onEnter();
        layout();
        refresh();
        unschedule(schedule_selector(AfterdavOverlay::popupTick));
        schedule(schedule_selector(AfterdavOverlay::popupTick), 0.15f);
        if (m_deck && !m_isOpen) {
            m_deck->setVisible(false);
        }
        if (m_scrim && !m_isOpen) {
            m_scrim->setVisible(false);
        }
        if (m_launcher) {
            m_launcher->setVisible(showFloatingLauncher() && !m_isOpen && !miniRequested());
        }
        unschedule(schedule_selector(AfterdavOverlay::launcherGlassTick));
        if (isMobileHost()) {
            schedule(schedule_selector(AfterdavOverlay::launcherGlassTick), 0.25f);
            launcherGlassTick(0.f);
        }
    }

    void AfterdavOverlay::onExit() {
        if (!isMobileHost()) {
            setMouseEnabled(false);
        }
        g_stageKeyCapture = false;
        m_isOpen = false;
        m_didPauseForPanel = false;
        m_isDraggingLauncher = false;
        m_pressedTarget = HitTarget::None;
        m_pressedNode = nullptr;
        unschedule(schedule_selector(AfterdavOverlay::tickRefresh));
        unschedule(schedule_selector(AfterdavOverlay::animTick));
        unschedule(schedule_selector(AfterdavOverlay::popupTick));
        unschedule(schedule_selector(AfterdavOverlay::launcherGlassTick));
        unschedule(schedule_selector(AfterdavOverlay::launcherHoldTick));
        m_launcherLongPressed = false;
        CCLayer::onExit();
    }

    void AfterdavOverlay::registerWithTouchDispatcher() {
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, PANEL_TOUCH_PRIORITY, true);
    }

    bool AfterdavOverlay::handleScrollWheel(float y) {
        if (!m_isOpen || !m_deck || m_tutorialStep >= 0 || m_creditsLayer || m_soundLayer) {
            return false;
        }
        if (auto* scene = CCDirector::get()->getRunningScene()) {
            if (auto* children = scene->getChildren()) {
                for (auto* child : CCArrayExt<CCNode*>(children)) {
                    if (child && child->isVisible() && typeinfo_cast<FLAlertLayer*>(child)) {
                        return false;
                    }
                }
            }
        }
        if (m_prefsLayer) {
            if (y == 0.f || !m_prefCapture.empty()) {
                return false;
            }
            int const next = std::clamp(m_prefsPage + (y > 0.f ? 1 : -1), 0, PREFS_PAGE_COUNT - 1);
            if (next != m_prefsPage) {
                m_prefsPage = next;
                reopenPrefs(2);
            }
            return true;
        }
        float const steps = std::clamp(y, -3.f, 3.f);
        if (steps == 0.f) {
            return false;
        }
        if (!m_logLayer && m_activeTab == 5 && m_fpsPage == 3) {
            int const direction = steps > 0.f ? 1 : -1;
            if (extraScrollBy(direction)) {
                slideIn(m_extraPane, 0.f, direction > 0 ? -18.f : 18.f);
                refresh();
            }
            return true;
        }
        CCPoint const mouse = geode::cocos::getMousePos();
        CCPoint const deckPoint = m_deck->convertToNodeSpace(mouse);
        bool const overDeck = CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT).containsPoint(deckPoint);
        if (m_logLayer) {
            if (!overDeck || logViewListRect().containsPoint(deckPoint)) {
                m_logViewScroll += steps;
                refresh();
                return true;
            }
            return false;
        }
        if (overDeck && m_activeTab != 0) {
            return false;
        }
        m_logScroll += steps;
        refresh();
        return true;
    }

#ifdef AFTERDAV_LEGACY_GEODE
    void AfterdavOverlay::scrollWheel(float y, float) {
        handleScrollWheel(y);
    }
#else
    bool AfterdavOverlay::scrollWheel(float y, float) {
        return handleScrollWheel(y);
    }
#endif

    bool AfterdavOverlay::ccTouchBegan(CCTouch* touch, CCEvent*) {
        if (!touch || m_popupHidden) {
            return false;
        }
        if (m_isOpen) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            if (m_tutorialStep >= 0) {
                m_pressedTarget = tutorialHit(deckPoint);
                m_pressedStageSlot = -1;
                return true;
            }
            if (m_soundLayer) {
                m_pressedTarget = HitTarget::None;
                m_pressedStageSlot = -1;
                m_soundDragging = false;
                if (soundBarHitRect().containsPoint(deckPoint)) {
                    m_soundDragging = true;
                    setSoundVolumeFromX(deckPoint.x);
                }
                return true;
            }
            if (m_prefsLayer) {
                m_pressedTarget = HitTarget::None;
                m_pressedStageSlot = -1;
                return true;
            }
            if (m_creditsLayer) {
                m_pressedTarget = HitTarget::None;
                m_pressedStageSlot = -1;
                return true;
            }
            if (m_logLayer) {
                m_pressedTarget = HitTarget::None;
                m_pressedStageSlot = -1;
                m_logViewDragging = false;
                m_logViewDragMoved = false;
                if (logViewListRect().containsPoint(deckPoint)) {
                    m_logViewDragging = true;
                    m_logViewDragStartY = deckPoint.y;
                    m_logViewDragBase = m_logViewScroll;
                }
                return true;
            }
            if (!CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT).containsPoint(deckPoint)) {
                endTickEdit();
                m_pressedTarget = HitTarget::Outside;
                m_pressedStageSlot = -1;
                return true;
            }
            int stageSlot = -1;
            m_pressedTarget = hitTest(deckPoint, &stageSlot);
            m_pressedStageSlot = stageSlot;
            m_tabDragSlot = -1;
            m_tabDragActive = false;
            if (m_pressedTarget == HitTarget::Tab) {
                m_tabDragSlot = stageSlot;
                m_tabDragStartY = deckPoint.y;
                m_tabDragY = deckPoint.y;
            }
            if (m_pressedTarget != HitTarget::None) {
                glass::pressAt(touch->getLocation());
            }
            if (m_pressedTarget == HitTarget::LogPane) {
                m_logDragging = true;
                m_logDragMoved = false;
                m_logDragStartY = deckPoint.y;
                m_logDragBase = m_logScroll;
            }
            if (m_editingRow >= 0 && !(m_pressedTarget == HitTarget::TickField && stageSlot == m_editingRow)) {
                endTickEdit();
            }
            if (m_pressedTarget == HitTarget::ExtraSlider) {
                m_draggingExtra = true;
                m_extraRow = stageSlot;
                setExtraFromX(deckPoint.x);
                return true;
            }
            if (m_pressedTarget == HitTarget::TickSlider) {
                m_draggingSlider = true;
                m_sliderRow = stageSlot;
                m_sliderStartedOver = false;
                if (stageSlot == 2) {
                    m_sliderStartedOver = state.orbBufferTicks > CUSTOM_TICKS_SAFE;
                }
                else if (auto* sliderStage = customStageFor(state.stageIndex)) {
                    int startTicks = stageSlot == 0 ? sliderStage->ticksAll : sliderStage->ticksWave;
                    m_sliderStartedOver = startTicks > CUSTOM_TICKS_SAFE;
                }
                setSliderFromX(deckPoint.x);
                return true;
            }
            if (m_pressedTarget != HitTarget::None) {
                pressTarget(m_pressedTarget, touch->getLocation());
            }
            return true;
        }

        if (isMobileHost() && m_launcher && m_launcher->isVisible()) {
            CCPoint local = convertTouchToNodeSpace(touch);
            float deltaX = local.x - m_launcherPosition.x;
            float deltaY = local.y - m_launcherPosition.y;
            float const launcherReach = 38.f * m_launcherScale;
            if (deltaX * deltaX + deltaY * deltaY <= launcherReach * launcherReach) {
                m_isDraggingLauncher = true;
                m_launcherMoved = false;
                m_launcherDragStart = local;
                m_launcherDragOffset = CCPoint(m_launcherPosition.x - local.x, m_launcherPosition.y - local.y);
                m_launcher->stopAllActions();
                m_launcher->setScale(m_launcherScale * 1.08f);
                m_launcherLongPressed = false;
                unschedule(schedule_selector(AfterdavOverlay::launcherHoldTick));
                scheduleOnce(schedule_selector(AfterdavOverlay::launcherHoldTick), 0.55f);
                return true;
            }
        }
        return false;
    }

    void AfterdavOverlay::ccTouchMoved(CCTouch* touch, CCEvent*) {
        if (!touch) {
            return;
        }
        if (m_soundLayer) {
            if (m_soundDragging && m_isOpen && m_deck) {
                setSoundVolumeFromX(m_deck->convertToNodeSpace(touch->getLocation()).x);
            }
            return;
        }
        if (m_isDraggingLauncher) {
            CCPoint local = convertTouchToNodeSpace(touch);
            float deltaX = local.x - m_launcherDragStart.x;
            float deltaY = local.y - m_launcherDragStart.y;
            if (deltaX * deltaX + deltaY * deltaY > 64.f) {
                m_launcherMoved = true;
                unschedule(schedule_selector(AfterdavOverlay::launcherHoldTick));
            }
            m_launcherPosition = clampLauncherPosition(CCPoint(local.x + m_launcherDragOffset.x, local.y + m_launcherDragOffset.y));
            m_launcher->setPosition(m_launcherPosition);
            return;
        }

        if (m_logViewDragging && m_logLayer) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            float const travel = m_logViewDragStartY - deckPoint.y;
            if (std::abs(travel) > 6.f) {
                m_logViewDragMoved = true;
            }
            if (m_logViewDragMoved) {
                m_logViewScroll = m_logViewDragBase + travel / LOG_VIEW_LINE_STEP;
                refresh();
            }
            return;
        }

        if (m_tutorialStep >= 0 || m_creditsLayer || m_prefsLayer) {
            return;
        }

        if (m_tabDragSlot >= 0) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            if (!m_tabDragActive && std::abs(deckPoint.y - m_tabDragStartY) > TAB_DRAG_SLOP) {
                m_tabDragActive = true;
                restorePressed();
                glass::release();
                if (m_activeTab != m_tabOrder[m_tabDragSlot]) {
                    m_activeTab = m_tabOrder[m_tabDragSlot];
                    applyTab();
                    refresh();
                }
            }
            if (m_tabDragActive) {
                m_tabDragY = std::clamp(deckPoint.y, tabSlotRect(TAB_COUNT - 1).origin.y, tabSlotRect(0).getMaxY());
                int const targetSlot = tabSlotAtY(m_tabDragY);
                if (targetSlot != m_tabDragSlot) {
                    m_tabDragSlot = targetSlot;
                    m_activeTab = m_tabOrder[targetSlot];
                    applyTab();
                    refresh();
                }
                drawTabIndicator();
            }
            return;
        }

        if (m_draggingExtra) {
            if (m_isOpen) {
                setExtraFromX(m_deck->convertToNodeSpace(touch->getLocation()).x);
            }
            return;
        }

        if (m_draggingSlider) {
            if (m_isOpen) {
                setSliderFromX(m_deck->convertToNodeSpace(touch->getLocation()).x);
            }
            return;
        }

        if (m_isOpen && m_activeTab == 5 && m_fpsPage == 3) {
            float const startY = m_deck->convertToNodeSpace(touch->getStartLocation()).y;
            float const nowY = m_deck->convertToNodeSpace(touch->getLocation()).y;
            float const previousY = m_deck->convertToNodeSpace(touch->getPreviousLocation()).y;
            int const steps = static_cast<int>((nowY - startY) / EXTRA_PITCH) - static_cast<int>((previousY - startY) / EXTRA_PITCH);
            if (std::abs(nowY - startY) > 12.f) {
                restorePressed();
                m_pressedTarget = HitTarget::None;
            }
            if (steps != 0 && extraScrollBy(steps)) {
                slideIn(m_extraPane, 0.f, steps > 0 ? -18.f : 18.f);
                refresh();
            }
            if (std::abs(nowY - startY) > 12.f) {
                return;
            }
        }

        if (m_logDragging && m_isOpen) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            float const travel = m_logDragStartY - deckPoint.y;
            if (std::abs(travel) > 5.f) {
                m_logDragMoved = true;
            }
            if (m_logDragMoved) {
                m_logScroll = m_logDragBase + travel / LOG_LINE_STEP;
                refresh();
            }
            return;
        }

        if (m_isOpen && m_pressedTarget != HitTarget::None) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            int stageSlot = -1;
            HitTarget target = hitTest(deckPoint, &stageSlot);
            if (target != m_pressedTarget || (target == HitTarget::StageSlot && stageSlot != m_pressedStageSlot)) {
                restorePressed();
                m_pressedTarget = HitTarget::None;
            }
        }
    }

    void AfterdavOverlay::ccTouchEnded(CCTouch* touch, CCEvent*) {
        if (!touch) {
            return;
        }
        if (m_isDraggingLauncher) {
            m_isDraggingLauncher = false;
            unschedule(schedule_selector(AfterdavOverlay::launcherHoldTick));
            if (m_launcher) {
                m_launcher->stopAllActions();
                m_launcher->setScale(m_launcherScale);
            }
            if (m_launcherLongPressed) {
                m_launcherLongPressed = false;
                return;
            }
            if (m_launcherMoved) {
                saveLauncherPosition();
                if (m_launcherGlass && m_launcherGlassLive) {
                    glass::captureBackdrop(this, true);
                }
            }
            else {
                requestOpenPanel();
            }
            return;
        }

        if (m_draggingExtra) {
            m_draggingExtra = false;
            m_extraRow = -1;
            m_pressedTarget = HitTarget::None;
            refreshFps();
            return;
        }

        if (m_draggingSlider) {
            int releasedRow = m_sliderRow;
            m_draggingSlider = false;
            m_sliderRow = -1;
            m_pressedTarget = HitTarget::None;
            saveCustomStages();
            if (releasedRow == 2) {
                saveOrbBuffer();
                if (!m_sliderStartedOver && state.orbBufferTicks > CUSTOM_TICKS_SAFE) {
                    showHighTicksPopup();
                }
            }
            if (releasedRow >= 0 && releasedRow <= 1 && !m_sliderStartedOver) {
                if (auto* sliderStage = customStageFor(state.stageIndex)) {
                    int endTicks = releasedRow == 0 ? sliderStage->ticksAll : sliderStage->ticksWave;
                    if (endTicks > CUSTOM_TICKS_SAFE) {
                        showHighTicksPopup();
                    }
                }
            }
            return;
        }

        if (m_tabDragSlot >= 0) {
            bool const dragged = m_tabDragActive;
            float const pillBottom = std::clamp(
                m_tabDragY - TAB_ITEM_H * 0.5f,
                tabSlotRect(TAB_COUNT - 1).origin.y,
                tabSlotRect(0).origin.y
            );
            m_tabDragSlot = -1;
            m_tabDragActive = false;
            if (dragged) {
                m_tabIndY = pillBottom;
                m_pressedTarget = HitTarget::None;
                restorePressed();
                applyTab();
                refresh();
                return;
            }
            layoutTabLabels();
        }

        if (!m_isOpen) {
            restorePressed();
            m_pressedTarget = HitTarget::None;
            return;
        }

        if (m_soundLayer) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            bool const wasDragging = m_soundDragging;
            m_soundDragging = false;
            if (wasDragging) {
                playChosenSound(clickSoundVolume());
                return;
            }
            handleSoundTap(deckPoint);
            return;
        }

        if (m_prefsLayer) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            handlePrefsTap(deckPoint);
            return;
        }

        if (m_creditsLayer) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            if (creditsCloseHit().containsPoint(deckPoint) || !creditsCardRect().containsPoint(deckPoint)) {
                closeCreditsLayer();
            }
            return;
        }

        if (m_logLayer) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            bool const wasDragging = m_logViewDragging;
            bool const moved = m_logViewDragMoved;
            m_logViewDragging = false;
            m_logViewDragMoved = false;
            if (logViewCloseHit().containsPoint(deckPoint) || !logViewCardRect().containsPoint(deckPoint)) {
                closeLogLayer();
            }
            else if (wasDragging && !moved) {
                m_logViewScroll = 0.f;
                refresh();
            }
            return;
        }

        if (m_tutorialStep >= 0) {
            HitTarget pressed = m_pressedTarget;
            m_pressedTarget = HitTarget::None;
            if (pressed == HitTarget::TutorialSkip || pressed == HitTarget::TutorialNext) {
                CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
                if (tutorialHit(deckPoint) == pressed) {
                    playUiSound("afterdav-ui-tap.wav");
                    if (pressed == HitTarget::TutorialSkip) {
                        finishTutorial();
                    }
                    else {
                        advanceTutorial();
                    }
                }
            }
            return;
        }

        if (m_pressedTarget == HitTarget::LogPane) {
            m_pressedTarget = HitTarget::None;
            bool const moved = m_logDragMoved;
            m_logDragging = false;
            m_logDragMoved = false;
            if (!moved) {
                m_logScroll = 0.f;
                refresh();
            }
            return;
        }

        HitTarget target = m_pressedTarget;
        m_pressedTarget = HitTarget::None;
        if (target == HitTarget::Outside) {
            restorePressed();
            closePanel();
            return;
        }
        if (target != HitTarget::None) {
            CCPoint deckPoint = m_deck->convertToNodeSpace(touch->getLocation());
            int stageSlot = -1;
            HitTarget released = hitTest(deckPoint, &stageSlot);
            bool isSameTarget = released == target && (target != HitTarget::StageSlot || stageSlot == m_pressedStageSlot);
            restorePressed();
            if (isSameTarget) {
                performTarget(target);
            }
            return;
        }
        restorePressed();
    }

    void AfterdavOverlay::ccTouchCancelled(CCTouch*, CCEvent*) {
        m_soundDragging = false;
        m_logDragging = false;
        m_logDragMoved = false;
        m_logViewDragging = false;
        m_logViewDragMoved = false;
        if (m_draggingExtra) {
            m_draggingExtra = false;
            m_extraRow = -1;
        }
        if (m_draggingSlider) {
            m_draggingSlider = false;
            m_sliderRow = -1;
            saveCustomStages();
            saveOrbBuffer();
        }
        if (m_isDraggingLauncher) {
            m_isDraggingLauncher = false;
            m_launcherLongPressed = false;
            unschedule(schedule_selector(AfterdavOverlay::launcherHoldTick));
            if (m_launcher) {
                m_launcher->stopAllActions();
                m_launcher->setScale(m_launcherScale);
            }
            if (m_launcherMoved) {
                saveLauncherPosition();
            }
        }
        if (m_tabDragSlot >= 0) {
            bool const dragged = m_tabDragActive;
            m_tabDragSlot = -1;
            m_tabDragActive = false;
            if (dragged) {
                applyTab();
                drawTabIndicator();
            }
            else {
                layoutTabLabels();
            }
        }
        restorePressed();
        m_pressedTarget = HitTarget::None;
    }

    AfterdavOverlay::HitTarget AfterdavOverlay::tutorialHit(CCPoint const& point) const {
        if (m_tutorialStep < 0 || !m_tutCard) {
            return HitTarget::None;
        }
        CCPoint origin = m_tutCard->getPosition();
        bool const isLast = m_tutorialStep >= m_tutTotal - 1;
        if (!isLast && tutorialSkipRect(origin).containsPoint(point)) {
            return HitTarget::TutorialSkip;
        }
        if (tutorialNextRect(origin).containsPoint(point)) {
            return HitTarget::TutorialNext;
        }
        return HitTarget::None;
    }

    void AfterdavOverlay::clearTutorialLayer() {
        if (m_tutorialLayer) {
            m_tutorialLayer->removeFromParentAndCleanup(true);
        }
        m_tutorialLayer = nullptr;
        m_tutShade = nullptr;
        m_tutFx = nullptr;
        m_tutCursor = nullptr;
        m_tutProgress = nullptr;
        m_tutCard = nullptr;
        m_tutClosing = false;
    }

    void AfterdavOverlay::startTutorial() {
        endTickEdit();
        m_draggingSlider = false;
        clearTutorialLayer();
        m_tutorialStep = 0;
        showTutorialStep();
    }

    void AfterdavOverlay::showTutorialStep() {
        auto steps = tutorialSteps();
        if (m_tutorialStep < 0 || m_tutorialStep >= static_cast<int>(steps.size())) {
            return;
        }
        auto const& step = steps[m_tutorialStep];
        int tab = step.tab;
        int const wantPage = step.focus == TF_BOOSTBOX ? 2 : (step.focus == TF_SIMPLEBOX ? 1 : (step.focus == TF_FPSBOX ? 0 : m_fpsPage));
        bool const pageChanged = wantPage != m_fpsPage;
        m_fpsPage = wantPage;
        if (tab >= 0 && tab < TAB_COUNT && tab != m_activeTab) {
            m_activeTab = tab;
            applyTab();
            refresh();
        }
        else if (pageChanged) {
            refresh();
        }
        buildTutorialLayer();
        beginTutorialMotion(step);
    }

    void AfterdavOverlay::advanceTutorial() {
        if (m_tutTapNow && !m_tutActionDone) {
            int pendingTab = tutorialTabFor(m_tutKindNow);
            if (pendingTab >= 0 && pendingTab < TAB_COUNT && pendingTab != m_activeTab) {
                m_activeTab = pendingTab;
                applyTab();
                refresh();
            }
        }
        ++m_tutorialStep;
        if (m_tutorialStep >= static_cast<int>(tutorialSteps().size())) {
            finishTutorial();
            return;
        }
        showTutorialStep();
    }

    void AfterdavOverlay::finishTutorial() {
        m_tutorialStep = -1;
        Mod::get()->setSavedValue<bool>(TUTORIAL_DONE_KEY, true);
        (void)Mod::get()->saveData();
        if (m_tutorialLayer) {
            m_tutClosing = true;
            m_tutKindNow = -1;
            m_tutKind2 = -1;
            m_tutCardTarget = CCPoint(m_tutCardTarget.x, -m_tutCardH - 40.f);
            m_tutSpotTarget = CCRect(-40.f, -40.f, DECK_WIDTH + 80.f, DECK_HEIGHT + 80.f);
        }
    }

    void AfterdavOverlay::buildTutorialLayer() {
        auto steps = tutorialSteps();
        if (!m_deck || m_tutorialStep < 0 || m_tutorialStep >= static_cast<int>(steps.size())) {
            return;
        }
        auto const& step = steps[m_tutorialStep];
        bool const isFirst = m_tutorialStep == 0;
        bool const isLast = m_tutorialStep == static_cast<int>(steps.size()) - 1;
        m_tutTotal = static_cast<int>(steps.size());
        float const cardHeight = tutorialCardHeight(step.lines.size(), step.demos.size());
        m_tutCardH = cardHeight;
        ccColor4F const clear = color4(0, 0, 0, 0);

        if (!m_tutorialLayer) {
            m_tutorialLayer = CCNode::create();
            m_tutorialLayer->setContentSize(CCSize(DECK_WIDTH, DECK_HEIGHT));
            m_deck->addChild(m_tutorialLayer, 30);

            m_tutShade = makeDrawNode();
            m_tutorialLayer->addChild(m_tutShade, 0);

            m_tutCard = CCNode::create();
            m_tutorialLayer->addChild(m_tutCard, 3);
            m_tutCard->setPosition(CCPoint((DECK_WIDTH - TUTORIAL_CARD_W) * 0.5f, -cardHeight - 30.f));

            m_tutFx = makeDrawNode();
            m_tutorialLayer->addChild(m_tutFx, 4);

            m_tutCursor = makeDrawNode();
            ccColor4F shadow = color4(0, 0, 0, 90);
            CCPoint headShadow[3] = { CCPoint(2.f, -2.f), CCPoint(2.f, -21.f), CCPoint(15.f, -15.f) };
            m_tutCursor->drawPolygon(headShadow, 3, shadow, 0.f, clear);
            CCPoint head[3] = { CCPoint(0.f, 0.f), CCPoint(0.f, -19.f), CCPoint(13.f, -13.f) };
            m_tutCursor->drawPolygon(head, 3, color4(250, 251, 255, 255), 0.f, clear);
            CCPoint tail[4] = { CCPoint(3.5f, -13.5f), CCPoint(7.5f, -21.5f), CCPoint(11.f, -20.f), CCPoint(8.f, -12.5f) };
            m_tutCursor->drawPolygon(tail, 4, color4(250, 251, 255, 255), 0.f, clear);
            ccColor4F edge = color4(14, 15, 22, 255);
            m_tutCursor->drawSegment(CCPoint(0.f, 0.f), CCPoint(0.f, -19.f), 0.7f, edge);
            m_tutCursor->drawSegment(CCPoint(0.f, -19.f), CCPoint(4.f, -14.6f), 0.7f, edge);
            m_tutCursor->drawSegment(CCPoint(4.f, -14.6f), CCPoint(7.5f, -21.5f), 0.7f, edge);
            m_tutCursor->drawSegment(CCPoint(7.5f, -21.5f), CCPoint(11.f, -20.f), 0.7f, edge);
            m_tutCursor->drawSegment(CCPoint(11.f, -20.f), CCPoint(8.f, -12.8f), 0.7f, edge);
            m_tutCursor->drawSegment(CCPoint(8.f, -12.8f), CCPoint(13.f, -13.f), 0.7f, edge);
            m_tutCursor->drawSegment(CCPoint(13.f, -13.f), CCPoint(0.f, 0.f), 0.7f, edge);
            m_tutCursor->setScale(0.f);
            m_tutCursor->setVisible(false);
            m_tutorialLayer->addChild(m_tutCursor, 5);

            m_tutAlpha = 0.f;
            m_tutClosing = false;
            m_tutTime = 0.f;
            m_tutSpot = CCRect(-40.f, -40.f, DECK_WIDTH + 80.f, DECK_HEIGHT + 80.f);
            m_tutSpotTarget = m_tutSpot;
            m_tutCursorPos = CCPoint(DECK_WIDTH * 0.5f, 140.f);
            m_tutCursor->setPosition(m_tutCursorPos);
            m_tutCursorVis = 0.f;
            m_tutProgShown = 0.f;
            m_tutRippleT = -1.f;
            m_tutKindNow = -1;
            m_tutKind2 = -1;
        }

        m_tutProgress = nullptr;
        m_tutCard->removeAllChildrenWithCleanup(true);
        m_tutCard->setContentSize(CCSize(TUTORIAL_CARD_W, cardHeight));

        auto* glow = makeDrawNode();
        drawCurvedRect(glow, CCRect(-4.f, -4.f, TUTORIAL_CARD_W + 8.f, cardHeight + 8.f), 15.f, clear, color4(accentColor(), 34), 2.f);
        m_tutCard->addChild(glow, 0);
        auto* bg = makeDrawNode();
        drawCurvedRect(bg, CCRect(0.f, 0.f, TUTORIAL_CARD_W, cardHeight), 12.f, color4(getUISurfaceColor(), 250), color4(accentColor(), 150), 1.5f);
        m_tutCard->addChild(bg, 1);

        m_tutProgress = makeDrawNode();
        m_tutCard->addChild(m_tutProgress, 2);

        auto popIn = [](CCNode* node, float delay, float dx, float dy) {
            node->runAction(CCSequence::create(
                CCDelayTime::create(animTime(delay)),
                CCSpawn::create(
                    CCFadeIn::create(animTime(0.24f)),
                    CCEaseOut::create(CCMoveBy::create(animTime(0.24f), CCPoint(dx, dy)), 2.f),
                    nullptr
                ),
                nullptr
            ));
        };

        if (auto* title = makeLabel(step.title, true, 0.82f, onSurfaceStrong())) {
            title->setAnchorPoint(CCPoint(0.f, 0.5f));
            title->setPosition(CCPoint(26.f - 14.f, cardHeight - 50.f));
            fitLabelToWidth(title, TUTORIAL_CARD_W - 130.f);
            title->setOpacity(0);
            m_tutCard->addChild(title, 3);
            popIn(title, 0.05f, 14.f, 0.f);
        }
        if (auto* counter = makeLabel(fmt::format("{}/{}", m_tutorialStep + 1, steps.size()), false, 0.58f, faintTextColor())) {
            counter->setAnchorPoint(CCPoint(1.f, 0.5f));
            counter->setPosition(CCPoint(TUTORIAL_CARD_W - 24.f, cardHeight - 22.f));
            m_tutCard->addChild(counter, 3);
        }
        float lineY = cardHeight - 76.f;
        float delay = 0.12f;
        for (auto const& line : step.lines) {
            if (auto* label = makeLabel(line, false, 0.6f, softTextColor())) {
                label->setAnchorPoint(CCPoint(0.f, 0.5f));
                label->setPosition(CCPoint(26.f, lineY - 8.f));
                fitLabelToWidth(label, TUTORIAL_CARD_W - 52.f);
                label->setOpacity(0);
                m_tutCard->addChild(label, 3);
                popIn(label, delay, 0.f, 8.f);
            }
            lineY -= 22.f;
            delay += 0.06f;
        }

        float const demoWidth = (TUTORIAL_CARD_W - 44.f - 8.f * (DEMO_COLUMNS - 1)) / DEMO_COLUMNS;
        float const demoTop = tutorialDemoHeight(step.demos.size()) + 60.f;
        for (int index = 0; index < static_cast<int>(step.demos.size()); ++index) {
            auto const& demo = step.demos[index];
            CCRect const rect(
                22.f + static_cast<float>(index % DEMO_COLUMNS) * (demoWidth + 8.f),
                demoTop - static_cast<float>(index / DEMO_COLUMNS) * DEMO_ROW_H - 28.f,
                demoWidth,
                28.f
            );
            auto* shape = makeDrawNode();
            m_tutCard->addChild(shape, 3);
            if (demo.kind == DemoKind::Button || demo.kind == DemoKind::Active) {
                makeDeckButton(m_tutCard, rect, demo.caption, demo.kind == DemoKind::Active, false, 0.52f);
            }
            else if (demo.kind == DemoKind::Switch) {
                bool const on = demo.value > 0.5f;
                for (int cell = 0; cell < 2; ++cell) {
                    bool const selected = (cell == 0) == on;
                    ccColor3B const tint = cell == 0 ? accentColor() : warningColor();
                    CCRect const half(rect.getMidX() - 47.f + static_cast<float>(cell) * 48.f, rect.origin.y + 5.f, 46.f, 18.f);
                    drawCurvedRect(shape, half, 7.f, selected ? color4(tint, 245) : panelTint(8), selected ? color4(tint, 255) : panelTint(45), 1.f);
                    auto const word = cell == 0 ? tr2("YES", "S\u00cd") : std::string("NO");
                    if (auto* mark = makeLabel(word, true, 0.4f, yesNoInk(selected))) {
                        mark->setPosition(CCPoint(half.getMidX(), half.getMidY()));
                        m_tutCard->addChild(mark, 4);
                    }
                }
            }
            else if (demo.kind == DemoKind::Bar) {
                float const knob = rect.origin.x + 6.f + (rect.size.width - 12.f) * demo.value;
                drawCurvedRect(shape, CCRect(rect.origin.x, rect.getMidY() - 4.f, rect.size.width, 8.f), 4.f, panelTint(24), panelTint(50), 1.f);
                drawCurvedRect(shape, CCRect(rect.origin.x, rect.getMidY() - 4.f, knob - rect.origin.x, 8.f), 4.f, color4(accentColor(), 255), color4(accentColor(), 0), 0.f);
                shape->drawDot(CCPoint(knob, rect.getMidY()), 8.f, color4(onSurfaceStrong(), 255));
            }
            else {
                for (int dot = 0; dot < 4; ++dot) {
                    int const hex = afterdav::THEMES[dot].primary;
                    ccColor3B const tint{ static_cast<GLubyte>(hex >> 16), static_cast<GLubyte>((hex >> 8) & 255), static_cast<GLubyte>(hex & 255) };
                    shape->drawDot(CCPoint(rect.getMidX() - 36.f + static_cast<float>(dot) * 24.f, rect.getMidY()), 9.f, color4(tint, 255));
                }
            }
            if (auto* note = makeLabel(demo.note, false, 0.44f, faintTextColor())) {
                fitLabelToWidth(note, demoWidth);
                note->setPosition(CCPoint(rect.getMidX(), rect.origin.y - 11.f));
                m_tutCard->addChild(note, 4);
            }
        }

        CCPoint const zero(0.f, 0.f);
        if (!isLast) {
            makeDeckButton(m_tutCard, tutorialSkipRect(zero), "skip", false, false, 0.62f);
        }
        makeDeckButton(m_tutCard, tutorialNextRect(zero), isLast ? "done" : (isFirst ? "go" : "next"), true, false, 0.62f);
    }

    void AfterdavOverlay::beginTutorialMotion(TutorialStep const& step) {
        if (!m_tutorialLayer) {
            return;
        }
        m_tutKindNow = step.cursor;
        m_tutTapNow = step.tap;
        m_tutFocusNow = step.focus;
        m_tutKind2 = step.cursor2;
        m_tutPhase = 0;
        m_tutPhaseTime = 0.f;
        m_tutActionDone = false;

        std::vector<CCRect> avoid;
        for (int kind : { step.cursor, step.focus, step.cursor2 }) {
            if (kind >= 0) {
                avoid.push_back(tutorialRectFor(kind, m_tabOrder));
            }
        }
        m_tutCardTarget = tutorialPickCardOrigin(m_tutCardH, avoid, step.cursor < 0);

        if (step.cursor >= 0) {
            m_tutSpotTarget = tutorialRectFor(step.cursor, m_tabOrder);
        }
        else {
            m_tutSpotTarget = tutorialRectFor(step.focus, m_tabOrder);
            m_tutPhase = 2;
        }
    }

    void AfterdavOverlay::tutorialFrame(float dt) {
        if (!m_tutorialLayer || !m_tutShade || !m_tutCard || !m_tutCursor || !m_tutFx) {
            return;
        }
        dt = std::min(dt, 0.05f);
        m_tutTime += dt;
        auto ease = [dt](float current, float target, float rate) {
            return current + (target - current) * (1.f - std::exp(-rate * dt));
        };

        if (m_tutClosing) {
            m_tutAlpha -= dt * 3.2f;
            if (m_tutAlpha <= 0.f) {
                clearTutorialLayer();
                return;
            }
        }
        else if (m_tutAlpha < 1.f) {
            m_tutAlpha = std::min(1.f, m_tutAlpha + dt * 4.f);
        }

        float pressScale = 1.f;
        if (m_tutKindNow >= 0) {
            CCRect targetRect = tutorialRectFor(m_tutKindNow, m_tabOrder);
            CCPoint goal(targetRect.getMidX(), targetRect.getMidY());
            if (m_tutPhase == 0) {
                float dx = goal.x - m_tutCursorPos.x;
                float dy = goal.y - m_tutCursorPos.y;
                float dist = std::sqrt(dx * dx + dy * dy);
                if (dist < 2.5f) {
                    m_tutCursorPos = goal;
                    m_tutPhaseTime = 0.f;
                    if (m_tutTapNow) {
                        m_tutPhase = 1;
                        m_tutActionDone = false;
                    }
                    else {
                        m_tutPhase = 2;
                        m_tutSpotTarget = tutorialRectFor(m_tutFocusNow, m_tabOrder);
                    }
                }
                else {
                    float stepLen = std::max(dist * (1.f - std::exp(-6.5f * dt)), 160.f * dt);
                    stepLen = std::min(stepLen, dist);
                    m_tutCursorPos.x += dx / dist * stepLen;
                    m_tutCursorPos.y += dy / dist * stepLen;
                }
            }
            else if (m_tutPhase == 1) {
                m_tutPhaseTime += dt;
                float t = std::clamp(m_tutPhaseTime / 0.3f, 0.f, 1.f);
                pressScale = 1.f - 0.2f * std::sin(3.14159265f * t);
                if (!m_tutActionDone && m_tutPhaseTime >= 0.13f) {
                    m_tutActionDone = true;
                    m_tutRippleT = 0.f;
                    int tab = tutorialTabFor(m_tutKindNow);
                    if (tab >= 0 && tab < TAB_COUNT && tab != m_activeTab) {
                        m_activeTab = tab;
                        applyTab();
                        refresh();
                    }
                    m_tutSpotTarget = tutorialRectFor(m_tutFocusNow, m_tabOrder);
                }
                if (m_tutPhaseTime >= 0.34f) {
                    m_tutPhase = 2;
                    m_tutPhaseTime = 0.f;
                }
            }
            else {
                m_tutPhaseTime += dt;
                if (m_tutKind2 >= 0 && m_tutPhaseTime >= 1.6f) {
                    m_tutKindNow = m_tutKind2;
                    m_tutKind2 = -1;
                    m_tutTapNow = false;
                    m_tutFocusNow = m_tutKindNow;
                    m_tutSpotTarget = tutorialRectFor(m_tutKindNow, m_tabOrder);
                    m_tutPhase = 0;
                }
            }
        }
        m_tutCursorVis = ease(m_tutCursorVis, m_tutKindNow >= 0 ? 1.f : 0.f, 10.f);
        float bob = (m_tutPhase == 2 && m_tutKindNow >= 0) ? std::sin(m_tutTime * 3.f) * 1.6f : 0.f;
        m_tutCursor->setPosition(CCPoint(m_tutCursorPos.x, m_tutCursorPos.y + bob));
        m_tutCursor->setScale(1.3f * m_tutCursorVis * pressScale);
        m_tutCursor->setVisible(m_tutCursorVis > 0.03f);

        glass::clear(m_tutFx);
        if (m_tutRippleT >= 0.f) {
            m_tutRippleT += dt;
            float t = m_tutRippleT / 0.55f;
            if (t >= 1.f) {
                m_tutRippleT = -1.f;
            }
            else {
                float fade = 1.f - t;
                for (int ring = 0; ring < 2; ++ring) {
                    float ringT = std::clamp(t - 0.18f * static_cast<float>(ring), 0.f, 1.f);
                    if (ringT <= 0.f) {
                        continue;
                    }
                    float radius = 5.f + 30.f * (1.f - (1.f - ringT) * (1.f - ringT));
                    m_tutFx->drawCircle(
                        m_tutCursorPos, radius, color4(0, 0, 0, 0), 2.f,
                        color4(accentColor(), static_cast<int>(200.f * fade * (ring == 0 ? 1.f : 0.6f))), 32
                    );
                }
            }
        }

        m_tutSpot.origin.x = ease(m_tutSpot.origin.x, m_tutSpotTarget.origin.x, 9.f);
        m_tutSpot.origin.y = ease(m_tutSpot.origin.y, m_tutSpotTarget.origin.y, 9.f);
        m_tutSpot.size.width = ease(m_tutSpot.size.width, m_tutSpotTarget.size.width, 9.f);
        m_tutSpot.size.height = ease(m_tutSpot.size.height, m_tutSpotTarget.size.height, 9.f);

        glass::clear(m_tutShade);
        CCRect lit = padRect(m_tutSpot, 7.f);
        float x0 = std::clamp(lit.getMinX(), 0.f, DECK_WIDTH);
        float x1 = std::clamp(lit.getMaxX(), 0.f, DECK_WIDTH);
        float y0 = std::clamp(lit.getMinY(), DECK_BOTTOM, DECK_HEIGHT);
        float y1 = std::clamp(lit.getMaxY(), DECK_BOTTOM, DECK_HEIGHT);
        ccColor4F shadeColor = color4(0, 0, 0, static_cast<int>(168.f * std::clamp(m_tutAlpha, 0.f, 1.f)));
        ccColor4F clearColor = color4(0, 0, 0, 0);
        auto fillBlock = [&](float ax, float ay, float bx, float by) {
            if (bx - ax < 0.5f || by - ay < 0.5f) {
                return;
            }
            CCPoint points[4] = { CCPoint(ax, ay), CCPoint(bx, ay), CCPoint(bx, by), CCPoint(ax, by) };
            m_tutShade->drawPolygon(points, 4, shadeColor, 0.f, clearColor);
        };
        fillBlock(0.f, DECK_BOTTOM, DECK_WIDTH, y0);
        fillBlock(0.f, y1, DECK_WIDTH, DECK_HEIGHT);
        fillBlock(0.f, y0, x0, y1);
        fillBlock(x1, y0, DECK_WIDTH, y1);

        float pulse = 0.5f + 0.5f * std::sin(m_tutTime * 3.4f);
        float alpha = std::clamp(m_tutAlpha, 0.f, 1.f);
        for (int ring = 3; ring >= 1; --ring) {
            float spread = 2.5f * static_cast<float>(ring) + 1.5f * pulse;
            drawCurvedRect(
                m_tutShade, padRect(lit, spread), 9.f + spread, clearColor,
                color4(accentColor(), static_cast<int>(48.f / static_cast<float>(ring) * alpha)), 1.5f
            );
        }
        drawCurvedRect(m_tutShade, lit, 9.f, clearColor, color4(accentColor(), static_cast<int>((150.f + 90.f * pulse) * alpha)), 2.f);

        CCPoint cardPos = m_tutCard->getPosition();
        m_tutCard->setPosition(CCPoint(
            ease(cardPos.x, m_tutCardTarget.x, 10.f),
            ease(cardPos.y, m_tutCardTarget.y, 10.f)
        ));

        if (m_tutProgress) {
            m_tutProgShown = ease(m_tutProgShown, static_cast<float>(std::max(m_tutorialStep, 0)), 9.f);
            glass::clear(m_tutProgress);
            float x = 26.f;
            float y = m_tutCardH - 22.f;
            for (int index = 0; index < m_tutTotal; ++index) {
                float nearness = std::clamp(1.f - std::abs(static_cast<float>(index) - m_tutProgShown), 0.f, 1.f);
                float width = 10.f + 22.f * nearness;
                bool reached = static_cast<float>(index) <= m_tutProgShown + 0.5f;
                drawCurvedRect(
                    m_tutProgress, CCRect(x, y - 2.5f, width, 5.f), 2.5f,
                    reached ? color4(accentColor(), 235) : panelTint(40),
                    color4(0, 0, 0, 0), 0.f
                );
                x += width + 5.f;
            }
        }
    }

    int AfterdavOverlay::tabSlotOfId(int id) const {
        for (int slot = 0; slot < TAB_COUNT; ++slot) {
            if (m_tabOrder[slot] == id) {
                return slot;
            }
        }
        return 0;
    }

    int AfterdavOverlay::tabSlotAtY(float y) const {
        float const rel = (TAB_TOP - y) / TAB_PITCH;
        return std::clamp(static_cast<int>(std::floor(rel)), 0, TAB_COUNT - 1);
    }

    void AfterdavOverlay::layoutTabLabels() {
        int const activeSlot = tabSlotOfId(m_activeTab);
        for (int slot = 0; slot < TAB_COUNT; ++slot) {
            auto* label = m_tabLabels[slot];
            if (!label) {
                continue;
            }
            char const* name = tabName(m_tabOrder[slot]);
            char const* shown = label->getString();
            if (!shown || std::string(shown) != loc(name)) {
                locSet(label, name);
            }
            bool const isActive = slot == activeSlot;
            label->stopAllActions();
            label->setPosition(CCPoint(tabSlotRect(slot).getMidX(), tabSlotRect(slot).getMidY()));
            label->setColor(isActive ? accentColor() : faintTextColor());
            label->setOpacity(isActive ? 255 : 185);
            label->setScale(TAB_LABEL_SCALE * getUIFontScale());
            fitLabelToWidth(label, TAB_ITEM_W - 12.f);
        }
    }

    void AfterdavOverlay::drawTabIndicator() {
        if (!m_tabBar) {
            return;
        }
        glass::clear(m_tabBar);
        auto drawPill = [this](float bottom, float height) {
            drawCurvedRect(m_tabBar, CCRect(TAB_ITEM_X, bottom, TAB_ITEM_W, height), 12.f, color4(accentColor(), 52), color4(accentColor(), 0), 0.f);
            drawCurvedRect(m_tabBar, CCRect(TAB_ITEM_X, bottom, 5.f, height), 0.f, color4(accentColor(), 255), color4(accentColor(), 0), 0.f);
        };
        float const lowest = tabSlotRect(TAB_COUNT - 1).origin.y;
        float const highest = tabSlotRect(0).origin.y;
        if (m_tabDragActive) {
            float bottom = std::clamp(m_tabDragY - TAB_ITEM_H * 0.5f, lowest, highest);
            drawPill(bottom, TAB_ITEM_H);
            return;
        }
        float travel = m_tabIndTarget - m_tabIndY;
        float stretch = std::min(std::abs(travel) * 0.2f, 20.f);
        float y = travel >= 0.f ? m_tabIndY : m_tabIndY - stretch;
        drawPill(y, TAB_ITEM_H + stretch);
    }

    void AfterdavOverlay::animTick(float dt) {
        if (!m_isOpen) {
            if (m_capInput && m_capInput->isVisible()) {
                m_capInput->setVisible(false);
            }
            return;
        }
        dt = std::min(dt, 0.05f);
        applyCapPending();
        syncCard();

        if (!getUIGlass() && bgBlurOn()) {
            if (auto* manager = GameManager::get(); manager && !manager->m_playLayer) {
                glass::g_liveTimer += dt;
                if (glass::g_liveTimer >= BLUR_REFRESH_INTERVAL) {
                    glass::g_liveTimer = 0.f;
                    glass::captureBackdrop(this, true);
                    refreshBlurBg(false);
                }
            }
        }
        if (getUIGlass()) {
            glass::step(std::min(dt, 1.f / 60.f));
            if (!isMobileHost() && m_deck) {
                glass::steerLight(
                    geode::cocos::getMousePos(),
                    m_deck->convertToWorldSpace(CCPoint(DECK_WIDTH * 0.5f, DECK_BOTTOM + DECK_VIEW_HEIGHT * 0.5f)),
                    dt
                );
            }
            if (auto* manager = GameManager::get(); manager && !manager->m_playLayer) {
                glass::g_liveTimer += dt;
                float const backdropInterval = BLUR_REFRESH_INTERVAL;
                if (glass::g_liveTimer >= backdropInterval) {
                    glass::g_liveTimer = 0.f;
                    glass::captureBackdrop(this, bgBlurOn());
                    refreshBlurBg(false);
                }
            }
        }

        if (m_tabIndY >= 0.f && std::abs(m_tabIndTarget - m_tabIndY) > 0.05f) {
            m_tabIndY += (m_tabIndTarget - m_tabIndY) * (1.f - std::exp(-16.f * dt));
            if (std::abs(m_tabIndTarget - m_tabIndY) < 0.3f) {
                m_tabIndY = m_tabIndTarget;
            }
            drawTabIndicator();
        }

        bool barsMoving = false;
        for (int index = 0; index < 3; ++index) {
            if (m_barShown[index] < 0.f) {
                continue;
            }
            float diff = m_barTarget[index] - m_barShown[index];
            if (std::abs(diff) > 0.05f) {
                m_barShown[index] += diff * (1.f - std::exp(-14.f * dt));
                if (std::abs(m_barTarget[index] - m_barShown[index]) < 0.08f) {
                    m_barShown[index] = m_barTarget[index];
                }
                barsMoving = true;
            }
        }
        if (barsMoving && m_activeTab == 1 && !m_draggingSlider) {
            refresh();
        }

        tutorialFrame(dt);
    }

    void AfterdavOverlay::beginTickEdit(int row) {
        if (row < 0 || row > 2 || !m_tickInputs[row] || (row < 2 && !customStageFor(state.stageIndex))) {
            return;
        }
        m_editingRow = row;
        m_suppressTickInput = true;
        locSet(m_tickInputs[row], "");
        m_suppressTickInput = false;
        m_tickInputs[row]->focus();
    }

    void AfterdavOverlay::endTickEdit() {
        if (m_editingRow >= 0 && m_editingRow < 3 && m_tickInputs[m_editingRow]) {
#ifdef AFTERDAV_LEGACY_GEODE
            m_tickInputs[m_editingRow]->defocus();
#else
            m_tickInputs[m_editingRow]->unfocus();
#endif
        }
        m_editingRow = -1;
    }

    void AfterdavOverlay::onCapInput(std::string const& text) {
        if (m_capSuppress || text.empty()) {
            return;
        }
        long long const raw = std::atoll(text.c_str());
        m_capPending = static_cast<int>(std::clamp<long long>(raw, 0, afterdav::unlock::CAP_CUSTOM_MAX));
        m_capPendingAt = std::chrono::steady_clock::now();
    }

    void AfterdavOverlay::applyCapPending() {
        if (m_capPending <= 0) {
            return;
        }
        if (std::chrono::steady_clock::now() - m_capPendingAt < std::chrono::milliseconds(900)) {
            return;
        }
        int const value = std::clamp(m_capPending, afterdav::unlock::CAP_CUSTOM_MIN, afterdav::unlock::CAP_CUSTOM_MAX);
        m_capPending = 0;
        m_capArmed = false;
        afterdav::unlock::setCap(value);
        say("unlock fps limit {}", value);
        m_boostSignature.clear();
        if (m_capInput) {
            m_capSuppress = true;
            locSet(m_capInput, fmt::format("{}", value));
            m_capSuppress = false;
        }
    }

    void AfterdavOverlay::onTickInput(int row, std::string const& text) {
        if (m_suppressTickInput || row < 0 || row > 2) {
            return;
        }
        if (row == 2) {
            if (orbBufferLocked() || text.empty()) {
                return;
            }
            if (m_editingRow < 0) {
                m_editingRow = row;
            }
            int const orbRaw = std::atoi(text.c_str());
            int const orbValue = std::clamp(orbRaw, 0, ORB_BUFFER_MAX);
            if (orbRaw > ORB_BUFFER_MAX && m_tickInputs[row]) {
                m_suppressTickInput = true;
                locSet(m_tickInputs[row], fmt::format("{}", orbValue));
                m_suppressTickInput = false;
            }
            if (state.orbBufferTicks == orbValue) {
                return;
            }
            bool const orbCrossedSafe = state.orbBufferTicks <= CUSTOM_TICKS_SAFE && orbValue > CUSTOM_TICKS_SAFE;
            setOrbBufferTicks(orbValue);
            refresh();
            if (orbCrossedSafe) {
                endTickEdit();
                showHighTicksPopup();
            }
            return;
        }
        auto* custom = customStageFor(state.stageIndex);
        if (!custom || text.empty()) {
            return;
        }
        if (m_editingRow < 0) {
            m_editingRow = row;
        }
        int raw = std::atoi(text.c_str());
        int value = clampCustomTicks(raw);
        if (raw > CUSTOM_TICKS_MAX && m_tickInputs[row]) {
            m_suppressTickInput = true;
            locSet(m_tickInputs[row], fmt::format("{}", value));
            m_suppressTickInput = false;
        }
        int& ticks = row == 0 ? custom->ticksAll : custom->ticksWave;
        if (ticks == value) {
            return;
        }
        bool const crossedSafe = ticks <= CUSTOM_TICKS_SAFE && value > CUSTOM_TICKS_SAFE;
        ticks = value;
        saveCustomStages();
        setStageIndex(state.stageIndex);
        if (crossedSafe) {
            endTickEdit();
            showHighTicksPopup();
        }
    }

    void AfterdavOverlay::setSliderFromX(float x) {
        if (m_sliderRow == 2) {
            if (orbBufferLocked()) {
                return;
            }
            float const orbRatio = std::clamp((x - STAGE_BAR_X) / STAGE_BAR_WIDTH, 0.f, 1.f);
            int const orbValue = std::clamp(static_cast<int>(std::lround(orbRatio * static_cast<float>(ORB_BUFFER_MAX))), 0, ORB_BUFFER_MAX);
            if (orbValue != state.orbBufferTicks) {
                state.orbBufferTicks = orbValue;
                rearmAssist();
                refresh();
            }
            return;
        }
        auto* custom = customStageFor(state.stageIndex);
        if (!custom || m_sliderRow < 0 || m_sliderRow > 1) {
            return;
        }
        float ratio = std::clamp((x - STAGE_BAR_X) / STAGE_BAR_WIDTH, 0.f, 1.f);
        int value = clampCustomTicks(static_cast<int>(std::lround(
            static_cast<float>(CUSTOM_TICKS_MIN) + ratio * static_cast<float>(CUSTOM_TICKS_MAX - CUSTOM_TICKS_MIN)
        )));
        int& ticks = m_sliderRow == 0 ? custom->ticksAll : custom->ticksWave;
        if (ticks == value) {
            return;
        }
        ticks = value;
        setStageIndex(state.stageIndex);
    }

    AfterdavOverlay::HitTarget AfterdavOverlay::hitTest(CCPoint const& point, int* stageSlot) const {
        if (logoRect().containsPoint(point)) {
            return HitTarget::Logo;
        }
        for (int tabIndex = 0; tabIndex < TAB_COUNT; ++tabIndex) {
            if (tabSlotRect(tabIndex).containsPoint(point)) {
                if (stageSlot) { *stageSlot = tabIndex; }
                return HitTarget::Tab;
            }
        }
        if (m_activeTab == 4 && m_spamWarnOpen) {
            if (spamWarnOkRect().containsPoint(point)) {
                return HitTarget::SpamWarnOk;
            }
            return HitTarget::SpamWarnCard;
        }
        if (m_activeTab == 4) {
            for (int index = 0; index < SPAM_CHIP_COUNT; ++index) {
                if (spamChipRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::SpamChip;
                }
            }
            for (int index = 0; index < SPAM_STEP_COUNT; ++index) {
                for (int which = 0; which < 2; ++which) {
                    if (spamStepBtnRect(index, which == 1).containsPoint(point)) {
                        if (stageSlot) { *stageSlot = index * 2 + which; }
                        return HitTarget::SpamStep;
                    }
                }
            }
            for (int index = 0; index < SM_COUNT; ++index) {
                for (int which = 0; which < SPAM_TILE_STEPS; ++which) {
                    if (spamTileStepRect(index, which).containsPoint(point)) {
                        if (stageSlot) { *stageSlot = index * 4 + which; }
                        return HitTarget::SpamTileStep;
                    }
                }
                if (spamTileRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::SpamTile;
                }
            }
        }
        if (m_activeTab == 7) {
            if (pathInfoRect().containsPoint(point)) {
                if (stageSlot) { *stageSlot = 0; }
                return HitTarget::PathPage;
            }
            for (int index = 0; index < PATH_CHIP_COUNT; ++index) {
                if (pathChipRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::PathChip;
                }
            }
            for (int index = 0; index < PATH_STEP_COUNT; ++index) {
                for (int which = 0; which < 2; ++which) {
                    if (pathStepBtnRect(index, which == 1).containsPoint(point)) {
                        if (stageSlot) { *stageSlot = index * 2 + which; }
                        return HitTarget::PathStep;
                    }
                }
            }
            for (int index = 0; index < PATH_MODE_COUNT; ++index) {
                for (int which = 0; which < SPAM_TILE_STEPS && m_pathPage == 0; ++which) {
                    if (pathTileStepRect(index, which).containsPoint(point)) {
                        if (stageSlot) { *stageSlot = index * 4 + which; }
                        return HitTarget::PathTileStep;
                    }
                }
                if ((m_pathPage == 0 || (m_pathPage == 1 && index == 0)) && pathTileRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::PathTile;
                }
            }
        }
        if (m_activeTab == 5) {
            for (int index = 0; index < FPS_PAGE_COUNT; ++index) {
                if (fpsSwitchRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::FpsPage;
                }
            }
        }
        if (m_activeTab == 5 && m_fpsPage == 4) {
            for (int index = 0; index < BISMUTH_TILE_COUNT; ++index) {
                if (bismuthTileRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::BismuthTile;
                }
            }
        }
        if (m_activeTab == 5 && m_fpsPage == 3) {
            for (int index = 0; index < EXTRA_TILE_COUNT; ++index) {
                if (extraTileRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index / 2; }
                    return (index % 2) == 1 ? HitTarget::ExtraSlider : HitTarget::ExtraToggle;
                }
            }
        }
        if (m_activeTab == 5 && m_fpsPage == 2) {
            for (int index = 0; index < BOOST_TILE_COUNT; ++index) {
                if (!BOOST_INFO[index] && (index < BOOST_CAP_FIRST || m_capOpen) && boostTileRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::BoostTile;
                }
            }
        }
        if (m_activeTab == 5 && m_fpsPage == 1) {
            if (simpleMasterRect().containsPoint(point)) {
                if (stageSlot) { *stageSlot = 0; }
                return HitTarget::SimpleMaster;
            }
            for (int which = 0; which < 2; ++which) {
                if (simpleBulkRect(which).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = which; }
                    return HitTarget::SimpleBulk;
                }
            }
            if (simpleShadowRect().containsPoint(point)) {
                if (stageSlot) { *stageSlot = SIMPLE_OPT_COUNT; }
                return HitTarget::SimpleOpt;
            }
            for (int index = 0; index < SIMPLE_OPT_COUNT; ++index) {
                if (simpleOptRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::SimpleOpt;
                }
            }
        }
        if (m_activeTab == 5 && m_fpsPage == 0) {
            for (int index = 0; index < FPS_CHIP_COUNT; ++index) {
                if (fpsChipRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::FpsChip;
                }
            }
            for (int which = 0; which < 2; ++which) {
                if (fpsResBtnRect(which == 1).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = which; }
                    return HitTarget::FpsRes;
                }
            }
            for (int index = 0; index < FPS_PRESET_COUNT; ++index) {
                if (fpsPresetRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::FpsPreset;
                }
            }
        }
        if (m_activeTab == 3) {
            for (int index = 0; index < MODE_TICK_COUNT; ++index) {
                for (int which = 0; which < 4; ++which) {
                    if (modeTickStepRect(index, which).containsPoint(point)) {
                        if (stageSlot) { *stageSlot = index * 4 + which; }
                        return HitTarget::ModeTick;
                    }
                }
                if (modeTickCellRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::ModeTickReset;
                }
            }
            if (modeTicksAutoRect().containsPoint(point)) {
                return HitTarget::ModeTicksAuto;
            }
        }
        if (m_activeTab == 2 && creditsRect().containsPoint(point)) {
            return HitTarget::Credits;
        }
        if (m_activeTab == 2 && m_floatToggleButton && floatToggleRect().containsPoint(point)) {
            return HitTarget::FloatToggle;
        }
        if (m_activeTab == 2 && m_floatLookButton && floatLookRect().containsPoint(point)) {
            return HitTarget::FloatLook;
        }
        if (m_activeTab == 2 && m_clickSoundButton && clickSoundRect().containsPoint(point)) {
            return HitTarget::ClickSoundToggle;
        }
        if (m_activeTab == 2 && m_soundLibraryButton && soundLibraryRect().containsPoint(point)) {
            return HitTarget::SoundLibrary;
        }
        if (m_activeTab == 2) {
            for (int index = 0; index < THEME_COUNT; ++index) {
                if (swatchRect(index).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::Theme;
                }
            }
            for (int cell = 1; cell < SETTINGS_STEP_CELL_COUNT; ++cell) {
                for (int which = 0; which < 2; ++which) {
                    if (settingsStepRect(cell, which == 1).containsPoint(point)) {
                        if (stageSlot) { *stageSlot = (cell - 1) * 2 + which; }
                        return HitTarget::SettingsStep;
                    }
                }
            }
            for (int cell = 0; cell < SETTINGS_CELL_COUNT; ++cell) {
                if (settingsCellRect(cell).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = cell; }
                    return HitTarget::SettingsRow;
                }
            }
        }
        if (m_activeTab == 2) {
            if (configButtonRect(0).containsPoint(point)) {
                if (stageSlot) { *stageSlot = 0; }
                return HitTarget::ImportConfig;
            }
            if (configButtonRect(1).containsPoint(point)) {
                if (stageSlot) { *stageSlot = 1; }
                return HitTarget::ExportConfig;
            }
            if (configButtonRect(2).containsPoint(point)) {
                if (stageSlot) { *stageSlot = 2; }
                return HitTarget::ReplayTutorial;
            }
            if (configButtonRect(3).containsPoint(point)) {
                if (stageSlot) { *stageSlot = 3; }
                return HitTarget::CopyDiagnostics;
            }
        }
        if (CCRect(HELP_X, HELP_Y, HELP_W, DISMISS_HEIGHT).containsPoint(point)) {
            return HitTarget::Help;
        }
        if (langButtonRect().containsPoint(point)) {
            return HitTarget::Lang;
        }
        if (miniButtonRect().containsPoint(point)) {
            return HitTarget::Mini;
        }
        if (prefsButtonRect().containsPoint(point)) {
            return HitTarget::Prefs;
        }
        if (CCRect(DISMISS_X, DISMISS_Y, DISMISS_WIDTH, DISMISS_HEIGHT).containsPoint(point)) {
            return HitTarget::Dismiss;
        }
        if (m_activeTab == 0 && safeModeRect().containsPoint(point)) {
            return HitTarget::SafeMode;
        }
        if (m_activeTab == 0 && logExpandRect().containsPoint(point)) {
            return HitTarget::LogExpand;
        }
        if (m_activeTab == 0 && CCRect(COPY_X, COPY_Y, COPY_WIDTH, COPY_HEIGHT).containsPoint(point)) {
            return HitTarget::CopyLog;
        }
        if (m_activeTab == 0 && logPaneRect().containsPoint(point)) {
            return HitTarget::LogPane;
        }
        if (m_activeTab == 1) {
            for (int index = 0; index < stageTotalCount(); ++index) {
                if (stageSlotRect(index).containsPoint(point)) {
                    if (stageSlot) {
                        *stageSlot = index;
                    }
                    return HitTarget::StageSlot;
                }
            }
        }
        if (m_activeTab == 2 && creditsRect().containsPoint(point)) {
            return HitTarget::Credits;
        }
        if (m_activeTab == 2 && m_floatToggleButton && floatToggleRect().containsPoint(point)) {
            return HitTarget::FloatToggle;
        }
        if (m_activeTab == 2 && m_floatLookButton && floatLookRect().containsPoint(point)) {
            return HitTarget::FloatLook;
        }
        if (m_activeTab == 2 && m_clickSoundButton && clickSoundRect().containsPoint(point)) {
            return HitTarget::ClickSoundToggle;
        }
        if (m_activeTab == 2 && m_soundLibraryButton && soundLibraryRect().containsPoint(point)) {
            return HitTarget::SoundLibrary;
        }
        if (m_activeTab == 1) {
            for (int cell = 0; cell < 2; ++cell) {
                if (yesNoRect(STAGE_TIMING_ORB_Y, cell).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = cell; }
                    return HitTarget::OrbToggle;
                }
            }
            if (!orbBufferLocked() && tickValueRect(2).containsPoint(point)) {
                if (stageSlot) { *stageSlot = 2; }
                return HitTarget::TickField;
            }
            if (!orbBufferLocked() && tickSliderRect(2).containsPoint(point)) {
                if (stageSlot) { *stageSlot = 2; }
                return HitTarget::TickSlider;
            }
            for (int which = 0; which < 4; ++which) {
                if (!orbBufferLocked() && tickButtonRect(2, which).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = 2 * 4 + which; }
                    return HitTarget::TickAdjust;
                }
            }
            for (int index = 0; index < 2 + DHT_STAGE_COUNT; ++index) {
                if ((index < 2 ? yesNoRect(STAGE_TIMING_DHT_Y, index) : dhtStageRect(index - 2)).containsPoint(point)) {
                    if (stageSlot) { *stageSlot = index; }
                    return HitTarget::Dht;
                }
            }
            if (!isMobileHost() && stageKeyRect().containsPoint(point)) {
                return HitTarget::StageKey;
            }
            if (configsRect().containsPoint(point)) {
                return HitTarget::Configs;
            }
            if (customAddRect().containsPoint(point)) {
                return HitTarget::StageAdd;
            }
            if (customStageFor(state.stageIndex)) {
                if (customRemoveRect().containsPoint(point)) {
                    return HitTarget::CustomRemove;
                }
                for (int row = 0; row < 2; ++row) {
                    if (tickValueRect(row).containsPoint(point)) {
                        if (stageSlot) { *stageSlot = row; }
                        return HitTarget::TickField;
                    }
                }
                for (int row = 0; row < 2; ++row) {
                    if (tickSliderRect(row).containsPoint(point)) {
                        if (stageSlot) { *stageSlot = row; }
                        return HitTarget::TickSlider;
                    }
                }
                for (int row = 0; row < 2; ++row) {
                    for (int which = 0; which < 4; ++which) {
                        if (tickButtonRect(row, which).containsPoint(point)) {
                            if (stageSlot) { *stageSlot = row * 4 + which; }
                            return HitTarget::TickAdjust;
                        }
                    }
                }
            }
        }
        return HitTarget::None;
    }

    CCNode* AfterdavOverlay::nodeForTarget(HitTarget target) const {
        switch (target) {
            case HitTarget::Dismiss: return m_dismissButton;
            case HitTarget::Lang: return m_langButton;
            case HitTarget::Prefs: return m_prefsButton;
            case HitTarget::Mini: return m_miniButton;
            case HitTarget::Help: return m_helpButton;
            case HitTarget::StageBack: return m_stageBackButton;
            case HitTarget::StageForward: return m_stageForwardButton;
            case HitTarget::CopyLog: return m_copyButton;
            case HitTarget::LogExpand: return m_logExpandButton;
            case HitTarget::SafeMode: return m_safeModeButton;
            case HitTarget::Terminal: return m_terminalButton;
            case HitTarget::ImportConfig: return m_importButton;
            case HitTarget::ExportConfig: return m_exportButton;
            case HitTarget::ReplayTutorial: return m_tutorialButton;
            case HitTarget::CopyDiagnostics: return m_diagnosticsButton;
            case HitTarget::Credits: return m_creditsButton;
            case HitTarget::FloatToggle: return m_floatToggleButton;
            case HitTarget::FloatLook: return m_floatLookButton;
            case HitTarget::ClickSoundToggle: return m_clickSoundButton;
            case HitTarget::SoundLibrary: return m_soundLibraryButton;
            default: return nullptr;
        }
    }

    static void findPressLabel(CCNode* parent, CCPoint const& world, CCNode*& best, float& bestScore) {
        for (auto* child : CCArrayExt<CCNode*>(parent->getChildren())) {
            if (!child->isVisible()) {
                continue;
            }
            if (typeinfo_cast<CCLabelBMFont*>(child)) {
                CCPoint const position = parent->convertToWorldSpace(child->getPosition());
                float const dx = std::fabs(position.x - world.x);
                float const dy = std::fabs(position.y - world.y);
                float const score = dx * 0.25f + dy;
                if (dx <= 60.f && dy <= 16.f && score < bestScore) {
                    best = child;
                    bestScore = score;
                }
            }
            else {
                findPressLabel(child, world, best, bestScore);
            }
        }
    }

    void AfterdavOverlay::pressTarget(HitTarget target, CCPoint const& world) {
        m_pressedNode = nodeForTarget(target);
        if (!m_pressedNode && m_deck && target != HitTarget::Outside && target != HitTarget::TickField
            && target != HitTarget::LogPane && target != HitTarget::ExtraSlider) {
            float bestScore = 1000.f;
            findPressLabel(m_deck, world, m_pressedNode, bestScore);
        }
        if (!m_pressedNode) {
            return;
        }
        if (m_pressedNode != m_scaleNode || !m_pressedNode->numberOfRunningActions()) {
            m_scaleBase = m_pressedNode->getScale();
            m_scaleNode = m_pressedNode;
        }
        m_pressedNode->stopAllActions();
        m_pressedNode->runAction(CCEaseOut::create(CCScaleTo::create(animTime(0.06f), m_scaleBase * 1.08f), 2.f));
    }

    void AfterdavOverlay::restorePressed() {
        glass::release();
        if (m_pressedNode) {
            m_pressedNode->stopAllActions();
            m_pressedNode->runAction(CCSequence::create(
                CCScaleTo::create(0.f, m_scaleBase * 1.08f),
                CCEaseBackOut::create(CCScaleTo::create(animTime(0.12f), m_scaleBase)),
                nullptr));
            m_pressedNode = nullptr;
        }
    }

    void AfterdavOverlay::performTarget(HitTarget target) {
        if (target == HitTarget::Tab) {
            playUiSound("afterdav-ui-tab.wav");
        }
        else if (target == HitTarget::Dismiss) {
            playUiSound("afterdav-ui-close.wav");
        }
        else if (target != HitTarget::None) {
            playUiSound("afterdav-ui-tap.wav");
        }

        if (target == HitTarget::Lang) {
            std::string const current = Mod::get()->getSettingValue<std::string>("ui-language");
            std::string next = current == "en" ? "es" : "en";
            Mod::get()->setSettingValue<std::string>("ui-language", next);
            rebuildDeck();
            return;
        }

        if (target == HitTarget::Help) {
            showTabHelp(m_activeTab);
            return;
        }

        if (target == HitTarget::Mini) {
            Mod::get()->setSettingValue<bool>(MINI_MODE_KEY, true);
            closePanel();
            return;
        }

        if (target == HitTarget::Tab) {
            if (m_pressedStageSlot >= 0 && m_pressedStageSlot < TAB_COUNT) {
                if (m_tabOrder[m_pressedStageSlot] == 6) {
                    std::string const lang = Mod::get()->getSettingValue<std::string>("ui-language");
                    bool const spanish = lang == "es";
                    ccColor3B const accent = accentColor();
                    Loader::get()->queueInMainThread([spanish, accent] {
                        toggleAfterdavPanel();
                        afterdav::versions::open(spanish, accent);
                    });
                    return;
                }
                m_activeTab = m_tabOrder[m_pressedStageSlot];
                applyTab();
                refresh();
            }
            return;
        }

        if (target == HitTarget::Theme) {
            if (m_pressedStageSlot >= 0 && m_pressedStageSlot < THEME_COUNT) {
                applyTheme(m_pressedStageSlot);
            }
            return;
        }

        if (target == HitTarget::ImportConfig) {
            importConfig();
            return;
        }

        if (target == HitTarget::ExportConfig) {
            exportConfig();
            return;
        }

        if (target == HitTarget::CopyDiagnostics) {
            bool const ok = copyDiagnosticsToClipboard();
            setConfigStatus(ok ? "diagnostics copied" : "diagnostics failed", ok);
            return;
        }

        if (target == HitTarget::SpamWarnOk) {
            closeSpamWarn();
            return;
        }
        if (target == HitTarget::SpamWarnCard) {
            return;
        }
        if (target == HitTarget::SpamChip || target == HitTarget::SpamStep || target == HitTarget::SpamTile || target == HitTarget::SpamTileStep) {
            auto* mod = Mod::get();
            int const slot = m_pressedStageSlot;
            if (target == HitTarget::SpamChip && slot >= 0 && slot < SPAM_CHIP_COUNT) {
                static char const* const chipKeys[SPAM_CHIP_COUNT] = { "spam-enabled", "spam-quick-start", "spam-go-straight", "spam-match-speed" };
                mod->setSettingValue<bool>(chipKeys[slot], !mod->getSettingValue<bool>(chipKeys[slot]));
            }
            else if (target == HitTarget::SpamStep && slot >= 0 && slot < SPAM_STEP_COUNT * 2) {
                int const index = slot / 2;
                bool const plus = (slot % 2) == 1;
                if (index == 3) {
                    static char const* const paths[3] = { "level", "up", "down" };
                    auto current = mod->getSettingValue<std::string>("spam-wave-path");
                    int at = current == "up" ? 1 : (current == "down" ? 2 : 0);
                    at = (at + (plus ? 1 : 2)) % 3;
                    mod->setSettingValue<std::string>("spam-wave-path", paths[at]);
                }
                else {
                    static char const* const keys[3] = { "spam-trigger-cps", "spam-hold-percent", "spam-wave-angle" };
                    static int const lows[3] = { SPAM_TRIGGER_MIN, 10, 5 };
                    static int const highs[3] = { SPAM_TRIGGER_MAX, 90, 35 };
                    static int const steps[3] = { 1, 5, 5 };
                    int value = spamIntSetting(keys[index]) + (plus ? steps[index] : -steps[index]);
                    mod->setSettingValue<int64_t>(keys[index], std::clamp(value, lows[index], highs[index]));
                }
            }
            else if (target == HitTarget::SpamTile && slot >= 0 && slot < SM_COUNT) {
                auto key = spamKey("spam-mode-", static_cast<SpamMode>(slot));
                mod->setSettingValue<bool>(key, !mod->getSettingValue<bool>(key));
            }
            else if (target == HitTarget::SpamTileStep && slot >= 0 && slot < SM_COUNT * SPAM_TILE_STEPS) {
                auto key = spamKey("spam-cps-", static_cast<SpamMode>(slot / SPAM_TILE_STEPS));
                int const before = spamIntSetting(key.c_str());
                int const after = std::clamp(before + SPAM_TILE_STEP_SIZE[slot % SPAM_TILE_STEPS], SPAM_CPS_MIN, SPAM_CPS_MAX);
                mod->setSettingValue<int64_t>(key, after);
                if (before < SPAM_LAG_CPS && after >= SPAM_LAG_CPS) {
                    openSpamWarn(after);
                }
            }
            spamReadSettings();
            refreshSpam();
            return;
        }

        if (target == HitTarget::PathPage) {
            m_pathPage = (m_pathPage + 1) % 3;
            refreshPath();
            return;
        }

        if (target == HitTarget::PathChip || target == HitTarget::PathStep || target == HitTarget::PathTile || target == HitTarget::PathTileStep) {
            auto* mod = Mod::get();
            int const slot = m_pressedStageSlot;
            if (target == HitTarget::PathChip && slot >= 0 && slot < PATH_CHIP_COUNT) {
                static char const* const chipKeys[PATH_CHIP_COUNT] = { "path-enabled", "path-human", "path-safe", "path-quick-start" };
                static char const* const moreKeys[PATH_CHIP_COUNT] = { "path-portals", "path-steady", "path-light", "path-orbs" };
                static char const* const lastKeys[PATH_CHIP_COUNT] = { "path-arm", "path-prewarm", "path-max", "path-keep" };
                char const* key = m_pathPage == 2 ? lastKeys[slot] : (m_pathPage == 1 ? moreKeys[slot] : chipKeys[slot]);
                mod->setSettingValue<bool>(key, !mod->getSettingValue<bool>(key));
            }
            else if (target == HitTarget::PathStep && slot >= 0 && slot < PATH_STEP_COUNT * 2) {
                int const index = slot / 2;
                bool const plus = (slot % 2) == 1;
                if (m_pathPage == 2) {
                    static char const* const keys[5] = { "path-early", "path-arm-clicks", "path-grace", "path-retry", "path-turn-gap" };
                    static int const lows[5] = { -20, 1, 100, 100, 0 };
                    static int const highs[5] = { 30, 4, 2000, 2000, 6 };
                    static int const steps[5] = { 5, 1, 100, 100, 1 };
                    int const value = spamIntSetting(keys[index]) + (plus ? steps[index] : -steps[index]);
                    mod->setSettingValue<int64_t>(keys[index], std::clamp(value, lows[index], highs[index]));
                }
                else if (m_pathPage == 1) {
                    static char const* const keys[5] = { "path-wave-sight", "path-ship-sight", "path-extra-gap", "path-level-band", "path-budget" };
                    static int const lows[5] = { 50, 50, 0, 2, 1 };
                    static int const highs[5] = { 200, 200, 10, 40, 8 };
                    static int const steps[5] = { 10, 10, 1, 2, 1 };
                    int const value = spamIntSetting(keys[index]) + (plus ? steps[index] : -steps[index]);
                    mod->setSettingValue<int64_t>(keys[index], std::clamp(value, lows[index], highs[index]));
                }
                else if (index == 4) {
                    static char const* const walls[3] = { "close", "normal", "far" };
                    auto current = mod->getSettingValue<std::string>("path-wall");
                    int at = current == "close" ? 0 : (current == "far" ? 2 : 1);
                    at = (at + (plus ? 1 : 2)) % 3;
                    mod->setSettingValue<std::string>("path-wall", walls[at]);
                }
                else {
                    static char const* const keys[4] = { "path-trigger-cps", "path-strength", "path-tremble", "path-jitter" };
                    static int const lows[4] = { dvpath::TRIGGER_MIN, dvpath::STRENGTH_MIN, 0, 0 };
                    static int const highs[4] = { dvpath::TRIGGER_MAX, dvpath::STRENGTH_MAX, dvpath::TREMBLE_MAX, dvpath::JITTER_MAX };
                    static int const steps[4] = { 1, 1, 5, 1 };
                    int const value = spamIntSetting(keys[index]) + (plus ? steps[index] : -steps[index]);
                    mod->setSettingValue<int64_t>(keys[index], std::clamp(value, lows[index], highs[index]));
                }
            }
            else if (target == HitTarget::PathTile && slot >= 0 && slot < PATH_MODE_COUNT) {
                auto key = m_pathPage == 1 ? std::string("path-deep") : pathModeSetting("path-mode-", slot);
                mod->setSettingValue<bool>(key, !mod->getSettingValue<bool>(key));
            }
            else if (target == HitTarget::PathTileStep && slot >= 0 && slot < PATH_MODE_COUNT * SPAM_TILE_STEPS) {
                auto key = pathModeSetting("path-cps-", slot / SPAM_TILE_STEPS);
                int const before = spamIntSetting(key.c_str());
                mod->setSettingValue<int64_t>(key, std::clamp(before + SPAM_TILE_STEP_SIZE[slot % SPAM_TILE_STEPS], dvpath::CPS_MIN, dvpath::CPS_MAX));
            }
            spamReadSettings();
            refreshPath();
            return;
        }

        if (target == HitTarget::ExtraToggle) {
            int const slot = m_pressedStageSlot;
            if (slot >= 0 && slot < EXTRA_ROW_COUNT) {
                extraRowToggle(slot);
                say("extra {} {}", slot + 1, extraRowOn(slot) ? "on" : "off");
            }
            refreshFps();
            return;
        }

        if (target == HitTarget::BoostTile) {
            int const slot = m_pressedStageSlot;
            if (slot >= BOOST_CAP_FIRST && slot < BOOST_TILE_COUNT) {
                int const value = CAP_VALUES[slot - BOOST_CAP_FIRST];
                if (value == afterdav::unlock::CAP_AGGRESSIVE && !m_capArmed && afterdav::unlock::cap() != value) {
                    m_capArmed = true;
                }
                else {
                    m_capArmed = false;
                    afterdav::unlock::setCap(value);
                    say("unlock fps limit {}", value);
                }
            }
            switch (slot) {
                case BOOST_GEAR:
                    m_capOpen = !m_capOpen;
                    m_capArmed = false;
                    break;
                case 11: {
                    bool const next = !afterdav::unlock::userOn();
                    afterdav::unlock::set(next);
                    say("unlock fps {}", next ? "on" : "off");
                    break;
                }
                case 0: {
                    bool const next = !fps::extrapolation();
                    fps::setExtrapolation(next);
                    say("frame extrapolation {}", next ? "on" : "off");
                    break;
                }
                case 1: {
                    int const ratio = fps::extrapolationRatio();
                    fps::setExtrapolationRatio(ratio >= fps::EXTRAP_RATIO_MAX ? fps::EXTRAP_RATIO_MIN : ratio + 1);
                    break;
                }
                case 2:
                    fps::setExtrapolationAuto(!fps::extrapolationAuto());
                    break;
                case 3: {
                    bool const next = !fps::dynamicResolution();
                    fps::setDynamicResolution(next);
                    say("dynamic resolution {}", next ? "on" : "off");
                    break;
                }
                case 4: {
                    int const floorValue = fps::dynamicFloor() + fps::DYNAMIC_FLOOR_STEP;
                    fps::setDynamicFloor(floorValue > fps::DYNAMIC_FLOOR_MAX ? fps::DYNAMIC_FLOOR_MIN : floorValue);
                    break;
                }
                case 6: {
                    bool const next = !turbo::budgetOn();
                    turbo::setBudget(next);
                    say("particle budget {}", next ? "on" : "off");
                    break;
                }
                case 7: {
                    int const limit = turbo::budgetLimit();
                    int next = BOOST_LIMITS[0];
                    for (int value : BOOST_LIMITS) {
                        if (value > limit) {
                            next = value;
                            break;
                        }
                    }
                    turbo::setBudgetLimit(next);
                    break;
                }
                case 9: {
                    bool const next = !turbo::liteOn();
                    turbo::setLite(next);
                    say("auto lite {}", next ? "on" : "off");
                    break;
                }
                default:
                    break;
            }
            refreshFps();
            return;
        }

        if (target == HitTarget::FpsPage || target == HitTarget::SimpleMaster || target == HitTarget::SimpleBulk || target == HitTarget::SimpleOpt) {
            int const slot = m_pressedStageSlot;
            if (target == HitTarget::FpsPage) {
                if (slot >= 0 && slot < FPS_PAGE_COUNT) {
                    if (m_fpsPage != slot) {
                        slideIn(m_fpsPane, slot > m_fpsPage ? 60.f : -60.f, 0.f);
                    }
                    m_fpsPage = slot;
                }
            }
            else if (target == HitTarget::SimpleMaster) {
                bool const next = !simple::masterOn();
                simple::setMaster(next);
                say("simple mode {}", next ? "on" : "off");
            }
            else if (target == HitTarget::SimpleBulk) {
                if (slot == 0) {
                    simple::setAllButWave();
                }
                else if (slot == 1) {
                    simple::setNone();
                }
            }
            else if (slot == SIMPLE_OPT_COUNT) {
                bool const next = !shadow::on();
                shadow::set(next);
                say("shadow mode {}", next ? "on" : "off");
                if (next) {
                    showShadowWarning();
                }
            }
            else if (slot >= 0 && slot < SIMPLE_OPT_COUNT) {
                simple::setOption(slot, !simple::optionOn(slot));
            }
            refreshFps();
            return;
        }

        if (target == HitTarget::BismuthTile) {
            int const slot = m_pressedStageSlot;
            if (m_bismuthCfg) {
                switch (slot) {
                    case 0: bismuth::setAggressive(!bismuth::aggressiveOn()); break;
                    case 1: m_bismuthCfg = false; break;
                    case 2: bismuth::setAggressiveFlag(bismuth::Aggr::Groups, !bismuth::aggressiveFlag(bismuth::Aggr::Groups)); break;
                    case 3: bismuth::setAggressiveFlag(bismuth::Aggr::Animated, !bismuth::aggressiveFlag(bismuth::Aggr::Animated)); break;
                    case 4: bismuth::setAggressiveFlag(bismuth::Aggr::Nearby, !bismuth::aggressiveFlag(bismuth::Aggr::Nearby)); break;
                    case 5: bismuth::setAggressiveFlag(bismuth::Aggr::Deep, !bismuth::aggressiveFlag(bismuth::Aggr::Deep)); break;
                    case 6: bismuth::setTune(bismuth::Tune::Textures, !bismuth::tuneOn(bismuth::Tune::Textures)); break;
                    case 7: bismuth::setTune(bismuth::Tune::Steady, !bismuth::tuneOn(bismuth::Tune::Steady)); fps::reset(); break;
                    case 11: bismuth::setTune(bismuth::Tune::Reset, !bismuth::tuneOn(bismuth::Tune::Reset)); break;
                    case 8: bismuth::setRecheck((bismuth::recheck() + 1) % (bismuth::RECHECK_MAX + 1)); break;
                    case 9: bismuth::setAggressiveStrength(bismuth::aggressiveStrength() - bismuth::AGGR_STRENGTH_STEP); break;
                    case 10: bismuth::setAggressiveStrength(bismuth::aggressiveStrength() + bismuth::AGGR_STRENGTH_STEP); break;
                    default: break;
                }
                refreshFps();
                return;
            }
            if (slot == BISMUTH_AGGR_TILE) {
                bismuth::setAggressive(!bismuth::aggressiveOn());
                refreshFps();
                return;
            }
            if (slot == BISMUTH_GEAR_TILE) {
                m_bismuthCfg = true;
                refreshFps();
                return;
            }
            switch (slot) {
                case 0: {
                    bool const next = !bismuth::masterOn();
                    bismuth::setMaster(next);
                    fps::reset();
                    say("bismuth {}", next ? "on" : "off");
                    break;
                }
                case 1:
                    bismuth::resetDefaults();
                    fps::reset();
                    break;
                case 2: bismuth::setOption(bismuth::Opt::Divide, !bismuth::optionOn(bismuth::Opt::Divide)); fps::reset(); break;
                case 3: bismuth::setOption(bismuth::Opt::Smart, !bismuth::optionOn(bismuth::Opt::Smart)); fps::reset(); break;
                case 4: bismuth::setOption(bismuth::Opt::Uncap, !bismuth::optionOn(bismuth::Opt::Uncap)); break;
                case 5: bismuth::setOption(bismuth::Opt::Trim, !bismuth::optionOn(bismuth::Opt::Trim)); break;
                case 6: bismuth::setOption(bismuth::Opt::Cull, !bismuth::optionOn(bismuth::Opt::Cull)); break;
                case 7: bismuth::setReport(!bismuth::reportOn()); break;
                case 8: bismuth::setOption(bismuth::Opt::Dedupe, !bismuth::optionOn(bismuth::Opt::Dedupe)); break;
                case 11: bismuth::setOption(bismuth::Opt::Glow, !bismuth::optionOn(bismuth::Opt::Glow)); break;
                case 12: bismuth::setOption(bismuth::Opt::AutoRatio, !bismuth::optionOn(bismuth::Opt::AutoRatio)); fps::reset(); break;
                case 13: bismuth::setOption(bismuth::Opt::Thin, !bismuth::optionOn(bismuth::Opt::Thin)); break;
                case 14: bismuth::setOption(bismuth::Opt::Freeze, !bismuth::optionOn(bismuth::Opt::Freeze)); break;
                case BISMUTH_LIGHT_TILE: bismuth::setOption(bismuth::Opt::Light, !bismuth::optionOn(bismuth::Opt::Light)); break;
                case BISMUTH_VSYNC_TILE: {
                    bool const next = !afterdav::unlock::vsyncOn();
                    afterdav::unlock::setVsync(next);
                    say("aggressive vsync {}", next ? "on" : "off");
                    break;
                }
                case 9: bismuth::setRatio(bismuth::ratio() - 1); fps::reset(); break;
                case 10: bismuth::setRatio(bismuth::ratio() + 1); fps::reset(); break;
                default: break;
            }
            refreshFps();
            return;
        }

        if (target == HitTarget::FpsChip || target == HitTarget::FpsRes || target == HitTarget::FpsPreset) {
            int const slot = m_pressedStageSlot;
            if (target == HitTarget::FpsChip) {
                if (slot >= 0 && slot < 3) {
                    fps::setFilter(static_cast<fps::Filter>(slot));
                }
                else if (slot == 3 && fps::msaaSupported()) {
                    fps::setMsaa(!fps::msaa());
                }
            }
            else if (target == HitTarget::FpsRes && slot >= 0 && slot < 2) {
                fps::setResolution(fps::resolution() + (slot == 1 ? fps::RESOLUTION_STEP : -fps::RESOLUTION_STEP));
            }
            else if (target == HitTarget::FpsPreset && slot >= 0 && slot < FPS_PRESET_COUNT) {
                fps::setResolution(FPS_PRESETS[slot]);
            }
            refreshFps();
            return;
        }

        if (target == HitTarget::ModeTick) {
            static int const modeDeltas[4] = { -5, 5, -1, 1 };
            int const index = m_pressedStageSlot / 4;
            int const which = m_pressedStageSlot % 4;
            if (index < 0 || index >= MODE_TICK_COUNT || which < 0 || which >= 4) {
                refresh();
                return;
            }
            int const before = modeTicksAt(index);
            int const base = before > 0 ? before : stageTicksForMode(index);
            int const next = clampModeTicks(base + modeDeltas[which]);
            setModeTicksAt(index, next);
            setConfigStatus(fmt::format("{} -> {} ticks", MODE_TICK_NAMES[index], next).c_str(), true);
            refresh();
            return;
        }

        if (target == HitTarget::ModeTickReset) {
            setModeTicksAt(m_pressedStageSlot, 0);
            refresh();
            return;
        }

        if (target == HitTarget::ModeTicksAuto) {
            int const cleared = clearModeTicks();
            if (cleared > 0) {
                setConfigStatus("every mode follows the stage again", true);
            }
            refresh();
            return;
        }

        if (target == HitTarget::ReplayTutorial) {
            startTutorial();
            return;
        }

        if (target == HitTarget::Credits) {
            buildCreditsLayer();
            return;
        }

        if (target == HitTarget::FloatToggle) {
            bool const next = !Mod::get()->getSettingValue<bool>("mobile-floating-button");
            Mod::get()->setSettingValue<bool>("mobile-floating-button", next);
            if (m_floatToggleLabel) {
                locSet(m_floatToggleLabel, floatToggleText());
            }
            styleHeaderButton(m_floatToggleButton, m_floatToggleLabel, showFloatingLauncher());
            return;
        }

        if (target == HitTarget::ClickSoundToggle) {
            bool const next = !clickSoundOn();
            Mod::get()->setSettingValue<bool>("click-sound-enabled", next);
            if (m_clickSoundLabel) {
                locSet(m_clickSoundLabel, clickSoundText());
            }
            styleHeaderButton(m_clickSoundButton, m_clickSoundLabel, next);
            if (next) {
                playClickSound(true);
            }
            setConfigStatus(next ? "click sound on" : "click sound off", true);
            return;
        }

        if (target == HitTarget::SoundLibrary) {
            buildSoundLayer(true);
            return;
        }

        if (target == HitTarget::FloatLook) {
            buildPrefsLayer(1);
            return;
        }

        if (target == HitTarget::Prefs) {
            buildPrefsLayer(1);
            return;
        }

        if (target == HitTarget::SafeMode) {
            bool const next = !safeModeOn();
            setSafeMode(next);
            if (m_safeModeLabel) {
                locSet(m_safeModeLabel, safeModeText());
                m_safeModeLabel->setScale(SETTINGS_BUTTON_SCALE * 1.45f);
                fitLabelToWidth(m_safeModeLabel, SAFE_MODE_WIDTH - 16.f);
            }
            styleSafeModeButton(m_safeModeButton, m_safeModeLabel, next);
            say("safe mode {}", next ? "on" : "off");
            return;
        }

        if (target == HitTarget::LogExpand) {
            buildLogLayer();
            return;
        }

        if (target == HitTarget::SettingsStep) {
            int const slot = m_pressedStageSlot;
            if (slot >= 0 && slot < 4) {
                int const cell = 1 + slot / 2;
                bool const plus = (slot % 2) == 1;
                char const* key = cell == 1 ? "ui-panel-scale" : "ui-font-scale";
                double const low = cell == 1 ? PANEL_SCALE_MIN : FONT_SCALE_MIN;
                double const high = cell == 1 ? PANEL_SCALE_MAX : FONT_SCALE_MAX;
                double value = Mod::get()->getSettingValue<double>(key) + (plus ? 0.05 : -0.05);
                value = std::round(std::clamp(value, low, high) * 100.0) / 100.0;
                Mod::get()->setSettingValue<double>(key, value);
                rebuildDeck();
            }
            return;
        }

        if (target == HitTarget::SettingsRow) {
            int const cell = m_pressedStageSlot;
            if (cell == 0) {
                if (!potatoMode()) {
                    Mod::get()->setSettingValue<bool>("ui-glow", !getUIGlow());
                    rebuildDeck();
                }
            }
            else if (cell == 3) {
                auto* mod = Mod::get();
                bool const wasPotato = potatoMode();
                bool const wasGlass = mod->getSettingValue<bool>("ui-glass");
                if (wasPotato) {
                    mod->setSettingValue<bool>("potato-mode", false);
                    mod->setSettingValue<bool>("ui-glass", false);
                }
                else if (wasGlass) {
                    mod->setSettingValue<bool>("potato-mode", true);
                }
                else {
                    mod->setSettingValue<bool>("ui-glass", true);
                    glass::captureBackdrop(this);
                }
                say("style: {}", potatoMode() ? "potato" : (mod->getSettingValue<bool>("ui-glass") ? "glass" : "classic"));
                rebuildDeck();
            }
            return;
        }

        switch (target) {
            case HitTarget::Configs:
                afterdav::configs::open(
                    Mod::get()->getSettingValue<std::string>("ui-language") == "es",
                    accentColor(),
                    [] {
                        afterdav::configs::Core core;
                        core.stage = state.stageIndex;
                        core.orbOn = state.orbBufferEnabled;
                        core.orbTicks = state.orbBufferTicks;
                        core.dhtOn = dhtConfig().enabled;
                        core.dhtStage = dhtConfig().stage;
                        for (int mode = 0; mode < MODE_TICK_COUNT; ++mode) {
                            core.modeTicks[mode] = modeTicksAt(mode);
                        }
                        return core;
                    },
                    [](afterdav::configs::Core const& core) {
                        for (int mode = 0; mode < MODE_TICK_COUNT; ++mode) {
                            setModeTicksAt(mode, core.modeTicks[mode]);
                        }
                        setStageIndex(core.stage);
                        if (core.dhtStage >= 0) {
                            setDhtStage(core.dhtStage);
                            setDhtEnabled(core.dhtOn);
                        }
                        setOrbBufferEnabled(core.orbOn);
                        if (!orbBufferLocked()) {
                            setOrbBufferTicks(core.orbTicks);
                        }
                    }
                );
                break;
            case HitTarget::StageAdd: {
                loadCustomStages();
                if (static_cast<int>(g_customStages.size()) < CUSTOM_STAGE_LIMIT) {
                    int copyAll = state.isEnabled ? state.ticksAllModes : 8;
                    int copyWave = state.isEnabled ? state.ticksWaveMode : 8;
                    g_customStages.push_back({ clampCustomTicks(copyAll), clampCustomTicks(copyWave) });
                    saveCustomStages();
                    int const added = STAGE_TABLE_SIZE + static_cast<int>(g_customStages.size()) - 1;
                    Mod::get()->setSavedValue<int>(stageOrbKey("orb-ticks", added), -1);
                    Mod::get()->setSavedValue<int>(stageOrbKey("orb-on", added), -1);
                    rebuildDeck();
                    setStageIndex(added);
                }
                break;
            }
            case HitTarget::CustomRemove: {
                loadCustomStages();
                int custom = state.stageIndex - STAGE_TABLE_SIZE;
                if (custom >= 0 && custom < static_cast<int>(g_customStages.size())) {
                    for (int index = state.stageIndex; index < STAGE_TABLE_SIZE + static_cast<int>(g_customStages.size()) - 1; ++index) {
                        for (char const* name : { "orb-ticks", "orb-on" }) {
                            Mod::get()->setSavedValue<int>(stageOrbKey(name, index), Mod::get()->getSavedValue<int>(stageOrbKey(name, index + 1), -1));
                        }
                    }
                    g_customStages.erase(g_customStages.begin() + custom);
                    saveCustomStages();
                    int nextIndex = custom > 0 ? STAGE_TABLE_SIZE + custom - 1 : STAGE_TABLE_SIZE - 2;
                    rebuildDeck();
                    setStageIndex(nextIndex);
                }
                break;
            }
            case HitTarget::StageKey:
                beginStageKeyCapture();
                break;
            case HitTarget::Logo:
                startTutorial();
                break;
            case HitTarget::TutorialSkip:
            case HitTarget::TutorialNext:
                break;
            case HitTarget::OrbToggle:
                setOrbBufferEnabled(m_pressedStageSlot == 0);
                refresh();
                break;
            case HitTarget::TickField: {
                beginTickEdit(m_pressedStageSlot);
                break;
            }
            case HitTarget::TickSlider:
                break;
            case HitTarget::TickAdjust: {
                if (m_pressedStageSlot / 4 == 2) {
                    if (orbBufferLocked()) {
                        break;
                    }
                    static int const orbDeltas[4] = { -5, -1, 1, 5 };
                    int const orbWhich = m_pressedStageSlot % 4;
                    int const orbBefore = state.orbBufferTicks;
                    setOrbBufferTicks(orbBefore + orbDeltas[orbWhich]);
                    refresh();
                    if (orbBefore <= CUSTOM_TICKS_SAFE && state.orbBufferTicks > CUSTOM_TICKS_SAFE) {
                        showHighTicksPopup();
                    }
                    break;
                }
                if (auto* custom = customStageFor(state.stageIndex)) {
                    static int const deltas[4] = { -5, -1, 1, 5 };
                    int row = m_pressedStageSlot / 4;
                    int which = m_pressedStageSlot % 4;
                    if (row >= 0 && row < 2 && which >= 0 && which < 4) {
                        int& ticks = row == 0 ? custom->ticksAll : custom->ticksWave;
                        int const before = ticks;
                        ticks = clampCustomTicks(ticks + deltas[which]);
                        saveCustomStages();
                        setStageIndex(state.stageIndex);
                        refresh();
                        if (before <= CUSTOM_TICKS_SAFE && ticks > CUSTOM_TICKS_SAFE) {
                            showHighTicksPopup();
                        }
                    }
                }
                break;
            }
            case HitTarget::Dismiss:
                closePanel();
                break;
            case HitTarget::CopyLog:
                copyLog();
                break;
            case HitTarget::Terminal:
                toggleTerminal();
                closePanel();
                break;
            case HitTarget::StageSlot:
                setStageIndex(m_pressedStageSlot);
                break;
            case HitTarget::Dht:
                if (m_pressedStageSlot < 2) {
                    setDhtEnabled(m_pressedStageSlot == 0);
                }
                else {
                    setDhtStage(m_pressedStageSlot - 2);
                }
                refresh();
                break;
            default:
                break;
        }
    }

    void AfterdavOverlay::setConfigStatus(std::string const& text, bool ok) {
        if (!m_configStatusLabel) {
            return;
        }
        m_configStatusLabel->stopAllActions();
        locSet(m_configStatusLabel, text.c_str());
        m_configStatusLabel->setColor(ok ? accentColor() : warningColor());
        m_configStatusLabel->setOpacity(255);
        m_configStatusLabel->runAction(CCSequence::create(
            CCDelayTime::create(2.0f),
            CallFuncExt::create([this] {
                if (m_configStatusLabel) {
                    locSet(m_configStatusLabel, "");
                }
            }),
            nullptr
        ));
    }

    void AfterdavOverlay::exportConfig() {
        std::string text = fmt::format(
            "{{\"groundHorizonTicks\":{},\"waveHorizonTicks\":{},\"spamGapTicks\":{},"
            "\"autoReleaseWindowTicks\":{},\"orbWindowTicks\":{},\"shipMaxDelayTicks\":{},"
            "\"shipSpamGapTicks\":{},\"robotHoldTicks\":{},"
            "\"orbBufferEnabled\":{},\"orbBufferTicks\":{}}}",
            state.groundHorizonTicks,
            state.waveHorizonTicks,
            state.spamGapTicks,
            state.autoReleaseWindowTicks,
            state.orbWindowTicks,
            state.shipMaxDelayTicks,
            state.shipSpamGapTicks,
            robotHoldHistory.pick(20, 50),
            state.orbBufferEnabled ? 1 : 0,
            state.orbBufferTicks
        );
        bool ok = geode::utils::clipboard::write(text.c_str());
        setConfigStatus(ok ? "exported to clipboard" : "export failed", ok);
    }

    void AfterdavOverlay::importConfig() {
        std::string text = geode::utils::clipboard::read();
        if (text.empty()) {
            setConfigStatus("clipboard is empty", false);
            return;
        }
        if (text.find('{') == std::string::npos) {
            setConfigStatus("clipboard is not a config", false);
            return;
        }

        int value = 0;
        int applied = 0;
        if (jsonInt(text, "groundHorizonTicks", value)) {
            state.groundHorizonTicks = std::clamp(value, 48, 240);
            ++applied;
        }
        if (jsonInt(text, "waveHorizonTicks", value)) {
            state.waveHorizonTicks = std::clamp(value, 20, 160);
            ++applied;
        }
        if (jsonInt(text, "spamGapTicks", value)) {
            state.spamGapTicks = std::clamp(value, 4, 40);
            ++applied;
        }
        if (jsonInt(text, "autoReleaseWindowTicks", value)) {
            state.autoReleaseWindowTicks = std::clamp(value, 1, 32);
            ++applied;
        }
        if (jsonInt(text, "orbWindowTicks", value)) {
            state.orbWindowTicks = std::clamp(value, 1, 64);
            ++applied;
        }
        if (jsonInt(text, "shipMaxDelayTicks", value)) {
            state.shipMaxDelayTicks = std::clamp(value, 0, 16);
            ++applied;
        }
        if (jsonInt(text, "shipSpamGapTicks", value)) {
            state.shipSpamGapTicks = std::clamp(value, 2, 40);
            ++applied;
        }
        if (jsonInt(text, "robotHoldTicks", value)) {
            robotHoldHistory.add(std::clamp(value, 1, 200));
            ++applied;
        }
        if (jsonInt(text, "orbBufferEnabled", value)) {
            state.orbBufferEnabled = value != 0;
            saveOrbBuffer();
            ++applied;
        }
        if (!orbBufferLocked() && jsonInt(text, "orbBufferTicks", value)) {
            setOrbBufferTicks(value);
            ++applied;
        }

        if (applied == 0) {
            setConfigStatus("no known keys found", false);
            return;
        }

        setConfigStatus(fmt::format("imported {} values", applied), true);
        refresh();
    }

    std::vector<int>& AfterdavOverlay::modeSlots() {
    if (!m_modeSlotsLoaded) {
        m_modeSlotsLoaded = true;
        m_modeSlots.clear();
        std::string raw = Mod::get()->getSavedValue<std::string>("mode-slots", "");
        std::string piece;
        for (size_t index = 0; index <= raw.size(); ++index) {
            if (index == raw.size() || raw[index] == ',') {
                if (!piece.empty()) {
                    int value = 0;
                    for (size_t d = 0; d < piece.size(); ++d) {
                        char c = piece[d];
                        if (c >= '0' && c <= '9') { value = value * 10 + (c - '0'); }
                    }
                    m_modeSlots.push_back(std::clamp(value, 0, 7));
                }
                piece.clear();
            } else {
                piece += raw[index];
            }
        }
        if (m_modeSlots.empty()) {
            m_modeSlots = { 0, 1, 2, 3, 4, 5, 6, 7 };
        }
    }
    return m_modeSlots;
    }

    void AfterdavOverlay::saveModeSlots() {
    std::string raw;
    for (size_t index = 0; index < m_modeSlots.size(); ++index) {
        if (index > 0) { raw += ','; }
        raw += std::to_string(m_modeSlots[index]);
    }
    Mod::get()->setSavedValue<std::string>("mode-slots", raw);
    (void)Mod::get()->saveData();
    }

    void AfterdavOverlay::updateModeIcons() {
        if (!m_modeIconContainer) {
            return;
        }
        m_modeIconContainer->removeAllChildrenWithCleanup(true);
        m_modeIcons.clear();

        if (auto* iconBack = makeDrawNode()) {
            int slotCount = static_cast<int>(modeSlots().size());
            for (int index = 0; index <= slotCount; ++index) {
                bool isAdd = index == slotCount;
                drawCurvedRect(
                    iconBack,
                    CCRect(
                        MODE_ICON_STEP * static_cast<float>(index) + 3.f,
                        -MODE_ICON_SIZE * 0.5f - 4.f,
                        MODE_ICON_STEP - 6.f,
                        MODE_ICON_SIZE + 8.f
                    ),
                    5.f,
                    panelTint(isAdd ? 6 : 12),
                    color4(0, 0, 0, 0),
                    0.f
                );
            }
            m_modeIconContainer->addChild(iconBack, -1);
        }

        auto* manager = GameManager::get();
        if (!manager) {
            return;
        }

        int const frames[8] = {
            manager->getPlayerFrame(),
            manager->getPlayerShip(),
            manager->getPlayerBall(),
            manager->getPlayerBird(),
            manager->getPlayerDart(),
            manager->getPlayerRobot(),
            manager->getPlayerSpider(),
            manager->getPlayerSwing(),
        };
        IconType const types[8] = {
            IconType::Cube, IconType::Ship, IconType::Ball, IconType::Ufo,
            IconType::Wave, IconType::Robot, IconType::Spider, IconType::Swing,
        };
        ccColor3B primary = manager->colorForIdx(manager->getPlayerColor());
        ccColor3B secondary = manager->colorForIdx(manager->getPlayerColor2());

        float baseScale = MODE_ICON_SIZE / 40.f;
        auto& slots = modeSlots();
        m_modeIcons.assign(slots.size(), nullptr);
        for (int index = 0; index < static_cast<int>(slots.size()); ++index) {
            int mode = std::clamp(slots[index], 0, 7);
            auto* icon = SimplePlayer::create(1);
            if (!icon) {
                continue;
            }
            icon->updatePlayerFrame(frames[mode], types[mode]);
            icon->setColors(primary, secondary);
            icon->setAnchorPoint(CCPoint(0.5f, 0.5f));
            icon->setScale(baseScale);
            icon->setOpacity(110);
            icon->setPosition(CCPoint(MODE_ICON_STEP * (static_cast<float>(index) + 0.5f), 0.f));
            m_modeIconContainer->addChild(icon);
            m_modeIcons[index] = icon;
        }

        if (auto* plus = makeLabel("+", false, 0.62f, accentColor())) {
            plus->setAnchorPoint(CCPoint(0.5f, 0.5f));
            plus->setPosition(CCPoint(MODE_ICON_STEP * (static_cast<float>(slots.size()) + 0.5f), 0.f));
            m_modeIconContainer->addChild(plus, 2);
        }
    }

    void AfterdavOverlay::copyLog() {
        auto logs = recentLogSnapshot();
        std::string text;
        for (auto const& line : logs) {
            text += line;
            text += '\n';
        }
        if (text.empty()) {
            text = "no AfterDav activity yet\n";
        }
        bool didCopy = geode::utils::clipboard::write(text.c_str());
        if (m_copyLabel) {
            m_copyLabel->stopAllActions();
            locSet(m_copyLabel, didCopy ? "copied" : "failed");
            m_copyLabel->runAction(CCSequence::create(
                CCDelayTime::create(1.2f),
                CallFuncExt::create([this] {
                    if (m_copyLabel) {
                        locSet(m_copyLabel, "copy");
                    }
                }),
                nullptr
            ));
        }
    }

    void AfterdavOverlay::beginStageKeyCapture() {
        if (stageKeySetting(state.stageIndex).empty()) {
            return;
        }
        endTickEdit();
        restorePressed();
        g_stageKeyCapture = true;
        say("waiting for key press...");
        refresh();
    }

    void AfterdavOverlay::cancelStageKeyCapture() {
        if (!g_stageKeyCapture) {
            return;
        }
        if (!m_prefCapture.empty()) {
            cancelPrefCapture();
            return;
        }
        g_stageKeyCapture = false;
        say("key capture cancelled");
        refresh();
    }

    void AfterdavOverlay::applyStageKey(Keybind const& keybind, bool clear) {
        auto settingName = stageKeySetting(state.stageIndex);
        auto stageTitle = stageTitleAt(state.stageIndex);
        g_stageKeyCapture = false;
        if (settingName.empty()) {
            refresh();
            return;
        }
        std::vector<Keybind> bindings;
        if (!clear) {
            bindings.push_back(keybind);
        }
        if (auto setting = geode::cast::typeinfo_pointer_cast<KeybindSettingV3>(Mod::get()->getSetting(settingName))) {
            setting->setValue(bindings);
        }
        (void)Mod::get()->saveData();
        if (clear) {
            say("{} key cleared", stageTitle);
        }
        else {
            say("{} -> {}", lowercaseText(keybind.toString()), stageTitle);
        }
        refresh();
    }

    void AfterdavOverlay::pauseForPanel() {
        m_didPauseForPanel = false;
        auto* manager = GameManager::get();
        auto* gameLayer = manager ? manager->m_playLayer : nullptr;
        auto* runningScene = CCScene::get();
        if (!gameLayer || gameLayer->m_isPaused || !gameLayer->getParent() || !runningScene || typeinfo_cast<CCTransitionScene*>(runningScene)) {
            return;
        }
        m_didPauseForPanel = true;
        gameLayer->pauseGame(false);
        removePauseLayers();
        runAction(CCSequence::create(
            CCDelayTime::create(0.12f),
            CallFuncExt::create([this] {
                if (m_isOpen) {
                    removePauseLayers();
                }
            }),
            nullptr
        ));
    }

    void AfterdavOverlay::resumeFromPanel() {
        if (!m_didPauseForPanel) {
            return;
        }
        m_didPauseForPanel = false;
        removePauseLayers();
        auto* manager = GameManager::get();
        auto* gameLayer = manager ? manager->m_playLayer : nullptr;
        if (gameLayer && gameLayer->getParent() && gameLayer->m_isPaused) {
            gameLayer->resume();
        }
    }

    void AfterdavOverlay::removePauseLayers() {
        auto* scene = CCScene::get();
        if (!scene) {
            return;
        }
        for (int attempt = 0; attempt < 4; ++attempt) {
            auto* pauseLayer = findDescendant<PauseLayer>(scene);
            if (!pauseLayer) {
                break;
            }
            pauseLayer->removeFromParentAndCleanup(true);
        }
    }

    AfterdavOverlay* g_afterdavOverlay = nullptr;
    CCScene* g_afterdavOverlayScene = nullptr;

    AfterdavOverlay::~AfterdavOverlay() {
        if (g_afterdavOverlay == this) {
            g_afterdavOverlay = nullptr;
            g_afterdavOverlayScene = nullptr;
        }
    }

    AfterdavOverlay* activeAfterdavOverlay() {
        if (!g_afterdavOverlay) {
            return nullptr;
        }
        if (g_afterdavOverlayScene != CCScene::get()) {
            return nullptr;
        }
        return g_afterdavOverlay;
    }

    void detachAfterdavOverlay() {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->closePanel();
            overlay->removeFromParentAndCleanup(true);
        }
        g_afterdavOverlay = nullptr;
        g_afterdavOverlayScene = nullptr;
    }

    void refreshAfterdavOverlay() {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->refresh();
        }
    }

    void attachAllModesButton(CCScene* scene);
    void refreshPauseButtonHidden(CCScene* scene);

    constexpr int OVERLAY_TAG = fps::OVERLAY_TAG;

    AfterdavOverlay* claimSceneOverlay(CCScene* scene) {
        auto* children = scene ? scene->getChildren() : nullptr;
        if (!children) {
            return nullptr;
        }
        AfterdavOverlay* kept = nullptr;
        std::vector<CCNode*> extras;
        for (auto* child : CCArrayExt<CCNode*>(children)) {
            if (!child || child->getTag() != OVERLAY_TAG) {
                continue;
            }
            if (!kept) {
                kept = static_cast<AfterdavOverlay*>(child);
            }
            else {
                extras.push_back(child);
            }
        }
        for (auto* extra : extras) {
            extra->removeFromParentAndCleanup(true);
        }
        return kept;
    }

    void buildAfterdavOverlay(CCScene* scene) {
        if (!scene) {
            return;
        }
        if (g_afterdavOverlay && g_afterdavOverlayScene == scene) {
            return;
        }
        if (editorSceneActive(scene)) {
            g_inEditor = true;
            return;
        }
        if (typeinfo_cast<CCTransitionScene*>(scene)) {
            return;
        }
        if (auto* existing = claimSceneOverlay(scene)) {
            g_afterdavOverlay = existing;
            g_afterdavOverlayScene = scene;
            return;
        }
        static bool announcedBuild = false;
        if (!announcedBuild) {
            announcedBuild = true;
            log::info("after dav: building overlay on first scene");
        }
        auto* overlay = AfterdavOverlay::create();
        if (!overlay) {
            return;
        }
        overlay->setZOrder(9999);
        overlay->setTag(OVERLAY_TAG);
        scene->addChild(overlay);
        g_afterdavOverlay = overlay;
        g_afterdavOverlayScene = scene;
        attachAllModesButton(scene);
        static bool announcedAttach = false;
        if (!announcedAttach) {
            announcedAttach = true;
            log::info("after dav: overlay attached");
        }
    }

    void queueOverlayBuild(CCScene* scene, int attempts) {
        Loader::get()->queueInMainThread([scene, attempts] {
            auto* runningScene = CCScene::get();
            if (!runningScene) {
                return;
            }
            if (runningScene != scene) {
                if (attempts < 120) {
                    queueOverlayBuild(scene, attempts + 1);
                }
                return;
            }
            buildAfterdavOverlay(runningScene);
        });
    }

    void attachAfterdavOverlay(CCScene* scene) {
        if (!scene) {
            return;
        }
        if (g_afterdavOverlay && g_afterdavOverlayScene == scene) {
            return;
        }
        queueOverlayBuild(scene, 0);
    }

    void ensureAfterdavOverlay() {
        attachAfterdavOverlay(CCScene::get());
    }

    void scheduleAfterdavOverlay(CCNode* host) {
        if (!host) {
            return;
        }
        host->runAction(CCSequence::create(
            CCDelayTime::create(animTime(0.15f)),
            CallFuncExt::create([] {
                ensureAfterdavOverlay();
            }),
            nullptr
        ));
    }

    void toggleAfterdavPanel() {
        if (inEditor() || g_stageKeyCapture) {
            return;
        }
        auto* scene = CCScene::get();
        if (!scene || typeinfo_cast<CCTransitionScene*>(scene)) {
            return;
        }
        auto* overlay = activeAfterdavOverlay();
        if (!overlay) {
            buildAfterdavOverlay(scene);
            overlay = activeAfterdavOverlay();
        }
        if (overlay) {
            overlay->togglePanel();
        }
    }

    void restoreObjects();

    void clearGhostObjectRefs(PlayerObject* ghostPlayer) {
        if (!ghostPlayer) {
            return;
        }
        auto clearPointer = [](auto& field) {
            if constexpr (std::is_pointer_v<std::remove_reference_t<decltype(field)>>) {
                field = nullptr;
            }
        };
        clearPointer(ghostPlayer->m_lastGroundObject);
        clearPointer(ghostPlayer->m_preLastGroundObject);
        clearPointer(ghostPlayer->m_maybeLastGroundObject);
        clearPointer(ghostPlayer->m_collidedObject);
        clearPointer(ghostPlayer->m_objectSnappedTo);
        clearPointer(ghostPlayer->m_currentSlope);
        clearPointer(ghostPlayer->m_currentSlope2);
        clearPointer(ghostPlayer->m_currentPotentialSlope);
        clearPointer(ghostPlayer->m_dashRing);
        clearPointer(ghostPlayer->m_touchedRing);
        clearPointer(ghostPlayer->m_touchedPad);
        clearPointer(ghostPlayer->m_lastActivatedPortal);
    }

    void dropGhosts() {
        restoreObjects();
        for (auto** ghostSlot : { &state.ghostPlayer1, &state.ghostPlayer2 }) {
            if (*ghostSlot) {
                clearGhostObjectRefs(*ghostSlot);
                (*ghostSlot)->removeFromParentAndCleanup(true);
                (*ghostSlot)->release();
                *ghostSlot = nullptr;
            }
        }
        if (state.ghostRenderLayer) {
            state.ghostRenderLayer->removeAllChildrenWithCleanup(true);
            state.ghostRenderLayer->release();
            state.ghostRenderLayer = nullptr;
        }
        state.ghostOwner = nullptr;
        state.isSimulating = false;
        state.isInjecting = false;
        state.rapidInputTicks = 0;
        state.wasAutoReleased = false;
        state.ghostLayerBaseIndex = 0;
        state.pathDrawNode = nullptr;
        resetPending();
    }

    PlayerObject* makeGhost(PlayLayer* gameLayer) {
        if (!state.ghostRenderLayer) {
            state.ghostRenderLayer = CCLayer::create();
            if (!state.ghostRenderLayer) {
                return nullptr;
            }
            state.ghostRenderLayer->retain();
        }
        auto* ghostPlayer = PlayerObject::create(1, 1, gameLayer, state.ghostRenderLayer, true);
        if (!ghostPlayer) {
            return nullptr;
        }
        ghostPlayer->retain();
        ghostPlayer->setPosition(CCPoint(0.f, 105.f));
        ghostPlayer->setVisible(false);
        ghostPlayer->m_playEffects = false;
        ghostPlayer->unscheduleUpdate();
        ghostPlayer->stopAllActions();
        state.ghostRenderLayer->addChild(ghostPlayer);
        return ghostPlayer;
    }

    void sweepGhostLayer() {
        if (!state.ghostRenderLayer) {
            return;
        }
        auto* childArray = state.ghostRenderLayer->getChildren();
        while (childArray && childArray->count() > state.ghostLayerBaseIndex) {
            auto* childNode = static_cast<CCNode*>(childArray->lastObject());
            if (!childNode) {
                break;
            }
            auto const countBefore = childArray->count();
            state.ghostRenderLayer->removeChild(childNode, true);
            childArray = state.ghostRenderLayer->getChildren();
            if (childArray && childArray->count() >= countBefore) {
                break;
            }
        }
    }

    void sendButton(PlayLayer* gameLayer, bool isDown, bool silent = false) {
        if (!gameLayer) {
            return;
        }
        state.isInjecting = true;
        state.hasAppliedInput = isDown;
        if (silent) {
            g_silentUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
        }
        gameLayer->handleButton(isDown, 1, state.isFirstPlayer);
        state.isInjecting = false;
    }

    void pressGhost(PlayerObject* ghostPlayer, bool isDown, bool allowsOrbBoost = false) {
        (ghostPlayer == state.ghostPlayer1 ? state.isHeld1 : state.isHeld2) = isDown;
        if (isDown) {
            state.inOrbBoost = true;
            state.orbBoostAllowed = allowsOrbBoost;
            ghostPlayer->pushButton(PlayerButton::Jump);
            state.inOrbBoost = false;
            state.orbBoostAllowed = false;
        }
        else {
            ghostPlayer->releaseButton(PlayerButton::Jump);
        }
    }

    void copyState(PlayerObject* ghostPlayer, PlayerObject* realPlayer) {
        ghostPlayer->setVisible(false);
        if (state.fullSimulationState) {
            clearGhostObjectRefs(ghostPlayer);
        }
        ghostPlayer->resetTouchedRings(true);
        ghostPlayer->copyAttributes(realPlayer);
        ghostPlayer->m_playEffects = false;
        ghostPlayer->setScale(realPlayer->getScale());
        ghostPlayer->setContentSize(realPlayer->getContentSize());
        ghostPlayer->m_width = realPlayer->m_width;
        ghostPlayer->m_height = realPlayer->m_height;
        ghostPlayer->m_gravityMod = realPlayer->m_gravityMod;
        ghostPlayer->m_isOnGround = realPlayer->m_isOnGround;
        ghostPlayer->m_isUpsideDown = realPlayer->m_isUpsideDown;
        ghostPlayer->m_vehicleSize = realPlayer->m_vehicleSize;
        ghostPlayer->m_playerSpeed = realPlayer->m_playerSpeed;
        ghostPlayer->m_isDashing = realPlayer->m_isDashing;
        ghostPlayer->m_lastActivatedPortal = realPlayer->m_lastActivatedPortal;
        if (state.ghostHorizontalShift != 0.f) {

            CCPoint position = realPlayer->getPosition();
            position.x += state.ghostHorizontalShift;
            ghostPlayer->setPosition(position);
            ghostPlayer->m_position = position;
        }

        ghostPlayer->m_holdingButtons = realPlayer->m_holdingButtons;
        ghostPlayer->m_jumpBuffered = realPlayer->m_jumpBuffered;
        ghostPlayer->m_wasJumpBuffered = realPlayer->m_wasJumpBuffered;
        ghostPlayer->m_stateJumpBuffered = realPlayer->m_stateJumpBuffered;
        ghostPlayer->m_stateRingJump = realPlayer->m_stateRingJump;
        ghostPlayer->m_stateRingJump2 = realPlayer->m_stateRingJump2;
        ghostPlayer->m_wasRobotJump = realPlayer->m_wasRobotJump;
        ghostPlayer->m_touchedRing = realPlayer->m_touchedRing;
        ghostPlayer->m_touchedPad = realPlayer->m_touchedPad;
        ghostPlayer->m_touchedGravityPortal = realPlayer->m_touchedGravityPortal;

#ifndef AFTERDAV_LEGACY_GEODE
        ghostPlayer->m_usedRings = realPlayer->m_usedRings;
#endif
        ghostPlayer->m_touchedRings = realPlayer->m_touchedRings;
        ghostPlayer->m_hasEverHitRing = realPlayer->m_hasEverHitRing;
        ghostPlayer->m_hasEverJumped = realPlayer->m_hasEverJumped;
        ghostPlayer->m_touchedCustomRing = realPlayer->m_touchedCustomRing;
        if (ghostPlayer->m_touchingRings && realPlayer->m_touchingRings) {
            ghostPlayer->m_touchingRings->removeAllObjects();
            for (auto* ring : CCArrayExt<RingObject*>(realPlayer->m_touchingRings)) {
                ghostPlayer->m_touchingRings->addObject(ring);
            }
        }
        if (!state.fullSimulationState) {
            return;
        }

        ghostPlayer->m_isShip = realPlayer->m_isShip;
        ghostPlayer->m_isBird = realPlayer->m_isBird;
        ghostPlayer->m_isBall = realPlayer->m_isBall;
        ghostPlayer->m_isDart = realPlayer->m_isDart;
        ghostPlayer->m_isRobot = realPlayer->m_isRobot;
        ghostPlayer->m_isSpider = realPlayer->m_isSpider;
        ghostPlayer->m_isSwing = realPlayer->m_isSwing;
        ghostPlayer->m_isGoingLeft = realPlayer->m_isGoingLeft;
        ghostPlayer->m_isSideways = realPlayer->m_isSideways;
        ghostPlayer->m_reverseSync = realPlayer->m_reverseSync;
        ghostPlayer->m_reverseRelated = realPlayer->m_reverseRelated;
        ghostPlayer->m_maybeReverseSpeed = realPlayer->m_maybeReverseSpeed;
        ghostPlayer->m_maybeReverseAcceleration = realPlayer->m_maybeReverseAcceleration;
        ghostPlayer->m_speedMultiplier = realPlayer->m_speedMultiplier;
        ghostPlayer->m_gravity = realPlayer->m_gravity;
        ghostPlayer->m_yStart = realPlayer->m_yStart;
        ghostPlayer->m_fixGravityBug = realPlayer->m_fixGravityBug;
        ghostPlayer->m_fixRobotJump = realPlayer->m_fixRobotJump;
        ghostPlayer->m_enable22Changes = realPlayer->m_enable22Changes;
        ghostPlayer->m_enableImpulseFix = realPlayer->m_enableImpulseFix;
        ghostPlayer->m_totalTime = realPlayer->m_totalTime;

        ghostPlayer->m_lastPosition = realPlayer->m_lastPosition;
        ghostPlayer->m_yVelocity = realPlayer->m_yVelocity;
        ghostPlayer->m_fallSpeed = realPlayer->m_fallSpeed;
        ghostPlayer->m_yVelocityBeforeSlope = realPlayer->m_yVelocityBeforeSlope;
        ghostPlayer->m_yVelocityRelated = realPlayer->m_yVelocityRelated;
        ghostPlayer->m_yVelocityRelated3 = realPlayer->m_yVelocityRelated3;
        ghostPlayer->m_groundYVelocity = realPlayer->m_groundYVelocity;
        ghostPlayer->m_accelerationOrSpeed = realPlayer->m_accelerationOrSpeed;
        ghostPlayer->m_isAccelerating = realPlayer->m_isAccelerating;
        ghostPlayer->m_maybeIsFalling = realPlayer->m_maybeIsFalling;
        ghostPlayer->m_isOnGround2 = realPlayer->m_isOnGround2;
        ghostPlayer->m_isOnGround3 = realPlayer->m_isOnGround3;
        ghostPlayer->m_isOnGround4 = realPlayer->m_isOnGround4;
        ghostPlayer->m_stateOnGround = realPlayer->m_stateOnGround;
        ghostPlayer->m_lastLandTime = realPlayer->m_lastLandTime;
        ghostPlayer->m_lastJumpTime = realPlayer->m_lastJumpTime;
        ghostPlayer->m_lastFlipTime = realPlayer->m_lastFlipTime;
        ghostPlayer->m_lastSpiderFlipTime = realPlayer->m_lastSpiderFlipTime;
        ghostPlayer->m_lastGroundedPos = realPlayer->m_lastGroundedPos;
        ghostPlayer->m_blackOrbRelated = realPlayer->m_blackOrbRelated;
        ghostPlayer->m_padRingRelated = realPlayer->m_padRingRelated;
        ghostPlayer->m_ringJumpRelated = realPlayer->m_ringJumpRelated;

        ghostPlayer->m_isOnSlope = realPlayer->m_isOnSlope;
        ghostPlayer->m_wasOnSlope = realPlayer->m_wasOnSlope;
        ghostPlayer->m_slopeVelocity = realPlayer->m_slopeVelocity;
        ghostPlayer->m_maybeUpsideDownSlope = realPlayer->m_maybeUpsideDownSlope;
        ghostPlayer->m_currentSlope = realPlayer->m_currentSlope;
        ghostPlayer->m_currentSlope2 = realPlayer->m_currentSlope2;
        ghostPlayer->m_currentPotentialSlope = realPlayer->m_currentPotentialSlope;
        ghostPlayer->m_isCollidingWithSlope = realPlayer->m_isCollidingWithSlope;
        ghostPlayer->m_collidingWithSlopeId = realPlayer->m_collidingWithSlopeId;
        ghostPlayer->m_slopeFlipGravityRelated = realPlayer->m_slopeFlipGravityRelated;
        ghostPlayer->m_slopeAngle = realPlayer->m_slopeAngle;
        ghostPlayer->m_slopeAngleRadians = realPlayer->m_slopeAngleRadians;
        ghostPlayer->m_slopeRotation = realPlayer->m_slopeRotation;
        ghostPlayer->m_currentSlopeYVelocity = realPlayer->m_currentSlopeYVelocity;
        ghostPlayer->m_isCurrentSlopeTop = realPlayer->m_isCurrentSlopeTop;
        ghostPlayer->m_slopeStartTime = realPlayer->m_slopeStartTime;
        ghostPlayer->m_slopeEndTime = realPlayer->m_slopeEndTime;
        ghostPlayer->m_slopeSlidingMaybeRotated = realPlayer->m_slopeSlidingMaybeRotated;
        ghostPlayer->m_stateDartSlide = realPlayer->m_stateDartSlide;

        ghostPlayer->m_lastGroundObject = realPlayer->m_lastGroundObject;
        ghostPlayer->m_preLastGroundObject = realPlayer->m_preLastGroundObject;
        ghostPlayer->m_maybeLastGroundObject = realPlayer->m_maybeLastGroundObject;
        ghostPlayer->m_collidedObject = realPlayer->m_collidedObject;
        ghostPlayer->m_objectSnappedTo = realPlayer->m_objectSnappedTo;
        ghostPlayer->m_snapDistance = realPlayer->m_snapDistance;
        ghostPlayer->m_lastCollisionBottom = realPlayer->m_lastCollisionBottom;
        ghostPlayer->m_lastCollisionTop = realPlayer->m_lastCollisionTop;
        ghostPlayer->m_lastCollisionLeft = realPlayer->m_lastCollisionLeft;
        ghostPlayer->m_lastCollisionRight = realPlayer->m_lastCollisionRight;
        ghostPlayer->m_collidedTopMinY = realPlayer->m_collidedTopMinY;
        ghostPlayer->m_collidedBottomMaxY = realPlayer->m_collidedBottomMaxY;
        ghostPlayer->m_collidedLeftMaxX = realPlayer->m_collidedLeftMaxX;
        ghostPlayer->m_collidedRightMinX = realPlayer->m_collidedRightMinX;

        ghostPlayer->m_dashX = realPlayer->m_dashX;
        ghostPlayer->m_dashY = realPlayer->m_dashY;
        ghostPlayer->m_dashAngle = realPlayer->m_dashAngle;
        ghostPlayer->m_dashStartTime = realPlayer->m_dashStartTime;
        ghostPlayer->m_dashRing = realPlayer->m_dashRing;
        ghostPlayer->m_dashFireFrame = realPlayer->m_dashFireFrame;

        ghostPlayer->m_stateForce = realPlayer->m_stateForce;
        ghostPlayer->m_stateForceVector = realPlayer->m_stateForceVector;
        ghostPlayer->m_affectedByForces = realPlayer->m_affectedByForces;
        ghostPlayer->m_stateBoostX = realPlayer->m_stateBoostX;
        ghostPlayer->m_stateBoostY = realPlayer->m_stateBoostY;
        ghostPlayer->m_stateHitHead = realPlayer->m_stateHitHead;
        ghostPlayer->m_stateFlipGravity = realPlayer->m_stateFlipGravity;
        ghostPlayer->m_stateNoAutoJump = realPlayer->m_stateNoAutoJump;
        ghostPlayer->m_stateScale = realPlayer->m_stateScale;
        ghostPlayer->m_maybeStateForce2 = realPlayer->m_maybeStateForce2;
    }

    InputKind kindOf(PlayerObject* playerObject) {
        if (!playerObject || playerObject->m_isShip) {
            return InputKind::Other;
        }
        if (playerObject->m_isDart) {
            return InputKind::Wave;
        }
        return playerObject->m_isRobot ? InputKind::Robot : InputKind::Tap;
    }

    void recordRealInput(bool isDown, PlayerObject* player1) {
        if (isDown) {
            lastPressTick = currentTick;
            lastPressKind = kindOf(player1);
            return;
        }
        if (lastPressTick < 0) {
            return;
        }
        int heldTicks = currentTick - lastPressTick;
        lastPressTick = -1;
        if (state.wasAutoReleased) {
            return;
        }
        switch (lastPressKind) {
            case InputKind::Tap: tapHoldHistory.add(heldTicks); break;
            case InputKind::Robot: robotHoldHistory.add(heldTicks); break;
            default: break;
        }
    }

    void forgetPress() {
        lastPressTick = -1;
    }

    int holdEstimate() {
        return tapHoldHistory.pick(st(12), 50);
    }

    void snapshotObject(GameObject* gameObject) {
        if (!gameObject || state.simulationUsedObjects.contains(gameObject)) {
            return;
        }
        state.simulationUsedObjects.insert(gameObject);
        gameObject->retain();
        ObjSnapshot snapshot { gameObject, gameObject->m_isActivated, nullptr, false, false, false, false };
        if (auto* effectObject = typeinfo_cast<EffectGameObject*>(gameObject)) {
            snapshot.effectObject = effectObject;
            snapshot.isActivatedByEffect = effectObject->m_activated;
            snapshot.byPlayer1 = effectObject->m_activatedByPlayer1;
            snapshot.byPlayer2 = effectObject->m_activatedByPlayer2;
            snapshot.animationTriggered = effectObject->m_animationTriggered;
        }
        state.objectSnapshots.push_back(snapshot);
    }

    void restoreObjects() {
        static std::vector<ObjSnapshot> snapshots;
        snapshots.clear();
        snapshots.swap(state.objectSnapshots);
        for (auto const& snapshot : snapshots) {
            if (!snapshot.gameObject) {
                continue;
            }
            snapshot.gameObject->m_isActivated = snapshot.isObjectActivated;
            if (snapshot.effectObject) {
                snapshot.effectObject->m_activated = snapshot.isActivatedByEffect;
                snapshot.effectObject->m_activatedByPlayer1 = snapshot.byPlayer1;
                snapshot.effectObject->m_activatedByPlayer2 = snapshot.byPlayer2;
                snapshot.effectObject->m_animationTriggered = snapshot.animationTriggered;
            }
            snapshot.gameObject->release();
        }
        if (!state.simulationUsedObjects.empty()) { state.simulationUsedObjects.clear(); }
        if (!state.simulationPlayerUsed.empty()) { state.simulationPlayerUsed.clear(); }
        if (!state.usedOrbs.empty()) { state.usedOrbs.clear(); }
        if (!state.boostedOrbs.empty()) { state.boostedOrbs.clear(); }
        if (!state.simulationDisabledObjects.empty()) { state.simulationDisabledObjects.clear(); }
    }

    float orbDistanceSq(PlayerObject* playerObject, RingObject* ringObject) {
        if (!playerObject || !ringObject) {
            return 0.f;
        }
        CCPoint pointA = playerObject->getPosition();
        CCPoint pointB = ringObject->getPosition();
        float deltaX = pointA.x - pointB.x;
        float deltaY = pointA.y - pointB.y;
        return deltaX * deltaX + deltaY * deltaY;
    }

    void advanceGhost(PlayerObject* ghostPlayer, float deltaTime) {
        ghostPlayer->update(deltaTime);
        ghostPlayer->updateRotation(deltaTime);
    }

    bool circleHitsRect(float centerX, float centerY, float radius, CCRect const& rect) {
        float nearestX = std::clamp(centerX, rect.getMinX(), rect.getMaxX());
        float nearestY = std::clamp(centerY, rect.getMinY(), rect.getMaxY());
        float deltaX = centerX - nearestX;
        float deltaY = centerY - nearestY;
        return deltaX * deltaX + deltaY * deltaY <= radius * radius;
    }

    bool orientedBoxHitsRect(float centerX, float centerY, float halfU, float halfV, float angleRadians, CCRect const& rect) {
        float cosine = std::cos(angleRadians);
        float sine = std::sin(angleRadians);
        float absCos = std::fabs(cosine);
        float absSin = std::fabs(sine);
        float rectHalfW = rect.size.width * 0.5f;
        float rectHalfH = rect.size.height * 0.5f;
        float deltaX = rect.getMidX() - centerX;
        float deltaY = rect.getMidY() - centerY;
        if (std::fabs(deltaX) > rectHalfW + halfU * absCos + halfV * absSin) {
            return false;
        }
        if (std::fabs(deltaY) > rectHalfH + halfU * absSin + halfV * absCos) {
            return false;
        }
        if (std::fabs(deltaX * cosine + deltaY * sine) > halfU + rectHalfW * absCos + rectHalfH * absSin) {
            return false;
        }
        if (std::fabs(-deltaX * sine + deltaY * cosine) > halfV + rectHalfW * absSin + rectHalfH * absCos) {
            return false;
        }
        return true;
    }

    bool objectTouchesRect(GameObject* gameObject, CCRect const& rect) {
        CCRect const& bounds = gameObject->getObjectRect();
        float centerX = bounds.getMidX();
        float centerY = bounds.getMidY();

        float radius = gameObject->m_objectRadius;
        if (radius > 0.f) {
            radius *= std::max(std::fabs(gameObject->getScaleX()), std::fabs(gameObject->getScaleY()));
            return circleHitsRect(centerX, centerY, radius, rect);
        }

        if (!bounds.intersectsRect(rect)) {
            return false;
        }
        float boundsHalfW = bounds.size.width * 0.5f;
        float boundsHalfH = bounds.size.height * 0.5f;

        float angle = std::fmod(gameObject->getRotation(), 90.f);
        if (angle < 0.f) {
            angle += 90.f;
        }
        if (angle < 0.5f || angle > 89.5f) {
            return true;
        }
        float radians = CC_DEGREES_TO_RADIANS(gameObject->getRotation());
        float absCos = std::fabs(std::cos(radians));
        float absSin = std::fabs(std::sin(radians));
        float diff = absCos * absCos - absSin * absSin;
        float halfU;
        float halfV;
        if (std::fabs(diff) < 0.05f) {
            halfU = halfV = boundsHalfW / (absCos + absSin);
        }
        else {
            halfU = std::max(0.f, (boundsHalfW * absCos - boundsHalfH * absSin) / diff);
            halfV = std::max(0.f, (boundsHalfH * absCos - boundsHalfW * absSin) / diff);
        }
        return orientedBoxHitsRect(centerX, centerY, halfU, halfV, radians, rect);
    }

    CCRect lethalCore(CCRect const& outer, bool isFlyingMode) {
        float const fraction = isFlyingMode ? 0.3f : 0.4f;
        float const halfW = std::max(1.f, outer.size.width * fraction * 0.5f);
        float const halfH = std::max(1.f, outer.size.height * fraction * 0.5f);
        return CCRect(outer.getMidX() - halfW, outer.getMidY() - halfH, halfW * 2.f, halfH * 2.f);
    }

    void clearCollisionLog(CCDictionary* log) {
        if (log && log->count() > 0) {
            log->removeAllObjects();
        }
    }

    void checkGhost(PlayLayer* gameLayer, PlayerObject* ghostPlayer, float deltaTime) {
        clearCollisionLog(ghostPlayer->m_collisionLogTop);
        clearCollisionLog(ghostPlayer->m_collisionLogBottom);
        clearCollisionLog(ghostPlayer->m_collisionLogLeft);
        clearCollisionLog(ghostPlayer->m_collisionLogRight);
        gameLayer->checkCollisions(ghostPlayer, deltaTime, false);
    }

    bool isFlying(PlayerObject* playerObject) {
        return playerObject->m_isDart || playerObject->m_isBird || playerObject->m_isSwing || playerObject->m_isShip;
    }

    void releaseAutoClicks() {
        if (state.isAuto1) {
            if (!state.isHeld1 && state.ghostPlayer1) {
                state.ghostPlayer1->releaseButton(PlayerButton::Jump);
            }
            state.isAuto1 = false;
        }
        if (state.isAuto2) {
            if (!state.isHeld2 && state.ghostPlayer2) {
                state.ghostPlayer2->releaseButton(PlayerButton::Jump);
            }
            state.isAuto2 = false;
        }
    }

    enum class SimEnd { Ok, StopSearch };

    void setGhostMode(PlayerObject* ghost, GameObjectType type) {
        ghost->toggleFlyMode(false, true);
        ghost->toggleBirdMode(false, true);
        ghost->toggleRollMode(false, true);
        ghost->toggleDartMode(false, true);
        ghost->toggleRobotMode(false, true);
        ghost->toggleSpiderMode(false, true);
        ghost->toggleSwingMode(false, true);
        switch (type) {
            case GameObjectType::ShipPortal: ghost->toggleFlyMode(true, true); break;
            case GameObjectType::UfoPortal: ghost->toggleBirdMode(true, true); break;
            case GameObjectType::BallPortal: ghost->toggleRollMode(true, true); break;
            case GameObjectType::WavePortal: ghost->toggleDartMode(true, true); break;
            case GameObjectType::RobotPortal: ghost->toggleRobotMode(true, true); break;
            case GameObjectType::SpiderPortal: ghost->toggleSpiderMode(true, true); break;
            case GameObjectType::SwingPortal: ghost->toggleSwingMode(true, true); break;
            default: break;
        }
    }

    bool isModePortalType(GameObjectType type) {
        switch (type) {
            case GameObjectType::CubePortal:
            case GameObjectType::ShipPortal:
            case GameObjectType::UfoPortal:
            case GameObjectType::BallPortal:
            case GameObjectType::WavePortal:
            case GameObjectType::RobotPortal:
            case GameObjectType::SpiderPortal:
            case GameObjectType::SwingPortal:
                return true;
            default:
                return false;
        }
    }

    PlayLayer* g_hazardOwner = nullptr;
    unsigned g_hazardCount = 0;
    unsigned g_hazardBuildFrame = 0;
    unsigned g_hazardSyncFrame = 0;
    size_t g_hazardSyncCursor = 0;
    struct GhostHazard {
        float x;
        float reach;
        GameObject* object;
    };
    std::vector<GhostHazard> g_hazards;
    std::vector<GameObject*> g_hazardObjects;
    PlayLayer* g_hazardObjectsOwner = nullptr;
    unsigned g_hazardObjectsCount = 0;
    constexpr float HAZARD_REACH_X = 600.f;
    constexpr float HAZARD_DRIFT_SLACK = 150.f;
    constexpr size_t HAZARD_SYNC_SLICE = 256;
    constexpr unsigned HAZARD_REBUILD_GAP_FRAMES = 12;

    bool hazardShift(GameObject* gameObject, float& shiftX, float& shiftY) {
        auto const& config = dhtConfig();
        if (!config.active() || !g_dht.size() || !state.isEnabled || state.pathPlanning || state.simulationTick >= config.profile().horizon) {
            return false;
        }
        auto const key = reinterpret_cast<std::uintptr_t>(gameObject);
        auto const* track = g_dht.find(key);
        auto const tick = static_cast<std::uint32_t>(currentTick);
        if (!track || !track->dynamic() || tick - track->tick > static_cast<std::uint32_t>(dvdht::IDLE_INTERVAL_MAX)) {
            return false;
        }
        auto const prediction = g_dht.predictAt(key, tick + static_cast<std::uint32_t>(state.simulationTick + 1));
        if (!prediction.reliable || prediction.error > config.profile().maxError) {
            return false;
        }
        shiftX = prediction.x - gameObject->getPositionX();
        shiftY = prediction.y - gameObject->getPositionY();
        return std::fabs(shiftX) > dvdht::MOVE_EPS || std::fabs(shiftY) > dvdht::MOVE_EPS;
    }

    uintptr_t harmlessKey(GameObject* gameObject, PlayerObject* ghost) {
        return reinterpret_cast<uintptr_t>(gameObject) + (ghost == state.ghostPlayer2 ? 1u : 0u);
    }

    void indexHazards(PlayLayer* gameLayer) {
        if (!gameLayer || !gameLayer->m_objects) {
            return;
        }
        unsigned const count = gameLayer->m_objects->count();
        auto* const hazardDirector = CCDirector::get();
        unsigned const hazardFrame = hazardDirector ? static_cast<unsigned>(hazardDirector->getTotalFrames()) : 0u;
        bool rebuild = g_hazardOwner != gameLayer || g_hazardCount != count;
        bool const structural = rebuild;
        if (!rebuild && hazardFrame != g_hazardSyncFrame) {
            g_hazardSyncFrame = hazardFrame;
            size_t const total = g_hazards.size();
            size_t const slice = std::min(total, HAZARD_SYNC_SLICE);
            for (size_t step = 0; step < slice; ++step) {
                if (g_hazardSyncCursor >= total) {
                    g_hazardSyncCursor = 0;
                }
                auto const& entry = g_hazards[g_hazardSyncCursor++];
                if (std::fabs(entry.object->getPositionX() - entry.x) > HAZARD_DRIFT_SLACK && hazardFrame - g_hazardBuildFrame >= HAZARD_REBUILD_GAP_FRAMES) {
                    rebuild = true;
                    break;
                }
            }
        }
        if (!rebuild) {
            return;
        }
        g_hazardBuildFrame = hazardFrame;
        g_hazardSyncCursor = 0;
        if (!structural) {
            for (auto& entry : g_hazards) {
                entry.x = entry.object->getPositionX();
            }
            size_t shifts = 0;
            size_t const limit = g_hazards.size() * 6u + 64u;
            bool exhausted = false;
            for (size_t index = 1; index < g_hazards.size() && !exhausted; ++index) {
                GhostHazard const moving = g_hazards[index];
                size_t slot = index;
                while (slot > 0 && g_hazards[slot - 1].x > moving.x) {
                    g_hazards[slot] = g_hazards[slot - 1];
                    --slot;
                    if (++shifts > limit) {
                        exhausted = true;
                        break;
                    }
                }
                g_hazards[slot] = moving;
            }
            if (exhausted) {
                std::sort(g_hazards.begin(), g_hazards.end(), [](auto const& a, auto const& b) { return a.x < b.x; });
            }
            return;
        }
        g_hazards.clear();
        if (g_hazardObjectsOwner != gameLayer || g_hazardObjectsCount != count) {
            g_hazardObjects.clear();
            for (auto* gameObject : CCArrayExt<GameObject*>(gameLayer->m_objects)) {
                if (gameObject && (gameObject->m_objectType == GameObjectType::Hazard || gameObject->m_objectType == GameObjectType::AnimatedHazard)) {
                    g_hazardObjects.push_back(gameObject);
                }
            }
            g_hazardObjectsOwner = gameLayer;
            g_hazardObjectsCount = count;
        }
        g_hazards.reserve(g_hazardObjects.size());
        for (auto* gameObject : g_hazardObjects) {
            {
                CCRect const& bounds = gameObject->getObjectRect();
                float const scale = std::max(std::fabs(gameObject->getScaleX()), std::fabs(gameObject->getScaleY()));
                float const reach = 90.f + 2.f * std::max(bounds.size.width, bounds.size.height) + 2.f * std::max(0.f, gameObject->m_objectRadius) * scale;
                g_hazards.push_back({ gameObject->getPositionX(), reach, gameObject });
            }
        }
        std::sort(g_hazards.begin(), g_hazards.end(), [](auto const& a, auto const& b) { return a.x < b.x; });
        g_hazardOwner = gameLayer;
        g_hazardCount = count;
    }

    void observeHazards(PlayLayer* gameLayer, float playerX) {
        auto const& config = dhtConfig();
        auto const& profile = config.profile();
        if (currentTick % profile.stride != 0) {
            return;
        }
        dvdht::Window window;
        window.ahead = profile.ahead;
        indexHazards(gameLayer);
        auto it = std::lower_bound(g_hazards.begin(), g_hazards.end(), playerX - window.behind - HAZARD_DRIFT_SLACK,
            [](GhostHazard const& entry, float value) { return entry.x < value; });
        for (; it != g_hazards.end() && it->x <= playerX + window.ahead + HAZARD_DRIFT_SLACK; ++it) {
            dvdht::observeObject(g_dht, it->object, static_cast<std::uint32_t>(currentTick), playerX, window);
        }
    }

    bool ghostHitsHazard(PlayerObject* ghost) {
        CCRect const full = ghost->getObjectRect();
        CCRect const box = CCRect(full.origin.x + 0.5f, full.origin.y + 0.5f, full.size.width - 1.f, full.size.height - 1.f);
        float const x = box.getMidX();
        auto const& config = dhtConfig();
        float const extraReach = config.active() && state.isEnabled && !state.pathPlanning ? config.profile().ahead : 0.f;
        float const windowReach = std::max(HAZARD_REACH_X, extraReach) + HAZARD_DRIFT_SLACK;
        auto it = std::lower_bound(g_hazards.begin(), g_hazards.end(), x - windowReach,
            [](GhostHazard const& entry, float value) { return entry.x < value; });
        for (; it != g_hazards.end() && it->x <= x + windowReach; ++it) {
            auto* gameObject = it->object;
            float const gap = std::fabs(gameObject->getPositionX() - x);
            if (gap > it->reach + extraReach) {
                continue;
            }
            float shiftX = 0.f;
            float shiftY = 0.f;
            bool const shifted = hazardShift(gameObject, shiftX, shiftY);
            if (std::fabs(gameObject->getPositionX() + shiftX - x) > it->reach) {
                continue;
            }
            if (gameObject->m_isDisabled || gameObject->m_isGroupDisabled || gameObject->m_isNoTouch) {
                continue;
            }
            if (!state.harmlessObjects.empty() && state.harmlessObjects.contains(harmlessKey(gameObject, ghost))) {
                continue;
            }
            CCRect const target = shifted ? CCRect(box.origin.x - shiftX, box.origin.y - shiftY, box.size.width, box.size.height) : box;
            if (objectTouchesRect(gameObject, target)) {
                return true;
            }
        }
        return false;
    }

    bool g_simulationTimedOut = false;
    constexpr int SIMULATION_TICK_CAP = 4800;

    int simulate(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int delayTicks, bool isDown, int horizonTicks, int releaseAfterTicks,
        int stopAtTick, SimEnd* simulationEnd) {
        *simulationEnd = SimEnd::Ok;
        if (!state.ghostPlayer1 || !player1 || !state.ghostPlayer1->getParent() || !gameLayer) {
            return horizonTicks;
        }
        if (g_simulationTimedOut) {
            *simulationEnd = SimEnd::StopSearch;
            return 0;
        }
        state.isSimulating = true;
        state.hasGhostDied = false;
        state.hasGhostHitPortal = false;
        state.firstOrbTouchTick = -1;
        state.orbUseTick = -1;
        state.firstOrbRingObject = nullptr;
        state.firstOrbPlayerObject = nullptr;
        state.orbCloseSampleTick = -1;
        state.orbTouchDistanceSquared = 0.f;
        state.orbCloseDistanceSquared = 0.f;
        state.pressOrbRingObject = nullptr;
        state.inputTickIndex = delayTicks;

        bool isSecondPlayer = isDual && state.ghostPlayer2 && player2;
        state.hasRealRectangle = state.ignoreTouchingObjects;
        state.harmlessObjects.clear();
        state.speedPortalsDone.clear();
        if (state.hasRealRectangle) {
            state.realRectanglePlayer1 = lethalCore(player1->getObjectRect(), isFlying(player1));
            state.realRectanglePlayer2 = isSecondPlayer ? lethalCore(player2->getObjectRect(), isFlying(player2)) : state.realRectanglePlayer1;
        }
        if (state.ghostSwitched) {
            setGhostMode(state.ghostPlayer1, GameObjectType::CubePortal);
            if (state.ghostPlayer2) {
                setGhostMode(state.ghostPlayer2, GameObjectType::CubePortal);
            }
            state.ghostSwitched = false;
        }
        copyState(state.ghostPlayer1, player1);
        if (isSecondPlayer) {
            copyState(state.ghostPlayer2, player2);
        }
        if (state.startOffset != 0.f) {
            auto const spot = state.ghostPlayer1->getPosition();
            state.ghostPlayer1->setPosition(CCPoint(spot.x, spot.y + state.startOffset));
        }
        state.isHeld1 = state.isHeld2 = state.hasAppliedInput;
        state.isAuto1 = state.isAuto2 = false;
        state.autoReleaseTick1 = state.autoReleaseTick2 = -1;

        bool isWaveRun = player1->m_isDart || (isSecondPlayer && player2->m_isDart);
        if (state.waveVersion46Mode && isWaveRun && delayTicks > 0 && !state.skipPressHandling) {
            pressGhost(state.ghostPlayer1, !isDown);
            if (isSecondPlayer) {
                pressGhost(state.ghostPlayer2, !isDown);
            }
        }

        auto const indexStart = std::chrono::steady_clock::now();
        indexHazards(gameLayer);
        searchStartTime += std::chrono::steady_clock::now() - indexStart;
        float deltaTime = state.tickLengthSeconds;
        if (!(deltaTime > 0.001f && deltaTime < 2.0f)) {
            deltaTime = TICK_DURATION;
        }

        int const playerCount = isSecondPlayer ? 2 : 1;
        bool flyingRun[2] = { isFlying(player1) || (!isSecondPlayer && isDual && player2 && isFlying(player2)), isSecondPlayer && isFlying(player2) };
        bool spiderRun[2] = { state.spiderSmartEnabled && player1->m_isSpider, isSecondPlayer && state.spiderSmartEnabled && player2->m_isSpider };
        bool ufoRun[2] = { state.ufoSmartEnabled && player1->m_isBird, isSecondPlayer && state.ufoSmartEnabled && player2->m_isBird };
        bool ballRun[2] = { state.ballSmartEnabled && player1->m_isBall, isSecondPlayer && state.ballSmartEnabled && player2->m_isBall };
        bool landedDone[2] = { false, false };
        int airborneCount[2] = { 0, 0 };
        int groundedCount[2] = { 0, 0 };
        PlayerObject* const ghostOf[2] = { state.ghostPlayer1, state.ghostPlayer2 };
        int totalTicks = std::min(delayTicks + horizonTicks, SIMULATION_TICK_CAP);
        double const hardLimitMilliseconds = std::min(state.budgetMilliseconds * 1.6 + 1.0, budgetCeiling() * 1.2);
        bool timedOut = false;
        int survivedTicks = 0;
        int currentTick = 0;
        bool hasDied = false;
        bool isSafe = false;
        auto const loopStart = std::chrono::steady_clock::now();

        for (; currentTick < totalTicks; ++currentTick) {
            state.simulationTick = currentTick;
            if ((currentTick & 3) == 3 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - searchStartTime).count() > hardLimitMilliseconds) {
                timedOut = true;
                break;
            }

            for (auto const& replayed : state.simReplay) {
                if (replayed.first == currentTick) {
                    pressGhost(state.ghostPlayer1, replayed.second, replayed.second);
                    if (isSecondPlayer) {
                        pressGhost(state.ghostPlayer2, replayed.second, replayed.second);
                    }
                }
            }
            bool const splitPress = currentTick == delayTicks && !state.skipPressHandling && state.pressFraction > 0.f;
            if (currentTick == delayTicks && !state.skipPressHandling && !splitPress) {
                pressGhost(state.ghostPlayer1, isDown, true);
                if (isSecondPlayer) {
                    pressGhost(state.ghostPlayer2, isDown, true);
                }
            }
            if (state.retapTick >= 0) {
                int tick = currentTick - delayTicks - state.retapTick;
                if (tick == 0 || tick == 1 || tick == 5) {
                    pressGhost(state.ghostPlayer1, tick == 1);
                    if (isSecondPlayer) {
                        pressGhost(state.ghostPlayer2, tick == 1);
                    }
                }
            }
            if (isDown && releaseAfterTicks >= 0 && currentTick == delayTicks + releaseAfterTicks && state.ghostPlayer1->m_isDashing) {
                ++releaseAfterTicks;
            }
            if (releaseAfterTicks >= 0 && currentTick == delayTicks + releaseAfterTicks) {
                pressGhost(state.ghostPlayer1, !isDown);
                if (isSecondPlayer) {
                    pressGhost(state.ghostPlayer2, !isDown);
                }
            }
            float stepDeltaTime = currentTick == 0 ? deltaTime * state.firstStepScale : deltaTime;
            if (splitPress) {
                float const head = stepDeltaTime * state.pressFraction;
                for (int index = 0; index < playerCount; ++index) {
                    if (!landedDone[index]) {
                        advanceGhost(ghostOf[index], head);
                    }
                }
                for (int index = 0; index < playerCount; ++index) {
                    pressGhost(ghostOf[index], isDown, true);
                }
                for (int index = 0; index < playerCount; ++index) {
                    if (!landedDone[index]) {
                        advanceGhost(ghostOf[index], stepDeltaTime - head);
                    }
                }
            }
            else {
                for (int index = 0; index < playerCount; ++index) {
                    if (!landedDone[index]) {
                        advanceGhost(ghostOf[index], stepDeltaTime);
                    }
                }
            }
            releaseAutoClicks();
            if (state.hasGhostDied) {
                hasDied = true;
                break;
            }

            for (int index = 0; index < playerCount && !state.hasGhostDied; ++index) {
                if (!landedDone[index]) {
                    checkGhost(gameLayer, ghostOf[index], deltaTime);
                }
            }
            for (int index = 0; index < playerCount && !state.hasGhostDied; ++index) {
                if (!landedDone[index] && ghostHitsHazard(ghostOf[index])) {
                    state.hasGhostDied = true;
                }
            }

            if (state.firstOrbRingObject && state.firstOrbPlayerObject && state.orbCloseSampleTick >= 0) {
                float orbDistanceSquared = orbDistanceSq(state.firstOrbPlayerObject, state.firstOrbRingObject);
                if (orbDistanceSquared < state.orbCloseDistanceSquared) {
                    state.orbCloseDistanceSquared = orbDistanceSquared;
                    state.orbCloseSampleTick = state.simulationTick;
                }
            }
            if (state.isProbing) {
                for (auto& probeOrb : state.probeOrbCandidates) {
                    float probeDistanceSquared = orbDistanceSq(probeOrb.playerObject, probeOrb.ringObject);
                    if (probeDistanceSquared < probeOrb.closeDistanceSquared) {
                        probeOrb.closeDistanceSquared = probeDistanceSquared;
                        probeOrb.closeSampleTick = state.simulationTick;
                    }
                }
            }
            if (state.hasGhostDied) {
                hasDied = true;
                break;
            }
            if (state.hasGhostHitPortal) {
                isSafe = currentTick >= delayTicks;
                break;
            }
            if (state.probeFull && state.isProbing && !state.probeOrbCandidates.empty()
                && currentTick >= state.probeOrbCandidates.front().touchSampleTick + 2) {
                break;
            }

            if (currentTick < delayTicks) {
                continue;
            }
            ++survivedTicks;
            if (survivedTicks >= stopAtTick) {
                break;
            }
            if (state.probeFull) {
                continue;
            }

            for (int index = 0; index < playerCount; ++index) {
                if (landedDone[index] || (flyingRun[index] && (!ufoRun[index] || state.pathPlanning))) {
                    continue;
                }
                bool const isGrounded = ghostOf[index]->m_isOnGround;
                if (isGrounded && airborneCount[index] > 0) {
                    state.hasBaseTouchedDown = true;
                }
                if (!isGrounded) {
                    ++airborneCount[index];
                    groundedCount[index] = 0;
                    continue;
                }
                if (spiderRun[index]) {
                    if (++groundedCount[index] >= st(SPIDER_LAND_TICKS)) {
                        landedDone[index] = true;
                    }
                    continue;
                }
                if (airborneCount[index] < st(ballRun[index] ? 2 : 6)) {
                    continue;
                }
                if (groundedCount[index] > st(ballRun[index] ? 8 : 2)) {
                    landedDone[index] = true;
                    continue;
                }
                ++groundedCount[index];
            }
            if (landedDone[0] && (playerCount < 2 || landedDone[1])) {
                isSafe = true;
                break;
            }
        }

        g_simTickMs = afterdav::timing::foldTickCost(g_simTickMs,
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - loopStart).count(), currentTick);
        if ((hasDied || state.hasGhostHitPortal) && currentTick < delayTicks) {
            *simulationEnd = SimEnd::StopSearch;
        }
        if (timedOut) {
            g_simulationTimedOut = true;
            *simulationEnd = SimEnd::StopSearch;
            isSafe = false;
        }
        restoreObjects();
        state.ghostPlayer1->stopAllActions();
        if (state.ghostPlayer2) {
            state.ghostPlayer2->stopAllActions();
        }
        state.isSimulating = false;
        return isSafe ? horizonTicks : survivedTicks;
    }

    int simulateOrbs(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int delayTicks, bool isDown, int horizonTicks, int releaseAfterTicks,
        int stopAtTick, SimEnd* simulationEnd) {
        return simulate(gameLayer, player1, player2, isDual, delayTicks, isDown, horizonTicks, releaseAfterTicks, stopAtTick, simulationEnd);
    }

    double clickMs();

    bool orbAheadGeometric(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, int windowTicks, bool anyMode = false);

    void pathWarm(PlayLayer* playLayer, PlayerObject* player) {
        if (state.isSimulating || !playLayer || !player || player->m_isDead) {
            return;
        }
        double const savedBudget = state.budgetMilliseconds;
        state.budgetMilliseconds = std::min(savedBudget, 2.0);
        state.firstStepScale = 1.f;
        g_simulationTimedOut = false;
        searchStartTime = std::chrono::steady_clock::now();
        SimEnd simulationEnd;
        state.skipPressHandling = true;
        simulate(playLayer, player, nullptr, false, 0, false, 8, -1, 8, &simulationEnd);
        state.skipPressHandling = false;
        orbAheadGeometric(playLayer, player, nullptr, 1);
        state.budgetMilliseconds = savedBudget;
        g_simulationTimedOut = false;
    }

    int pathAction(PlayLayer* playLayer, PlayerObject* player, SpamMode mode) {
        if (state.isSimulating || !playLayer || !player || player->m_isDead) {
            return 0;
        }
        if (!state.ghostPlayer1) {
            return dvpath::ACTION_ABORT;
        }
        bool const tap = mode == SM_UFO || mode == SM_SWING;
        dvpath::Kind const kind = tap ? dvpath::Kind::Tap : dvpath::Kind::Hold;
        bool const twoPlayer = playLayer->m_level && playLayer->m_level->m_twoPlayerMode;
        bool const isDual = !twoPlayer && playLayer->m_gameState.m_isDualMode && playLayer->m_player2;
        PlayerObject* player2 = isDual ? playLayer->m_player2 : nullptr;
        int const strength = g_pathCfg.strength;
        int const minGap = st(dvpath::gapFor(kind, g_pathCfg.cps[mode], tap ? 2 : 1)) + st(g_pathTurnGap);
        int const sight = std::max(6, st(dvpath::horizonFor(kind, mode == SM_SHIP, strength, g_pathCfg.safe)) * g_pathScale / 100 * (mode == SM_WAVE ? g_pathWaveSight : (mode == SM_SHIP ? g_pathShipSight : 100)) / 100);
        int const horizon = dvpath::reachFor(sight, minGap);
        bool const applied = state.hasAppliedInput;
        double const savedBudget = state.budgetMilliseconds;
        unsigned const frame = CCDirector::get()->getTotalFrames();
        if (frame != g_pathFrame) {
            g_pathFrame = frame;
            g_pathSpentMs = 0.0;
        }
        ++g_pathCalls;
        double const frameLimit = g_pathCtl.urgent ? g_pathBudgetMs * 1.5 : g_pathBudgetMs;
        bool const saving = g_pathLight && !g_pathMax;
        if (g_pathSpentMs >= frameLimit || (saving && g_pathAnchorSet && !g_pathCtl.urgent && minGap <= 4 && (g_pathCalls & 1u))) {
            g_pathCtl.sync(applied);
            g_pathCtl.idle();
            return 0;
        }
        double const y = player->getPositionY();
        if (!g_pathAnchorSet) {
            g_pathAnchorSet = true;
            g_pathAnchorY = y;
            g_pathLastY = y;
            g_pathLastTick = static_cast<unsigned>(currentTick);
        }
        unsigned const nowTick = static_cast<unsigned>(currentTick);
        double const elapsed = nowTick > g_pathLastTick ? static_cast<double>(nowTick - g_pathLastTick) : 1.0;
        g_pathLastTick = nowTick;
        double const ahead = (y + (y - g_pathLastY) / elapsed * st(mode == SM_SHIP ? 24 : 8) - g_pathAnchorY) * (player->m_isUpsideDown ? -1.0 : 1.0);
        g_pathLastY = y;
        dvpath::Style style = g_pathCfg.style;
        style.early = g_pathEarly;
        style.prefer = !style.steady ? 0 : (ahead < -g_pathBand ? 1 : (ahead > g_pathBand ? -1 : 0));
        float margin = style.wall == dvpath::WALL_CLOSE ? 1.f : (style.wall == dvpath::WALL_FAR ? 6.f : 3.f);
        margin += static_cast<float>(g_pathExtraGap);
        if (player->m_vehicleSize < 1.f) {
            margin *= 0.6f;
        }
        double planBudget = g_pathBudgetMs - std::min(g_pathSpentMs, g_pathBudgetMs);
        state.pathPlanning = true;
        state.pathPortals = g_pathPortals;
        if (perfProtectionOn() && frameGuard.scale < 1.0) {
            planBudget *= frameGuard.scale;
        }
        if (auto* frameDirector = CCDirector::get()) {
            double const frameInterval = std::max(afterdav::unlock::frameInterval(frameDirector) * 1000.0, BUDGET_REFERENCE_FRAME_MS);
            if (frameDirector->getDeltaTime() * 1000.0 > frameInterval * 2.0) {
                planBudget *= 0.5;
            }
        }
        planBudget = std::max(PATH_PLAN_BUDGET_MIN_MS, planBudget);
        state.budgetMilliseconds = std::min(savedBudget, planBudget);
        state.firstStepScale = 1.f;
        g_simulationTimedOut = false;
        searchStartTime = std::chrono::steady_clock::now();

        auto run = [&](dvpath::Plan plan, float offset) -> int {
            SimEnd simulationEnd;
            state.startOffset = offset;
            state.skipPressHandling = plan.press == applied && plan.switchAfter < 0;
            int const result = simulate(playLayer, player, player2, isDual, 0, plan.press, horizon, plan.switchAfter, horizon, &simulationEnd);
            state.skipPressHandling = false;
            state.startOffset = 0.f;
            return g_simulationTimedOut ? -1 : std::min(result, horizon);
        };

        auto eval = [&](dvpath::Plan plan) -> int {
            int const high = run(plan, margin);
            if (high < 0) return -1;
            int const tight = horizon / 4;
            auto const widen = [tight](int ticks) { return ticks <= tight ? ticks : tight + (ticks - tight) / 4; };
            int exact = -1;
            if (high < tight) {
                exact = run(plan, 0.f);
                if (exact < 0) return -1;
                if (exact >= high) return widen(exact);
            }
            int const low = run(plan, -margin);
            if (low < 0) return -1;
            int const safe = std::min(high, low);
            if (safe >= tight) return safe;
            if (exact < 0) exact = run(plan, 0.f);
            return exact < 0 ? -1 : std::max(safe, widen(exact));
        };

        int action = 0;
        try {
            g_pathCtl.sync(applied);
            action = g_pathCtl.step(eval, kind, horizon, strength, minGap, style);
            if (g_pathCtl.urgent && action) {
                g_pathAnchorY = y;
            }
        }
        catch (...) {
            log::error("after dav: path assist failed");
            state.isSimulating = false;
            state.skipPressHandling = false;
            restoreObjects();
            action = dvpath::ACTION_ABORT;
        }
        if (g_pathCtl.strained) {
            g_pathScale = std::max(45, g_pathScale - 12);
            g_pathCalm = 0;
        }
        else if (++g_pathCalm >= 20) {
            g_pathCalm = 0;
            g_pathScale = std::min(100, g_pathScale + 4);
        }
        g_pathSpentMs += clickMs();
        state.pathPlanning = false;
        state.pathPortals = false;
        state.startOffset = 0.f;
        state.budgetMilliseconds = savedBudget;
        state.skipPressHandling = false;
        g_simulationTimedOut = false;
        return action;
    }

    double clickMs() {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - searchStartTime).count();
    }

    int fullWaveHorizon(bool isMini) {
        int waveHorizonTicks = std::clamp(state.waveHorizonTicks, 20, 160);
        return st(isMini ? std::max(20, waveHorizonTicks - 15) : waveHorizonTicks);
    }

    float orbSpriteRadius(RingObject* ringObject) {
        if (!ringObject) {
            return 16.f;
        }
        CCSize spriteSize = ringObject->getScaledContentSize();
        float orbRadius = std::max(spriteSize.width, spriteSize.height) * 0.5f;
        return std::max(orbRadius, 12.f);
    }

    bool isDashRing(RingObject* ringObject) {
        if (!ringObject) {
            return false;
        }
        int const objectId = ringObject->m_objectID;
        return objectId == 1704 || objectId == 1751;
    }

    struct XRef {
        float x;
        GameObject* object;
    };

    PlayLayer* g_orbCacheOwner = nullptr;
    unsigned g_orbCacheCount = 0;
    unsigned g_orbDriftFrame = 0;
    constexpr float ORB_DRIFT_SLACK = 150.f;
    std::vector<XRef> g_orbCache;
    std::vector<XRef> g_teleportCache;

    void clearOrbCache() {
        g_dht.clear();
        g_hazardOwner = nullptr;
        g_hazards.clear();
        g_hazardObjectsOwner = nullptr;
        g_hazardObjects.clear();
        g_teleportCache.clear();
        g_orbCacheOwner = nullptr;
        g_orbCacheCount = 0;
        g_orbCache.clear();
    }

    void sortXRefs(std::vector<XRef>& refs) {
        std::sort(refs.begin(), refs.end(), [](XRef const& left, XRef const& right) { return left.x < right.x; });
    }

    void refreshOrbCache(PlayLayer* gameLayer) {
        unsigned const objectCount = gameLayer->m_objects->count();
        if (g_orbCacheOwner == gameLayer && g_orbCacheCount == objectCount) {
            auto* driftDirector = CCDirector::get();
            unsigned const driftFrame = driftDirector ? static_cast<unsigned>(driftDirector->getTotalFrames()) : 0u;
            if (driftFrame - g_orbDriftFrame < 2u) {
                return;
            }
            g_orbDriftFrame = driftFrame;
            bool drifted = false;
            for (auto const& entry : g_orbCache) {
                if (std::fabs(entry.object->getPositionX() - entry.x) > ORB_DRIFT_SLACK * 0.5f) {
                    drifted = true;
                    break;
                }
            }
            for (auto const& entry : g_teleportCache) {
                if (drifted) {
                    break;
                }
                drifted = std::fabs(entry.object->getPositionX() - entry.x) > ORB_DRIFT_SLACK * 0.5f;
            }
            if (drifted) {
                for (auto& entry : g_orbCache) {
                    entry.x = entry.object->getPositionX();
                }
                for (auto& entry : g_teleportCache) {
                    entry.x = entry.object->getPositionX();
                }
                sortXRefs(g_orbCache);
                sortXRefs(g_teleportCache);
            }
            return;
        }
        constexpr uint64_t ORB_ONLY_TYPES =
            typeBit(GameObjectType::YellowJumpRing) | typeBit(GameObjectType::PinkJumpRing) | typeBit(GameObjectType::RedJumpRing) |
            typeBit(GameObjectType::GravityRing) | typeBit(GameObjectType::GreenRing) | typeBit(GameObjectType::DropRing) |
            typeBit(GameObjectType::CustomRing) | typeBit(GameObjectType::DashRing) | typeBit(GameObjectType::GravityDashRing) |
            typeBit(GameObjectType::SpiderOrb);
        g_orbCache.clear();
        g_teleportCache.clear();
        for (auto* gameObject : CCArrayExt<GameObject*>(gameLayer->m_objects)) {
            if (!gameObject) {
                continue;
            }
            if (gameObject->m_objectType == GameObjectType::TeleportPortal) {
                g_teleportCache.push_back({ gameObject->getPositionX(), gameObject });
                continue;
            }
            if (!(ORB_ONLY_TYPES & typeBit(gameObject->m_objectType))) {
                continue;
            }
            if (auto* ringObject = typeinfo_cast<RingObject*>(gameObject)) {
                g_orbCache.push_back({ ringObject->getPositionX(), ringObject });
            }
        }
        sortXRefs(g_orbCache);
        sortXRefs(g_teleportCache);
        g_orbCacheOwner = gameLayer;
        g_orbCacheCount = objectCount;
    }

    template <class Visitor>
    bool anyInRange(std::vector<XRef> const& refs, float low, float high, Visitor&& visitor) {
        auto it = std::lower_bound(refs.begin(), refs.end(), low - ORB_DRIFT_SLACK,
            [](XRef const& entry, float value) { return entry.x < value; });
        for (; it != refs.end() && it->x <= high + ORB_DRIFT_SLACK; ++it) {
            if (visitor(it->object)) {
                return true;
            }
        }
        return false;
    }

    void warmBufferCaches(PlayLayer* gameLayer) {
        if (!gameLayer || !gameLayer->m_objects || state.isSimulating || !state.ghostPlayer1) {
            return;
        }
        indexHazards(gameLayer);
        if (state.orbBufferEnabled) {
            refreshOrbCache(gameLayer);
        }
    }

    bool orbWithinReach(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, int windowSimTicks) {
        if (!gameLayer || !gameLayer->m_objects || !player1) {
            return true;
        }
        refreshOrbCache(gameLayer);
        float const tickLength = state.tickLengthSeconds > 0.0001f && state.tickLengthSeconds < 1.f ? state.tickLengthSeconds : 1.f / 240.f;
        float const reach = static_cast<float>(windowSimTicks + 2) * 1000.f * tickLength + 150.f;
        for (auto* playerObject : { player1, player2 }) {
            if (!playerObject) {
                continue;
            }
            float const playerX = playerObject->getPositionX();
            auto const closeEnough = [playerX, reach](GameObject* object) {
                return std::fabs(object->getPositionX() - playerX) <= reach;
            };
            if (anyInRange(g_teleportCache, playerX - reach, playerX + reach, closeEnough)
                || anyInRange(g_orbCache, playerX - reach, playerX + reach, closeEnough)) {
                return true;
            }
        }
        return false;
    }

    bool orbAheadGeometric(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, int windowTicks, bool anyMode) {
        if (!gameLayer || !gameLayer->m_objects || !player1) {
            return false;
        }
        PlayerObject* players[2] = { player1, player2 };
        refreshOrbCache(gameLayer);
        for (int index = 0; index < 2; ++index) {
            auto* playerObject = players[index];
            if (!playerObject || !(anyMode || playerObject->m_isBird || playerObject->m_isSwing)) {
                continue;
            }
            float const speed = std::max(0.3f, std::fabs(playerObject->m_playerSpeed));
            float const lookAhead = static_cast<float>(std::clamp(windowTicks, 1, anyMode ? ORB_BUFFER_MAX : 40)) * 1.4425f * speed + 20.f;
            float const direction = playerObject->m_isGoingLeft ? -1.f : 1.f;
            CCPoint const playerPosition = playerObject->getPosition();
            auto const ahead = [&](GameObject* ringObject) {
                CCPoint const ringPosition = ringObject->getPosition();
                float const deltaX = (ringPosition.x - playerPosition.x) * direction;
                float const deltaY = std::fabs(ringPosition.y - playerPosition.y);
                return deltaX > 8.f && deltaX <= lookAhead && deltaY <= 70.f;
            };
            if (anyInRange(g_orbCache, playerPosition.x - lookAhead, playerPosition.x + lookAhead, ahead)) {
                return true;
            }
        }
        return false;
    }

    bool plainJumpHolds(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual) {
        if (!player1 || isFlying(player1) || (player2 && isFlying(player2))) {
            return false;
        }
        if (!(player1->m_isOnGround || (player2 && player2->m_isOnGround))) {
            return false;
        }
        int const modeDelay = modeTicksAt(activeModeIndex());
        int const maxDelay = st(std::clamp(modeDelay > 0 ? modeDelay : state.ticksAllModes, 0, 24));
        int const horizon = st(std::clamp(state.groundHorizonTicks, 48, 240));
        SimEnd simulationEnd;
        WorkFloorReset workFloorReset;
        double const previousBudget = state.budgetMilliseconds;
        setWorkFloor(horizon);
        g_workFloorMs = std::min(g_workFloorMs, ORB_FLOOR_CAP_MS);
        clickBudget();
        state.budgetMilliseconds = std::min(std::max(state.budgetMilliseconds, g_workFloorMs), ORB_FLOOR_CAP_MS);
        state.orbClickEnabled = false;
        state.wasOrbTiming = false;
        state.intendedOrbObject = nullptr;
        state.pressFraction = 0.f;
        g_simulationTimedOut = false;
        searchStartTime = std::chrono::steady_clock::now();
        int const releaseAfterTicks = holdEstimate();
        bool holds = false;
        for (int delay = 0; delay <= maxDelay; ++delay) {
            int const result = simulate(gameLayer, player1, player2, isDual, delay, true, horizon, releaseAfterTicks, horizon, &simulationEnd);
            if (g_simulationTimedOut) {
                break;
            }
            if (result >= horizon) {
                holds = true;
                break;
            }
            if (simulationEnd == SimEnd::StopSearch) {
                break;
            }
        }
        state.orbClickEnabled = state.assumeOrbHits;
        g_simulationTimedOut = false;
        state.budgetMilliseconds = previousBudget;
        return holds;
    }

    bool armOrbCore(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int windowTicks) {
        int const windowSimTicks = st(std::clamp(windowTicks, 1, ORB_BUFFER_MAX));
        if (!orbWithinReach(gameLayer, player1, player2, windowSimTicks)) {
            return false;
        }
        SimEnd simulationEnd;
        WorkFloorReset workFloorReset;
        int const previousAdvantage = g_advantageTicks;
        double const previousBudget = state.budgetMilliseconds;
        g_advantageTicks = std::clamp(windowTicks, 0, CUSTOM_TICKS_MAX);
        setWorkFloor(windowSimTicks + 2);
        g_workFloorMs = std::min(g_workFloorMs, ORB_FLOOR_CAP_MS);
        clickBudget();
        state.budgetMilliseconds = std::max(state.budgetMilliseconds, g_workFloorMs);
        g_orbWaitDelay = -1;
        state.orbClickEnabled = false;
        state.wasOrbTiming = false;
        state.intendedOrbObject = nullptr;
        state.probeOrbCandidates.clear();
        state.isProbing = true;
        state.skipPressHandling = true;
        state.probeFull = true;
        g_simulationTimedOut = false;
        searchStartTime = std::chrono::steady_clock::now();
        simulate(gameLayer, player1, player2, isDual, 0, true, windowSimTicks + 2, -1, windowSimTicks + 2, &simulationEnd);
        state.probeFull = false;
        state.skipPressHandling = false;
        state.isProbing = false;
        state.orbClickEnabled = state.assumeOrbHits;
        bool const probeTimedOut = g_simulationTimedOut;
        g_simulationTimedOut = false;
        g_advantageTicks = previousAdvantage;
        state.budgetMilliseconds = previousBudget;

        ProbeOrb const* nearest = nullptr;
        for (auto const& probe : state.probeOrbCandidates) {
            if (probe.ringObject && probe.touchSampleTick >= 0 && probe.touchSampleTick <= windowSimTicks + 1
                && (!nearest || probe.touchSampleTick < nearest->touchSampleTick)) {
                nearest = &probe;
            }
        }
        bool const orbAhead = nearest || orbAheadGeometric(gameLayer, player1, player2, windowTicks, probeTimedOut);
        if (!orbAhead) {
            return false;
        }
        if (plainJumpHolds(gameLayer, player1, player2, isDual)) {
            return false;
        }
        if (!nearest) {
            state.orbArmed = true;
            state.armedOrbTicks = st(std::min(windowTicks, 40) + 10);
            if (state.explainEnabled) {
                say("orb buffer: armed, orb ahead (no ghost touch)");
            }
            return true;
        }
        state.orbArmed = true;
        state.armedOrbTicks = windowSimTicks + st(30);
        if (state.explainEnabled) {
            say("orb buffer: armed, orb in {}t", nearest->touchSampleTick);
        }
        return true;
    }

    struct ArmMemo {
        PlayLayer* layer = nullptr;
        int tick = -1;
        bool dual = false;
        int window = -1;
        float x = 0.f;
        float y = 0.f;
        bool valid = false;
    };
    ArmMemo g_armMemo;

    bool armOrb(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int windowTicks) {
        float const posX = player1 ? player1->getPositionX() : 0.f;
        float const posY = player1 ? player1->getPositionY() : 0.f;
        if (g_armMemo.valid && g_armMemo.layer == gameLayer && g_armMemo.tick == currentTick && g_armMemo.dual == isDual
            && g_armMemo.window == windowTicks && g_armMemo.x == posX && g_armMemo.y == posY) {
            return false;
        }
        auto const armStart = std::chrono::steady_clock::now();
        bool const armed = armOrbCore(gameLayer, player1, player2, isDual, windowTicks);
        auto* armDirector = CCDirector::get();
        unsigned const armFrame = armDirector ? static_cast<unsigned>(armDirector->getTotalFrames()) : 0u;
        if (armFrame != g_orbSearchFrame) {
            g_orbSearchFrame = armFrame;
            g_orbSearchFrameMs = 0.0;
        }
        g_orbSearchFrameMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - armStart).count();
        g_armMemo.layer = gameLayer;
        g_armMemo.tick = currentTick;
        g_armMemo.dual = isDual;
        g_armMemo.window = windowTicks;
        g_armMemo.x = posX;
        g_armMemo.y = posY;
        g_armMemo.valid = !armed;
        return armed;
    }

    bool isTouchingOrb(PlayerObject* playerObject) {
        return playerObject && playerObject->m_touchingRings && playerObject->m_touchingRings->count() > 0;
    }

    bool touchesOnlyUsedRing(PlayerObject* playerObject) {
        if (!state.lastPressedRing || state.lastPressedRingTicks <= 0 || !isTouchingOrb(playerObject)) {
            return false;
        }
        for (auto* touched : CCArrayExt<CCObject*>(playerObject->m_touchingRings)) {
            if (static_cast<void*>(touched) != state.lastPressedRing) {
                return false;
            }
        }
        return true;
    }

    bool touchesOnlyUsedRings(PlayerObject* player1, PlayerObject* player2) {
        bool any = false;
        for (auto* playerObject : { player1, player2 }) {
            if (!isTouchingOrb(playerObject)) {
                continue;
            }
            if (!touchesOnlyUsedRing(playerObject)) {
                return false;
            }
            any = true;
        }
        return any;
    }

    void deliverArmedOrb(PlayLayer* gameLayer, bool isDual) {
        auto* player1 = gameLayer->m_player1;
        auto* player2 = isDual ? gameLayer->m_player2 : nullptr;
        WorkFloorReset workFloorReset;
        if (!player1 || player1->m_isDead || !state.orbBufferEnabled || state.armedOrbTicks-- <= 0) {
            resetPending();
            return;
        }
        if (player1->m_isDashing || (player2 && player2->m_isDashing)) {
            return;
        }
        bool const onlyUsedRing = touchesOnlyUsedRings(player1, player2);
        bool const touching = !onlyUsedRing && (isTouchingOrb(player1) || isTouchingOrb(player2));
        if (!touching && !state.orbArmedInside) {
            return;
        }
        bool pressNow = true;
        double pressSub = 0.0;
        auto* frameDirector = CCDirector::get();
        unsigned const searchFrame = frameDirector ? static_cast<unsigned>(frameDirector->getTotalFrames()) : 0u;
        if (searchFrame != g_orbSearchFrame) {
            g_orbSearchFrame = searchFrame;
            g_orbSearchFrameMs = 0.0;
        }
        double const orbFrameLimitMs = std::max({ BUDGET_REFERENCE_FRAME_MS * 0.5, std::min(frameDirector ? static_cast<double>(frameDirector->getDeltaTime()) * 250.0 : 0.0, 60.0),
            afterdav::timing::workFloorMs(g_simTickMs, st(270), WORK_FLOOR_FACTOR, WORK_FLOOR_CAP_MS) });
        if (touching && g_orbScanFrom > 0 && g_orbSearchFrameMs > orbFrameLimitMs) {
            --g_orbScanFrom;
            pressNow = false;
        }
        else if (touching && ensureGhosts(gameLayer)) {
            double const strength = std::clamp(static_cast<double>(state.orbBufferTicks) / static_cast<double>(ORB_BUFFER_MAX), 0.0, 1.0);
            int const horizonTicks = st(180 + static_cast<int>(std::lround(90.0 * strength)));
            int const releaseAfterTicks = holdEstimate();
            int const scanTicks = st(6 + static_cast<int>(std::lround(114.0 * strength)));
            SimEnd simulationEnd;
            g_advantageTicks = std::clamp(state.orbBufferTicks, 0, CUSTOM_TICKS_MAX);
            setWorkFloor(horizonTicks);
            g_workFloorMs = std::min(g_workFloorMs, ORB_FLOOR_CAP_MS);
            clickBudget();
            bool touchingDash = false;
            for (auto* touchPlayer : { player1, player2 }) {
                if (touchPlayer && touchPlayer->m_touchingRings) {
                    for (auto* touched : CCArrayExt<CCObject*>(touchPlayer->m_touchingRings)) {
                        if (auto* touchedRing = typeinfo_cast<RingObject*>(touched); touchedRing && isDashRing(touchedRing)) {
                            touchingDash = true;
                        }
                    }
                }
            }
            state.budgetMilliseconds = std::max(std::min(state.budgetMilliseconds * (touchingDash ? 1.0 : 1.0 + 1.5 * strength), budgetCeiling()), g_workFloorMs);
            state.firstStepScale = 1.f;
            state.orbClickEnabled = false;
            g_simulationTimedOut = false;
            searchStartTime = std::chrono::steady_clock::now();
            int bestDelay = 0;
            int bestResult = -1;
            int surviveDelay = -1;
            int surviveRunEnd = -1;
            bool verifiedWait = false;
            bool searchTimedOut = false;
            if (g_orbWaitDelay > 0) {
                int const target = g_orbWaitDelay - 1;
                state.pressFraction = isDual ? 0.f : static_cast<float>(g_orbSub);
                int const result = simulate(gameLayer, player1, player2, isDual, target, true, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);
                state.pressFraction = 0.f;
                if (!g_simulationTimedOut && state.pressOrbRingObject && (g_orbWaitSurvive ? result >= horizonTicks : result == g_orbWaitResult)) {
                    verifiedWait = true;
                    g_orbWaitDelay = target;
                    pressNow = target == 0;
                    pressSub = pressNow && !isDual ? g_orbSub : 0.0;
                }
                else {
                    g_orbWaitDelay = -1;
                    g_orbSub = 0.0;
                    g_simulationTimedOut = false;
                    searchStartTime = std::chrono::steady_clock::now();
                }
            }
            bool const resumingScan = g_orbScanFrom > 0;
            if (resumingScan) {
                state.budgetMilliseconds *= 0.5;
            }
            int lastDelay = 0;
            for (int delay = std::min(g_orbScanFrom, scanTicks); !verifiedWait && delay <= scanTicks; ++delay) {
                lastDelay = delay;
                int const result = simulate(gameLayer, player1, player2, isDual, delay, true, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);
                if (g_simulationTimedOut) {
                    searchTimedOut = true;
                    break;
                }
                if (state.pressOrbRingObject) {
                    if (result >= horizonTicks) {
                        surviveDelay = delay;
                        surviveRunEnd = delay;
                        break;
                    }
                    if (result > bestResult) {
                        bestResult = result;
                        bestDelay = delay;
                    }
                }
                if (simulationEnd == SimEnd::StopSearch) {
                    break;
                }
            }
            if (!verifiedWait && !searchTimedOut && surviveDelay > 0) {
                int const runLimit = std::min(scanTicks, surviveDelay + 2);
                for (int probeDelay = surviveDelay + 1; probeDelay <= runLimit; ++probeDelay) {
                    int const probeResult = simulate(gameLayer, player1, player2, isDual, probeDelay, true, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);
                    if (g_simulationTimedOut || !state.pressOrbRingObject || probeResult < horizonTicks) {
                        break;
                    }
                    surviveRunEnd = probeDelay;
                }
                g_simulationTimedOut = false;
                surviveDelay = afterdav::timing::pickTick({ static_cast<double>(surviveDelay), static_cast<double>(surviveRunEnd) }, surviveDelay).tick;
            }
            double foundSub = 0.0;
            if (!verifiedWait && !searchTimedOut && surviveDelay < 0 && bestResult >= 0 && !isDual && subTickReady()) {
                auto const probeStart = std::chrono::steady_clock::now();
                double const probeBudgetMs = std::clamp(state.budgetMilliseconds * 0.5, 0.5, 4.0);
                bool probeAborted = false;
                searchStartTime = probeStart;
                auto orbSafeAt = [&](double delay) {
                    if (probeAborted) {
                        return false;
                    }
                    if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - probeStart).count() > probeBudgetMs) {
                        probeAborted = true;
                        return false;
                    }
                    int const whole = static_cast<int>(std::floor(delay));
                    state.pressFraction = static_cast<float>(delay - whole);
                    SimEnd probeEnd;
                    g_simulationTimedOut = false;
                    int const probeResult = simulate(gameLayer, player1, player2, isDual, whole, true, horizonTicks, releaseAfterTicks, horizonTicks, &probeEnd);
                    state.pressFraction = 0.f;
                    bool const safe = !g_simulationTimedOut && state.pressOrbRingObject && probeResult >= horizonTicks;
                    g_simulationTimedOut = false;
                    return safe;
                };
                static constexpr double PROBE_STEPS[] = { 0.5, 0.25, 0.75, 0.125, 0.375, 0.625, 0.875 };
                double hit = -1.0;
                for (int base = std::max(0, bestDelay - 1); base <= bestDelay && hit < 0.0 && !probeAborted; ++base) {
                    for (double step : PROBE_STEPS) {
                        if (orbSafeAt(base + step)) {
                            hit = base + step;
                            break;
                        }
                        if (probeAborted) {
                            break;
                        }
                    }
                }
                if (hit >= 0.0 && !probeAborted) {
                    double const floorTick = std::floor(hit);
                    double const leftEdge = afterdav::timing::bisectEdge(floorTick, hit, 1.0 / 128.0, 7, orbSafeAt, nullptr);
                    double const rightEdge = afterdav::timing::bisectEdge(floorTick + 1.0, hit, 1.0 / 128.0, 7, orbSafeAt, nullptr);
                    double const target = afterdav::timing::windowCenter(leftEdge, rightEdge);
                    int const whole = static_cast<int>(std::floor(target));
                    double const fraction = afterdav::timing::quantizeFraction(target - whole, 1.0 / 1024.0);
                    if (!probeAborted && fraction > 0.0 && orbSafeAt(static_cast<double>(whole) + fraction)) {
                        surviveDelay = whole;
                        foundSub = fraction;
                    }
                }
                state.pressFraction = 0.f;
                g_simulationTimedOut = false;
            }
            g_orbScanFrom = !verifiedWait && searchTimedOut && surviveDelay < 0 && bestResult < 0 ? std::max(0, lastDelay - 1) : 0;
            if (!verifiedWait) {
                if (surviveDelay >= 0) {
                    pressNow = surviveDelay == 0;
                }
                else if (searchTimedOut && bestResult < 0) {
                    pressNow = true;
                }
                else {
                    pressNow = bestDelay == 0;
                }
                int const waitDelay = surviveDelay >= 0 ? surviveDelay : bestDelay;
                g_orbWaitDelay = waitDelay > 0 ? waitDelay : -1;
                g_orbWaitSurvive = surviveDelay >= 0;
                g_orbWaitResult = bestResult;
                g_orbSub = foundSub;
                pressSub = pressNow && surviveDelay >= 0 ? foundSub : 0.0;
            }
            g_orbSearchFrameMs += clickMs();
            state.orbClickEnabled = state.assumeOrbHits;
            g_simulationTimedOut = false;
        }
        if (!pressNow) {
            return;
        }
        bool const stillHeld = state.hasRealInput;
        state.lastPressedRing = nullptr;
        for (auto* pressedPlayer : { player1, player2 }) {
            if (pressedPlayer && isTouchingOrb(pressedPlayer)) {
                state.lastPressedRing = static_cast<void*>(pressedPlayer->m_touchingRings->objectAtIndex(0));
                state.lastPressedRingTicks = st(60);
                break;
            }
        }
        if (state.lastPressedRing && !g_orbPressGuard.accept(reinterpret_cast<std::uintptr_t>(state.lastPressedRing), static_cast<std::int64_t>(currentTick), st(3))) {
            resetPending();
            return;
        }
        int const releaseDelayTicks = std::max(2, holdEstimate());
        resetPending();
        g_orbSub = 0.0;
        if (state.hasAppliedInput) {
            sendButton(gameLayer, false);
        }
        if (pressSub > 0.0 && !isDual && !state.splitPending && subTickReady()) {
            state.splitPending = true;
            state.splitDown = true;
            state.splitSeconds = static_cast<float>(pressSub) * state.tickLengthSeconds;
        }
        else {
            sendButton(gameLayer, true);
        }
        if (!stillHeld) {
            state.queuedInputs.push_back({ releaseDelayTicks, false, 0.f });
        }
    }

    int alignOrb(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int horizonTicks, int releaseAfterTicks, int learnedDelay, int* landingTick, int windowOverride = 0) {
        int searchWindowTicks = windowOverride > 0
            ? st(std::clamp(windowOverride, 1, ORB_BUFFER_MAX))
            : st(std::clamp(state.orbWindowTicks, 1, 64));
        int foundTick = 0;
        SimEnd simulationEnd;
        state.orbClickEnabled = false;
        state.wasOrbTiming = false;
        state.intendedOrbObject = nullptr;

        if (learnedDelay > 0 && learnedDelay <= searchWindowTicks) {
            int learnedResult = simulate(gameLayer, player1, player2, isDual, learnedDelay, true, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);
            if (state.pressOrbRingObject && learnedResult >= horizonTicks) {
                *landingTick = learnedResult;
                state.intendedOrbObject = state.pressOrbRingObject;
                state.orbClickEnabled = state.assumeOrbHits;
                return learnedDelay;
            }
        }

        state.probeOrbCandidates.clear();
        state.isProbing = true;
        state.skipPressHandling = true;
        simulate(gameLayer, player1, player2, isDual, 0, true, searchWindowTicks + 2, -1, searchWindowTicks + 2, &simulationEnd);
        state.skipPressHandling = false;
        state.isProbing = false;
        std::string traceText;

        int currentResult = simulate(gameLayer, player1, player2, isDual, 0, true, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);
        RingObject* currentRing = state.pressOrbRingObject;
        bool currentUsesOrb = currentRing != nullptr;
        int maxDelayTicks = searchWindowTicks + st(4);

        constexpr float CLOSE_DISTANCE_FRACTION = 0.60f;
        ProbeOrb* targetProbe = nullptr;
        float targetDistanceSquared = 0.f;
        int targetCloseTick = -1;
        if (!currentUsesOrb) {
            for (auto& candidateProbe : state.probeOrbCandidates) {
                if (!candidateProbe.ringObject || candidateProbe.touchDistanceSquared <= 1e-6f) {
                    continue;
                }
                bool isAlreadyTouching = candidateProbe.touchSampleTick == 0;
                if (!isAlreadyTouching && candidateProbe.closeSampleTick > searchWindowTicks) {
                    continue;
                }
                if (candidateProbe.closeDistanceSquared > candidateProbe.touchDistanceSquared * (CLOSE_DISTANCE_FRACTION * CLOSE_DISTANCE_FRACTION)) {
                    continue;
                }

                if (isDashRing(candidateProbe.ringObject)) {
                    float orbRadius = orbSpriteRadius(candidateProbe.ringObject);
                    if (candidateProbe.closeDistanceSquared > orbRadius * orbRadius * 2.25f) {
                        continue;
                    }
                }
                if (!targetProbe || candidateProbe.closeDistanceSquared < targetDistanceSquared) {
                    targetProbe = &candidateProbe;
                    targetDistanceSquared = candidateProbe.closeDistanceSquared;
                    targetCloseTick = candidateProbe.closeSampleTick;
                }
            }
        }

        if (currentUsesOrb && currentResult < horizonTicks && state.orbTimingEnabled) {
            int closeTick = 0;
            for (auto const& timingProbe : state.probeOrbCandidates) {
                if (timingProbe.ringObject == currentRing) {
                    closeTick = timingProbe.closeSampleTick;
                    break;
                }
            }
            int timingLow = std::max(1, closeTick - 1);
            int timingHigh = std::min(closeTick + st(4), maxDelayTicks);
            int timingBestResult = -1;
            for (int timingDelay = timingLow; timingDelay <= timingHigh; ++timingDelay) {
                int timingResult = simulate(gameLayer, player1, player2, isDual, timingDelay, true, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);
                bool isTimingOrbUsed = state.pressOrbRingObject == currentRing;
                if (state.explainEnabled) {
                    traceText += fmt::format(" +{}:{}{}", timingDelay, timingResult, isTimingOrbUsed ? "o" : "-");
                }
                if (simulationEnd == SimEnd::StopSearch) {
                    break;
                }
                if (!isTimingOrbUsed || timingResult < std::min(horizonTicks, currentResult + st(12)) || timingResult <= timingBestResult) {
                    continue;
                }
                timingBestResult = timingResult;
                foundTick = timingDelay;
                *landingTick = timingResult;
                state.wasOrbTiming = true;
                if (timingResult >= horizonTicks) {
                    break;
                }
            }
            if (foundTick > 0) {
                state.intendedOrbObject = currentRing;
            }
        }
        else if (!currentUsesOrb && targetProbe && targetCloseTick >= 0 && targetCloseTick <= searchWindowTicks) {

            int nearBestResult = -1;
            int nearLow = std::max(1, targetCloseTick);
            int nearHigh = std::min(targetCloseTick + st(4), maxDelayTicks);
            for (int nearDelay = nearLow; nearDelay <= nearHigh; ++nearDelay) {
                int nearResult = simulate(gameLayer, player1, player2, isDual, nearDelay, true, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);
                bool isNearOrbUsed = state.pressOrbRingObject == targetProbe->ringObject;
                if (state.explainEnabled) {
                    traceText += fmt::format(" +{}:{}{}", nearDelay, nearResult, isNearOrbUsed ? "o" : "-");
                }
                if (simulationEnd == SimEnd::StopSearch) {
                    break;
                }
                if (!isNearOrbUsed || nearResult < std::min(currentResult, horizonTicks)) {
                    continue;
                }
                if (nearResult > nearBestResult) {
                    nearBestResult = nearResult;
                    foundTick = nearDelay;
                    *landingTick = nearResult;
                }
                if (nearResult >= horizonTicks) {
                    break;
                }
            }
            if (foundTick > 0) {
                state.intendedOrbObject = targetProbe->ringObject;
            }
        }

        if (currentUsesOrb) {
            state.intendedOrbObject = currentRing;
        }
        else if (targetProbe) {
            state.intendedOrbObject = targetProbe->ringObject;
        }
        if (state.explainEnabled) {
            say("orb: closest {} ({}), press now {} -> {}t |{} => {}", targetProbe ? targetCloseTick : -1,
                targetProbe && targetProbe->touchDistanceSquared > 1e-6f
                    ? std::sqrt(targetProbe->closeDistanceSquared / targetProbe->touchDistanceSquared) * 100.f
                    : 0.f,
                currentUsesOrb ? "uses it" : "misses it", currentResult, traceText.empty() ? " (nothing to try)" : traceText,
                foundTick > 0 ? fmt::format("+{}t", foundTick) : std::string("no pick"));
        }
        state.orbClickEnabled = state.assumeOrbHits;
        return foundTick;
    }

    int waveScore(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int delayTicks, bool isDown, int horizonTicks, int targetTick,
        SimEnd* simulationEnd) {
        int candidateResult = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, isDown, horizonTicks, -1, targetTick, simulationEnd);
        if (candidateResult >= targetTick || *simulationEnd == SimEnd::StopSearch) {
            return candidateResult;
        }
        for (int marginTicks : WAVE_TURN_MARGIN_TICKS) {
            int turnTick = candidateResult - st(marginTicks);
            if (turnTick < st(WAVE_MIN_TURN_TICKS)) {
                break;
            }
            int runLengthTicks = std::min(horizonTicks, turnTick + st(WAVE_ESCAPE_TICKS));
            SimEnd turnEndReason;
            int turnedTicks = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, isDown, runLengthTicks, turnTick, runLengthTicks, &turnEndReason);
            if (turnedTicks >= runLengthTicks) {
                if (state.captureKillerObject && state.baseEscapeTicks < 0) {
                    state.baseEscapeTicks = turnTick;
                    state.baseCrashTicks = candidateResult;
                }
                return horizonTicks;
            }
        }
        return candidateResult;
    }

    int robotScore(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int delayTicks, int horizonTicks, int targetTick, SimEnd* simulationEnd) {
        int usualHoldTicks = robotHoldHistory.pick(st(20), 50);
        int bestResult = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, true, horizonTicks, usualHoldTicks, targetTick, simulationEnd);
        robotUsedHoldTicks = usualHoldTicks;
        if (bestResult >= targetTick || *simulationEnd == SimEnd::StopSearch || isQuickScore) {
            return bestResult;
        }
        for (int holdTicks : ROBOT_HOLD_TICKS) {
            if (std::abs(st(holdTicks) - usualHoldTicks) < st(3)) {
                continue;
            }
            SimEnd trialSimulationEnd;
            int trialResult = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, true, horizonTicks, st(holdTicks), targetTick, &trialSimulationEnd);
            if (trialResult > bestResult) {
                bestResult = trialResult;
                robotUsedHoldTicks = st(holdTicks);
            }
            if (bestResult >= targetTick) {
                break;
            }
        }
        return bestResult;
    }

    int spiderScore(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int delayTicks, int horizonTicks, int releaseAfterTicks, int targetTick,
        SimEnd* simulationEnd) {
        int baseResult = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, true, horizonTicks, releaseAfterTicks, targetTick, simulationEnd);
        if (baseResult >= targetTick || *simulationEnd == SimEnd::StopSearch || isQuickScore) {
            return baseResult;
        }
        for (int marginTicks : SPIDER_RETAP_TICKS) {
            int retapTick = baseResult - st(marginTicks);
            if (retapTick < st(SPIDER_MIN_RETAP_TICKS)) {
                break;
            }
            int runLengthTicks = std::min(horizonTicks, retapTick + st(16));
            state.retapTick = retapTick;
            SimEnd retapSimulationEnd;
            int retappedTicks = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, true, runLengthTicks, releaseAfterTicks, runLengthTicks, &retapSimulationEnd);
            state.retapTick = -1;
            if (retappedTicks >= runLengthTicks) {
                if (state.captureKillerObject && state.baseEscapeTicks < 0) {
                    state.baseEscapeTicks = retapTick;
                    state.baseCrashTicks = baseResult;
                }
                return horizonTicks;
            }
        }
        return baseResult;
    }

    std::vector<int> const& delayLadder(int maxDelayTicks) {
        static std::vector<int> ladder;
        static int builtFor = -1;
        if (builtFor != maxDelayTicks) {
            builtFor = maxDelayTicks;
            ladder = makeDelayLadder(maxDelayTicks);
        }
        return ladder;
    }

    constexpr int SAVE_WINDOW_MAX_TICKS = 120;

    bool randomSaveTickOn() {
        return Mod::get()->getSettingValue<bool>("random-save-tick");
    }

    bool g_frontBiasPick = false;

    int pickSaveTick(int firstDelay, int firstResult, int maxDelayTicks, int* landingTick, std::function<int(int)> const& safeResult,
        std::function<bool()> const& outOfTime, bool firstIsKnown = false) {
        *landingTick = firstResult;
        bool const randomPick = randomSaveTickOn();
        int const wantedMargin = std::max(2, st(2));
        bool const frontBias = g_frontBiasPick;
        int const frontSpread = randomPick ? 3 : 0;
        int const limit = std::min(maxDelayTicks, firstDelay + (frontBias ? wantedMargin * 2 + frontSpread : (randomPick ? SAVE_WINDOW_MAX_TICKS : wantedMargin * 4 + 2)));
        if (limit <= firstDelay) {
            return firstDelay;
        }
        std::array<std::pair<int, int>, 48> seen {};
        std::size_t seenCount = 0;
        if (firstIsKnown) {
            seen[seenCount++] = { firstDelay, firstResult };
        }
        auto probe = [&](int delay) {
            for (std::size_t index = 0; index < seenCount; ++index) {
                if (seen[index].first == delay) {
                    return seen[index].second;
                }
            }
            int const result = safeResult(delay);
            if (seenCount < seen.size()) {
                seen[seenCount++] = { delay, result };
            }
            return result;
        };
        int good = firstDelay;
        int bad = limit + 1;
        int step = 1;
        while (good < limit && !outOfTime()) {
            int const delay = std::min(limit, good + step);
            if (probe(delay) < 0) {
                bad = delay;
                break;
            }
            good = delay;
            step *= 2;
        }
        while (bad - good > 1 && bad <= limit && !outOfTime()) {
            int const middle = good + (bad - good) / 2;
            if (probe(middle) < 0) {
                bad = middle;
            }
            else {
                good = middle;
            }
        }
        int const size = good - firstDelay + 1;
        if (size < 3) {
            return firstDelay;
        }
        static std::mt19937 generator(std::random_device{}());
        for (int margin = std::min(wantedMargin, (size - 1) / 2); margin >= 1; --margin) {
            int const bottom = firstDelay + margin;
            int const top = frontBias ? std::min(good - margin, bottom + frontSpread) : good - margin;
            if (top < bottom) {
                continue;
            }
            int chosen = frontBias ? bottom : bottom + (top - bottom) / 2;
            if (randomPick) {
                std::uniform_int_distribution<int> pick(bottom, top);
                chosen = pick(generator);
            }
            if (outOfTime()) {
                break;
            }
            int const chosenResult = probe(chosen);
            if (chosenResult < 0) {
                continue;
            }
            bool isRobust = true;
            for (int offset = 1; offset <= margin && isRobust; ++offset) {
                if (probe(chosen - offset) < 0 || probe(chosen + offset) < 0) {
                    isRobust = false;
                }
            }
            if (!isRobust) {
                continue;
            }
            say("save window {} ticks, picked +{} with {} safe ticks on each side", size, chosen, margin);
            *landingTick = chosenResult;
            return chosen;
        }
        return firstDelay;
    }

    int searchSmallest(int horizonTicks, int maxDelayTicks, int baseDelay, int* landingTick, std::function<int(int, int, SimEnd*)> const& scoreFunction,
        double budgetMilliseconds = -1.0, bool isQuiet = false, bool needsFullSearch = false) {
        if (budgetMilliseconds < 0.0) {
            budgetMilliseconds = state.budgetMilliseconds;
        }
        using clock = std::chrono::steady_clock;
        auto startTime = clock::now();
        int targetTick = needsFullSearch ? horizonTicks : std::min(horizonTicks, baseDelay + st(12));
        debugBestDelay = 0;
        debugBestResult = -1;
        int previousDelay = 0;
        for (int candidateDelay : delayLadder(maxDelayTicks)) {
            SimEnd simulationEnd;
            int candidateResult = scoreFunction(candidateDelay, targetTick, &simulationEnd);
            if (candidateResult > debugBestResult) {
                debugBestResult = candidateResult;
                debugBestDelay = candidateDelay;
            }
            if (simulationEnd == SimEnd::StopSearch) {
                return 0;
            }
            if (candidateResult >= targetTick) {
                for (int refineDelay = previousDelay + 1; refineDelay < candidateDelay; ++refineDelay) {
                    SimEnd refineEnd;
                    int refineResult = scoreFunction(refineDelay, targetTick, &refineEnd);
                    if (refineEnd == SimEnd::StopSearch) {
                        break;
                    }
                    if (refineResult >= targetTick) {
                        candidateDelay = refineDelay;
                        candidateResult = refineResult;
                        break;
                    }
                }
                return pickSaveTick(candidateDelay, candidateResult, maxDelayTicks, landingTick,
                    [&](int delay) {
                        SimEnd end;
                        int result = scoreFunction(delay, targetTick, &end);
                        return end == SimEnd::StopSearch || result < targetTick ? -1 : result;
                    },
                    [&] { return std::chrono::duration<double, std::milli>(clock::now() - startTime).count() > budgetMilliseconds; });
            }
            previousDelay = candidateDelay;
            if (std::chrono::duration<double, std::milli>(clock::now() - startTime).count() > budgetMilliseconds) {
                if (!isQuiet) {
                    say("prediction budget hit at +{} ticks", candidateDelay);
                    if (debugBestDelay > 0 && debugBestResult > baseDelay + st(4)) {
                        *landingTick = debugBestResult;
                        return debugBestDelay;
                    }
                }
                return 0;
            }
        }
        return 0;
    }

    int searchTwoPass(int horizonTicks, int maxDelayTicks, int baseDelay, int* landingTick, std::function<int(int, int, SimEnd*)> const& scoreFunction,
        bool needsFullSearch = false) {
        isQuickScore = true;
        int candidateDelay = searchSmallest(horizonTicks, maxDelayTicks, baseDelay, landingTick, scoreFunction, state.budgetMilliseconds * 0.5, true, needsFullSearch);
        isQuickScore = false;
        if (candidateDelay > 0) {
            return candidateDelay;
        }
        double remainingBudget = state.budgetMilliseconds - clickMs();
        if (remainingBudget < 0.5) {
            say("prediction budget hit (quick pass only)");
            return 0;
        }
        return searchSmallest(horizonTicks, maxDelayTicks, baseDelay, landingTick, scoreFunction, remainingBudget, false, needsFullSearch);
    }

    int shipScore(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int delayTicks, bool isDown, int horizonTicks, int targetTick,
        SimEnd* simulationEnd) {
        int candidateResult = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, isDown, horizonTicks, -1, targetTick, simulationEnd);
        if (candidateResult >= targetTick || *simulationEnd == SimEnd::StopSearch) {
            return candidateResult;
        }
        for (int marginTicks : SHIP_RECOVERY_TICKS) {
            int turnTick = candidateResult - st(marginTicks);
            if (turnTick < st(WAVE_MIN_TURN_TICKS)) {
                break;
            }
            int runLengthTicks = std::min(horizonTicks, turnTick + st(WAVE_ESCAPE_TICKS));
            SimEnd turnEndReason;
            int turnedTicks = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, isDown, runLengthTicks, turnTick, runLengthTicks, &turnEndReason);
            if (turnedTicks >= runLengthTicks) {
                if (state.captureKillerObject && state.baseEscapeTicks < 0) {
                    state.baseEscapeTicks = turnTick;
                    state.baseCrashTicks = candidateResult;
                }
                return horizonTicks;
            }
        }
        return candidateResult;
    }

    int ufoScore(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int delayTicks, int horizonTicks, int releaseAfterTicks, int targetTick,
        SimEnd* simulationEnd) {
        int baseResult = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, true, horizonTicks, releaseAfterTicks, targetTick, simulationEnd);
        if (baseResult >= targetTick || *simulationEnd == SimEnd::StopSearch || isQuickScore) {
            return baseResult;
        }
        for (int marginTicks : UFO_REFLAP_TICKS) {
            int reflapTick = baseResult - st(marginTicks);
            if (reflapTick < st(4)) {
                break;
            }
            int runLengthTicks = std::min(horizonTicks, reflapTick + st(20));
            state.retapTick = reflapTick;
            SimEnd reflapSimulationEnd;
            int reflappedTicks = simulateOrbs(gameLayer, player1, player2, isDual, delayTicks, true, runLengthTicks, releaseAfterTicks, runLengthTicks, &reflapSimulationEnd);
            state.retapTick = -1;
            if (reflappedTicks >= runLengthTicks) {
                if (state.captureKillerObject && state.baseEscapeTicks < 0) {
                    state.baseEscapeTicks = reflapTick;
                    state.baseCrashTicks = baseResult;
                }
                return horizonTicks;
            }
        }
        return baseResult;
    }

    int searchWave(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, bool isDown, int horizonTicks, int maxDelayTicks, int baseDelay,
        int* landingTick) {
        isMarginUsed = false;
        using clock = std::chrono::steady_clock;
        auto startTime = clock::now();
        int targetTick = std::min(horizonTicks, baseDelay + st(12));
        debugBestDelay = 0;
        debugBestResult = -1;
        int previousDelay = 0;
        for (int candidateDelay : delayLadder(maxDelayTicks)) {
            SimEnd simulationEnd;
            int candidateResult = waveScore(gameLayer, player1, player2, isDual, candidateDelay, isDown, horizonTicks, targetTick, &simulationEnd);
            if (candidateResult > debugBestResult) {
                debugBestResult = candidateResult;
                debugBestDelay = candidateDelay;
            }
            if (simulationEnd == SimEnd::StopSearch) {
                return 0;
            }
            if (candidateResult >= targetTick) {
                for (int refineDelay = previousDelay + 1; refineDelay < candidateDelay; ++refineDelay) {
                    SimEnd refineEnd;
                    int refineResult = waveScore(gameLayer, player1, player2, isDual, refineDelay, isDown, horizonTicks, targetTick, &refineEnd);
                    if (refineEnd == SimEnd::StopSearch) {
                        break;
                    }
                    if (refineResult >= targetTick) {
                        candidateDelay = refineDelay;
                        candidateResult = refineResult;
                        break;
                    }
                }
                *landingTick = candidateResult;
                int const pickedDelay = pickSaveTick(candidateDelay, candidateResult, maxDelayTicks, landingTick,
                    [&](int delay) {
                        SimEnd end;
                        int result = waveScore(gameLayer, player1, player2, isDual, delay, isDown, horizonTicks, targetTick, &end);
                        return end == SimEnd::StopSearch || result < targetTick ? -1 : result;
                    },
                    [&] { return std::chrono::duration<double, std::milli>(clock::now() - startTime).count() > state.budgetMilliseconds; }, true);
                if (pickedDelay != candidateDelay) {
                    isMarginUsed = true;
                }
                return pickedDelay;
            }
            previousDelay = candidateDelay;
            if (std::chrono::duration<double, std::milli>(clock::now() - startTime).count() > state.budgetMilliseconds) {
                say("prediction budget hit at +{} ticks", candidateDelay);
                if (debugBestDelay > 0 && debugBestResult > baseDelay + st(4)) {
                    *landingTick = debugBestResult;
                    return debugBestDelay;
                }
                return 0;
            }
        }
        return 0;
    }

    int searchDelay(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, bool isDown, bool hasWave, int horizonTicks, int maxDelayTicks,
        int releaseAfterTicks, int baseDelay, int* landingTick, bool needsFullSearch = false) {
        using clock = std::chrono::steady_clock;
        auto startTime = clock::now();
        auto hasExceededBudget = [&] {
            return std::chrono::duration<double, std::milli>(clock::now() - startTime).count() > state.budgetMilliseconds;
        };

        int targetTick = needsFullSearch ? horizonTicks : std::min(horizonTicks, baseDelay + st(12));
        debugBestDelay = 0;
        debugBestResult = -1;
        int waveBestDelay = 0;
        int waveBestResult = baseDelay;
        int previousDelay = 0;
        for (int candidateDelay : delayLadder(maxDelayTicks)) {
            SimEnd simulationEnd;
            int candidateResult = simulateOrbs(gameLayer, player1, player2, isDual, candidateDelay, isDown, horizonTicks, releaseAfterTicks, hasWave ? horizonTicks : targetTick, &simulationEnd);
            int const ladderPrevious = previousDelay;
            previousDelay = candidateDelay;
            if (candidateResult > debugBestResult) {
                debugBestResult = candidateResult;
                debugBestDelay = candidateDelay;
            }
            if (simulationEnd == SimEnd::StopSearch) {
                break;
            }
            if (hasWave) {

                if (candidateResult >= horizonTicks && candidateResult - baseDelay >= candidateDelay * 2 + 6) {
                    waveBestDelay = candidateDelay;
                    waveBestResult = candidateResult;
                    break;
                }
                if (candidateResult >= baseDelay + candidateDelay * 2 + 10 && candidateResult > waveBestResult + 2) {
                    waveBestDelay = candidateDelay;
                    waveBestResult = candidateResult;
                    if (candidateResult >= horizonTicks) {
                        break;
                    }
                }
            }
            else if (candidateResult >= targetTick) {
                for (int refineDelay = ladderPrevious + 1; refineDelay < candidateDelay; ++refineDelay) {
                    SimEnd refineEnd;
                    int refineResult = simulateOrbs(gameLayer, player1, player2, isDual, refineDelay, isDown, horizonTicks, releaseAfterTicks, targetTick, &refineEnd);
                    if (refineEnd == SimEnd::StopSearch) {
                        break;
                    }
                    if (refineResult >= targetTick) {
                        candidateDelay = refineDelay;
                        candidateResult = refineResult;
                        break;
                    }
                }

                SimEnd fullSearchEnd;
                if (candidateResult < horizonTicks && simulateOrbs(gameLayer, player1, player2, isDual, candidateDelay, isDown, horizonTicks, releaseAfterTicks, horizonTicks, &fullSearchEnd) < horizonTicks) {
                    for (int innerIndex = candidateDelay + 1; innerIndex <= maxDelayTicks && !hasExceededBudget(); ++innerIndex) {
                        SimEnd innerSimulationEnd;
                        int innerResult = simulateOrbs(gameLayer, player1, player2, isDual, innerIndex, isDown, horizonTicks, releaseAfterTicks, horizonTicks, &innerSimulationEnd);
                        if (innerSimulationEnd == SimEnd::StopSearch) {
                            break;
                        }
                        if (innerResult >= horizonTicks) {
                            *landingTick = innerResult;
                            return innerIndex;
                        }
                    }
                }
                int const need = candidateResult >= horizonTicks ? horizonTicks : targetTick;
                return pickSaveTick(candidateDelay, candidateResult, maxDelayTicks, landingTick,
                    [&](int delay) {
                        SimEnd end;
                        int result = simulateOrbs(gameLayer, player1, player2, isDual, delay, isDown, horizonTicks, releaseAfterTicks, need, &end);
                        return end == SimEnd::StopSearch || result < need ? -1 : result;
                    },
                    hasExceededBudget);
            }
            if (hasExceededBudget()) {
                say("prediction budget hit at +{} ticks", candidateDelay);
                break;
            }
        }
        if (hasWave && waveBestDelay > 0) {
            *landingTick = waveBestResult;
            return waveBestDelay;
        }
        return 0;
    }

    void queueInput(int tickCount, bool isDown, float subTick = 0.f) {
#ifdef GEODE_IS_WINDOWS
        if (!state.queuedInputs.empty() && state.queuedInputs.back().isDown != isDown) {
            tickCount = std::max(tickCount, state.queuedInputs.back().ticksRemaining + 1);
        }
#endif
        state.queuedInputs.push_back({ tickCount, isDown, subTick });
    }

    int searchQueuedPress(PlayLayer* gameLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int earlyTicks, int maxDelayTicks) {
        int const afterTicks = state.queuedInputs.back().ticksRemaining;
        int const lowest = afterTicks + earlyTicks;
        int const fallback = std::max(std::max(state.inputShiftTicks - earlyTicks, afterTicks) + earlyTicks, lowest);
        int const highest = std::max(maxDelayTicks, fallback);
        int horizonTicks = st(std::clamp(state.groundHorizonTicks, 48, 240));
        horizonTicks = std::min(std::max(horizonTicks, highest + st(48)), CUSTOM_TICKS_MAX + 48);

        state.simReplay.clear();
        for (auto const& queued : state.queuedInputs) {
            state.simReplay.emplace_back(queued.ticksRemaining + earlyTicks, queued.isDown);
        }
        struct ReplayReset {
            ~ReplayReset() {
                state.simReplay.clear();
            }
        } replayResetState;

        int const releaseAfterTicks = holdEstimate();
        g_simulationTimedOut = false;
        searchStartTime = std::chrono::steady_clock::now();
        SimEnd simulationEnd;
        int const fallbackResult = simulateOrbs(gameLayer, player1, player2, isDual, fallback, true, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);
        if (g_simulationTimedOut || fallbackResult >= horizonTicks) {
            return -1;
        }
        int const need = std::min(horizonTicks, fallbackResult + st(12));
        for (int delay = lowest; delay <= highest; ++delay) {
            if (delay == fallback) {
                continue;
            }
            if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - searchStartTime).count() > state.budgetMilliseconds) {
                break;
            }
            SimEnd candidateEnd;
            int const result = simulateOrbs(gameLayer, player1, player2, isDual, delay, true, horizonTicks, releaseAfterTicks, need, &candidateEnd);
            if (g_simulationTimedOut) {
                break;
            }
            if (result >= need) {
                return delay;
            }
        }
        g_simulationTimedOut = false;
        return -1;
    }

    double refineSubTick(PlayLayer* playLayer, PlayerObject* player1, PlayerObject* player2, bool isDual, int& savedTick, bool isDown, int horizonTicks,
        int releaseAfterTicks, int landingTick, int earlyTicks) {
        if (isDual || state.skipPressHandling || landingTick <= 0 || savedTick - 1 < std::max(0, earlyTicks) || !subTickReady()) {
            return 0.0;
        }
        using clock = std::chrono::steady_clock;
        auto const refineStart = clock::now();
        double const refineBudgetMs = std::clamp(state.budgetMilliseconds * 0.35, 0.4, 3.0);
        bool aborted = false;
        int probes = 0;
        searchStartTime = refineStart;
        auto safeAt = [&](double delay) {
            if (aborted) {
                return false;
            }
            if (std::chrono::duration<double, std::milli>(clock::now() - refineStart).count() > refineBudgetMs) {
                aborted = true;
                return false;
            }
            int const whole = static_cast<int>(std::floor(delay));
            state.pressFraction = static_cast<float>(delay - whole);
            SimEnd end;
            g_simulationTimedOut = false;
            int const result = simulateOrbs(playLayer, player1, player2, isDual, whole, isDown, horizonTicks, releaseAfterTicks, landingTick, &end);
            state.pressFraction = 0.f;
            bool const timedOut = g_simulationTimedOut;
            g_simulationTimedOut = false;
            return !timedOut && end != SimEnd::StopSearch && result >= landingTick;
        };
        struct FractionReset {
            ~FractionReset() {
                state.pressFraction = 0.f;
            }
        } fractionResetState;

        double const centerTick = static_cast<double>(savedTick);
        if (safeAt(centerTick - 1.0) || safeAt(centerTick + 1.0) || aborted) {
            return 0.0;
        }
        constexpr double RESOLUTION = 1.0 / 128.0;
        double const left = afterdav::timing::bisectEdge(centerTick - 1.0, centerTick, RESOLUTION, 7, safeAt, &probes);
        double const right = afterdav::timing::bisectEdge(centerTick + 1.0, centerTick, RESOLUTION, 7, safeAt, &probes);
        if (aborted) {
            return 0.0;
        }
        double target = afterdav::timing::windowCenter(left, right);
        int whole = static_cast<int>(std::floor(target));
        double fraction = afterdav::timing::quantizeFraction(target - whole, 1.0 / 1024.0);
        if (whole < std::max(0, earlyTicks) || fraction <= 0.0) {
            return 0.0;
        }
        if (!safeAt(static_cast<double>(whole) + fraction)) {
            return 0.0;
        }
        savedTick = whole;
        return fraction;
    }

    bool interceptImpl(GJBaseGameLayer* baseGameLayer, bool isDown, bool isFirstPlayer) {
        if (inEditor()) {
            state.hasAppliedInput = isDown;
            return false;
        }
        WorkFloorReset workFloorReset;
        clickStartTime = std::chrono::steady_clock::now();
        searchStartTime = clickStartTime;
        g_simulationTimedOut = false;
        g_searchWindowTicks = 0;
        g_advantageTicks = 0;
        state.sawSpeedChange = false;
        clickBudget();
        auto* playLayer = GameManager::get()->m_playLayer;
        if (!playLayer || !playLayer->getParent()) {
            return false;
        }

        if (playLayer->m_isPaused) {
            state.hasAppliedInput = isDown;
            return false;
        }

        if (state.ghostPlayer1 && state.ghostOwner != playLayer) {
            dropGhosts();
        }

        auto* gameLevel = playLayer->m_level;
        bool isTwoPlayer = gameLevel && gameLevel->m_twoPlayerMode;
        if (isTwoPlayer && !isFirstPlayer && playLayer->m_gameState.m_isDualMode) {
            return false;
        }
        bool isDual = !isTwoPlayer && playLayer->m_gameState.m_isDualMode && playLayer->m_player2;

#ifdef GEODE_IS_WINDOWS
        if (state.splitPending) {
            state.splitPending = false;
            sendButton(playLayer, state.splitDown);
        }
#endif

        state.isFirstPlayer = isFirstPlayer;
        state.hasRealInput = isDown;
        state.intendedOrbObject = nullptr;
        if (!state.isEnabled) {
            state.hasAppliedInput = isDown;
            return false;
        }
        if (playLayer->m_isPlatformer) {
            state.hasAppliedInput = isDown;
            return false;
        }
        if (!ensureGhosts(playLayer)) {
            state.hasAppliedInput = isDown;
            return false;
        }
        clickStartTime = std::chrono::steady_clock::now();
        searchStartTime = clickStartTime;

        auto* player1 = baseGameLayer->m_player1;
        auto* player2 = isDual ? playLayer->m_player2 : nullptr;

        float midTickFraction = 0.f;
        float tickTravelX = state.tickDeltaX;
        if (state.tickDeltaSpeed > 0.01f && state.tickStartSpeed > 0.01f) {
            float const liveSpeed = player1 && player1->m_playerSpeed > 0.01f ? player1->m_playerSpeed : state.tickStartSpeed;
            tickTravelX *= std::clamp(liveSpeed / state.tickDeltaSpeed, 0.25f, 4.f);
        }
        if (state.tickDeltaDt > 0.0001f && state.tickLengthSeconds > 0.0001f) {
            tickTravelX *= std::clamp(state.tickLengthSeconds / state.tickDeltaDt, 0.125f, 8.f);
        }
        double const clockFraction = state.tickClock.fraction(static_cast<double>(state.tickLengthSeconds));
        if (state.clickBetweenFramesSync && !state.isInRealUpdate && clockFraction > 0.0) {
            midTickFraction = static_cast<float>(afterdav::timing::quantizeFraction(clockFraction, 1.0 / 1024.0));
        }
        else if (state.clickBetweenFramesSync && state.isInRealUpdate && player1 && std::abs(tickTravelX) > 0.01f) {
            midTickFraction = static_cast<float>(afterdav::timing::stepFraction(player1->getPosition().x - state.tickStartPositionX, tickTravelX));
        }
        if (currentTick - state.speedChangeTick <= 2 || currentTick - g_teleportTick <= 2) {
            midTickFraction = 0.f;
        }
        state.firstStepScale = 1.f - midTickFraction;
        struct FirstStepReset {
            ~FirstStepReset() {
                state.firstStepScale = 1.f;
            }
        } firstStepResetState;
        int earlyTicks = midTickFraction > 0.f ? 1 : 0;

        bool hasShip = player1 && (player1->m_isShip || (player2 && player2->m_isShip));
        bool const mixedShipDual = hasShip && player2 && player1->m_isShip != player2->m_isShip;
        if (mixedShipDual && !state.shipBufferEnabled) {
            hasShip = false;
        }
        if (!player1 || player1->m_isDead || (hasShip && !state.shipBufferEnabled)) {
            resetPending();
            state.hasAppliedInput = isDown;
            return false;
        }
        bool const orbModeOk = (!hasShip && !player1->m_isDart && !(player2 && player2->m_isDart))
            || (!player1->m_isShip && !player1->m_isDart)
            || (player2 && !player2->m_isShip && !player2->m_isDart);

        if (state.orbArmed) {
            if (!isDown) {
                if (state.hasAppliedInput) {
                    state.hasAppliedInput = false;
                    return false;
                }
                return true;
            }
            resetPending();
        }

        bool isOrbUnderClick = player1->m_touchingRings && player1->m_touchingRings->count() > 0;
        if (isDual && player2 && player2->m_touchingRings && player2->m_touchingRings->count() > 0) {
            isOrbUnderClick = true;
        }

        if (isOrbUnderClick && touchesOnlyUsedRings(player1, player2)) {
            isOrbUnderClick = false;
        }

        bool const dashingNow = player1->m_isDashing || (player2 && player2->m_isDashing);
        bool const orbBufferCanHold = state.orbBufferEnabled && state.orbBufferTicks > 0 && orbModeOk && !dashingNow;
        if (isDown && isOrbUnderClick && orbBufferCanHold) {
            resetPending();
            if (state.hasAppliedInput) {
                sendButton(playLayer, false);
            }
            state.orbArmed = true;
            state.orbArmedInside = true;
            state.armedOrbTicks = st(30);
            state.ticksSinceInput = 0;
            deliverArmedOrb(playLayer, isDual);
            if (state.orbArmed && g_orbWaitDelay > 0) {
                ++g_orbWaitDelay;
            }
            return true;
        }

        if (isDown && isOrbUnderClick && state.queuedInputs.empty()) {
            state.ticksSinceInput = 0;
            state.hasAppliedInput = isDown;
            return false;
        }

        if (isDown && state.queuedInputs.empty()) {
            state.releaseShiftTicks = 0;
        }

        bool isPlayer1Wave = player1->m_isDart;
        bool hasWave = isPlayer1Wave || (player2 && player2->m_isDart);
        bool isMini = (isPlayer1Wave && player1->m_vehicleSize < 1.f) || (player2 && player2->m_isDart && player2->m_vehicleSize < 1.f);

        if (isDown && state.orbBufferEnabled && state.orbBufferTicks > 0 && !dashingNow && orbModeOk) {
            if (armOrb(playLayer, player1, player2, isDual, state.orbBufferTicks)) {
                state.queuedInputs.clear();
                if (state.hasAppliedInput) {
                    sendButton(playLayer, false);
                }
                state.ticksSinceInput = 0;
                state.rapidInputTicks = 0;
                return true;
            }
        }

        int spamGapTicks = st(hasShip && !hasWave ? std::clamp(state.shipSpamGapTicks, 2, 40) : (hasWave ? std::min(std::clamp(state.spamGapTicks, 4, 40), 8) : std::clamp(state.spamGapTicks, 4, 40)));
        if (state.ticksSinceInput < spamGapTicks) {
            ++state.rapidInputTicks;
        }
        else {
            state.rapidInputTicks = 0;
        }
        state.ticksSinceInput = 0;
        bool hasUfo = player1->m_isBird || (player2 && player2->m_isBird);
        bool hasBall = player1->m_isBall || (player2 && player2->m_isBall);
        bool hasSwing = player1->m_isSwing || (player2 && player2->m_isSwing);
        int const spamStreakNeeded = (hasWave && !hasShip) ? SPAM_STREAK_COUNT * 3 : SPAM_STREAK_COUNT;
        if ((hasWave || hasShip || (hasUfo && state.ufoSmartEnabled) || (hasBall && state.ballSmartEnabled) || (hasSwing && state.swingSmartEnabled)) &&
            state.rapidInputTicks >= spamStreakNeeded) {
            if (state.explainEnabled) {
                say("spam streak: assist skipped ({} fast inputs)", state.rapidInputTicks);
            }
            if (!state.queuedInputs.empty()) {
                for (size_t index = 0; index < state.queuedInputs.size(); ++index) {
                    state.queuedInputs[index].ticksRemaining = static_cast<int>(index);
                }
                if (state.queuedInputs.back().isDown != isDown) {
                    queueInput(static_cast<int>(state.queuedInputs.size()), isDown);
                }
                state.inputShiftTicks = 0;
                return true;
            }
            state.hasAppliedInput = isDown;
            return false;
        }

        if (isDown && !hasWave && !hasShip && !state.hasAppliedInput && state.queuedInputs.size() >= 2 && state.queuedInputs.front().isDown &&
            !state.queuedInputs.back().isDown && state.queuedInputs.front().ticksRemaining > st(24)) {
            resetPending();
            state.releaseShiftTicks = 0;
        }

        if (!state.queuedInputs.empty()) {
            int afterTicks = state.queuedInputs.back().ticksRemaining;
            auto const queueable = [](PlayerObject* queuedPlayer) {
                if (!queuedPlayer) {
                    return true;
                }
                if (queuedPlayer->m_isShip || queuedPlayer->m_isDart || queuedPlayer->m_isRobot) {
                    return false;
                }
                if (queuedPlayer->m_isSpider) {
                    return state.spiderSmartEnabled;
                }
                if (queuedPlayer->m_isBird) {
                    return state.ufoSmartEnabled;
                }
                if (queuedPlayer->m_isSwing) {
                    return state.swingSmartEnabled;
                }
                return true;
            };
            bool const plainQueue = isDown && !hasShip && queueable(player1) && queueable(player2);
            int const queueModeDelay = modeTicksAt(activeModeIndex());
            int const queueMaxDelay = st(queueModeDelay > 0 ? queueModeDelay : state.ticksAllModes);
            if (plainQueue && queueMaxDelay > 0) {
                int const queuedDelay = searchQueuedPress(playLayer, player1, player2, isDual, earlyTicks, queueMaxDelay);
                if (queuedDelay >= 0) {
                    int const queuedTicks = std::max(queuedDelay - earlyTicks, afterTicks);
                    if (state.explainEnabled) {
                        say("second click: own save +{}t", queuedDelay);
                    }
                    state.inputShiftTicks = queuedDelay;
                    queueInput(queuedTicks, isDown);
                    return true;
                }
            }
            queueInput(std::max(state.inputShiftTicks - earlyTicks, afterTicks), isDown);
            return true;
        }

        if (!isPlayer1Wave) {
            bool hasRobot = player1->m_isRobot;
            bool hasSecondWave = false;
            if (player2 && !hasRobot) {
                hasSecondWave = player2->m_isDart;
                if (!hasSecondWave) {
                    hasRobot = player2->m_isRobot;
                }
            }
            bool isDashing = player1->m_isDashing || (player2 && player2->m_isDashing);
            if (!hasSecondWave && !isDown && !hasRobot && !isDashing && !hasShip) {
                if (state.releaseShiftTicks > 0) {
                    state.inputShiftTicks = state.releaseShiftTicks;
                    state.releaseShiftTicks = 0;
                    queueInput(state.inputShiftTicks, false);
                    return true;
                }
                state.hasAppliedInput = false;
                return false;
            }
        }

        bool hasFlyer = isFlying(player1) || (player2 && isFlying(player2));
        bool const mixedDual = hasFlyer && player2 && (!isFlying(player1) || !isFlying(player2));
        int const stageDelayTicks = hasWave ? state.ticksWaveMode : (hasShip ? std::clamp(state.shipMaxDelayTicks, 0, 16) : state.ticksAllModes);
        int const modeDelayTicks = modeTicksAt(activeModeIndex());
        int const baseDelayTicks = modeDelayTicks > 0 ? modeDelayTicks : stageDelayTicks;
        bool const orbBufferActive = state.orbBufferEnabled && state.orbBufferTicks > 0 && isDown && orbModeOk;
        constexpr int HORIZON_CAP_TICKS = CUSTOM_TICKS_MAX + 48;
        int const reachTicks = std::max(baseDelayTicks, orbBufferActive ? state.orbBufferTicks : 0);
        int groundHorizon = std::clamp(state.groundHorizonTicks, 48, 240);
        if ((!hasFlyer || mixedDual) && reachTicks + 48 > groundHorizon) {
            groundHorizon = std::min(reachTicks + 48, HORIZON_CAP_TICKS);
        }
        int flyerHorizon = 48;
        if (hasFlyer && !hasShip && !hasWave && reachTicks > 32) {
            flyerHorizon = std::min(reachTicks + 16, HORIZON_CAP_TICKS);
        }
        int horizonTicks = st(hasFlyer && !mixedDual ? flyerHorizon : groundHorizon);
        if (hasWave) {
            horizonTicks = fullWaveHorizon(isMini);
            if (mixedDual) {
                horizonTicks = std::max(horizonTicks, st(std::min(groundHorizon, 120)));
            }
            if (baseDelayTicks > 60) {
                horizonTicks = std::max(horizonTicks, st(std::min(baseDelayTicks + 20, HORIZON_CAP_TICKS)));
            }
        }
        int maxDelayTicks = st(baseDelayTicks);
        g_advantageTicks = std::clamp(std::max(baseDelayTicks, orbBufferActive ? state.orbBufferTicks : 0), 0, CUSTOM_TICKS_MAX);
        g_searchWindowTicks = std::max(maxDelayTicks, orbBufferActive ? st(state.orbBufferTicks) : 0);
        bool const isFlyerSearch = hasWave || hasShip;
        double const advantageScale = advantageAt(g_advantageTicks).budgetScale;
        if (isFlyerSearch) {
            state.budgetMilliseconds = std::max(state.budgetMilliseconds, state.userBudgetMilliseconds * static_cast<double>(std::clamp(stepScale(), 1.f, 3.f)));
            state.budgetMilliseconds *= advantageScale * (1.0 + 0.5 * std::clamp(static_cast<double>(g_advantageTicks) / static_cast<double>(FLYER_SEARCH_SAFE_TICKS), 0.0, 1.0));
        }
        else {
            state.budgetMilliseconds *= advantageScale;
        }
        setWorkFloor(horizonTicks);
        state.budgetMilliseconds = std::max(state.budgetMilliseconds, g_workFloorMs);
        state.budgetMilliseconds = std::min(state.budgetMilliseconds, budgetCeiling());
        if (maxDelayTicks <= 0 && !orbBufferActive) {
            state.hasAppliedInput = isDown;
            return false;
        }

        bool hasAnyRobot = player1->m_isRobot || (player2 && player2->m_isRobot);
        int releaseAfterTicks = -1;
        if (isDown && !hasWave && !hasShip) {
            releaseAfterTicks = hasAnyRobot ? robotHoldHistory.pick(-1, 50) : holdEstimate();
        }

        bool isGrounded = player1->m_isOnGround && (!player2 || player2->m_isOnGround);
        bool const legacyOrbAlignOn = state.orbAlignEnabled && state.smartEnabled && (!isGrounded || state.orbAlignToGround);
        bool const orbAssistOn = orbBufferActive || legacyOrbAlignOn;
        if (isDown && ((!hasWave && !hasShip) || orbBufferActive) && orbAssistOn) {
            int orbLandingTick = 0;
            int candidateDelay = 0;
            if (candidateDelay <= 0 && legacyOrbAlignOn) {
                candidateDelay = alignOrb(playLayer, player1, player2, isDual, horizonTicks, releaseAfterTicks, 0, &orbLandingTick, 0);
            }
            if (candidateDelay > 0) {
                say("orb {} +{}t ({:g}f) -> {}t", state.wasOrbTiming ? "timing" : "press", candidateDelay, candidateDelay * TICK_DURATION, orbLandingTick);
                state.inputShiftTicks = candidateDelay;
                queueInput(candidateDelay - earlyTicks, isDown);
                return true;
            }
        }

        if (maxDelayTicks <= 0) {
            state.hasAppliedInput = isDown;
            return false;
        }

        g_simulationTimedOut = false;
        searchStartTime = std::chrono::steady_clock::now();
        SimEnd simulationEnd;
        bool isCubeStyleWave = hasWave;
        bool isRobotPress = isDown && hasAnyRobot && !hasWave && state.robotSmartEnabled;
        bool hasSpider = player1->m_isSpider || (player2 && player2->m_isSpider);
        bool isSpiderPress = isDown && hasSpider && !hasWave && !isRobotPress && state.spiderSmartEnabled;
        bool isUfoPress = isDown && hasUfo && !hasWave && !hasShip && state.ufoSmartEnabled;
        bool isSwingPress = isDown && hasSwing && !hasWave && !hasShip && !isUfoPress && state.swingSmartEnabled;
        isUfoPress = isUfoPress || isSwingPress;
        bool isShipInput = hasShip && !hasWave;

        state.hasBaseTouchedDown = false;
        int baseDelay = isCubeStyleWave ? waveScore(playLayer, player1, player2, isDual, 0, isDown, horizonTicks, horizonTicks, &simulationEnd)
                 : isRobotPress    ? robotScore(playLayer, player1, player2, isDual, 0, horizonTicks, horizonTicks, &simulationEnd)
                 : isSpiderPress   ? spiderScore(playLayer, player1, player2, isDual, 0, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd)
                 : isUfoPress      ? ufoScore(playLayer, player1, player2, isDual, 0, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd)
                 : isShipInput     ? shipScore(playLayer, player1, player2, isDual, 0, isDown, horizonTicks, horizonTicks, &simulationEnd)
                                 : simulateOrbs(playLayer, player1, player2, isDual, 0, isDown, horizonTicks, releaseAfterTicks, horizonTicks, &simulationEnd);

        std::string tickTagText = midTickFraction > 0.f ? fmt::format(" @{:.3f}", midTickFraction) : std::string();
        if (g_simulationTimedOut) {
            say("prediction time limit hit, click left alone");
            state.hasAppliedInput = isDown;
            return false;
        }
        if (isCubeStyleWave && baseDelay >= horizonTicks && !g_simulationTimedOut && clickMs() < state.budgetMilliseconds * 0.5) {
            int const openHorizon = std::min(horizonTicks * 3, std::max(horizonTicks, st(HORIZON_CAP_TICKS)));
            if (openHorizon > horizonTicks) {
                SimEnd openEnd;
                int const openBase = waveScore(playLayer, player1, player2, isDual, 0, isDown, openHorizon, openHorizon, &openEnd);
                if (g_simulationTimedOut) {
                    g_simulationTimedOut = false;
                }
                else if (openBase < openHorizon) {
                    horizonTicks = openHorizon;
                    baseDelay = openBase;
                }
            }
        }
        if (baseDelay >= horizonTicks) {
            state.hasAppliedInput = isDown;
            return false;
        }

        bool isGroundPress = isDown && !hasFlyer && !hasAnyRobot && !hasSpider && !hasWave;
        if (isGroundPress && state.lateCrashTicks > 0 && baseDelay >= st(state.lateCrashTicks) && state.hasBaseTouchedDown) {
            state.hasAppliedInput = isDown;
            return false;
        }

        int landingTick = 0;
        int savedTick = 0;
        int neededTicks = (isGroundPress || isRobotPress || isUfoPress) ? horizonTicks : std::min(horizonTicks, baseDelay + st(12));

        g_frontBiasPick = isCubeStyleWave || isShipInput;
        struct FrontBiasReset {
            ~FrontBiasReset() {
                g_frontBiasPick = false;
            }
        } frontBiasResetState;
        savedTick = isCubeStyleWave ? searchWave(playLayer, player1, player2, isDual, isDown, horizonTicks, maxDelayTicks, baseDelay, &landingTick)
              : isRobotPress    ? searchTwoPass(horizonTicks, maxDelayTicks, baseDelay, &landingTick, [&](int candidateDelay, int targetTick, SimEnd* simulationEnd) {
                    return robotScore(playLayer, player1, player2, isDual, candidateDelay, horizonTicks, targetTick, simulationEnd);
                }, true)
              : isSpiderPress   ? searchTwoPass(horizonTicks, maxDelayTicks, baseDelay, &landingTick, [&](int candidateDelay, int targetTick, SimEnd* simulationEnd) {
                    return spiderScore(playLayer, player1, player2, isDual, candidateDelay, horizonTicks, releaseAfterTicks, targetTick, simulationEnd);
                })
              : isShipInput     ? searchSmallest(horizonTicks, maxDelayTicks, baseDelay, &landingTick, [&](int candidateDelay, int targetTick, SimEnd* simulationEnd) {
                    return shipScore(playLayer, player1, player2, isDual, candidateDelay, isDown, horizonTicks, targetTick, simulationEnd);
                })
              : isUfoPress      ? searchTwoPass(horizonTicks, maxDelayTicks, baseDelay, &landingTick, [&](int candidateDelay, int targetTick, SimEnd* simulationEnd) {
                    return ufoScore(playLayer, player1, player2, isDual, candidateDelay, horizonTicks, releaseAfterTicks, targetTick, simulationEnd);
                }, true)
                              : searchDelay(playLayer, player1, player2, isDual, isDown, hasWave, horizonTicks, maxDelayTicks, releaseAfterTicks, baseDelay, &landingTick,
                                    isGroundPress);

        if (g_simulationTimedOut && savedTick <= 0) {
            say("prediction time limit hit, click left alone");
            state.hasAppliedInput = isDown;
            return false;
        }

        struct GhostShiftReset {
            ~GhostShiftReset() {
                state.ghostHorizontalShift = 0.f;
            }
        } ghostShiftResetState;
        bool const isPlainSearch = !isCubeStyleWave && !isRobotPress && !isSpiderPress && !isShipInput && !isUfoPress;
        if (savedTick <= 0 && (state.sawSpeedChange || currentTick - state.speedChangeTick <= st(160)) && isPlainSearch && !g_simulationTimedOut && std::abs(tickTravelX) > 0.01f) {
            float const travel = std::abs(tickTravelX);
            auto const graceStart = std::chrono::steady_clock::now();
            double const graceLimit = std::min(state.budgetMilliseconds, budgetCeiling());
            for (float factor : { 0.5f, -0.5f, 1.f, -1.f, 1.5f, -1.5f, 2.f, -2.f }) {
                if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - graceStart).count() > graceLimit) {
                    break;
                }
                state.ghostHorizontalShift = travel * factor;
                SimEnd shiftedEnd;
                g_simulationTimedOut = false;
                searchStartTime = std::chrono::steady_clock::now();
                int const shiftedBase = simulateOrbs(playLayer, player1, player2, isDual, 0, isDown, horizonTicks, releaseAfterTicks, horizonTicks, &shiftedEnd);
                if (g_simulationTimedOut) {
                    break;
                }
                if (shiftedBase >= horizonTicks) {
                    continue;
                }
                int shiftedLanding = 0;
                int const shiftedSave = searchDelay(playLayer, player1, player2, isDual, isDown, hasWave, horizonTicks, maxDelayTicks, releaseAfterTicks,
                    shiftedBase, &shiftedLanding, isGroundPress);
                if (shiftedSave > 0 && !g_simulationTimedOut) {
                    savedTick = shiftedSave;
                    landingTick = shiftedLanding;
                    baseDelay = shiftedBase;
                    say("speed change: saved with a {:+.2f} tick offset", factor);
                    break;
                }
                state.ghostHorizontalShift = 0.f;
            }
            if (savedTick <= 0) {
                state.ghostHorizontalShift = 0.f;
            }
            g_simulationTimedOut = false;
        }

        auto const extraStartTime = std::chrono::steady_clock::now();
        if (savedTick <= 0) {
            say("no save: {}{} dies in {}t (max {}t, best +{}t -> {}t of {})", isDown ? "press" : "release", tickTagText, baseDelay, maxDelayTicks,
                debugBestDelay, debugBestResult, horizonTicks);
            state.hasAppliedInput = isDown;
            return false;
        }

        if (isGroundPress && savedTick + 2 <= maxDelayTicks && landingTick > 0) {
            g_simulationTimedOut = false;
            searchStartTime = extraStartTime;
            SimEnd firstEnd, secondEnd;
            int const firstResult = simulateOrbs(playLayer, player1, player2, isDual, savedTick + 1, isDown, horizonTicks, releaseAfterTicks, landingTick, &firstEnd);
            if (firstResult >= landingTick &&
                simulateOrbs(playLayer, player1, player2, isDual, savedTick + 2, isDown, horizonTicks, releaseAfterTicks, landingTick, &secondEnd) >= landingTick) {
                ++savedTick;
            }
            g_simulationTimedOut = false;
        }

        if (isDown && !state.skipPressHandling) {
            SimEnd verificationEnd;
            g_simulationTimedOut = false;
            searchStartTime = extraStartTime;
            int verificationHorizonTicks = st(8);
            state.retapTick = -1;
            state.orbClickEnabled = false;
            simulate(playLayer, player1, player2, isDual, savedTick, isDown, verificationHorizonTicks, -1, verificationHorizonTicks, &verificationEnd);
            if (!g_simulationTimedOut && state.pressOrbRingObject != state.intendedOrbObject) {
                if (state.explainEnabled) {
                    say("orb save +{}t rejected: press would use {}, not the clicked orb", savedTick,
                        state.pressOrbRingObject ? "a different ring" : "no ring");
                }
                state.hasAppliedInput = isDown;
                return false;
            }
        }

        if (isRobotPress) {
            releaseAfterTicks = robotUsedHoldTicks;
        }
        float subTickPress = 0.f;
        {
            g_simulationTimedOut = false;
            subTickPress = static_cast<float>(refineSubTick(playLayer, player1, player2, isDual, savedTick, isDown, horizonTicks, releaseAfterTicks, landingTick, earlyTicks));
            g_simulationTimedOut = false;
        }
        double const shownTicks = static_cast<double>(savedTick) + static_cast<double>(subTickPress);
        say("saved {}{} +{:g}t ({:g}f)  {}->{}  [max {}]{}", isDown ? "press" : "release", tickTagText, shownTicks, shownTicks * TICK_DURATION, baseDelay, landingTick, maxDelayTicks,
            isCubeStyleWave && isMarginUsed ? std::string("  +margin")
            : isRobotPress ? fmt::format("  hold {}t", robotUsedHoldTicks) : std::string());
        state.inputShiftTicks = savedTick;
        queueInput(savedTick - earlyTicks, isDown, subTickPress);
        return true;
    }

    bool teleportPortalHit(PlayerObject* playerObject, void const*& lastSeen) {
        auto const* portal = playerObject->m_lastActivatedPortal;
        if (portal == lastSeen) {
            return false;
        }
        lastSeen = portal;
        return portal && portal->m_objectType == GameObjectType::TeleportPortal;
    }

    void noteTeleport(int playerIndex) {
        g_teleportTick = currentTick;
        ++g_teleportCount;
        g_orbWaitDelay = -1;
        g_orbScanFrom = 0;
        g_pathAnchorSet = false;
        state.ghostHorizontalShift = 0.f;
        if (playerIndex == 0) {
            state.lastPressedRing = nullptr;
            state.lastPressedRingTicks = 0;
        }
        if (state.orbArmed) {
            resetPending();
        }
        else if (!state.queuedInputs.empty()) {
            int const base = std::max(0, state.queuedInputs.front().ticksRemaining);
            for (auto& queued : state.queuedInputs) {
                queued.ticksRemaining = std::max(0, queued.ticksRemaining - base);
            }
            state.inputShiftTicks = 0;
            state.releaseShiftTicks = 0;
        }
    }

    void rearmAssist() {
        g_tickEstimator.reset();
        g_motionP1.reset();
        g_motionP2.reset();
        g_teleportTick = -1000000;
        g_lastPortalP1 = nullptr;
        g_lastPortalP2 = nullptr;
        state.tickClock.reset();
        state.splitPending = false;
        state.isSimulating = false;
        state.isInjecting = false;
        state.retapTick = -1;
        state.skipPressHandling = false;
        state.isProbing = false;
        state.probeFull = false;
        state.firstStepScale = 1.f;
        state.rapidInputTicks = 0;
        state.ticksSinceInput = 999;
        state.wasAutoReleased = false;
        g_simulationTimedOut = false;
        g_advantageTicks = 0;
        g_searchWindowTicks = 0;
        isQuickScore = false;
        restoreObjects();
        resetPending();
        forgetPress();
    }

    bool intercept(GJBaseGameLayer* baseGameLayer, bool isDown, bool isFirstPlayer) {
        AssistCost costTimer;
        try {
            return interceptImpl(baseGameLayer, isDown, isFirstPlayer);
        }
        catch (std::exception const& error) {
            log::error("after dav: prediction failed: {}", error.what());
        }
        catch (...) {
            log::error("after dav: prediction failed");
        }
        state.isSimulating = false;
        state.isInjecting = false;
        state.retapTick = -1;
        state.skipPressHandling = false;
        state.isProbing = false;
        state.probeFull = false;
        restoreObjects();
        resetPending();
        state.hasAppliedInput = isDown;
        return false;
    }

    void setStageIndex(int stageIndex) {
        g_stageKeyCapture = false;
        int nextIndex = (stageIndex % stageTotalCount() + stageTotalCount()) % stageTotalCount();
        bool didChange = nextIndex != state.stageIndex;
        state.stageIndex = nextIndex;
        Mod::get()->setSavedValue("stage", state.stageIndex);
        resetPending();
        auto* gameLayer = GameManager::get()->m_playLayer;
        if (gameLayer && !state.wasAutoReleased && state.hasAppliedInput != state.hasRealInput) {
            sendButton(gameLayer, state.hasRealInput, true);
        }
        applyStage();
        rearmAssist();
        refreshAfterdavOverlay();
        if (didChange) {
            say("stage set -> {}", stageBanner());
        }
    }

    void cycleStage(int stageDirection = 1) {
        if (inEditor() || g_stageKeyCapture) {
            return;
        }
        int previousIndex = state.stageIndex;
        setStageIndex(previousIndex + stageDirection);
        if (state.stageIndex != previousIndex) {
            say("{} cycle -> {}", stageKey(), stageBanner());
        }
    }

    void jumpToStage(int stageIndex) {
        if (inEditor() || g_stageKeyCapture) {
            return;
        }
        if (stageIndex < 0 || stageIndex >= stageTotalCount()) {
            return;
        }
        if (stageIndex == state.stageIndex) {
            return;
        }
        setStageIndex(stageIndex);
        say("{} -> {}", stageKeyText(stageIndex), stageBanner());
    }

    void setupStageKeybinds() {
        static auto stageKeyInputListener = KeyboardInputEvent().listen([](KeyboardInputData& data) {
            if (data.action != KeyboardInputData::Action::Press) {
                return false;
            }
            if (g_stageKeyCapture) {
                return false;
            }
            Keybind pressed(data.key, data.modifiers);
            for (int stageIndex = 0; stageIndex < STAGE_TABLE_SIZE + CUSTOM_STAGE_LIMIT; ++stageIndex) {
                auto settingName = stageKeySetting(stageIndex);
                if (settingName.empty() || !keybindOnSetting(settingName, pressed)) {
                    continue;
                }
                jumpToStage(stageIndex);
                return true;
            }
            return false;
        });
        (void)stageKeyInputListener;
    }

    bool g_keyClickHeld[2] = { false, false };

    void keyClick(bool isDown, bool isFirstPlayer) {
        int const slot = isFirstPlayer ? 0 : 1;
        auto* gameLayer = GameManager::get()->m_playLayer;
        if (!gameLayer || !gameLayer->getParent()) {
            g_keyClickHeld[slot] = false;
            return;
        }
        if (isDown) {
            if (g_stageKeyCapture || gameLayer->m_isPaused || g_keyClickHeld[slot]) {
                return;
            }
            g_keyClickHeld[slot] = true;
        }
        else {
            if (!g_keyClickHeld[slot]) {
                return;
            }
            g_keyClickHeld[slot] = false;
        }
        gameLayer->handleButton(isDown, 1, isFirstPlayer);
    }

    void setupExtraKeybinds() {
        listenForKeybindSettingPresses(KEYBIND_CLICK_P1, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (!isRepeat) {
                keyClick(isDown, true);
            }
            return true;
        });
        listenForKeybindSettingPresses(KEYBIND_CLICK_P2, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (!isRepeat) {
                keyClick(isDown, false);
            }
            return true;
        });
        listenForKeybindSettingPresses(KEYBIND_STAGE_PREV, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (isDown && !isRepeat) {
                cycleStage(-1);
            }
            return true;
        });
        listenForKeybindSettingPresses(KEYBIND_PERF_PROTECTION, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (isDown && !isRepeat) {
                bool const enabled = !perfProtectionOn();
                Mod::get()->setSettingValue<bool>("perf-protection", enabled);
                say("performance protection {}", enabled ? "on" : "off");
                refreshAfterdavOverlay();
            }
            return true;
        });
        listenForKeybindSettingPresses(KEYBIND_CLICK_SOUND, [](Keybind const&, bool isDown, bool isRepeat, double) {
            if (isDown && !isRepeat) {
                Mod::get()->setSettingValue<bool>("click-sound-enabled", !clickSoundOn());
                say("{}", clickSoundText());
                refreshAfterdavOverlay();
            }
            return true;
        });
    }

    void startCycleWatcher() {
        std::error_code errorCode;
        auto const triggerPath = cycleTriggerPath();
        std::filesystem::remove(triggerPath, errorCode);
        try {
            std::thread([triggerPath] {
                while (true) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(250));
                    std::error_code errorCode;
                    if (!std::filesystem::exists(triggerPath, errorCode) || errorCode) {
                        continue;
                    }
                    std::filesystem::remove(triggerPath, errorCode);
                    geode::queueInMainThread([] {
                        cycleStage();
                    });
                }
            }).detach();
        }
        catch (...) {
            log::warn("could not start cycle watcher");
        }
    }

    void deliverPending(PlayLayer* gameLayer, PlayerObject* playerObject) {
        if (gameLayer->m_isPaused) {
            return;
        }
        if (state.ticksSinceInput <= 998) {
            ++state.ticksSinceInput;
        }
        if (state.lastPressedRingTicks > 0) {
            --state.lastPressedRingTicks;
        }
        bool isTwoPlayer = gameLayer->m_level && gameLayer->m_level->m_twoPlayerMode;
        bool isDual = !isTwoPlayer && gameLayer->m_gameState.m_isDualMode && gameLayer->m_player2;
        if (!state.shipBufferEnabled && (playerObject->m_isShip || (isDual && gameLayer->m_player2->m_isShip))) {
            resetPending();
            if (state.hasAppliedInput != state.hasRealInput) {
                sendButton(gameLayer, state.hasRealInput);
            }
            return;
        }

        if (state.splitPending) {
            return;
        }

        if (state.orbArmed) {
            deliverArmedOrb(gameLayer, isDual);
            return;
        }

        if (state.queuedInputs.empty()) {
            if (state.hasAppliedInput != state.hasRealInput) {
                sendButton(gameLayer, state.hasRealInput);
            }
            sweepGhostLayer();
            return;
        }

        while (!state.queuedInputs.empty() && state.queuedInputs.front().ticksRemaining <= 0) {
            bool isDown = state.queuedInputs.front().isDown;
            float const subTick = state.queuedInputs.front().subTick;
            state.queuedInputs.pop_front();
            state.releaseShiftTicks = isDown ? state.inputShiftTicks : 0;
            if (isDown != state.hasAppliedInput) {
                if (subTick > 0.f && !isDual && !state.splitPending && subTickReady()) {
                    state.splitPending = true;
                    state.splitDown = isDown;
                    state.splitSeconds = subTick * state.tickLengthSeconds;
                    break;
                }
                sendButton(gameLayer, isDown);
            }
        }
        for (auto& queuedInput : state.queuedInputs) {
            --queuedInput.ticksRemaining;
        }
        if (state.queuedInputs.empty()) {
            state.inputShiftTicks = 0;
        }
    }
}

namespace {
    template <typename Step>
    void runGuarded(char const* label, Step&& step) {
        try {
            step();
        }
        catch (std::exception const& error) {
            log::warn("after dav: {} failed: {}", label, error.what());
        }
        catch (...) {
            log::warn("after dav: {} failed", label);
        }
    }
}

$on_mod(Loaded) {

    log::info("after dav: load start ({})", hostOSName());

    constexpr int STAGE_SCHEMA_VERSION = 2;
    int savedStageIndex = std::clamp(Mod::get()->getSavedValue<int>("stage", 0), 0, stageTotalCount() - 1);
    if (Mod::get()->getSavedValue<int>("stage-schema", 1) < STAGE_SCHEMA_VERSION) {
        if (savedStageIndex == 6) {
            savedStageIndex = stageTotalCount() - 1;
        }
        Mod::get()->setSavedValue("stage", savedStageIndex);
        Mod::get()->setSavedValue("stage-schema", STAGE_SCHEMA_VERSION);
    }
    state.stageIndex = savedStageIndex;
    if (!Mod::get()->getSavedValue<bool>("spam-defaults-313", false)) {
        for (int mode = 0; mode < SM_COUNT; ++mode) {
            Mod::get()->setSettingValue<int64_t>(spamKey("spam-cps-", static_cast<SpamMode>(mode)), SPAM_CPS_DEFAULT[mode]);
            Mod::get()->setSettingValue<bool>(spamKey("spam-mode-", static_cast<SpamMode>(mode)), true);
        }
        Mod::get()->setSettingValue<int64_t>("spam-trigger-cps", 6);
        Mod::get()->setSavedValue("spam-defaults-313", true);
    }
    if (!Mod::get()->getSavedValue<bool>("tutorial-402", false)) {
        Mod::get()->setSavedValue(TUTORIAL_DONE_KEY, false);
        Mod::get()->setSavedValue("tutorial-402", true);
    }
    if (!Mod::get()->getSavedValue<bool>("theme-red-402", false)) {
        Mod::get()->setSettingValue<ccColor3B>("ui-primary-color", ccColor3B(0xE5, 0x23, 0x2B));
        Mod::get()->setSettingValue<ccColor3B>("ui-secondary-color", ccColor3B(0xFF, 0x8A, 0x80));
        Mod::get()->setSettingValue<ccColor3B>("ui-surface-color", ccColor3B(0x17, 0x0C, 0x0D));
        Mod::get()->setSettingValue<ccColor3B>("ui-text-color", ccColor3B(0xF7, 0xE6, 0xE6));
        Mod::get()->setSavedValue("theme-red-402", true);
    }
    if (!Mod::get()->getSavedValue<bool>("theme-red-401", false)) {
        Mod::get()->setSettingValue<ccColor3B>("ui-primary-color", ccColor3B(0xE5, 0x23, 0x2B));
        Mod::get()->setSettingValue<ccColor3B>("ui-secondary-color", ccColor3B(0xFF, 0x8A, 0x80));
        Mod::get()->setSettingValue<ccColor3B>("ui-surface-color", ccColor3B(0x17, 0x0C, 0x0D));
        Mod::get()->setSettingValue<ccColor3B>("ui-text-color", ccColor3B(0xF7, 0xE6, 0xE6));
        Mod::get()->setSavedValue("theme-red-401", true);
    }
    runGuarded("settings", [] { readSettings(); });
    runGuarded("orb buffer", [] { loadOrbBuffer(); });
    runGuarded("stage", [] { applyStage(); });
    runGuarded("crash check", [] { detectLastSessionCrash(); });
    runGuarded("terminal cleanup", [] { removeLegacyTerminalLogs(); });
    runGuarded("terminal log", [] { resetTerminalLog(); });
    if (!isMobileHost()) {
        runGuarded("cycle watcher", [] { startCycleWatcher(); });
    }
    fps::setReporter([](std::string const& text) {
        say("{}", text);
    });
    runGuarded("keybinds", [] { setupKeybinds(); });
    runGuarded("stage keybinds", [] { setupStageKeybinds(); });
    runGuarded("extra keybinds", [] { setupExtraKeybinds(); });
    static auto sceneListener = SceneEvent().listen([](CCScene* scene) {
        g_currentScene = scene;
        g_currentSceneIsEditor = scene && findDescendant<LevelEditorLayer>(scene) != nullptr;
        g_afterdavOverlay = nullptr;
        g_afterdavOverlayScene = nullptr;
        attachAfterdavOverlay(scene);
    });
    (void)sceneListener;
    if (!isMobileHost()) {
        listenForSettingChanges<bool>("terminal-enabled", [](bool enabled) {
            writeTerminalFlags();
            if (!enabled) {
                closeTerminal();
            }
        });
    }
    listenForSettingChanges<bool>("terminal-disable", [](bool disabled) {
        if (disabled) {
            clearRecentLog();
        }
        if (isMobileHost()) {
            return;
        }
        if (disabled) {
            closeTerminal();
            runGuarded("terminal log", [] { resetTerminalLog(); });
        }
        else {
            runGuarded("terminal log", [] { resetTerminalLog(); });
            appendTerminalLog("logs enabled");
        }
    });
    static auto primaryColorListener = listenForSettingChanges<ccColor3B>("ui-primary-color", [](ccColor3B) {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->rebuildDeck();
        }
    });
    static auto secondaryColorListener = listenForSettingChanges<ccColor3B>("ui-secondary-color", [](ccColor3B) {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->rebuildDeck();
        }
    });
    static auto pcLayoutListener = listenForSettingChanges<bool>("ui-pc-layout", [](bool) {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->restyle();
        }
    });
    static auto bgBlurListener = listenForSettingChanges<bool>("ui-bg-blur", [](bool) {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->restyle();
        }
    });
    static auto panelPositionListener = listenForSettingChanges<std::string>("ui-panel-position", [](std::string) {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->restyle();
        }
    });
    static auto panelScaleListener = listenForSettingChanges<double>("ui-panel-scale", [](double) {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->rebuildDeck();
        }
    });
    static auto fontScaleListener = listenForSettingChanges<double>("ui-font-scale", [](double) {
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->rebuildDeck();
        }
    });
    static auto glassListener = listenForSettingChanges<bool>("ui-glass", [](bool glassOn) {
        auto* overlay = activeAfterdavOverlay();
        if (overlay) {
            overlay->rebuildDeck();
        }
        if (glassOn) {
            glass::captureBackdrop(overlay);
        }
    });
    static auto updateCheckListener = listenForSettingChanges<bool>("update-check", [](bool) {
        Mod::get()->setSavedValue<std::string>(SKIPPED_UPDATE_KEY, "");
        (void)Mod::get()->saveData();
    });
    static auto potatoListener = listenForSettingChanges<bool>("potato-mode", [](bool potatoOn) {
        say("potato mode {}", potatoOn ? "on" : "off");
        if (auto* overlay = activeAfterdavOverlay()) {
            overlay->rebuildDeck();
            if (isMobileHost()) {
                overlay->rebuildLauncher();
            }
            if (!potatoOn) {
                glass::captureBackdrop(overlay);
            }
        }
    });
    if (isMobileHost()) {
        static auto launcherGlassListener = listenForSettingChanges<bool>("mobile-launcher-glass", [](bool) {
            if (auto* overlay = activeAfterdavOverlay()) {
                overlay->rebuildLauncher();
            }
        });
        static auto launcherOpacityListener = listenForSettingChanges<double>("mobile-launcher-opacity", [](double) {
            if (auto* overlay = activeAfterdavOverlay()) {
                overlay->rebuildDeck();
            }
        });
        static auto launcherSizeListener = listenForSettingChanges<double>("mobile-launcher-size", [](double) {
            if (auto* overlay = activeAfterdavOverlay()) {
                overlay->rebuildDeck();
            }
        });
        static auto launcherGlowListener = listenForSettingChanges<bool>("mobile-launcher-glow", [](bool) {
            if (auto* overlay = activeAfterdavOverlay()) {
                overlay->rebuildDeck();
            }
        });
        static auto launcherCustomColorListener = listenForSettingChanges<bool>("mobile-launcher-custom-color", [](bool) {
            if (auto* overlay = activeAfterdavOverlay()) {
                overlay->rebuildDeck();
            }
        });
        static auto launcherColorListener = listenForSettingChanges<ccColor3B>("mobile-launcher-color", [](ccColor3B) {
            if (auto* overlay = activeAfterdavOverlay()) {
                overlay->rebuildDeck();
            }
        });
        static auto launcherVisibleListener = listenForSettingChanges<bool>("mobile-floating-button", [](bool floating) {
            if (auto* overlay = activeAfterdavOverlay()) {
                overlay->rebuildDeck();
            }
            auto* scene = CCScene::get();
            if (!scene) {
                return;
            }
            if (floating) {
                if (auto* existing = scene->getChildByID("afterdav-all-modes-button"_spr)) {
                    existing->removeFromParentAndCleanup(true);
                }
            }
            else {
                attachAllModesButton(scene);
            }
        });
        static auto hidePauseListener = listenForSettingChanges<bool>("mobile-hide-pause-button", [](bool) {
            if (auto* overlay = activeAfterdavOverlay()) {
                overlay->rebuildLauncher();
            }
            if (auto* scene = CCScene::get()) {
                refreshPauseButtonHidden(scene);
            }
        });
        static auto allModesListener = listenForSettingChanges<bool>("mobile-button-all-modes", [](bool enabled) {
            auto* scene = CCScene::get();
            if (!scene) {
                return;
            }
            if (enabled) {
                attachAllModesButton(scene);
            }
            else if (auto* existing = scene->getChildByID("afterdav-all-modes-button"_spr)) {
                existing->removeFromParentAndCleanup(true);
            }
        });
        (void)launcherGlassListener;
        (void)launcherOpacityListener;
        (void)launcherSizeListener;
        (void)launcherGlowListener;
        (void)launcherCustomColorListener;
        (void)launcherColorListener;
        (void)launcherVisibleListener;
        (void)hidePauseListener;
        (void)allModesListener;
    }
    (void)primaryColorListener;
    (void)secondaryColorListener;
    (void)panelScaleListener;
    (void)fontScaleListener;
    (void)glassListener;
    say("starting mode: {}", stageBanner());
    say("{} cycles anywhere: 2/2 -> 4/4 -> 8/8 -> 16/8 -> 24/12 -> 32/16 -> 40/20 -> off", stageKey());
    if (isMobileHost()) {
        say("tap the After Dav logo to open the control deck");
    }
    else {
        say("{} opens the control deck", panelKey());
    }
    say("host os: {} ({})", hostOSName(), hostOSDescription());
    log::info("after dav: load complete");
}

namespace {
    class GhostSentinel;
}

namespace {
    class GhostSentinel : public CCNode {
    public:
        PlayLayer* owner = nullptr;

        static GhostSentinel* create(PlayLayer* playLayer) {
            auto* sentinel = new GhostSentinel();
            if (sentinel->init()) {
                sentinel->owner = playLayer;
                sentinel->autorelease();
                return sentinel;
            }
            delete sentinel;
            return nullptr;
        }

        void onExit() override {
            if (state.ghostOwner && state.ghostOwner == owner) {
                dropGhosts();
            }
            CCNode::onExit();
        }
    };
}

namespace {
    bool ensureGhosts(PlayLayer* gameLayer) {
        if (!gameLayer || !gameLayer->getParent() || state.isSimulating) {
            return false;
        }
        if (state.ghostPlayer1 && state.ghostPlayer2 && state.ghostRenderLayer && state.ghostOwner == gameLayer) {
            return true;
        }
        auto* runningScene = CCScene::get();
        if (!runningScene || typeinfo_cast<CCTransitionScene*>(runningScene)) {
            return false;
        }
        if (state.ghostPlayer1 || state.ghostPlayer2 || state.ghostRenderLayer) {
            dropGhosts();
        }
        auto* ghost1 = makeGhost(gameLayer);
        auto* ghost2 = makeGhost(gameLayer);
        state.ghostPlayer1 = ghost1;
        state.ghostPlayer2 = ghost2;
        if (!ghost1 || !ghost2 || !state.ghostRenderLayer) {
            dropGhosts();
            return false;
        }
        state.ghostOwner = gameLayer;
        if (auto* sentinel = GhostSentinel::create(gameLayer)) {
            gameLayer->addChild(sentinel);
        }
        state.ghostLayerBaseIndex = state.ghostRenderLayer->getChildrenCount();
        say("buffer restored | {}", stageText());
        return true;
    }
}

class $modify(AfterdavAppDelegate, AppDelegate) {
    void applicationDidEnterBackground() {
        fps::enterBackground();
        afterdav::phone::enterBackground();
        glass::enterBackground();
        resetPending();
        forgetPress();
        AppDelegate::applicationDidEnterBackground();
    }

    void applicationWillEnterForeground() {
        fps::enterForeground();
        afterdav::phone::enterForeground();
        glass::enterForeground();
        AppDelegate::applicationWillEnterForeground();
        geode::queueInMainThread([] {
            fps::markStale();
        });
    }
};

namespace {
    void muteClicks(int milliseconds) {
        auto const until = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
        if (until > g_silentUntil) {
            g_silentUntil = until;
        }
    }
}

class $modify(BufPlayLayer, PlayLayer) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("PlayLayer::destroyPlayer", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayLayer::playEndAnimationToPos", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayLayer::pauseGame", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayLayer::resume", MOD_HOOK_PRIORITY);
    }

    void destroyPlayer(PlayerObject* playerObject, GameObject* gameObject) {

        if (state.isSimulating || isGhost(playerObject)) {
            if (state.isSimulating) {
                state.hasGhostDied = true;
            }
            return;
        }
        bool wasAlreadyDead = playerObject && playerObject->m_isDead;
        muteClicks(40);
        PlayLayer::destroyPlayer(playerObject, gameObject);
        muteClicks(40);
        if (!playerObject || wasAlreadyDead || !playerObject->m_isDead) {
            return;
        }
        resetPending();
        state.hasAppliedInput = false;
        state.rapidInputTicks = 0;
        forgetPress();
    }

#ifdef AFTERDAV_LEGACY_GEODE
    bool init(GJGameLevel* gameLevel, bool useReplay, bool dontCreateObjects) {
        dropGhosts();
        clearOrbCache();
        state.tickClock.reset();
        state.splitPending = false;
        if (!PlayLayer::init(gameLevel, useReplay, dontCreateObjects)) {
            return false;
        }
#else
    bool init(GJGameLevel* gameLevel, bool dontCreateObjects) {
        dropGhosts();
        clearOrbCache();
        state.tickClock.reset();
        state.splitPending = false;
        if (!PlayLayer::init(gameLevel, dontCreateObjects)) {
            return false;
        }
#endif
        g_inEditor = false;
        dropGhosts();
        readSettings();
        applyStage();
        say("buffer players will initialize on first buffered input");
        checkForUpdates(false);
        state.hasRealInput = false;
        state.hasAppliedInput = false;
        state.isFirstPlayer = true;
        state.ticksSinceInput = 999;
        state.rapidInputTicks = 0;
        state.wasAutoReleased = false;
        forgetPress();
        resetPending();
        simple::resetCache();
        turbo::reset();
        if (turbo::liteOn()) {
            lift::beginSwitch();
        }
        warmClickSounds();
        scheduleAfterdavOverlay(this);
        return true;
    }

    void onQuit() {
        clearOrbCache();
        fps::release();
        simple::resetCache();
        turbo::reset();
        resetPending();
        dropGhosts();
        PlayLayer::onQuit();
    }

    void resetLevel() {
        g_dht.clear();
        lift::beginSwitch();
        spamReset();
        resetPending();
        forgetPress();
        state.hasAppliedInput = false;
        state.wasAutoReleased = false;
        muteClicks(40);
        PlayLayer::resetLevel();
        muteClicks(40);
        spamReset();
        state.hasRealInput = false;
        state.hasAppliedInput = false;
        state.wasAutoReleased = false;
        state.rapidInputTicks = 0;
        state.ticksSinceInput = 999;
        resetPending();
        forgetPress();
    }

    void pauseGame(bool isUnfocused) {
        if (isUnfocused) {
            fps::markStale();
        }
        resetPending();
        state.rapidInputTicks = 0;
        state.ticksSinceInput = 999;
        state.wasAutoReleased = false;
        forgetPress();
        sweepGhostLayer();
        PlayLayer::pauseGame(isUnfocused);
    }

    void levelComplete() {
        if (!safeModeOn()) {
            PlayLayer::levelComplete();
            return;
        }
        bool const wasTestMode = m_isTestMode;
        m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = wasTestMode;
    }

    void resume() {
        resetPending();
        state.rapidInputTicks = 0;
        state.ticksSinceInput = 999;
        state.wasAutoReleased = false;
        forgetPress();
        sweepGhostLayer();
        PlayLayer::resume();
    }

    void playEndAnimationToPos(CCPoint targetPosition) {
        if (state.isSimulating) {
            return;
        }
        PlayLayer::playEndAnimationToPos(targetPosition);
    }
};

namespace {
    CCMenuItemSpriteExtra* findPauseSettingsButton(CCNode* root) {
        if (auto* byId = typeinfo_cast<CCMenuItemSpriteExtra*>(root->getChildByIDRecursive("options-button"))) {
            return byId;
        }
        auto* gearFrame = CCSpriteFrameCache::get()->spriteFrameByName("GJ_optionsBtn02_001.png");
        if (!gearFrame) {
            return nullptr;
        }
        std::function<CCMenuItemSpriteExtra*(CCNode*)> search = [&](CCNode* node) -> CCMenuItemSpriteExtra* {
            auto* children = node->getChildren();
            if (!children) {
                return nullptr;
            }
            for (auto* child : CCArrayExt<CCNode*>(children)) {
                if (auto* item = typeinfo_cast<CCMenuItemSpriteExtra*>(child)) {
                    if (auto* sprite = typeinfo_cast<CCSprite*>(item->getNormalImage())) {
                        if (sprite->isFrameDisplayed(gearFrame)) {
                            return item;
                        }
                    }
                }
                if (auto* found = search(child)) {
                    return found;
                }
            }
            return nullptr;
        };
        return search(root);
    }
}

namespace {
    constexpr char const* PAUSE_BUTTON_X_KEY = "pause-button-x";
    constexpr char const* PAUSE_BUTTON_Y_KEY = "pause-button-y";
    constexpr float PAUSE_BUTTON_DRAG_SLOP = 12.f;
    constexpr float PAUSE_BUTTON_TOUCH_PAD = 12.f;

    CCRect pauseSafeArea() {
        auto safeArea = geode::utils::getSafeAreaRect();
        if (safeArea.size.width <= 1.f || safeArea.size.height <= 1.f) {
            auto winSize = CCDirector::get()->getWinSize();
            safeArea = CCRect(0.f, 0.f, winSize.width, winSize.height);
        }
        return buttonArea(safeArea);
    }

    CCNode* makePauseButtonFace(float size) {
        auto* face = CCNode::create();
        if (!face) {
            return nullptr;
        }
        face->setContentSize(CCSize(size, size));
        face->setAnchorPoint(CCPoint(0.5f, 0.5f));

        for (int ring = 5; ring >= 1; --ring) {
            auto* copy = makeLogoMark(size);
            if (!copy) {
                break;
            }
            float const grow = 1.f + 0.048f * static_cast<float>(ring);
            copy->setScale(copy->getScale() * grow);
            copy->setAnchorPoint(CCPoint(0.5f, 0.5f));
            copy->setPosition(CCPoint(size * 0.5f, size * 0.5f));
            copy->setOpacity(static_cast<GLubyte>(14 + (5 - ring) * 14));
            copy->setBlendFunc({ GL_SRC_ALPHA, GL_ONE });
            face->addChild(copy, 0);
        }

        if (auto* logo = makeLogoMark(size)) {
            logo->setAnchorPoint(CCPoint(0.5f, 0.5f));
            logo->setPosition(CCPoint(size * 0.5f, size * 0.5f));
            face->addChild(logo, 1);
        }
        return face;
    }
}

class AfterdavPauseButton : public CCLayer {
public:
    static AfterdavPauseButton* create(float size, bool hideable = false) {
        auto* node = new AfterdavPauseButton();
        if (node) {
            node->m_hideable = hideable;
        }
        if (node && node->init(size)) {
            node->autorelease();
            return node;
        }
        CC_SAFE_DELETE(node);
        return nullptr;
    }

    void refreshHidden() {
        if (m_face) {
            m_face->setVisible(!(m_hideable && Mod::get()->getSettingValue<bool>("mobile-hide-pause-button")));
        }
    }

    void settleAt(CCPoint const& fallback) {
        auto safeArea = pauseSafeArea();
        CCPoint target = fallback;
        double savedX = Mod::get()->getSavedValue<double>(PAUSE_BUTTON_X_KEY, -1.0);
        double savedY = Mod::get()->getSavedValue<double>(PAUSE_BUTTON_Y_KEY, -1.0);
        if (savedX >= 0.0 && savedX <= 1.0 && savedY >= 0.0 && savedY <= 1.0) {
            CCPoint world(
                safeArea.getMinX() + static_cast<float>(savedX) * safeArea.size.width,
                safeArea.getMinY() + static_cast<float>(savedY) * safeArea.size.height
            );
            target = windowToLocal(world);
        }
        setHomePosition(target);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!touch || !m_face) {
            return false;
        }
        CCPoint local = convertTouchToNodeSpace(touch);
        float const reach = m_size * 0.5f + PAUSE_BUTTON_TOUCH_PAD;
        float deltaX = local.x - m_home.x;
        float deltaY = local.y - m_home.y;
        if (deltaX * deltaX + deltaY * deltaY > reach * reach) {
            return false;
        }
        m_dragging = true;
        m_moved = false;
        m_dragStart = local;
        m_dragOffset = CCPoint(m_home.x - local.x, m_home.y - local.y);
        m_face->stopAllActions();
        m_face->runAction(CCScaleTo::create(animTime(0.08f), 0.9f));
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_dragging || !m_face || !touch) {
            return;
        }
        CCPoint local = convertTouchToNodeSpace(touch);
        float deltaX = local.x - m_dragStart.x;
        float deltaY = local.y - m_dragStart.y;
        if (!m_moved && deltaX * deltaX + deltaY * deltaY > PAUSE_BUTTON_DRAG_SLOP * PAUSE_BUTTON_DRAG_SLOP) {
            m_moved = true;
            m_face->stopAllActions();
            m_face->runAction(CCScaleTo::create(animTime(0.08f), 1.08f));
        }
        if (!m_moved) {
            return;
        }
        setHomePosition(CCPoint(local.x + m_dragOffset.x, local.y + m_dragOffset.y));
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        if (!m_dragging) {
            return;
        }
        m_dragging = false;
        if (m_face) {
            m_face->stopAllActions();
            m_face->runAction(CCScaleTo::create(animTime(0.1f), 1.f));
        }
        if (m_moved) {
            m_moved = false;
            savePosition();
            return;
        }

        Loader::get()->queueInMainThread([] {
            toggleAfterdavPanel();
        });
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        m_dragging = false;
        m_moved = false;
        if (m_face) {
            m_face->stopAllActions();
            m_face->setScale(1.f);
        }
    }

protected:
    bool init(float size) {
        if (!CCLayer::init()) {
            return false;
        }
        auto winSize = CCDirector::get()->getWinSize();
        setContentSize(winSize);
        setAnchorPoint(CCPoint(0.f, 0.f));
        setPosition(CCPoint(0.f, 0.f));
        setTouchMode(kCCTouchesOneByOne);
        setTouchPriority(-1001);
        setTouchEnabled(true);

        m_size = size;
        m_home = CCPoint(winSize.width * 0.5f, winSize.height * 0.5f);
        m_face = makePauseButtonFace(size);
        if (m_face) {
            m_face->setPosition(m_home);
            addChild(m_face, 1);
            refreshHidden();
        }
        return true;
    }

private:
    void setHomePosition(CCPoint const& position) {
        m_home = position;
        clampHome();
        if (m_face) {
            m_face->setPosition(m_home);
        }
    }

    void clampHome() {
        auto safeArea = pauseSafeArea();
        CCPoint low = windowToLocal(CCPoint(safeArea.getMinX(), safeArea.getMinY()));
        CCPoint high = windowToLocal(CCPoint(safeArea.getMaxX(), safeArea.getMaxY()));
        float const margin = m_size * 0.5f + (longPhoneMode() ? 0.f : 2.f);
        float minX = std::min(low.x, high.x) + margin;
        float maxX = std::max(low.x, high.x) - margin;
        float minY = std::min(low.y, high.y) + margin;
        float maxY = std::max(low.y, high.y) - margin;
        if (maxX <= minX) {
            minX = maxX = (low.x + high.x) * 0.5f;
        }
        if (maxY <= minY) {
            minY = maxY = (low.y + high.y) * 0.5f;
        }
        m_home = CCPoint(std::clamp(m_home.x, minX, maxX), std::clamp(m_home.y, minY, maxY));
    }

    void savePosition() {
        CCPoint world = localToWindow(m_home);
        auto safeArea = pauseSafeArea();
        double normalizedX = (world.x - safeArea.getMinX()) / std::max(1.f, safeArea.size.width);
        double normalizedY = (world.y - safeArea.getMinY()) / std::max(1.f, safeArea.size.height);
        Mod::get()->setSavedValue(PAUSE_BUTTON_X_KEY, std::clamp(normalizedX, 0.0, 1.0));
        Mod::get()->setSavedValue(PAUSE_BUTTON_Y_KEY, std::clamp(normalizedY, 0.0, 1.0));
    }

    CCPoint windowToLocal(CCPoint const& world) {
        auto* parent = getParent();
        return parent ? parent->convertToNodeSpace(world) : world;
    }

    CCPoint localToWindow(CCPoint const& local) {
        auto* parent = getParent();
        return parent ? parent->convertToWorldSpace(local) : local;
    }

    float m_size = 0.f;
    CCPoint m_home;
    CCPoint m_dragStart;
    CCPoint m_dragOffset;
    bool m_dragging = false;
    bool m_moved = false;
    bool m_hideable = false;
    CCNode* m_face = nullptr;
};

class $modify(BufPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        if (!isMobileHost() || showFloatingLauncher()) {
            return;
        }
        if (Mod::get()->getSettingValue<bool>("mobile-button-all-modes")) {
            auto* runningScene = CCScene::get();
            if (runningScene && runningScene->getChildByID("afterdav-all-modes-button"_spr)) {
                return;
            }
        }
        if (this->getChildByID("afterdav-pause-button"_spr)) {
            return;
        }

        auto* settingsButton = findPauseSettingsButton(this);
        if (!settingsButton || !settingsButton->getParent()) {
            log::warn("after dav: could not find the settings button in the pause menu");
            return;
        }

        float scaleX = 1.f;
        float scaleY = 1.f;
        for (CCNode* node = settingsButton; node && node != this; node = node->getParent()) {
            scaleX *= node->getScaleX();
            scaleY *= node->getScaleY();
        }
        auto settingsContent = settingsButton->getContentSize();
        float width = settingsContent.width * scaleX;
        float height = settingsContent.height * scaleY;
        if (width <= 1.f || height <= 1.f) {
            return;
        }

        float size = std::min(width, height) * 0.9f;
        CCPoint worldPosition = settingsButton->getParent()->convertToWorldSpace(settingsButton->getPosition());
        CCPoint localPosition = this->convertToNodeSpace(worldPosition);

        float const gap = 8.f;
        CCPoint fallback(localPosition.x, localPosition.y - height * 0.5f - gap - size * 0.5f);
        if (fallback.y - size * 0.5f < 4.f) {
            fallback = CCPoint(localPosition.x - width * 0.5f - gap - size * 0.5f, localPosition.y);
        }

        auto* button = AfterdavPauseButton::create(size, true);
        if (!button) {
            return;
        }
        button->setID("afterdav-pause-button"_spr);
        this->addChild(button, 100);
        button->settleAt(fallback);
    }
};

namespace {
    void refreshPauseButtonHidden(CCScene* scene) {
        if (auto* allModes = typeinfo_cast<AfterdavPauseButton*>(scene->getChildByID("afterdav-all-modes-button"_spr))) {
            allModes->refreshHidden();
        }
        if (auto* pauseLayer = findDescendant<PauseLayer>(scene)) {
            if (auto* button = typeinfo_cast<AfterdavPauseButton*>(pauseLayer->getChildByID("afterdav-pause-button"_spr))) {
                button->refreshHidden();
            }
        }
    }

    void attachAllModesButton(CCScene* scene) {
        if (!scene || !isMobileHost() || showFloatingLauncher() || !Mod::get()->getSettingValue<bool>("mobile-button-all-modes")) {
            return;
        }
        std::string const buttonId = "afterdav-all-modes-button"_spr;
        if (scene->getChildByID(buttonId)) {
            return;
        }
        auto winSize = CCDirector::get()->getWinSize();
        float const size = 34.f * launcherSize();
        auto* button = AfterdavPauseButton::create(size, true);
        if (!button) {
            return;
        }
        button->setID(buttonId);
        scene->addChild(button, 9998);
        button->settleAt(CCPoint(winSize.width - size, winSize.height * 0.5f));
    }
}

class $modify(BufMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        this->runAction(CCSequence::create(
            CCDelayTime::create(0.2f),
            CallFuncExt::create([] {

                log::info("after dav: menu ready");
                checkForUpdates(true);
                if (!showUpdatePopup()) {
                    showStartupNotice();
                }
            }),
            nullptr
        ));
        scheduleAfterdavOverlay(this);
        return true;
    }
};

class $modify(BufEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* gameLevel, bool withoutUI) {
        bool isSuccess = LevelEditorLayer::init(gameLevel, withoutUI);
        g_inEditor = true;
        dropGhosts();
        detachAfterdavOverlay();
        return isSuccess;
    }

    void onExit() {
        g_inEditor = false;
        dropGhosts();
        LevelEditorLayer::onExit();
    }
};

class $modify(BufHardStreak, HardStreak) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("HardStreak::addPoint", MOD_HOOK_PRIORITY);
    }

    void addPoint(CCPoint touchPoint) {
        if (state.isSimulating || (afterdav::boost::on(12) && PlayLayer::get())) {
            return;
        }
        HardStreak::addPoint(touchPoint);
    }
};

class $modify(BufEffectGameObject, EffectGameObject) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("EffectGameObject::triggerObject", MOD_HOOK_PRIORITY);
    }

    void triggerObject(GJBaseGameLayer* gameLayer, int uniqueId, GameIntList const* remapKeyVector) {
        if (state.isSimulating) {
            return;
        }
        EffectGameObject::triggerObject(gameLayer, uniqueId, remapKeyVector);
    }
};

static bool effectAllowed(GameObject* gameObject) {
    static std::unordered_map<GameObject*, int> played;
    if (!gameObject || !PlayLayer::get()) {
        return true;
    }
    if (played.size() > 512) {
        played.clear();
    }
    int const quietTicks = std::max(120, st(120));
    auto [entry, isNew] = played.try_emplace(gameObject, currentTick);
    if (isNew) {
        return true;
    }
    int const elapsed = currentTick - entry->second;
    entry->second = currentTick;
    return elapsed < 0 || elapsed >= quietTicks;
}

class $modify(BufGameObject, GameObject) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("GameObject::playShineEffect", MOD_HOOK_PRIORITY);
    }

    void playShineEffect() {
        if (state.isSimulating || (afterdav::boost::on(9) && PlayLayer::get())) {
            return;
        }
        if (!effectAllowed(this)) {
            return;
        }
        GameObject::playShineEffect();
    }
};

class $modify(BufRingObject, RingObject) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("RingObject::spawnCircle", MOD_HOOK_PRIORITY);
    }

    void spawnCircle() {
        if (state.isSimulating || (afterdav::boost::on(10) && PlayLayer::get())) {
            return;
        }
        if (!effectAllowed(this)) {
            return;
        }
        RingObject::spawnCircle();
    }
};

class $modify(BufPlayerObject, PlayerObject) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("PlayerObject::playSpiderDashEffect", MOD_HOOK_PRIORITY);

        (void)self.setHookPriority("PlayerObject::update", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayerObject::pushButton", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayerObject::releaseButton", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayerObject::incrementJumps", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayerObject::ringJump", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayerObject::playDeathEffect", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("PlayerObject::playerDestroyed", MOD_HOOK_PRIORITY);
    }

    bool pushButton(PlayerButton button) {
        if (button == PlayerButton::Jump && !state.isSimulating && !isGhost(this)) {
            auto* gameLayer = GameManager::get()->m_playLayer;
            if (gameLayer && (this == gameLayer->m_player1 || this == gameLayer->m_player2)
                && std::chrono::steady_clock::now() >= g_silentUntil) {
                g_soundHeld = true;
                playClickSound(false, currentTick);
            }
        }
        return PlayerObject::pushButton(button);
    }

    bool releaseButton(PlayerButton button) {
        if (button == PlayerButton::Jump && !state.isSimulating && !isGhost(this)) {
            auto* gameLayer = GameManager::get()->m_playLayer;
            if (gameLayer && (this == gameLayer->m_player1 || this == gameLayer->m_player2)
                && std::chrono::steady_clock::now() >= g_silentUntil) {
                playReleaseSound(currentTick);
            }
        }
        return PlayerObject::releaseButton(button);
    }

    void update(float deltaTime) {
        if (state.isSimulating) {
            PlayerObject::update(deltaTime);
            return;
        }
        auto* gameLayer = GameManager::get()->m_playLayer;
        bool startsTick = false;
        float tickSample = 0.f;
        float abandonedSample = 0.f;
        if (gameLayer && this == gameLayer->m_player1 && !gameLayer->m_isPaused) {
            state.tickClock.advance(static_cast<double>(deltaTime), static_cast<double>(state.tickLengthSeconds));
            startsTick = state.tickClock.startsTick;
            abandonedSample = static_cast<float>(state.tickClock.abandoned);
            if (state.tickClock.endsTick) {
                tickSample = static_cast<float>(state.tickClock.total);
            }
            else if (deltaTime > 0.f && state.tickLengthSeconds > 0.f && deltaTime < state.tickLengthSeconds * 0.6f) {
                state.cbfSeen = true;
            }
        }
        if (startsTick) {
            AssistCost costTimer;
            ++currentTick;
            if ((state.isEnabled || g_pathCfg.enabled) && !state.ghostPlayer1 && !state.isSimulating) {
                ensureGhosts(gameLayer);
            }
            if (state.isEnabled && state.ghostPlayer1 && gameLayer && (currentTick & 1) == 0) {
                warmBufferCaches(gameLayer);
            }
            if (dhtConfig().active() && state.isEnabled && state.ghostPlayer1 && gameLayer) {
                observeHazards(gameLayer, getPositionX());
            }
            if (((g_pathCfg.enabled && g_pathPrewarm) || state.isEnabled) && state.ghostPlayer1 && g_pathWarmed != state.ghostPlayer1 && gameLayer && currentTick > 2) {
                g_pathWarmed = state.ghostPlayer1;
                pathWarm(gameLayer, this);
            }
            if (!g_spamActive) {
                pathAutoStart(gameLayer, this);
            }
            if (g_spamActive) {
                spamTick(gameLayer, this, static_cast<unsigned>(currentTick));
            }
            if (state.isEnabled && !g_spamActive) {
                deliverPending(gameLayer, this);
            }
        }

        bool isFirstPlayer = gameLayer && this == gameLayer->m_player1;
        bool const isSecondPlayer = gameLayer && !isFirstPlayer && this == gameLayer->m_player2 && gameLayer->m_gameState.m_isDualMode && !gameLayer->m_isPaused;
        float const velocityStep = std::abs(static_cast<float>(m_yVelocity)) * deltaTime;
        float secondStartX = 0.f;
        float secondStartY = 0.f;
        if (isSecondPlayer) {
            secondStartX = getPosition().x;
            secondStartY = getPosition().y;
        }
        if (isFirstPlayer) {
            sampleFrameGuard();

            state.tickStartPositionX = getPosition().x;
            state.tickStartPositionY = getPosition().y;
            state.tickStartSpeed = m_playerSpeed;
            if (std::abs(m_playerSpeed - state.lastRealSpeed) > 0.001f) {
                state.lastRealSpeed = m_playerSpeed;
                state.speedChangeTick = currentTick;
            }
            state.isInRealUpdate = true;
        }
        if (isFirstPlayer && state.splitPending && gameLayer) {
            if (state.splitSeconds < deltaTime) {
                float const head = std::max(0.f, state.splitSeconds);
                if (head > 0.f) {
                    PlayerObject::update(head);
                }
                state.splitPending = false;
                sendButton(gameLayer, state.splitDown);
                PlayerObject::update(deltaTime - head);
            }
            else {
                state.splitSeconds -= deltaTime;
                PlayerObject::update(deltaTime);
            }
        }
        else {
            PlayerObject::update(deltaTime);
        }
        if (isFirstPlayer) {
            state.isInRealUpdate = false;
            float deltaX = getPosition().x - state.tickStartPositionX;
            float const average = state.tickLengthSeconds;
            bool const fullStep = !(average > 0.f) || deltaTime >= average * 0.85f;
            float const deltaY = m_isSpider ? 0.f : getPosition().y - state.tickStartPositionY;
            bool const portalHop = teleportPortalHit(this, g_lastPortalP1);
            bool const jumped = portalHop || g_motionP1.jumped(deltaX, deltaY, velocityStep, state.tickDeltaX);
            if (jumped) {
                g_motionP1.reset();
                noteTeleport(0);
            }
            else if (fullStep) {
                g_motionP1.learn(deltaX, deltaY);
            }
            if (fullStep && !jumped && std::abs(deltaX) > 0.01f) {
                state.tickDeltaX = deltaX;
                state.tickDeltaSpeed = state.tickStartSpeed;
                state.tickDeltaDt = deltaTime;
            }
            for (float const sample : { abandonedSample, tickSample }) {
                if (!(sample > 0.f)) {
                    continue;
                }
                float const current = state.tickLengthSeconds;
                auto const tickUpdate = afterdav::timing::trackTick(g_tickEstimator, current, sample);
                if (tickUpdate.changed && current > 0.f && state.tickDeltaDt > 0.0001f) {
                    state.tickDeltaX *= std::clamp(tickUpdate.length / state.tickDeltaDt, 0.125f, 8.f);
                    state.tickDeltaDt = tickUpdate.length;
                }
                state.tickLengthSeconds = tickUpdate.length;
                dvspam::ticksPerSecond = dvspam::TICKS_PER_SECOND * static_cast<double>(stepScale());
            }
        }
        if (isSecondPlayer && deltaTime > 0.f) {
            float const moveX = getPosition().x - secondStartX;
            float const moveY = m_isSpider ? 0.f : getPosition().y - secondStartY;
            bool const portalHop = teleportPortalHit(this, g_lastPortalP2);
            if (portalHop || g_motionP2.jumped(moveX, moveY, velocityStep, state.tickDeltaX)) {
                g_motionP2.reset();
                noteTeleport(1);
            }
            else if (afterdav::timing::wholeStep(deltaTime, state.tickLengthSeconds) && deltaTime >= state.tickLengthSeconds * 0.85f) {
                g_motionP2.learn(moveX, moveY);
            }
        }
        if (gameLayer && !isGhost(this)) {
            if (this == gameLayer->m_player1) {
                simple::tickPlayer(this, 0);
            }
            else if (this == gameLayer->m_player2) {
                simple::tickPlayer(this, 1);
            }
        }
    }

    void incrementJumps() {
        if (state.isSimulating) {
            return;
        }
        PlayerObject::incrementJumps();
    }

    bool ghostEffect() {
        return state.isSimulating && isGhost(this);
    }

    bool boostFx(int index) {
        return !state.isSimulating && afterdav::boost::inLevel(index);
    }

    bool fxOff(simple::Opt option, int boostIndex = -1) {
        return ghostEffect() || (!state.isSimulating && (simple::active(option) || (boostIndex >= 0 && afterdav::boost::inLevel(boostIndex))));
    }

    void spawnCircle() {
        if (!fxOff(simple::Opt::Rings, 14)) PlayerObject::spawnCircle();
    }

    void spawnDualCircle() {
        if (!fxOff(simple::Opt::Rings, 14)) PlayerObject::spawnDualCircle();
    }

    void spawnPortalCircle(ccColor3B portalColor, float initialRadius) {
        if (!fxOff(simple::Opt::Rings, 14)) PlayerObject::spawnPortalCircle(portalColor, initialRadius);
    }

    void spawnScaleCircle() {
        if (!fxOff(simple::Opt::Rings, 15)) PlayerObject::spawnScaleCircle();
    }

    void playBumpEffect(int gameObjectType, GameObject* gameObject) {
        if (!fxOff(simple::Opt::Impacts, 16)) PlayerObject::playBumpEffect(gameObjectType, gameObject);
    }

#ifndef GEODE_IS_IOS
    void playSpawnEffect() {
        if (!fxOff(simple::Opt::Spawn, 17)) PlayerObject::playSpawnEffect();
    }

    void createFadeOutDartStreak() {
        if (!fxOff(simple::Opt::WaveTrail, 19)) PlayerObject::createFadeOutDartStreak();
    }

    void fadeOutStreak2(float fadeDuration) {
        if (!fxOff(simple::Opt::FadeTrail, 20)) PlayerObject::fadeOutStreak2(fadeDuration);
    }

    void playDynamicSpiderRun() {
        if (!ghostEffect() && !boostFx(21)) PlayerObject::playDynamicSpiderRun();
    }

    void animatePlatformerJump(float jumpScale) {
        if (!ghostEffect()) PlayerObject::animatePlatformerJump(jumpScale);
    }

    void runBallRotation(float speedValue) {
        if (!ghostEffect()) PlayerObject::runBallRotation(speedValue);
    }

    void runBallRotation2() {
        if (!ghostEffect()) PlayerObject::runBallRotation2();
    }

    void runNormalRotation(bool isNotNormalMode, float speedValue) {
        if (!ghostEffect()) PlayerObject::runNormalRotation(isNotNormalMode, speedValue);
    }
#endif

    void toggleGhostEffect(GhostType ghostType) {
        if (!ghostEffect()) PlayerObject::toggleGhostEffect(ghostType);
    }

    void activateStreak() {
        if (!ghostEffect()) PlayerObject::activateStreak();
    }

    void playSpiderDashEffect(CCPoint fromPoint, CCPoint toPoint) {
        if (state.isSimulating || simple::active(simple::Opt::Impacts) || (afterdav::boost::on(11) && PlayLayer::get())) {
            return;
        }
        PlayerObject::playSpiderDashEffect(fromPoint, toPoint);
    }

    void playDeathEffect() {
        if (state.isSimulating || isGhost(this)) {
            return;
        }
        PlayerObject::playDeathEffect();
    }

    void playerDestroyed(bool suppressEffects) {
        if (state.isSimulating || isGhost(this)) {
            if (state.isSimulating) {
                state.hasGhostDied = true;
            }
            return;
        }
        PlayerObject::playerDestroyed(suppressEffects);
    }

#ifndef GEODE_IS_IOS
    void playCompleteEffect(bool suppressEffects, bool isInstant) {
        if (!ghostEffect() && !boostFx(18)) PlayerObject::playCompleteEffect(suppressEffects, isInstant);
    }
#endif

    void ringJump(RingObject* ringObject, bool skipCollisionCheck) {
        if (state.isSimulating) {
            if (!state.smartEnabled || !isGhost(this)) {
                return;
            }
            if (state.inOrbBoost) {
                if (!state.orbBoostAllowed || state.boostedOrbs.contains(ringObject)) {
                    return;
                }
                state.boostedOrbs.insert(ringObject);
            }
            snapshotObject(ringObject);

            double verticalVelocity = m_yVelocity;
            bool isUpsideDown = m_isUpsideDown;
            bool isDashing = m_isDashing;
            PlayerObject::ringJump(ringObject, skipCollisionCheck);
            if (m_yVelocity != verticalVelocity || m_isUpsideDown != isUpsideDown || m_isDashing != isDashing) {
                state.usedOrbs.insert(playerKey(ringObject, this));
                if (state.orbUseTick < 0) {
                    state.orbUseTick = state.simulationTick;
                }

                bool const isFirstPlayer = this == state.ghostPlayer1;
                bool const isHeld = isFirstPlayer ? state.isHeld1 : state.isHeld2;
                if (isHeld && state.simulationTick >= state.inputTickIndex && !state.pressOrbRingObject) {
                    state.pressOrbRingObject = ringObject;
                }
            }
            return;
        }
        PlayerObject::ringJump(ringObject, skipCollisionCheck);
    }

    void startDashing(DashRingObject* dashRing) {
        if (state.isSimulating && isGhost(this)) {
            if (state.inOrbBoost) {
                if (!state.orbBoostAllowed || state.boostedOrbs.contains(dashRing)) {
                    return;
                }
                state.boostedOrbs.insert(dashRing);
            }
            state.usedOrbs.insert(playerKey(dashRing, this));
            if (state.orbUseTick < 0) {
                state.orbUseTick = state.simulationTick;
            }
            bool const isFirstPlayer = this == state.ghostPlayer1;
            bool const isHeld = isFirstPlayer ? state.isHeld1 : state.isHeld2;
            if (isHeld && state.simulationTick >= state.inputTickIndex && !state.pressOrbRingObject) {
                state.pressOrbRingObject = dashRing;
            }
        }
        PlayerObject::startDashing(dashRing);
    }
};

class $modify(BufBaseGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        (void)self.setHookPriority("GJBaseGameLayer::canBeActivatedByPlayer", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("GJBaseGameLayer::handleButton", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("GJBaseGameLayer::collisionCheckObjects", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("GJBaseGameLayer::playerTouchedRing", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("GJBaseGameLayer::flipGravity", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("GJBaseGameLayer::gameEventTriggered", MOD_HOOK_PRIORITY);
        (void)self.setHookPriority("GJBaseGameLayer::playerWillSwitchMode", MOD_HOOK_PRIORITY);
    }

    bool canBeActivatedByPlayer(PlayerObject* playerObject, EffectGameObject* effectObject) {
        if (state.isSimulating) {
            if (!state.smartEnabled || !isGhost(playerObject) || !effectObject) {
                return false;
            }

            if (typeinfo_cast<RingObject*>(effectObject)) {
                if (state.usedOrbs.contains(playerKey(effectObject, playerObject))) {
                    return false;
                }
                snapshotObject(effectObject);
                return true;
            }
            if (!state.simulationPlayerUsed.insert(playerKey(effectObject, playerObject)).second) {
                return false;
            }
            snapshotObject(effectObject);
            return true;
        }
        return GJBaseGameLayer::canBeActivatedByPlayer(playerObject, effectObject);
    }

    void collisionCheckObjects(PlayerObject* playerObject, GameObjectList* gameObjects, int gameObjectCount, float deltaTime) {
        if (!state.isSimulating) {
            GJBaseGameLayer::collisionCheckObjects(playerObject, gameObjects, gameObjectCount, deltaTime);
            return;
        }
        static GameObjectList relevantObjects;
        relevantObjects.clear();
        if (static_cast<int>(relevantObjects.capacity()) < gameObjectCount) {
            relevantObjects.reserve(gameObjectCount);
        }

        uint64_t keptTypesMask = (state.smartEnabled || (state.pathPlanning && g_pathOrbs)) ? (COLLIDING_OBJECT_TYPES | INTERACTABLE_OBJECT_TYPES) : COLLIDING_OBJECT_TYPES;
        bool hasRectangle = false;
        bool hasCore = false;
        CCRect ghostRectangle;
        CCRect ghostCore;
        auto& objectList = *gameObjects;
        for (int index = 0; index < gameObjectCount; ++index) {
            auto* gameObject = objectList[index];
            if (!gameObject) {
                continue;
            }
            auto objectType = static_cast<unsigned>(gameObject->m_objectType);
            uint64_t typeBitMask = objectType < 64 ? (1ull << objectType) : 0;
            int const objectId = gameObject->m_objectID;
            bool const isHeadBlock = gameObject->m_objectType == GameObjectType::Modifier &&
                (objectId == 1755 || objectId == 1813 || objectId == 1829 || objectId == 1859 || objectId == 2866);
            if (isHeadBlock || (keptTypesMask & typeBitMask)) {

                if (!state.simulationDisabledObjects.empty() && state.simulationDisabledObjects.contains(gameObject)) {
                    continue;
                }
                if (state.hasRealRectangle && (typeBitMask & HAZARD_OBJECT_TYPES)) {
                    uintptr_t const hazardKey = harmlessKey(gameObject, playerObject);
                    if (!state.harmlessObjects.empty() && state.harmlessObjects.contains(hazardKey)) {
                        if (!hasCore) {
                            ghostCore = lethalCore(playerObject->getObjectRect(), isFlying(playerObject));
                            hasCore = true;
                        }
                        if (objectTouchesRect(gameObject, ghostCore)) {
                            continue;
                        }
                    }
                    if (state.simulationTick <= 1) {
                        if (objectTouchesRect(gameObject, playerObject == state.ghostPlayer2 ? state.realRectanglePlayer2 : state.realRectanglePlayer1)) {
                            state.harmlessObjects.insert(hazardKey);
                            continue;
                        }
                    }
                }
                float shiftX = 0.f;
                float shiftY = 0.f;
                if ((typeBitMask & HAZARD_OBJECT_TYPES) && hazardShift(gameObject, shiftX, shiftY)) {
                    continue;
                }
                relevantObjects.push_back(gameObject);
                continue;
            }
            if (!state.smartEnabled && !state.pathPlanning) {
                continue;
            }
            bool isStopPortal = (MODE_PORTAL_OBJECT_TYPES & typeBitMask) != 0;
            bool isSizePortal = (SIZE_PORTAL_OBJECT_TYPES & typeBitMask) != 0;
            float speedValue = (isStopPortal || isSizePortal) ? 0.f : speedPortalValue(gameObject->m_objectID);
            if (!isStopPortal && !isSizePortal && speedValue <= 0.f) {
                continue;
            }
            if (!hasRectangle) {
                ghostRectangle = playerObject->getObjectRect();
                hasRectangle = true;
            }
            if (ghostRectangle.intersectsRect(gameObject->getObjectRect())) {
                if (isStopPortal) {
                    if (state.pathPortals && isModePortalType(gameObject->m_objectType)) {
                        uintptr_t const modeKey = reinterpret_cast<uintptr_t>(gameObject) + (playerObject == state.ghostPlayer2 ? 1u : 0u);
                        if (state.speedPortalsDone.insert(modeKey).second && state.simulationTick > 1) {
                            setGhostMode(playerObject, gameObject->m_objectType);
                            state.ghostSwitched = true;
                        }
                        continue;
                    }
                    state.hasGhostHitPortal = true;
                }
                else if (isSizePortal) {
                    bool isMini = gameObject->m_objectType == GameObjectType::MiniSizePortal;
                    if ((playerObject->m_vehicleSize < 1.f) != isMini) {
                        playerObject->togglePlayerScale(isMini, true);
                    }
                }
                else {
                    uintptr_t const portalKey = reinterpret_cast<uintptr_t>(gameObject) + (playerObject == state.ghostPlayer2 ? 1u : 0u);
                    if (state.speedPortalsDone.contains(portalKey)) {
                        continue;
                    }
                    state.speedPortalsDone.insert(portalKey);
                    if (state.hasRealRectangle && state.simulationTick <= 1
                        && (objectTouchesRect(gameObject, state.realRectanglePlayer1) || objectTouchesRect(gameObject, state.realRectanglePlayer2))) {
                        continue;
                    }
                    if (std::abs(playerObject->m_playerSpeed - speedValue) > 0.001f) {
                        state.sawSpeedChange = true;
                    }
                    playerObject->m_playerSpeed = speedValue;
                }
            }
        }
        GJBaseGameLayer::collisionCheckObjects(playerObject, &relevantObjects, static_cast<int>(relevantObjects.size()), deltaTime);
        if (!state.hasGhostDied && isGhost(playerObject)) {
            CCRect const full = playerObject->getObjectRect();
            CCRect const ghostBox = CCRect(full.origin.x + 0.5f, full.origin.y + 0.5f, full.size.width - 1.f, full.size.height - 1.f);
            for (auto* gameObject : relevantObjects) {
                if (!hasType(HAZARD_OBJECT_TYPES, gameObject)) {
                    continue;
                }
                if (!state.harmlessObjects.empty() && state.harmlessObjects.contains(harmlessKey(gameObject, playerObject))) {
                    continue;
                }
                if (objectTouchesRect(gameObject, ghostBox)) {
                    state.hasGhostDied = true;
                    break;
                }
            }
        }
    }

    void handleButton(bool isDown, int buttonId, bool isFirstPlayer) {
        if (g_spamSending) {
            GJBaseGameLayer::handleButton(isDown, buttonId, isFirstPlayer);
            return;
        }
        if (!state.isSimulating && buttonId == 1 && !state.isInjecting) {
            auto* spamPlay = PlayLayer::get();
            if (spamPlay && static_cast<GJBaseGameLayer*>(spamPlay) == this && spamTakeOver(this, spamPlay, isDown, isFirstPlayer)) {
                return;
            }
            auto* player1 = this->m_player1;
            recordRealInput(isDown, player1);
            bool isHeld = intercept(this, isDown, isFirstPlayer);
            sweepGhostLayer();
            if (isHeld) {
                return;
            }
        }
        GJBaseGameLayer::handleButton(isDown, buttonId, isFirstPlayer);
    }

    void playerTouchedRing(PlayerObject* playerObject, RingObject* ringObject) {
        if (state.isSimulating) {
            if ((!state.smartEnabled && !(state.pathPlanning && g_pathOrbs)) || !isGhost(playerObject)) {
                return;
            }
            snapshotObject(ringObject);
            state.hasTouchedOrb = true;
            if (state.firstOrbTouchTick < 0) {
                state.firstOrbTouchTick = state.simulationTick;
                state.firstOrbRingObject = ringObject;
                state.firstOrbPlayerObject = playerObject;
                state.orbTouchDistanceSquared = orbDistanceSq(playerObject, ringObject);
                state.orbCloseSampleTick = state.simulationTick;
                state.orbCloseDistanceSquared = state.orbTouchDistanceSquared;
            }

            bool const isFirstPlayer = playerObject == state.ghostPlayer1;
            bool const isHeld = isFirstPlayer ? state.isHeld1 : state.isHeld2;
            if (isHeld && state.simulationTick >= state.inputTickIndex && !state.pressOrbRingObject) {
                state.pressOrbRingObject = ringObject;
            }

            if (state.isProbing) {
                bool isKnown = false;
                for (auto const& existingProbe : state.probeOrbCandidates) {
                    if (existingProbe.ringObject == ringObject) {
                        isKnown = true;
                        break;
                    }
                }
                if (!isKnown) {
                    float touchDistanceSquared = orbDistanceSq(playerObject, ringObject);
                    ProbeOrb newProbe;
                    newProbe.ringObject = ringObject;
                    newProbe.playerObject = playerObject;
                    newProbe.touchDistanceSquared = touchDistanceSquared;
                    newProbe.closeDistanceSquared = touchDistanceSquared;
                    newProbe.touchSampleTick = state.simulationTick;
                    newProbe.closeSampleTick = state.simulationTick;
                    state.probeOrbCandidates.push_back(newProbe);
                }
            }
        }
        GJBaseGameLayer::playerTouchedRing(playerObject, ringObject);
    }

    void flipGravity(PlayerObject* playerObject, bool shouldFlip, bool suppressEffects) {
        if (state.isSimulating) {
            if (state.smartEnabled && isGhost(playerObject)) {
                playerObject->flipGravity(shouldFlip, true);
            }
            return;
        }
        GJBaseGameLayer::flipGravity(playerObject, shouldFlip, suppressEffects);
    }

    void gameEventTriggered(GJGameEvent gameEvent, int materialId, int playerId) {
        if (state.isSimulating) {
            return;
        }
        GJBaseGameLayer::gameEventTriggered(gameEvent, materialId, playerId);
    }

    void toggleGroupTriggered(int groupId, bool shouldActivate, GameIntList const& remapKeyVector, int triggerId, int controlId) {
        if (state.isSimulating) {

            if (!shouldActivate) {
                if (auto* gameObjects = this->getGroup(groupId)) {
                    for (auto* gameObject : CCArrayExt<GameObject*>(gameObjects)) {
                        state.simulationDisabledObjects.insert(gameObject);
                    }
                }
            }
            return;
        }
        GJBaseGameLayer::toggleGroupTriggered(groupId, shouldActivate, remapKeyVector, triggerId, controlId);
    }

    void spawnGroup(int groupId, bool isOrdered, double delaySeconds, GameIntList const& remapKeyVector, int triggerId, int controlId) {
        if (state.isSimulating) {
            return;
        }
        GJBaseGameLayer::spawnGroup(groupId, isOrdered, delaySeconds, remapKeyVector, triggerId, controlId);
    }

    void toggleGroup(int groupId, bool shouldActivate) {
        if (state.isSimulating) {
            return;
        }
        GJBaseGameLayer::toggleGroup(groupId, shouldActivate);
    }

    void pickupItem(EffectGameObject* effectObject) {
        if (state.isSimulating) {
            return;
        }
        GJBaseGameLayer::pickupItem(effectObject);
        afterdav::bismuth::light::collected(effectObject);
    }

    void updateCounters(int counterItemId, int counterValue) {
        if (state.isSimulating) {
            return;
        }
        GJBaseGameLayer::updateCounters(counterItemId, counterValue);
    }

    void activateItemEditTrigger(ItemTriggerGameObject* itemTrigger) {
        if (state.isSimulating) {
            return;
        }
        GJBaseGameLayer::activateItemEditTrigger(itemTrigger);
    }

    void activateItemCompareTrigger(ItemTriggerGameObject* itemTrigger, GameIntList const& remapKeyVector) {
        if (state.isSimulating) {
            return;
        }
        GJBaseGameLayer::activateItemCompareTrigger(itemTrigger, remapKeyVector);
    }

    void playerWillSwitchMode(PlayerObject* playerObject, GameObject* gameObject) {
        if (state.isSimulating) {
            state.hasGhostHitPortal = true;
            return;
        }
        GJBaseGameLayer::playerWillSwitchMode(playerObject, gameObject);
    }
};

static float smoothAssistDelta(float dt) {
    double const cost = g_assistCostMs;
    g_assistCostMs = 0.0;
    double const seconds = static_cast<double>(dt);
    if (!(seconds > 0.0) || seconds > 0.25) {
        g_assistDebt = 0.0;
        return dt;
    }
    auto* layer = PlayLayer::get();
    if (!layer || layer->m_isPaused) {
        g_assistDebt = 0.0;
        return dt;
    }
    double const costSeconds = cost / 1000.0;
    if (costSeconds < 0.00015) {
        if (seconds < g_assistRefDt * 1.75) {
            g_assistRefDt += (seconds - g_assistRefDt) * 0.05;
        }
        if (g_assistDebt > 0.0 && seconds < g_assistRefDt * 1.25) {
            double const repay = std::min(g_assistDebt, g_assistRefDt * 0.2);
            g_assistDebt -= repay;
            return static_cast<float>(seconds + repay);
        }
        return dt;
    }
    double const excess = seconds - g_assistRefDt;
    if (!(excess > g_assistRefDt * 0.04)) {
        return dt;
    }
    double const room = std::max(0.0, g_assistRefDt * 3.0 - g_assistDebt);
    double const removed = std::min({ costSeconds, excess, room });
    if (!(removed > 0.0)) {
        return dt;
    }
    g_assistDebt += removed;
    return static_cast<float>(seconds - removed);
}

class $modify(BufScheduler, CCScheduler) {
    void update(float dt) {
        if (afterdav::bismuth::insideSkip()) {
            CCScheduler::update(dt);
            return;
        }
        double const frameMs = static_cast<double>(dt) * 1000.0;
        if (frameMs > 0.0 && frameMs < 100.0) {
            g_frameEmaMs = g_frameEmaMs > 0.0 ? g_frameEmaMs + (frameMs - g_frameEmaMs) * 0.05 : frameMs;
        }
        CCScheduler::update(smoothAssistDelta(afterdav::bismuth::adjustDelta(dt)));
    }
};
