#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>
#include <algorithm>
#include <cmath>
#include <map>

// Freecam (like Echo): three small buttons appear on the left of the level.
//   - the move pad: hold it and push in a direction to move the camera (a quick tap resets the camera)
//   - "-" and "+": zoom out / in (hold to keep zooming)
// The camera is detached from the player while it is on, and the rest of the screen still plays the
// level normally. The whole picture is zoomed (ground and background too), not just the objects.
//
// Pause Zoom: when the pause menu is hidden (the game's eye button or Hide Pause Menu) you can drag with
// one finger and pinch with two fingers to look around where you paused. The view goes back to normal when
// you resume (unless Freecam is on). Touches are never swallowed there, so the eye button, the Eclipse
// button and everything else keep working.
namespace eclipse::hacks::Level {
    namespace {
        constexpr float MIN_ZOOM = 0.05f;
        constexpr float MAX_ZOOM = 10.f;

        // the view: the whole PlayLayer is drawn as  screen = zoom * normal + offset
        static PlayLayer* s_layer = nullptr;
        static bool s_applied = false;
        static float s_zoom = 1.f;
        static cocos2d::CCPoint s_offset = {0.f, 0.f};
        static bool s_frozen = false;             // camera detached from the player (freecam)
        static cocos2d::CCPoint s_frozenObj = {0.f, 0.f}; // object layer position at the moment of freezing
        static bool s_pzKeep = false;             // keep the view until the level is resumed

        // original transforms, to put back
        static cocos2d::CCPoint s_plPos = {0.f, 0.f};
        static float s_plScale = 1.f;
        static cocos2d::CCPoint s_uiPos = {0.f, 0.f};
        static float s_uiScale = 1.f;

        // on-screen buttons (win-size units)
        static cocos2d::CCNode* s_overlay = nullptr;
        static constexpr float PAD_SIZE = 48.f;
        static constexpr float BTN_SIZE = 24.f;
        static cocos2d::CCPoint padCenter() { return ccp(35.f, 160.f); }
        static cocos2d::CCPoint minusCenter() { return ccp(21.f, 113.f); }
        static cocos2d::CCPoint plusCenter() { return ccp(49.f, 113.f); }

        // touches we own: pad / minus / plus
        static int s_padId = -1;
        static float s_padTime = 0.f;
        static float s_padMax = 0.f;
        static cocos2d::CCPoint s_padVec = {0.f, 0.f};   // -1..1
        static int s_minusId = -1;
        static int s_plusId = -1;

        // fingers used by the pinch gesture of Pause Zoom
        static std::map<int, cocos2d::CCPoint> s_fingers;

        struct Gesture {
            int count = 0;
            cocos2d::CCPoint mid = {0.f, 0.f};
            float spread = 0.f;
        };

        static bool inRect(cocos2d::CCPoint const& p, cocos2d::CCPoint const& c, float size) {
            return std::fabs(p.x - c.x) <= size / 2.f && std::fabs(p.y - c.y) <= size / 2.f;
        }

        static cocos2d::CCPoint screenCenter() {
            auto win = cocos2d::CCDirector::get()->getWinSize();
            return ccp(win.width / 2.f, win.height / 2.f);
        }

        // zoom around a screen point, keeping that point where it is
        static void zoomAround(float newZoom, cocos2d::CCPoint const& anchor) {
            newZoom = std::clamp(newZoom, MIN_ZOOM, MAX_ZOOM);
            float k = newZoom / s_zoom;
            s_offset = ccp(anchor.x - k * (anchor.x - s_offset.x), anchor.y - k * (anchor.y - s_offset.y));
            s_zoom = newZoom;
        }

        static bool pauseIsHidden() {
            auto scene = cocos2d::CCDirector::get()->getRunningScene();
            if (!scene) return false;
            auto pause = scene->getChildByType<PauseLayer>(0);
            if (!pause) return false;
            if (!pause->isVisible()) return true;

            // the game's own eye button hides the buttons but keeps itself visible
            if (auto center = pause->getChildByID("center-button-menu")) {
                if (!center->isVisible()) return true;
            }
            auto children = pause->getChildren();
            if (!children) return false;
            int total = children->count();
            int visible = 0;
            for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children)) {
                if (child->isVisible()) visible++;
            }
            return total >= 5 && visible <= 2;
        }

        static bool freecamOn(PlayLayer* pl) {
            return pl && config::get<"level.freecam", bool>(false) && !pl->m_hasCompletedLevel;
        }

        static bool pauseZoomOn(PlayLayer* pl) {
            // pinch / drag also works with Freecam on (the buttons stay available too)
            return pl && pl->m_isPaused
                && (config::get<"level.pausezoom", bool>(false) || config::get<"level.freecam", bool>(false))
                && pauseIsHidden();
        }

        static bool menuOpen() {
            return gui::Engine::get().isToggled();
        }

        static void restoreLayer(PlayLayer* pl) {
            if (!s_applied) return;
            s_applied = false;
            if (!pl) return;
            pl->setScale(s_plScale);
            pl->setPosition(s_plPos);
            if (auto ui = pl->m_uiLayer) {
                if (ui->getParent() == pl) {
                    ui->setScale(s_uiScale);
                    ui->setPosition(s_uiPos);
                }
            }
        }

        static void resetView() {
            s_zoom = 1.f;
            s_offset = ccp(0.f, 0.f);
        }

        static void makeOverlay(PlayLayer* pl) {
            auto scene = cocos2d::CCDirector::get()->getRunningScene();
            if (!scene) return;
            // the buttons live in the scene (above the pause menu), so they also work while paused
            if (s_overlay && s_overlay->getParent() != scene) s_overlay = nullptr;
            if (s_overlay) return;

            auto root = cocos2d::CCNode::create();
            root->setID("freecam-controls"_spr);
            root->setZOrder(2000);

            auto addBox = [root](cocos2d::CCPoint center, float size, char const* text, float textScale) {
                auto border = cocos2d::CCLayerColor::create({255, 255, 255, 200}, size, size);
                border->setPosition(ccp(center.x - size / 2.f, center.y - size / 2.f));
                root->addChild(border);
                auto inner = cocos2d::CCLayerColor::create({10, 20, 120, 170}, size - 3.f, size - 3.f);
                inner->setPosition(ccp(center.x - size / 2.f + 1.5f, center.y - size / 2.f + 1.5f));
                root->addChild(inner);
                if (text && *text) {
                    auto label = cocos2d::CCLabelBMFont::create(text, "bigFont.fnt");
                    label->setScale(textScale);
                    label->setPosition(center);
                    root->addChild(label);
                }
            };

            auto pc = padCenter();
            addBox(pc, PAD_SIZE, "", 1.f);
            // four arrows on the pad
            auto addArrow = [root, pc](char const* text, float dx, float dy) {
                auto label = cocos2d::CCLabelBMFont::create(text, "bigFont.fnt");
                label->setScale(0.45f);
                label->setPosition(ccp(pc.x + dx, pc.y + dy));
                root->addChild(label);
            };
            addArrow("<", -16.f, 0.f);
            addArrow(">", 16.f, 0.f);
            addArrow("^", 0.f, 15.f);
            addArrow("v", 0.f, -15.f);
            addBox(minusCenter(), BTN_SIZE, "-", 0.7f);
            addBox(plusCenter(), BTN_SIZE, "+", 0.7f);

            scene->addChild(root, 5000);
            s_overlay = root;
        }

        static void applyView(PlayLayer* pl) {
            if (!pl) return;
            if (!s_applied) {
                s_plPos = pl->getPosition();
                s_plScale = pl->getScale();
                if (auto ui = pl->m_uiLayer) {
                    if (ui->getParent() == pl) {
                        s_uiPos = ui->getPosition();
                        s_uiScale = ui->getScale();
                    }
                }
                s_applied = true;
            }

            auto pos = s_offset;
            if (s_frozen && pl->m_objectLayer) {
                // keep the world where it was when the camera was detached
                auto cur = pl->m_objectLayer->getPosition();
                pos = ccp(s_offset.x + s_zoom * (s_frozenObj.x - cur.x), s_offset.y + s_zoom * (s_frozenObj.y - cur.y));
            }

            pl->setScale(s_zoom);
            pl->setPosition(pos);

            // the HUD (and everything inside the UI layer, labels included) must not be zoomed
            if (auto ui = pl->m_uiLayer) {
                if (ui->getParent() == pl) {
                    ui->setScale(1.f / s_zoom);
                    ui->setPosition(ccp(-pos.x / s_zoom, -pos.y / s_zoom));
                }
            }
        }

        static void resetLayerState() {
            s_applied = false;
            s_zoom = 1.f;
            s_offset = ccp(0.f, 0.f);
            s_frozen = false;
            s_pzKeep = false;
            s_overlay = nullptr;
            s_padId = s_minusId = s_plusId = -1;
            s_padVec = ccp(0.f, 0.f);
            s_fingers.clear();
        }

        // everything that is not per-frame game timing: state changes, buttons, overlay
        static void step(float dt) {
            auto pl = PlayLayer::get();
            if (pl != s_layer) {
                s_layer = pl;
                resetLayerState();
            }
            if (!pl) return;

            bool fc = freecamOn(pl);
            bool pz = pauseZoomOn(pl);

            // freecam switched on / off
            if (fc && !s_frozen) {
                s_frozen = true;
                if (pl->m_objectLayer) s_frozenObj = pl->m_objectLayer->getPosition();
                if (!s_pzKeep) resetView();
            } else if (!fc && s_frozen) {
                s_frozen = false;
                if (!s_pzKeep) resetView();
            }

            // pause zoom session
            if (pz && !s_pzKeep) {
                s_pzKeep = true;
                if (!fc) resetView();
            }
            if (!pl->m_isPaused && s_pzKeep) {
                s_pzKeep = false;
                if (!fc) resetView();
            }

            bool active = fc || s_pzKeep;

            // on-screen buttons
            bool showButtons = fc && !menuOpen();
            if (showButtons) makeOverlay(pl);
            if (s_overlay) s_overlay->setVisible(showButtons);
            if (!showButtons) {
                s_padId = s_minusId = s_plusId = -1;
                s_padVec = ccp(0.f, 0.f);
            }

            if (showButtons) {
                // joystick: move the view
                const float speed = 260.f;
                s_offset.x -= s_padVec.x * speed * dt;
                s_offset.y -= s_padVec.y * speed * dt;
                if (s_padId != -1) s_padTime += dt;

                float rate = 0.f;
                if (s_plusId != -1) rate += 1.f;
                if (s_minusId != -1) rate -= 1.f;
                if (rate != 0.f) zoomAround(s_zoom * std::exp(rate * 1.6f * dt), screenCenter());
            }

            if (active) {
                // when the game runs, postUpdate applies it (in step with the camera); paused = apply here
                if (pl->m_isPaused) applyView(pl);
            } else {
                restoreLayer(pl);
            }
        }
    }

    class $hack(Freecam) {
        void init() override {
            i18n::addExtra("level.freecam", "Freecam");
            i18n::addExtra(
                "level.freecam.desc",
                "Detaches the camera from the player and shows move and zoom buttons on the left of the level: hold the pad to move the camera (tap it to reset), - and + to zoom. The rest of the screen still plays the level."
            );
            i18n::addExtra("level.pausezoom", "Pause Zoom");
            i18n::addExtra(
                "level.pausezoom.desc",
                "When the pause menu is hidden (the game's eye button or Hide Pause Menu) you can drag and pinch the level to look around where you paused. The view returns to normal when you resume."
            );

            auto tab = gui::MenuTab::find("tab.level");
            tab->addToggle("level.freecam")->handleKeybinds()->setDescription();
            tab->addToggle("level.pausezoom")->handleKeybinds()->setDescription();
        }

        void update() override {
            auto dt = cocos2d::CCDirector::get()->getActualDeltaTime();
            step(dt);
        }

        [[nodiscard]] const char* getId() const override { return "Freecam"; }
    };

    REGISTER_HACK(Freecam)

    class $modify(FreecamPLHook, PlayLayer) {
        void postUpdate(float dt) {
            PlayLayer::postUpdate(dt);
            if (this != s_layer) return;
            if (freecamOn(this) || s_pzKeep) applyView(this);
        }
    };

    class $modify(FreecamTouchHook, cocos2d::CCTouchDispatcher) {
        void touches(cocos2d::CCSet* touches, cocos2d::CCEvent* event, unsigned int touchType) {
            auto pl = PlayLayer::get();
            if (!pl || pl != s_layer || menuOpen()) {
                s_fingers.clear();
                s_padId = s_minusId = s_plusId = -1;
                s_padVec = ccp(0.f, 0.f);
                return CCTouchDispatcher::touches(touches, event, touchType);
            }

            bool buttons = freecamOn(pl) && s_overlay && s_overlay->isVisible();
            bool pinch = pauseZoomOn(pl);
            if (!buttons && !pinch) {
                s_fingers.clear();
                return CCTouchDispatcher::touches(touches, event, touchType);
            }

            // ---- Freecam buttons: our touches are swallowed, every other touch plays the level
            auto rest = cocos2d::CCSet::create();
            for (auto it = touches->begin(); it != touches->end(); ++it) {
                auto touch = static_cast<cocos2d::CCTouch*>(*it);
                int id = touch->getID();
                auto loc = touch->getLocation();
                bool mine = false;

                if (!buttons) {
                    // buttons are not shown: nothing of ours
                } else if (touchType == cocos2d::CCTOUCHBEGAN) {
                    if (s_padId == -1 && inRect(loc, padCenter(), PAD_SIZE)) {
                        s_padId = id;
                        s_padTime = 0.f;
                        s_padMax = 0.f;
                        s_padVec = ccp(0.f, 0.f);
                        mine = true;
                    } else if (s_minusId == -1 && inRect(loc, minusCenter(), BTN_SIZE)) {
                        s_minusId = id;
                        zoomAround(s_zoom / 1.12f, screenCenter());
                        mine = true;
                    } else if (s_plusId == -1 && inRect(loc, plusCenter(), BTN_SIZE)) {
                        s_plusId = id;
                        zoomAround(s_zoom * 1.12f, screenCenter());
                        mine = true;
                    }
                } else if (id == s_padId || id == s_minusId || id == s_plusId) {
                    mine = true;
                    if (touchType == cocos2d::CCTOUCHMOVED) {
                        if (id == s_padId) {
                            auto c = padCenter();
                            float half = PAD_SIZE / 2.f;
                            s_padVec = ccp(
                                std::clamp((loc.x - c.x) / half, -1.f, 1.f),
                                std::clamp((loc.y - c.y) / half, -1.f, 1.f)
                            );
                            s_padMax = std::max(s_padMax, std::hypot(s_padVec.x, s_padVec.y));
                        }
                    } else { // ended / cancelled
                        if (id == s_padId) {
                            // a quick tap without pushing: back to the normal camera
                            if (touchType == cocos2d::CCTOUCHENDED && s_padTime < 0.3f && s_padMax < 0.3f) {
                                resetView();
                                s_frozen = true;
                                if (pl->m_objectLayer) s_frozenObj = pl->m_objectLayer->getPosition();
                            }
                            s_padId = -1;
                            s_padVec = ccp(0.f, 0.f);
                        }
                        if (id == s_minusId) s_minusId = -1;
                        if (id == s_plusId) s_plusId = -1;
                    }
                }

                if (!mine || !buttons) rest->addObject(touch);
            }

            // ---- Pause Zoom: look at the fingers, never swallow anything
            if (pinch && rest->count() > 0) {
                Gesture before;
                auto make = [&]() {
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
                };
                before = make();
                for (auto it = rest->begin(); it != rest->end(); ++it) {
                    auto touch = static_cast<cocos2d::CCTouch*>(*it);
                    int id = touch->getID();
                    if (touchType == cocos2d::CCTOUCHBEGAN) {
                        s_fingers[id] = touch->getLocation();
                    } else if (touchType == cocos2d::CCTOUCHMOVED) {
                        if (s_fingers.contains(id)) s_fingers[id] = touch->getLocation();
                    } else {
                        s_fingers.erase(id);
                    }
                }
                if (touchType == cocos2d::CCTOUCHMOVED) {
                    auto after = make();
                    if (before.count > 0 && before.count == after.count) {
                        if (after.count >= 2 && before.spread > 1.f && after.spread > 1.f) {
                            zoomAround(s_zoom * after.spread / before.spread, before.mid);
                        }
                        s_offset.x += after.mid.x - before.mid.x;
                        s_offset.y += after.mid.y - before.mid.y;
                        applyView(pl);
                    }
                }
            }

            if (rest->count() == 0) return;
            if (rest->count() == touches->count()) return CCTouchDispatcher::touches(touches, event, touchType);
            CCTouchDispatcher::touches(rest, event, touchType);
        }
    };
}
