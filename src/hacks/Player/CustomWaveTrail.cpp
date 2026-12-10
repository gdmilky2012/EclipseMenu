#include <algorithm>
#include <cmath>
#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/HardStreak.hpp>

using namespace geode::prelude;

namespace eclipse::hacks::Player {

    static cocos2d::CCDrawNode* s_currentStreak = nullptr;
    static cocos2d::CCDrawNode* s_currentStreak2 = nullptr;

    class $hack(CustomWaveTrail) {
        void init() override {
            auto tab = gui::MenuTab::find("tab.player");

            config::setIfEmpty("player.customwavetrail.pulse", true);
            config::setIfEmpty("player.customwavetrail.scale", 1.f);
            config::setIfEmpty("player.customwavetrail.speed", 0.5f);
            config::setIfEmpty("player.customwavetrail.saturation", 100.f);
            config::setIfEmpty("player.customwavetrail.value", 100.f);
            config::setIfEmpty("player.customwavetrail.color", gui::Colors::WHITE);
            config::setIfEmpty("player.customwavetrail.outline.color", gui::Colors::BLACK);
            config::setIfEmpty("player.customwavetrail.outline.stroke", 2.f);
            config::setIfEmpty("player.customwavetrail.outline.blur", 0);

            tab->addToggle("player.customwavetrail")->handleKeybinds()->setDescription()
               ->addOptions([](auto options) {
                   options->addToggle("player.customwavetrail.pulse");
                   options->addInputFloat("player.customwavetrail.scale", 0.f, 25.f, "%.2f");
                   options->addToggle("player.customwavetrail.rainbow")->addOptions([](auto opt) {
                       opt->addInputFloat("player.customwavetrail.speed", 0.f, FLT_MAX, "%.2f");
                       opt->addInputFloat("player.customwavetrail.saturation", 0.f, 100.f, "%.2f");
                       opt->addInputFloat("player.customwavetrail.value", 0.f, 100.f, "%.2f");
                   });
                   options->addToggle("player.customwavetrail.customcolor")->addOptions([](auto opt) {
                       opt->addColorComponent("player.customwavetrail.color");
                   });
                   options->addToggle("player.customwavetrail.outline")->addOptions([](auto opt) {
                       opt->addInputFloat("player.customwavetrail.outline.stroke", 0.f, 10.f, "%.2f");
                       opt->addInputInt("player.customwavetrail.outline.blur", 0, 32);
                       opt->addColorComponent("player.customwavetrail.outline.color");
                   });
               });
        }

        [[nodiscard]] const char* getId() const override { return "Custom Wave Trail"; }
    };

    REGISTER_HACK(CustomWaveTrail)

    class $modify(WaveTrailSizePLHook, PlayLayer) {
        ADD_HOOKS_DELEGATE("player.customwavetrail.outline")
        void resetLevel() {
            s_currentStreak = nullptr;
            s_currentStreak2 = nullptr;
            PlayLayer::resetLevel();
        }
    };

    class $modify(WaveTrailSizeHSHook, HardStreak) {
        ADD_HOOKS_DELEGATE("player.customwavetrail")

        struct Fields {
            float m_oldPulseSize = 0.f;
        };

        void updateStroke(float dt) {
            if (config::get<"player.customwavetrail.rainbow", bool>(false)) {
                auto speed = config::get<"player.customwavetrail.speed", double>(0.5f);
                auto saturation = config::get<"player.customwavetrail.saturation", double>(100.f);
                auto value = config::get<"player.customwavetrail.value", double>(100.f);
                this->setColor(utils::getRainbowColor(speed / 10.f, saturation / 100.f, value / 100.f).toCCColor3B());
            } else if (config::get<"player.customwavetrail.customcolor", bool>(false)) {
                auto color = config::get<"player.customwavetrail.color", gui::Color>(gui::Colors::WHITE);
                this->setColor(color.toCCColor3B());
                this->setOpacity(static_cast<GLubyte>(color.a * 255.f));
            }

            auto pulse = config::get<"player.customwavetrail.pulse", bool>(true);
            auto scale = config::get<"player.customwavetrail.scale", double>(1.f);

            if (pulse) {
                auto& [oldPulseSize] = *m_fields.self();
                if (oldPulseSize != m_pulseSize) {
                    m_pulseSize *= scale;
                    oldPulseSize = m_pulseSize;
                }
            } else {
                m_pulseSize = scale;
            }

            if (s_currentStreak == nullptr || s_currentStreak2 == nullptr) {
                if (auto PL = utils::get<PlayLayer>()) {
                    if (PL->m_player1 && s_currentStreak == nullptr) {
                        if (this == PL->m_player1->m_waveTrail) {
                            s_currentStreak = this;
                            PL->m_player1->m_waveTrail->updateStroke(dt);
                        }
                    }
                    if (PL->m_player2 && s_currentStreak2 == nullptr) {
                        if (this == PL->m_player2->m_waveTrail) {
                            s_currentStreak2 = this;
                            PL->m_player2->m_waveTrail->updateStroke(dt);
                        }
                    }
                }
            }

            HardStreak::updateStroke(dt);
        }
    };

    // The outline is drawn from HardStreak::appendQuad (the trail adds one quad per
    // segment). It used to hook CCDrawNode::drawPolygon, which the trail does not
    // call on every platform (Android): there the outline never appeared.
    class $modify(WaveTrailStrokeHSHook, HardStreak) {
        ADD_HOOKS_DELEGATE("player.customwavetrail.outline")

        void appendQuad(cocos2d::CCPoint const* vertices, cocos2d::ccColor4F const& color) {
            if ((color.r == 1.F && color.g == 1.F && color.b == 1.F && color.a != 1.F) ||
                ((s_currentStreak != this) && (s_currentStreak2 != this))) {
                HardStreak::appendQuad(vertices, color);
                return;
            }

            auto outlineColor = config::get<"player.customwavetrail.outline.color", gui::Color>(gui::Colors::BLACK);
            auto width = static_cast<float>(config::get<"player.customwavetrail.outline.stroke", double>(2.F));

            this->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
            this->setZOrder(-1);

            // Find the two long edges by position, not by the order of the points:
            // the two points on the left and the two on the right; the lower left
            // is connected to the lower right, the upper left to the upper right.
            // (Reading the order wrongly drew lines inside the trail.)
            CCPoint pts[4] = {vertices[0], vertices[1], vertices[2], vertices[3]};
            std::sort(pts, pts + 4, [](CCPoint const& a, CCPoint const& b) { return a.x < b.x; });
            CCPoint leftLow = pts[0], leftHigh = pts[1], rightLow = pts[2], rightHigh = pts[3];
            if (leftLow.y > leftHigh.y) std::swap(leftLow, leftHigh);
            if (rightLow.y > rightHigh.y) std::swap(rightLow, rightHigh);

            auto drawEdges = [&](float layerWidth, cocos2d::ccColor4F const& edgeColor) {
                float offset = layerWidth + (layerWidth / 4.f);
                this->drawSegment({leftLow.x, leftLow.y - offset}, {rightLow.x, rightLow.y - offset}, layerWidth, edgeColor);
                this->drawSegment({leftHigh.x, leftHigh.y + offset}, {rightHigh.x, rightHigh.y + offset}, layerWidth, edgeColor);
            };

            const int glowLayers = config::get<"player.customwavetrail.outline.blur", int>(0);
            if (glowLayers == 0) {
                drawEdges(width, outlineColor);
            } else {
                for (int i = 0; i < glowLayers; i++) {
                    float layerWidth = width * (1.0f + (i * 0.8f));
                    float opacity = std::max({0.05f, 0.8f * static_cast<float>(std::pow(0.7f, i))});
                    auto glowColor = outlineColor;
                    glowColor.a *= opacity;
                    drawEdges(layerWidth, glowColor);
                }
            }
            HardStreak::appendQuad(vertices, color);
        }
    };
}
