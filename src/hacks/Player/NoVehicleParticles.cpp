#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>

namespace eclipse::hacks::Player {
    void onHideParticles(bool state) {
        // Each particle type can be toggled separately (all enabled by default).
        auto change_particles_state = [state](PlayerObject* player) {
            auto apply = [state](cocos2d::CCParticleSystemQuad* particle, char const* key) {
                if (!particle) return;
                bool selected = config::get<bool>(key, true);
                particle->setVisible(!(state && selected));
            };

            apply(player->m_playerGroundParticles, "player.novehicleparticles.drag");
            apply(player->m_ufoClickParticles, "player.novehicleparticles.ufoclick");
            apply(player->m_dashParticles, "player.novehicleparticles.dash");
            apply(player->m_robotBurstParticles, "player.novehicleparticles.burst");
            apply(player->m_trailingParticles, "player.novehicleparticles.trailing");
            apply(player->m_shipClickParticles, "player.novehicleparticles.shipclick");
            apply(player->m_vehicleGroundParticles, "player.novehicleparticles.shipdrag");
            apply(player->m_landParticles0, "player.novehicleparticles.land");
            apply(player->m_landParticles1, "player.novehicleparticles.land");
            apply(player->m_swingBurstParticles1, "player.novehicleparticles.swingburst");
            apply(player->m_swingBurstParticles2, "player.novehicleparticles.swingburst");
        };

        auto* bgl = utils::get<GJBaseGameLayer>();

        if (!bgl) return;

        if (bgl->m_player1) change_particles_state(bgl->m_player1);
        if (bgl->m_player2) change_particles_state(bgl->m_player2);
    }

    class $hack(NoParticles) {
        void init() override {
            auto tab = gui::MenuTab::find("tab.player");

            static constexpr std::pair<char const*, char const*> options[] = {
                {"player.novehicleparticles.burst", "Burst"},
                {"player.novehicleparticles.dash", "Dash"},
                {"player.novehicleparticles.drag", "Drag"},
                {"player.novehicleparticles.land", "Land"},
                {"player.novehicleparticles.shipclick", "Ship Click"},
                {"player.novehicleparticles.shipdrag", "Ship Drag"},
                {"player.novehicleparticles.swingburst", "Swing Burst"},
                {"player.novehicleparticles.trailing", "Trailing"},
                {"player.novehicleparticles.ufoclick", "UFO Click"},
            };
            for (auto const& [key, title] : options) {
                i18n::addExtra(key, title);
                config::setIfEmpty(key, true);
            }

            tab->addToggle("player.novehicleparticles")
               ->handleKeybinds()
               ->setDescription()
               ->callback(onHideParticles)
               ->addOptions([](auto opts) {
                   for (auto const& [key, title] : options) {
                       opts->addToggle(key);
                   }
               });
        }

        void update() override {
            // keep the selected particles hidden while the hack is enabled
            if (config::get<bool>("player.novehicleparticles", false))
                onHideParticles(true);
        }

        [[nodiscard]] const char* getId() const override { return "No Vehicle Particles"; }
    };

    REGISTER_HACK(NoParticles)

    class $modify(NoParticlesBGLHook, GJBaseGameLayer) {
        void createPlayer() {
            GJBaseGameLayer::createPlayer();

            onHideParticles(config::get<bool>("player.novehicleparticles", false));
        }
    };
}
