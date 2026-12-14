#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/UILayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>
#include <map>

// No Click Limit: GD only lets one finger control the player at the same time. With this
// hack every extra finger counts as its own click (release + press), and the player
// stays held until the last finger is lifted. No click counter, just no limit on touches.
namespace eclipse::hacks::Player {
    // finger bookkeeping: touch id -> side (0 = left, 1 = right; levels that are not 2-player only use 0)
    static std::map<int, int> s_touches;
    // the finger the game itself knows (its first one) per side, -1 = none
    static int s_owner[2] = {-1, -1};
    // the touch object the game knows for that owner (kept alive until the game got its "ended")
    static cocos2d::CCTouch* s_ownerTouch[2] = {nullptr, nullptr};
    // which player the game gave to a side (true = player 1), learned from the game's own first press
    static int s_sidePlayer[2] = {-1, -1};
    static int s_pendingSide = -1;
    static bool s_ownCall = false;

    static void clearFingers() {
        s_touches.clear();
        for (auto& t : s_ownerTouch) {
            if (t) t->release();
            t = nullptr;
        }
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
            // platformer levels: the lower-left corner is the move (arrow) area, which the game handles
            // itself. The rest of the left half is a jump area (it only reacts to a 2nd finger in the
            // game), so that one is handled here, like the right half.
            bool platLeftJump = false;
            if (m_gameLayer && m_gameLayer->m_isPlatformer) {
                auto loc = touch->getLocation();
                auto ws = cocos2d::CCDirector::get()->getWinSize();
                if (loc.x < ws.width / 2.f) {
                    bool walkArea = loc.x < ws.width * 0.33f && loc.y < ws.height * 0.5f;
                    if (walkArea) return UILayer::ccTouchBegan(touch, event);
                    platLeftJump = true;
                }
            }
            int side = 0;
            if (twoPlayer) side = touch->getLocation().x < cocos2d::CCDirector::get()->getWinSize().width / 2.f ? 0 : 1;
            int id = touch->getID();

            // a touch id that is still registered means its "ended" never reached us: forget it
            // (otherwise a ghost finger keeps the side held and later fingers are mishandled)
            if (auto old = s_touches.find(id); old != s_touches.end()) {
                int oldSide = old->second;
                s_touches.erase(old);
                if (s_owner[oldSide] == id) {
                    if (s_ownerTouch[oldSide]) s_ownerTouch[oldSide]->release();
                    s_ownerTouch[oldSide] = nullptr;
                    s_owner[oldSide] = -1;
                }
            }
            s_touches[id] = side;

            if (platLeftJump) {
                // no finger owned by the game: every finger here is a press of its own
                sendButton(m_gameLayer, side, false);
                sendButton(m_gameLayer, side, true);
                return true;
            }

            if (s_owner[side] == -1) {
                // the first finger of this side: the game handles it (and tells us which player it is)
                s_owner[side] = id;
                touch->retain();
                s_ownerTouch[side] = touch;
                s_pendingSide = side;
                bool ok = UILayer::ccTouchBegan(touch, event);
                if (!ok) {
                    // the game refused this finger (it will never get an "ended"): do not track it
                    s_touches.erase(id);
                    s_owner[side] = -1;
                    s_ownerTouch[side]->release();
                    s_ownerTouch[side] = nullptr;
                    s_pendingSide = -1;
                    // still count it as a click of its own
                    sendButton(m_gameLayer, side, false);
                    sendButton(m_gameLayer, side, true);
                    s_touches[id] = side;
                    return true;
                }
                return true;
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

            // other fingers of this side are still down: keep holding. The finger the game knows
            // gets its "ended" only when the last finger of the side is lifted, so a lifted finger
            // never cancels a press of another finger.
            for (auto const& entry : s_touches) {
                if (entry.second == side) return;
            }

            if (s_owner[side] != -1 && s_ownerTouch[side]) {
                auto owner = s_ownerTouch[side];
                UILayer::ccTouchEnded(owner, event);
                owner->release();
                s_ownerTouch[side] = nullptr;
            }
            s_owner[side] = -1;
            // make sure nothing stays held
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

    // iOS cancels every touch at once (for example when a 6th finger lands): nothing may stay held.
    // This hooks the dispatcher (the same way Show Taps does) instead of UILayer::ccTouchCancelled.
    class $modify(NoClickLimitCancelHook, cocos2d::CCTouchDispatcher) {
        ADD_HOOKS_DELEGATE("player.noclicklimit")

        void touches(cocos2d::CCSet* touches, cocos2d::CCEvent* event, unsigned int touchType) {
            CCTouchDispatcher::touches(touches, event, touchType);
            if (touchType != cocos2d::CCTOUCHCANCELLED) return;

            bool any = !s_touches.empty() || s_owner[0] != -1 || s_owner[1] != -1;
            if (!any) return;
            if (auto layer = PlayLayer::get()) {
                sendButton(layer, 0, false);
                sendButton(layer, 1, false);
            }
            clearFingers();
        }
    };
}
