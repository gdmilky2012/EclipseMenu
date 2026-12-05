#include <map>
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/modify/EndLevelLayer.hpp>

#include "../Player/NoclipStats.hpp"

namespace eclipse::hacks::Global {
    class $hack(EndscreenNoclipStats) {
        void init() override {
            i18n::addExtra("global.endscreennoclipstats", "Endscreen Noclip Stats");
            i18n::addExtra(
                "global.endscreennoclipstats.desc",
                "Shows your noclip accuracy on the level complete screen. Tap it to see how many times and where you died."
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

            // only useful when noclip was used
            auto deaths = config::getTemp<int>("noclipDeaths", 0);
            if (!config::get<bool>("player.noclip", false) && deaths <= 0) return;

            auto accuracy = config::getTemp<double>("noclipAccuracy", 100.0);
            auto sprite = ButtonSprite::create(
                fmt::format("{:.2f}%", accuracy).c_str(), 70, true, "goldFont.fnt", "GJ_button_01.png", 25.f, 0.6f
            );
            auto button = CCMenuItemSpriteExtra::create(
                sprite, this, menu_selector(EndscreenNoclipStatsELLHook::onNoclipStats)
            );
            button->setID("noclip-stats-button"_spr);
            button->setPosition({168.f, 90.f});

            auto menu = m_mainLayer->getChildByID("button-menu");
            if (!menu) menu = m_mainLayer->getChildByType<cocos2d::CCMenu>(1);
            if (menu) menu->addChild(button);
        }

        void onNoclipStats(cocos2d::CCObject*) {
            auto accuracy = config::getTemp<double>("noclipAccuracy", 100.0);
            auto deaths = config::getTemp<int>("noclipDeaths", 0);

            std::map<int, int> perPercent; // percent -> number of deaths there
            for (auto percent : Player::NoclipStats::deathPercents()) {
                perPercent[static_cast<int>(percent)]++;
            }

            std::string where;
            for (auto const& [percent, count] : perPercent) {
                if (!where.empty()) where += ", ";
                where += count > 1 ? fmt::format("{}% (x{})", percent, count) : fmt::format("{}%", percent);
            }
            if (where.empty()) where = "-";

            FLAlertLayer::create(
                "Noclip Stats",
                fmt::format(
                    "<cy>Accuracy:</c> {:.2f}%\n<cr>Deaths:</c> {}\n<cg>Died at:</c> {}",
                    accuracy, deaths, where
                ),
                "OK"
            )->show();
        }
    };
}
