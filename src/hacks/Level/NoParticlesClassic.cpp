#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>

namespace eclipse::hacks::Level {
    // Turns off every particle at once: level particles, plus the particles that
    // come from the player (dragging on the ground, ship / ufo / dash / land, etc.)
    static void setClassicParticlesHidden(bool hidden) {
        auto* gjbgl = utils::get<GJBaseGameLayer>();
        if (!gjbgl) return;

        auto setVisibleAll = [hidden](cocos2d::CCParticleSystemQuad* particle) {
            if (particle) particle->setVisible(!hidden);
        };

        for (auto* player : {gjbgl->m_player1, gjbgl->m_player2}) {
            if (!player) continue;
            setVisibleAll(player->m_playerGroundParticles);
            setVisibleAll(player->m_trailingParticles);
            setVisibleAll(player->m_shipClickParticles);
            setVisibleAll(player->m_vehicleGroundParticles);
            setVisibleAll(player->m_ufoClickParticles);
            setVisibleAll(player->m_robotBurstParticles);
            setVisibleAll(player->m_dashParticles);
            setVisibleAll(player->m_swingBurstParticles1);
            setVisibleAll(player->m_swingBurstParticles2);
            setVisibleAll(player->m_landParticles0);
            setVisibleAll(player->m_landParticles1);
        }

        setVisibleAll(gjbgl->m_glitterParticles);

        for (const auto& [name, array] : geode::cocos::CCDictionaryExt<std::string_view, cocos2d::CCArray*>{gjbgl->m_particlesDict}) {
            for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{array}) {
                setVisibleAll(particle);
            }
        }

        for (const auto& [name, array] : geode::cocos::CCDictionaryExt<std::string_view, cocos2d::CCArray*>{gjbgl->m_claimedParticles}) {
            for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{array}) {
                setVisibleAll(particle);
            }
        }

        for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{gjbgl->m_unclaimedParticles}) {
            setVisibleAll(particle);
        }

        for (const auto& [name, array] : geode::cocos::CCDictionaryExt<std::string_view, cocos2d::CCArray*>{gjbgl->m_customParticles}) {
            for (const auto& particle : geode::cocos::CCArrayExt<cocos2d::CCParticleSystemQuad*>{array}) {
                setVisibleAll(particle);
            }
        }
    }

    class $hack(NoParticlesClassic) {
        void init() override {
            i18n::addExtra("level.noparticlesclassic", "No Particles Classic");
            i18n::addExtra(
                "level.noparticlesclassic.desc",
                "Turns off all particles at once, including the particles from the player dragging on the ground and from ships."
            );

            gui::MenuTab::find("tab.level")->addToggle("level.noparticlesclassic")
                ->setDescription()->handleKeybinds()
                ->callback([](bool enabled) { setClassicParticlesHidden(enabled); });
        }

        void update() override {
            if (config::get<bool>("level.noparticlesclassic", false))
                setClassicParticlesHidden(true);
        }

        [[nodiscard]] const char* getId() const override { return "No Particles Classic"; }
    };

    REGISTER_HACK(NoParticlesClassic)

    class $modify(NoParticlesClassicGJHook, GJBaseGameLayer) {
        ENABLE_SAFE_HOOKS_ALL()

        cocos2d::CCParticleSystemQuad* spawnParticle(char const* plist, int zOrder, cocos2d::tCCPositionType positionType, cocos2d::CCPoint position) {
            if (config::get<bool>("level.noparticlesclassic", false))
                return nullptr;

            return GJBaseGameLayer::spawnParticle(plist, zOrder, positionType, position);
        }
    };
}
