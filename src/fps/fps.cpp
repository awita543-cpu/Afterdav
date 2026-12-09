#include "fps.hpp"

#include <Geode/modify/CCNode.hpp>
#include <Geode/modify/CCRenderTexture.hpp>
#include <Geode/cocos/misc_nodes/CCRenderTexture.h>
#include <Geode/cocos/platform/CCGL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>

using namespace geode::prelude;

namespace afterflow::fps {

namespace {

constexpr char const* KEY_RESOLUTION = "fps-resolution";
constexpr char const* KEY_FILTER = "fps-filter";
constexpr char const* KEY_MSAA = "fps-msaa";
constexpr int MSAA_SAMPLES = 4;
constexpr GLuint DEPTH_STENCIL_FORMAT = 0x88F0;
constexpr double RESUME_GAP_SECONDS = 0.25;
constexpr int MAX_FAULTS = 3;
constexpr unsigned CONFIG_INTERVAL = 20;
constexpr unsigned HEALTHY_FRAMES = 600;

char const* const QUAD_VERTEX =
    "attribute vec4 a_position;\n"
    "attribute vec2 a_texCoord;\n"
    "varying vec2 v_uv;\n"
    "void main() { gl_Position = vec4(a_position.xy, 0.0, 1.0); v_uv = a_texCoord; }\n";

char const* const QUAD_FRAGMENT =
    "#ifdef GL_ES\nprecision mediump float;\n#endif\n"
    "varying vec2 v_uv;\n"
    "uniform sampler2D u_texture;\n"
    "uniform float u_alpha;\n"
    "void main() { gl_FragColor = vec4(texture2D(u_texture, v_uv).rgb, u_alpha); }\n";

struct State {
    CCRenderTexture* target = nullptr;
    int width = 0;
    int height = 0;
    GLuint program = 0;
    GLint uniformTexture = -1;
    GLint uniformAlpha = -1;
    int smooth = -1;
    bool programFailed = false;
    CCNode* hidden = nullptr;
    bool drawing = false;
    GLint targetFbo = 0;
    bool msaaActive = false;
    bool msaaBroken = false;
    GLuint msaaFbo = 0;
    GLuint msaaColor = 0;
    GLuint msaaDepth = 0;
    int msaaWidth = 0;
    int msaaHeight = 0;
    int suspended = 0;
    GLint windowFbo = 0;
    GLint windowViewport[4] = { 0, 0, 0, 0 };
    bool windowKnown = false;
    float frameWidth = 0.f;
    float frameHeight = 0.f;
    bool verify = false;
    bool fresh = false;
    std::chrono::steady_clock::time_point drawStart;
    bool seenFrame = false;
    std::chrono::steady_clock::time_point lastBegin;
    unsigned int drawFrame = 0;
    Reporter reporter = nullptr;
    int faults = 0;
    bool disabled = false;
    unsigned healthyFrames = 0;
    std::string lastNote;
    bool configLoaded = false;
    unsigned configTick = 0;
    int percent = RESOLUTION_MAX;
    Filter filter = Filter::Blurry;
    bool msaaWanted = false;
};

State g;

void note(std::string const& text) {
    if (text == g.lastNote) {
        return;
    }
    g.lastNote = text;
    log::warn("fps: {}", text);
    if (g.reporter) {
        g.reporter("render: " + text);
    }
}

void disableRender(std::string const& reason) {
    if (g.disabled) {
        return;
    }
    g.disabled = true;
    note(reason + ", the game draws at full resolution until the fps settings change");
}

void fault(std::string const& reason) {
    ++g.faults;
    g.healthyFrames = 0;
    note(reason);
    if (g.faults >= MAX_FAULTS) {
        disableRender("render scaling stopped after repeated errors");
    }
}

void refreshConfig(bool force) {
    if (!force && g.configLoaded && (++g.configTick % CONFIG_INTERVAL) != 0) {
        return;
    }
    auto* mod = Mod::get();
    g.configLoaded = true;
    g.percent = std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_RESOLUTION)), RESOLUTION_MIN, RESOLUTION_MAX);
    auto const mode = mod->getSettingValue<std::string>(KEY_FILTER);
    g.filter = mode == "pixelated" ? Filter::Pixelated : (mode == "mixed" ? Filter::Mixed : Filter::Blurry);
#ifdef GEODE_IS_WINDOWS
    g.msaaWanted = mod->getSettingValue<bool>(KEY_MSAA);
#else
    g.msaaWanted = false;
#endif
}

GLuint compileShader(GLenum type, char const* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char message[1024] = {};
        glGetShaderInfoLog(shader, sizeof(message) - 1, nullptr, message);
        log::error("fps: shader failed to compile: {}", message);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool ensureProgram() {
    if (g.program && (!g.verify || glIsProgram(g.program))) {
        return true;
    }
    g.program = 0;
    g.uniformTexture = -1;
    g.uniformAlpha = -1;
    if (g.programFailed) {
        return false;
    }
    GLuint vs = compileShader(GL_VERTEX_SHADER, QUAD_VERTEX);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, QUAD_FRAGMENT);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        g.programFailed = true;
        disableRender("the scaling shader failed to compile");
        return false;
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
        char message[1024] = {};
        glGetProgramInfoLog(program, sizeof(message) - 1, nullptr, message);
        log::error("fps: program failed to link: {}", message);
        glDeleteProgram(program);
        g.programFailed = true;
        disableRender("the scaling shader failed to link");
        return false;
    }
    g.program = program;
    g.uniformTexture = glGetUniformLocation(program, "u_texture");
    g.uniformAlpha = glGetUniformLocation(program, "u_alpha");
    return true;
}

bool menuOpen(CCNode* scene, PlayLayer* playLayer) {
    if (auto* children = scene->getChildren()) {
        for (auto* child : CCArrayExt<CCNode*>(children)) {
            if (child && (typeinfo_cast<PauseLayer*>(child) || typeinfo_cast<EndLevelLayer*>(child))) {
                return true;
            }
        }
    }
    if (auto* children = playLayer->getChildren()) {
        for (auto* child : CCArrayExt<CCNode*>(children)) {
            if (child && typeinfo_cast<EndLevelLayer*>(child)) {
                return true;
            }
        }
    }
    return false;
}

bool gameplayActive(CCNode* scene) {
    auto* playLayer = PlayLayer::get();
    if (!playLayer || playLayer->getParent() != scene) {
        return false;
    }
    return !menuOpen(scene, playLayer);
}

bool keepTarget(CCNode* scene) {
    auto* playLayer = PlayLayer::get();
    return playLayer && !(playLayer->getParent() == scene && menuOpen(scene, playLayer));
}

bool targetAlive() {
    return g.target && g.target->getSprite() && g.target->getSprite()->getTexture()
        && glIsTexture(g.target->getSprite()->getTexture()->getName());
}

void captureWindow(CCEGLView* view, bool force) {
    auto const size = view->getFrameSize();
    bool const resized = size.width != g.frameWidth || size.height != g.frameHeight;
    GLint fbo = 0;
    GLint viewport[4] = { 0, 0, 0, 0 };
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] <= 0 || viewport[3] <= 0) {
        return;
    }
    if (g.windowKnown && !resized && !force && fbo != g.windowFbo) {
        return;
    }
    g.frameWidth = size.width;
    g.frameHeight = size.height;
    g.windowFbo = fbo;
    for (int index = 0; index < 4; ++index) {
        g.windowViewport[index] = viewport[index];
    }
    g.windowKnown = true;
}

void restoreWindow() {
    if (!g.windowKnown) {
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(g.windowFbo));
    if (auto* director = CCDirector::sharedDirector()) {
        director->setProjection(director->getProjection());
    }
    glViewport(g.windowViewport[0], g.windowViewport[1], g.windowViewport[2], g.windowViewport[3]);
}

void applyTargetViewport() {
    if (!g.target || !g.target->getSprite() || !g.target->getSprite()->getTexture()) {
        return;
    }
    auto const pixels = g.target->getSprite()->getTexture()->getContentSizeInPixels();
    glViewport(0, 0, static_cast<GLsizei>(pixels.width), static_cast<GLsizei>(pixels.height));
}

#ifdef GEODE_IS_WINDOWS

bool msaaCapable() {
    return glGenFramebuffers && glGenRenderbuffers && glRenderbufferStorageMultisample
        && glBlitFramebuffer && glFramebufferRenderbuffer && glCheckFramebufferStatus;
}

void releaseMsaa() {
    if (g.msaaFbo) glDeleteFramebuffers(1, &g.msaaFbo);
    if (g.msaaColor) glDeleteRenderbuffers(1, &g.msaaColor);
    if (g.msaaDepth) glDeleteRenderbuffers(1, &g.msaaDepth);
    g.msaaFbo = 0;
    g.msaaColor = 0;
    g.msaaDepth = 0;
    g.msaaWidth = 0;
    g.msaaHeight = 0;
}

bool ensureMsaa(int width, int height) {
    if (g.msaaFbo && g.msaaWidth == width && g.msaaHeight == height && (!g.verify || glIsFramebuffer(g.msaaFbo))) {
        return true;
    }
    releaseMsaa();
    GLint maxSamples = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    if (maxSamples < MSAA_SAMPLES) {
        g.msaaBroken = true;
        return false;
    }
    GLint previousFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFbo);
    glGenFramebuffers(1, &g.msaaFbo);
    glGenRenderbuffers(1, &g.msaaColor);
    glGenRenderbuffers(1, &g.msaaDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, g.msaaColor);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, MSAA_SAMPLES, GL_RGBA8, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, g.msaaDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, MSAA_SAMPLES, GL_DEPTH24_STENCIL8, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, g.msaaFbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, g.msaaColor);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g.msaaDepth);
    bool const complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFbo));
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    if (!complete) {
        note("the multisampled framebuffer is incomplete, msaa disabled");
        releaseMsaa();
        g.msaaBroken = true;
        return false;
    }
    g.msaaWidth = width;
    g.msaaHeight = height;
    return true;
}

#else

bool msaaCapable() { return false; }
void releaseMsaa() {}
bool ensureMsaa(int, int) { return false; }

#endif

void releaseTarget() {
    if (g.target) {
        g.target->release();
        g.target = nullptr;
    }
    g.width = 0;
    g.height = 0;
    g.smooth = -1;
    g.targetFbo = 0;
    g.fresh = false;
    releaseMsaa();
}

void abortPass() {
    g.drawing = false;
    if (g.target) {
        g.target->end();
    }
    if (g.hidden) {
        g.hidden->setVisible(true);
        g.hidden = nullptr;
    }
    g.smooth = -1;
    restoreWindow();
}

bool ensureTarget(CCDirector* director, CCEGLView* view, int percent) {
    CCSize frame = view->getFrameSize();
    if (frame.width < 1.f || frame.height < 1.f) {
        frame = director->getWinSizeInPixels();
    }
    float const contentScale = std::max(director->getContentScaleFactor(), 1.f);
    float const ratio = static_cast<float>(percent) / 100.f;
    int const pointsWidth = std::max(1, static_cast<int>(std::lround(frame.width * ratio / contentScale)));
    int const pointsHeight = std::max(1, static_cast<int>(std::lround(frame.height * ratio / contentScale)));

    if (g.target && (g.width != pointsWidth || g.height != pointsHeight || (g.verify && !targetAlive()))) {
        releaseTarget();
    }
    if (g.target) {
        return true;
    }
    auto const started = std::chrono::steady_clock::now();
    auto* created = CCRenderTexture::create(pointsWidth, pointsHeight, kCCTexture2DPixelFormat_RGBA8888, DEPTH_STENCIL_FORMAT);
    if (!created) {
        fault("the render target could not be created");
        return false;
    }
    created->retain();
    g.target = created;
    g.width = pointsWidth;
    g.height = pointsHeight;
    g.fresh = true;
    auto const elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    log::info("fps: render target {}x{} created in {:.1f} ms", pointsWidth, pointsHeight, elapsed);
    return true;
}

void forgetProgram() {
    g.program = 0;
    g.uniformTexture = -1;
    g.uniformAlpha = -1;
    g.programFailed = false;
    g.smooth = -1;
}

void drawTarget(float alpha, bool smooth) {
    auto* texture = g.target->getSprite()->getTexture();
    int const wantSmooth = smooth ? 1 : 0;
    if (g.smooth != wantSmooth) {
        if (smooth) {
            texture->setAntiAliasTexParameters();
        }
        else {
            texture->setAliasTexParameters();
        }
        g.smooth = wantSmooth;
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(g.program);
    ccGLUseProgram(g.program);
    glUniform1i(g.uniformTexture, 0);
    glUniform1f(g.uniformAlpha, alpha);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture->getName());
    ccGLBindTexture2D(texture->getName());
    if (alpha >= 1.f) {
        glBlendFunc(GL_ONE, GL_ZERO);
        ccGLBlendFunc(GL_ONE, GL_ZERO);
    }
    else {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        ccGLBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    ccGLEnableVertexAttribs(kCCVertexAttribFlag_Position | kCCVertexAttribFlag_TexCoords);
    GLfloat const quad[8] = { -1.f, -1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f };
    GLfloat const uvs[8] = { 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f };
    glVertexAttribPointer(kCCVertexAttrib_Position, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glVertexAttribPointer(kCCVertexAttrib_TexCoords, 2, GL_FLOAT, GL_FALSE, 0, uvs);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void teardown() {
    if (g.drawing) {
        abortPass();
    }
    if (g.target) {
        releaseTarget();
        restoreWindow();
    }
    g.seenFrame = false;
    g.verify = false;
}

}

int resolution() {
    int64_t const value = Mod::get()->getSettingValue<int64_t>(KEY_RESOLUTION);
    return std::clamp(static_cast<int>(value), RESOLUTION_MIN, RESOLUTION_MAX);
}

void setResolution(int percent) {
    Mod::get()->setSettingValue<int64_t>(KEY_RESOLUTION, std::clamp(percent, RESOLUTION_MIN, RESOLUTION_MAX));
    reset();
}

Filter filter() {
    auto const value = Mod::get()->getSettingValue<std::string>(KEY_FILTER);
    if (value == "pixelated") {
        return Filter::Pixelated;
    }
    if (value == "mixed") {
        return Filter::Mixed;
    }
    return Filter::Blurry;
}

char const* filterName(Filter value) {
    switch (value) {
        case Filter::Pixelated: return "pixelated";
        case Filter::Mixed: return "mixed";
        default: return "blurry";
    }
}

void setFilter(Filter value) {
    Mod::get()->setSettingValue<std::string>(KEY_FILTER, filterName(value));
    reset();
}

bool msaaSupported() {
#ifdef GEODE_IS_WINDOWS
    return !g.msaaBroken;
#else
    return false;
#endif
}

bool msaa() {
    return msaaSupported() && Mod::get()->getSettingValue<bool>(KEY_MSAA);
}

void setMsaa(bool enabled) {
    Mod::get()->setSettingValue<bool>(KEY_MSAA, enabled);
    reset();
}

void setReporter(Reporter reporter) {
    g.reporter = reporter;
}

void reset() {
    g.faults = 0;
    g.disabled = false;
    g.programFailed = false;
    g.healthyFrames = 0;
    g.lastNote.clear();
    g.configLoaded = false;
    refreshConfig(true);
}

void markStale() {
    g.verify = true;
    g.windowKnown = false;
    g.seenFrame = false;
}

void restoreViewport() {
    if (g.drawing) {
        applyTargetViewport();
    }
}

void suspend(bool enabled) {
    if (enabled) {
        ++g.suspended;
    }
    else if (g.suspended > 0) {
        --g.suspended;
    }
}

bool begin(CCNode* scene) {
    if (!scene || g.suspended > 0) {
        return false;
    }
    if (g.disabled) {
        if (g.drawing || g.target) {
            teardown();
        }
        return false;
    }
    auto* director = CCDirector::sharedDirector();
    if (!director) {
        return false;
    }
    auto const now = std::chrono::steady_clock::now();
    if (!gameplayActive(scene)) {
        if (g.drawing) {
            abortPass();
        }
        if (g.target && !keepTarget(scene)) {
            releaseTarget();
            restoreWindow();
        }
        g.seenFrame = false;
        return false;
    }
    if (g.drawing) {
        auto const frame = director->getTotalFrames();
        if (frame == g.drawFrame && std::chrono::duration<double>(now - g.drawStart).count() < RESUME_GAP_SECONDS * 2.0) {
            return false;
        }
        abortPass();
    }
    if (g.seenFrame) {
        double const gap = std::chrono::duration<double>(now - g.lastBegin).count();
        if (gap > RESUME_GAP_SECONDS) {
            g.smooth = -1;
            g.verify = true;
            g.windowKnown = false;
        }
    }
    g.seenFrame = true;
    g.lastBegin = now;
    refreshConfig(false);
    int const percent = g.percent;
    bool const wantMsaa = msaaSupported() && g.msaaWanted;
    if (percent >= RESOLUTION_MAX && !wantMsaa) {
        if (g.target) {
            releaseTarget();
            restoreWindow();
        }
        g.verify = false;
        return false;
    }
    auto* view = CCEGLView::get();
    if (!view) {
        return false;
    }
    auto const frameSize = view->getFrameSize();
    if (!g.windowKnown || frameSize.width != g.frameWidth || frameSize.height != g.frameHeight) {
        captureWindow(view, !g.windowKnown);
    }
    if (!g.windowKnown) {
        return false;
    }
    if (g.verify && g.target && !targetAlive()) {
        releaseTarget();
        forgetProgram();
    }
    if (!ensureProgram() || !ensureTarget(director, view, percent)) {
        g.verify = false;
        return false;
    }

    auto* texture = g.target->getSprite()->getTexture();
    g.msaaActive = wantMsaa && msaaCapable() && ensureMsaa(
        static_cast<int>(texture->getPixelsWide()),
        static_cast<int>(texture->getPixelsHigh())
    );

    g.target->beginWithClear(0.f, 0.f, 0.f, 1.f);
    if ((g.fresh || g.verify) && glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        g.target->end();
        releaseTarget();
        restoreWindow();
        g.verify = false;
        fault("the render target framebuffer is incomplete");
        return false;
    }
    director->setProjection(director->getProjection());
    applyTargetViewport();
    if (!g.targetFbo) {
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &g.targetFbo);
    }
    g.fresh = false;
    g.verify = false;
#ifdef GEODE_IS_WINDOWS
    if (g.msaaActive) {
        glBindFramebuffer(GL_FRAMEBUFFER, g.msaaFbo);
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    }
    else
#endif
    {
        glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    }

    g.hidden = scene->getChildByTag(OVERLAY_TAG);
    if (g.hidden && g.hidden->isVisible()) {
        g.hidden->setVisible(false);
    }
    else {
        g.hidden = nullptr;
    }
    g.drawing = true;
    g.drawStart = now;
    g.drawFrame = director->getTotalFrames();
    return true;
}

void release() {
    teardown();
}

void finish(CCNode* scene) {
    if (!g.drawing) {
        return;
    }
    g.drawing = false;
#ifdef GEODE_IS_WINDOWS
    if (g.msaaActive) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, g.msaaFbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(g.targetFbo));
        glBlitFramebuffer(0, 0, g.msaaWidth, g.msaaHeight, 0, 0, g.msaaWidth, g.msaaHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(g.targetFbo));
    }
#endif
    g.target->end();

    bool const full = g.percent >= RESOLUTION_MAX;
    switch (full ? Filter::Pixelated : g.filter) {
        case Filter::Pixelated:
            drawTarget(1.f, false);
            break;
        case Filter::Mixed:
            drawTarget(1.f, false);
            drawTarget(0.5f, true);
            break;
        default:
            drawTarget(1.f, true);
            break;
    }

    if (g.hidden) {
        g.hidden->setVisible(true);
        g.hidden->visit();
        g.hidden = nullptr;
    }
    if (g.faults > 0 && ++g.healthyFrames >= HEALTHY_FRAMES) {
        g.faults = 0;
        g.healthyFrames = 0;
        g.lastNote.clear();
    }
}

}

class $modify(FpsNode, CCNode) {
    void visit() {
        auto* director = CCDirector::sharedDirector();
        if (!director || static_cast<CCNode*>(this) != static_cast<CCNode*>(director->getRunningScene())) {
            CCNode::visit();
            return;
        }
        if (afterflow::fps::begin(this)) {
            CCNode::visit();
            afterflow::fps::finish(this);
            return;
        }
        CCNode::visit();
    }
};

class $modify(FpsRenderTexture, CCRenderTexture) {
    void end() {
        CCRenderTexture::end();
        afterflow::fps::restoreViewport();
    }
};
