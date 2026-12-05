#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/modify/PauseLayer.hpp>

namespace eclipse::hacks::Level {
    class $hack(ConfirmExit) {
        void init() override {
            i18n::addExtra("level.confirmexit", "Confirm Exit");
            i18n::addExtra("level.confirmexit.desc", "Asks for confirmation before exiting a level from the pause menu.");

            auto tab = gui::MenuTab::find("tab.level");
            config::setIfEmpty("level.confirmexit", false);
            tab->addToggle("level.confirmexit")->handleKeybinds()->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Confirm Exit"; }
    };

    REGISTER_HACK(ConfirmExit)

    class $modify(ConfirmExitPauseLayerHook, PauseLayer) {
        ADD_HOOKS_DELEGATE("level.confirmexit")

        struct Fields {
            bool m_isPopupVisible = false;
        };

        void onQuit(cocos2d::CCObject* sender) {
            if (m_fields->m_isPopupVisible) {
                PauseLayer::onQuit(sender);
                return;
            }

            geode::createQuickPopup(
                "Exit Level",
                "Are you sure you want to <cr>exit</c> the level?",
                "Cancel", "Exit",
                [this, sender](auto, bool btn2) {
                    if (btn2) {
                        m_fields->m_isPopupVisible = true;
                        PauseLayer::onQuit(sender);
                        m_fields->m_isPopupVisible = false;
                    }
                }
            );
        }
    };
}
