#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/UILayer.hpp>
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
            gui::MenuTab::find("tab.player")->addToggle("player.noclicklimit")->setDescription()->handleKeybinds();
        }

        void update() override {
            if (!config::get<"player.noclicklimit", bool>(false)) s_fingers.clear();
        }

        [[nodiscard]] const char* getId() const override { return "No Click Limit"; }
    };

    REGISTER_HACK(NoClickLimit)

    class $modify(NoClickLimitUIHook, UILayer) {
        ADD_HOOKS_DELEGATE("player.noclicklimit")

        bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            int id = touch->getID();
            bool others = !s_fingers.empty();
            s_fingers.insert(id);
            if (others && m_gameLayer) {
                // already holding: release and press again so the extra finger counts as a click
                m_gameLayer->queueButton(1, false, false, 0.0);
                m_gameLayer->queueButton(1, true, false, 0.0);
                return true;
            }
            return UILayer::ccTouchBegan(touch, event);
        }

        void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            s_fingers.erase(touch->getID());
            // keep holding while another finger is still down
            if (!s_fingers.empty()) return;
            UILayer::ccTouchEnded(touch, event);
        }
    };
}
