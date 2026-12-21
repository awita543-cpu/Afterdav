#include "versions.hpp"
#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr char const* LIST_URL = "https://api.github.com/repos/awita543-cpu/Afterdav/releases?per_page=100";
    constexpr char const* DOWNLOAD_URL = "https://github.com/awita543-cpu/Afterdav/releases/download/";
#ifndef AFTERDAV_LEGACY_GEODE
    constexpr char const* ASSET = "after.dav.geode";
#else
    constexpr char const* ASSET = "after.dav-2.2081.geode";
#endif
    constexpr int PER_PAGE = 5;
    constexpr float PANEL_W = 420.f;
    constexpr float PANEL_H = 290.f;
    constexpr float ROW_W = 380.f;
    constexpr float ROW_H = 34.f;
    constexpr float ROW_PITCH = 40.f;

    struct Release {
        std::string tag;
        std::string notes;
    };

    bool g_downloading = false;

    ccColor4F rgba(int red, int green, int blue, int alpha) {
        return ccc4f(red / 255.f, green / 255.f, blue / 255.f, alpha / 255.f);
    }

    ccColor4F rgba(ccColor3B color, int alpha) {
        return rgba(color.r, color.g, color.b, alpha);
    }

    char const* displayFont() {
        static char const* font = geode::cocos::fileExistsInSearchPaths("afterdav-display.fnt"_spr) ? "afterdav-display.fnt"_spr : "bigFont.fnt";
        return font;
    }

    char const* bodyFont() {
        static char const* font = geode::cocos::fileExistsInSearchPaths("afterdav-body.fnt"_spr) ? "afterdav-body.fnt"_spr : "bigFont.fnt";
        return font;
    }

    CCDrawNode* makeDraw() {
        auto node = CCDrawNode::create();
        if (node) {
            node->setBlendFunc({ GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA });
        }
        return node;
    }

    void roundRect(CCDrawNode* node, CCRect const& rect, float radius, ccColor4F fill, ccColor4F border, float borderWidth) {
        if (!node || rect.size.width <= 0.f || rect.size.height <= 0.f) {
            return;
        }
        radius = std::clamp(radius, 0.f, std::min(rect.size.width, rect.size.height) * 0.5f);
        constexpr int SEGMENTS = 10;
        constexpr float PI = 3.14159265358979323846f;
        CCPoint points[4 * (SEGMENTS + 1)];
        int count = 0;
        auto arc = [&](float cx, float cy, float from, float to) {
            for (int step = 0; step <= SEGMENTS; ++step) {
                float const angle = from + (to - from) * static_cast<float>(step) / static_cast<float>(SEGMENTS);
                points[count++] = CCPoint(cx + std::cos(angle) * radius, cy + std::sin(angle) * radius);
            }
        };
        float const left = rect.getMinX();
        float const right = rect.getMaxX();
        float const bottom = rect.getMinY();
        float const top = rect.getMaxY();
        arc(right - radius, bottom + radius, -PI * 0.5f, 0.f);
        arc(right - radius, top - radius, 0.f, PI * 0.5f);
        arc(left + radius, top - radius, PI * 0.5f, PI);
        arc(left + radius, bottom + radius, PI, PI * 1.5f);
        CCPoint filtered[4 * (SEGMENTS + 1)];
        int kept = 0;
        for (int index = 0; index < count; ++index) {
            if (kept == 0 || std::abs(points[index].x - filtered[kept - 1].x) > 0.05f || std::abs(points[index].y - filtered[kept - 1].y) > 0.05f) {
                filtered[kept++] = points[index];
            }
        }
        if (kept > 1 && std::abs(filtered[0].x - filtered[kept - 1].x) <= 0.05f && std::abs(filtered[0].y - filtered[kept - 1].y) <= 0.05f) {
            --kept;
        }
        if (kept >= 3) {
            node->drawPolygon(filtered, kept, fill, borderWidth, border);
        }
    }

    void fitLabel(CCLabelBMFont* label, float lineHeight, float maxWidth) {
        float const base = std::max(label->getContentSize().height, 1.f);
        label->setScale(lineHeight / base);
        if (maxWidth > 0.f && label->getScaledContentSize().width > maxWidth) {
            label->setScale(label->getScale() * maxWidth / label->getScaledContentSize().width);
        }
    }

    CCNode* glassShape(float width, float height, float radius, ccColor3B accent, int style) {
        auto root = CCNode::create();
        root->setContentSize({ width, height });
        root->setAnchorPoint({ 0.5f, 0.5f });
        auto draw = makeDraw();
        if (style == 2) {
            roundRect(draw, CCRect(-1.f, -2.f, width + 2.f, height + 3.f), radius + 1.f, rgba(accent, 34), rgba(0, 0, 0, 0), 0.f);
            roundRect(draw, CCRect(0.f, 0.f, width, height), radius, rgba(accent, 214), rgba(255, 255, 255, 110), 1.f);
            roundRect(draw, CCRect(2.f, height * 0.5f, width - 4.f, height * 0.5f - 2.f), radius - 2.f, rgba(255, 255, 255, 40), rgba(0, 0, 0, 0), 0.f);
        }
        else if (style == 1) {
            roundRect(draw, CCRect(0.f, 0.f, width, height), radius, rgba(accent, 54), rgba(accent, 150), 1.f);
            roundRect(draw, CCRect(2.f, height * 0.5f, width - 4.f, height * 0.5f - 2.f), radius - 2.f, rgba(255, 255, 255, 22), rgba(0, 0, 0, 0), 0.f);
        }
        else {
            roundRect(draw, CCRect(0.f, 0.f, width, height), radius, rgba(255, 255, 255, 20), rgba(255, 255, 255, 78), 1.f);
            roundRect(draw, CCRect(2.f, height * 0.5f, width - 4.f, height * 0.5f - 2.f), radius - 2.f, rgba(255, 255, 255, 18), rgba(0, 0, 0, 0), 0.f);
        }
        root->addChild(draw);
        return root;
    }

    class VersionsLayer : public FLAlertLayer {
    protected:
        std::vector<Release> m_releases;
        ccColor3B m_accent = ccColor3B(229, 35, 43);
        CCLabelBMFont* m_status = nullptr;
        CCLabelBMFont* m_message = nullptr;
        CCNode* m_rows = nullptr;
        CCMenu* m_rowMenu = nullptr;
        CCMenuItemSpriteExtra* m_retry = nullptr;
        CCMenuItemSpriteExtra* m_previous = nullptr;
        CCMenuItemSpriteExtra* m_next = nullptr;
        int m_page = 0;
        int m_generation = 0;
        bool m_loading = false;
        bool m_spanish = false;
        std::string m_installed;
        CCNode* m_loader = nullptr;
        bool m_animate = true;
        bool m_closing = false;

        char const* text(char const* english, char const* spanish) const {
            return m_spanish ? spanish : english;
        }

        static std::string cleanTag(std::string tag) {
            if (!tag.empty() && (tag.front() == 'v' || tag.front() == 'V')) {
                tag.erase(0, 1);
            }
            return tag;
        }

        void setStatus(std::string const& value) {
            m_status->setString(value.c_str());
            fitLabel(m_status, 11.f, 220.f);
        }

        void showMessage(std::string const& value, bool error, bool retry) {
            m_message->setString(value.c_str());
            m_message->setColor(error ? ccColor3B(255, 120, 120) : ccColor3B(214, 217, 228));
            fitLabel(m_message, 15.f, 340.f);
            m_message->setVisible(true);
            m_retry->setVisible(retry);
            pop(m_message, m_message->getScale());
        }

        void hideMessage() {
            m_message->setVisible(false);
            m_retry->setVisible(false);
        }

        void pop(CCNode* node, float scale) {
            node->stopAllActions();
            node->setScale(scale);
            if (!m_animate) {
                return;
            }
            node->setScale(scale * 0.8f);
            node->runAction(CCEaseBackOut::create(CCScaleTo::create(0.22f, scale)));
        }

        void slideIn(CCNode* node, int order, float direction) {
            if (!m_animate) {
                return;
            }
            CCPoint const target = node->getPosition();
            node->setPosition({ target.x + 34.f * direction, target.y });
            node->setVisible(false);
            node->runAction(CCSequence::create(
                CCDelayTime::create(0.045f * static_cast<float>(order) + 0.01f),
                CCShow::create(),
                CCEaseExponentialOut::create(CCMoveTo::create(0.32f, target)),
                nullptr
            ));
        }

        void buildLoader(CCPoint const& at) {
            m_loader = CCNode::create();
            m_loader->setPosition(at);
            for (int index = 0; index < 3; ++index) {
                auto dot = makeDraw();
                roundRect(dot, CCRect(-5.f, -5.f, 10.f, 10.f), 5.f, rgba(m_accent, 240), rgba(0, 0, 0, 0), 0.f);
                dot->setPosition({ 18.f * static_cast<float>(index - 1), 0.f });
                if (m_animate) {
                    dot->setScale(0.45f);
                    dot->runAction(CCSequence::create(
                        CCDelayTime::create(0.14f * static_cast<float>(index)),
                        CallFuncExt::create([dot] {
                            dot->runAction(CCRepeatForever::create(CCSequence::create(
                                CCEaseSineInOut::create(CCScaleTo::create(0.3f, 1.f)),
                                CCEaseSineInOut::create(CCScaleTo::create(0.3f, 0.45f)),
                                CCDelayTime::create(0.14f),
                                nullptr
                            )));
                        }),
                        nullptr
                    ));
                }
                m_loader->addChild(dot);
            }
            m_loader->setVisible(false);
            m_mainLayer->addChild(m_loader, 3);
        }

        CCMenuItemSpriteExtra* pill(char const* caption, float width, float height, int style, float lineHeight, cocos2d::SEL_MenuHandler handler) {
            auto shape = glassShape(width, height, height * 0.5f, m_accent, style);
            auto label = CCLabelBMFont::create(caption, bodyFont());
            label->setColor(style == 2 ? ccColor3B(255, 255, 255) : ccColor3B(238, 240, 248));
            fitLabel(label, lineHeight, width - 14.f);
            label->setPosition({ width * 0.5f, height * 0.5f });
            shape->addChild(label, 2);
            return CCMenuItemSpriteExtra::create(shape, this, handler);
        }

        bool setup(bool spanish, ccColor3B accent) {
            if (!this->init(150)) {
                return false;
            }
            m_spanish = spanish;
            m_noElasticity = true;
            m_accent = accent;
            m_animate = !Mod::get()->getSettingValue<bool>("potato-mode");
            m_installed = cleanTag(Mod::get()->getVersion().toVString());
            auto const size = CCDirector::get()->getWinSize();
            CCPoint const center(size.width / 2.f, size.height / 2.f);

            m_mainLayer = CCLayer::create();
            this->addChild(m_mainLayer);

            auto frame = makeDraw();
            float const left = center.x - PANEL_W * 0.5f;
            float const bottom = center.y - PANEL_H * 0.5f;
            for (int ring = 4; ring >= 1; --ring) {
                float const spread = 3.5f * static_cast<float>(ring);
                roundRect(frame, CCRect(left - spread, bottom - spread, PANEL_W + spread * 2.f, PANEL_H + spread * 2.f), 20.f + spread, rgba(m_accent, 5), rgba(0, 0, 0, 0), 0.f);
            }
            roundRect(frame, CCRect(left - 3.f, bottom - 8.f, PANEL_W + 6.f, PANEL_H + 8.f), 22.f, rgba(0, 0, 0, 70), rgba(0, 0, 0, 0), 0.f);
            roundRect(frame, CCRect(left, bottom, PANEL_W, PANEL_H), 20.f, rgba(13, 14, 21, 232), rgba(255, 255, 255, 84), 1.f);
            roundRect(frame, CCRect(left + 2.f, center.y, PANEL_W - 4.f, PANEL_H * 0.5f - 2.f), 18.f, rgba(255, 255, 255, 9), rgba(0, 0, 0, 0), 0.f);
            roundRect(frame, CCRect(left + 22.f, center.y + 103.f, PANEL_W - 44.f, 1.f), 0.5f, rgba(255, 255, 255, 34), rgba(0, 0, 0, 0), 0.f);
            m_mainLayer->addChild(frame);

            auto title = CCLabelBMFont::create(text("Versions", "Versiones"), displayFont());
            title->setColor(ccColor3B(244, 245, 250));
            title->setAnchorPoint({ 0.f, 0.5f });
            fitLabel(title, 24.f, 200.f);
            title->setPosition({ left + 24.f, center.y + 123.f });
            m_mainLayer->addChild(title);

            auto accentBar = makeDraw();
            roundRect(accentBar, CCRect(left + 24.f, center.y + 107.f, 34.f, 3.f), 1.5f, rgba(m_accent, 230), rgba(0, 0, 0, 0), 0.f);
            m_mainLayer->addChild(accentBar);

            m_status = CCLabelBMFont::create("", bodyFont());
            m_status->setColor(ccColor3B(170, 174, 190));
            m_status->setPosition({ center.x, bottom + 22.f });
            m_mainLayer->addChild(m_status);

            m_message = CCLabelBMFont::create("", bodyFont());
            m_message->setPosition({ center.x, center.y + 8.f });
            m_mainLayer->addChild(m_message, 3);

            m_rows = CCNode::create();
            m_mainLayer->addChild(m_rows);

            buildLoader({ center.x, center.y - 22.f });

            m_buttonMenu = CCMenu::create();
            m_buttonMenu->setPosition({ 0.f, 0.f });
            m_mainLayer->addChild(m_buttonMenu, 4);

            m_rowMenu = CCMenu::create();
            m_rowMenu->setPosition({ 0.f, 0.f });
            m_mainLayer->addChild(m_rowMenu, 4);

            auto close = pill("X", 30.f, 30.f, 0, 13.f, menu_selector(VersionsLayer::onClose));
            close->setPosition({ left + PANEL_W - 30.f, center.y + 123.f });
            m_buttonMenu->addChild(close);

            auto reload = pill(text("Reload", "Recargar"), 84.f, 30.f, 1, 12.f, menu_selector(VersionsLayer::onReload));
            reload->setPosition({ left + PANEL_W - 30.f - 15.f - 42.f - 6.f, center.y + 123.f });
            m_buttonMenu->addChild(reload);

            m_previous = pill("<", 40.f, 26.f, 0, 13.f, menu_selector(VersionsLayer::onPrevious));
            m_previous->setPosition({ center.x - 110.f, bottom + 22.f });
            m_buttonMenu->addChild(m_previous);

            m_next = pill(">", 40.f, 26.f, 0, 13.f, menu_selector(VersionsLayer::onNext));
            m_next->setPosition({ center.x + 110.f, bottom + 22.f });
            m_buttonMenu->addChild(m_next);

            m_retry = pill(text("Retry", "Reintentar"), 120.f, 32.f, 2, 14.f, menu_selector(VersionsLayer::onReload));
            m_retry->setPosition({ center.x, center.y - 26.f });
            m_retry->setVisible(false);
            m_buttonMenu->addChild(m_retry);

            this->setKeypadEnabled(true);
            this->setTouchEnabled(true);
            if (m_animate) {
                this->setOpacity(0);
                this->runAction(CCFadeTo::create(0.22f, 150));
                m_mainLayer->setScale(0.86f);
                m_mainLayer->runAction(CCEaseBackOut::create(CCScaleTo::create(0.3f, 1.f)));
            }
            load();
            return true;
        }

        void load() {
            if (m_loading) {
                return;
            }
            m_loading = true;
            m_page = 0;
            int const generation = ++m_generation;
            m_rows->removeAllChildren();
            m_rowMenu->removeAllChildren();
            m_previous->setVisible(false);
            m_next->setVisible(false);
            setStatus("");
            showMessage(text("Loading...", "Cargando..."), false, false);
            m_loader->setVisible(true);
            Ref<VersionsLayer> self = this;
            async::spawn(
                web::WebRequest()
                    .header("Accept", "application/vnd.github+json")
                    .userAgent("Afterdav-Versions")
                    .get(LIST_URL),
                [self, generation](web::WebResponse response) {
                    std::vector<Release> found;
                    int const code = response.code();
                    bool const ok = response.ok();
                    bool parsed = false;
                    if (ok) {
                        auto json = response.json();
                        if (json.isOk()) {
                            auto list = json.unwrap().asArray();
                            if (list.isOk()) {
                                parsed = true;
                                for (auto const& entry : list.unwrap()) {
                                    auto tag = entry["tag_name"].asString();
                                    if (!tag.isOk() || entry["draft"].asBool().unwrapOr(false)) {
                                        continue;
                                    }
                                    found.push_back({ tag.unwrap(), entry["body"].asString().unwrapOr("") });
                                }
                            }
                        }
                    }
                    geode::queueInMainThread([self, found, code, ok, parsed, generation] {
                        if (generation != self->m_generation) {
                            return;
                        }
                        self->m_loading = false;
                        self->m_loader->setVisible(false);
                        self->m_releases = found;
                        if (!found.empty()) {
                            self->hideMessage();
                            self->showPage();
                            return;
                        }
                        if (!ok && code <= 0) {
                            self->showMessage(self->text("No internet connection", "Sin conexión a internet"), true, true);
                        }
                        else if (!ok && (code == 403 || code == 429)) {
                            self->showMessage(self->text("GitHub limit reached, try again later", "Límite de GitHub alcanzado, intenta más tarde"), true, true);
                        }
                        else if (!ok) {
                            self->showMessage(fmt::format("{} ({})", self->text("Could not load the versions", "No se pudieron cargar las versiones"), code), true, true);
                        }
                        else if (!parsed) {
                            self->showMessage(self->text("Bad response from GitHub", "Respuesta inválida de GitHub"), true, true);
                        }
                        else {
                            self->showMessage(self->text("No versions found", "No hay versiones"), true, true);
                        }
                    });
                }
            );
        }

        void showPage(float direction = 1.f) {
            m_rows->removeAllChildren();
            m_rowMenu->removeAllChildren();
            auto const size = CCDirector::get()->getWinSize();
            float const cx = size.width / 2.f;
            float const cy = size.height / 2.f;
            int const total = static_cast<int>(m_releases.size());
            int const pages = std::max(1, (total + PER_PAGE - 1) / PER_PAGE);
            int const first = m_page * PER_PAGE;
            int const last = std::min(total, first + PER_PAGE);
            float const left = cx - ROW_W * 0.5f;
            for (int index = first; index < last; ++index) {
                int const order = index - first;
                float const y = cy + 72.f - static_cast<float>(order) * ROW_PITCH;
                auto const& release = m_releases[index];
                bool const installed = cleanTag(release.tag) == m_installed;
                auto row = CCNode::create();
                m_rows->addChild(row);

                auto card = makeDraw();
                if (installed) {
                    roundRect(card, CCRect(left, y - ROW_H * 0.5f, ROW_W, ROW_H), 11.f, rgba(m_accent, 46), rgba(m_accent, 190), 1.f);
                }
                else {
                    roundRect(card, CCRect(left, y - ROW_H * 0.5f, ROW_W, ROW_H), 11.f, rgba(255, 255, 255, 14), rgba(255, 255, 255, 34), 0.6f);
                }
                if (index + 1 < last) {
                    roundRect(card, CCRect(left + 13.f, y - ROW_PITCH + 5.f, 2.f, ROW_PITCH - 10.f), 1.f, rgba(255, 255, 255, 48), rgba(0, 0, 0, 0), 0.f);
                }
                roundRect(card, CCRect(left + 10.f, y - 4.f, 8.f, 8.f), 4.f, installed || index == 0 ? rgba(m_accent, 255) : rgba(150, 154, 172, 255), rgba(0, 0, 0, 0), 0.f);
                row->addChild(card);

                auto name = CCLabelBMFont::create(release.tag.c_str(), bodyFont());
                name->setColor(ccColor3B(244, 245, 250));
                name->setAnchorPoint({ 0.f, 0.5f });
                fitLabel(name, 14.f, 108.f);
                name->setPosition({ left + 28.f, y });
                row->addChild(name);

                float badgeX = left + 28.f + name->getScaledContentSize().width + 10.f;
                auto addBadge = [&](char const* caption, ccColor3B color) {
                    auto label = CCLabelBMFont::create(caption, bodyFont());
                    label->setColor(color);
                    fitLabel(label, 8.f, 0.f);
                    float const width = label->getScaledContentSize().width + 12.f;
                    auto badge = makeDraw();
                    roundRect(badge, CCRect(badgeX, y - 7.f, width, 14.f), 7.f, rgba(color, 38), rgba(color, 150), 1.f);
                    row->addChild(badge);
                    label->setPosition({ badgeX + width * 0.5f, y });
                    row->addChild(label);
                    badgeX += width + 5.f;
                };
                if (index == 0) {
                    addBadge(text("LATEST", "ÚLTIMA"), ccColor3B(120, 235, 160));
                }
                if (installed) {
                    addBadge(text("INSTALLED", "INSTALADA"), ccColor3B(255, 255, 255));
                }

                auto info = pill("?", 28.f, 26.f, 0, 13.f, menu_selector(VersionsLayer::onInfo));
                info->setTag(index);
                info->setPosition({ left + ROW_W - 14.f - 90.f - 8.f - 14.f, y });
                m_rowMenu->addChild(info);

                auto download = pill(text("Download", "Descargar"), 90.f, 26.f, installed ? 1 : 2, 11.f, menu_selector(VersionsLayer::onDownload));
                download->setTag(index);
                download->setPosition({ left + ROW_W - 8.f - 45.f, y });
                m_rowMenu->addChild(download);

                slideIn(row, order, direction);
                slideIn(info, order, direction);
                slideIn(download, order, direction);
            }
            m_previous->setVisible(m_page > 0);
            m_next->setVisible(m_page + 1 < pages);
            setStatus(fmt::format("{} {} / {}", text("Page", "Página"), m_page + 1, pages));
        }

        void onInfo(CCObject* sender) {
            auto const& release = m_releases[sender->getTag()];
            std::string notes = release.notes;
            std::erase(notes, '\r');
            if (notes.empty()) {
                notes = text("No description", "Sin descripción");
            }
            MDPopup::create(release.tag.c_str(), notes, "OK")->show();
        }

        void onDownload(CCObject* sender) {
            if (g_downloading) {
                return;
            }
            if (PlayLayer::get()) {
                setStatus(text("Leave the level first", "Sal del nivel primero"));
                return;
            }
            g_downloading = true;
            std::string const tag = m_releases[sender->getTag()].tag;
            std::string newest = m_releases.front().tag;
            if (!newest.empty() && newest.front() == 'v') {
                newest.erase(0, 1);
            }
            setStatus(fmt::format("{} {}...", text("Downloading", "Descargando"), tag));
            Ref<VersionsLayer> self = this;
            auto request = web::WebRequest();
            request.userAgent("Afterdav-Versions");
            async::spawn(
                request.get(fmt::format("{}{}/{}", DOWNLOAD_URL, tag, ASSET)),
                [self, newest](web::WebResponse response) {
                    bool const ok = response.ok();
                    int const code = response.code();
                    ByteVector bytes = ok ? response.data() : ByteVector();
                    geode::queueInMainThread([self, newest, bytes, code] {
                        if (bytes.empty() || !geode::utils::file::writeBinarySafe(Mod::get()->getPackagePath(), bytes).isOk()) {
                            g_downloading = false;
                            self->setStatus(fmt::format("{} ({})", self->text("Download failed, press Download to retry", "Falló la descarga, pulsa Descargar para reintentar"), code));
                            return;
                        }
                        Mod::get()->setSavedValue<std::string>("skipped-update", newest);
                        (void)Mod::get()->saveData();
                        self->setStatus(self->text("Done! Restarting in 3 seconds...", "¡Listo! Reiniciando en 3 segundos..."));
                        CCScene::get()->runAction(CCSequence::create(
                            CCDelayTime::create(3.f),
                            CallFuncExt::create([] {
                                geode::utils::game::restart(true);
                            }),
                            nullptr
                        ));
                    });
                }
            );
        }

        void onReload(CCObject*) {
            load();
        }

        void onPrevious(CCObject*) {
            if (m_page > 0) {
                --m_page;
                showPage(-1.f);
            }
        }

        void onNext(CCObject*) {
            if ((m_page + 1) * PER_PAGE < static_cast<int>(m_releases.size())) {
                ++m_page;
                showPage();
            }
        }

        void onClose(CCObject*) {
            if (m_closing) {
                return;
            }
            m_closing = true;
            this->setKeypadEnabled(false);
            if (!m_animate) {
                this->removeFromParentAndCleanup(true);
                return;
            }
            m_buttonMenu->setEnabled(false);
            m_rowMenu->setEnabled(false);
            this->runAction(CCFadeTo::create(0.16f, 0));
            m_mainLayer->stopAllActions();
            m_mainLayer->runAction(CCSequence::create(
                CCEaseBackIn::create(CCScaleTo::create(0.18f, 0.6f)),
                CallFuncExt::create([this] {
                    this->removeFromParentAndCleanup(true);
                }),
                nullptr
            ));
        }

        void keyBackClicked() override {
            onClose(nullptr);
        }

    public:
        static VersionsLayer* create(bool spanish, ccColor3B accent) {
            auto layer = new VersionsLayer();
            if (layer->setup(spanish, accent)) {
                layer->autorelease();
                return layer;
            }
            delete layer;
            return nullptr;
        }
    };
}

namespace afterdav::versions {

void open(bool spanish, cocos2d::ccColor3B accent) {
    if (auto layer = VersionsLayer::create(spanish, accent)) {
        layer->show();
    }
}

}
