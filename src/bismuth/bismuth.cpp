#include "bismuth.hpp"
#include "light.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if defined(GEODE_IS_WINDOWS) || defined(GEODE_IS_MACOS)
#define AFTERDAV_BISMUTH_LOOP 1
#endif
#include <Geode/modify/CCDirector.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

using namespace geode::prelude;

namespace afterdav::bismuth {

namespace {

constexpr char const* KEY_MASTER = "bismuth-mode";
constexpr char const* KEY_RATIO = "bismuth-ratio";
constexpr char const* KEYS[OPT_COUNT] = {
    "bismuth-divide",
    "bismuth-smart",
    "bismuth-uncap",
    "bismuth-trim",
    "bismuth-cull",
    "bismuth-patches",
    "bismuth-dedupe",
    "bismuth-glow",
    "bismuth-auto",
    "bismuth-thin",
    "bismuth-freeze",
    "bismuth-light",
};
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
constexpr bool DEFAULTS[OPT_COUNT] = { false, true, true, true, true, false, true, true, true, true, true, false };
constexpr int DEFAULT_RATIO = 8;
constexpr bool MOBILE = true;
#else
constexpr bool DEFAULTS[OPT_COUNT] = { true, true, true, false, true, false, false, false, false, false, false, false };
constexpr int DEFAULT_RATIO = 3;
constexpr bool MOBILE = false;
#endif
constexpr char const* KEY_TUNED = "bismuth-tuned-606";
constexpr char const* KEY_NATIVE = "bismuth-native-618";
constexpr char const* KEY_REPORT = "bismuth-report";
constexpr unsigned WARM_PASSES = 30u;
constexpr unsigned RELOAD_FRAMES = 60;

using Clock = std::chrono::steady_clock;

constexpr double SKIP_LIMIT_SECONDS = 0.05;
constexpr double ITERATION_LIMIT_SECONDS = 0.25;

constexpr double COST_FLOOR = 0.000001;
constexpr double COST_BLEND = 0.1;
constexpr double AUTO_SHARE = MOBILE ? 0.35 : 0.5;
constexpr unsigned LOOP_CONFIG_MASK = 63u;

struct Loop {
    Clock::time_point last{};
    Clock::time_point lastDraw{};
    bool started = false;
    int counter = 0;
    double pending = 0.0;
    bool inside = false;
    unsigned configTick = 0;
    double logicCost = 0.0;
    double drawCost = 0.0;
};

Loop loop;
int autoFactor = DEFAULT_RATIO;

Diag diagState;

struct Session {
    Clock::time_point last{};
    bool started = false;
    double seconds = 0.0;
    unsigned long long frames = 0;
    unsigned long long slow = 0;
    double update = 0.0;
    double visibility = 0.0;
    double visit = 0.0;
};

Session session;
double presentCost = 0.0;
double visitCost = 0.0;
Clock::time_point presentStart{};
double jitter = 0.0;

constexpr int STEADY_HOLD = 6;
bool steadyOn = false;
int steadyCount = 0;
unsigned recheckMask = 1u;

struct LoadFast {
    bool active = false;
    bool glow = false;
};

LoadFast loadFast;

int stepFactor(int current, double draw, double logic) {
    if (!(logic > COST_FLOOR) || !(draw > 0.0)) {
        return current;
    }
    double const unstable = std::clamp(jitter / std::max(draw, COST_FLOOR), 0.0, 1.0);
    double const share = AUTO_SHARE * (1.0 + unstable * 0.5) * (1.0 + static_cast<double>(diagState.forcedRate));
    double const total = draw;
    diagState.presentMs = presentCost * 1000.0;
    int const wanted = std::clamp(static_cast<int>(std::ceil(total / (logic * share))), RATIO_MIN, RATIO_MAX);
    diagState.drawMs = draw * 1000.0;
    diagState.logicMs = logic * 1000.0;
    if (wanted > current) {
        if (diagState.forcedRate > 0.35f || unstable > 0.6) {
            return current;
        }
        if (steadyOn) {
            if (++steadyCount < STEADY_HOLD) {
                return current;
            }
            steadyCount = 0;
            return current + 1;
        }
        return current + std::max(1, (wanted - current) / 2);
    }
    steadyCount = 0;
    if (wanted < current) {
        return diagState.forcedRate > 0.35f ? std::max(RATIO_MIN, current - 2) : current - 1;
    }
    return current;
}

struct Key {
    int id = 0;
    long x = 0;
    long y = 0;
    long rotX = 0;
    long rotY = 0;
    long scaleX = 0;
    long scaleY = 0;
    int zLayer = 0;
    int zOrder = 0;
    bool flipX = false;
    bool flipY = false;
    int mainColor = 0;
    int detailColor = 0;
    std::array<short, 10> groups{};

    bool operator==(Key const& other) const {
        return id == other.id && x == other.x && y == other.y && rotX == other.rotX && rotY == other.rotY
            && scaleX == other.scaleX && scaleY == other.scaleY && zLayer == other.zLayer
            && zOrder == other.zOrder && flipX == other.flipX && flipY == other.flipY
            && mainColor == other.mainColor && detailColor == other.detailColor && groups == other.groups;
    }
};

struct KeyHash {
    size_t operator()(Key const& key) const {
        size_t seed = static_cast<size_t>(key.id);
        auto const mix = [&seed](long value) {
            seed ^= std::hash<long>()(value) + 0x9e3779b97f4a7c15ull + (seed << 6) + (seed >> 2);
        };
        mix(key.x);
        mix(key.y);
        mix(key.rotX);
        mix(key.rotY);
        mix(key.scaleX);
        mix(key.scaleY);
        mix(key.zLayer);
        mix(key.zOrder);
        mix(key.flipX ? 1 : 0);
        mix(key.flipY ? 1 : 0);
        mix(key.mainColor);
        mix(key.detailColor);
        for (short const group : key.groups) {
            mix(group);
        }
        return seed;
    }
};

struct AggrCfg;
AggrCfg const& aggrCfg();
bool aggrEnabled();

constexpr std::uint8_t WAS_NO_TOUCH = 1u;
constexpr std::uint8_t WAS_DISABLED = 2u;
constexpr std::uint8_t HIDDEN_BY_US = 4u;
constexpr std::uint8_t PAUSED_BY_US = 8u;
constexpr unsigned COUNT_SLACK = 512u;
constexpr std::size_t KEEP_BUDGET = MOBILE ? 384u : 1024u;
constexpr std::size_t KEEP_BUDGET_MIN = KEEP_BUDGET / 4u;
constexpr double KEEP_REFERENCE_DT = 1.0 / 60.0;
constexpr double LEAK_SCAN_INTERVAL = 1.0 / 60.0;
constexpr double KEEP_DT_CEILING = 0.25;

struct Dropped {
    Ref<GameObject> object;
    float x = 0.f;
    std::uint8_t state = 0u;
};

class PointerSet {
    std::vector<GameObject const*> slots;
    std::size_t mask = 0u;

    std::size_t home(GameObject const* object) const {
        std::uint64_t const bits = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(object)) >> 4;
        return static_cast<std::size_t>((bits * 0x9E3779B97F4A7C15ull) >> 32) & mask;
    }

public:
    void build(std::vector<GameObject*> const& objects) {
        slots.clear();
        mask = 0u;
        if (objects.empty()) {
            return;
        }
        std::size_t capacity = 16u;
        while (capacity < objects.size() * 2u) {
            capacity *= 2u;
        }
        slots.assign(capacity, nullptr);
        mask = capacity - 1u;
        for (auto* object : objects) {
            std::size_t at = home(object);
            while (slots[at] && slots[at] != object) {
                at = (at + 1u) & mask;
            }
            slots[at] = object;
        }
    }

    bool contains(GameObject const* object) const {
        if (slots.empty()) {
            return false;
        }
        for (std::size_t at = home(object); slots[at]; at = (at + 1u) & mask) {
            if (slots[at] == object) {
                return true;
            }
        }
        return false;
    }

    void clear() {
        slots.clear();
        mask = 0u;
    }
};

struct Dedupe {
    PlayLayer* owner = nullptr;
    unsigned count = 0;
    unsigned beat = 0;
    unsigned warm = 0;
    unsigned signature = 0;
    bool baseValid = false;
    bool baseDedupe = false;
    bool applied = false;
    bool fast = false;
    bool leaked = false;
    double leakClock = 0.0;
    PlayLayer* baseOwner = nullptr;
    unsigned baseCount = 0;
    std::size_t fixed = 0u;
    std::size_t sweptLow = 0u;
    std::size_t sweptHigh = 0u;
    std::size_t cursor = 0u;
    std::size_t tailCursor = 0u;
    float origin = 0.f;
    std::vector<Dropped> items;
    std::vector<Ref<GameObject>> base;
    PointerSet lookup;
};

Dedupe& dedupe = *new Dedupe();

constexpr int SPAWN_TRIGGER_IDS[] = { 1268, 1912, 2068, 3607 };
constexpr float DEDUPE_WINDOW = 1700.f;
constexpr float RESET_WINDOW = 3400.f;

struct Targets {
    std::unordered_set<int> groups;
    bool complex = false;
};

bool isGroupDriver(int id) {
    for (int const value : SPAWN_TRIGGER_IDS) {
        if (value == id) {
            return true;
        }
    }
    return false;
}

bool groupsFree(GameObject* object, Targets const& targets) {
    int const count = object->m_groupCount;
    if (count <= 0) {
        return true;
    }
    if (targets.complex || !object->m_groups) {
        return false;
    }
    for (int index = 0; index < count && index < 10; ++index) {
        if (targets.groups.count(static_cast<int>((*object->m_groups)[index])) != 0) {
            return false;
        }
    }
    return true;
}

bool essential(int id) {
    return id == 914 || id == 1615;
}

bool eligible(GameObject* object, Targets const& targets) {
    if (essential(object->m_objectID)) {
        return false;
    }
    switch (object->m_objectType) {
        case GameObjectType::Solid:
        case GameObjectType::Hazard:
        case GameObjectType::Decoration:
            break;
        default:
            return false;
    }
    if (object->m_isDisabled || object->m_isGroupDisabled || object->m_isNoTouch) {
        return false;
    }
    return groupsFree(object, targets);
}

bool copyOnly(GameObject* object) {
    return object->m_objectType == GameObjectType::Decoration && !essential(object->m_objectID)
        && !object->m_isDisabled && !object->m_isGroupDisabled && !object->m_isNoTouch
        && object->m_groupCount > 0 && object->m_groupCount <= 10 && object->m_groups;
}

Key keyOf(GameObject* object, bool grouped) {
    Key key;
    key.id = object->m_objectID;
    key.x = std::lround(object->getPositionX() * 100.f);
    key.y = std::lround(object->getPositionY() * 100.f);
    key.rotX = std::lround(object->getRotationX() * 10.f);
    key.rotY = std::lround(object->getRotationY() * 10.f);
    key.scaleX = std::lround(object->getScaleX() * 1000.f);
    key.scaleY = std::lround(object->getScaleY() * 1000.f);
    key.zLayer = static_cast<int>(object->m_zLayer);
    key.zOrder = object->getZOrder();
    key.flipX = object->isFlipX();
    key.flipY = object->isFlipY();
    key.mainColor = object->m_baseColor ? object->m_baseColor->m_colorID : 0;
    key.detailColor = object->m_detailColor ? object->m_detailColor->m_colorID : 0;
    if (grouped && object->m_groups) {
        for (int index = 0; index < object->m_groupCount && index < 10; ++index) {
            key.groups[index] = static_cast<short>((*object->m_groups)[index]);
        }
        std::sort(key.groups.begin(), key.groups.end());
    }
    return key;
}

struct DecorEntry {
    std::uint64_t key = 0;
    float weight = 0.f;
    std::uint32_t index = 0;
};

constexpr float DECOR_CELL = 15.f;
constexpr int DECOR_DENSE = 6;
constexpr int DECOR_EXTREME = 12;
constexpr int DECOR_ID_LIMIT = 16383;
constexpr float CLUSTER_CELL = 45.f;
constexpr std::size_t CLUSTER_KEEP = 8;
constexpr std::size_t CLUSTER_SPILL = 3;
constexpr float CLUSTER_PROTECT_WEIGHT = 2.5f;

struct ClusterEntry {
    std::uint64_t key = 0;
    float weight = 0.f;
    int layer = 0;
    std::uint32_t index = 0;
};

bool decorEntry(GameObject* object, std::uint32_t index, DecorEntry& entry) {
    int const id = object->m_objectID;
    if (id <= 0 || id > DECOR_ID_LIMIT) {
        return false;
    }
    long const cellX = std::lround(std::floor(object->getPositionX() / DECOR_CELL));
    long const cellY = std::lround(std::floor(object->getPositionY() / DECOR_CELL));
    if (cellX < -524288 || cellX > 524287 || cellY < -32768 || cellY > 32767) {
        return false;
    }
    long const turn = std::lround(object->getRotationX() / 45.f);
    std::uint64_t const rot = static_cast<std::uint64_t>(((turn % 8) + 8) % 8);
    std::uint64_t const layer = static_cast<std::uint64_t>(static_cast<int>(object->m_zLayer) & 15);
    std::uint64_t const flip = (object->isFlipX() ? 1u : 0u) | (object->isFlipY() ? 2u : 0u);
    entry.key = (static_cast<std::uint64_t>(cellX + 524288) << 44)
        | (static_cast<std::uint64_t>(cellY + 32768) << 28)
        | (static_cast<std::uint64_t>(id) << 14)
        | (layer << 10)
        | (rot << 7)
        | (flip << 5);
    entry.weight = std::abs(object->getScaleX() * object->getScaleY());
    entry.index = index;
    return true;
}

bool decorDrops(std::size_t rank, std::size_t total) {
    if (total >= static_cast<std::size_t>(DECOR_EXTREME)) {
        return rank % 4 != 0;
    }
    if (total >= static_cast<std::size_t>(DECOR_DENSE)) {
        return rank % 3 != 0;
    }
    return (rank & 1u) != 0;
}


constexpr float AGGR_CELL = 60.f;
constexpr float AGGR_PROTECT_WEIGHT = 2.5f;

struct AggrCand {
    GameObject* object = nullptr;
    std::uint64_t cell = 0;
    float area = 0.f;
    float weight = 0.f;
    std::uint32_t order = 0;
};

void collectAggressive(std::vector<GameObject*> const& pool, Targets const& targets, std::vector<GameObject*>& removed);

void dropItems() {
    dedupe.items.clear();
    dedupe.lookup.clear();
    dedupe.fixed = 0u;
    dedupe.sweptLow = 0u;
    dedupe.sweptHigh = 0u;
    dedupe.cursor = 0u;
    dedupe.tailCursor = 0u;
    dedupe.applied = false;
}

void adopt(std::vector<GameObject*> const& removed) {
    static std::vector<std::pair<float, GameObject*>> still;
    static std::vector<std::pair<float, GameObject*>> moving;
    still.clear();
    moving.clear();
    still.reserve(removed.size());
    for (auto* object : removed) {
        if (object->m_groupCount > 0) {
            moving.emplace_back(object->getPositionX(), object);
        }
        else {
            still.emplace_back(object->getPositionX(), object);
        }
    }
    auto const byPosition = [](auto const& left, auto const& right) {
        return left.first < right.first;
    };
    std::sort(still.begin(), still.end(), byPosition);
    std::sort(moving.begin(), moving.end(), byPosition);
    dedupe.items.reserve(removed.size());
    auto const keep = [](GameObject* object, float x) {
        std::uint8_t state = 0u;
        if (object->m_isNoTouch) {
            state |= WAS_NO_TOUCH;
        }
        if (object->m_isGroupDisabled) {
            state |= WAS_DISABLED;
        }
        dedupe.items.push_back(Dropped{ Ref<GameObject>(object), x, state });
    };
    for (auto const& entry : still) {
        keep(entry.second, entry.first);
    }
    for (auto const& entry : moving) {
        keep(entry.second, entry.first);
    }
    dedupe.fixed = still.size();
    dedupe.lookup.build(removed);
}

std::size_t firstWithin(std::size_t from, std::size_t to, float position) {
    auto const begin = dedupe.items.begin();
    auto const found = std::lower_bound(begin + static_cast<std::ptrdiff_t>(from), begin + static_cast<std::ptrdiff_t>(to), position,
        [](Dropped const& item, float value) { return item.x < value; });
    return static_cast<std::size_t>(found - begin);
}

std::size_t firstFrom(float position) {
    return firstWithin(0u, dedupe.fixed, position);
}

bool hide(Dropped& item) {
    GameObject* object = item.object.data();
    if (!object->isVisible()) {
        return false;
    }
    object->setVisible(false);
    item.state |= HIDDEN_BY_US;
    return true;
}

void disable(Dropped& item) {
    GameObject* object = item.object.data();
    object->m_isGroupDisabled = true;
    object->m_isNoTouch = true;
    hide(item);
}

bool tend(Dropped& item) {
    GameObject* object = item.object.data();
    if (dedupe.fast && !object->m_isGroupDisabled) {
        object->m_isGroupDisabled = true;
        object->m_isNoTouch = true;
    }
    return hide(item);
}

void releaseItems() {
    for (auto& item : dedupe.items) {
        GameObject* object = item.object.data();
        object->m_isGroupDisabled = (item.state & WAS_DISABLED) != 0;
        object->m_isNoTouch = (item.state & WAS_NO_TOUCH) != 0;
        if ((item.state & HIDDEN_BY_US) != 0) {
            object->setVisible(true);
        }
        if ((item.state & PAUSED_BY_US) != 0 && object->isRunning()) {
            object->resumeSchedulerAndActions();
        }
    }
    dropItems();
    dedupe.signature = 0;
}

bool nearCount(unsigned left, unsigned right) {
    return left <= right + COUNT_SLACK && right <= left + COUNT_SLACK;
}

void clearDedupe() {
    dropItems();
    std::vector<Ref<GameObject>>().swap(dedupe.base);
    dedupe.baseValid = false;
    dedupe.fast = false;
    dedupe.leaked = false;
    dedupe.leakClock = 0.0;
    dedupe.baseOwner = nullptr;
    dedupe.baseCount = 0;
    dedupe.owner = nullptr;
    dedupe.count = 0;
    dedupe.beat = 0;
    dedupe.signature = 0;
    dedupe.origin = 0.f;
}

void buildDedupe(PlayLayer* layer) {
    dropItems();
    static std::vector<GameObject*> removed;
    static std::vector<GameObject*> pool;
    static std::vector<GameObject*> live;
    static std::vector<char> gone;
    static std::vector<char> tied;
    static std::vector<std::pair<size_t, std::uint32_t>> hashes;
    static std::vector<Key> keys;
    static std::vector<DecorEntry> entries;
    static std::vector<DecorEntry> survivors;
    static std::vector<ClusterEntry> clusters;
    removed.clear();
    pool.clear();
    live.clear();
    gone.clear();
    tied.clear();
    hashes.clear();
    keys.clear();
    entries.clear();
    survivors.clear();
    clusters.clear();
    dedupe.owner = layer;
    dedupe.count = layer->m_objects ? layer->m_objects->count() : 0u;
    if (!layer->m_objects || dedupe.count == 0u) {
        return;
    }
    static Targets targets;
    targets.groups.clear();
    targets.complex = false;
    pool.reserve(dedupe.count);
    for (auto* object : CCArrayExt<GameObject*>(layer->m_objects)) {
        if (!object) {
            continue;
        }
        if (isGroupDriver(object->m_objectID)) {
            targets.complex = true;
        }
        if (auto* effect = typeinfo_cast<EffectGameObject*>(object)) {
            targets.groups.insert(effect->m_targetGroupID);
            targets.groups.insert(effect->m_centerGroupID);
            continue;
        }
        pool.push_back(object);
    }
    bool const doDedupe = dedupeActive();
    bool const reuseBase = dedupe.baseValid && dedupe.baseOwner == layer && nearCount(dedupe.baseCount, dedupe.count) && dedupe.baseDedupe == doDedupe;
    if (reuseBase) {
        removed.reserve(dedupe.base.size());
        for (auto const& object : dedupe.base) {
            removed.push_back(object.data());
        }
    }
    if (doDedupe && !reuseBase) {
    live.reserve(pool.size());
    gone.reserve(pool.size());
    tied.reserve(pool.size());
    hashes.reserve(pool.size());
    keys.reserve(pool.size());
    KeyHash const hasher;
    for (auto* object : pool) {
        bool const grouped = !eligible(object, targets);
        if (grouped && !copyOnly(object)) {
            continue;
        }
        std::uint32_t const index = static_cast<std::uint32_t>(live.size());
        live.push_back(object);
        gone.push_back(0);
        tied.push_back(grouped ? 1 : 0);
        keys.push_back(keyOf(object, grouped));
        hashes.emplace_back(hasher(keys.back()), index);
    }
    std::sort(hashes.begin(), hashes.end());
    for (std::size_t first = 0; first < hashes.size();) {
        std::size_t last = first + 1;
        while (last < hashes.size() && hashes[last].first == hashes[first].first) {
            ++last;
        }
        if (last - first > 1) {
            std::uint32_t rep = hashes[first].second;
            for (std::size_t at = first + 1; at < last; ++at) {
                std::uint32_t const next = hashes[at].second;
                if (keys[rep] == keys[next]) {
                    gone[rep] = 1;
                    rep = next;
                }
            }
        }
        first = last;
    }
    entries.reserve(live.size());
    survivors.reserve(live.size());
    for (std::uint32_t index = 0; index < live.size(); ++index) {
        if (gone[index] != 0) {
            removed.push_back(live[index]);
            continue;
        }
        if (tied[index] != 0 || live[index]->m_objectType != GameObjectType::Decoration) {
            continue;
        }
        DecorEntry entry;
        if (decorEntry(live[index], index, entry)) {
            entries.push_back(entry);
        }
    }
    std::sort(entries.begin(), entries.end(), [](DecorEntry const& left, DecorEntry const& right) {
        if (left.key != right.key) {
            return left.key < right.key;
        }
        if (left.weight != right.weight) {
            return left.weight > right.weight;
        }
        return left.index < right.index;
    });
    for (std::size_t first = 0; first < entries.size();) {
        std::size_t last = first + 1;
        while (last < entries.size() && entries[last].key == entries[first].key) {
            ++last;
        }
        std::size_t const total = last - first;
        survivors.push_back(entries[first]);
        if (total > 1) {
            for (std::size_t rank = 1; rank < total; ++rank) {
                if (decorDrops(rank, total)) {
                    removed.push_back(live[entries[first + rank].index]);
                } else {
                    survivors.push_back(entries[first + rank]);
                }
            }
        }
        first = last;
    }
    clusters.reserve(survivors.size());
    for (auto const& entry : survivors) {
        auto* object = live[entry.index];
        long const cellX = std::lround(std::floor(object->getPositionX() / CLUSTER_CELL));
        long const cellY = std::lround(std::floor(object->getPositionY() / CLUSTER_CELL));
        if (cellX < -524288 || cellX > 524287 || cellY < -32768 || cellY > 32767) {
            continue;
        }
        ClusterEntry cluster;
        cluster.key = (static_cast<std::uint64_t>(cellX + 524288) << 20) | static_cast<std::uint64_t>(cellY + 32768);
        cluster.weight = entry.weight;
        cluster.layer = static_cast<int>(object->m_zLayer);
        cluster.index = entry.index;
        clusters.push_back(cluster);
    }
    std::sort(clusters.begin(), clusters.end(), [](ClusterEntry const& left, ClusterEntry const& right) {
        if (left.key != right.key) {
            return left.key < right.key;
        }
        if (left.weight != right.weight) {
            return left.weight > right.weight;
        }
        return left.index < right.index;
    });
    for (std::size_t first = 0; first < clusters.size();) {
        std::size_t last = first + 1;
        while (last < clusters.size() && clusters[last].key == clusters[first].key) {
            ++last;
        }
        std::size_t const total = last - first;
        if (total > CLUSTER_KEEP) {
            std::size_t const keep = CLUSTER_KEEP + (total - CLUSTER_KEEP) / CLUSTER_SPILL;
            for (std::size_t rank = keep; rank < total; ++rank) {
                if (clusters[first + rank].weight >= CLUSTER_PROTECT_WEIGHT) {
                    continue;
                }
                removed.push_back(live[clusters[first + rank].index]);
            }
        }
        first = last;
    }
    }
    if (!reuseBase) {
        dedupe.base.assign(removed.begin(), removed.end());
        dedupe.baseValid = true;
        dedupe.baseOwner = layer;
        dedupe.baseCount = dedupe.count;
        dedupe.baseDedupe = doDedupe;
    }
    if (aggrEnabled()) {
        collectAggressive(pool, targets, removed);
    }
    adopt(removed);
    removed.clear();
    pool.clear();
    live.clear();
    gone.clear();
    tied.clear();
    hashes.clear();
    keys.clear();
    entries.clear();
    survivors.clear();
    clusters.clear();
}

constexpr char const* KEY_AGGR_ON = "bismuth-aggr-on";
constexpr char const* KEY_AGGR_STRENGTH = "bismuth-aggr-strength";
constexpr char const* KEY_AGGR_FLAGS[4] = {
    "bismuth-aggr-groups",
    "bismuth-aggr-anim",
    "bismuth-aggr-near",
    "bismuth-aggr-deep",
};
constexpr int AGGR_DEFAULT_STRENGTH = 80;

constexpr char const* KEY_TUNE[TUNE_COUNT] = {
    "bismuth-tex",
    "bismuth-steady",
    "bismuth-fastreset",
};
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
constexpr bool TUNE_DEFAULTS[TUNE_COUNT] = { true, true, false };
#else
constexpr bool TUNE_DEFAULTS[TUNE_COUNT] = { false, true, false };
#endif
constexpr char const* KEY_RECHECK = "bismuth-recheck";
constexpr int RECHECK_DEFAULT = 1;
constexpr unsigned RECHECK_MASKS[RECHECK_MAX + 1] = { 0u, 1u, 3u };

struct AggrCfg {
    bool on = false;
    int strength = AGGR_DEFAULT_STRENGTH;
    bool flags[4] = { true, true, true, true };
};

struct Cache {
    AggrCfg aggr;
    bool tune[TUNE_COUNT] = {};
    int recheck = RECHECK_DEFAULT;
    bool loaded = false;
    unsigned stamp = 0;
    bool master = false;
    bool report = false;
    bool options[OPT_COUNT] = {};
    int ratio = DEFAULT_RATIO;
};

Cache g;

unsigned frameCounter = 0u;

unsigned frameNow() {
    return frameCounter;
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

void tuneMobile() {
    auto* mod = Mod::get();
    if (!MOBILE || !mod) {
        return;
    }
    if (!mod->getSavedValue<bool>(KEY_NATIVE, false)) {
        mod->setSavedValue<bool>(KEY_NATIVE, true);
        writeBool(KEYS[static_cast<int>(Opt::Divide)], false);
    }
    if (mod->getSavedValue<bool>(KEY_TUNED, false)) {
        return;
    }
    mod->setSavedValue<bool>(KEY_TUNED, true);
    for (int index = 0; index < OPT_COUNT; ++index) {
        writeBool(KEYS[index], DEFAULTS[index]);
    }
    if (mod->hasSetting(KEY_RATIO)) {
        mod->setSettingValue<int64_t>(KEY_RATIO, DEFAULT_RATIO);
    }
}

void reload() {
    auto* mod = Mod::get();
    tuneMobile();
    g.master = readBool(KEY_MASTER, false);
    for (int index = 0; index < OPT_COUNT; ++index) {
        g.options[index] = readBool(KEYS[index], DEFAULTS[index]);
    }
    int value = DEFAULT_RATIO;
    if (mod && mod->hasSetting(KEY_RATIO)) {
        value = static_cast<int>(mod->getSettingValue<int64_t>(KEY_RATIO));
    }
    g.ratio = std::clamp(value, RATIO_MIN, RATIO_MAX);
    if (mod) {
        g.report = mod->getSavedValue<bool>(KEY_REPORT, false);
        g.aggr.on = mod->getSavedValue<bool>(KEY_AGGR_ON, false);
        g.aggr.strength = std::clamp(static_cast<int>(mod->getSavedValue<int64_t>(KEY_AGGR_STRENGTH, AGGR_DEFAULT_STRENGTH)), AGGR_STRENGTH_MIN, AGGR_STRENGTH_MAX);
        for (int index = 0; index < 4; ++index) {
            g.aggr.flags[index] = mod->getSavedValue<bool>(KEY_AGGR_FLAGS[index], true);
        }
        for (int index = 0; index < TUNE_COUNT; ++index) {
            g.tune[index] = mod->getSavedValue<bool>(KEY_TUNE[index], TUNE_DEFAULTS[index]);
        }
        g.recheck = std::clamp(static_cast<int>(mod->getSavedValue<int64_t>(KEY_RECHECK, RECHECK_DEFAULT)), 0, RECHECK_MAX);
    }
    steadyOn = g.master && g.tune[static_cast<int>(Tune::Steady)];
    recheckMask = RECHECK_MASKS[g.recheck];
    g.loaded = true;
    g.stamp = frameNow();
}

void ensure() {
    if (!g.loaded || frameNow() - g.stamp >= RELOAD_FRAMES) {
        reload();
    }
}

AggrCfg const& aggrCfg() {
    ensure();
    return g.aggr;
}

bool aggrEnabled() {
    ensure();
    return g.master && g.aggr.on;
}

unsigned aggrSignature() {
    ensure();
    unsigned value = static_cast<unsigned>(g.aggr.strength) << 8;
    for (int index = 0; index < 4; ++index) {
        value |= g.aggr.flags[index] ? (1u << index) : 0u;
    }
    return g.master && g.aggr.on ? (value | 0x80000000u) : 0u;
}

void collectAggressive(std::vector<GameObject*> const& pool, Targets const& targets, std::vector<GameObject*>& removed) {
    AggrCfg const& cfg = aggrCfg();
    bool const useGroups = cfg.flags[static_cast<int>(Aggr::Groups)];
    bool const useAnimated = cfg.flags[static_cast<int>(Aggr::Animated)];
    bool const useNearby = cfg.flags[static_cast<int>(Aggr::Nearby)];
    static std::vector<GameObject*> taken;
    static std::vector<AggrCand> cands;
    static std::vector<char> dropped;
    static std::vector<std::uint32_t> rest;
    taken.clear();
    taken.insert(taken.end(), removed.begin(), removed.end());
    std::sort(taken.begin(), taken.end());
    cands.clear();
    cands.reserve(pool.size());
    std::uint32_t order = 0;
    for (auto* object : pool) {
        if (object->m_objectType != GameObjectType::Decoration) {
            continue;
        }
        int const id = object->m_objectID;
        if (id <= 0 || id > DECOR_ID_LIMIT || essential(id)) {
            continue;
        }
        if (object->m_isDisabled || std::binary_search(taken.begin(), taken.end(), object)) {
            continue;
        }
        if (!useAnimated && typeinfo_cast<EnhancedGameObject*>(object) != nullptr) {
            continue;
        }
        if (!useGroups && !groupsFree(object, targets)) {
            continue;
        }
        long const cellX = std::lround(std::floor(object->getPositionX() / AGGR_CELL));
        long const cellY = std::lround(std::floor(object->getPositionY() / AGGR_CELL));
        if (cellX < -524288 || cellX > 524287 || cellY < -32768 || cellY > 32767) {
            continue;
        }
        AggrCand cand;
        cand.object = object;
        std::uint64_t group = 0;
        if (!useNearby && object->m_groupCount > 0 && object->m_groups) {
            group = static_cast<std::uint64_t>((*object->m_groups)[0]) & 0xFFFFu;
        }
        cand.cell = (static_cast<std::uint64_t>(cellX + 524288) << 40)
            | (static_cast<std::uint64_t>(cellY + 32768) << 24)
            | (group << 8);
        CCSize const size = object->getScaledContentSize();
        cand.area = std::fabs(size.width * size.height);
        cand.weight = std::abs(object->getScaleX() * object->getScaleY());
        cand.order = order++;
        cands.push_back(cand);
    }
    if (cands.empty()) {
        return;
    }
    float const ratio = static_cast<float>(cfg.strength) / 100.f;
    std::size_t const target = static_cast<std::size_t>(static_cast<float>(cands.size()) * ratio);
    auto const bigger = [](AggrCand const& left, AggrCand const& right) {
        if (left.area != right.area) {
            return left.area > right.area;
        }
        return left.order < right.order;
    };
    std::sort(cands.begin(), cands.end(), [&bigger](AggrCand const& left, AggrCand const& right) {
        if (left.cell != right.cell) {
            return left.cell < right.cell;
        }
        return bigger(left, right);
    });
    dropped.assign(cands.size(), 0);
    std::size_t droppedCount = 0;
    for (std::size_t first = 0; first < cands.size();) {
        std::size_t last = first + 1;
        while (last < cands.size() && cands[last].cell == cands[first].cell) {
            ++last;
        }
        std::size_t const total = last - first;
        std::size_t const keep = std::max<std::size_t>(1u, static_cast<std::size_t>(std::ceil(static_cast<float>(total) * (1.f - ratio))));
        for (std::size_t rank = keep; rank < total; ++rank) {
            if (cands[first + rank].weight >= AGGR_PROTECT_WEIGHT || droppedCount >= target) {
                continue;
            }
            dropped[first + rank] = 1;
            ++droppedCount;
        }
        first = last;
    }
    if (droppedCount < target) {
        rest.clear();
        rest.reserve(cands.size());
        for (std::uint32_t index = 0; index < cands.size(); ++index) {
            if (dropped[index] == 0 && cands[index].weight < AGGR_PROTECT_WEIGHT) {
                rest.push_back(index);
            }
        }
        auto const smaller = [](std::uint32_t left, std::uint32_t right) {
            if (cands[left].area != cands[right].area) {
                return cands[left].area < cands[right].area;
            }
            return cands[left].order < cands[right].order;
        };
        std::size_t const needed = std::min(target - droppedCount, rest.size());
        if (needed > 0u && needed < rest.size()) {
            std::nth_element(rest.begin(), rest.begin() + static_cast<std::ptrdiff_t>(needed), rest.end(), smaller);
        }
        for (std::size_t index = 0; index < needed; ++index) {
            dropped[rest[index]] = 1;
            ++droppedCount;
        }
    }
    removed.reserve(removed.size() + droppedCount);
    for (std::size_t index = 0; index < cands.size(); ++index) {
        if (dropped[index] != 0) {
            removed.push_back(cands[index].object);
        }
    }
    taken.clear();
    cands.clear();
    dropped.clear();
    rest.clear();
}

bool engagedWith(Opt option) {
    ensure();
    return g.master && g.options[static_cast<int>(option)];
}

}

char const* optKey(Opt option) {
    int const index = static_cast<int>(option);
    return (index >= 0 && index < OPT_COUNT) ? KEYS[index] : "";
}

bool masterOn() {
    ensure();
    return g.master;
}

void setMaster(bool enabled) {
    writeBool(KEY_MASTER, enabled);
    reload();
}

bool optionOn(Opt option) {
    ensure();
    int const index = static_cast<int>(option);
    return index >= 0 && index < OPT_COUNT && g.options[index];
}

void setOption(Opt option, bool enabled) {
    int const index = static_cast<int>(option);
    if (index < 0 || index >= OPT_COUNT) {
        return;
    }
    writeBool(KEYS[index], enabled);
    reload();
}

int optionsOnCount() {
    ensure();
    int total = 0;
    for (int index = 0; index < OPT_COUNT; ++index) {
        if (index != static_cast<int>(Opt::Patches) && g.options[index]) {
            ++total;
        }
    }
    return total;
}

int ratio() {
    ensure();
    return g.ratio;
}

int effectiveRatio() {
    ensure();
    if (g.master && g.options[static_cast<int>(Opt::Divide)] && g.options[static_cast<int>(Opt::AutoRatio)]) {
        return std::clamp(autoFactor, RATIO_MIN, RATIO_MAX);
    }
    return g.ratio;
}

void setRatio(int value) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_RATIO)) {
        mod->setSettingValue<int64_t>(KEY_RATIO, std::clamp(value, RATIO_MIN, RATIO_MAX));
    }
    reload();
}

void resetDefaults() {
    for (int index = 0; index < OPT_COUNT; ++index) {
        writeBool(KEYS[index], DEFAULTS[index]);
    }
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY_RATIO)) {
        mod->setSettingValue<int64_t>(KEY_RATIO, DEFAULT_RATIO);
    }
    if (mod) {
        mod->setSavedValue<bool>(KEY_REPORT, false);
        mod->setSavedValue<bool>(KEY_AGGR_ON, false);
        mod->setSavedValue<int64_t>(KEY_AGGR_STRENGTH, AGGR_DEFAULT_STRENGTH);
        for (int index = 0; index < 4; ++index) {
            mod->setSavedValue<bool>(KEY_AGGR_FLAGS[index], true);
        }
        for (int index = 0; index < TUNE_COUNT; ++index) {
            mod->setSavedValue<bool>(KEY_TUNE[index], TUNE_DEFAULTS[index]);
        }
        mod->setSavedValue<int64_t>(KEY_RECHECK, RECHECK_DEFAULT);
    }
    reload();
    resetAuto();
}

bool divideActive() {
    return engagedWith(Opt::Divide);
}

bool smartActive() {
    ensure();
    return g.options[static_cast<int>(Opt::Smart)];
}

bool cachedDivideActive() {
#ifdef AFTERDAV_BISMUTH_LOOP
    return false;
#else
    return engagedWith(Opt::Divide);
#endif
}

bool loopDivideActive() {
#ifdef AFTERDAV_BISMUTH_LOOP
    return engagedWith(Opt::Divide);
#else
    return false;
#endif
}

namespace {

bool loopEngaged() {
    if (!g.loaded || (++loop.configTick & LOOP_CONFIG_MASK) == 0u) {
        reload();
    }
    return g.master && g.options[static_cast<int>(Opt::Divide)];
}

}

bool insideSkip() {
    return loop.inside;
}

void tickFrame() {
    ++frameCounter;
}

void noteDraw(double seconds) {
    if (!(seconds > 0.0) || seconds > ITERATION_LIMIT_SECONDS) {
        return;
    }
    double const draw = std::max(seconds - loop.logicCost, COST_FLOOR);
    jitter += (std::abs(draw - loop.drawCost) - jitter) * COST_BLEND;
    loop.drawCost += (draw - loop.drawCost) * COST_BLEND;
    ++diagState.full;
    autoFactor = stepFactor(autoFactor, loop.drawCost, loop.logicCost);
}

void noteSplit(double real, double cheap) {
    if (!(cheap > COST_FLOOR) || !(real > cheap) || real > ITERATION_LIMIT_SECONDS) {
        return;
    }
    diagState.extraMs = cheap * 1000.0;
    autoFactor = stepFactor(autoFactor, real - cheap, cheap);
}

void noteFull() {
    if (!g.master) {
        return;
    }
    ++diagState.full;
}

void noteReuse() {
    if (!g.master) {
        return;
    }
    ++diagState.reused;
    diagState.forcedRate -= diagState.forcedRate * 0.01f;
}

void noteForced(Reason reason) {
    int const index = static_cast<int>(reason);
    if (!g.master || index < 0 || index >= static_cast<int>(Reason::Count)) {
        return;
    }
    ++diagState.forced[index];
    diagState.forcedRate += (1.f - diagState.forcedRate) * 0.01f;
}

void noteVisit(double seconds) {
    visitCost += seconds;
    session.visit += seconds;
}

void beginPresent() {
    visitCost = 0.0;
    presentStart = Clock::now();
}

void endPresent() {
    double const total = std::chrono::duration<double>(Clock::now() - presentStart).count();
    notePresent(total - visitCost);
}

void notePresent(double seconds) {
    if (seconds > 0.0 && seconds < ITERATION_LIMIT_SECONDS) {
        presentCost += (seconds - presentCost) * COST_BLEND;
    }
}

Diag const& diag() {
    return diagState;
}

char const* reasonName(Reason reason) {
    switch (reason) {
        case Reason::Disabled: return "off";
        case Reason::NoFrame: return "no-frame";
        case Reason::Settle: return "settle";
        case Reason::Pressure: return "pressure";
        case Reason::Pause: return "pause";
        case Reason::Camera: return "camera";
        case Reason::Player: return "player";
        case Reason::Shift: return "shift";
        case Reason::Scene: return "scene";
        default: return "";
    }
}

bool mobileAutoActive() {
#ifdef AFTERDAV_BISMUTH_LOOP
    return false;
#else
    ensure();
    return g.master && g.options[static_cast<int>(Opt::Divide)] && g.options[static_cast<int>(Opt::AutoRatio)];
#endif
}

void resetAuto() {
    autoFactor = DEFAULT_RATIO;
    jitter = 0.0;
    presentCost = 0.0;
    diagState = Diag{};
    loop.logicCost = 0.0;
    loop.drawCost = 0.0;
}

bool skipIteration(CCDirector* director) {
    auto const now = Clock::now();
    double const elapsed = loop.started ? std::chrono::duration<double>(now - loop.last).count() : 0.0;
    loop.last = now;
    if (!loop.started) {
        loop.started = true;
        loop.lastDraw = now;
    }
    if (!director || !loopEngaged()) {
        loop.counter = 0;
        loop.lastDraw = now;
        return false;
    }
    auto* play = PlayLayer::get();
    bool const live = play && !play->m_isPaused && !director->isPaused() && !director->getNextScene();
    if (!live || !(elapsed > 0.0) || elapsed > ITERATION_LIMIT_SECONDS) {
        loop.counter = 0;
        loop.lastDraw = now;
        return false;
    }
    bool const automatic = g.options[static_cast<int>(Opt::AutoRatio)];
    int const factor = automatic ? std::clamp(autoFactor, RATIO_MIN, RATIO_MAX) : std::clamp(g.ratio, RATIO_MIN, RATIO_MAX);
    bool const overdue = std::chrono::duration<double>(now - loop.lastDraw).count() > SKIP_LIMIT_SECONDS;
    if (++loop.counter >= factor || overdue) {
        loop.counter = 0;
        loop.lastDraw = now;
        return false;
    }
    loop.inside = true;
    director->getScheduler()->update(static_cast<float>(elapsed));
    loop.inside = false;
    loop.pending += elapsed;
    if (automatic) {
        double const spent = std::chrono::duration<double>(Clock::now() - now).count();
        loop.logicCost += (std::max(spent, COST_FLOOR) - loop.logicCost) * COST_BLEND;
    }
    return true;
}

float adjustDelta(float dt) {
    if (loop.inside || !(loop.pending > 0.0)) {
        return dt;
    }
    double const left = static_cast<double>(dt) - loop.pending;
    loop.pending = 0.0;
    return left > 0.0 ? static_cast<float>(left) : 0.f;
}

bool dedupeActive() {
    return engagedWith(Opt::Dedupe);
}

void resetDedupe() {
    clearDedupe();
}

void releaseOwner(PlayLayer* layer) {
    if (layer && dedupe.owner == layer) {
        clearDedupe();
    }
}

bool glowActive() {
    return engagedWith(Opt::Glow);
}

bool autoActive() {
    return engagedWith(Opt::AutoRatio);
}

bool thinActive() {
    return engagedWith(Opt::Thin);
}

bool freezeActive() {
    return engagedWith(Opt::Freeze);
}

bool lightActive() {
    return engagedWith(Opt::Light);
}

int dedupeRemoved() {
    return static_cast<int>(dedupe.items.size());
}

void trackFrame() {
    auto const now = Clock::now();
    if (session.started) {
        double const seconds = std::chrono::duration<double>(now - session.last).count();
        if (seconds > 0.0 && seconds < ITERATION_LIMIT_SECONDS) {
            session.seconds += seconds;
            ++session.frames;
            if (seconds > 1.0 / 30.0) {
                ++session.slow;
            }
        }
    }
    session.started = true;
    session.last = now;
}

void resetSession() {
    session = Session{};
}

void reportSession() {
    if (session.frames < 120u || !(session.seconds > 0.0)) {
        return;
    }
    log::info("bismuth report: mode {} aggressive {} fps {:.1f} frames {} under30 {:.1f}% hidden {}",
        masterOn() ? "on" : "off", aggrEnabled() ? "on" : "off",
        static_cast<double>(session.frames) / session.seconds, session.frames,
        100.0 * static_cast<double>(session.slow) / static_cast<double>(session.frames), dedupe.items.size());
    double const perFrame = 1000.0 / static_cast<double>(session.frames);
    log::info("bismuth report: per frame {:.2f}ms update {:.2f}ms (visibility {:.2f}ms) draw {:.2f}ms",
        session.seconds * perFrame, session.update * perFrame, session.visibility * perFrame, session.visit * perFrame);
    log::info("bismuth report: full {} reused {}", diagState.full, diagState.reused);
    for (int index = 0; index < static_cast<int>(Reason::Count); ++index) {
        if (diagState.forced[index] != 0) {
            log::info("bismuth report: not reused because {} x{}", reasonName(static_cast<Reason>(index)), diagState.forced[index]);
        }
    }
    resetSession();
}

void noteUpdate(double seconds) {
    session.update += seconds;
}

void noteVisibility(double seconds) {
    session.visibility += seconds;
}

bool dormant(GameObject* object) {
    return dedupe.lookup.contains(object);
}

namespace {

bool removalActive() {
    return dedupeActive() || aggrEnabled();
}

unsigned removalSignature() {
    return aggrSignature() ^ (dedupeActive() ? 0x40000000u : 0u);
}

}

bool tuneOn(Tune option) {
    ensure();
    int const index = static_cast<int>(option);
    return index >= 0 && index < TUNE_COUNT && g.tune[index];
}

void setTune(Tune option, bool enabled) {
    int const index = static_cast<int>(option);
    auto* mod = Mod::get();
    if (mod && index >= 0 && index < TUNE_COUNT) {
        mod->setSavedValue<bool>(KEY_TUNE[index], enabled);
    }
    reload();
    steadyCount = 0;
}

int recheck() {
    ensure();
    return g.recheck;
}

int recheckFrames() {
    return static_cast<int>(RECHECK_MASKS[recheck()]) + 1;
}

void setRecheck(int value) {
    auto* mod = Mod::get();
    if (mod) {
        mod->setSavedValue<int64_t>(KEY_RECHECK, std::clamp(value, 0, RECHECK_MAX));
    }
    reload();
}

void beginLoad() {
    reload();
    loadFast.active = true;
    loadFast.glow = g.master && g.options[static_cast<int>(Opt::Glow)];
}

void endLoad() {
    loadFast.active = false;
    loadFast.glow = false;
}

bool loadGlow() {
    return loadFast.active ? loadFast.glow : glowActive();
}

void trimTextures() {
    ensure();
    if (!g.master || !g.tune[static_cast<int>(Tune::Textures)]) {
        return;
    }
    if (auto* cache = CCTextureCache::sharedTextureCache()) {
        cache->removeUnusedTextures();
    }
}

bool aggressiveOn() {
    ensure();
    return g.aggr.on;
}

bool aggressiveActive() {
    return aggrEnabled();
}

void setAggressive(bool enabled) {
    auto* mod = Mod::get();
    if (mod) {
        mod->setSavedValue<bool>(KEY_AGGR_ON, enabled);
    }
    reload();
}

bool aggressiveFlag(Aggr flag) {
    ensure();
    int const index = static_cast<int>(flag);
    return index >= 0 && index < 4 && g.aggr.flags[index];
}

void setAggressiveFlag(Aggr flag, bool enabled) {
    int const index = static_cast<int>(flag);
    auto* mod = Mod::get();
    if (mod && index >= 0 && index < 4) {
        mod->setSavedValue<bool>(KEY_AGGR_FLAGS[index], enabled);
    }
    reload();
}

int aggressiveStrength() {
    ensure();
    return g.aggr.strength;
}

void setAggressiveStrength(int value) {
    auto* mod = Mod::get();
    if (mod) {
        mod->setSavedValue<int64_t>(KEY_AGGR_STRENGTH, std::clamp(value, AGGR_STRENGTH_MIN, AGGR_STRENGTH_MAX));
    }
    reload();
}

void syncDedupe(PlayLayer* layer) {
    if (dedupe.owner != layer || dedupe.items.empty()) {
        return;
    }
    if (!removalActive() || dedupe.signature != removalSignature()) {
        releaseItems();
    }
}

void applyDedupe(PlayLayer* layer) {
    if (!layer) {
        return;
    }
    if (!removalActive()) {
        if (dedupe.owner == layer) {
            releaseItems();
        }
        return;
    }
    bool rebuilt = false;
    unsigned const count = layer->m_objects ? layer->m_objects->count() : 0u;
    unsigned const signature = removalSignature();
    if (dedupe.owner != layer || dedupe.signature != signature || !nearCount(dedupe.count, count)) {
        if (dedupe.owner == layer) {
            releaseItems();
        }
        buildDedupe(layer);
        dedupe.signature = signature;
        rebuilt = true;
    }
    dedupe.fast = tuneOn(Tune::Reset);
    float const anchor = layer->m_player1 ? layer->m_player1->getPositionX() : 0.f;
    dedupe.origin = anchor;
    dedupe.warm = WARM_PASSES;
    dedupe.sweptLow = 0u;
    dedupe.sweptHigh = 0u;
    if (dedupe.fast && !rebuilt && dedupe.applied && layer->m_player1) {
        float const reach = anchor + RESET_WINDOW;
        for (std::size_t index = firstFrom(anchor - RESET_WINDOW); index < dedupe.fixed && dedupe.items[index].x <= reach; ++index) {
            disable(dedupe.items[index]);
        }
        for (std::size_t index = dedupe.fixed; index < dedupe.items.size(); ++index) {
            disable(dedupe.items[index]);
        }
        return;
    }
    bool const deep = aggrEnabled() && aggressiveFlag(Aggr::Deep);
    dedupe.applied = true;
    for (auto& item : dedupe.items) {
        disable(item);
        if (deep && item.object->isRunning()) {
            item.object->pauseSchedulerAndActions();
            item.state |= PAUSED_BY_US;
        }
    }
}

void keepTail(std::size_t budget) {
    std::size_t const tail = dedupe.items.size() - dedupe.fixed;
    for (std::size_t step = 0; step < std::min(tail, budget); ++step) {
        if (dedupe.tailCursor >= tail) {
            dedupe.tailCursor = 0u;
        }
        tend(dedupe.items[dedupe.fixed + dedupe.tailCursor++]);
    }
}

void keepDedupe(PlayLayer* layer, float dt) {
    if (dedupe.items.empty() || dedupe.owner != layer) {
        return;
    }
    if (!removalActive()) {
        releaseItems();
        return;
    }
    if ((++dedupe.beat & recheckMask) != 0u) {
        return;
    }
    float const anchor = layer->m_player1 ? layer->m_player1->getPositionX() : 0.f;
    double const elapsed = (dt > 0.f && std::isfinite(dt)) ? std::min(static_cast<double>(dt), KEEP_DT_CEILING) * static_cast<double>(recheckMask + 1u) : KEEP_REFERENCE_DT;
    std::size_t const budget = std::clamp(static_cast<std::size_t>(static_cast<double>(KEEP_BUDGET) * elapsed / KEEP_REFERENCE_DT), KEEP_BUDGET_MIN, KEEP_BUDGET);
    bool const warming = dedupe.warm > 0u;
    if (warming) {
        --dedupe.warm;
    }
    if (dedupe.leaked && !warming) {
        dedupe.leakClock += elapsed;
        if (dedupe.leakClock + 0.0005 < LEAK_SCAN_INTERVAL) {
            keepTail(budget);
            return;
        }
        dedupe.leakClock = 0.0;
    }
    std::size_t const low = firstFrom(anchor - DEDUPE_WINDOW);
    std::size_t const high = firstFrom(anchor + DEDUPE_WINDOW);
    if (dedupe.leaked || warming) {
        for (std::size_t index = low; index < high; ++index) {
            tend(dedupe.items[index]);
        }
        std::size_t const size = dedupe.items.size();
        for (std::size_t index = firstWithin(dedupe.fixed, size, anchor - DEDUPE_WINDOW); index < size && dedupe.items[index].x <= anchor + DEDUPE_WINDOW; ++index) {
            tend(dedupe.items[index]);
        }
    }
    else {
        for (std::size_t index = low; index < std::min(high, dedupe.sweptLow); ++index) {
            tend(dedupe.items[index]);
        }
        for (std::size_t index = std::max(low, dedupe.sweptHigh); index < high; ++index) {
            tend(dedupe.items[index]);
        }
        for (std::size_t step = 0; step < std::min(high - low, budget); ++step) {
            if (dedupe.cursor < low || dedupe.cursor >= high) {
                dedupe.cursor = low;
            }
            if (tend(dedupe.items[dedupe.cursor++])) {
                dedupe.leaked = true;
            }
        }
    }
    dedupe.sweptLow = low;
    dedupe.sweptHigh = high;
    keepTail(budget);
}

bool uncapActive() {
    return engagedWith(Opt::Uncap);
}

bool trimActive() {
    return engagedWith(Opt::Trim);
}

bool cullActive() {
    return engagedWith(Opt::Cull);
}

bool reportOn() {
    ensure();
    return g.report;
}

void setReport(bool enabled) {
    if (auto* mod = Mod::get()) {
        mod->setSavedValue<bool>(KEY_REPORT, enabled);
    }
    reload();
    resetSession();
}

}

class $modify(BismuthDirector, CCDirector) {
    void drawScene() {
        afterdav::bismuth::tickFrame();
#ifdef AFTERDAV_BISMUTH_LOOP
        if (afterdav::bismuth::skipIteration(this)) {
            return;
        }
        if (afterdav::bismuth::autoActive()) {
            auto const begin = std::chrono::steady_clock::now();
            afterdav::bismuth::beginPresent();
            CCDirector::drawScene();
            afterdav::bismuth::endPresent();
            afterdav::bismuth::noteDraw(std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
            return;
        }
#endif
        if (!afterdav::bismuth::masterOn() || !afterdav::bismuth::reportOn()) {
            CCDirector::drawScene();
            return;
        }
        afterdav::bismuth::beginPresent();
        CCDirector::drawScene();
        afterdav::bismuth::endPresent();
    }
};

class $modify(BismuthBaseLayer, GJBaseGameLayer) {
    void update(float dt) {
        if (!afterdav::bismuth::reportOn()) {
            GJBaseGameLayer::update(dt);
            return;
        }
        auto const begin = std::chrono::steady_clock::now();
        GJBaseGameLayer::update(dt);
        afterdav::bismuth::noteUpdate(std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
    }
};

class $modify(BismuthGameObject, GameObject) {
    void activateObject() {
        if (afterdav::bismuth::dormant(this) || afterdav::bismuth::light::hidden(this)) {
            return;
        }
        GameObject::activateObject();
        afterdav::bismuth::light::settle(this);
    }

    void playShineEffect() {
        if (afterdav::bismuth::light::quiet(this)) {
            return;
        }
        GameObject::playShineEffect();
    }
};

class $modify(BismuthPlayerObject, PlayerObject) {
    void spawnPortalCircle(ccColor3B color, float radius) {
        if (!afterdav::bismuth::lightActive()) {
            PlayerObject::spawnPortalCircle(color, radius);
        }
    }

    void spawnScaleCircle() {
        if (!afterdav::bismuth::lightActive()) {
            PlayerObject::spawnScaleCircle();
        }
    }

    void spawnDualCircle() {
        if (!afterdav::bismuth::lightActive()) {
            PlayerObject::spawnDualCircle();
        }
    }
};

class $modify(BismuthPlayLayer, PlayLayer) {
    struct Fields {
        PlayLayer* owner = nullptr;

        ~Fields() {
            afterdav::bismuth::releaseOwner(owner);
            afterdav::bismuth::light::releaseOwner(owner);
        }
    };

#if GEODE_COMP_GD_VERSION >= 22090
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        afterdav::bismuth::resetDedupe();
        afterdav::bismuth::light::release();
        afterdav::bismuth::resetAuto();
        m_fields->owner = this;
        afterdav::bismuth::resetSession();
        afterdav::bismuth::beginLoad();
        bool const ok = PlayLayer::init(level, dontCreateObjects);
        afterdav::bismuth::endLoad();
        return ok;
    }
#else
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        afterdav::bismuth::resetDedupe();
        afterdav::bismuth::light::release();
        afterdav::bismuth::resetAuto();
        m_fields->owner = this;
        afterdav::bismuth::resetSession();
        afterdav::bismuth::beginLoad();
        bool const ok = PlayLayer::init(level, useReplay, dontCreateObjects);
        afterdav::bismuth::endLoad();
        return ok;
    }
#endif

    void onQuit() {
        if (afterdav::bismuth::reportOn()) {
            afterdav::bismuth::reportSession();
        }
        afterdav::bismuth::resetDedupe();
        afterdav::bismuth::light::release();
        PlayLayer::onQuit();
        afterdav::bismuth::trimTextures();
    }

    void addObject(GameObject* object) {
        if (object && afterdav::bismuth::loadGlow()) {
            object->m_hasNoGlow = true;
        }
        PlayLayer::addObject(object);
    }

    void resetLevel() {
        afterdav::bismuth::syncDedupe(this);
        afterdav::bismuth::light::prepare(this);
        PlayLayer::resetLevel();
        afterdav::bismuth::applyDedupe(this);
        afterdav::bismuth::light::apply(this);
    }

    void updateVisibility(float dt) {
        if (!afterdav::bismuth::reportOn()) {
            PlayLayer::updateVisibility(dt);
            return;
        }
        auto const begin = std::chrono::steady_clock::now();
        PlayLayer::updateVisibility(dt);
        afterdav::bismuth::noteVisibility(std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (afterdav::bismuth::reportOn()) {
            afterdav::bismuth::trackFrame();
        }
        afterdav::bismuth::keepDedupe(this, dt);
        afterdav::bismuth::light::tick(this);
    }
};
