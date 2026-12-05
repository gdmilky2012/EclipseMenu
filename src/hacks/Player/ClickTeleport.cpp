#include <imgui.h>
#include <numbers>
#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/components/keybind.hpp>
#include <modules/hack/hack.hpp>
#include <modules/keybinds/manager.hpp>

#ifndef GEODE_IS_MOBILE

namespace eclipse::hacks::Player {
    constexpr double degToRad(double degrees) {
        return degrees * std::numbers::pi / 180;
    }

    static cocos2d::CCPoint rotateVector(cocos2d::CCPoint const& vector, double angle) {
        auto x = vector.x * cos(angle) - vector.y * sin(angle);
        auto y = vector.x * sin(angle) + vector.y * cos(angle);
        return ccp(x, y);
    }

    static cocos2d::CCPoint screenToGame(cocos2d::CCPoint const & screenPos, PlayLayer* playLayer) {
        auto cameraPos = playLayer->m_gameState.m_cameraPosition;
        auto cameraScale = playLayer->m_gameState.m_cameraZoom;
        auto cameraAngle = playLayer->m_gameState.m_cameraAngle;

        // Rotate the position around the camera angle
        auto angle = degToRad(cameraAngle);
        auto rotatedPos = rotateVector(screenPos, angle);

        // Scale the position
        auto scaledPos = ccp(rotatedPos.x / cameraScale, rotatedPos.y / cameraScale);

        // Add the camera position
        auto point = ccp(cameraPos.x + scaledPos.x, cameraPos.y + scaledPos.y);

        return point;
    }

    static cocos2d::CCPoint screenToFrame(ImVec2 const& pos) {
        auto* director = utils::get<cocos2d::CCDirector>();
        auto frameSize = director->getOpenGLView()->getFrameSize();
        auto winSize = director->getWinSize();

        return {
            pos.x / frameSize.width * winSize.width,
            (1.f - pos.y / frameSize.height) * winSize.height
        };
    }

    class $hack(ClickTeleport) {
        void init() override {
            config::setIfEmpty<keybinds::KeybindProps>("player.clicktp.key", keybinds::Keys::MouseRight);

            auto tab = gui::MenuTab::find("tab.player");
            tab->addToggle("player.clicktp")->markCheat()->setDescription()->handleKeybinds()
                ->addOptions([](auto options) {
                    options->addKeybind("player.clicktp.key", "player.clicktp.key")
                           ->setInternal()
                           ->setDefaultKey(keybinds::Keys::MouseRight);
                });

            keybinds::Manager::get()->addListener("player.clicktp.key", [](auto evt) {
                if (!evt.down) return;
                if (!config::get<"player.clicktp", bool>(false)) return;

                auto* playLayer = utils::get<PlayLayer>();
                if (!playLayer) return;

                playLayer->m_player1->m_position = screenToGame(geode::cocos::getMousePos(), playLayer);
            });
        }

        void update() override {
            if (!config::get<"player.clicktp", bool>(false)) return;

            // Force the cursor to be visible
            PlatformToolbox::showCursor();
        }

        [[nodiscard]] bool isCheating() const override { return config::get<"player.clicktp", bool>(); }
        [[nodiscard]] const char* getId() const override { return "Click Teleport"; }
    };

    REGISTER_HACK(ClickTeleport)
}

#else // GEODE_IS_MOBILE

#include <Geode/modify/UILayer.hpp>
#include <Geode/ui/OverlayManager.hpp>

namespace eclipse::hacks::Player {
    // true while the teleport button is switched on (every tap on the screen teleports the player)
    static bool s_teleportActive = false;

    static cocos2d::CCPoint rotateVector(cocos2d::CCPoint const& vector, double angle) {
        auto x = vector.x * cos(angle) - vector.y * sin(angle);
        auto y = vector.x * sin(angle) + vector.y * cos(angle);
        return ccp(x, y);
    }

    static cocos2d::CCPoint screenToGame(cocos2d::CCPoint const& screenPos, PlayLayer* playLayer) {
        auto cameraPos = playLayer->m_gameState.m_cameraPosition;
        auto cameraScale = playLayer->m_gameState.m_cameraZoom;
        auto cameraAngle = playLayer->m_gameState.m_cameraAngle;

        auto rotatedPos = rotateVector(screenPos, cameraAngle * std::numbers::pi / 180);
        return ccp(cameraPos.x + rotatedPos.x / cameraScale, cameraPos.y + rotatedPos.y / cameraScale);
    }

    /// Second floating button (darker than the Eclipse button). Tap = switch on/off,
    /// drag = move it immediately (no long press needed), same movement animation as the Eclipse button.
    class TeleportButton : public cocos2d::CCLayer {
    protected:
        constexpr static float MIN_MOVE_DISTANCE = 5.f;
        constexpr static float MOVE_SPEED = 10.75f;
#ifndef GEODE_IS_IOS
        constexpr static float SNAP_MARGIN = 0.1f;
#else
        constexpr static float SNAP_MARGIN = 40.f;
#endif
        constexpr static float PRESS_SCALE = 0.9f;

        cocos2d::CCSprite* m_sprite = nullptr;
        cocos2d::CCPoint m_holdPosition{};
        float m_baseScale = 0.25f;
        bool m_shouldMove = false;
        bool m_haveMoved = false;

    public:
        static TeleportButton* create() {
            auto ret = new TeleportButton();
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        bool init() override {
            if (!CCLayer::init()) return false;

            m_baseScale = config::get<double>("float-btn.scale", 0.25f);

            m_sprite = cocos2d::CCSprite::create("ECLIPSE-android.png"_spr);
            if (!m_sprite) return false;
            m_sprite->setScale(m_baseScale);
            m_sprite->setPosition({
                config::get<float>("clicktp-btn.x", 480.f),
                config::get<float>("clicktp-btn.y", 120.f)
            });
            this->addChild(m_sprite);

            this->setZOrder(255);
            this->setID("clicktp-button"_spr);
            this->setTouchEnabled(true);
            this->scheduleUpdate();
            this->refreshState();
            return true;
        }

        /// darker than the normal Eclipse button; even darker while switched on
        void refreshState() {
            m_sprite->stopActionByTag(2);
            if (s_teleportActive) {
                m_sprite->setColor({45, 45, 45});
                m_sprite->setOpacity(255);
            } else {
                m_sprite->setColor({125, 125, 125});
                m_sprite->setOpacity(150);
            }
        }

        void update(float) override {
            bool inLevel = utils::get<PlayLayer>() != nullptr;
            this->setVisible(inLevel);
            if (!inLevel) {
                if (s_teleportActive) {
                    s_teleportActive = false;
                    this->refreshState();
                }
                return;
            }

            auto dt = utils::get<cocos2d::CCDirector>()->getActualDeltaTime();
            auto currentPos = m_sprite->getPosition();
            auto radius = this->getRadius();
            auto winSize = utils::get<cocos2d::CCDirector>()->getWinSize();

            auto clampedPos = currentPos;
            clampedPos.x = std::clamp(currentPos.x, radius, winSize.width - radius);
            clampedPos.y = std::clamp(currentPos.y, radius, winSize.height - radius);
            if (currentPos.x != clampedPos.x || currentPos.y != clampedPos.y) {
                m_sprite->setPosition(clampedPos);
                currentPos = clampedPos;
            }

            if (!m_shouldMove) return;

            if (ccpDistance(currentPos, m_holdPosition) < SNAP_MARGIN * 10.f) dt *= 2.f;

            auto newPoint = ccpLerp(currentPos, m_holdPosition, MOVE_SPEED * dt);
            if (ccpDistance(newPoint, m_holdPosition) < SNAP_MARGIN) {
                newPoint = m_holdPosition;
                m_shouldMove = false;
            }

            newPoint.x = std::clamp(newPoint.x, radius, winSize.width - radius);
            newPoint.y = std::clamp(newPoint.y, radius, winSize.height - radius);
            m_sprite->setPosition(newPoint);

            config::set<float>("clicktp-btn.x", newPoint.x);
            config::set<float>("clicktp-btn.y", newPoint.y);
        }

        float getRadius() const {
            return m_sprite->getScaledContentSize().width / 2.f;
        }

        bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent*) override {
            if (!this->isVisible()) return false;

            auto touchPos = this->convertToNodeSpace(touch->getLocation());
            if (ccpDistance(touchPos, m_sprite->getPosition()) > this->getRadius())
                return false;

            m_haveMoved = false;
            m_holdPosition = touchPos;

            m_sprite->stopActionByTag(1);
            auto action = cocos2d::CCScaleTo::create(0.1f, m_baseScale * PRESS_SCALE);
            action->setTag(1);
            m_sprite->runAction(action);
            return true;
        }

        void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent*) override {
            auto touchPos = this->convertToNodeSpace(touch->getLocation());
            if (!m_shouldMove && ccpDistance(touchPos, m_holdPosition) < MIN_MOVE_DISTANCE)
                return;

            m_shouldMove = true;
            m_haveMoved = true;
            m_holdPosition = touchPos;
        }

        void ccTouchEnded(cocos2d::CCTouch*, cocos2d::CCEvent*) override {
            m_sprite->stopActionByTag(1);
            auto action = cocos2d::CCEaseBackOut::create(cocos2d::CCScaleTo::create(0.15f, m_baseScale));
            action->setTag(1);
            m_sprite->runAction(action);

            if (m_haveMoved) return; // it was a drag, not a tap

            s_teleportActive = !s_teleportActive;
            this->refreshState();
        }

        void ccTouchCancelled(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            this->ccTouchEnded(touch, event);
        }

        void registerWithTouchDispatcher() override {
            // above the game's own touches, like the Eclipse button
            utils::get<cocos2d::CCTouchDispatcher>()->addTargetedDelegate(this, -1000, true);
        }
    };

    static TeleportButton* s_button = nullptr;

    static void removeTeleportButton() {
        if (s_button) {
            s_button->removeFromParentAndCleanup(true);
            s_button = nullptr;
        }
        s_teleportActive = false;
    }

    $execute {
        // sprites become invalid when textures are reloaded: drop the button, update() recreates it
        geode::GameEvent(geode::GameEventType::TexturesUnloaded).listen([] {
            removeTeleportButton();
        }, -1).leak();
    }

    class $hack(ClickTeleport) {
        void init() override {
            auto tab = gui::MenuTab::find("tab.player");
            tab->addToggle("player.clicktp")->markCheat()->setDescription()->handleKeybinds();
        }

        void update() override {
            bool enabled = config::get<"player.clicktp", bool>(false);

            if (!enabled) {
                removeTeleportButton();
                return;
            }

            if (s_button && !s_button->getParent()) s_button = nullptr;
            if (!s_button) {
                s_button = TeleportButton::create();
                if (s_button) geode::OverlayManager::get()->addChild(s_button);
            }
        }

        [[nodiscard]] bool isCheating() const override { return config::get<"player.clicktp", bool>(); }
        [[nodiscard]] const char* getId() const override { return "Click Teleport"; }
    };

    REGISTER_HACK(ClickTeleport)

    class $modify(ClickTeleportUIHook, UILayer) {
        ADD_HOOKS_DELEGATE("player.clicktp")

        bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override {
            if (s_teleportActive) {
                auto* playLayer = utils::get<PlayLayer>();
                if (playLayer && playLayer->m_player1 && !playLayer->m_isPaused) {
                    playLayer->m_player1->m_position = screenToGame(touch->getLocation(), playLayer);
                }
                return false; // teleport only, no jump
            }
            return UILayer::ccTouchBegan(touch, event);
        }
    };
}

#endif
