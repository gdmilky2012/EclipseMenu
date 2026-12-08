#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/UILayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <set>

// No Click Limit: GD only lets one finger control the player at the same time. With this
// hack every extra finger counts as its own click (release + press), and the player
// stays held until the last finger is lifted. No click counter, just no limit on touches.
namespace eclipse::hacks::Player {
    static std::set<int> s_fingers;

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
            if (!config::get<"player.noclicklimit", bool>(false)) s_fingers.clear();
        }

        [[nodiscard]] const char* getId() const override { return "No Click Limit"; }
    };

    REGISTER_HACK(NoClickLimit)

    // press / release for the player(s) the way the game's own touch does it
    static void sendButton(GJBaseGameLayer* layer, bool down) {
        if (!layer) return;
        layer->handleButton(down, 1, true);
        if (layer->m_gameState.m_isDualMode && layer->m_levelSettings && !layer->m_levelSettings->m_twoPlayerMode) {
            layer->handleButton(down, 1, false);
        }
    }

    class $modify(NoClickLimitUIHook, UILayer) {
        ADD_HOOKS_DELEGATE("player.noclicklimit")

        bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            bool others = !s_fingers.empty();
            s_fingers.insert(touch->getID());
            if (others && m_gameLayer) {
                // the game ignores the extra finger: release and press again so it counts as a click
                sendButton(m_gameLayer, false);
                sendButton(m_gameLayer, true);
                return true;
            }
            return UILayer::ccTouchBegan(touch, event);
        }

        void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            s_fingers.erase(touch->getID());
            UILayer::ccTouchEnded(touch, event);
            // the game does not know about the extra fingers, so its own release can be missing: always release
            if (m_gameLayer) sendButton(m_gameLayer, false);
        }
    };

    // a respawn / pause / exit must never leave a finger behind (that kept the input held)
    class $modify(NoClickLimitPlayHook, PlayLayer) {
        ADD_HOOKS_DELEGATE("player.noclicklimit")

        void resetLevel() {
            s_fingers.clear();
            PlayLayer::resetLevel();
            this->handleButton(false, 1, true);
            this->handleButton(false, 1, false);
        }

        void pauseGame(bool p0) {
            s_fingers.clear();
            PlayLayer::pauseGame(p0);
        }

        void onQuit() {
            s_fingers.clear();
            PlayLayer::onQuit();
        }
    };
}
