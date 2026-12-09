#include <functional>
#include <algorithm>
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/ui/Popup.hpp>
#include <Geode/modify/EndLevelLayer.hpp>

#include "../Player/NoclipStats.hpp"

namespace eclipse::hacks::Global {
    namespace noclipstats {
        // merges ranges that touch/overlap and sorts them
        static std::vector<std::pair<float, float>> mergedRanges() {
            auto ranges = Player::NoclipStats::ranges();
            std::sort(ranges.begin(), ranges.end());
            std::vector<std::pair<float, float>> out;
            for (auto const& r : ranges) {
                if (!out.empty() && r.first <= out.back().second + 0.05f) {
                    out.back().second = std::max(out.back().second, r.second);
                } else {
                    out.push_back(r);
                }
            }
            return out;
        }

        class NoclipPopup : public geode::Popup {
        protected:
            bool init() {
                constexpr float W = 300.f;
                constexpr float H = 250.f;
                if (!Popup::init(W, H)) return false;
                this->setTitle("Noclip");

                auto ranges = mergedRanges();

                // progress bar with the red death ticks
                constexpr float barW = 240.f;
                float barX = (W - barW) / 2.f;
                float barY = H - 70.f;
                auto back = cocos2d::CCLayerColor::create({0, 0, 0, 160}, barW, 14.f);
                back->setPosition({barX, barY});
                m_mainLayer->addChild(back);
                auto fill = cocos2d::CCLayerColor::create({90, 220, 90, 255}, barW - 4.f, 10.f);
                fill->setPosition({barX + 2.f, barY + 2.f});
                m_mainLayer->addChild(fill);
                for (auto const& [from, to] : ranges) {
                    float x = barX + 2.f + (barW - 4.f) * std::clamp(from, 0.f, 100.f) / 100.f;
                    float w = std::max(2.f, (barW - 4.f) * (std::clamp(to, 0.f, 100.f) - std::clamp(from, 0.f, 100.f)) / 100.f);
                    auto tick = cocos2d::CCLayerColor::create({255, 40, 40, 255}, w, 10.f);
                    tick->setPosition({x, barY + 2.f});
                    m_mainLayer->addChild(tick);
                }

                // list of ranges (two columns, at most 12 shown)
                if (ranges.empty()) {
                    auto none = cocos2d::CCLabelBMFont::create("No deaths", "bigFont.fnt");
                    none->setScale(0.5f);
                    none->setPosition({W / 2.f, H / 2.f - 20.f});
                    m_mainLayer->addChild(none);
                } else {
                    size_t shown = std::min<size_t>(ranges.size(), 12);
                    for (size_t i = 0; i < shown; i++) {
                        auto text = ranges[i].second - ranges[i].first < 0.005f
                            ? fmt::format("{:.2f}%", ranges[i].first)
                            : fmt::format("{:.2f}% - {:.2f}%", ranges[i].first, ranges[i].second);
                        auto label = cocos2d::CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
                        label->setScale(0.38f);
                        label->setPosition({W / 2.f, H - 105.f - static_cast<float>(i) * 11.f});
                        m_mainLayer->addChild(label);
                    }
                    if (ranges.size() > shown) {
                        auto more = cocos2d::CCLabelBMFont::create(fmt::format("+{} more", ranges.size() - shown).c_str(), "chatFont.fnt");
                        more->setScale(0.7f);
                        more->setPosition({W / 2.f, 22.f});
                        m_mainLayer->addChild(more);
                    }
                }
                return true;
            }

        public:
            static NoclipPopup* create() {
                auto ret = new NoclipPopup();
                if (ret->init()) {
                    ret->autorelease();
                    return ret;
                }
                delete ret;
                return nullptr;
            }
        };
    }

    class $hack(EndscreenNoclipStats) {
        void init() override {
            i18n::addExtra("global.endscreennoclipstats", "Endscreen Noclip Stats");
            i18n::addExtra(
                "global.endscreennoclipstats.desc",
                "Shows your noclip accuracy under the deaths on the level complete screen. Tap it to see where you died."
            );

            config::setIfEmpty("global.endscreennoclipstats", true);
            gui::MenuTab::find("tab.global")->addToggle("global.endscreennoclipstats")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Endscreen Noclip Stats"; }
    };

    REGISTER_HACK(EndscreenNoclipStats)

    class $modify(EndscreenNoclipStatsELLHook, EndLevelLayer) {
        ADD_HOOKS_DELEGATE("global.endscreennoclipstats")

        void customSetup() override {
            EndLevelLayer::customSetup();

            auto deaths = config::getTemp<int>("noclipDeaths", 0);
            if (!config::get<bool>("player.noclip", false) && deaths <= 0) return;

            auto accuracy = config::getTemp<double>("noclipAccuracy", 100.0);

            // find the lowest stat line (Attempts/Jumps/Time/StartPos/Deaths) anywhere in the layer
            // (they can be nested) and go right under it
            cocos2d::CCLabelBMFont* anchor = nullptr;
            float anchorWorldY = 1e9f;
            std::function<void(cocos2d::CCNode*)> scan = [&](cocos2d::CCNode* node) {
                if (!node || !node->getChildren()) return;
                for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(node->getChildren())) {
                    if (auto l = geode::cast::typeinfo_cast<cocos2d::CCLabelBMFont*>(child)) {
                        std::string text = l->getString();
                        for (char const* prefix : {"Attempts", "Jumps", "Time", "StartPos", "Start Pos", "Deaths"}) {
                            if (text.rfind(prefix, 0) == 0) {
                                float y = l->getParent()->convertToWorldSpace(l->getPosition()).y;
                                if (!anchor || y < anchorWorldY) {
                                    anchor = l;
                                    anchorWorldY = y;
                                }
                            }
                        }
                    }
                    scan(child);
                }
            };
            scan(m_mainLayer);

            auto label = cocos2d::CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
                        label->setScale(0.38f);
                        label->setPosition({W / 2.f, H - 105.f - static_cast<float>(i) * 11.f});
                        m_mainLayer->addChild(label);
                    }
                    if (ranges.size() > shown) {
                        auto more = cocos2d::CCLabelBMFont::create(fmt::format("+{} more", ranges.size() - shown).c_str(), "chatFont.fnt");
                        more->setScale(0.7f);
                        more->setPosition({W / 2.f, 22.f});
                        m_mainLayer->addChild(more);
                    }
                }
                return true;
            }

        public:
            static NoclipPopup* create() {
                auto ret = new NoclipPopup();
                if (ret->init()) {
                    ret->autorelease();
                    return ret;
                }
                delete ret;
                return nullptr;
            }
        };
    }

    class $hack(EndscreenNoclipStats) {
        void init() override {
            i18n::addExtra("global.endscreennoclipstats", "Endscreen Noclip Stats");
            i18n::addExtra(
                "global.endscreennoclipstats.desc",
                "Shows your noclip accuracy under the deaths on the level complete screen. Tap it to see where you died."
            );

            config::setIfEmpty("global.endscreennoclipstats", true);
            gui::MenuTab::find("tab.global")->addToggle("global.endscreennoclipstats")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Endscreen Noclip Stats"; }
    };

    REGISTER_HACK(EndscreenNoclipStats)

    class $modify(EndscreenNoclipStatsELLHook, EndLevelLayer) {
        ADD_HOOKS_DELEGATE("global.endscreennoclipstats")

        void customSetup() override {
            EndLevelLayer::customSetup();

            auto deaths = config::getTemp<int>("noclipDeaths", 0);
            if (!config::get<bool>("player.noclip", false) && deaths <= 0) return;

            auto accuracy = config::getTemp<double>("noclipAccuracy", 100.0);

            // find the lowest stat line (Attempts/Jumps/Time/StartPos/Deaths) and go right under it
            cocos2d::CCNode* anchor = nullptr;
            if (m_mainLayer) {
                for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(m_mainLayer->getChildren())) {
                    if (auto l = geode::cast::typeinfo_cast<cocos2d::CCLabelBMFont*>(child)) {
                        std::string text = l->getString();
                        for (char const* prefix : {"Attempts", "Jumps", "Time", "StartPos", "Start Pos", "Deaths"}) {
                            if (text.rfind(prefix, 0) == 0) {
                                if (!anchor || l->getPositionY() < anchor->getPositionY()) anchor = l;
                            }
                        }
                    }
                }
            }

            auto label = cocos2d::CCLabelBMFont::create(
                fmt::format("Noclip: {:.2f}%", accuracy).c_str(), "goldFont.fnt"
            );
            label->setScale(0.6f);
            auto button = CCMenuItemSpriteExtra::create(
                label, this, menu_selector(EndscreenNoclipStatsELLHook::onNoclipStats)
            );
            button->setID("noclip-stats-button"_spr);

            auto menu = m_mainLayer->getChildByID("button-menu");
            if (!menu) menu = m_mainLayer->getChildByType<cocos2d::CCMenu>(1);
            if (!menu) return;

            cocos2d::CCPoint world = anchor
                ? cocos2d::CCPoint{
                      m_mainLayer->convertToWorldSpace({m_mainLayer->getContentWidth() / 2.f, 0.f}).x,
                      anchorWorldY - anchor->getScaledContentSize().height / 2.f - 14.f
                  }
                : m_mainLayer->convertToWorldSpace({m_mainLayer->getContentWidth() / 2.f, m_mainLayer->getContentHeight() / 2.f - 20.f});
            button->setPosition(menu->convertToNodeSpace(world));
            menu->addChild(button);
        }

        void onNoclipStats(cocos2d::CCObject*) {
            if (auto popup = noclipstats::NoclipPopup::create()) popup->show();
        }
    };
}
