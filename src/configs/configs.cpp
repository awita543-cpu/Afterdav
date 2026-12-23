#include "configs.hpp"
#include "presets.hpp"
#include "server.hpp"
#include "../simple/simple.hpp"
#include "../turbo/boost.hpp"
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <random>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    using afterdav::configs::Core;
    using afterdav::configs::ENTRIES;
    using Values = std::map<std::string, std::string>;

    constexpr int PRESETS = 5;
    constexpr int PER_PAGE = 5;
    constexpr int CUSTOM_LIMIT = 10;
    constexpr int BOOSTS = 22;
    constexpr float PANEL_W = 420.f;
    constexpr float PANEL_H = 290.f;
    constexpr float ROW_W = 380.f;
    constexpr float ROW_H = 34.f;
    constexpr float ROW_PITCH = 39.f;

    struct Preset {
        char const* english;
        char const* spanish;
        char const* englishInfo;
        char const* spanishInfo;
        int stage;
        bool orbOn;
        int orbTicks;
        int modeTicks;
    };

    constexpr Preset PRESET_LIST[PRESETS] = {
        { "Extreme", "Extrema", "maximum help", "ayuda al máximo", 7, true, 380, 380 },
        { "Strong", "Fuerte", "a lot of help", "mucha ayuda", 5, true, 32, 0 },
        { "Balanced", "Equilibrada", "normal help", "ayuda normal", 3, true, 16, 0 },
        { "Soft", "Suave", "little help", "poca ayuda", 1, true, 4, 0 },
        { "Minimal", "Mínima", "1 tick, almost none", "1 tick, casi nada", 0, false, 2, 1 },
    };

    ccColor4F rgba(ccColor3B color, int alpha) {
        return ccc4f(color.r / 255.f, color.g / 255.f, color.b / 255.f, alpha / 255.f);
    }

    CCDrawNode* panel(CCRect const& rect, float radius, ccColor4F fill, ccColor4F border) {
        auto node = CCDrawNode::create();
        node->setBlendFunc({ GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA });
        float const cut = std::min(radius, std::min(rect.size.width, rect.size.height) * 0.4f);
        CCPoint points[6] = {
            { rect.getMinX(), rect.getMinY() },
            { rect.getMaxX() - cut, rect.getMinY() },
            { rect.getMaxX(), rect.getMinY() + cut },
            { rect.getMaxX(), rect.getMaxY() },
            { rect.getMinX() + cut, rect.getMaxY() },
            { rect.getMinX(), rect.getMaxY() - cut },
        };
        node->drawPolygon(points, 6, fill, 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
        if (border.a > 0.f) {
            for (int i = 0; i < 6; ++i) {
                node->drawSegment(points[i], points[(i + 1) % 6], 0.5f, border);
            }
        }
        return node;
    }

    std::string encode(Values const& values) {
        std::string out;
        for (auto const& [key, value] : values) {
            out += key + "=" + value + ";";
        }
        return out;
    }

    Values decode(std::string const& line) {
        Values values;
        size_t start = 0;
        while (start < line.size()) {
            size_t const end = line.find(';', start);
            if (end == std::string::npos) {
                break;
            }
            std::string const piece = line.substr(start, end - start);
            size_t const split = piece.find('=');
            if (split != std::string::npos) {
                values[piece.substr(0, split)] = piece.substr(split + 1);
            }
            start = end + 1;
        }
        return values;
    }

    std::vector<Values> loadCustom() {
        std::vector<Values> list;
        std::string const raw = Mod::get()->getSavedValue<std::string>("configs-custom", "");
        size_t start = 0;
        while (start < raw.size()) {
            size_t end = raw.find('\n', start);
            if (end == std::string::npos) {
                end = raw.size();
            }
            if (end > start) {
                list.push_back(decode(raw.substr(start, end - start)));
            }
            start = end + 1;
        }
        return list;
    }

    void saveCustom(std::vector<Values> const& list) {
        std::string raw;
        for (auto const& values : list) {
            raw += encode(values) + "\n";
        }
        Mod::get()->setSavedValue<std::string>("configs-custom", raw);
        (void)Mod::get()->saveData();
    }

    int number(Values const& values, std::string const& key, int fallback) {
        auto const found = values.find(key);
        return found == values.end() ? fallback : std::atoi(found->second.c_str());
    }

    Values preset(int index) {
        Values values;
        auto const& info = PRESET_LIST[index];
        for (auto const& entry : ENTRIES) {
            values[entry.key] = entry.values[index];
        }
        values["@stage"] = std::to_string(info.stage);
        values["@orbon"] = info.orbOn ? "1" : "0";
        values["@orb"] = std::to_string(info.orbTicks);
        for (int mode = 0; mode < 8; ++mode) {
            values["@mode" + std::to_string(mode)] = std::to_string(info.modeTicks);
        }
        for (int boost = 0; boost < BOOSTS; ++boost) {
            bool const keep = boost == 2 || boost == 4 || boost == 5 || boost == 12;
            values["@boost" + std::to_string(boost)] = (index < 2 && !keep) ? "1" : "0";
        }
        return values;
    }

    Values capture(Core const& core) {
        Values values;
        auto* mod = Mod::get();
        for (auto const& entry : ENTRIES) {
            if (!mod->hasSetting(entry.key)) {
                continue;
            }
            if (entry.type == 'b') {
                values[entry.key] = mod->getSettingValue<bool>(entry.key) ? "1" : "0";
            }
            else if (entry.type == 'i') {
                values[entry.key] = std::to_string(mod->getSettingValue<int64_t>(entry.key));
            }
            else {
                values[entry.key] = mod->getSettingValue<std::string>(entry.key);
            }
        }
        values["@stage"] = std::to_string(core.stage);
        values["@orbon"] = core.orbOn ? "1" : "0";
        values["@orb"] = std::to_string(core.orbTicks);
        values["@dhton"] = core.dhtOn ? "1" : "0";
        values["@dht"] = std::to_string(core.dhtStage);
        for (int mode = 0; mode < 8; ++mode) {
            values["@mode" + std::to_string(mode)] = std::to_string(core.modeTicks[mode]);
        }
        for (int boost = 0; boost < BOOSTS; ++boost) {
            values["@boost" + std::to_string(boost)] = afterdav::boost::on(boost) ? "1" : "0";
        }
        return values;
    }

    void applyValues(Values const& values, std::function<void(Core const&)> const& write) {
        auto* mod = Mod::get();
        for (auto const& entry : ENTRIES) {
            auto const found = values.find(entry.key);
            if (found == values.end() || !mod->hasSetting(entry.key)) {
                continue;
            }
            if (entry.type == 'b') {
                mod->setSettingValue<bool>(entry.key, found->second == "1");
            }
            else if (entry.type == 'i') {
                mod->setSettingValue<int64_t>(entry.key, std::atoi(found->second.c_str()));
            }
            else {
                mod->setSettingValue<std::string>(entry.key, found->second);
            }
        }
        for (int boost = 0; boost < BOOSTS; ++boost) {
            bool const wanted = number(values, "@boost" + std::to_string(boost), 0) != 0;
            if (afterdav::boost::on(boost) != wanted) {
                afterdav::boost::toggle(boost);
            }
        }
        afterdav::simple::reload();
        Core core;
        core.stage = number(values, "@stage", 3);
        core.orbOn = number(values, "@orbon", 0) != 0;
        core.orbTicks = number(values, "@orb", 16);
        core.dhtOn = number(values, "@dhton", 1) != 0;
        core.dhtStage = number(values, "@dht", -1);
        for (int mode = 0; mode < 8; ++mode) {
            core.modeTicks[mode] = number(values, "@mode" + std::to_string(mode), 0);
        }
        write(core);
        (void)mod->saveData();
    }

    struct Shared {
        int id = 0;
        std::string name;
        std::string author;
        std::string data;
    };

    constexpr char const* NAME_CHARS =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZñÑáéíóúÁÉÍÓÚ0123456789 ,.-_()!?¿¡'\"#+&:/*@%$[]";

    std::string clip(std::string const& value, int limit) {
        size_t end = 0;
        for (int count = 0; end < value.size() && count < limit; ++count) {
            do {
                ++end;
            } while (end < value.size() && (static_cast<unsigned char>(value[end]) & 0xC0) == 0x80);
        }
        return value.substr(0, end);
    }

    std::string tidy(std::string value) {
        std::erase_if(value, [](unsigned char c) { return c < 32 || c == 127 || c == ';' || c == '=' || c == '<' || c == '>'; });
        return value;
    }

    std::string ownerToken() {
        auto token = Mod::get()->getSavedValue<std::string>("share-token", "");
        if (token.size() != 32) {
            std::random_device device;
            token = fmt::format("{:08x}{:08x}{:08x}{:08x}",
                static_cast<unsigned>(device()), static_cast<unsigned>(device()),
                static_cast<unsigned>(device()), static_cast<unsigned>(device()));
            Mod::get()->setSavedValue<std::string>("share-token", token);
            (void)Mod::get()->saveData();
        }
        return token;
    }

    bool isMine(int id) {
        auto const list = Mod::get()->getSavedValue<std::string>("share-mine", ",");
        return list.find("," + std::to_string(id) + ",") != std::string::npos;
    }

    void rememberMine(int id) {
        if (id <= 0 || isMine(id)) {
            return;
        }
        auto list = Mod::get()->getSavedValue<std::string>("share-mine", ",");
        list += std::to_string(id) + ",";
        Mod::get()->setSavedValue<std::string>("share-mine", list);
        (void)Mod::get()->saveData();
    }

    class ConfigsLayer;
    ConfigsLayer* g_open = nullptr;

    class ConfigsLayer : public FLAlertLayer {
    protected:
        std::function<Core()> m_read;
        std::function<void(Core const&)> m_write;
        std::vector<Values> m_custom;
        ccColor3B m_accent {};
        CCNode* m_rows = nullptr;
        CCMenu* m_rowMenu = nullptr;
        CCNode* m_pill = nullptr;
        CCMenuItemSpriteExtra* m_tabs[3] = {};
        CCLabelBMFont* m_status = nullptr;
        CCMenuItemSpriteExtra* m_previous = nullptr;
        CCMenuItemSpriteExtra* m_next = nullptr;
        std::vector<Shared> m_shared;
        TextInput* m_nameInput = nullptr;
        TextInput* m_authorInput = nullptr;
        Values m_draft;
        int m_view = 0;
        int m_editId = 0;
        int m_request = 0;
        bool m_more = false;
        bool m_busy = false;
        int m_page = 0;
        int m_armed = -1;
        bool m_spanish = false;
        bool m_animate = true;
        bool m_closing = false;

        char const* text(char const* english, char const* spanish) const {
            return m_spanish ? spanish : english;
        }

        CCLabelBMFont* label(std::string const& value, float height, float maxWidth, ccColor3B color) {
            auto node = CCLabelBMFont::create(value.c_str(), "afterdav-body.fnt"_spr);
            node->setScale(height / std::max(node->getContentSize().height, 1.f));
            if (node->getScaledContentSize().width > maxWidth) {
                node->setScale(node->getScale() * maxWidth / node->getScaledContentSize().width);
            }
            node->setColor(color);
            return node;
        }

        CCMenuItemSpriteExtra* button(std::string const& caption, float width, ccColor3B tint, int fill, cocos2d::SEL_MenuHandler handler) {
            auto root = CCNode::create();
            root->setContentSize({ width, 26.f });
            root->setAnchorPoint({ 0.5f, 0.5f });
            root->addChild(panel(CCRect(0.f, 0.f, width, 26.f), 8.f, rgba(tint, fill), rgba(tint, 190)));
            auto title = label(caption, 11.f, width - 12.f, { 255, 255, 255 });
            title->setPosition({ width * 0.5f, 13.f });
            root->addChild(title);
            return CCMenuItemSpriteExtra::create(root, this, handler);
        }

        void slideIn(CCNode* node, int order, float direction) {
            if (!m_animate) {
                return;
            }
            CCPoint const target = node->getPosition();
            node->setPosition({ target.x + 34.f * direction, target.y });
            node->setVisible(false);
            node->runAction(CCSequence::create(
                CCDelayTime::create(0.045f * order + 0.01f),
                CCShow::create(),
                CCEaseExponentialOut::create(CCMoveTo::create(0.32f, target)),
                nullptr
            ));
        }

        bool setup() {
            if (!this->init(150)) {
                return false;
            }
            m_noElasticity = true;
            m_custom = loadCustom();
            auto const size = CCDirector::get()->getWinSize();
            CCPoint const center(size.width / 2.f, size.height / 2.f);
            float const left = center.x - PANEL_W * 0.5f;
            float const bottom = center.y - PANEL_H * 0.5f;

            m_mainLayer = CCLayer::create();
            this->addChild(m_mainLayer);
            m_mainLayer->addChild(panel(CCRect(left, bottom, PANEL_W, PANEL_H), 22.f, rgba({ 18, 11, 13 }, 250), rgba(m_accent, 170)));
            m_mainLayer->addChild(panel(CCRect(left, center.y + 105.f, 6.f, 32.f), 3.f, rgba(m_accent, 255), rgba(m_accent, 0)));
            auto title = label("Configs", 22.f, 160.f, { 244, 245, 250 });
            title->setAnchorPoint({ 0.f, 0.5f });
            title->setPosition({ left + 22.f, center.y + 121.f });
            m_mainLayer->addChild(title);

            m_rows = CCNode::create();
            m_mainLayer->addChild(m_rows);
            m_status = CCLabelBMFont::create("", "afterdav-body.fnt"_spr);
            m_status->setPosition({ center.x, bottom + 20.f });
            m_mainLayer->addChild(m_status);

            m_buttonMenu = CCMenu::create();
            m_buttonMenu->setPosition({ 0.f, 0.f });
            m_mainLayer->addChild(m_buttonMenu, 1);
            m_rowMenu = CCMenu::create();
            m_rowMenu->setPosition({ 0.f, 0.f });
            m_mainLayer->addChild(m_rowMenu);

            auto close = button("X", 28.f, m_accent, 40, menu_selector(ConfigsLayer::onClose));
            close->setPosition({ left + PANEL_W - 28.f, center.y + 121.f });
            m_buttonMenu->addChild(close);
            auto add = button(text("+ Save mine", "+ Guardar la mía"), 126.f, m_accent, 150, menu_selector(ConfigsLayer::onAdd));
            add->setPosition({ left + PANEL_W - 113.f, center.y + 121.f });
            m_buttonMenu->addChild(add);
            m_pill = CCNode::create();
            m_pill->addChild(panel(CCRect(-61.f, -13.f, 122.f, 26.f), 8.f, rgba(m_accent, 170), rgba({ 255, 255, 255 }, 210)));
            m_pill->addChild(panel(CCRect(-24.f, -18.f, 48.f, 3.f), 1.5f, rgba(m_accent, 255), rgba(m_accent, 0)));
            m_mainLayer->addChild(m_pill);
            char const* views[3] = { text("Included", "Incluidas"), text("Yours", "Las tuyas"), text("Community", "Comunidad") };
            for (int view = 0; view < 3; ++view) {
                auto tab = button(views[view], 122.f, m_accent, 14, menu_selector(ConfigsLayer::onView));
                tab->setTag(view);
                tab->setPosition({ center.x + (view - 1) * 128.f, center.y + 90.f });
                m_buttonMenu->addChild(tab);
                m_tabs[view] = tab;
            }
            selectTab(false);
            m_previous = button("<", 40.f, m_accent, 40, menu_selector(ConfigsLayer::onPrevious));
            m_previous->setPosition({ left + 40.f, bottom + 20.f });
            m_buttonMenu->addChild(m_previous);
            m_next = button(">", 40.f, m_accent, 40, menu_selector(ConfigsLayer::onNext));
            m_next->setPosition({ left + PANEL_W - 40.f, bottom + 20.f });
            m_buttonMenu->addChild(m_next);

            this->setKeypadEnabled(true);
            this->setTouchEnabled(true);
            if (m_animate) {
                this->setOpacity(0);
                this->runAction(CCFadeTo::create(0.22f, 150));
                m_mainLayer->setScale(0.86f);
                m_mainLayer->runAction(CCEaseBackOut::create(CCScaleTo::create(0.3f, 1.f)));
            }
            show_page(1.f);
            return true;
        }

        void selectTab(bool animated) {
            auto* tab = m_tabs[std::clamp(m_view, 0, 2)];
            if (!tab || !m_pill) {
                return;
            }
            CCPoint const target = tab->getPosition();
            m_pill->stopAllActions();
            if (!animated || !m_animate) {
                m_pill->setPosition(target);
                return;
            }
            m_pill->runAction(CCEaseExponentialOut::create(CCMoveTo::create(0.3f, target)));
        }

        void settle(CCNode* node, CCPoint const& home, float direction) {
            node->stopAllActions();
            node->setPosition({ home.x + 42.f * direction, home.y });
            node->runAction(CCEaseExponentialOut::create(CCMoveTo::create(0.34f, home)));
        }

        int pages() const {
            if (m_view != 1) {
                return 1;
            }
            return std::max(1, (static_cast<int>(m_custom.size()) + PER_PAGE - 1) / PER_PAGE);
        }

        void status(std::string const& value) {
            m_status->setString(value.c_str());
            m_status->setScale(std::min(0.34f, 260.f / std::max(m_status->getContentSize().width, 1.f)));
        }

        void rowButton(std::string const& caption, float x, float y, int tag, int fill, ccColor3B tint, cocos2d::SEL_MenuHandler handler, int order, float direction) {
            auto item = button(caption, 58.f, tint, fill, handler);
            item->setTag(tag);
            item->setPosition({ x, y });
            m_rowMenu->addChild(item);
            slideIn(item, order, direction);
        }

        void show_page(float direction) {
            m_nameInput = nullptr;
            m_authorInput = nullptr;
            m_page = std::max(0, m_view == 2 ? m_page : std::min(m_page, pages() - 1));
            m_rows->removeAllChildren();
            m_rowMenu->removeAllChildren();
            auto const size = CCDirector::get()->getWinSize();
            float const cy = size.height / 2.f;
            float const left = size.width / 2.f - ROW_W * 0.5f;
            float const right = left + ROW_W;
            std::string const active = Mod::get()->getSavedValue<std::string>("configs-active", "");
            int const first = m_view == 1 ? m_page * PER_PAGE : 0;
            int total = PRESETS;
            if (m_view == 1) {
                total = std::clamp(static_cast<int>(m_custom.size()) - first, 0, PER_PAGE);
            }
            else if (m_view == 2) {
                total = static_cast<int>(m_shared.size());
            }
            for (int order = 0; order < total; ++order) {
                int const index = m_view == 0 ? order : (m_view == 1 ? PRESETS + first + order : order);
                float const y = cy + 56.f - order * 35.f;
                bool const selected = active == (m_view == 2 ? "s" + std::to_string(m_shared[order].id) : std::to_string(index));
                std::string name;
                std::string info;
                if (m_view == 0) {
                    auto const& entry = PRESET_LIST[order];
                    name = text(entry.english, entry.spanish);
                    info = text(entry.englishInfo, entry.spanishInfo);
                }
                else if (m_view == 1) {
                    auto const& values = m_custom[first + order];
                    auto const saved = values.find("@name");
                    auto const author = values.find("@author");
                    name = saved != values.end() ? saved->second : fmt::format("{} {}", text("My config", "Mi config"), first + order + 1);
                    info = author != values.end() ? fmt::format("{} {}", text("by", "de"), author->second) : text("saved by you", "guardada por ti");
                }
                else {
                    name = m_shared[order].name;
                    info = fmt::format("{} {}", text("by", "de"), m_shared[order].author);
                }
                auto row = CCNode::create();
                m_rows->addChild(row);
                row->addChild(panel(CCRect(left, y - 16.f, ROW_W, 32.f), 10.f,
                    selected ? rgba(m_accent, 80) : rgba({ 255, 255, 255 }, 16),
                    rgba(m_accent, selected ? 230 : 0)));
                auto title = label(name, 13.f, 112.f, { 244, 245, 250 });
                title->setAnchorPoint({ 0.f, 0.5f });
                title->setPosition({ left + 12.f, y + 6.f });
                row->addChild(title);
                auto detail = label(info, 9.f, 112.f, { 190, 170, 175 });
                detail->setAnchorPoint({ 0.f, 0.5f });
                detail->setPosition({ left + 12.f, y - 8.f });
                row->addChild(detail);
                slideIn(row, order, direction);

                auto const use = selected ? text("Active", "Activa") : text("Use", "Usar");
                rowButton(use, right - 34.f, y, index, selected ? 60 : 200, m_accent, menu_selector(ConfigsLayer::onUse), order, direction);
                bool const armed = m_armed == index;
                auto const erase = armed ? text("Sure?", "¿Seguro?") : text("Delete", "Borrar");
                if (m_view == 1) {
                    rowButton(text("Share", "Publicar"), right - 96.f, y, index, 40, m_accent, menu_selector(ConfigsLayer::onShare), order, direction);
                    rowButton(erase, right - 158.f, y, index, armed ? 180 : 30, { 235, 90, 100 }, menu_selector(ConfigsLayer::onRemove), order, direction);
                }
                else if (m_view == 2) {
                    rowButton(text("Save", "Guardar"), right - 96.f, y, index, 40, m_accent, menu_selector(ConfigsLayer::onImport), order, direction);
                    if (isMine(m_shared[order].id)) {
                        rowButton(text("Update", "Editar"), right - 158.f, y, index, 40, m_accent, menu_selector(ConfigsLayer::onEdit), order, direction);
                        rowButton(erase, right - 220.f, y, index, armed ? 180 : 30, { 235, 90, 100 }, menu_selector(ConfigsLayer::onUnpublish), order, direction);
                    }
                }
            }
            m_previous->setVisible(m_page > 0);
            m_next->setVisible(m_view == 2 ? m_more : m_page + 1 < pages());
            if (m_view == 2) {
                status(m_shared.empty() ? text("Nothing published yet", "Aún no hay publicaciones") : fmt::format("{} {}", text("Page", "Página"), m_page + 1));
            }
            else {
                status(fmt::format("{} / {}", m_page + 1, pages()));
            }
        }

        void send(std::string const& method, std::string const& path, std::string const& body, std::function<void(web::WebResponse&)> done) {
            if (std::string(afterdav::configs::SERVER_URL).empty()) {
                status(text("Community server not set up yet", "Servidor de la comunidad sin configurar"));
                return;
            }
            m_busy = true;
            int const id = ++m_request;
            auto request = web::WebRequest();
            request.userAgent("Afterdav-Configs");
            if (method != "GET") {
                request.header("x-owner-token", ownerToken());
                request.header("Content-Type", "application/json; charset=utf-8");
            }
            if (!body.empty()) {
                request.bodyString(body);
            }
            status(text("Connecting...", "Conectando..."));
            auto const url = std::string(afterdav::configs::SERVER_URL) + path;
            async::spawn(
                request.send(method, url),
                [id, done = std::move(done)](web::WebResponse response) {
                    geode::queueInMainThread([id, done, response = std::move(response)]() mutable {
                        if (!g_open || g_open->m_request != id) {
                            return;
                        }
                        g_open->m_busy = false;
                        if (!response.ok()) {
                            g_open->status(fmt::format("{} ({})", g_open->text("Request failed", "La solicitud falló"), response.code()));
                            return;
                        }
                        done(response);
                    });
                }
            );
        }

        void fetchShared(int page) {
            m_page = page;
            m_shared.clear();
            m_more = false;
            show_page(0.f);
            send("GET", fmt::format("/configs?page={}", page), "", [this](web::WebResponse& response) {
                auto parsed = response.json();
                if (!parsed) {
                    status(text("Invalid response", "Respuesta no válida"));
                    return;
                }
                auto json = parsed.unwrap();
                m_more = json["more"].asBool().unwrapOr(false);
                if (auto items = json["items"].asArray()) {
                    for (auto const& item : items.unwrap()) {
                        m_shared.push_back({
                            static_cast<int>(item["id"].asInt().unwrapOr(0)),
                            tidy(item["name"].asString().unwrapOr("")),
                            tidy(item["author"].asString().unwrapOr("")),
                            item["data"].asString().unwrapOr(""),
                        });
                        if (m_shared.size() >= PER_PAGE) {
                            break;
                        }
                    }
                }
                show_page(1.f);
            });
        }

        void showForm(std::string const& name) {
            m_rows->removeAllChildren();
            m_rowMenu->removeAllChildren();
            m_previous->setVisible(false);
            m_next->setVisible(false);
            auto const size = CCDirector::get()->getWinSize();
            CCPoint const center(size.width / 2.f, size.height / 2.f);
            auto input = [&](char const* hint, int limit, std::string const& value, float y) {
                auto field = TextInput::create(260.f, hint, "afterdav-body.fnt"_spr);
                field->setFilter(NAME_CHARS);
                field->setMaxCharCount(limit * 2);
                field->setString(clip(value, limit));
                field->setCallback([field, limit](std::string const& typed) {
                    auto const clipped = clip(typed, limit);
                    if (clipped != typed) {
                        field->setString(clipped);
                    }
                });
                field->setPosition({ center.x, y });
                m_rows->addChild(field);
                return field;
            };
            m_nameInput = input(text("Config name", "Nombre"), 24, name, center.y + 38.f);
            m_authorInput = input(text("Creator", "Autor"), 16, Mod::get()->getSavedValue<std::string>("share-author", ""), center.y - 4.f);
            auto publish = button(m_editId ? text("Update", "Actualizar") : text("Publish", "Publicar"), 126.f, m_accent, 200, menu_selector(ConfigsLayer::onPublish));
            publish->setPosition({ center.x, center.y - 54.f });
            m_rowMenu->addChild(publish);
            handleTouchPriority(this);
            status(m_editId ? text("Your current settings replace it", "Tus ajustes actuales la reemplazan") : text("Everyone will be able to see it", "Todos podrán verla"));
        }

        void onView(CCObject* sender) {
            float const direction = sender->getTag() < m_view ? -1.f : 1.f;
            m_view = sender->getTag();
            m_page = 0;
            m_armed = -1;
            ++m_request;
            m_busy = false;
            selectTab(true);
            if (m_view == 2) {
                fetchShared(0);
            }
            else {
                show_page(direction);
            }
            if (m_animate) {
                auto const size = CCDirector::get()->getWinSize();
                settle(m_rows, CCPointZero, direction);
                settle(m_status, { size.width / 2.f, size.height / 2.f - PANEL_H * 0.5f + 20.f }, direction);
            }
        }

        void onShare(CCObject* sender) {
            int const mine = sender->getTag() - PRESETS;
            if (mine < 0 || mine >= static_cast<int>(m_custom.size())) {
                return;
            }
            m_draft = m_custom[mine];
            m_editId = 0;
            auto const saved = m_draft.find("@name");
            showForm(saved != m_draft.end() ? saved->second : "");
        }

        void onEdit(CCObject* sender) {
            int const index = sender->getTag();
            if (m_busy || index < 0 || index >= static_cast<int>(m_shared.size())) {
                return;
            }
            m_draft = capture(m_read());
            m_editId = m_shared[index].id;
            showForm(m_shared[index].name);
        }

        void onPublish(CCObject*) {
            if (m_busy || !m_nameInput || !m_authorInput) {
                return;
            }
            std::string const name = clip(tidy(m_nameInput->getString()), 24);
            std::string const author = clip(tidy(m_authorInput->getString()), 16);
            if (name.empty() || author.empty()) {
                status(text("Fill in both fields", "Completa los dos campos"));
                return;
            }
            Mod::get()->setSavedValue<std::string>("share-author", author);
            auto data = m_draft;
            data.erase("@name");
            data.erase("@author");
            auto json = matjson::makeObject({ { "name", name }, { "author", author }, { "data", encode(data) } });
            auto const path = m_editId ? fmt::format("/configs/{}", m_editId) : std::string("/configs");
            send(m_editId ? "PUT" : "POST", path, json.dump(matjson::NO_INDENTATION), [this](web::WebResponse& response) {
                if (auto parsed = response.json()) {
                    rememberMine(static_cast<int>(parsed.unwrap()["id"].asInt().unwrapOr(0)));
                }
                m_view = 2;
                selectTab(true);
                fetchShared(0);
            });
        }

        void onImport(CCObject* sender) {
            int const index = sender->getTag();
            if (index < 0 || index >= static_cast<int>(m_shared.size())) {
                return;
            }
            if (static_cast<int>(m_custom.size()) >= CUSTOM_LIMIT) {
                status(text("You already have 10 configs", "Ya tienes 10 configs"));
                return;
            }
            auto values = decode(m_shared[index].data);
            values["@name"] = m_shared[index].name;
            values["@author"] = m_shared[index].author;
            m_custom.push_back(std::move(values));
            saveCustom(m_custom);
            status(text("Saved to yours", "Guardada en las tuyas"));
        }

        void onUnpublish(CCObject* sender) {
            int const index = sender->getTag();
            if (m_busy || index < 0 || index >= static_cast<int>(m_shared.size())) {
                return;
            }
            if (m_armed != index) {
                m_armed = index;
                show_page(0.f);
                return;
            }
            m_armed = -1;
            send("DELETE", fmt::format("/configs/{}", m_shared[index].id), "", [this](web::WebResponse&) {
                fetchShared(0);
            });
        }

        void onUse(CCObject* sender) {
            int const index = sender->getTag();
            if (m_view == 2) {
                if (index >= 0 && index < static_cast<int>(m_shared.size())) {
                    applyValues(decode(m_shared[index].data), m_write);
                    Mod::get()->setSavedValue<std::string>("configs-active", "s" + std::to_string(m_shared[index].id));
                    m_armed = -1;
                    show_page(0.f);
                    status(text("Config applied", "Config aplicada"));
                }
                return;
            }
            int const mine = index - PRESETS;
            if (index >= PRESETS && mine >= static_cast<int>(m_custom.size())) {
                return;
            }
            applyValues(index < PRESETS ? preset(index) : m_custom[mine], m_write);
            Mod::get()->setSavedValue<std::string>("configs-active", std::to_string(index));
            m_armed = -1;
            show_page(0.f);
            status(text("Config applied", "Config aplicada"));
        }

        void onAdd(CCObject*) {
            if (static_cast<int>(m_custom.size()) >= CUSTOM_LIMIT) {
                status(text("You already have 10 configs", "Ya tienes 10 configs"));
                return;
            }
            m_custom.push_back(capture(m_read()));
            saveCustom(m_custom);
            m_armed = -1;
            ++m_request;
            m_busy = false;
            m_view = 1;
            selectTab(true);
            m_page = pages() - 1;
            show_page(1.f);
            status(text("Current settings saved", "Ajustes actuales guardados"));
        }

        void onRemove(CCObject* sender) {
            int const index = sender->getTag();
            if (m_armed != index) {
                m_armed = index;
                show_page(0.f);
                return;
            }
            int const mine = index - PRESETS;
            if (mine >= 0 && mine < static_cast<int>(m_custom.size())) {
                m_custom.erase(m_custom.begin() + mine);
                saveCustom(m_custom);
                Mod::get()->setSavedValue<std::string>("configs-active", "");
            }
            m_armed = -1;
            show_page(-1.f);
        }

        void onPrevious(CCObject*) {
            m_armed = -1;
            if (m_view == 2) {
                if (!m_busy) {
                    fetchShared(std::max(0, m_page - 1));
                }
                return;
            }
            --m_page;
            show_page(-1.f);
        }

        void onNext(CCObject*) {
            m_armed = -1;
            if (m_view == 2) {
                if (!m_busy) {
                    fetchShared(m_page + 1);
                }
                return;
            }
            ++m_page;
            show_page(1.f);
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
        ~ConfigsLayer() override {
            if (g_open == this) {
                g_open = nullptr;
            }
        }

        static ConfigsLayer* create(bool spanish, ccColor3B accent, std::function<Core()> read, std::function<void(Core const&)> write) {
            auto layer = new ConfigsLayer();
            layer->m_spanish = spanish;
            layer->m_accent = accent;
            layer->m_read = std::move(read);
            layer->m_write = std::move(write);
            layer->m_animate = !Mod::get()->getSettingValue<bool>("potato-mode");
            if (layer->setup()) {
                layer->autorelease();
                g_open = layer;
                return layer;
            }
            delete layer;
            return nullptr;
        }
    };
}

namespace afterdav::configs {

void open(bool spanish, cocos2d::ccColor3B accent, std::function<Core()> read, std::function<void(Core const&)> write) {
    if (auto layer = ConfigsLayer::create(spanish, accent, std::move(read), std::move(write))) {
        layer->show();
    }
}

}
