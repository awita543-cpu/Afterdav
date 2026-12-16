#include "configs.hpp"
#include "presets.hpp"
#include "../simple/simple.hpp"
#include "../turbo/boost.hpp"
#include <algorithm>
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
        { "Extreme", "Extrema", "maximum help", "ayuda al maximo", 7, true, 380, 380 },
        { "Strong", "Fuerte", "a lot of help", "mucha ayuda", 5, true, 32, 0 },
        { "Balanced", "Equilibrada", "normal help", "ayuda normal", 3, true, 16, 0 },
        { "Soft", "Suave", "little help", "poca ayuda", 1, true, 4, 0 },
        { "Minimal", "Minima", "1 tick, almost none", "1 tick, casi nada", 0, false, 2, 1 },
    };

    ccColor4F rgba(ccColor3B color, int alpha) {
        return ccc4f(color.r / 255.f, color.g / 255.f, color.b / 255.f, alpha / 255.f);
    }

    CCDrawNode* panel(CCRect const& rect, float radius, ccColor4F fill, ccColor4F border) {
        auto node = CCDrawNode::create();
        node->setBlendFunc({ GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA });
        radius = std::max(1.f, std::min(radius, std::min(rect.size.width, rect.size.height) * 0.5f - 0.75f));
        CCPoint points[36];
        int count = 0;
        CCPoint const centers[4] = {
            { rect.getMaxX() - radius, rect.getMinY() + radius },
            { rect.getMaxX() - radius, rect.getMaxY() - radius },
            { rect.getMinX() + radius, rect.getMaxY() - radius },
            { rect.getMinX() + radius, rect.getMinY() + radius },
        };
        for (int corner = 0; corner < 4; ++corner) {
            for (int step = 0; step < 9; ++step) {
                float const angle = (static_cast<float>(corner - 1) + step / 8.f) * 1.57079632f;
                points[count++] = CCPoint(centers[corner].x + std::cos(angle) * radius, centers[corner].y + std::sin(angle) * radius);
            }
        }
        node->drawPolygon(points, count, fill, 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
        if (border.a > 0.f) {
            for (int i = 0; i < count; ++i) {
                node->drawSegment(points[i], points[(i + 1) % count], 0.5f, border);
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
        for (int mode = 0; mode < 8; ++mode) {
            core.modeTicks[mode] = number(values, "@mode" + std::to_string(mode), 0);
        }
        write(core);
        (void)mod->saveData();
    }

    class ConfigsLayer : public FLAlertLayer {
    protected:
        std::function<Core()> m_read;
        std::function<void(Core const&)> m_write;
        std::vector<Values> m_custom;
        ccColor3B m_accent {};
        CCNode* m_rows = nullptr;
        CCMenu* m_rowMenu = nullptr;
        CCLabelBMFont* m_status = nullptr;
        CCMenuItemSpriteExtra* m_previous = nullptr;
        CCMenuItemSpriteExtra* m_next = nullptr;
        int m_page = 0;
        int m_armed = -1;
        bool m_spanish = false;
        bool m_animate = true;
        bool m_closing = false;

        char const* text(char const* english, char const* spanish) const {
            return m_spanish ? spanish : english;
        }

        CCLabelBMFont* label(std::string const& value, float height, float maxWidth, ccColor3B color) {
            auto node = CCLabelBMFont::create(value.c_str(), "bigFont.fnt");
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
            root->addChild(panel(CCRect(0.f, 0.f, width, 26.f), 13.f, rgba(tint, fill), rgba(tint, 190)));
            root->addChild(panel(CCRect(3.f, 14.f, width - 6.f, 9.f), 4.5f, rgba({ 255, 255, 255 }, 34), rgba({ 255, 255, 255 }, 0)));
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
            m_mainLayer->addChild(panel(CCRect(left - 6.f, bottom - 6.f, PANEL_W + 12.f, PANEL_H + 12.f), 25.f, rgba(m_accent, 26), rgba(m_accent, 0)));
            m_mainLayer->addChild(panel(CCRect(left, bottom, PANEL_W, PANEL_H), 20.f, rgba({ 14, 20, 36 }, 175), rgba({ 255, 255, 255 }, 120)));
            m_mainLayer->addChild(panel(CCRect(left + 4.f, center.y + 70.f, PANEL_W - 8.f, PANEL_H * 0.5f - 74.f), 16.f, rgba({ 255, 255, 255 }, 20), rgba({ 255, 255, 255 }, 0)));

            auto title = label("Configs", 22.f, 160.f, { 244, 245, 250 });
            title->setAnchorPoint({ 0.f, 0.5f });
            title->setPosition({ left + 22.f, center.y + 121.f });
            m_mainLayer->addChild(title);

            m_rows = CCNode::create();
            m_mainLayer->addChild(m_rows);
            m_status = CCLabelBMFont::create("", "bigFont.fnt");
            m_status->setPosition({ center.x, bottom + 20.f });
            m_mainLayer->addChild(m_status);

            m_buttonMenu = CCMenu::create();
            m_buttonMenu->setPosition({ 0.f, 0.f });
            m_mainLayer->addChild(m_buttonMenu);
            m_rowMenu = CCMenu::create();
            m_rowMenu->setPosition({ 0.f, 0.f });
            m_mainLayer->addChild(m_rowMenu);

            auto close = button("X", 28.f, m_accent, 40, menu_selector(ConfigsLayer::onClose));
            close->setPosition({ left + PANEL_W - 28.f, center.y + 121.f });
            m_buttonMenu->addChild(close);
            auto add = button(text("+ Save mine", "+ Guardar la mia"), 126.f, m_accent, 150, menu_selector(ConfigsLayer::onAdd));
            add->setPosition({ left + PANEL_W - 113.f, center.y + 121.f });
            m_buttonMenu->addChild(add);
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

        int pages() const {
            int const mine = static_cast<int>(m_custom.size());
            return 1 + (mine + PER_PAGE - 1) / PER_PAGE;
        }

        void status(std::string const& value) {
            m_status->setString(value.c_str());
            m_status->setScale(std::min(0.32f, 260.f / std::max(m_status->getContentSize().width, 1.f)));
        }

        void show_page(float direction) {
            m_page = std::clamp(m_page, 0, pages() - 1);
            m_rows->removeAllChildren();
            m_rowMenu->removeAllChildren();
            auto const size = CCDirector::get()->getWinSize();
            float const cy = size.height / 2.f;
            float const left = size.width / 2.f - ROW_W * 0.5f;
            std::string const active = Mod::get()->getSavedValue<std::string>("configs-active", "");
            int const first = m_page == 0 ? 0 : (m_page - 1) * PER_PAGE;
            int const total = m_page == 0 ? PRESETS : std::min(PER_PAGE, static_cast<int>(m_custom.size()) - first);
            for (int order = 0; order < total; ++order) {
                int const index = m_page == 0 ? order : PRESETS + first + order;
                float const y = cy + 77.f - order * ROW_PITCH;
                bool const selected = active == std::to_string(index);
                std::string name;
                std::string info;
                if (m_page == 0) {
                    auto const& entry = PRESET_LIST[order];
                    name = text(entry.english, entry.spanish);
                    info = text(entry.englishInfo, entry.spanishInfo);
                }
                else {
                    name = fmt::format("{} {}", text("My config", "Mi config"), first + order + 1);
                    info = text("saved by you", "guardada por ti");
                }
                auto row = CCNode::create();
                m_rows->addChild(row);
                row->addChild(panel(CCRect(left, y - ROW_H * 0.5f, ROW_W, ROW_H), 12.f,
                    selected ? rgba(m_accent, 70) : rgba({ 255, 255, 255 }, 22),
                    selected ? rgba(m_accent, 220) : rgba({ 255, 255, 255 }, 90)));
                row->addChild(panel(CCRect(left + 3.f, y, ROW_W - 6.f, ROW_H * 0.5f - 3.f), 7.f, rgba({ 255, 255, 255 }, 18), rgba({ 255, 255, 255 }, 0)));
                auto title = label(name, 13.f, 130.f, { 244, 245, 250 });
                title->setAnchorPoint({ 0.f, 0.5f });
                title->setPosition({ left + 14.f, y });
                row->addChild(title);
                auto detail = label(info, 8.f, 100.f, { 170, 180, 200 });
                detail->setAnchorPoint({ 0.f, 0.5f });
                detail->setPosition({ left + 152.f, y });
                row->addChild(detail);

                auto use = button(selected ? text("Active", "Activa") : text("Use", "Usar"), 76.f, m_accent, selected ? 60 : 200, menu_selector(ConfigsLayer::onUse));
                use->setTag(index);
                use->setPosition({ left + ROW_W - 46.f, y });
                m_rowMenu->addChild(use);
                slideIn(row, order, direction);
                slideIn(use, order, direction);
                if (m_page > 0) {
                    bool const armed = m_armed == index;
                    auto remove = button(armed ? text("Sure?", "Seguro?") : text("Delete", "Borrar"), 68.f, { 235, 90, 100 }, armed ? 180 : 40, menu_selector(ConfigsLayer::onRemove));
                    remove->setTag(index);
                    remove->setPosition({ left + ROW_W - 124.f, y });
                    m_rowMenu->addChild(remove);
                    slideIn(remove, order, direction);
                }
            }
            m_previous->setVisible(m_page > 0);
            m_next->setVisible(m_page + 1 < pages());
            status(fmt::format("{}  {} / {}", m_page == 0 ? text("Included", "Incluidas") : text("Yours", "Las tuyas"), m_page + 1, pages()));
        }

        void onUse(CCObject* sender) {
            int const index = sender->getTag();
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
            --m_page;
            m_armed = -1;
            show_page(-1.f);
        }

        void onNext(CCObject*) {
            ++m_page;
            m_armed = -1;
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
        static ConfigsLayer* create(bool spanish, ccColor3B accent, std::function<Core()> read, std::function<void(Core const&)> write) {
            auto layer = new ConfigsLayer();
            layer->m_spanish = spanish;
            layer->m_accent = accent;
            layer->m_read = std::move(read);
            layer->m_write = std::move(write);
            layer->m_animate = !Mod::get()->getSettingValue<bool>("potato-mode");
            if (layer->setup()) {
                layer->autorelease();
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
