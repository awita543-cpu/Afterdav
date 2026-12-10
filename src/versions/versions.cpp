#include "versions.hpp"
#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    constexpr char const* LIST_URL = "https://api.github.com/repos/awita543-cpu/Afterdav/releases?per_page=100";
    constexpr char const* DOWNLOAD_URL = "https://github.com/awita543-cpu/Afterdav/releases/download/";
#ifndef AFTERFLOW_LEGACY_GEODE
    constexpr char const* ASSET = "after.dav.geode";
#else
    constexpr char const* ASSET = "after.dav-2.2081.geode";
#endif
    constexpr int PER_PAGE = 5;

    struct Release {
        std::string tag;
        std::string notes;
    };

    bool g_downloading = false;

    class VersionsLayer : public FLAlertLayer {
    protected:
        std::vector<Release> m_releases;
        CCLabelBMFont* m_status = nullptr;
        CCNode* m_rows = nullptr;
        CCMenu* m_rowMenu = nullptr;
        int m_page = 0;
        bool m_spanish = false;

        char const* text(char const* english, char const* spanish) const {
            return m_spanish ? spanish : english;
        }

        void setStatus(std::string const& value) {
            m_status->setString(value.c_str());
            m_status->limitLabelWidth(320.f, 0.45f, 0.1f);
        }

        CCMenuItemSpriteExtra* button(char const* caption, float scale, cocos2d::SEL_MenuHandler handler) {
            auto sprite = ButtonSprite::create(caption);
            sprite->setScale(scale);
            return CCMenuItemSpriteExtra::create(sprite, this, handler);
        }

        bool setup(bool spanish) {
            if (!this->init(150)) {
                return false;
            }
            m_spanish = spanish;
            auto const size = CCDirector::get()->getWinSize();
            CCPoint const center(size.width / 2.f, size.height / 2.f);

            m_mainLayer = CCLayer::create();
            this->addChild(m_mainLayer);

            auto panel = CCScale9Sprite::create("GJ_square01.png", { 0.f, 0.f, 80.f, 80.f });
            panel->setContentSize({ 360.f, 270.f });
            panel->setPosition(center);
            m_mainLayer->addChild(panel);

            auto title = CCLabelBMFont::create(text("Versions", "Versiones"), "goldFont.fnt");
            title->setPosition({ center.x, center.y + 113.f });
            m_mainLayer->addChild(title);

            m_status = CCLabelBMFont::create("", "bigFont.fnt");
            m_status->setPosition({ center.x, center.y - 85.f });
            m_mainLayer->addChild(m_status);
            setStatus(text("Loading...", "Cargando..."));

            m_rows = CCNode::create();
            m_mainLayer->addChild(m_rows);

            m_buttonMenu = CCMenu::create();
            m_buttonMenu->setPosition({ 0.f, 0.f });
            m_mainLayer->addChild(m_buttonMenu);

            m_rowMenu = CCMenu::create();
            m_rowMenu->setPosition({ 0.f, 0.f });
            m_mainLayer->addChild(m_rowMenu);

            auto close = button("X", 0.6f, menu_selector(VersionsLayer::onClose));
            close->setPosition({ center.x - 165.f, center.y + 120.f });
            m_buttonMenu->addChild(close);

            auto previous = button("<", 0.6f, menu_selector(VersionsLayer::onPrevious));
            previous->setPosition({ center.x - 140.f, center.y - 112.f });
            m_buttonMenu->addChild(previous);

            auto next = button(">", 0.6f, menu_selector(VersionsLayer::onNext));
            next->setPosition({ center.x + 140.f, center.y - 112.f });
            m_buttonMenu->addChild(next);

            this->setKeypadEnabled(true);
            this->setTouchEnabled(true);
            load();
            return true;
        }

        void load() {
            Ref<VersionsLayer> self = this;
            async::spawn(
                web::WebRequest()
                    .header("Accept", "application/vnd.github+json")
                    .userAgent("Afterflow-Versions")
                    .get(LIST_URL),
                [self](web::WebResponse response) {
                    std::vector<Release> found;
                    int const code = response.code();
                    if (response.ok()) {
                        auto json = response.json();
                        if (json.isOk()) {
                            auto list = json.unwrap().asArray();
                            if (list.isOk()) {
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
                    geode::queueInMainThread([self, found, code] {
                        self->m_releases = found;
                        if (found.empty()) {
                            self->setStatus(fmt::format("{} ({})", self->text("No versions found", "No hay versiones"), code));
                            return;
                        }
                        self->showPage();
                    });
                }
            );
        }

        void showPage() {
            m_rows->removeAllChildren();
            m_rowMenu->removeAllChildren();
            auto const size = CCDirector::get()->getWinSize();
            float const x = size.width / 2.f;
            int const total = static_cast<int>(m_releases.size());
            int const first = m_page * PER_PAGE;
            for (int index = first; index < std::min(total, first + PER_PAGE); ++index) {
                float const y = size.height / 2.f + 75.f - static_cast<float>(index - first) * 33.f;

                auto name = CCLabelBMFont::create(m_releases[index].tag.c_str(), "bigFont.fnt");
                name->setAnchorPoint({ 0.f, 0.5f });
                name->setPosition({ x - 160.f, y });
                name->limitLabelWidth(150.f, 0.5f, 0.1f);
                m_rows->addChild(name);

                auto info = button("?", 0.55f, menu_selector(VersionsLayer::onInfo));
                info->setTag(index);
                info->setPosition({ x + 30.f, y });
                m_rowMenu->addChild(info);

                auto download = button(text("Download", "Descargar"), 0.55f, menu_selector(VersionsLayer::onDownload));
                download->setTag(index);
                download->setPosition({ x + 110.f, y });
                m_rowMenu->addChild(download);
            }
            setStatus(fmt::format("{} {} / {}", text("Page", "Página"), m_page + 1, (total + PER_PAGE - 1) / PER_PAGE));
        }

        void onInfo(CCObject* sender) {
            auto const& release = m_releases[sender->getTag()];
            std::string notes = release.notes.substr(0, std::min<size_t>(release.notes.size(), 600));
            std::erase_if(notes, [](char c) { return c == '*' || c == '`' || c == '#' || c == '\r'; });
            if (notes.empty()) {
                notes = text("No description", "Sin descripción");
            }
            FLAlertLayer::create(release.tag.c_str(), notes, "OK")->show();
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
            request.userAgent("Afterflow-Versions");
            async::spawn(
                request.get(fmt::format("{}{}/{}", DOWNLOAD_URL, tag, ASSET)),
                [self, newest](web::WebResponse response) {
                    bool const ok = response.ok();
                    int const code = response.code();
                    ByteVector bytes = ok ? response.data() : ByteVector();
                    geode::queueInMainThread([self, newest, bytes, code] {
                        if (bytes.empty() || !geode::utils::file::writeBinarySafe(Mod::get()->getPackagePath(), bytes).isOk()) {
                            g_downloading = false;
                            self->setStatus(fmt::format("{} ({})", self->text("Download failed", "Falló la descarga"), code));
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

        void onPrevious(CCObject*) {
            if (m_page > 0) {
                --m_page;
                showPage();
            }
        }

        void onNext(CCObject*) {
            if ((m_page + 1) * PER_PAGE < static_cast<int>(m_releases.size())) {
                ++m_page;
                showPage();
            }
        }

        void onClose(CCObject*) {
            this->setKeypadEnabled(false);
            this->removeFromParentAndCleanup(true);
        }

        void keyBackClicked() override {
            onClose(nullptr);
        }

    public:
        static VersionsLayer* create(bool spanish) {
            auto layer = new VersionsLayer();
            if (layer->setup(spanish)) {
                layer->autorelease();
                return layer;
            }
            delete layer;
            return nullptr;
        }
    };
}

namespace afterflow::versions {

void open(bool spanish) {
    if (auto layer = VersionsLayer::create(spanish)) {
        layer->show();
    }
}

}
