#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/UILayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

// No Click Limit: GD only lets one finger control the player at the same time. With this
// hack every extra finger counts as its own click (release + press), and the player
// stays held until the last finger is lifted. No click counter, just no limit on touches.
namespace eclipse::hacks::Player {
    // the finger the game itself currently tracks, per screen side (0 = left, 1 = right;
    // levels that are not 2-player only use side 0)
    static cocos2d::CCTouch* s_owner[2] = {nullptr, nullptr};

    static void clearFingers() {
        for (auto& t : s_owner) {
            if (t) t->release();
            t = nullptr;
        }
    }

    class $hack(NoClickLimit) {
        void init() override {
            i18n::addExtra("player.noclicklimit", "No Click Limit");
            i18n::addExtra(
                "player.noclicklimit.desc",
                "Does not limit the taps to one finger: every extra finger on the screen counts as a click (like Always Limit Controls turned off, with any number of fingers)."
            );
            gui::MenuTab::find("tab.level")->addToggle("player.noclicklimit")->setDescription()->handleKeybinds();
        }

        void update() override {
            if (!config::get<"player.noclicklimit", bool>(false)) clearFingers();
        }

        [[nodiscard]] const char* getId() const override { return "No Click Limit"; }
    };

    REGISTER_HACK(NoClickLimit)

    class $modify(NoClickLimitUIHook, UILayer) {
        ADD_HOOKS_DELEGATE("player.noclicklimit")

        bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            bool twoPlayer = m_gameLayer && m_gameLayer->m_levelSettings && m_gameLayer->m_levelSettings->m_twoPlayerMode;
            int side = 0;
            if (twoPlayer) side = touch->getLocation().x < cocos2d::CCDirector::get()->getWinSize().width / 2.f ? 0 : 1;

            auto old = s_owner[side];
            touch->retain();
            s_owner[side] = touch;
            if (old) {
                // the game only tracks one finger per side: let it release that one first (with its own
                // side / flip handling) and then press again with the new finger -> counts as a click
                UILayer::ccTouchEnded(old, event);
                old->release();
            }
            UILayer::ccTouchBegan(touch, event);
            return true;
        }

        void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            for (auto& owner : s_owner) {
                if (owner == touch) {
                    UILayer::ccTouchEnded(touch, event);
                    owner->release();
                    owner = nullptr;
                    return;
                }
            }
            // a finger the game does not track any more: nothing to release
        }
    };

    // a respawn / pause / exit must never leave a finger behind (that kept the input held)
    class $modify(NoClickLimitPlayHook, PlayLayer) {
        ADD_HOOKS_DELEGATE("player.noclicklimit")

        void resetLevel() {
            clearFingers();
            PlayLayer::resetLevel();
            this->handleButton(false, 1, true);
            this->handleButton(false, 1, false);
        }

        void pauseGame(bool p0) {
            clearFingers();
            PlayLayer::pauseGame(p0);
        }

        void onQuit() {
            clearFingers();
            PlayLayer::onQuit();
        }
    };
}
