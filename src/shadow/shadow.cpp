#include "shadow.hpp"

#include <Geode/Geode.hpp>
#include <Geode/cocos/platform/CCGL.h>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <cstdint>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace afterdav::shadow {

namespace {

constexpr char const* KEY = "shadow-mode";
constexpr uint32_t RELOAD_FRAMES = 12;
constexpr uint32_t PROGRAM_CHECK_FRAMES = 90;
constexpr float FORCE_MARGIN = 450.f;
constexpr float BACKDROP_PAD = 200.f;
constexpr uint32_t TICK_MASK = 7u;

constexpr char const* VERTEX_SOURCE =
    "attribute vec4 a_position;\n"
    "attribute vec2 a_texCoord;\n"
    "attribute vec4 a_color;\n"
    "varying vec2 v_texCoord;\n"
    "void main() {\n"
    "    gl_Position = CC_MVPMatrix * a_position;\n"
    "    v_texCoord = a_texCoord;\n"
    "}\n";

constexpr char const* FRAGMENT_SOURCE =
    "#ifdef GL_ES\n"
    "precision mediump float;\n"
    "#endif\n"
    "varying vec2 v_texCoord;\n"
    "uniform sampler2D CC_Texture0;\n"
    "void main() {\n"
    "    float a = texture2D(CC_Texture0, v_texCoord).a;\n"
    "    gl_FragColor = vec4(0.0, 0.0, 0.0, smoothstep(0.3, 0.7, a));\n"
    "}\n";

struct State {
    bool loaded = false;
    bool enabled = false;
    uint32_t stamp = 0;
    CCGLProgram* program = nullptr;
    bool failed = false;
    bool verify = true;
    uint32_t checked = 0;
};

State g;

uint32_t frameNow() {
    auto* director = CCDirector::sharedDirector();
    return director ? static_cast<uint32_t>(director->getTotalFrames()) : 0u;
}

void reload() {
    auto* mod = Mod::get();
    g.enabled = mod && mod->hasSetting(KEY) && mod->getSettingValue<bool>(KEY);
    g.loaded = true;
    g.stamp = frameNow();
}

CCGLProgram* ensureProgram() {
    if (g.program) {
        uint32_t const now = frameNow();
        if (!g.verify && now - g.checked < PROGRAM_CHECK_FRAMES) {
            return g.program;
        }
        g.checked = now;
        g.verify = false;
        if (glIsProgram(g.program->getProgram())) {
            return g.program;
        }
        g.program->release();
        g.program = nullptr;
        g.failed = false;
    }
    if (g.failed) {
        return nullptr;
    }
    auto* program = new CCGLProgram();
    if (!program->initWithVertexShaderByteArray(VERTEX_SOURCE, FRAGMENT_SOURCE)) {
        program->release();
        g.failed = true;
        return nullptr;
    }
    program->addAttribute(kCCAttributeNamePosition, kCCVertexAttrib_Position);
    program->addAttribute(kCCAttributeNameColor, kCCVertexAttrib_Color);
    program->addAttribute(kCCAttributeNameTexCoord, kCCVertexAttrib_TexCoords);
    if (!program->link()) {
        program->release();
        g.failed = true;
        return nullptr;
    }
    program->updateUniforms();
    g.program = program;
    g.verify = false;
    g.checked = frameNow();
    return g.program;
}

struct Entry {
    float x;
    GameObject* object;
};

struct Saved {
    Ref<CCNode> node;
    Ref<CCGLProgram> program;
    ccBlendFunc blend = { GL_ONE, GL_ONE_MINUS_SRC_ALPHA };
    bool blendKnown = false;
};

bool solidKind(GameObjectType type) {
    switch (type) {
        case GameObjectType::Solid:
        case GameObjectType::Hazard:
        case GameObjectType::Slope:
        case GameObjectType::Breakable:
            return true;
        default:
            return false;
    }
}

}

bool on() {
    if (!g.loaded || frameNow() - g.stamp >= RELOAD_FRAMES) {
        reload();
    }
    return g.enabled;
}

void set(bool enabled) {
    auto* mod = Mod::get();
    if (mod && mod->hasSetting(KEY)) {
        mod->setSettingValue<bool>(KEY, enabled);
    }
    reload();
}

CCGLProgram* program() {
    return ensureProgram();
}

void invalidate() {
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
    g.program = nullptr;
    g.failed = false;
#endif
    g.verify = true;
}

void paint() {
}

}

class $modify(ShadowGameObject, GameObject) {
    void activateObject() {
        GameObject::activateObject();
        if (!afterdav::shadow::on()) {
            return;
        }
        if (this->m_objectType == GameObjectType::Decoration) {
            this->setVisible(false);
        }
        else if (afterdav::shadow::solidKind(this->m_objectType)) {
            this->setVisible(true);
        }
    }
};

class $modify(ShadowPlayLayer, PlayLayer) {
    struct Fields {
        bool applied = false;
        CCGLProgram* used = nullptr;
        Ref<CCLayerColor> backdrop;
        std::vector<afterdav::shadow::Saved> saved;
        std::unordered_set<CCNode*> known;
        bool backgroundWas = true;
        bool middleWas = true;
        unsigned objectKids = 0;
        uint32_t beat = 0;
        std::vector<afterdav::shadow::Entry> entries;
        unsigned built = 0xFFFFFFFFu;
        HardStreak* trail[2] = { nullptr, nullptr };
        ccBlendFunc trailBlend[2] = { { GL_SRC_ALPHA, GL_ONE }, { GL_SRC_ALPHA, GL_ONE } };
    };

    void retarget(CCNode* node, CCGLProgram* program) {
        auto* fields = m_fields.self();
        if (!node || node->getShaderProgram() == program) {
            return;
        }
        auto* batch = typeinfo_cast<CCSpriteBatchNode*>(node);
        auto* sprite = batch ? nullptr : typeinfo_cast<CCSprite*>(node);
        if (!batch && !sprite) {
            return;
        }
        if (fields->known.insert(node).second) {
            afterdav::shadow::Saved entry;
            entry.node = node;
            entry.program = node->getShaderProgram();
            if (batch) {
                entry.blend = batch->getBlendFunc();
                entry.blendKnown = true;
            }
            else {
                entry.blend = sprite->getBlendFunc();
                entry.blendKnown = true;
            }
            fields->saved.push_back(std::move(entry));
        }
        ccBlendFunc const forced = { GL_ONE, GL_ONE_MINUS_SRC_ALPHA };
        node->setShaderProgram(program);
        if (batch) {
            batch->setBlendFunc(forced);
        }
        else {
            sprite->setBlendFunc(forced);
        }
    }

    void walk(CCNode* root, CCGLProgram* program, int depth, bool inObject) {
        if (!root || depth > 3) {
            return;
        }
        auto* children = root->getChildren();
        if (!children) {
            return;
        }
        for (auto* child : CCArrayExt<CCNode*>(children)) {
            if (!child || typeinfo_cast<PlayerObject*>(child)) {
                continue;
            }
            if (typeinfo_cast<CCSpriteBatchNode*>(child)) {
                this->retarget(child, program);
                continue;
            }
            bool const object = typeinfo_cast<GameObject*>(child) != nullptr;
            if (typeinfo_cast<CCSprite*>(child)) {
                if (object || inObject) {
                    this->retarget(child, program);
                    this->walk(child, program, depth + 1, true);
                }
                continue;
            }
            if (depth < 2 && !typeinfo_cast<HardStreak*>(child)) {
                this->walk(child, program, depth + 1, inObject);
            }
        }
    }

    void sweepDecorations(bool hide) {
        if (!m_objects) {
            return;
        }
        for (auto* object : CCArrayExt<GameObject*>(m_objects)) {
            if (!object) {
                continue;
            }
            if (object->m_objectType == GameObjectType::Decoration) {
                object->setVisible(!hide);
            }
            else if (hide && afterdav::shadow::solidKind(object->m_objectType)) {
                object->setVisible(true);
            }
        }
    }

    void rebuildEntries() {
        auto* fields = m_fields.self();
        fields->entries.clear();
        fields->built = m_objects ? m_objects->count() : 0u;
        if (!m_objects) {
            return;
        }
        for (auto* object : CCArrayExt<GameObject*>(m_objects)) {
            if (!object) {
                continue;
            }
            if (object->m_objectType == GameObjectType::Decoration || afterdav::shadow::solidKind(object->m_objectType)) {
                fields->entries.push_back(afterdav::shadow::Entry{ object->getPositionX(), object });
            }
        }
        std::sort(fields->entries.begin(), fields->entries.end(), [](afterdav::shadow::Entry const& a, afterdav::shadow::Entry const& b) {
            return a.x < b.x;
        });
    }

    void enforceLayout() {
        auto* fields = m_fields.self();
        unsigned const count = m_objects ? m_objects->count() : 0u;
        if (count != fields->built) {
            this->rebuildEntries();
        }
        if (fields->entries.empty() || !m_objectLayer) {
            return;
        }
        auto* director = CCDirector::sharedDirector();
        if (!director) {
            return;
        }
        float const width = director->getWinSize().width;
        float const a = m_objectLayer->convertToNodeSpace(CCPoint(0.f, 0.f)).x;
        float const b = m_objectLayer->convertToNodeSpace(CCPoint(width, 0.f)).x;
        float const from = std::min(a, b) - afterdav::shadow::FORCE_MARGIN;
        float const to = std::max(a, b) + afterdav::shadow::FORCE_MARGIN;
        auto it = std::lower_bound(fields->entries.begin(), fields->entries.end(), from, [](afterdav::shadow::Entry const& entry, float value) {
            return entry.x < value;
        });
        for (; it != fields->entries.end() && it->x <= to; ++it) {
            auto* object = it->object;
            if (object->m_objectType == GameObjectType::Decoration) {
                if (object->isVisible()) {
                    object->setVisible(false);
                }
            }
            else if (!object->isVisible()) {
                object->setVisible(true);
            }
        }
    }

    void shapeTrails() {
        auto* fields = m_fields.self();
        PlayerObject* players[2] = { m_player1, m_player2 };
        ccBlendFunc const wanted = { GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA };
        for (int slot = 0; slot < 2; ++slot) {
            auto* player = players[slot];
            auto* trail = player ? player->m_waveTrail : nullptr;
            if (!trail) {
                continue;
            }
            if (fields->trail[slot] != trail) {
                fields->trail[slot] = trail;
                fields->trailBlend[slot] = trail->getBlendFunc();
            }
            ccBlendFunc const current = trail->getBlendFunc();
            if (current.src != wanted.src || current.dst != wanted.dst) {
                trail->setBlendFunc(wanted);
            }
        }
    }

    void restoreTrails() {
        auto* fields = m_fields.self();
        PlayerObject* players[2] = { m_player1, m_player2 };
        for (int slot = 0; slot < 2; ++slot) {
            auto* player = players[slot];
            auto* trail = player ? player->m_waveTrail : nullptr;
            if (trail && trail == fields->trail[slot]) {
                trail->setBlendFunc(fields->trailBlend[slot]);
            }
            fields->trail[slot] = nullptr;
        }
    }

    void applyShadow() {
        auto* fields = m_fields.self();
        auto* program = afterdav::shadow::program();
        if (!program) {
            return;
        }
        auto* director = CCDirector::sharedDirector();
        if (!director) {
            return;
        }
        if (!fields->backdrop) {
            CCSize const win = director->getWinSize();
            auto* layer = CCLayerColor::create(ccc4(255, 255, 255, 255),
                win.width + afterdav::shadow::BACKDROP_PAD * 2.f, win.height + afterdav::shadow::BACKDROP_PAD * 2.f);
            layer->setPosition(CCPoint(-afterdav::shadow::BACKDROP_PAD, -afterdav::shadow::BACKDROP_PAD));
            fields->backdrop = layer;
        }
        if (!fields->backdrop->getParent()) {
            this->addChild(fields->backdrop, -10000);
        }
        if (!fields->applied) {
            fields->backgroundWas = m_background ? m_background->isVisible() : true;
            fields->middleWas = m_middleground ? m_middleground->isVisible() : true;
            this->sweepDecorations(true);
            fields->built = 0xFFFFFFFFu;
        }
        fields->applied = true;
        fields->used = program;
        this->walk(m_objectLayer, program, 0, false);
        this->walk(m_groundLayer, program, 0, false);
        this->walk(m_groundLayer2, program, 0, false);
        fields->objectKids = m_objectLayer ? m_objectLayer->getChildrenCount() : 0u;
        if (m_background) {
            m_background->setVisible(false);
        }
        if (m_middleground) {
            m_middleground->setVisible(false);
        }
    }

    void removeShadow() {
        auto* fields = m_fields.self();
        for (auto it = fields->saved.rbegin(); it != fields->saved.rend(); ++it) {
            auto* node = it->node.data();
            if (!node) {
                continue;
            }
            if (it->program) {
                node->setShaderProgram(it->program);
            }
            if (it->blendKnown) {
                if (auto* batch = typeinfo_cast<CCSpriteBatchNode*>(node)) {
                    batch->setBlendFunc(it->blend);
                }
                else if (auto* sprite = typeinfo_cast<CCSprite*>(node)) {
                    sprite->setBlendFunc(it->blend);
                }
            }
        }
        fields->saved.clear();
        fields->known.clear();
        if (fields->backdrop && fields->backdrop->getParent()) {
            fields->backdrop->removeFromParent();
        }
        this->restoreTrails();
        this->sweepDecorations(false);
        if (m_background) {
            m_background->setVisible(fields->backgroundWas);
        }
        if (m_middleground) {
            m_middleground->setVisible(fields->middleWas);
        }
        fields->applied = false;
        fields->used = nullptr;
        fields->entries.clear();
        fields->built = 0xFFFFFFFFu;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (afterdav::shadow::on()) {
            this->applyShadow();
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto* fields = m_fields.self();
        if (afterdav::shadow::on()) {
            auto* program = afterdav::shadow::program();
            bool const tick = (++fields->beat & afterdav::shadow::TICK_MASK) == 0u;
            if (!fields->applied || program != fields->used) {
                this->applyShadow();
            }
            else if (tick && m_objectLayer && m_objectLayer->getChildrenCount() != fields->objectKids) {
                this->applyShadow();
            }
            if (!fields->applied) {
                return;
            }
            if (m_background && m_background->isVisible()) {
                m_background->setVisible(false);
            }
            if (m_middleground && m_middleground->isVisible()) {
                m_middleground->setVisible(false);
            }
            this->shapeTrails();
            if (tick) {
                this->enforceLayout();
            }
        }
        else if (fields->applied) {
            this->removeShadow();
        }
    }
};
