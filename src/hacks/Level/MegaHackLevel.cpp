#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/UILayer.hpp>

namespace eclipse::hacks::Level {
    static void addText(char const* id, char const* title, char const* desc) {
        i18n::addExtra(id, title);
        i18n::addExtra(fmt::format("{}.desc", id), desc);
    }

    class $hack(HidePauseButton) {
        void init() override {
            addText("level.hidepausebutton", "Hide Pause Button", "Hides the pause button but keeps it working when tapped.");
            gui::MenuTab::find("tab.level")->addToggle("level.hidepausebutton")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Hide Pause Button"; }
    };

    REGISTER_HACK(HidePauseButton)

    // Make the pause button invisible but keep it clickable (setVisible(false) would
    // disable touches, so tapping that area would click in the level instead of pausing).
    static void makeInvisible(cocos2d::CCNode* node) {
        if (!node) return;
        if (auto rgba = geode::cast::typeinfo_cast<cocos2d::CCRGBAProtocol*>(node)) rgba->setOpacity(0);
        if (auto children = node->getChildren()) {
            for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children)) {
                makeInvisible(child);
            }
        }
    }

    static void hidePauseButtonVisual(UILayer* layer, CCMenuItemSpriteExtra* button) {
        if (!button) return;
        button->setVisible(true);
        makeInvisible(button->getNormalImage());
        makeInvisible(button->getSelectedImage());
        makeInvisible(button->getDisabledImage());
    }

    class $modify(HidePauseButtonUIHook, UILayer) {
        ADD_HOOKS_DELEGATE("level.hidepausebutton")

        bool init(GJBaseGameLayer* layer) {
            if (!UILayer::init(layer)) return false;
            hidePauseButtonVisual(this, m_pauseBtn);
            return true;
        }

        void toggleMenuVisibility(bool visible) {
            UILayer::toggleMenuVisibility(visible);
            hidePauseButtonVisual(this, m_pauseBtn);
        }
    };

    class $hack(NoNewBestPopup) {
        void init() override {
            addText("level.nonewbestpopup", "No New Best Popup", "Hides the New Best popup after dying.");
            gui::MenuTab::find("tab.level")->addToggle("level.nonewbestpopup")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "No New Best Popup"; }
    };

    REGISTER_HACK(NoNewBestPopup)

    class $modify(NoNewBestPopupPLHook, PlayLayer) {
        ADD_HOOKS_DELEGATE("level.nonewbestpopup")

        void showNewBest(bool newReward, int orbs, int diamonds, bool demonKey, bool noRetry, bool noTitle) {}
    };

    class $hack(NoShake) {
        void init() override {
            addText("level.noshake", "No Shake", "Disables camera shake effects in levels.");
            gui::MenuTab::find("tab.level")->addToggle("level.noshake")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "No Shake"; }
    };

    REGISTER_HACK(NoShake)

    class $modify(NoShakeGJHook, GJBaseGameLayer) {
        ADD_HOOKS_DELEGATE("level.noshake")

        void shakeCamera(float duration, float strength, float interval) {}
    };
}
