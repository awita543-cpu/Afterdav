#include "light.hpp"
#include "bismuth.hpp"
#include "lightplan.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace afterdav::bismuth::light {

namespace {

constexpr float WINDOW = 1700.f;

struct Item {
    Ref<GameObject> object;
    float x = 0.f;
    std::size_t leader = NO_LEADER;
    std::size_t cover = NO_LEADER;
    bool hidden = false;
    bool paused = false;
    bool taken = false;
};

struct State {
    PlayLayer* owner = nullptr;
    unsigned count = 0;
    bool applied = false;
    std::vector<Item> items;
    std::unordered_map<GameObject const*, std::size_t> lookup;
    std::unordered_set<GameObject const*> concealed;
    std::vector<std::size_t> culled;
    std::vector<std::size_t> picked;
};

State& state = *new State();

int portalFamily(GameObject* object) {
    switch (object->m_objectType) {
        case GameObjectType::InverseGravityPortal:
        case GameObjectType::NormalGravityPortal:
        case GameObjectType::GravityTogglePortal:
            return 1;
        case GameObjectType::ShipPortal:
        case GameObjectType::CubePortal:
        case GameObjectType::BallPortal:
        case GameObjectType::UfoPortal:
        case GameObjectType::WavePortal:
        case GameObjectType::RobotPortal:
        case GameObjectType::SpiderPortal:
        case GameObjectType::SwingPortal:
            return 2;
        case GameObjectType::RegularSizePortal:
        case GameObjectType::MiniSizePortal:
            return 3;
        case GameObjectType::InverseMirrorPortal:
        case GameObjectType::NormalMirrorPortal:
            return 4;
        case GameObjectType::DualPortal:
        case GameObjectType::SoloPortal:
            return 5;
        case GameObjectType::TeleportPortal:
            return 6;
        case GameObjectType::Modifier:
            switch (object->m_objectID) {
                case 200:
                case 201:
                case 202:
                case 203:
                case 1334:
                    return 7;
                default:
                    return 0;
            }
        default:
            return 0;
    }
}

bool pickup(GameObject* object) {
    return object->m_objectType == GameObjectType::Collectible;
}

std::uint64_t lookOf(GameObject* object) {
    auto const part = [](float value) {
        return static_cast<std::uint64_t>(static_cast<std::uint16_t>(std::lround(value)));
    };
    return part(object->getRotation())
        | (part(object->getScaleX() * 100.f) << 16)
        | (part(object->getScaleY() * 100.f) << 32)
        | (static_cast<std::uint64_t>((object->isFlipX() ? 1 : 0) | (object->isFlipY() ? 2 : 0)) << 48);
}

void conceal(Item& item) {
    item.hidden = true;
    state.concealed.insert(item.object.data());
    item.object->setVisible(false);
}

void reveal(Item& item) {
    item.hidden = false;
    state.concealed.erase(item.object.data());
    item.object->setVisible(true);
}

void build(PlayLayer* layer) {
    release();
    if (!layer->m_objects) {
        return;
    }
    state.owner = layer;
    state.count = layer->m_objects->count();
    std::vector<Entry> entries;
    std::vector<GameObject*> objects;
    for (auto* object : CCArrayExt<GameObject*>(layer->m_objects)) {
        if (!object) {
            continue;
        }
        int const family = portalFamily(object);
        bool const item = pickup(object);
        if (family == 0 && !item) {
            continue;
        }
        Entry entry;
        entry.x = object->getPositionX();
        entry.y = object->getPositionY();
        entry.id = object->m_objectID;
        entry.family = item ? -entry.id : family;
        entry.look = lookOf(object);
        entry.reachX = item ? PICKUP_REACH : PORTAL_REACH;
        entry.reachY = item ? PICKUP_REACH : PORTAL_RISE;
        entry.cullable = object->m_groupCount <= 0 && family != 6;
        entries.push_back(entry);
        objects.push_back(object);
    }
    auto const leaders = plan(entries);
    state.items.reserve(objects.size());
    state.lookup.reserve(objects.size());
    for (std::size_t index = 0; index < objects.size(); ++index) {
        state.lookup.emplace(objects[index], index);
        state.items.push_back(Item{ Ref<GameObject>(objects[index]), entries[index].x, leaders[index], leaders[index] });
        if (leaders[index] != NO_LEADER) {
            state.culled.push_back(index);
        }
    }
    std::sort(state.culled.begin(), state.culled.end(), [](std::size_t left, std::size_t right) {
        return state.items[left].x < state.items[right].x;
    });
}

void promote(std::size_t taken) {
    std::size_t next = NO_LEADER;
    for (std::size_t const index : state.culled) {
        auto& item = state.items[index];
        if (item.cover != taken || item.taken || !item.hidden) {
            continue;
        }
        if (next == NO_LEADER) {
            next = index;
            reveal(item);
        }
        else {
            item.cover = next;
        }
    }
}

}

void prepare(PlayLayer* layer) {
    restore();
    if (!layer || !lightActive()) {
        return;
    }
    if (state.owner != layer || !layer->m_objects || state.count != layer->m_objects->count()) {
        build(layer);
    }
    apply(layer);
}

void apply(PlayLayer* layer) {
    if (!layer || state.owner != layer || !lightActive()) {
        return;
    }
    state.applied = true;
    for (std::size_t const index : state.culled) {
        conceal(state.items[index]);
    }
    for (auto& item : state.items) {
        item.object->pauseSchedulerAndActions();
        item.paused = true;
    }
}

void restore() {
    if (!state.applied) {
        return;
    }
    state.applied = false;
    state.picked.clear();
    state.concealed.clear();
    for (auto& item : state.items) {
        if (item.hidden || item.taken) {
            item.object->setVisible(true);
        }
        if (item.paused && item.object->isRunning()) {
            item.object->resumeSchedulerAndActions();
        }
        item.cover = item.leader;
        item.hidden = false;
        item.paused = false;
        item.taken = false;
    }
}

void release() {
    state.owner = nullptr;
    state.count = 0;
    state.applied = false;
    state.items.clear();
    state.lookup.clear();
    state.concealed.clear();
    state.culled.clear();
    state.picked.clear();
}

void releaseOwner(PlayLayer* layer) {
    if (layer && state.owner == layer) {
        release();
    }
}

void tick(PlayLayer* layer) {
    if (!layer) {
        return;
    }
    if (!lightActive()) {
        if (state.applied) {
            auto const picked = state.picked;
            restore();
            for (std::size_t const index : picked) {
                state.items[index].object->setVisible(false);
            }
        }
        return;
    }
    if (!state.applied || state.owner != layer) {
        if (state.owner != layer) {
            build(layer);
        }
        apply(layer);
        return;
    }
    float const anchor = layer->m_player1 ? layer->m_player1->getPositionX() : 0.f;
    auto const first = std::lower_bound(state.culled.begin(), state.culled.end(), anchor - WINDOW,
        [](std::size_t index, float value) { return state.items[index].x < value; });
    for (auto it = first; it != state.culled.end() && state.items[*it].x <= anchor + WINDOW; ++it) {
        auto& item = state.items[*it];
        if (item.hidden && item.object->isVisible()) {
            item.object->setVisible(false);
        }
    }
    for (std::size_t const index : state.picked) {
        auto* object = state.items[index].object.data();
        if (object->isVisible()) {
            object->setVisible(false);
        }
    }
}

bool hidden(GameObject* object) {
    return state.applied && state.concealed.count(object) != 0;
}

bool quiet(GameObject* object) {
    return object && lightActive() && (pickup(object) || portalFamily(object) != 0);
}

void settle(GameObject* object) {
    if (quiet(object)) {
        object->pauseSchedulerAndActions();
    }
}

void collected(GameObject* object) {
    if (!object || !state.applied || !pickup(object)) {
        return;
    }
    auto const found = state.lookup.find(object);
    if (found == state.lookup.end()) {
        return;
    }
    auto& item = state.items[found->second];
    if (item.taken) {
        return;
    }
    item.taken = true;
    object->stopAllActions();
    object->setVisible(false);
    state.picked.push_back(found->second);
    promote(found->second);
}

}
