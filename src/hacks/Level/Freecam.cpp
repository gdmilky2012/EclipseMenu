#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>
#include <algorithm>
#include <cmath>
#include <map>

// Freecam: detaches the camera from the player. One finger drags the camera, two fingers pinch to zoom
// (and drag at the same time). While it is on, touches do not click the player.
//
// Pause Zoom: when the pause menu is hidden (the game's own hide button or Eclipse's Hide Pause Menu)
// you can drag / pinch the level in the same way. The view goes back to normal when you resume.
namespace eclipse::hacks::Level {
    namespace {
        constexpr float MIN_ZOOM = 0.05f;
        constexpr float MAX_ZOOM = 10.f;

        // The view is described like the game does it: screen = (game - pos) * zoom
        // (so the object layer sits at -pos * zoom and has the scale zoom).
        struct View {
            cocos2d::CCPoint pos = {0.f, 0.f};
            float zoom = 1.f;
        };

        struct Gesture {
            int count = 0;
            cocos2d::CCPoint mid = {0.f, 0.f};
            float spread = 0.f;
        };

        // freecam state
        static bool s_fcActive = false;
        static View s_fc;

        // pause zoom state
        static bool s_pzActive = false;
        static PlayLayer* s_pzLayer = nullptr;
        static View s_pz;
        static cocos2d::CCPoint s_pzSavedPos;
        static float s_pzSavedScale = 1.f;
        static cocos2d::CCPoint s_pzSavedCamPos;
        static float s_pzSavedCamZoom = 1.f;

        // fingers we are tracking (touch id -> location)
        static std::map<int, cocos2d::CCPoint> s_fingers;

        static View readView(GJBaseGameLayer* layer) {
            View v;
            float z = layer->m_objectLayer->getScale();
            if (z < 0.0001f) z = 1.f;
            auto p = layer->m_objectLayer->getPosition();
            v.zoom = z;
            v.pos = ccp(-p.x / z, -p.y / z);
            return v;
        }

        static void applyView(GJBaseGameLayer* layer, View const& v) {
            layer->m_objectLayer->setScale(v.zoom);
            layer->m_objectLayer->setPosition(ccp(-v.pos.x * v.zoom, -v.pos.y * v.zoom));
            layer->m_gameState.m_cameraPosition = v.pos;
            layer->m_gameState.m_cameraZoom = v.zoom;
        }

        static Gesture makeGesture() {
            Gesture g;
            g.count = static_cast<int>(std::min<size_t>(s_fingers.size(), 2));
            if (g.count == 0) return g;
            auto it = s_fingers.begin();
            auto a = it->second;
            if (g.count == 1) {
                g.mid = a;
                return g;
            }
            ++it;
            auto b = it->second;
            g.mid = ccp((a.x + b.x) / 2.f, (a.y + b.y) / 2.f);
            g.spread = std::hypot(a.x - b.x, a.y - b.y);
            return g;
        }

        static void applyGesture(View& v, Gesture const& before, Gesture const& after) {
            if (before.count == 0 || before.count != after.count) return;

            float zoom = v.zoom;
            if (after.count >= 2 && before.spread > 1.f && after.spread > 1.f) {
                zoom = std::clamp(v.zoom * after.spread / before.spread, MIN_ZOOM, MAX_ZOOM);
            }
            // the game point under the old midpoint must end up under the new midpoint
            auto game = ccp(v.pos.x + before.mid.x / v.zoom, v.pos.y + before.mid.y / v.zoom);
            v.zoom = zoom;
            v.pos = ccp(game.x - after.mid.x / zoom, game.y - after.mid.y / zoom);
        }

        static bool pauseIsHidden() {
            auto scene = cocos2d::CCDirector::get()->getRunningScene();
            if (!scene) return false;
            auto pause = scene->getChildByType<PauseLayer>(0);
            if (!pause) return false;
            if (!pause->isVisible()) return true;

            // the game's own hide button may hide the children instead of the layer
            auto children = pause->getChildren();
            if (!children || children->count() == 0) return false;
            for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children)) {
                if (child->isVisible()) return false;
            }
            return true;
        }

        // 0 = nothing, 1 = freecam, 2 = pause zoom
        static int currentMode() {
            auto pl = PlayLayer::get();
            if (!pl || !pl->m_objectLayer) return 0;
            if (gui::Engine::get().isToggled()) return 0;

            if (pl->m_isPaused) {
                if (config::get<"level.pausezoom", bool>(false) && pauseIsHidden()) return 2;
                return 0;
            }
            if (config::get<"level.freecam", bool>(false) && !pl->m_hasCompletedLevel) return 1;
            return 0;
        }

        static void restorePauseZoom() {
            if (!s_pzActive) return;
            s_pzActive = false;
            auto layer = s_pzLayer;
            s_pzLayer = nullptr;
            if (!layer || layer != PlayLayer::get() || !layer->m_objectLayer) return;
            layer->m_objectLayer->setScale(s_pzSavedScale);
            layer->m_objectLayer->setPosition(s_pzSavedPos);
            layer->m_gameState.m_cameraPosition = s_pzSavedCamPos;
            layer->m_gameState.m_cameraZoom = s_pzSavedCamZoom;
            layer->updateVisibility(0.f);
        }

        static void stepPauseZoom() {
            auto pl = PlayLayer::get();

            if (s_pzActive && (!pl || pl != s_pzLayer)) {
                // another level (or none): nothing to put back
                s_pzActive = false;
                s_pzLayer = nullptr;
            }
            if (!pl || !pl->m_objectLayer) return;

            if (s_pzActive && !pl->m_isPaused) {
                restorePauseZoom();
                return;
            }
            if (!s_pzActive && currentMode() == 2) {
                s_pzActive = true;
                s_pzLayer = pl;
                s_pzSavedPos = pl->m_objectLayer->getPosition();
                s_pzSavedScale = pl->m_objectLayer->getScale();
                s_pzSavedCamPos = pl->m_gameState.m_cameraPosition;
                s_pzSavedCamZoom = pl->m_gameState.m_cameraZoom;
                s_pz = readView(pl);
            }
        }
    }

    class $hack(Freecam) {
        void init() override {
            i18n::addExtra("level.freecam", "Freecam");
            i18n::addExtra(
                "level.freecam.desc",
                "Detaches the camera from the player. Drag with one finger to move the camera, pinch with two fingers to zoom in or out. Touches do not click the player while it is on."
            );
            i18n::addExtra("level.pausezoom", "Pause Zoom");
            i18n::addExtra(
                "level.pausezoom.desc",
                "When the pause menu is hidden (the game's hide button or Hide Pause Menu) you can drag and pinch the level to zoom in or out where you paused. The view returns to normal when you resume."
            );

            auto tab = gui::MenuTab::find("tab.level");
            tab->addToggle("level.freecam")->handleKeybinds()->setDescription();
            tab->addToggle("level.pausezoom")->handleKeybinds()->setDescription();
        }

        void update() override {
            stepPauseZoom();

            // leaving freecam: forget the view so the next time starts from the real camera
            if (s_fcActive && currentMode() != 1) s_fcActive = false;

            if (s_pzActive && currentMode() == 2) {
                if (auto pl = PlayLayer::get()) {
                    applyView(pl, s_pz);
                    pl->updateVisibility(0.f);
                }
            }
        }

        [[nodiscard]] const char* getId() const override { return "Freecam"; }
    };

    REGISTER_HACK(Freecam)

    class $modify(FreecamBGLHook, GJBaseGameLayer) {
        void updateCamera(float dt) {
            GJBaseGameLayer::updateCamera(dt);
            this->freecamStep();
        }

        void freecamStep() {
            auto base = static_cast<GJBaseGameLayer*>(this);
            auto pl = PlayLayer::get();
            if (!pl || static_cast<GJBaseGameLayer*>(pl) != base || currentMode() != 1) return;

            if (!s_fcActive) {
                // start from where the camera is right now
                s_fc = readView(pl);
                s_fcActive = true;
            }
            applyView(pl, s_fc);
        }
    };

    class $modify(FreecamPLHook, PlayLayer) {
        void postUpdate(float dt) {
            PlayLayer::postUpdate(dt);
            if (currentMode() != 1 || !s_fcActive) return;
            applyView(this, s_fc);
        }
    };

    class $modify(FreecamTouchHook, cocos2d::CCTouchDispatcher) {
        void touches(cocos2d::CCSet* touches, cocos2d::CCEvent* event, unsigned int touchType) {
            int mode = currentMode();
            if (mode == 0) {
                s_fingers.clear();
                return CCTouchDispatcher::touches(touches, event, touchType);
            }

            View* view = nullptr;
            if (mode == 1 && s_fcActive) view = &s_fc;
            if (mode == 2 && s_pzActive) view = &s_pz;
            if (!view) return CCTouchDispatcher::touches(touches, event, touchType);

            bool foreignEnd = false;
            Gesture before = makeGesture();

            for (auto it = touches->begin(); it != touches->end(); ++it) {
                auto touch = static_cast<cocos2d::CCTouch*>(*it);
                int id = touch->getID();
                switch (touchType) {
                    case cocos2d::CCTOUCHBEGAN:
                        s_fingers[id] = touch->getLocation();
                        break;
                    case cocos2d::CCTOUCHMOVED:
                        if (s_fingers.contains(id)) s_fingers[id] = touch->getLocation();
                        break;
                    default: // ended / cancelled
                        if (!s_fingers.erase(id)) foreignEnd = true;
                        break;
                }
            }

            if (touchType == cocos2d::CCTOUCHMOVED) {
                applyGesture(*view, before, makeGesture());
                if (auto pl = PlayLayer::get()) {
                    applyView(pl, *view);
                    if (mode == 2) pl->updateVisibility(0.f);
                }
            }

            // a finger that was already down before the mode started: the game must hear its release
            if (foreignEnd) return CCTouchDispatcher::touches(touches, event, touchType);
        }
    };
}
