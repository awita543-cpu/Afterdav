#include "shadow.hpp"

#include <Geode/Geode.hpp>
#include <Geode/cocos/platform/CCGL.h>
#include <Geode/modify/CCSprite.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/CCSpriteBatchNode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <cstdint>

using namespace geode::prelude;

namespace afterdav::shadow {

namespace {

constexpr char const* KEY = "shadow-mode";
constexpr uint32_t RELOAD_FRAMES = 12;
constexpr uint32_t PROGRAM_CHECK_FRAMES = 90;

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
    unsigned objectCount = 0;
    unsigned groundCount = 0;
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

bool under(CCNode* node, CCNode* root) {
    if (!node || !root) {
        return false;
    }
    int depth = 0;
    for (auto* parent = node->getParent(); parent && depth < 6; parent = parent->getParent(), ++depth) {
        if (parent == root) {
            return true;
        }
    }
    return false;
}

bool ownsObjectBatch(CCNode* node) {
    auto* layer = PlayLayer::get();
    return layer && node && (node->getParent() == layer->m_objectLayer || under(node, layer->m_objectLayer));
}

bool ownsGround(CCNode* node) {
    auto* layer = PlayLayer::get();
    if (!layer || !node) {
        return false;
    }
    return under(node, layer->m_groundLayer) || under(node, layer->m_groundLayer2);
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

bool ownsObjectBatchNode(CCNode* node) {
    return ownsObjectBatch(node);
}

bool ownsGroundNode(CCNode* node) {
    return ownsGround(node);
}

void countDraw(bool ground) {
    if (ground) {
        ++g.groundCount;
    }
    else {
        ++g.objectCount;
    }
}

unsigned objectDraws() {
    return g.objectCount;
}

unsigned groundDraws() {
    return g.groundCount;
}

void paint() {
    if (!on() || !PlayLayer::get()) {
        return;
    }
    GLint viewport[4] = { 0, 0, 0, 0 };
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] <= 0 || viewport[3] <= 0) {
        return;
    }
    GLboolean const scissorWas = glIsEnabled(GL_SCISSOR_TEST);
    GLint previousBox[4] = { 0, 0, 0, 0 };
    glGetIntegerv(GL_SCISSOR_BOX, previousBox);
    GLfloat previousColor[4] = { 0.f, 0.f, 0.f, 1.f };
    glGetFloatv(GL_COLOR_CLEAR_VALUE, previousColor);
    GLboolean previousMask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
    glGetBooleanv(GL_COLOR_WRITEMASK, previousMask);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glEnable(GL_SCISSOR_TEST);
    glScissor(viewport[0], viewport[1], viewport[2], viewport[3]);
    glClearColor(1.f, 1.f, 1.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glClearColor(previousColor[0], previousColor[1], previousColor[2], previousColor[3]);
    glColorMask(previousMask[0], previousMask[1], previousMask[2], previousMask[3]);
    if (scissorWas) {
        glScissor(previousBox[0], previousBox[1], previousBox[2], previousBox[3]);
    }
    else {
        glDisable(GL_SCISSOR_TEST);
    }
}

void invalidate() {
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
    g.program = nullptr;
    g.failed = false;
#endif
    g.verify = true;
}

}

class $modify(ShadowBatchNode, CCSpriteBatchNode) {
    void draw() {
        bool const ground = afterdav::shadow::on() && afterdav::shadow::ownsGroundNode(this);
        if (afterdav::shadow::on() && (ground || afterdav::shadow::ownsObjectBatchNode(this))) {
            if (auto* program = afterdav::shadow::program()) {
                afterdav::shadow::countDraw(ground);
                auto* previous = this->getShaderProgram();
                if (previous) {
                    previous->retain();
                }
                this->setShaderProgram(program);
                CCSpriteBatchNode::draw();
                this->setShaderProgram(previous);
                if (previous) {
                    previous->release();
                }
                return;
            }
        }
        CCSpriteBatchNode::draw();
    }
};

class $modify(ShadowSprite, CCSprite) {
    void draw() {
        if (afterdav::shadow::on() && afterdav::shadow::ownsGroundNode(this)) {
            if (auto* program = afterdav::shadow::program()) {
                afterdav::shadow::countDraw(true);
                auto* previous = this->getShaderProgram();
                if (previous) {
                    previous->retain();
                }
                this->setShaderProgram(program);
                CCSprite::draw();
                this->setShaderProgram(previous);
                if (previous) {
                    previous->release();
                }
                return;
            }
        }
        CCSprite::draw();
    }
};

class $modify(ShadowGameObject, GameObject) {
    void activateObject() {
        GameObject::activateObject();
        if (this->m_objectType == GameObjectType::Decoration && afterdav::shadow::on()) {
            this->setVisible(false);
        }
    }
};

class $modify(ShadowPlayLayer, PlayLayer) {
    void sweepDecorations(bool hide) {
        if (!m_objects) {
            return;
        }
        for (auto* object : CCArrayExt<GameObject*>(m_objects)) {
            if (object && object->m_objectType == GameObjectType::Decoration) {
                object->setVisible(!hide);
            }
        }
    }

    struct Fields {
        bool hidden = false;
        bool backgroundWas = true;
        bool middleWas = true;
        uint32_t shownFrames = 0;
        unsigned baseObjects = 0;
        unsigned baseGround = 0;
        bool reported = false;
    };

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto* fields = m_fields.self();
        bool const active = afterdav::shadow::on();
        if (active) {
            if (fields->shownFrames == 0) {
                fields->baseObjects = afterdav::shadow::objectDraws();
                fields->baseGround = afterdav::shadow::groundDraws();
                fields->reported = false;
            }
            if (!fields->reported && ++fields->shownFrames >= 180u) {
                fields->reported = true;
                unsigned const objects = afterdav::shadow::objectDraws() - fields->baseObjects;
                unsigned const ground = afterdav::shadow::groundDraws() - fields->baseGround;
                if (ground == 0) {
                    log::warn("shadow ({}): the ground was not drawn through the black shader (objects {}). the ground keeps its normal color on this device", GEODE_PLATFORM_NAME, objects);
                }
                else {
                    log::info("shadow ({}): black shader reached objects {} and ground {}", GEODE_PLATFORM_NAME, objects, ground);
                }
            }
            if (!fields->hidden) {
                fields->backgroundWas = m_background ? m_background->isVisible() : true;
                fields->middleWas = m_middleground ? m_middleground->isVisible() : true;
                fields->hidden = true;
                this->sweepDecorations(true);
            }
            if (m_background && m_background->isVisible()) {
                m_background->setVisible(false);
            }
            if (m_middleground && m_middleground->isVisible()) {
                m_middleground->setVisible(false);
            }
        }
        else if (fields->hidden) {
            fields->hidden = false;
            fields->shownFrames = 0;
            this->sweepDecorations(false);
            if (m_background) {
                m_background->setVisible(fields->backgroundWas);
            }
            if (m_middleground) {
                m_middleground->setVisible(fields->middleWas);
            }
        }
    }
};
