#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/UILayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <map>

// No Click Limit: GD only lets one finger control the player at the same time. With this
// hack every extra finger counts as its own click (release + press), and the player
// stays held until the last finger is lifted. No click counter, just no limit on touches.
namespace eclipse::hacks::Player {
    // finger bookkeeping: touch id -> side (0 = left, 1 = right; levels that are not 2-player only use 0)
    static std::map<int, int> s_touches;
    // the finger the game itself knows (its first one) per side, -1 = none
    static int s_owner[2] = {-1, -1};
    // which player the game gave to a side (true = player 1), learned from the game's own first press
    static int s_sidePlayer[2] = {-1, -1};
    static int s_pendingSide = -1;
    static bool s_ownCall = false;

    static void clearFingers() {
        s_touches.clear();
        s_owner[0] = s_owner[1] = -1;
        s_sidePlayer[0] = s_sidePlayer[1] = -1;
        s_pendingSide = -1;
    }

    static void sendButton(GJBaseGameLayer* layer, int side, bool down) {
        if (!layer) return;
        bool twoPlayer = layer->m_levelSettings && layer->m_levelSettings->m_twoPlayerMode;
        s_ownCall = true;
        if (twoPlayer) {
            bool p1 = s_sidePlayer[side] != -1 ? s_sidePlayer[side] == 1 : side == 0;
            layer->handleButton(down, 1, p1);
        } else {
            layer->handleButton(down, 1, true);
            if (layer->m_gameState.m_isDualMode) layer->handleButton(down, 1, false);
        }
        s_ownCall = false;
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
            int id = touch->getID();
            s_touches[id] = side;

            if (s_owner[side] == -1) {
                // the first finger of this side: the game handles it (and tells us which player it is)
                s_owner[side] = id;
                s_pendingSide = side;
                return UILayer::ccTouchBegan(touch, event);
            }
            // an extra finger: the game would ignore it, so click for it ourselves
            sendButton(m_gameLayer, side, false);
            sendButton(m_gameLayer, side, true);
            return true;
        }

        void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            int id = touch->getID();
            auto it = s_touches.find(id);
            if (it == s_touches.end()) {
                UILayer::ccTouchEnded(touch, event);
                return;
            }
            int side = it->second;
            s_touches.erase(it);
            if (s_owner[side] == id) {
                s_owner[side] = -1;
                UILayer::ccTouchEnded(touch, event);
            }
            // every finger that is lifted releases the button (nothing may stay held)
            sendButton(m_gameLayer, side, false);
        }
    };

    class $modify(NoClickLimitBaseHook, GJBaseGameLayer) {
        ADD_HOOKS_DELEGATE("player.noclicklimit")

        void handleButton(bool down, int button, bool isPlayer1) {
            if (!s_ownCall && down && button == 1 && s_pendingSide != -1) {
                s_sidePlayer[s_pendingSide] = isPlayer1 ? 1 : 0;
                s_pendingSide = -1;
            }
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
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
