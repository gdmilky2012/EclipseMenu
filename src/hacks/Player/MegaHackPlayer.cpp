#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/modify/PlayerObject.hpp>

namespace eclipse::hacks::Player {
    static void addText(char const* id, char const* title, char const* desc) {
        i18n::addExtra(id, title);
        i18n::addExtra(fmt::format("{}.desc", id), desc);
    }

    class $hack(NoDashFire) {
        void init() override {
            addText("player.nodashfire", "No Dash Fire", "Hides the fire shown when dashing with a dash orb.");
            gui::MenuTab::find("tab.player")->addToggle("player.nodashfire")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "No Dash Fire"; }
    };

    REGISTER_HACK(NoDashFire)

    class $modify(NoDashFirePOHook, PlayerObject) {
        ADD_HOOKS_DELEGATE("player.nodashfire")

        void update(float dt) override {
            PlayerObject::update(dt);
            if (m_dashFireSprite) m_dashFireSprite->setVisible(false);
        }
    };

    class $hack(NoSwingFire) {
        void init() override {
            addText("player.noswingfire", "No Swing Fire", "Hides the fire effect of the swing copter.");
            gui::MenuTab::find("tab.player")->addToggle("player.noswingfire")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "No Swing Fire"; }
    };

    REGISTER_HACK(NoSwingFire)

    class $modify(NoSwingFirePOHook, PlayerObject) {
        ADD_HOOKS_DELEGATE("player.noswingfire")

        void update(float dt) override {
            PlayerObject::update(dt);
            if (m_swingFireMiddle) m_swingFireMiddle->setVisible(false);
            if (m_swingFireBottom) m_swingFireBottom->setVisible(false);
            if (m_swingFireTop) m_swingFireTop->setVisible(false);
        }
    };

    class $hack(NoWaveTrail) {
        void init() override {
            addText("player.nowavetrail", "No Wave Trail", "Hides the wave trail completely.");
            gui::MenuTab::find("tab.player")->addToggle("player.nowavetrail")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "No Wave Trail"; }
    };

    REGISTER_HACK(NoWaveTrail)

    class $modify(NoWaveTrailPOHook, PlayerObject) {
        ADD_HOOKS_DELEGATE("player.nowavetrail")

        void update(float dt) override {
            PlayerObject::update(dt);
            if (m_waveTrail) m_waveTrail->setVisible(false);
        }
    };
}
