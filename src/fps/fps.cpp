#include "fps.hpp"

#include "turbo/turbo.hpp"
#include "lift.hpp"
#include "turbo/phone.hpp"
#include "bismuth/bismuth.hpp"
#include "shadow/shadow.hpp"

#include <Geode/modify/CCNode.hpp>
#include <Geode/modify/CCRenderTexture.hpp>
#include <Geode/cocos/misc_nodes/CCRenderTexture.h>
#include <Geode/cocos/platform/CCGL.h>
#if defined(GEODE_IS_ANDROID)
#include <EGL/egl.h>
#include <cstring>
#endif
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace afterdav::fps {

namespace {

constexpr char const* KEY_RESOLUTION = "fps-resolution";
constexpr char const* KEY_FILTER = "fps-filter";
constexpr char const* KEY_MSAA = "fps-msaa";
constexpr char const* KEY_EXTRAP = "fps-extrap";
constexpr char const* KEY_EXTRAP_RATIO = "fps-extrap-ratio";
constexpr char const* KEY_EXTRAP_AUTO = "fps-extrap-auto";
constexpr char const* KEY_DYNAMIC = "fps-dynres";
constexpr char const* KEY_DYNAMIC_FLOOR = "fps-dynres-floor";
constexpr int DYNAMIC_STEP = 5;
constexpr int DYNAMIC_DROP_STEP = 10;
constexpr int DYNAMIC_COOLDOWN = 12;
constexpr int DYNAMIC_DROP_FRAMES = 3;
constexpr int DYNAMIC_CALM_MIN = 120;
constexpr int DYNAMIC_CALM_MAX = 2400;
constexpr int DYNAMIC_PIN_FRAMES = 300;
constexpr int DYNAMIC_HOLD_FRAMES = 1800;
constexpr float EXTRAP_MAX_SHIFT = 0.15f;
constexpr float EXTRAP_MAX_PLAYER_JUMP = 20.f;
constexpr float PLAYER_PATCH_MIN = 22.f;
constexpr float PLAYER_PATCH_MAX = 46.f;
constexpr int MSAA_SAMPLES = 4;
constexpr GLuint DEPTH_STENCIL_FORMAT = 0x88F0;
constexpr double RESUME_GAP_SECONDS = 0.25;
constexpr int MAX_FAULTS = 3;
constexpr size_t POOL_LIMIT = 2;
constexpr float CAMERA_STEADY = 0.003f;
constexpr float HUD_PAD = 2.f;
constexpr float HUD_MAX_AREA = 0.35f;
constexpr int HUD_MAX = 4;
constexpr int ADAPT_INTERVAL = 12;
constexpr double SAMPLE_CEILING = 0.5;
constexpr unsigned CONFIG_INTERVAL = 20;
constexpr unsigned HEALTHY_FRAMES = 600;
constexpr int SETTLE_FRAMES = 20;
constexpr int AUTO_INTERVAL = 6;
constexpr int FUTILE_LIMIT = 90;
constexpr int FUTILE_PAUSE = 600;
constexpr int FORCED_LIMIT = 90;
constexpr int FORCED_PAUSE = 90;
constexpr int FORCED_PROBE = 8;
constexpr double FUTILE_RATIO = 0.8;
constexpr int VIEWPORT_REFRESH = 30;
constexpr int SCISSOR_REFRESH = 30;

char const* const QUAD_VERTEX =
    "attribute vec4 a_position;\n"
    "attribute vec2 a_texCoord;\n"
    "varying vec2 v_uv;\n"
    "void main() { gl_Position = vec4(a_position.xy, 0.0, 1.0); v_uv = a_texCoord; }\n";

char const* const QUAD_FRAGMENT =
    "#ifdef GL_ES\n"
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
    "#endif\n"
    "varying vec2 v_uv;\n"
    "uniform sampler2D u_texture;\n"
    "uniform float u_alpha;\n"
    "uniform vec2 u_scale;\n"
    "uniform vec2 u_shift;\n"
    "uniform vec4 u_bounds;\n"
    "uniform vec4 u_box;\n"
    "uniform float u_feather;\n"
    "void main() {\n"
    "    vec2 uv = clamp(v_uv + u_shift, 0.0, 1.0) * u_scale;\n"
    "    uv = clamp(uv, u_bounds.xy, u_bounds.zw);\n"
    "    float mask = 1.0;\n"
    "    if (u_feather > 0.0) {\n"
    "        vec2 edge = min(gl_FragCoord.xy - u_box.xy, u_box.zw - gl_FragCoord.xy);\n"
    "        mask = clamp(min(edge.x, edge.y) / u_feather, 0.0, 1.0);\n"
    "        mask = mask * mask * (3.0 - 2.0 * mask);\n"
    "    }\n"
    "    gl_FragColor = vec4(texture2D(u_texture, uv).rgb, u_alpha * mask);\n"
    "}\n";

struct Pooled {
    CCRenderTexture* texture = nullptr;
    int width = 0;
    int height = 0;
    bool light = false;
    GLint fbo = 0;
};

struct State {
    CCRenderTexture* target = nullptr;
    std::vector<Pooled> pool;
    float hudBox[HUD_MAX][4] = {};
    int hudCount = 0;
    float camScaleX = 1.f;
    float camScaleY = 1.f;
    float camRotation = 0.f;
    double extraCost = 0.0;
    bool extraSeen = false;
    int adaptive = 2;
    int adaptTick = 0;
    int width = 0;
    int height = 0;
    bool light = false;
    bool lightBroken = false;
    GLuint program = 0;
    GLint uniformTexture = -1;
    GLint uniformAlpha = -1;
    GLint uniformScale = -1;
    GLint uniformShift = -1;
    GLint uniformBounds = -1;
    GLint uniformBox = -1;
    GLint uniformFeather = -1;
    int smooth = -1;
    bool programFailed = false;
    CCNode* hidden = nullptr;
    CCNode* hiddenUi = nullptr;
    bool uiSplit = false;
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
    GLint goodFbo = 0;
    GLint goodViewport[4] = { 0, 0, 0, 0 };
    float goodFrameWidth = 0.f;
    float goodFrameHeight = 0.f;
    bool goodKnown = false;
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

    bool extrapWanted = false;
    int extrapRatio = 2;
    bool extrapAuto = true;
    bool autoRatio = false;
    int autoTick = 0;
    bool haveFrame = false;
    int extrapRun = 0;
    bool camKnown = false;
    CCPoint camAtFrame = CCPoint(0.f, 0.f);
    CCPoint playerAt[2] = { CCPoint(0.f, 0.f), CCPoint(0.f, 0.f) };
    bool playerValid[2] = { false, false };
    bool playerFlip[2] = { false, false };
    bool playerSpider[2] = { false, false };
    float playerRadius[2] = { 30.f, 30.f };
    int playerMode[2] = { 0, 0 };
    float playerScale[2] = { 1.f, 1.f };
    int settle = 0;
    int futile = 0;
    int pauseExtrap = 0;
    int forced = 0;
    unsigned sceneKids = 0;
    float share = 0.f;
    bool boost = false;
    GLint vp[4] = { 0, 0, 0, 0 };
    int vpAge = 0;
    bool scissorKnown = false;
    GLboolean scissorOn = GL_FALSE;
    GLint scissorBox[4] = { 0, 0, 0, 0 };
    int scissorAge = 0;

    bool dynWanted = false;
    int dynFloor = 50;
    int dynPercent = RESOLUTION_MAX;
    int dynPressure = 0;
    int dynCalm = 0;
    int dynCalmNeeded = DYNAMIC_CALM_MIN;
    int dynCooldown = 0;
    int dynSinceRaise = 0;
    int dynPinned = 0;
    int dynHold = 0;
    bool dynSlow = false;

    int viewW = 0;
    int viewH = 0;
    float texW = 1.f;
    float texH = 1.f;
    float frameU = 1.f;
    float frameV = 1.f;

    bool tickSeen = false;
    bool lastReal = true;
    std::chrono::steady_clock::time_point lastTick;
};

State g;

struct UniformState {
    GLuint program = 0;
    bool fresh = true;
    float alpha = -1.f;
    float scaleU = -1.f;
    float scaleV = -1.f;
    float texW = -1.f;
    float texH = -1.f;
    float shiftU = 1e9f;
    float shiftV = 1e9f;
    float feather = -1.f;
    float box[4] = { 1e9f, 1e9f, 1e9f, 1e9f };
};

UniformState g_uniforms;

struct PassState {
    bool active = false;
    bool blendOff = false;
    bool warm = false;
    GLuint texture = 0;
    int blend = -1;
    GLuint program = 0;
};

PassState g_pass;

void endPass() {
    if (g_pass.blendOff) {
        glEnable(GL_BLEND);
        g_pass.blendOff = false;
    }
    g_pass.active = false;
    g_pass.warm = false;
    g_pass.texture = 0;
    g_pass.blend = -1;
    g_pass.program = 0;
}

float maxShift() {
    return g.boost ? 0.3f : EXTRAP_MAX_SHIFT;
}

float maxPlayerJump() {
    return g.boost ? 48.f : EXTRAP_MAX_PLAYER_JUMP;
}

int settleFrames() {
    return g.boost ? 6 : SETTLE_FRAMES;
}

double futileRatio() {
    return g.boost ? 0.95 : FUTILE_RATIO;
}

int futileLimit() {
    return g.boost ? 240 : FUTILE_LIMIT;
}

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
    auto* clock = CCDirector::sharedDirector();
    unsigned const frame = clock ? clock->getTotalFrames() : 0u;
    if (!force && g.configLoaded && frame - g.configTick < CONFIG_INTERVAL) {
        return;
    }
    g.configTick = frame;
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
    g.extrapWanted = mod->hasSetting(KEY_EXTRAP) && mod->getSettingValue<bool>(KEY_EXTRAP);
    g.extrapRatio = mod->hasSetting(KEY_EXTRAP_RATIO)
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_EXTRAP_RATIO)), EXTRAP_RATIO_MIN, EXTRAP_RATIO_MAX)
        : 2;
    g.extrapAuto = !mod->hasSetting(KEY_EXTRAP_AUTO) || mod->getSettingValue<bool>(KEY_EXTRAP_AUTO);
    g.dynWanted = mod->hasSetting(KEY_DYNAMIC) && mod->getSettingValue<bool>(KEY_DYNAMIC);
    g.dynFloor = mod->hasSetting(KEY_DYNAMIC_FLOOR)
        ? std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_DYNAMIC_FLOOR)), DYNAMIC_FLOOR_MIN, DYNAMIC_FLOOR_MAX)
        : 50;
    g.autoRatio = false;
    g.boost = false;
    if (afterdav::bismuth::cachedDivideActive()) {
        g.boost = true;
        g.autoRatio = afterdav::bismuth::mobileAutoActive();
        g.extrapWanted = true;
        g.extrapRatio = std::clamp(afterdav::bismuth::effectiveRatio(), afterdav::bismuth::RATIO_MIN, afterdav::bismuth::RATIO_MAX);
        g.extrapAuto = afterdav::bismuth::smartActive();
    }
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
    g.uniformScale = -1;
    g.uniformShift = -1;
    g.uniformBounds = -1;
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
    g_uniforms = UniformState{};
    g.uniformTexture = glGetUniformLocation(program, "u_texture");
    g.uniformAlpha = glGetUniformLocation(program, "u_alpha");
    g.uniformScale = glGetUniformLocation(program, "u_scale");
    g.uniformShift = glGetUniformLocation(program, "u_shift");
    g.uniformBounds = glGetUniformLocation(program, "u_bounds");
    g.uniformBox = glGetUniformLocation(program, "u_box");
    g.uniformFeather = glGetUniformLocation(program, "u_feather");
    return true;
}

bool menuOpenScan(CCNode* scene, PlayLayer* playLayer) {
    if (auto* children = scene->getChildren()) {
        for (auto* child : CCArrayExt<CCNode*>(children)) {
            if (child && (typeinfo_cast<PauseLayer*>(child) || typeinfo_cast<EndLevelLayer*>(child)
                || (typeinfo_cast<FLAlertLayer*>(child) && child->isVisible()))) {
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

bool menuOpen(CCNode* scene, PlayLayer* playLayer) {
    constexpr unsigned MENU_SCAN_FRAMES = 4;
    static CCNode* cachedScene = nullptr;
    static PlayLayer* cachedLayer = nullptr;
    static unsigned cachedSceneKids = 0;
    static unsigned cachedLayerKids = 0;
    static unsigned cachedFrame = 0;
    static bool cachedResult = false;
    auto* director = CCDirector::sharedDirector();
    unsigned const frame = director ? static_cast<unsigned>(director->getTotalFrames()) : 0u;
    unsigned const sceneKids = scene->getChildrenCount();
    unsigned const layerKids = playLayer->getChildrenCount();
    if (cachedScene == scene && cachedLayer == playLayer && cachedSceneKids == sceneKids && cachedLayerKids == layerKids
        && frame - cachedFrame < MENU_SCAN_FRAMES) {
        return cachedResult;
    }
    cachedScene = scene;
    cachedLayer = playLayer;
    cachedSceneKids = sceneKids;
    cachedLayerKids = layerKids;
    cachedFrame = frame;
    cachedResult = menuOpenScan(scene, playLayer);
    return cachedResult;
}

bool gameplayActive(CCNode* scene) {
    auto* playLayer = PlayLayer::get();
    if (!playLayer || playLayer->getParent() != scene) {
        return false;
    }
    return !menuOpen(scene, playLayer);
}

bool keepTarget(CCNode*) {
    return PlayLayer::get() != nullptr;
}

bool targetAlive() {
    return g.target && g.target->getSprite() && g.target->getSprite()->getTexture()
        && glIsTexture(g.target->getSprite()->getTexture()->getName());
}

bool viewportPlausible(GLint const* viewport, CCSize const& size) {
    if (viewport[2] <= 0 || viewport[3] <= 0) {
        return false;
    }
    if (g.viewW > 0 && g.viewH > 0 && viewport[2] == g.viewW && viewport[3] == g.viewH
        && (static_cast<float>(g.viewW) < size.width - 2.f || static_cast<float>(g.viewH) < size.height - 2.f)) {
        return false;
    }
#if !defined(GEODE_IS_IOS)
    if (static_cast<float>(viewport[2]) > size.width + 2.f || static_cast<float>(viewport[3]) > size.height + 2.f) {
        return false;
    }
#endif
    return static_cast<float>(viewport[2]) * static_cast<float>(viewport[3]) >= size.width * size.height * 0.25f;
}

void captureWindow(CCEGLView* view, bool force) {
    auto const size = view->getFrameSize();
    bool const resized = size.width != g.frameWidth || size.height != g.frameHeight;
    GLint fbo = 0;
    GLint viewport[4] = { 0, 0, 0, 0 };
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (g.windowKnown && !resized && !force && fbo != g.windowFbo) {
        return;
    }
    bool const sameFrame = g.goodKnown && g.goodFrameWidth == size.width && g.goodFrameHeight == size.height;
    if (viewportPlausible(viewport, size)) {
        g.goodKnown = true;
        g.goodFrameWidth = size.width;
        g.goodFrameHeight = size.height;
        g.goodFbo = fbo;
        for (int index = 0; index < 4; ++index) {
            g.goodViewport[index] = viewport[index];
        }
    }
    else if (sameFrame) {
        fbo = g.goodFbo;
        for (int index = 0; index < 4; ++index) {
            viewport[index] = g.goodViewport[index];
        }
    }
    else if (size.width >= 1.f && size.height >= 1.f) {
        if (g.targetFbo != 0 && fbo == g.targetFbo) {
            fbo = 0;
        }
        viewport[0] = 0;
        viewport[1] = 0;
        viewport[2] = static_cast<GLint>(std::lround(size.width));
        viewport[3] = static_cast<GLint>(std::lround(size.height));
    }
    else {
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
    g.viewW = std::max(1, static_cast<int>(std::lround(pixels.width)));
    g.viewH = std::max(1, static_cast<int>(std::lround(pixels.height)));
    glViewport(0, 0, static_cast<GLsizei>(g.viewW), static_cast<GLsizei>(g.viewH));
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

void discardDepth() {
#if defined(GEODE_IS_ANDROID)
    using Discard = void (*)(GLenum, GLsizei, GLenum const*);
    static Discard discard = nullptr;
    static bool searched = false;
    if (!searched) {
        searched = true;
        auto const* list = reinterpret_cast<char const*>(glGetString(GL_EXTENSIONS));
        if (list && std::strstr(list, "GL_EXT_discard_framebuffer")) {
            discard = reinterpret_cast<Discard>(eglGetProcAddress("glDiscardFramebufferEXT"));
        }
    }
    if (discard) {
        GLenum const parts[2] = { GL_DEPTH_ATTACHMENT, GL_STENCIL_ATTACHMENT };
        discard(GL_FRAMEBUFFER, 2, parts);
    }
#endif
}

void dropPool() {
    for (auto& slot : g.pool) {
        if (slot.texture) {
            slot.texture->release();
        }
    }
    g.pool.clear();
}

void parkTarget() {
    if (!g.target) {
        return;
    }
    g.pool.push_back(Pooled{ g.target, g.width, g.height, g.light, g.targetFbo });
    if (g.pool.size() > POOL_LIMIT) {
        g.pool.front().texture->release();
        if (g.pool.size() > 1u) {
            g.pool.front() = g.pool.back();
        }
        g.pool.pop_back();
    }
    g.target = nullptr;
    g.width = 0;
    g.height = 0;
    g.targetFbo = 0;
    g.smooth = -1;
    g.fresh = false;
    g.haveFrame = false;
    g.extrapRun = 0;
}

bool adoptPooled(int width, int height, bool light) {
    for (auto it = g.pool.begin(); it != g.pool.end(); ++it) {
        if (it->width != width || it->height != height || it->light != light) {
            continue;
        }
        Pooled const slot = *it;
        if (it + 1 != g.pool.end()) {
            *it = g.pool.back();
        }
        g.pool.pop_back();
        auto* sprite = slot.texture->getSprite();
        auto* texture = sprite ? sprite->getTexture() : nullptr;
        if (!texture || !glIsTexture(texture->getName())) {
            return false;
        }
        g.target = slot.texture;
        g.width = slot.width;
        g.height = slot.height;
        g.light = slot.light;
        g.targetFbo = slot.fbo;
        g.smooth = -1;
        g.fresh = false;
        g.haveFrame = false;
        g.extrapRun = 0;
        return true;
    }
    return false;
}

void releaseTarget() {
    endPass();
    if (g.target) {
        g.target->release();
        g.target = nullptr;
    }
    dropPool();
    g.width = 0;
    g.height = 0;
    g.smooth = -1;
    g.targetFbo = 0;
    g.fresh = false;
    g.haveFrame = false;
    g.extrapRun = 0;
    releaseMsaa();
}

void abortPass() {
    endPass();
    g.drawing = false;
    g.haveFrame = false;
    if (g.target) {
        g.target->end();
    }
    if (g.hidden) {
        g.hidden->setVisible(true);
        g.hidden = nullptr;
    }
    if (g.hiddenUi) {
        g.hiddenUi->setVisible(true);
        g.hiddenUi = nullptr;
    }
    g.smooth = -1;
    restoreWindow();
}

bool ensureTarget(CCDirector* director, CCEGLView* view, int percent, bool light) {
    light = light && !g.lightBroken;
    CCSize frame = view->getFrameSize();
    if (frame.width < 1.f || frame.height < 1.f) {
        frame = director->getWinSizeInPixels();
    }
    if (g.windowKnown && g.windowViewport[2] > 0 && g.windowViewport[3] > 0) {
        frame = CCSize(static_cast<float>(g.windowViewport[2]), static_cast<float>(g.windowViewport[3]));
    }
    float const contentScale = std::max(director->getContentScaleFactor(), 1.f);
    float const ratio = static_cast<float>(std::clamp(percent, RESOLUTION_MIN, RESOLUTION_MAX)) / 100.f;
    int pointsWidth = std::max(1, static_cast<int>(std::lround(frame.width * ratio / contentScale)));
    int pointsHeight = std::max(1, static_cast<int>(std::lround(frame.height * ratio / contentScale)));
    static GLint maxTextureSize = 0;
    static bool maxTextureSizeRead = false;
    if (!maxTextureSizeRead) {
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
        maxTextureSizeRead = true;
    }
    if (maxTextureSize > 0) {
        int const maxPoints = std::max(1, static_cast<int>(std::floor(static_cast<float>(maxTextureSize) / contentScale)));
        if (pointsWidth > maxPoints || pointsHeight > maxPoints) {
            float const fit = std::min(static_cast<float>(maxPoints) / pointsWidth, static_cast<float>(maxPoints) / pointsHeight);
            pointsWidth = std::max(1, static_cast<int>(std::floor(pointsWidth * fit)));
            pointsHeight = std::max(1, static_cast<int>(std::floor(pointsHeight * fit)));
        }
    }

    bool const dead = g.target && g.verify && !targetAlive();
    if (g.target && (dead || g.width != pointsWidth || g.height != pointsHeight || g.light != light)) {
        if (dead) {
            releaseTarget();
        }
        else {
            parkTarget();
        }
    }
    if (g.target) {
        return true;
    }
    if (adoptPooled(pointsWidth, pointsHeight, light)) {
        return true;
    }
    auto const started = std::chrono::steady_clock::now();
    auto* created = CCRenderTexture::create(pointsWidth, pointsHeight,
        light ? kCCTexture2DPixelFormat_RGB565 : kCCTexture2DPixelFormat_RGBA8888, DEPTH_STENCIL_FORMAT);
    if (!created && light) {
        light = false;
        g.lightBroken = true;
        created = CCRenderTexture::create(pointsWidth, pointsHeight, kCCTexture2DPixelFormat_RGBA8888, DEPTH_STENCIL_FORMAT);
    }
    if (!created) {
        fault("the render target could not be created");
        return false;
    }
    created->retain();
    g.target = created;
    g.width = pointsWidth;
    g.height = pointsHeight;
    g.light = light;
    g.fresh = true;
    auto const elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    log::debug("fps: render target {}x{} at {}% created in {:.1f} ms", pointsWidth, pointsHeight, percent, elapsed);
    return true;
}

void forgetProgram() {
    g_uniforms = UniformState{};
    g.program = 0;
    g.uniformTexture = -1;
    g.uniformAlpha = -1;
    g.uniformScale = -1;
    g.uniformShift = -1;
    g.uniformBounds = -1;
    g.uniformBox = -1;
    g.uniformFeather = -1;
    g.programFailed = false;
    g.smooth = -1;
}

void drawTarget(float alpha, bool smooth, float shiftU = 0.f, float shiftV = 0.f, float feather = 0.f, float const* box = nullptr) {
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
    bool const warm = g_pass.active && g_pass.warm && g_pass.program == g.program;
    if (!warm) {
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glUseProgram(g.program);
        ccGLUseProgram(g.program);
        g_pass.program = g.program;
    }
    UniformState& u = g_uniforms;
    if (u.program != g.program) {
        u = UniformState{};
        u.program = g.program;
    }
    if (u.fresh) {
        glUniform1i(g.uniformTexture, 0);
        u.fresh = false;
    }
    if (u.alpha != alpha) {
        glUniform1f(g.uniformAlpha, alpha);
        u.alpha = alpha;
    }
    if (u.scaleU != g.frameU || u.scaleV != g.frameV || u.texW != g.texW || u.texH != g.texH) {
        glUniform2f(g.uniformScale, g.frameU, g.frameV);
        glUniform4f(g.uniformBounds,
            0.5f / g.texW, 0.5f / g.texH,
            std::max(0.5f / g.texW, g.frameU - 0.5f / g.texW), std::max(0.5f / g.texH, g.frameV - 0.5f / g.texH));
        u.scaleU = g.frameU;
        u.scaleV = g.frameV;
        u.texW = g.texW;
        u.texH = g.texH;
    }
    if (u.shiftU != shiftU || u.shiftV != shiftV) {
        glUniform2f(g.uniformShift, shiftU, shiftV);
        u.shiftU = shiftU;
        u.shiftV = shiftV;
    }
    float const featherValue = box ? feather : 0.f;
    if (u.feather != featherValue) {
        glUniform1f(g.uniformFeather, featherValue);
        u.feather = featherValue;
    }
    float const boxValue[4] = { box ? box[0] : 0.f, box ? box[1] : 0.f, box ? box[2] : 0.f, box ? box[3] : 0.f };
    if (u.box[0] != boxValue[0] || u.box[1] != boxValue[1] || u.box[2] != boxValue[2] || u.box[3] != boxValue[3]) {
        glUniform4f(g.uniformBox, boxValue[0], boxValue[1], boxValue[2], boxValue[3]);
        for (int index = 0; index < 4; ++index) {
            u.box[index] = boxValue[index];
        }
    }
    GLuint const name = texture->getName();
    if (!warm || g_pass.texture != name) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, name);
        ccGLBindTexture2D(name);
        g_pass.texture = name;
    }
    int const blend = (alpha >= 1.f && !(box && feather > 0.f)) ? 0 : 1;
    if (!warm || g_pass.blend != blend) {
        if (blend == 0) {
            glBlendFunc(GL_ONE, GL_ZERO);
            ccGLBlendFunc(GL_ONE, GL_ZERO);
            if (g_pass.active && !g_pass.blendOff) {
                glDisable(GL_BLEND);
                g_pass.blendOff = true;
            }
        }
        else {
            if (g_pass.blendOff) {
                glEnable(GL_BLEND);
                g_pass.blendOff = false;
            }
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            ccGLBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        g_pass.blend = blend;
    }
    static constexpr GLfloat quad[8] = { -1.f, -1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f };
    static constexpr GLfloat uvs[8] = { 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 1.f, 1.f };
    if (!warm) {
        ccGLEnableVertexAttribs(kCCVertexAttribFlag_Position | kCCVertexAttribFlag_TexCoords);
        glVertexAttribPointer(kCCVertexAttrib_Position, 2, GL_FLOAT, GL_FALSE, 0, quad);
        glVertexAttribPointer(kCCVertexAttrib_TexCoords, 2, GL_FLOAT, GL_FALSE, 0, uvs);
    }
    g_pass.warm = g_pass.active;
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

bool cameraOrigin(CCPoint& out) {
    auto* layer = PlayLayer::get();
    if (!layer || !layer->m_objectLayer || !layer->m_objectLayer->getParent()) {
        return false;
    }
    out = layer->m_objectLayer->convertToWorldSpace(CCPointZero);
    return std::isfinite(out.x) && std::isfinite(out.y);
}

bool playerPoint(int slot, CCPoint& out) {
    auto* layer = PlayLayer::get();
    if (!layer) {
        return false;
    }
    PlayerObject* const player = slot == 0 ? layer->m_player1 : layer->m_player2;
    if (!player || !player->getParent() || !player->isVisible()) {
        return false;
    }
    out = player->getParent()->convertToWorldSpace(player->getPosition());
    return std::isfinite(out.x) && std::isfinite(out.y);
}

void playerTraits(int slot, bool& flip, bool& spider, float& radius, int& mode, float& scale, bool withRadius = true) {
    flip = false;
    spider = false;
    radius = 30.f;
    mode = 0;
    scale = 1.f;
    auto* layer = PlayLayer::get();
    if (!layer) {
        return;
    }
    PlayerObject* const player = slot == 0 ? layer->m_player1 : layer->m_player2;
    if (!player) {
        return;
    }
    flip = player->m_isUpsideDown;
    spider = player->m_isSpider;
    mode = (player->m_isShip ? 1 : 0) | (player->m_isBird ? 2 : 0) | (player->m_isBall ? 4 : 0)
        | (player->m_isDart ? 8 : 0) | (player->m_isRobot ? 16 : 0) | (player->m_isSpider ? 32 : 0)
        | (player->m_isSwing ? 64 : 0);
    scale = player->getScale();
    if (!withRadius) {
        return;
    }
    CCSize const size = player->getScaledContentSize();
    float const body = std::max(size.width, size.height);
    if (std::isfinite(body) && body > 0.f) {
        radius = std::clamp(body * 0.75f + 6.f, PLAYER_PATCH_MIN, PLAYER_PATCH_MAX);
    }
}

void captureCamera() {
    auto* layer = PlayLayer::get();
    if (!layer || !layer->m_objectLayer) {
        return;
    }
    g.camScaleX = layer->m_objectLayer->getScaleX();
    g.camScaleY = layer->m_objectLayer->getScaleY();
    g.camRotation = layer->m_objectLayer->getRotation();
}

bool cameraSteady() {
    auto* layer = PlayLayer::get();
    if (!layer || !layer->m_objectLayer) {
        return false;
    }
    return std::abs(layer->m_objectLayer->getScaleX() - g.camScaleX) < CAMERA_STEADY
        && std::abs(layer->m_objectLayer->getScaleY() - g.camScaleY) < CAMERA_STEADY
        && std::abs(layer->m_objectLayer->getRotation() - g.camRotation) < 0.05f;
}

template <class Layer>
int hudNodes(Layer* layer, CCNode** out) {
    int count = 0;
    if constexpr (requires { static_cast<CCNode*>(layer->m_progressBar); }) {
        if (auto* node = static_cast<CCNode*>(layer->m_progressBar)) {
            out[count++] = node;
        }
    }
    if constexpr (requires { static_cast<CCNode*>(layer->m_percentageLabel); }) {
        if (auto* node = static_cast<CCNode*>(layer->m_percentageLabel)) {
            out[count++] = node;
        }
    }
    return count;
}

void growBox(CCNode* node, float* box, bool& have, int depth) {
    if (!node || !node->isVisible() || depth > 3) {
        return;
    }
    CCSize const size = node->getContentSize();
    if (size.width > 0.f && size.height > 0.f) {
        CCPoint const corners[4] = {
            node->convertToWorldSpace(CCPointZero),
            node->convertToWorldSpace(CCPoint(size.width, 0.f)),
            node->convertToWorldSpace(CCPoint(0.f, size.height)),
            node->convertToWorldSpace(CCPoint(size.width, size.height)),
        };
        for (auto const& corner : corners) {
            if (!std::isfinite(corner.x) || !std::isfinite(corner.y)) {
                return;
            }
            box[0] = std::min(box[0], corner.x);
            box[1] = std::min(box[1], corner.y);
            box[2] = std::max(box[2], corner.x);
            box[3] = std::max(box[3], corner.y);
            have = true;
        }
    }
    if (auto* children = node->getChildren()) {
        for (auto* child : CCArrayExt<CCNode*>(children)) {
            growBox(child, box, have, depth + 1);
        }
    }
}

void captureHud(CCSize const& win) {
    g.hudCount = 0;
    auto* layer = PlayLayer::get();
    if (!layer || win.width < 1.f || win.height < 1.f) {
        return;
    }
    CCNode* nodes[HUD_MAX] = {};
    int const found = hudNodes(layer, nodes);
    for (int index = 0; index < found && g.hudCount < HUD_MAX; ++index) {
        float box[4] = { 1e9f, 1e9f, -1e9f, -1e9f };
        bool have = false;
        growBox(nodes[index], box, have, 0);
        if (!have || box[2] <= box[0] || box[3] <= box[1]) {
            continue;
        }
        if ((box[2] - box[0]) * (box[3] - box[1]) > win.width * win.height * HUD_MAX_AREA) {
            continue;
        }
        float* slot = g.hudBox[g.hudCount++];
        slot[0] = box[0] - HUD_PAD;
        slot[1] = box[1] - HUD_PAD;
        slot[2] = box[2] + HUD_PAD;
        slot[3] = box[3] + HUD_PAD;
    }
}

CCNode* separableUi() {
    auto* layer = PlayLayer::get();
    if (!layer || !layer->m_uiLayer || !layer->m_uiLayer->getParent() || !layer->m_uiLayer->isVisible()) {
        return nullptr;
    }
    return layer->m_uiLayer;
}

void visitLive(CCNode* node) {
    if (!node) {
        return;
    }
    CCNode* chain[10];
    int count = 0;
    for (CCNode* parent = node->getParent(); parent; parent = parent->getParent()) {
        if (count >= 10) {
            return;
        }
        chain[count++] = parent;
    }
    kmGLPushMatrix();
    for (int index = count - 1; index >= 0; --index) {
        chain[index]->transform();
    }
    node->visit();
    kmGLPopMatrix();
}

float snapShift(float shift, float pixels) {
    if (pixels < 1.f) {
        return shift;
    }
    return std::round(shift * pixels) / pixels;
}

Filter activeFilter() {
    if (g.dynPercent >= RESOLUTION_MAX) {
        return Filter::Pixelated;
    }
    if (g.filter == Filter::Mixed && g.dynPercent <= 50) {
        return Filter::Blurry;
    }
    return g.filter;
}

bool lowResLight() {
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
    return g.dynPercent <= 60;
#else
    return false;
#endif
}

bool dynamicSlow() {
    double const frame = turbo::frameAll();
    if (!(frame > 0.0)) {
        g.dynSlow = false;
        return false;
    }
    double const limit = turbo::target();
    g.dynSlow = g.dynSlow ? frame > limit * 1.015 : frame > limit * 1.05;
    return g.dynSlow;
}

void drawFiltered(float shiftU, float shiftV, float feather = 0.f, float const* box = nullptr) {
    switch (activeFilter()) {
        case Filter::Pixelated:
            drawTarget(1.f, false, shiftU, shiftV, feather, box);
            break;
        case Filter::Mixed:
            drawTarget(1.f, false, shiftU, shiftV, feather, box);
            drawTarget(0.5f, true, shiftU, shiftV, feather, box);
            break;
        default:
            drawTarget(1.f, true, shiftU, shiftV, feather, box);
            break;
    }
}

bool playerJumped(CCSize const& win) {
    (void)win;
    for (int slot = 0; slot < 2; ++slot) {
        CCPoint now = CCPointZero;
        if (!g.playerValid[slot] || !playerPoint(slot, now)) {
            continue;
        }
        bool flip = false;
        bool spider = false;
        float radius = 0.f;
        int mode = 0;
        float scale = 1.f;
        playerTraits(slot, flip, spider, radius, mode, scale, false);
        if (mode != g.playerMode[slot] || std::abs(scale - g.playerScale[slot]) > 0.001f) {
            g.settle = settleFrames();
            return true;
        }
        if (flip != g.playerFlip[slot] || spider != g.playerSpider[slot]) {
            return true;
        }
        float const limit = spider ? maxPlayerJump() * 0.5f : maxPlayerJump();
        if (std::abs(now.x - g.playerAt[slot].x) > limit || std::abs(now.y - g.playerAt[slot].y) > limit) {
            return true;
        }
    }
    return false;
}

void drawHudPatches(CCSize const& win, GLint const* viewport) {
    if (g.hudCount <= 0) {
        return;
    }
    float const scaleX = static_cast<float>(viewport[2]) / win.width;
    float const scaleY = static_cast<float>(viewport[3]) / win.height;
    if (!g.boost || !g.scissorKnown || ++g.scissorAge >= SCISSOR_REFRESH) {
        g.scissorAge = 0;
        g.scissorOn = glIsEnabled(GL_SCISSOR_TEST);
        glGetIntegerv(GL_SCISSOR_BOX, g.scissorBox);
        g.scissorKnown = true;
    }
    GLboolean const scissorWas = g.scissorOn;
    GLint previousBox[4] = { g.scissorBox[0], g.scissorBox[1], g.scissorBox[2], g.scissorBox[3] };
    glEnable(GL_SCISSOR_TEST);
    for (int index = 0; index < g.hudCount; ++index) {
        float const* box = g.hudBox[index];
        int const x0 = std::max(viewport[0], viewport[0] + static_cast<int>(std::floor(box[0] * scaleX)));
        int const y0 = std::max(viewport[1], viewport[1] + static_cast<int>(std::floor(box[1] * scaleY)));
        int const x1 = std::min(viewport[0] + viewport[2], viewport[0] + static_cast<int>(std::ceil(box[2] * scaleX)));
        int const y1 = std::min(viewport[1] + viewport[3], viewport[1] + static_cast<int>(std::ceil(box[3] * scaleY)));
        if (x1 <= x0 || y1 <= y0) {
            continue;
        }
        glScissor(x0, y0, x1 - x0, y1 - y0);
        drawFiltered(0.f, 0.f);
    }
    if (scissorWas) {
        glScissor(previousBox[0], previousBox[1], previousBox[2], previousBox[3]);
    }
    else {
        glDisable(GL_SCISSOR_TEST);
    }
}

int pickRatio() {
    int const top = std::max(EXTRAP_RATIO_MIN, g.extrapRatio);
    double const real = turbo::frameReal();
    if (!(real > 0.0) || !g.extraSeen) {
        return top;
    }
    double const cheap = std::min(g.extraCost, real);
    double const room = turbo::target() - cheap;
    if (!(room > 0.0)) {
        return top;
    }
    double const need = std::ceil((real - cheap) / room);
    return std::clamp(static_cast<int>(std::min(need, 64.0)), EXTRAP_RATIO_MIN, top);
}

int liveRatio() {
    int const top = std::max(EXTRAP_RATIO_MIN, g.extrapRatio);
    if (g.autoRatio) {
        return top;
    }
    return g.extrapAuto ? std::clamp(g.adaptive, EXTRAP_RATIO_MIN, top) : top;
}

void updateDynamic() {
    int const base = g.percent;
    if (!g.dynWanted) {
        g.dynPercent = base;
        g.dynPressure = 0;
        g.dynCalm = 0;
        g.dynCooldown = 0;
        g.dynPinned = 0;
        g.dynHold = 0;
        g.dynCalmNeeded = DYNAMIC_CALM_MIN;
        return;
    }
    int const low = std::min(g.dynFloor, base);
    g.dynPercent = std::clamp(g.dynPercent, low, base);
    if (low >= base) {
        g.dynPercent = base;
        return;
    }
    if (g.dynHold > 0) {
        --g.dynHold;
        g.dynPercent = base;
        return;
    }
    bool const pressure = dynamicSlow();
    if (g.dynCooldown > 0) {
        --g.dynCooldown;
    }
    if (g.dynSinceRaise < 1000000) {
        ++g.dynSinceRaise;
    }
    if (pressure) {
        g.dynCalm = 0;
        ++g.dynPressure;
    }
    else {
        g.dynPressure = 0;
        ++g.dynCalm;
    }
    g.dynPinned = 0;
    if (pressure && g.dynPercent > low && g.dynCooldown == 0 && g.dynPressure >= DYNAMIC_DROP_FRAMES) {
        g.dynPercent = std::max(low, g.dynPercent - DYNAMIC_DROP_STEP);
        g.dynCooldown = DYNAMIC_COOLDOWN;
        g.dynPressure = 0;
        if (g.dynSinceRaise < 400) {
            g.dynCalmNeeded = std::min(g.dynCalmNeeded * 2, DYNAMIC_CALM_MAX);
        }
    }
    else if (!pressure && g.dynPercent < base && g.dynCooldown == 0 && g.dynCalm >= g.dynCalmNeeded) {
        g.dynPercent = std::min(base, g.dynPercent + DYNAMIC_STEP);
        g.dynCooldown = DYNAMIC_COOLDOWN;
        g.dynCalm = 0;
        g.dynSinceRaise = 0;
    }
    else if (g.dynSinceRaise == 1200 && g.dynCalmNeeded > DYNAMIC_CALM_MIN) {
        g.dynCalmNeeded = std::max(DYNAMIC_CALM_MIN, g.dynCalmNeeded / 2);
    }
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

bool extrapolation() {
    auto* mod = Mod::get();
    return mod->hasSetting(KEY_EXTRAP) && mod->getSettingValue<bool>(KEY_EXTRAP);
}

void setExtrapolation(bool enabled) {
    Mod::get()->setSettingValue<bool>(KEY_EXTRAP, enabled);
    reset();
}

int extrapolationRatio() {
    auto* mod = Mod::get();
    if (!mod->hasSetting(KEY_EXTRAP_RATIO)) {
        return 2;
    }
    return std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_EXTRAP_RATIO)), EXTRAP_RATIO_MIN, EXTRAP_RATIO_MAX);
}

void setExtrapolationRatio(int ratio) {
    Mod::get()->setSettingValue<int64_t>(KEY_EXTRAP_RATIO, std::clamp(ratio, EXTRAP_RATIO_MIN, EXTRAP_RATIO_MAX));
    reset();
}

bool extrapolationAuto() {
    auto* mod = Mod::get();
    return !mod->hasSetting(KEY_EXTRAP_AUTO) || mod->getSettingValue<bool>(KEY_EXTRAP_AUTO);
}

void setExtrapolationAuto(bool enabled) {
    Mod::get()->setSettingValue<bool>(KEY_EXTRAP_AUTO, enabled);
    reset();
}

int extrapolationShare() {
    return std::clamp(static_cast<int>(std::lround(g.share * 100.f)), 0, 100);
}

bool dynamicResolution() {
    auto* mod = Mod::get();
    return mod->hasSetting(KEY_DYNAMIC) && mod->getSettingValue<bool>(KEY_DYNAMIC);
}

void setDynamicResolution(bool enabled) {
    Mod::get()->setSettingValue<bool>(KEY_DYNAMIC, enabled);
    g.dynPercent = RESOLUTION_MAX;
    g.dynHold = 0;
    reset();
}

int dynamicFloor() {
    auto* mod = Mod::get();
    if (!mod->hasSetting(KEY_DYNAMIC_FLOOR)) {
        return 50;
    }
    return std::clamp(static_cast<int>(mod->getSettingValue<int64_t>(KEY_DYNAMIC_FLOOR)), DYNAMIC_FLOOR_MIN, DYNAMIC_FLOOR_MAX);
}

void setDynamicFloor(int percent) {
    Mod::get()->setSettingValue<int64_t>(KEY_DYNAMIC_FLOOR, std::clamp(percent, DYNAMIC_FLOOR_MIN, DYNAMIC_FLOOR_MAX));
    reset();
}

int dynamicPercent() {
    return std::clamp(g.dynPercent, RESOLUTION_MIN, RESOLUTION_MAX);
}

void tickFrame() {
    auto const now = std::chrono::steady_clock::now();
    if (g.tickSeen) {
        double const seconds = std::chrono::duration<double>(now - g.lastTick).count();
        turbo::sample(seconds, g.lastReal);
        if (g.lastReal && afterdav::bismuth::cachedDivideActive()) {
            afterdav::bismuth::noteFull();
        }
        if (!g.lastReal && seconds > 0.0 && seconds < SAMPLE_CEILING) {
            g.extraCost = g.extraSeen ? g.extraCost + (seconds - g.extraCost) * 0.1 : seconds;
            g.extraSeen = true;
        }
        if (g.autoRatio && g.extraSeen && ++g.autoTick >= AUTO_INTERVAL) {
            g.autoTick = 0;
            afterdav::bismuth::noteSplit(turbo::frameReal(), g.extraCost);
        }
        if (++g.adaptTick >= ADAPT_INTERVAL) {
            g.adaptTick = 0;
            int const want = pickRatio();
            g.adaptive = want > g.adaptive ? want : (want < g.adaptive ? g.adaptive - 1 : g.adaptive);
        }
        g.share += ((g.lastReal ? 0.f : 1.f) - g.share) * 0.05f;
        if (g.pauseExtrap > 0) {
            --g.pauseExtrap;
        }
        else if (g.extraSeen && g.share > 0.2f) {
            double const real = turbo::frameReal();
            if (real > 0.0 && g.extraCost > real * futileRatio()) {
                if (++g.futile >= futileLimit()) {
                    g.futile = 0;
                    g.pauseExtrap = FUTILE_PAUSE;
                    g.extraSeen = false;
                    g.extraCost = 0.0;
                    g.share = 0.f;
                }
            }
            else if (g.futile > 0) {
                g.futile = std::max(0, g.futile - 2);
            }
        }
    }
    g.tickSeen = true;
    g.lastTick = now;
    g.lastReal = true;
    lift::tick();
    turbo::beginFrame();
}

void noteBlocked(afterdav::bismuth::Reason reason) {
    afterdav::bismuth::noteForced(reason);
    if (++g.forced >= FORCED_LIMIT) {
        g.forced = FORCED_LIMIT - FORCED_PROBE;
        g.pauseExtrap = FORCED_PAUSE;
        g.haveFrame = false;
    }
}

bool extrapolate(CCNode* scene) {
    if (!scene || !g.extrapWanted || !g.configLoaded || g.disabled || g.suspended > 0 || g.drawing) {
        afterdav::bismuth::noteForced(afterdav::bismuth::Reason::Disabled);
        return false;
    }
    if (!g.target || !g.haveFrame || g.verify || !g.windowKnown || !g.camKnown || !g.program) {
        afterdav::bismuth::noteForced(afterdav::bismuth::Reason::NoFrame);
        return false;
    }
    if (g.extrapRun >= liveRatio() - 1) {
        return false;
    }
    if (g.pauseExtrap > 0) {
        g.extrapRun = 0;
        afterdav::bismuth::noteForced(afterdav::bismuth::Reason::Pause);
        return false;
    }
    if (g.settle > 0) {
        --g.settle;
        g.extrapRun = 0;
        afterdav::bismuth::noteForced(afterdav::bismuth::Reason::Settle);
        return false;
    }
    if (g.extrapAuto && !turbo::pressureReal()) {
        g.extrapRun = 0;
        afterdav::bismuth::noteForced(afterdav::bismuth::Reason::Pressure);
        return false;
    }
    auto* director = CCDirector::sharedDirector();
    if (!director || !gameplayActive(scene) || scene->getChildrenCount() != g.sceneKids) {
        g.haveFrame = false;
        afterdav::bismuth::noteForced(afterdav::bismuth::Reason::Scene);
        return false;
    }
    CCPoint current = CCPointZero;
    if (!cameraOrigin(current)) {
        return false;
    }
    CCSize const win = director->getWinSize();
    if (win.width < 1.f || win.height < 1.f) {
        return false;
    }
    if (!g.boost || g.vp[2] <= 0 || g.vp[3] <= 0 || ++g.vpAge >= VIEWPORT_REFRESH) {
        g.vpAge = 0;
        glGetIntegerv(GL_VIEWPORT, g.vp);
    }
    GLint viewport[4] = { g.vp[0], g.vp[1], g.vp[2], g.vp[3] };
    if (viewport[2] <= 0 || viewport[3] <= 0) {
        return false;
    }
    float const rawU = -(current.x - g.camAtFrame.x) / win.width;
    float const rawV = -(current.y - g.camAtFrame.y) / win.height;
    if (std::abs(rawU) > maxShift() || std::abs(rawV) > maxShift()) {
        noteBlocked(afterdav::bismuth::Reason::Shift);
        return false;
    }
    if (!cameraSteady()) {
        noteBlocked(afterdav::bismuth::Reason::Camera);
        return false;
    }
    if (playerJumped(win)) {
        noteBlocked(afterdav::bismuth::Reason::Player);
        return false;
    }
    float const shiftU = snapShift(rawU, static_cast<float>(viewport[2]));
    float const shiftV = snapShift(rawV, static_cast<float>(viewport[3]));

    endPass();
    g_pass.active = true;
    drawFiltered(shiftU, shiftV);
    drawHudPatches(win, viewport);
    endPass();
    if (g.uiSplit) {
        if (auto* ui = PlayLayer::get() ? PlayLayer::get()->m_uiLayer : nullptr) {
            if (ui->getParent() && ui->isVisible()) {
                visitLive(ui);
            }
        }
    }
    if (auto* overlay = scene->getChildByTag(OVERLAY_TAG)) {
        if (overlay->isVisible()) {
            overlay->visit();
        }
    }
    ++g.extrapRun;
    g.forced = 0;
    g.lastReal = false;
    afterdav::bismuth::noteReuse();
    return true;
}

void reset() {
    g.futile = 0;
    g.pauseExtrap = 0;
    g.forced = 0;
    g.settle = 0;
    g.faults = 0;
    g.disabled = false;
    g.programFailed = false;
    g.healthyFrames = 0;
    g.lastNote.clear();
    g.configLoaded = false;
    refreshConfig(true);
}

void markStale() {
    endPass();
    afterdav::shadow::invalidate();
    g.verify = true;
    g.windowKnown = false;
    g.seenFrame = false;
    g.vp[2] = 0;
    g.scissorKnown = false;
}

void enterBackground() {
    endPass();
    if (g.drawing) {
        abortPass();
    }
    if (g.target) {
        releaseTarget();
    }
    g.seenFrame = false;
    g.windowKnown = false;
    g.verify = true;
}

void enterForeground() {
    endPass();
    afterdav::shadow::invalidate();
    g.drawing = false;
    if (g.hidden) {
        g.hidden->setVisible(true);
        g.hidden = nullptr;
    }
    if (g.hiddenUi) {
        g.hiddenUi->setVisible(true);
        g.hiddenUi = nullptr;
    }
#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_IOS)
    g.target = nullptr;
    g.pool.clear();
    g.width = 0;
    g.height = 0;
    g.targetFbo = 0;
    g.fresh = false;
    g.msaaFbo = 0;
    g.msaaColor = 0;
    g.msaaDepth = 0;
    forgetProgram();
#else
    if (g.target) {
        releaseTarget();
    }
#endif
    g.smooth = -1;
    g.haveFrame = false;
    g.extrapRun = 0;
    g.camKnown = false;
    g.seenFrame = false;
    g.windowKnown = false;
    g.verify = true;
    g.faults = 0;
    g.healthyFrames = 0;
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
        g.verify = true;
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
    bool const idleExtrap = g.extrapWanted && (g.pauseExtrap > 0 || (g.extrapAuto && !turbo::pressureReal()));
    if (percent >= RESOLUTION_MAX && !wantMsaa && !g.dynWanted && (!g.extrapWanted || idleExtrap)) {
        if (g.target && !g.extrapWanted) {
            releaseTarget();
            restoreWindow();
        }
        g.haveFrame = false;
        g.extrapRun = 0;
        g.verify = false;
        g.dynPercent = percent;
        return false;
    }
    updateDynamic();
    if (g.dynWanted && !wantMsaa && g.dynPercent >= RESOLUTION_MAX && (!g.extrapWanted || idleExtrap)) {
        g.haveFrame = false;
        g.extrapRun = 0;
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
    if (!ensureProgram() || !ensureTarget(director, view, std::clamp(g.dynPercent, RESOLUTION_MIN, RESOLUTION_MAX), (afterdav::phone::bufferOn() || lowResLight()) && !wantMsaa)) {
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
    g.hiddenUi = separableUi();
    g.uiSplit = g.hiddenUi != nullptr;
    if (g.hiddenUi) {
        g.hiddenUi->setVisible(false);
    }
    g.extrapRun = 0;
    g.camKnown = cameraOrigin(g.camAtFrame);
    captureCamera();
    captureHud(director->getWinSize());
    for (int slot = 0; slot < 2; ++slot) {
        g.playerValid[slot] = playerPoint(slot, g.playerAt[slot]);
        playerTraits(slot, g.playerFlip[slot], g.playerSpider[slot], g.playerRadius[slot], g.playerMode[slot], g.playerScale[slot]);
    }
    g.sceneKids = scene->getChildrenCount();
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
        int const blitW = std::max(1, std::min(g.viewW, g.msaaWidth));
        int const blitH = std::max(1, std::min(g.viewH, g.msaaHeight));
        glBlitFramebuffer(0, 0, blitW, blitH, 0, 0, blitW, blitH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(g.targetFbo));
    }
#endif
    discardDepth();
    g.target->end();
#if defined(GEODE_IS_ANDROID)
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
#endif

    if (auto* texture = g.target->getSprite()->getTexture()) {
        g.texW = std::max(1.f, static_cast<float>(texture->getPixelsWide()));
        g.texH = std::max(1.f, static_cast<float>(texture->getPixelsHigh()));
        g.frameU = std::clamp(static_cast<float>(g.viewW) / g.texW, 0.f, 1.f);
        g.frameV = std::clamp(static_cast<float>(g.viewH) / g.texH, 0.f, 1.f);
    }
    g.haveFrame = true;

    switch (activeFilter()) {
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

    if (g.hiddenUi) {
        g.hiddenUi->setVisible(true);
        visitLive(g.hiddenUi);
        g.hiddenUi = nullptr;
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
        if (this->getParent()) {
            CCNode::visit();
            return;
        }
        auto* director = CCDirector::sharedDirector();
        if (!director || static_cast<CCNode*>(this) != static_cast<CCNode*>(director->getRunningScene())) {
            CCNode::visit();
            return;
        }
        bool const timed = afterdav::bismuth::reportOn();
        auto const started = timed ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        afterdav::fps::tickFrame();
        if (afterdav::fps::extrapolate(this)) {
            if (timed) {
                afterdav::bismuth::noteVisit(std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
            }
            return;
        }
        if (afterdav::fps::begin(this)) {
            afterdav::shadow::paint();
            CCNode::visit();
            afterdav::fps::finish(this);
        }
        else {
            afterdav::shadow::paint();
            CCNode::visit();
        }
        if (timed) {
            afterdav::bismuth::noteVisit(std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
        }
    }
};

class $modify(FpsRenderTexture, CCRenderTexture) {
    void end() {
        CCRenderTexture::end();
        afterdav::fps::restoreViewport();
    }
};
