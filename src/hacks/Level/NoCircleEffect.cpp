#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/modify/CCCircleWave.hpp>

namespace eclipse::hacks::Level {
    class $hack(NoCircleEffect) {
        void init() override {
            i18n::addExtra("level.nocircleeffect", "No Circle Effect");
            i18n::addExtra("level.nocircleeffect.desc", "Hides the expanding circle effects (portals, orbs, death, etc.).");

            gui::MenuTab::find("tab.level")->addToggle("level.nocircleeffect")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "No Circle Effect"; }
    };

    REGISTER_HACK(NoCircleEffect)

    class $modify(NoCircleEffectHook, CCCircleWave) {
        ADD_HOOKS_DELEGATE("level.nocircleeffect")

        void draw() {}
    };
}
