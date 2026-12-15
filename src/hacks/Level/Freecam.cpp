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
#include <functional>
#include <cmath>
#include <vector>

// Freecam (like Echo): three buttons on the left of the level.
//   - the move pad: put a finger on it and drag - the level follows your finger like a scroll
//     (the finger may leave the pad, the drag goes on until you lift it)
//   - "-" and "+": zoom out / in around the middle of the screen (hold to keep zooming)
// The game's own camera is used, so objects, ground and everything else zoom and move like in the
// game. The camera stays where you put it while the player runs; every other touch still plays the
// level. The buttons also work while the game is paused (pause menu shown or hidden).
namespace eclipse::hacks::Level {
    namespace {
        constexpr float MIN_ZOOM = 0.1f;
        constexpr float MAX_ZOOM = 8.f;
        constexpr float ZOOM_RATE = 1.0f; // e-folds per second while a zoom button is held

        // the camera we force: position = bottom-left of the view in level coordinates
        static PlayLayer* s_layer = nullptr;
        static bool s_init = false;
        static float s_lastPX = -1e9f; // player x last frame (Center Player)
        static cocos2d::CCPoint s_pos = {0.f, 0.f};
        static float s_zoom = 1.f;
        static bool s_dirty = false; // changed while the game is paused

        // on-screen buttons (win-size units); the overlay node is always looked up in the running scene,
        // never kept as a raw pointer (the scene is destroyed when the level is left)
        static constexpr float PAD_SIZE = 57.5f;
        static constexpr float BTN_SIZE = 27.8f;
        static cocos2d::CCPoint padCenter() { return ccp(42.1f, 160.2f); }
        static cocos2d::CCPoint minusCenter() { return ccp(25.9f, 113.3f); }
        static cocos2d::CCPoint plusCenter() { return ccp(58.0f, 113.3f); }

        // touches we own
        static int s_padId = -1;
        static cocos2d::CCPoint s_padLast = {0.f, 0.f};
        static int s_minusId = -1;
        static int s_plusId = -1;

        static bool inRect(cocos2d::CCPoint const& p, cocos2d::CCPoint const& c, float size) {
            return std::fabs(p.x - c.x) <= size / 2.f && std::fabs(p.y - c.y) <= size / 2.f;
        }

        static bool menuOpen() {
            return gui::Engine::get().isToggled();
        }

        static bool freecamOn(PlayLayer* pl) {
            return pl && pl->m_objectLayer && config::get<"level.freecam", bool>(false) && !pl->m_hasCompletedLevel;
        }

        // take the game's current camera as the start
        static void ensureInit(GJBaseGameLayer* layer) {
            if (s_init) return;
            s_init = true;
            s_lastPX = -1e9f;
            s_pos = layer->m_gameState.m_cameraPosition;
            s_zoom = layer->m_gameState.m_cameraZoom;
            if (s_zoom < MIN_ZOOM) s_zoom = 1.f;
        }

        // visibility pass for OUR view (wider than the screen so nothing near the edges is missed)
        // A view wider than the screen (never smaller), with the same centre as our view. The game's culling
        // (its own per-frame pass too) reads the camera from the game state, so the state keeps THIS view.
        static void cullView(cocos2d::CCPoint& pos, float& zoom) {
            auto win = cocos2d::CCDirector::get()->getWinSize();
            zoom = std::min(s_zoom, 1.f) * 0.5f;
            pos = ccp(s_pos.x + win.width / (2.f * s_zoom) - win.width / (2.f * zoom),
                      s_pos.y + win.height / (2.f * s_zoom) - win.height / (2.f * zoom));
        }

        static void cullVisibility(GJBaseGameLayer* layer) {
            if (!layer || !layer->m_objectLayer) return;
            auto& gs = layer->m_gameState;
            auto obj = layer->m_objectLayer;
            auto oldOPos = obj->getPosition();
            float oldOScale = obj->getScale();

            cocos2d::CCPoint cullPos;
            float cullZoom;
            cullView(cullPos, cullZoom);
            gs.m_cameraPosition = cullPos;
            gs.m_cameraZoom = cullZoom;
            gs.m_targetCameraZoom = cullZoom;
            gs.m_lastCameraZoom = cullZoom;
            obj->setScale(cullZoom);
            obj->setPosition(ccp(-cullPos.x * cullZoom, -cullPos.y * cullZoom));

            // the game works out which sections of the level are on screen in preUpdateVisibility
            layer->preUpdateVisibility(0.f);
            layer->updateVisibility(0.f);

            obj->setScale(oldOScale);
            obj->setPosition(oldOPos);
        }

        static void collectGrounds(GJBaseGameLayer* layer, std::vector<GJGroundLayer*>& out);
        static void tintGround(GJGroundLayer* g);

        // put our camera into the game (objects, ground and background art, culling)
        static void applyCamera(GJBaseGameLayer* layer) {
            if (!layer || !layer->m_objectLayer) return;

            // Center Player: the camera follows the player's x (never y), keeping the offset the user dragged to
            if (config::get<"level.freecam.center-player", bool>(false) && layer->m_player1) {
                float px = layer->m_player1->getPositionX();
                if (s_lastPX > -1e8f) s_pos.x += px - s_lastPX;
                s_lastPX = px;
            } else {
                s_lastPX = -1e9f;
            }
            {
                cocos2d::CCPoint cp;
                float cz;
                cullView(cp, cz);
                layer->m_gameState.m_cameraPosition = cp;
                layer->m_gameState.m_cameraZoom = cz;
                layer->m_gameState.m_targetCameraZoom = cz;
                layer->m_gameState.m_lastCameraZoom = cz;
            }
            layer->m_objectLayer->setScale(s_zoom);
            layer->m_objectLayer->setPosition(ccp(-s_pos.x * s_zoom, -s_pos.y * s_zoom));

            // debug/hitbox drawing lives in the parent of the debug draw node: keep it on our view too
            if (layer->m_debugDrawNode) {
                auto dp = layer->m_debugDrawNode->getParent();
                if (dp && dp != layer->m_objectLayer) {
                    dp->setScale(s_zoom);
                    dp->setPosition(ccp(-s_pos.x * s_zoom, -s_pos.y * s_zoom));
                }
            }

            // The ground must follow our camera (position and zoom), but the background must keep following
            // the real camera of the player, so remember where everything else was before the call.
            struct Saved {
                cocos2d::CCNode* node;
                cocos2d::CCPoint pos;
                float sx;
                float sy;
                float rot;
                bool vis;
            };
            std::vector<Saved> saved;
            std::vector<GJGroundLayer*> grounds;
            collectGrounds(layer, grounds);
            // the background art is made of nested tiles: remember every node below the non-ground,
            // non-object children (recursively) so the whole background keeps the real camera
            std::function<void(cocos2d::CCNode*, int)> snap = [&](cocos2d::CCNode* n, int depth) {
                if (geode::cast::typeinfo_cast<GJGroundLayer*>(n)) return; // ground must follow our camera, at any depth
                saved.push_back({n, n->getPosition(), n->getScaleX(), n->getScaleY(), n->getRotation(), n->isVisible()});
                if (depth >= 4) return;
                if (auto kids = n->getChildren()) {
                    for (auto k : geode::cocos::CCArrayExt<cocos2d::CCNode*>(kids)) if (k) snap(k, depth + 1);
                }
            };
            if (auto children = layer->getChildren()) {
                for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children)) {
                    if (!child || child == layer->m_objectLayer || child == layer->m_uiLayer) continue;
                    if (geode::cast::typeinfo_cast<GJGroundLayer*>(child)) continue;
                    snap(child, 0);
                }
            }

            // the ground follows our camera vertically only: horizontally it must stay where the real camera
            // left it (like the background), otherwise its pattern races past while panning
            struct GSaved {
                cocos2d::CCNode* node;
                float x;
                float sx;
            };
            std::vector<GSaved> gsaved;
            std::function<void(cocos2d::CCNode*, int)> gsnap = [&](cocos2d::CCNode* n, int depth) {
                gsaved.push_back({n, n->getPositionX(), n->getScaleX()});
                if (depth >= 3) return;
                if (auto kids = n->getChildren()) {
                    for (auto k : geode::cocos::CCArrayExt<cocos2d::CCNode*>(kids)) if (k) gsnap(k, depth + 1);
                }
            };
            for (auto g : grounds) gsnap(g, 0);

            layer->updateCameraBGArt(s_pos, s_zoom);

            for (auto& item : gsaved) {
                item.node->setPositionX(item.x);
                item.node->setScaleX(item.sx);
            }

            for (auto& item : saved) {
                item.node->setPosition(item.pos);
                item.node->setScaleX(item.sx);
                item.node->setScaleY(item.sy);
                item.node->setRotation(item.rot);
                item.node->setVisible(item.vis);
            }
            for (auto g : grounds) tintGround(g);
        }

        // Ground layers (found among the children, up to two levels deep; never the object layer)
        static void collectGrounds(GJBaseGameLayer* layer, std::vector<GJGroundLayer*>& out) {
            auto children = layer->getChildren();
            if (!children) return;
            for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(children)) {
                if (!child || child == layer->m_objectLayer || child == layer->m_uiLayer) continue;
                if (auto g = geode::cast::typeinfo_cast<GJGroundLayer*>(child)) {
                    out.push_back(g);
                    continue;
                }
                auto inner = child->getChildren();
                if (!inner || inner->count() > 64) continue;
                for (auto sub : geode::cocos::CCArrayExt<cocos2d::CCNode*>(inner)) {
                    if (auto g = geode::cast::typeinfo_cast<GJGroundLayer*>(sub)) out.push_back(g);
                }
            }
        }

        // ground tiles that the game added for the wider view are left white: give them the level's tint
        static void tintGround(GJGroundLayer* g) {
            for (auto sprite : {g->m_ground1Sprite, g->m_ground2Sprite}) {
                if (!sprite) continue;
                auto kids = sprite->getChildren();
                if (!kids || kids->count() == 0) continue;

                bool haveTint = false;
                cocos2d::ccColor3B tint = {255, 255, 255};
                for (auto kid : geode::cocos::CCArrayExt<cocos2d::CCNode*>(kids)) {
                    auto spr = geode::cast::typeinfo_cast<cocos2d::CCSprite*>(kid);
                    if (!spr) continue;
                    auto c = spr->getColor();
                    if (c.r != 255 || c.g != 255 || c.b != 255) {
                        tint = c;
                        haveTint = true;
                        break;
                    }
                }
                if (!haveTint) {
                    auto c = sprite->getColor();
                    if (c.r != 255 || c.g != 255 || c.b != 255) {
                        tint = c;
                        haveTint = true;
                    }
                }
                if (!haveTint) continue;

                for (auto kid : geode::cocos::CCArrayExt<cocos2d::CCNode*>(kids)) {
                    auto spr = geode::cast::typeinfo_cast<cocos2d::CCSprite*>(kid);
                    if (!spr) continue;
                    auto c = spr->getColor();
                    if (c.r == 255 && c.g == 255 && c.b == 255) spr->setColor(tint);
                }
            }
        }

        static void zoomBy(float factor) {
            auto win = cocos2d::CCDirector::get()->getWinSize();
            float cx = win.width / 2.f;
            float cy = win.height / 2.f;
            // the level point in the middle of the screen stays in the middle
            auto mid = ccp(s_pos.x + cx / s_zoom, s_pos.y + cy / s_zoom);
            s_zoom = std::clamp(s_zoom * factor, MIN_ZOOM, MAX_ZOOM);
            s_pos = ccp(mid.x - cx / s_zoom, mid.y - cy / s_zoom);
            s_dirty = true;
        }

        static cocos2d::CCNode* findOverlay() {
            auto scene = cocos2d::CCDirector::get()->getRunningScene();
            if (!scene) return nullptr;
            return scene->getChildByID("freecam-controls"_spr);
        }

        static cocos2d::CCNode* makeOverlay() {
            auto scene = cocos2d::CCDirector::get()->getRunningScene();
            if (!scene) return nullptr;
            // the buttons live in the scene (above the pause menu), so they also work while paused
            if (auto existing = scene->getChildByID("freecam-controls"_spr)) return existing;

            auto root = cocos2d::CCNode::create();
            root->setID("freecam-controls"_spr);

            auto draw = cocos2d::CCDrawNode::create();
            root->addChild(draw);

            auto white = cocos2d::ccc4f(1.f, 1.f, 1.f, 1.f);
            auto box = [draw, white](cocos2d::CCPoint c, float size, cocos2d::ccColor4F fill) {
                float h = size / 2.f;
                cocos2d::CCPoint v[4] = {
                    ccp(c.x - h, c.y - h), ccp(c.x + h, c.y - h), ccp(c.x + h, c.y + h), ccp(c.x - h, c.y + h)
                };
                draw->drawPolygon(v, 4, fill, 1.0f, white);
            };
            auto solid = [draw, white](cocos2d::CCPoint c, float w, float h) {
                cocos2d::CCPoint v[4] = {
                    ccp(c.x - w / 2.f, c.y - h / 2.f), ccp(c.x + w / 2.f, c.y - h / 2.f),
                    ccp(c.x + w / 2.f, c.y + h / 2.f), ccp(c.x - w / 2.f, c.y + h / 2.f)
                };
                draw->drawPolygon(v, 4, white, 0.f, white);
            };
            auto tri = [draw, white](cocos2d::CCPoint a, cocos2d::CCPoint b, cocos2d::CCPoint c) {
                cocos2d::CCPoint v[3] = {a, b, c};
                draw->drawPolygon(v, 3, white, 0.f, white);
            };

            auto fill = cocos2d::ccc4f(0.f, 0.f, 0.f, 0.55f);

            // move pad: translucent dark square, thin white outline, thin four-way arrow
            auto pc = padCenter();
            box(pc, PAD_SIZE, fill);
            const float r = 17.5f;   // arrow tip distance
            const float len = 9.f;   // arrow head length
            const float hw = 4.4f;   // arrow head half width
            solid(pc, 2.f * r - len, 1.5f);
            solid(pc, 1.5f, 2.f * r - len);
            tri(ccp(pc.x + r, pc.y), ccp(pc.x + r - len, pc.y + hw), ccp(pc.x + r - len, pc.y - hw));
            tri(ccp(pc.x - r, pc.y), ccp(pc.x - r + len, pc.y + hw), ccp(pc.x - r + len, pc.y - hw));
            tri(ccp(pc.x, pc.y + r), ccp(pc.x - hw, pc.y + r - len), ccp(pc.x + hw, pc.y + r - len));
            tri(ccp(pc.x, pc.y - r), ccp(pc.x - hw, pc.y - r + len), ccp(pc.x + hw, pc.y - r + len));

            // zoom buttons: same look, thin - and +
            auto mc = minusCenter();
            auto plc = plusCenter();
            box(mc, BTN_SIZE, fill);
            box(plc, BTN_SIZE, fill);
            solid(mc, 16.4f, 1.4f);
            solid(plc, 17.3f, 1.4f);
            solid(plc, 1.4f, 17.3f);

            scene->addChild(root, 5000);
            return root;
        }

        static void resetTouches() {
            s_padId = s_minusId = s_plusId = -1;
        }

        static void resetAll() {
            s_init = false;
            s_dirty = false;
            resetTouches();
        }

        // per frame: layer changes, buttons, zoom while held, paused camera
        static void step(float dt) {
            auto pl = PlayLayer::get();
            if (pl != s_layer) {
                s_layer = pl;
                resetAll();
            }
            if (!pl) return;

            bool fc = freecamOn(pl);
            if (!fc) {
                s_init = false;
                resetTouches();
                if (auto overlay = findOverlay()) overlay->setVisible(false);
                return;
            }

            bool show = !menuOpen();
            cocos2d::CCNode* overlay = show ? makeOverlay() : findOverlay();
            if (overlay) overlay->setVisible(show);
            if (!show) resetTouches();

            ensureInit(pl);

            if (show) {
                float rate = 0.f;
                if (s_plusId != -1) rate += 1.f;
                if (s_minusId != -1) rate -= 1.f;
                if (rate != 0.f) zoomBy(std::exp(rate * ZOOM_RATE * dt));
            }

            // while the game runs the camera is applied in updateCamera, in step with the game
            if (pl->m_isPaused) {
                s_dirty = false;
                applyCamera(pl);
                cullVisibility(pl);
            }
        }
    }

    class $hack(Freecam) {
        void init() override {
            i18n::addExtra("level.freecam", "Freecam");
            i18n::addExtra(
                "level.freecam.desc",
                "Detaches the camera from the player and shows move and zoom buttons on the left of the level: put a finger on the pad and drag to scroll the level, - and + to zoom. The rest of the screen still plays the level. Also works while paused."
            );

            i18n::addExtra("level.freecam.center-player", "Freecam: Center Player");
            i18n::addExtra(
                "level.freecam.center-player.desc",
                "While freecam is active, the camera keeps following the player's x position (not y). You can still drag the view to choose the offset."
            );

            auto tab = gui::MenuTab::find("tab.level");
            tab->addToggle("level.freecam")->handleKeybinds()->setDescription()
               ->addOptions([](auto options) {
                   options->addToggle("level.freecam.center-player")->setDescription();
               });
        }

        void update() override {
            step(cocos2d::CCDirector::get()->getActualDeltaTime());
        }

        [[nodiscard]] const char* getId() const override { return "Freecam"; }
    };

    REGISTER_HACK(Freecam)

    class $modify(FreecamPLHook, PlayLayer) {
        void setupHasCompleted() {
            PlayLayer::setupHasCompleted();
            // a new level always starts from the game's own camera
            s_init = false;
            s_dirty = false;
            resetTouches();
        }
    };

    class $modify(FreecamBGLHook, GJBaseGameLayer) {
        void updateCamera(float dt) {
            GJBaseGameLayer::updateCamera(dt);

            auto pl = PlayLayer::get();
            if (!pl || static_cast<GJBaseGameLayer*>(pl) != static_cast<GJBaseGameLayer*>(this)) return;
            if (!freecamOn(pl)) return;

            ensureInit(this);
            applyCamera(this);
            // objects far from the player are normally culled: do the game's visibility pass for our view
            cullVisibility(this);
        }
    };

    class $modify(FreecamTouchHook, cocos2d::CCTouchDispatcher) {
        void touches(cocos2d::CCSet* touches, cocos2d::CCEvent* event, unsigned int touchType) {
            auto pl = PlayLayer::get();
            auto overlay = pl ? findOverlay() : nullptr;
            bool buttons = pl && pl == s_layer && freecamOn(pl) && !menuOpen() && overlay && overlay->isVisible();
            if (!buttons) {
                resetTouches();
                return CCTouchDispatcher::touches(touches, event, touchType);
            }

            // our touches are swallowed, every other touch plays the level
            auto rest = cocos2d::CCSet::create();
            for (auto it = touches->begin(); it != touches->end(); ++it) {
                auto touch = static_cast<cocos2d::CCTouch*>(*it);
                int id = touch->getID();
                auto loc = touch->getLocation();
                bool mine = false;

                if (touchType == cocos2d::CCTOUCHBEGAN) {
                    if (s_padId == -1 && inRect(loc, padCenter(), PAD_SIZE)) {
                        s_padId = id;
                        s_padLast = loc;
                        mine = true;
                    } else if (s_minusId == -1 && inRect(loc, minusCenter(), BTN_SIZE)) {
                        s_minusId = id;
                        mine = true;
                    } else if (s_plusId == -1 && inRect(loc, plusCenter(), BTN_SIZE)) {
                        s_plusId = id;
                        mine = true;
                    }
                } else if (id == s_padId || id == s_minusId || id == s_plusId) {
                    mine = true;
                    if (touchType == cocos2d::CCTOUCHMOVED) {
                        if (id == s_padId) {
                            // scroll: the level follows the finger (1:1)
                            auto delta = ccp(loc.x - s_padLast.x, loc.y - s_padLast.y);
                            s_padLast = loc;
                            s_pos = ccp(s_pos.x - delta.x / s_zoom, s_pos.y - delta.y / s_zoom);
                            s_dirty = true;
                        }
                    } else { // ended / cancelled
                        if (id == s_padId) s_padId = -1;
                        if (id == s_minusId) s_minusId = -1;
                        if (id == s_plusId) s_plusId = -1;
                    }
                }

                if (!mine) rest->addObject(touch);
            }

            if (rest->count() == 0) return;
            if (rest->count() == touches->count()) return CCTouchDispatcher::touches(touches, event, touchType);
            CCTouchDispatcher::touches(rest, event, touchType);
        }
    };
}
