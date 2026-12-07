// "Iconic": change your icons and colours from the pause menu while playing a level,
// for Player 1 and Player 2, including the custom icons of the More Icons mod.
// Everything is put back to what it was when you leave the level.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <random>
#include <string>
#include <vector>

#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/cocos/nodes/CCMenuItemExt.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#include "IconicAssets.hpp"
#include "IconicAssets2.hpp"

#define MORE_ICONS_EVENTS
#if __has_include(<hiimjustin000.more_icons/MoreIcons.hpp>)
    #include <hiimjustin000.more_icons/MoreIcons.hpp>
#else
    #include <hiimjustin000.more_icons/include/MoreIcons.hpp>
#endif

#include <Geode/ui/Notification.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

namespace eclipse::hacks::Player {
namespace iconic {
    static constexpr IconType kTypes[] = {
        IconType::Cube, IconType::Ship, IconType::Ball, IconType::Ufo, IconType::Wave,
        IconType::Robot, IconType::Spider, IconType::Swing, IconType::Jetpack,
    };

    // ---------------------------------------------------------------- Player 1 state (restored on exit)
    static std::map<IconType, int> s_originalVanilla;
    static std::map<IconType, std::string> s_originalCustom;
    static bool s_colorsChanged = false;
    static int s_origColor1 = 0, s_origColor2 = 0, s_origGlowColor = 0;
    static bool s_origGlow = false;

    // ---------------------------------------------------------------- Player 2 overrides (-1 = follow the game)
    static std::map<IconType, int> s_p2Icon;
    static std::map<IconType, std::string> s_p2Custom;
    static int s_p2Col1 = -1, s_p2Col2 = -1, s_p2GlowCol = -1, s_p2Glow = -1;

    static bool anyChange() {
        return !s_originalVanilla.empty() || s_colorsChanged || !s_p2Icon.empty() || !s_p2Custom.empty()
            || s_p2Col1 >= 0 || s_p2Col2 >= 0 || s_p2GlowCol >= 0 || s_p2Glow >= 0;
    }

    static void setVanilla(IconType type, int id) {
        auto gm = GameManager::get();
        switch (type) {
            case IconType::Cube: gm->setPlayerFrame(id); break;
            case IconType::Ship: gm->setPlayerShip(id); break;
            case IconType::Ball: gm->setPlayerBall(id); break;
            case IconType::Ufo: gm->setPlayerBird(id); break;
            case IconType::Wave: gm->setPlayerDart(id); break;
            case IconType::Robot: gm->setPlayerRobot(id); break;
            case IconType::Spider: gm->setPlayerSpider(id); break;
            case IconType::Swing: gm->setPlayerSwing(id); break;
            case IconType::Jetpack: gm->setPlayerJetpack(id); break;
            default: break;
        }
    }

    static void callUpdate(PlayerObject* player, IconType type, int id) {
        switch (type) {
            case IconType::Cube: player->updatePlayerFrame(id); break;
            case IconType::Ship: player->updatePlayerShipFrame(id); break;
            case IconType::Ball: player->updatePlayerRollFrame(id); break;
            case IconType::Ufo: player->updatePlayerBirdFrame(id); break;
            case IconType::Wave: player->updatePlayerDartFrame(id); break;
            case IconType::Robot: player->updatePlayerRobotFrame(id); break;
            case IconType::Spider: player->updatePlayerSpiderFrame(id); break;
            case IconType::Swing: player->updatePlayerSwingFrame(id); break;
            case IconType::Jetpack: player->updatePlayerJetpackFrame(id); break;
            default: break;
        }
    }

    static bool p2Overrides(IconType type) {
        return s_p2Icon.contains(type) || s_p2Custom.contains(type);
    }

    static void rememberOriginal(IconType type) {
        if (s_originalVanilla.contains(type)) return;
        s_originalVanilla[type] = GameManager::get()->activeIconForType(type);
        auto info = more_icons::activeIcon(type);
        s_originalCustom[type] = info ? info->getName() : std::string();
    }

    static void rememberColors() {
        if (s_colorsChanged) return;
        auto gm = GameManager::get();
        s_colorsChanged = true;
        s_origColor1 = gm->getPlayerColor();
        s_origColor2 = gm->getPlayerColor2();
        s_origGlowColor = gm->getPlayerGlowColor();
        s_origGlow = gm->getPlayerGlow();
    }

    // ---------------------------------------------------------------- colours
    struct Colors { int c1, c2, glowCol; bool glow; };

    static Colors colorsFor(bool p2) {
        auto gm = GameManager::get();
        Colors c{gm->getPlayerColor(), gm->getPlayerColor2(), gm->getPlayerGlowColor(), gm->getPlayerGlow()};
        if (p2) {
            std::swap(c.c1, c.c2);
            if (s_p2Col1 >= 0) c.c1 = s_p2Col1;
            if (s_p2Col2 >= 0) c.c2 = s_p2Col2;
            if (s_p2GlowCol >= 0) c.glowCol = s_p2GlowCol;
            if (s_p2Glow >= 0) c.glow = s_p2Glow != 0;
        }
        return c;
    }

    static void refreshColors() {
        auto playLayer = utils::get<PlayLayer>();
        if (!playLayer) return;
        auto gm = GameManager::get();
        if (playLayer->m_player1) {
            auto c = colorsFor(false);
            playLayer->m_player1->setColor(gm->colorForIdx(c.c1));
            playLayer->m_player1->setSecondColor(gm->colorForIdx(c.c2));
        }
        if (playLayer->m_player2) {
            auto c = colorsFor(true);
            playLayer->m_player2->setColor(gm->colorForIdx(c.c1));
            playLayer->m_player2->setSecondColor(gm->colorForIdx(c.c2));
        }
    }

    // ---------------------------------------------------------------- applying icons
    static void applyToPlayers(IconType type, int id, IconInfo* custom) {
        auto playLayer = utils::get<PlayLayer>();
        if (!playLayer) return;

        for (auto player : {playLayer->m_player1, playLayer->m_player2}) {
            if (!player) continue;
            if (player->m_isSecondPlayer && p2Overrides(type)) continue;
            callUpdate(player, type, id);
            if (custom) more_icons::updatePlayerObject(player, custom);
        }
    }

    static void applyVanilla(IconType type, int id) {
        rememberOriginal(type);
        if (more_icons::activeIcon(type)) more_icons::setIcon(nullptr, type);
        setVanilla(type, id);
        applyToPlayers(type, id, nullptr);
    }

    static void applyCustom(IconType type, IconInfo* info) {
        rememberOriginal(type);
        more_icons::setIcon(info, type);
        applyToPlayers(type, GameManager::get()->activeIconForType(type), info);
    }

    static void applyP2Vanilla(IconType type, int id) {
        s_p2Icon[type] = id;
        s_p2Custom.erase(type);
        if (auto playLayer = utils::get<PlayLayer>(); playLayer && playLayer->m_player2) {
            callUpdate(playLayer->m_player2, type, id);
        }
    }

    static void applyP2Custom(IconType type, IconInfo* info) {
        s_p2Icon.erase(type);
        s_p2Custom[type] = info->getName();
        if (auto playLayer = utils::get<PlayLayer>(); playLayer && playLayer->m_player2) {
            callUpdate(playLayer->m_player2, type, GameManager::get()->activeIconForType(type));
            more_icons::updatePlayerObject(playLayer->m_player2, info);
        }
    }

    static void setColorValue(int which, int index, bool p2) {
        // which: 0 = colour 1, 1 = colour 2, 2 = glow colour
        auto gm = GameManager::get();
        if (p2) {
            if (which == 0) s_p2Col1 = index;
            else if (which == 1) s_p2Col2 = index;
            else s_p2GlowCol = index;
        } else {
            rememberColors();
            if (which == 0) gm->setPlayerColor(index);
            else if (which == 1) gm->setPlayerColor2(index);
            else gm->m_playerGlowColor = index;
        }
        refreshColors();
    }

    static void setGlow(bool on, bool p2) {
        if (p2) {
            s_p2Glow = on ? 1 : 0;
        } else {
            rememberColors();
            GameManager::get()->setPlayerGlow(on);
        }
    }

    static void restoreAll() {
        for (auto const& [type, id] : s_originalVanilla) {
            setVanilla(type, id);
            auto const& name = s_originalCustom[type];
            more_icons::setIcon(name.empty() ? nullptr : more_icons::getIcon(name, type), type);
        }
        s_originalVanilla.clear();
        s_originalCustom.clear();

        if (s_colorsChanged) {
            auto gm = GameManager::get();
            gm->setPlayerColor(s_origColor1);
            gm->setPlayerColor2(s_origColor2);
            gm->m_playerGlowColor = s_origGlowColor;
            gm->setPlayerGlow(s_origGlow);
            s_colorsChanged = false;
        }

        s_p2Icon.clear();
        s_p2Custom.clear();
        s_p2Col1 = s_p2Col2 = s_p2GlowCol = s_p2Glow = -1;
    }

    // ---------------------------------------------------------------- randomiser
    static std::mt19937& rng() {
        static std::mt19937 gen{std::random_device{}()};
        return gen;
    }

    // ---------------------------------------------------------------- icon sets (saved looks used by the randomiser)
    static int setCount() { return config::get<int>("iconic.sets.count", 0); }

    static std::string serializeCurrent() {
        auto gm = GameManager::get();
        std::string out;
        for (auto type : kTypes) {
            auto info = more_icons::activeIcon(type);
            out += fmt::format("{}~{};", gm->activeIconForType(type), info ? info->getName() : std::string());
        }
        out += fmt::format("{},{},{},{}", gm->getPlayerColor(), gm->getPlayerColor2(), gm->getPlayerGlowColor(), gm->getPlayerGlow() ? 1 : 0);
        return out;
    }

    static void saveCurrentSet() {
        int n = setCount();
        config::set(fmt::format("iconic.set.{}", n), serializeCurrent());
        config::set("iconic.sets.count", n + 1);
    }

    static void clearSets() {
        config::set("iconic.sets.count", 0);
    }

    static std::vector<std::string> split(std::string const& text, char sep) {
        std::vector<std::string> parts;
        size_t start = 0;
        while (true) {
            auto pos = text.find(sep, start);
            if (pos == std::string::npos) {
                parts.push_back(text.substr(start));
                break;
            }
            parts.push_back(text.substr(start, pos - start));
            start = pos + 1;
        }
        return parts;
    }

    static bool applySet(int index) {
        auto data = config::get<std::string>(fmt::format("iconic.set.{}", index), "");
        if (data.empty()) return false;

        auto parts = split(data, ';');
        if (parts.size() < std::size(kTypes) + 1) return false;

        for (size_t i = 0; i < std::size(kTypes); i++) {
            auto type = kTypes[i];
            auto pos = parts[i].find('~');
            if (pos == std::string::npos) continue;
            int id = std::atoi(parts[i].substr(0, pos).c_str());
            auto name = parts[i].substr(pos + 1);
            if (!name.empty()) {
                if (auto info = more_icons::getIcon(name, type)) {
                    applyCustom(type, info);
                    continue;
                }
            }
            if (id > 0) applyVanilla(type, id);
        }

        auto colors = split(parts.back(), ',');
        if (colors.size() >= 4) {
            setColorValue(0, std::atoi(colors[0].c_str()), false);
            setColorValue(1, std::atoi(colors[1].c_str()), false);
            setColorValue(2, std::atoi(colors[2].c_str()), false);
            setGlow(std::atoi(colors[3].c_str()) != 0, false);
        }
        return true;
    }

    static int s_resets = 0;
    static int s_lastSet = -1;

    static void resetCounters() {
        s_resets = 0;
        s_lastSet = -1;
    }

    static void randomise() {
        auto gm = GameManager::get();

        struct Entry { IconType type; char const* key; };
        static constexpr Entry list[] = {
            {IconType::Cube, "player.iconicrandomiser.cube"},
            {IconType::Ship, "player.iconicrandomiser.ship"},
            {IconType::Ball, "player.iconicrandomiser.ball"},
            {IconType::Ufo, "player.iconicrandomiser.ufo"},
            {IconType::Wave, "player.iconicrandomiser.wave"},
            {IconType::Robot, "player.iconicrandomiser.robot"},
            {IconType::Spider, "player.iconicrandomiser.spider"},
            {IconType::Swing, "player.iconicrandomiser.swing"},
        };

        for (auto const& entry : list) {
            if (!config::get<bool>(entry.key, true)) continue;
            int count = gm->countForType(entry.type);
            if (count < 1) continue;

            for (int tries = 0; tries < 80; tries++) {
                int id = 1 + static_cast<int>(rng()() % static_cast<unsigned>(count));
                if (!gm->isIconUnlocked(id, entry.type)) continue;
                applyVanilla(entry.type, id);
                break;
            }
        }

        auto pick = [&](UnlockType type) {
            for (int tries = 0; tries < 80; tries++) {
                int id = static_cast<int>(rng()() % 106u);
                if (gm->isColorUnlocked(id, type)) return id;
            }
            return 0;
        };
        if (config::get<bool>("player.iconicrandomiser.col1", true)) setColorValue(0, pick(UnlockType::Col1), false);
        if (config::get<bool>("player.iconicrandomiser.col2", true)) setColorValue(1, pick(UnlockType::Col2), false);
    }

    static void onLevelReset() {
        if (!config::get<bool>("player.iconicrandomiser", false)) return;

        // 0 / empty = every attempt, otherwise only every N-th attempt
        int every = config::get<int>("player.iconicrandomiser.attempts", 0);
        s_resets++;
        if (every > 1 && s_resets % every != 0) return;

        int count = setCount();
        if (config::get<bool>("player.iconicrandomiser.sets", false) && count > 0) {
            int index = 0;
            if (count > 1) {
                bool noRepeat = config::get<bool>("player.iconicrandomiser.consecutive", false);
                for (int tries = 0; tries < 50; tries++) {
                    index = static_cast<int>(rng()() % static_cast<unsigned>(count));
                    if (!noRepeat || index != s_lastSet) break;
                }
            }
            s_lastSet = index;
            if (applySet(index)) return;
        }
        randomise();
    }

    // ---------------------------------------------------------------- hooks helpers (Player 2)
    static int p2Id(PlayerObject* self, IconType type, int id) {
        if (!self->m_isSecondPlayer) return id;
        auto it = s_p2Icon.find(type);
        return it != s_p2Icon.end() ? it->second : id;
    }

    static void p2After(PlayerObject* self, IconType type) {
        if (!self->m_isSecondPlayer) return;
        auto it = s_p2Custom.find(type);
        if (it == s_p2Custom.end()) return;
        if (auto info = more_icons::getIcon(it->second, type)) more_icons::updatePlayerObject(self, info);
    }

    // ---------------------------------------------------------------- logo
    static cocos2d::CCSprite* makeLogo() {
        auto cache = cocos2d::CCTextureCache::sharedTextureCache();
        auto texture = cache->textureForKey("eclipse-iconic-btn");
        if (!texture) {
            auto image = new cocos2d::CCImage();
            if (image->initWithImageData(const_cast<unsigned char*>(kIconicBtnPng), kIconicBtnPngSize)) {
                texture = cache->addUIImage(image, "eclipse-iconic-btn");
            }
            image->release();
        }
        return texture ? cocos2d::CCSprite::createWithTexture(texture) : nullptr;
    }

    static cocos2d::CCSprite* makeTex(char const* key, unsigned char const* data, int size) {
        auto cache = cocos2d::CCTextureCache::sharedTextureCache();
        auto texture = cache->textureForKey(key);
        if (!texture) {
            auto image = new cocos2d::CCImage();
            if (image->initWithImageData(const_cast<unsigned char*>(data), size)) texture = cache->addUIImage(image, key);
            image->release();
        }
        return texture ? cocos2d::CCSprite::createWithTexture(texture) : nullptr;
    }

    // colour modes: 0 normal, 1 RGB, 2 pastel (per player, per colour)
    static std::string modeKey(bool p2, int which) { return fmt::format("iconic.mode.{}.{}", p2 ? 2 : 1, which); }
    static int colorMode(bool p2, int which) { return config::get<int>(modeKey(p2, which), 0); }

    static cocos2d::ccColor3B hueColor(float hue, float sat, float val) {
        hue = hue - std::floor(hue);
        float h = hue * 6.f;
        int i = static_cast<int>(h);
        float f = h - i;
        float p = val * (1.f - sat), q = val * (1.f - sat * f), t = val * (1.f - sat * (1.f - f));
        float r = val, g = t, b = p;
        switch (i % 6) {
            case 1: r = q; g = val; b = p; break;
            case 2: r = p; g = val; b = t; break;
            case 3: r = p; g = q; b = val; break;
            case 4: r = t; g = p; b = val; break;
            case 5: r = val; g = p; b = q; break;
        }
        return {static_cast<GLubyte>(r * 255), static_cast<GLubyte>(g * 255), static_cast<GLubyte>(b * 255)};
    }

    static cocos2d::ccColor3B modeColor(int mode, float offset) {
        static auto start = std::chrono::steady_clock::now();
        float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        return mode == 2 ? hueColor(t * 0.15f + offset, 0.35f, 1.f) : hueColor(t * 0.2f + offset, 1.f, 1.f);
    }
}

    using namespace iconic;

    // ------------------------------------------------------------------ popup
    class IconicPopup : public geode::Popup {
    protected:
        static constexpr float W = 520.f;
        static constexpr float H = 300.f;
        static constexpr int VANILLA_PER_PAGE = 36; // 12 x 3
        static constexpr int CUSTOM_PER_PAGE = 12;  // 1 row
        static constexpr int COLOR_COUNT = 107;

        bool m_p2 = false;
        int m_tab = 0; // 0 icons, 1 colour 1, 2 colour 2, 3 glow
        IconType m_type = IconType::Cube;
        int m_vanillaPage = 0;
        int m_customPage = 0;
        cocos2d::CCNode* m_content = nullptr;

        bool init() {
            if (!Popup::init(W, H)) return false;
            this->setID("iconic-popup"_spr);
            this->refresh();
            return true;
        }

        void later() {
            geode::queueInMainThread([this] { this->refresh(); });
        }

        // the icon the given player currently uses for a type
        int currentId(IconType type, bool p2) {
            if (p2) {
                auto it = s_p2Icon.find(type);
                if (it != s_p2Icon.end()) return it->second;
            }
            return GameManager::get()->activeIconForType(type);
        }

        std::string currentCustom(IconType type, bool p2) {
            if (p2) {
                if (s_p2Icon.contains(type)) return {};
                auto it = s_p2Custom.find(type);
                if (it != s_p2Custom.end()) return it->second;
            }
            auto info = more_icons::activeIcon(type);
            return info ? info->getName() : std::string();
        }

        SimplePlayer* makeIcon(IconType type, int id, IconInfo* custom, bool p2) {
            auto gm = GameManager::get();
            auto player = SimplePlayer::create(0);
            player->updatePlayerFrame(id, type);
            auto c = colorsFor(p2);
            player->setColor(gm->colorForIdx(c.c1));
            player->setSecondColor(gm->colorForIdx(c.c2));
            if (c.glow) player->setGlowOutline(gm->colorForIdx(c.glowCol));
            else player->disableGlowOutline();
            if (custom) more_icons::updateSimplePlayer(player, custom);
            return player;
        }

        void addMark(cocos2d::CCNode* node, float size) {
            auto mark = cocos2d::CCSprite::createWithSpriteFrameName("GJ_select_001.png");
            if (!mark) return;
            mark->setScale(size / mark->getContentWidth());
            mark->setPosition({node->getContentWidth() / 2, node->getContentHeight() / 2});
            node->addChild(mark, 5);
        }

        cocos2d::CCMenuItem* makeButton(cocos2d::CCNode* sprite, Function<void()>&& onClick) {
            return gui::cocos::createSpriteExtra(sprite, [onClick = std::move(onClick)](auto) mutable { onClick(); });
        }

        cocos2d::CCMenuItem* makeLabelButton(char const* text, float width, bool selected, Function<void()>&& onClick) {
            auto sprite = ButtonSprite::create(
                text, static_cast<int>(width), true, "bigFont.fnt",
                selected ? "GJ_button_02.png" : "GJ_button_01.png", 22.f, 0.5f
            );
            return this->makeButton(sprite, std::move(onClick));
        }

        void addPager(cocos2d::CCMenu* menu, float y, int page, int pages, Function<void(int)>&& setPage) {
            if (pages <= 1) return;
            auto shared = std::make_shared<Function<void(int)>>(std::move(setPage));

            auto left = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
            left->setScale(0.5f);
            auto leftBtn = this->makeButton(left, [shared, page, pages] { (*shared)((page + pages - 1) % pages); });
            leftBtn->setPosition({24.f, y});
            menu->addChild(leftBtn);

            auto right = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
            right->setScale(0.5f);
            right->setFlipX(true);
            auto rightBtn = this->makeButton(right, [shared, page, pages] { (*shared)((page + 1) % pages); });
            rightBtn->setPosition({W - 24.f, y});
            menu->addChild(rightBtn);
        }

        cocos2d::CCLabelBMFont* addLabel(char const* text, cocos2d::CCPoint pos, float scale, bool left = true) {
            auto label = cocos2d::CCLabelBMFont::create(text, "goldFont.fnt");
            label->setScale(scale);
            label->setAnchorPoint({left ? 0.f : 1.f, 0.5f});
            label->setPosition(pos);
            m_content->addChild(label);
            return label;
        }

        void refresh() {
            if (m_content) m_content->removeFromParentAndCleanup(true);

            m_content = cocos2d::CCNode::create();
            m_content->setContentSize({W, H});
            m_content->setAnchorPoint({0.f, 0.f});
            m_content->setPosition({0.f, 0.f});
            m_mainLayer->addChild(m_content);

            auto menu = cocos2d::CCMenu::create();
            menu->setContentSize({W, H});
            menu->setAnchorPoint({0.f, 0.f});
            menu->setPosition({0.f, 0.f});
            m_content->addChild(menu);

            auto gm = GameManager::get();

            // ---- top strip: every gamemode with the icon in use (like Mega Hack)
            auto strip = cocos2d::CCLayerColor::create({30, 110, 200, 200}, W - 30.f, 62.f);
            strip->setPosition({15.f, H - 82.f});
            m_content->addChild(strip, -1);
            auto ground = cocos2d::CCLayerColor::create({60, 190, 255, 255}, W - 30.f, 14.f);
            ground->setPosition({15.f, H - 82.f});
            m_content->addChild(ground, -1);

            float x = 52.f;
            for (auto type : kTypes) {
                int id = this->currentId(type, m_p2);
                auto name = this->currentCustom(type, m_p2);
                IconInfo* custom = name.empty() ? nullptr : more_icons::getIcon(name, type);

                auto icon = this->makeIcon(type, id, custom, m_p2);
                icon->setScale(0.9f);
                auto button = this->makeButton(icon, [this, type] {
                    m_type = type;
                    m_vanillaPage = 0;
                    m_customPage = 0;
                    this->later();
                });
                button->setPosition({x, H - 56.f});
                menu->addChild(button);

                if (type == m_type) {
                    auto mark = cocos2d::CCSprite::createWithSpriteFrameName("GJ_select_001.png");
                    if (mark) {
                        mark->setScale(46.f / mark->getContentWidth());
                        mark->setPosition({x, H - 56.f});
                        m_content->addChild(mark, 3);
                    }
                }
                x += 54.f;
            }

            // ---- player + tabs row
            float rowY = H - 100.f;
            auto p1 = this->makeLabelButton("P1", 30.f, !m_p2, [this] { m_p2 = false; this->later(); });
            p1->setPosition({38.f, rowY});
            menu->addChild(p1);
            auto p2 = this->makeLabelButton("P2", 30.f, m_p2, [this] { m_p2 = true; this->later(); });
            p2->setPosition({82.f, rowY});
            menu->addChild(p2);

            static constexpr char const* tabNames[] = {"Icons", "Col 1", "Col 2", "Glow", "Extra"};
            for (int i = 0; i < 5; i++) {
                auto tab = this->makeLabelButton(tabNames[i], 54.f, m_tab == i, [this, i] {
                    m_tab = i;
                    this->later();
                });
                tab->setPosition({140.f + i * 62.f, rowY});
                menu->addChild(tab);
            }

            if (m_tab == 3) {
                bool glowOn = colorsFor(m_p2).glow;
                auto toggle = this->makeLabelButton(glowOn ? "Glow: On" : "Glow: Off", 62.f, glowOn, [this, glowOn] {
                    setGlow(!glowOn, m_p2);
                    this->later();
                });
                toggle->setPosition({W - 62.f, rowY});
                menu->addChild(toggle);
            }

            if (m_tab == 0) this->buildIcons(menu);
            else if (m_tab == 4) this->buildExtra(menu);
            else this->buildColors(menu);
        }

        void buildIcons(cocos2d::CCMenu* menu) {
            auto gm = GameManager::get();
            auto type = m_type;
            int selectedVanilla = this->currentId(type, m_p2);
            auto selectedCustom = this->currentCustom(type, m_p2);

            // ---- vanilla icons
            this->addLabel("Vanilla", {20.f, H - 124.f}, 0.45f);

            int vanillaCount = std::max(1, gm->countForType(type));
            int vanillaPages = (vanillaCount + VANILLA_PER_PAGE - 1) / VANILLA_PER_PAGE;
            m_vanillaPage = std::clamp(m_vanillaPage, 0, vanillaPages - 1);
            if (vanillaPages > 1) {
                this->addLabel(fmt::format("{}/{}", m_vanillaPage + 1, vanillaPages).c_str(), {W - 20.f, H - 124.f}, 0.35f, false);
            }

            for (int i = 0; i < VANILLA_PER_PAGE; i++) {
                int id = m_vanillaPage * VANILLA_PER_PAGE + i + 1;
                if (id > vanillaCount) break;

                bool unlocked = gm->isIconUnlocked(id, type);
                auto icon = this->makeIcon(type, id, nullptr, m_p2);
                icon->setScale(0.75f);
                if (!unlocked) icon->setOpacity(90);
                if (selectedCustom.empty() && selectedVanilla == id) this->addMark(icon, icon->getContentWidth() * 1.5f);

                auto cell = this->makeButton(icon, [this, type, id, unlocked] {
                    if (!unlocked) return;
                    if (m_p2) applyP2Vanilla(type, id);
                    else applyVanilla(type, id);
                    this->later();
                });
                cell->setPosition({62.f + (i % 12) * 36.f, H - 148.f - (i / 12) * 34.f});
                menu->addChild(cell);
            }
            this->addPager(menu, H - 183.f, m_vanillaPage, vanillaPages, [this](int page) {
                m_vanillaPage = page;
                this->later();
            });

            // ---- More Icons (new icons below)
            this->addLabel("More Icons", {20.f, 60.f}, 0.45f);

            auto customIcons = more_icons::getIcons(type);
            if (!customIcons || customIcons->empty()) {
                auto none = cocos2d::CCLabelBMFont::create(
                    geode::Loader::get()->isModLoaded("hiimjustin000.more_icons")
                        ? "No custom icons for this type"
                        : "Install the More Icons mod to see custom icons here",
                    "chatFont.fnt"
                );
                none->setScale(0.8f);
                none->setPosition({W / 2, 30.f});
                m_content->addChild(none);
                return;
            }

            int customCount = static_cast<int>(customIcons->size());
            int customPages = (customCount + CUSTOM_PER_PAGE - 1) / CUSTOM_PER_PAGE;
            m_customPage = std::clamp(m_customPage, 0, customPages - 1);
            if (customPages > 1) {
                this->addLabel(fmt::format("{}/{}", m_customPage + 1, customPages).c_str(), {W - 20.f, 60.f}, 0.35f, false);
            }

            for (int i = 0; i < CUSTOM_PER_PAGE; i++) {
                int index = m_customPage * CUSTOM_PER_PAGE + i;
                if (index >= customCount) break;

                auto info = &(*customIcons)[index];
                auto icon = this->makeIcon(type, 1, info, m_p2);
                icon->setScale(0.75f);
                auto name = info->getName();
                if (selectedCustom == name) this->addMark(icon, icon->getContentWidth() * 1.5f);

                auto cell = this->makeButton(icon, [this, type, name] {
                    auto found = more_icons::getIcon(name, type);
                    if (!found) return;
                    if (m_p2) applyP2Custom(type, found);
                    else applyCustom(type, found);
                    this->later();
                });
                cell->setPosition({62.f + i * 36.f, 32.f});
                menu->addChild(cell);
            }
            this->addPager(menu, 32.f, m_customPage, customPages, [this](int page) {
                m_customPage = page;
                this->later();
            });
        }

        void buildExtra(cocos2d::CCMenu* menu) {
            auto gm = GameManager::get();
            struct Group { char const* title; int count; int current; int id; };
            Group groups[] = {
                {"Death Effect", 20, gm->getPlayerDeathEffect(), 0},
                {"Trail", 7, gm->getPlayerStreak(), 1},
                {"Dash Effect", 6, gm->getPlayerShipFire(), 2},
            };
            float y = H - 128.f;
            for (auto const& g : groups) {
                this->addLabel(g.title, {20.f, y}, 0.45f);
                for (int i = 1; i <= g.count; i++) {
                    auto sprite = ButtonSprite::create(
                        std::to_string(i).c_str(), 18, true, "bigFont.fnt",
                        g.current == i ? "GJ_button_02.png" : "GJ_button_01.png", 20.f, 0.4f
                    );
                    int id = g.id;
                    auto cell = this->makeButton(sprite, [this, id, i] {
                        auto gm = GameManager::get();
                        if (id == 0) gm->setPlayerDeathEffect(i);
                        else if (id == 1) gm->setPlayerStreak(i);
                        else gm->setPlayerShipStreak(i);
                        this->later();
                    });
                    cell->setPosition({40.f + (i - 1) * 22.f, y - 20.f});
                    menu->addChild(cell);
                }
                y -= 56.f;
            }
        }

        void buildColors(cocos2d::CCMenu* menu) {
            auto gm = GameManager::get();
            int which = m_tab - 1; // 0 = col 1, 1 = col 2, 2 = glow
            auto current = colorsFor(m_p2);
            int selected = which == 0 ? current.c1 : (which == 1 ? current.c2 : current.glowCol);
            UnlockType unlockType = which == 0 ? UnlockType::Col1 : UnlockType::Col2;

            static constexpr char const* titles[] = {"Colour 1", "Colour 2", "Glow Colour"};
            this->addLabel(titles[which], {20.f, H - 124.f}, 0.45f);

            if (which < 2) {
                static constexpr char const* modeNames[] = {"Normal", "RGB", "Pastel"};
                int mode = colorMode(m_p2, which);
                for (int m = 0; m < 3; m++) {
                    auto b = this->makeLabelButton(modeNames[m], 52.f, mode == m, [this, which, m] {
                        config::set(modeKey(m_p2, which), m);
                        if (m == 0) {
                            auto c = colorsFor(m_p2);
                            setColorValue(which, which == 0 ? c.c1 : c.c2, m_p2);
                        }
                        this->later();
                    });
                    b->setPosition({W - 190.f + m * 58.f, H - 124.f});
                    menu->addChild(b);
                }
            }

            for (int i = 0; i < COLOR_COUNT; i++) {
                bool unlocked = gm->isColorUnlocked(i, unlockType);

                auto swatch = cocos2d::CCSprite::createWithSpriteFrameName("playerSquare_001.png");
                if (!swatch) swatch = cocos2d::CCSprite::createWithSpriteFrameName("square02_001.png");
                if (!swatch) continue;
                swatch->setColor(gm->colorForIdx(i));
                swatch->setScale(17.f / swatch->getContentWidth());
                if (!unlocked) swatch->setOpacity(70);

                // the mark is added after scaling so it keeps the swatch size
                if (i == selected) {
                    auto mark = cocos2d::CCSprite::createWithSpriteFrameName("GJ_select_001.png");
                    if (mark) {
                        mark->setScale(1.5f);
                        mark->setPosition({swatch->getContentWidth() / 2, swatch->getContentHeight() / 2});
                        swatch->addChild(mark, 5);
                    }
                }

                auto cell = this->makeButton(swatch, [this, which, i, unlocked] {
                    if (!unlocked) return;
                    setColorValue(which, i, m_p2);
                    this->later();
                });
                cell->setPosition({33.f + (i % 25) * 19.f, H - 150.f - (i / 25) * 22.f});
                menu->addChild(cell);
            }

            // preview of the result
            auto gmType = m_type;
            auto name = this->currentCustom(gmType, m_p2);
            IconInfo* custom = name.empty() ? nullptr : more_icons::getIcon(name, gmType);
            auto preview = this->makeIcon(gmType, this->currentId(gmType, m_p2), custom, m_p2);
            preview->setScale(1.4f);
            preview->setPosition({W / 2, 40.f});
            m_content->addChild(preview);
        }

    public:
        static IconicPopup* create(IconType type = IconType::Cube, bool p2 = false) {
            auto ret = new IconicPopup();
            ret->m_type = type;
            ret->m_p2 = p2;
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };

    // ------------------------------------------------------------------ saved icon sets
    struct SetData {
        std::vector<std::pair<int, std::string>> icons;
        int c1 = 0, c2 = 0, glowCol = 0;
        bool glow = false;
        bool ok = false;
    };

    static SetData parseSetData(int index) {
        SetData data;
        auto raw = config::get<std::string>(fmt::format("iconic.set.{}", index), "");
        if (raw.empty()) return data;

        auto parts = split(raw, ';');
        if (parts.size() < std::size(kTypes) + 1) return data;

        for (size_t i = 0; i < std::size(kTypes); i++) {
            auto pos = parts[i].find('~');
            if (pos == std::string::npos) {
                data.icons.emplace_back(1, std::string());
                continue;
            }
            data.icons.emplace_back(std::atoi(parts[i].substr(0, pos).c_str()), parts[i].substr(pos + 1));
        }

        auto colors = split(parts.back(), ',');
        if (colors.size() >= 4) {
            data.c1 = std::atoi(colors[0].c_str());
            data.c2 = std::atoi(colors[1].c_str());
            data.glowCol = std::atoi(colors[2].c_str());
            data.glow = std::atoi(colors[3].c_str()) != 0;
        }
        data.ok = true;
        return data;
    }

    static void removeSet(int index) {
        int n = setCount();
        for (int i = index; i + 1 < n; i++) {
            config::set(fmt::format("iconic.set.{}", i), config::get<std::string>(fmt::format("iconic.set.{}", i + 1), ""));
        }
        if (n > 0) config::set("iconic.sets.count", n - 1);
    }

    // Window that lists the saved icon sets with every gamemode
    class IconicSetsPopup : public geode::Popup {
    protected:
        static constexpr float W = 480.f;
        static constexpr float H = 280.f;
        static constexpr int PER_PAGE = 5;

        int m_page = 0;
        cocos2d::CCNode* m_content = nullptr;

        bool init() {
            if (!Popup::init(W, H)) return false;
            this->setID("iconic-sets-popup"_spr);

            auto bg = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
            bg->setContentSize({W - 14.f, H - 14.f});
            bg->setColor({70, 70, 70});
            bg->setPosition({W / 2, H / 2});
            m_mainLayer->addChild(bg);

            this->refresh();
            return true;
        }

        void later() {
            geode::queueInMainThread([this] { this->refresh(); });
        }

        cocos2d::CCMenuItem* makeButton(cocos2d::CCNode* sprite, Function<void()>&& onClick) {
            return gui::cocos::createSpriteExtra(sprite, [onClick = std::move(onClick)](auto) mutable { onClick(); });
        }

        void refresh() {
            if (m_content) m_content->removeFromParentAndCleanup(true);
            m_content = cocos2d::CCNode::create();
            m_content->setContentSize({W, H});
            m_content->setAnchorPoint({0.f, 0.f});
            m_content->setPosition({0.f, 0.f});
            m_mainLayer->addChild(m_content);

            auto menu = cocos2d::CCMenu::create();
            menu->setContentSize({W, H});
            menu->setAnchorPoint({0.f, 0.f});
            menu->setPosition({0.f, 0.f});
            m_content->addChild(menu);

            auto title = cocos2d::CCLabelBMFont::create("Load Icon Set", "bigFont.fnt");
            title->setScale(0.6f);
            title->setPosition({W / 2, H - 28.f});
            m_content->addChild(title);

            int count = setCount();
            int pages = std::max(1, (count + PER_PAGE - 1) / PER_PAGE);
            m_page = std::clamp(m_page, 0, pages - 1);

            if (count == 0) {
                auto none = cocos2d::CCLabelBMFont::create("No icon sets saved yet (More > Save Icon Set)", "chatFont.fnt");
                none->setScale(0.9f);
                none->setPosition({W / 2, H / 2});
                m_content->addChild(none);
                return;
            }

            auto gm = GameManager::get();
            for (int row = 0; row < PER_PAGE; row++) {
                int index = m_page * PER_PAGE + row;
                if (index >= count) break;
                auto data = parseSetData(index);
                if (!data.ok) continue;

                float y = H - 70.f - row * 40.f;

                auto label = cocos2d::CCLabelBMFont::create(fmt::format("Set {}", index + 1).c_str(), "goldFont.fnt");
                label->setScale(0.5f);
                label->setAnchorPoint({0.f, 0.5f});
                label->setPosition({28.f, y});
                m_content->addChild(label);

                for (size_t i = 0; i < data.icons.size() && i < std::size(kTypes); i++) {
                    auto type = kTypes[i];
                    auto icon = SimplePlayer::create(0);
                    icon->updatePlayerFrame(std::max(1, data.icons[i].first), type);
                    icon->setColor(gm->colorForIdx(data.c1));
                    icon->setSecondColor(gm->colorForIdx(data.c2));
                    if (data.glow) icon->setGlowOutline(gm->colorForIdx(data.glowCol));
                    else icon->disableGlowOutline();
                    if (!data.icons[i].second.empty()) {
                        if (auto info = more_icons::getIcon(data.icons[i].second, type)) more_icons::updateSimplePlayer(icon, info);
                    }
                    icon->setScale(0.5f);
                    icon->setPosition({108.f + i * 36.f, y});
                    m_content->addChild(icon);
                }

                auto load = ButtonSprite::create("Load", 50, true, "bigFont.fnt", "GJ_button_01.png", 24.f, 0.5f);
                auto loadBtn = this->makeButton(load, [this, index] {
                    if (applySet(index)) {
                        geode::Notification::create(fmt::format("Icon set {} loaded", index + 1), geode::NotificationIcon::Success)->show();
                    }
                });
                loadBtn->setPosition({W - 78.f, y});
                menu->addChild(loadBtn);

                auto del = ButtonSprite::create("X", 22, true, "bigFont.fnt", "GJ_button_06.png", 24.f, 0.5f);
                auto delBtn = this->makeButton(del, [this, index] {
                    removeSet(index);
                    this->later();
                });
                delBtn->setPosition({W - 34.f, y});
                menu->addChild(delBtn);
            }

            if (pages > 1) {
                auto pageLabel = cocos2d::CCLabelBMFont::create(fmt::format("{}/{}", m_page + 1, pages).c_str(), "bigFont.fnt");
                pageLabel->setScale(0.4f);
                pageLabel->setPosition({W / 2, 22.f});
                m_content->addChild(pageLabel);

                auto left = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
                left->setScale(0.5f);
                auto leftBtn = this->makeButton(left, [this, pages] {
                    m_page = (m_page + pages - 1) % pages;
                    this->later();
                });
                leftBtn->setPosition({W / 2 - 50.f, 22.f});
                menu->addChild(leftBtn);

                auto right = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
                right->setScale(0.5f);
                right->setFlipX(true);
                auto rightBtn = this->makeButton(right, [this, pages] {
                    m_page = (m_page + 1) % pages;
                    this->later();
                });
                rightBtn->setPosition({W / 2 + 50.f, 22.f});
                menu->addChild(rightBtn);
            }
        }

    public:
        static IconicSetsPopup* create() {
            auto ret = new IconicSetsPopup();
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };

    // ------------------------------------------------------------------ Iconic window (like Mega Hack)
    static bool cfgOn(std::string const& key) { return config::get<bool>(key, false); }

    class IconicMenu : public geode::Popup {
    protected:
        enum class Kind { Toggle, Soon, Icons, Colours, Settings, Save, Load, Clear };
        struct Item {
            std::string key;
            std::string label;
            Kind kind = Kind::Toggle;
        };

        static constexpr float W = 600.f;
        static constexpr float H = 290.f;

        int m_tab = 0;
        bool m_p2 = false;
        bool m_list = false;
        bool m_settings = false;
        std::string m_title;
        std::vector<Item> m_items;
        cocos2d::CCNode* m_content = nullptr;

        static std::vector<std::pair<std::string, std::vector<Item>>> sections() {
            return {
                {"Iconic", {
                    {"", "Indicator Dot", Kind::Soon},
                    {"", "Vanilla Progress Bar", Kind::Soon},
                }},
                {"Randomiser", {
                    {"player.iconicrandomiser", "Icon Randomiser"},
                    {"", "Icons", Kind::Icons},
                    {"", "Colours", Kind::Colours},
                }},
                {"General", {
                    {"bypass.unlockicons", "Unlock Icons"},
                    {"", "Default Mini Icon", Kind::Soon},
                    {"", "Frozen Animations", Kind::Soon},
                    {"", "Player 1 On Top", Kind::Soon},
                    {"", "Player On Top", Kind::Soon},
                }},
                {"Effects", {
                    {"player.nodashfire", "No Dash Fire"},
                    {"player.nodeatheffect", "No Death Effect"},
                    {"player.noghosttrail", "No Ghost Trail"},
                    {"player.novehicleparticles", "No Particles"},
                    {"player.norespawnflash", "No Respawn Flash"},
                    {"player.nospiderdash", "No Spider Dash"},
                    {"player.notrail", "No Trail"},
                    {"player.alwaystrail", "Trail Always On"},
                    {"player.switchdashfire", "Switch Dash Fire"},
                    {"", "Switch Spider Dash", Kind::Soon},
                }},
                {"Wave", {
                    {"", "No Wave Pulse", Kind::Soon},
                    {"player.nowavetrail", "No Wave Trail"},
                    {"player.nowavetrailbehind", "No Trail Behind Wave"},
                    {"player.solidwavetrail", "Solid Wave Trail"},
                    {"", "Switch Wave Trail", Kind::Soon},
                }},
                {"More", {
                    {"", "Save Icon Set", Kind::Save},
                    {"", "Load Icon Set", Kind::Load},
                    {"", "Clear Icon Sets", Kind::Clear},
                    {"player.iconicrandomiser.consecutive", "Consecutive Repeat"},
                }},
            };
        }

        bool init() {
            if (!Popup::init(W, H)) return false;
            this->setID("iconic-menu-popup"_spr);

            // dark grey panel like Mega Hack
            auto bg = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
            bg->setContentSize({W - 14.f, H - 14.f});
            bg->setColor({70, 70, 70});
            bg->setPosition({W / 2, H / 2});
            m_mainLayer->addChild(bg);

            this->refresh();
            return true;
        }

        void later() {
            geode::queueInMainThread([this] { this->refresh(); });
        }

        void openList(char const* title, std::vector<Item> items, bool settings = false) {
            auto popup = new IconicMenu();
            popup->m_list = true;
            popup->m_settings = settings;
            popup->m_title = title;
            popup->m_items = std::move(items);
            if (popup->init()) {
                popup->autorelease();
                popup->show();
            } else {
                delete popup;
            }
        }

        void onItem(Item const& item) {
            switch (item.kind) {
                case Kind::Toggle:
                    config::set(item.key, !cfgOn(item.key));
                    this->later();
                    break;
                case Kind::Soon:
                    geode::Notification::create(item.label + ": not available yet", geode::NotificationIcon::Info)->show();
                    break;
                case Kind::Icons:
                    this->openList("Randomised Icons", {
                        {"player.iconicrandomiser.cube", "Cube"}, {"player.iconicrandomiser.ship", "Ship"},
                        {"player.iconicrandomiser.ball", "Ball"}, {"player.iconicrandomiser.ufo", "UFO"},
                        {"player.iconicrandomiser.wave", "Wave"}, {"player.iconicrandomiser.robot", "Robot"},
                        {"player.iconicrandomiser.spider", "Spider"}, {"player.iconicrandomiser.swing", "Swing"},
                    });
                    break;
                case Kind::Colours:
                    this->openList("Randomised Colours", {
                        {"player.iconicrandomiser.col1", "Colour 1"}, {"player.iconicrandomiser.col2", "Colour 2"},
                    });
                    break;
                case Kind::Settings:
                    this->openList("Randomiser Settings", {
                        {"player.iconicrandomiser.sets", "Icon Set Randomiser"},
                    }, true);
                    break;
                case Kind::Save:
                    saveCurrentSet();
                    geode::Notification::create(fmt::format("Icon set {} saved", setCount()), geode::NotificationIcon::Success)->show();
                    break;
                case Kind::Load:
                    if (auto popup = IconicSetsPopup::create()) popup->show();
                    break;
                case Kind::Clear:
                    clearSets();
                    geode::Notification::create("Icon sets cleared", geode::NotificationIcon::Info)->show();
                    break;
            }
        }

        cocos2d::CCMenuItem* makeButton(cocos2d::CCNode* sprite, Function<void()>&& onClick) {
            return gui::cocos::createSpriteExtra(sprite, [onClick = std::move(onClick)](auto) mutable { onClick(); });
        }

        cocos2d::CCMenuItem* itemButton(Item const& item, float width) {
            bool on = item.kind == Kind::Toggle && cfgOn(item.key);
            auto sprite = ButtonSprite::create(
                item.label.c_str(), static_cast<int>(width), true, "bigFont.fnt",
                on ? "GJ_button_01.png" : "GJ_button_04.png", 30.f, 0.5f
            );
            if (!on) {
                // blue-grey like the Mega Hack buttons
                sprite->setColor({200, 212, 255});
            }
            if (item.kind == Kind::Soon) sprite->setOpacity(150);
            return this->makeButton(sprite, [this, item] { this->onItem(item); });
        }

        void buildStrip(cocos2d::CCMenu* menu) {
            auto strip = cocos2d::CCLayerColor::create({60, 140, 255, 255}, W - 30.f, 62.f);
            strip->setPosition({15.f, H - 82.f});
            m_content->addChild(strip, -1);
            auto ground = cocos2d::CCLayerColor::create({50, 190, 255, 255}, W - 30.f, 14.f);
            ground->setPosition({15.f, H - 82.f});
            m_content->addChild(ground, -1);

            auto gm = GameManager::get();
            auto c = colorsFor(m_p2);
            float x = 50.f;
            for (auto type : kTypes) {
                int id = gm->activeIconForType(type);
                std::string name;
                if (auto info = more_icons::activeIcon(type)) name = info->getName();
                if (m_p2) {
                    if (auto it = s_p2Icon.find(type); it != s_p2Icon.end()) {
                        id = it->second;
                        name.clear();
                    } else if (auto it2 = s_p2Custom.find(type); it2 != s_p2Custom.end()) {
                        name = it2->second;
                    }
                }
                IconInfo* custom = name.empty() ? nullptr : more_icons::getIcon(name, type);

                auto icon = SimplePlayer::create(0);
                icon->updatePlayerFrame(id, type);
                icon->setColor(gm->colorForIdx(c.c1));
                icon->setSecondColor(gm->colorForIdx(c.c2));
                if (c.glow) icon->setGlowOutline(gm->colorForIdx(c.glowCol));
                else icon->disableGlowOutline();
                if (custom) more_icons::updateSimplePlayer(icon, custom);
                icon->setScale(0.9f);

                auto button = this->makeButton(icon, [type, p2 = m_p2] {
                    if (auto popup = IconicPopup::create(type, p2)) popup->show();
                });
                button->setPosition({x, H - 56.f});
                menu->addChild(button);
                x += 46.f;
            }

            // Mega Hack circle buttons: ghost trail, particles, swap colours
            struct Circle { char const* key; unsigned char const* data; int size; std::string cfg; bool invert; };
            Circle circles[] = {
                {"eclipse-iconic-ghost", kIconicGhostPng, kIconicGhostPngSize, "player.noghosttrail", true},
                {"eclipse-iconic-particles", kIconicParticlesPng, kIconicParticlesPngSize, "player.novehicleparticles", true},
            };
            float cx = 462.f;
            for (auto const& c : circles) {
                if (auto sprite = makeTex(c.key, c.data, c.size)) {
                    sprite->setScale(34.f / sprite->getContentWidth());
                    bool off = cfgOn(c.cfg);
                    if (off) sprite->setOpacity(110);
                    auto cfg = c.cfg;
                    auto btn = this->makeButton(sprite, [this, cfg] {
                        config::set(cfg, !cfgOn(cfg));
                        this->later();
                    });
                    btn->setPosition({cx, H - 56.f});
                    menu->addChild(btn);
                }
                cx += 38.f;
            }
            {
                bool swapped = config::get<bool>("iconic.swapcolors", false);
                auto sprite = swapped ? makeTex("eclipse-iconic-sdcon", kIconicSdcOnPng, kIconicSdcOnPngSize)
                                      : makeTex("eclipse-iconic-sdcoff", kIconicSdcOffPng, kIconicSdcOffPngSize);
                if (sprite) {
                    sprite->setScale(34.f / sprite->getContentWidth());
                    auto btn = this->makeButton(sprite, [this, swapped] {
                        // swap the two colours of both players
                        auto c1 = colorsFor(false);
                        auto c2 = colorsFor(true);
                        setColorValue(0, c1.c2, false);
                        setColorValue(1, c1.c1, false);
                        setColorValue(0, c2.c2, true);
                        setColorValue(1, c2.c1, true);
                        config::set("iconic.swapcolors", !swapped);
                        this->later();
                    });
                    btn->setPosition({cx, H - 56.f});
                    menu->addChild(btn);
                }
            }

            // "1" / "2": switches the whole window between Player 1 and Player 2
            auto toggle = ButtonSprite::create(m_p2 ? "2" : "1", 22, true, "goldFont.fnt", "GJ_button_04.png", 26.f, 0.7f);
            auto toggleBtn = this->makeButton(toggle, [this] {
                m_p2 = !m_p2;
                this->later();
            });
            toggleBtn->setPosition({W - 34.f, H - 56.f});
            menu->addChild(toggleBtn);
        }

        void refresh() {
            if (m_content) m_content->removeFromParentAndCleanup(true);

            m_content = cocos2d::CCNode::create();
            m_content->setContentSize({W, H});
            m_content->setAnchorPoint({0.f, 0.f});
            m_content->setPosition({0.f, 0.f});
            m_mainLayer->addChild(m_content);

            auto menu = cocos2d::CCMenu::create();
            menu->setContentSize({W, H});
            menu->setAnchorPoint({0.f, 0.f});
            menu->setPosition({0.f, 0.f});
            m_content->addChild(menu);

            if (m_list) {
                auto title = cocos2d::CCLabelBMFont::create(m_title.c_str(), "bigFont.fnt");
                title->setScale(0.7f);
                title->setPosition({W / 2, H - 32.f});
                m_content->addChild(title);

                float y = H - 90.f;
                for (size_t i = 0; i < m_items.size(); i++) {
                    auto button = this->itemButton(m_items[i], 170.f);
                    button->setPosition({W / 2 + (i % 2 == 0 ? -95.f : 95.f), y - (i / 2) * 38.f});
                    menu->addChild(button);
                }

                if (m_settings) {
                    auto label = cocos2d::CCLabelBMFont::create("Attempts To Enable Icon Randomiser", "bigFont.fnt");
                    label->setScale(0.42f);
                    label->setPosition({W / 2, 130.f});
                    m_content->addChild(label);

                    auto hint = cocos2d::CCLabelBMFont::create("Empty = every attempt", "chatFont.fnt");
                    hint->setScale(0.7f);
                    hint->setPosition({W / 2, 112.f});
                    m_content->addChild(hint);

                    auto input = geode::TextInput::create(120.f, "every attempt");
                    input->setFilter("0123456789");
                    input->setMaxCharCount(7);
                    int current = config::get<int>("player.iconicrandomiser.attempts", 0);
                    input->setString(current > 0 ? std::to_string(current) : std::string());
                    input->setCallback([](std::string const& text) {
                        config::set("player.iconicrandomiser.attempts", text.empty() ? 0 : std::atoi(text.c_str()));
                    });
                    input->setPosition({W / 2, 80.f});
                    m_mainLayer->addChild(input);
                }
                return;
            }

            this->buildStrip(menu);

            auto all = sections();
            for (int i = 0; i < static_cast<int>(all.size()); i++) {
                auto sprite = ButtonSprite::create(
                    all[i].first.c_str(), 100, true, "bigFont.fnt",
                    m_tab == i ? "GJ_button_02.png" : "GJ_button_01.png", 26.f, 0.5f
                );
                auto tab = this->makeButton(sprite, [this, i] {
                    m_tab = i;
                    this->later();
                });
                tab->setPosition({78.f, H - 110.f - i * 30.f});
                menu->addChild(tab);
            }

            auto const& items = all[m_tab].second;
            auto heading = cocos2d::CCLabelBMFont::create(all[m_tab].first.c_str(), "bigFont.fnt");
            heading->setScale(0.7f);
            heading->setPosition({355.f, H - 104.f});
            m_content->addChild(heading);

            for (size_t i = 0; i < items.size(); i++) {
                float x = 205.f + (i % 3) * 165.f;
                float y = H - 138.f - (i / 3) * 36.f;
                bool randomiser = items[i].key == "player.iconicrandomiser";

                auto button = this->itemButton(items[i], randomiser ? 118.f : 150.f);
                button->setPosition({randomiser ? x - 16.f : x, y});
                menu->addChild(button);

                if (randomiser) {
                    // settings button right next to the Icon Randomiser button
                    auto gear = ButtonSprite::create("Set", 26, true, "bigFont.fnt", "GJ_button_04.png", 30.f, 0.45f);
                    gear->setColor({200, 212, 255});
                    auto gearBtn = this->makeButton(gear, [this] { this->onItem({"", "Settings", Kind::Settings}); });
                    gearBtn->setPosition({x + 72.f, y});
                    menu->addChild(gearBtn);
                }
            }

            if (all[m_tab].first == "More") {
                auto hint = cocos2d::CCLabelBMFont::create(
                    "Consecutive Repeat: on = the same icon set is never picked twice in a row.", "chatFont.fnt"
                );
                hint->setScale(0.62f);
                hint->setPosition({355.f, 60.f});
                m_content->addChild(hint);
            }
        }

    public:
        static IconicMenu* create() {
            auto ret = new IconicMenu();
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };

    // ------------------------------------------------------------------ hack + hooks
    class $hack(Iconic) {
        void init() override {
            i18n::addExtra("player.iconic", "Iconic");
            i18n::addExtra(
                "player.iconic.desc",
                "Adds an Iconic button to the pause menu to change icons and colours of Player 1 and Player 2 while playing, including icons from the More Icons mod."
            );

            gui::MenuTab::find("tab.player")->addToggle("player.iconic")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Iconic"; }
    };

    REGISTER_HACK(Iconic)

    class $hack(IconicRandomiser) {
        void init() override {
            static constexpr std::pair<char const*, char const*> options[] = {
                {"player.iconicrandomiser.ball", "Ball"},
                {"player.iconicrandomiser.col1", "Colour 1"},
                {"player.iconicrandomiser.col2", "Colour 2"},
                {"player.iconicrandomiser.cube", "Cube"},
                {"player.iconicrandomiser.robot", "Robot"},
                {"player.iconicrandomiser.ship", "Ship"},
                {"player.iconicrandomiser.spider", "Spider"},
                {"player.iconicrandomiser.swing", "Swing"},
                {"player.iconicrandomiser.ufo", "UFO"},
                {"player.iconicrandomiser.wave", "Wave"},
            };
            for (auto const& [key, title] : options) {
                i18n::addExtra(key, title);
                config::setIfEmpty(key, true);
            }
            i18n::addExtra("player.iconicrandomiser.sets", "Icon Set Randomiser");
            i18n::addExtra("player.iconicrandomiser.consecutive", "Consecutive Repeat");
            i18n::addExtra("player.iconicrandomiser.attempts", "Attempts");
            i18n::addExtra("player.iconicrandomiser.attempts.title", "Attempts To Enable Icon Randomiser");
            config::setIfEmpty("player.iconicrandomiser.sets", false);
            config::setIfEmpty("player.iconicrandomiser.consecutive", false);
            config::setIfEmpty("player.iconicrandomiser.attempts", 0);
            i18n::addExtra("player.iconicrandomiser", "Icon Randomiser");
            i18n::addExtra(
                "player.iconicrandomiser.desc",
                "Picks random unlocked icons and colours every time you restart the level. Choose which ones in the options (the gear button). Icon Set Randomiser uses the sets you saved with Save Set in the Iconic menu; Consecutive Repeat on = the same set is never picked twice in a row; Attempts = randomise only every N attempts (0 or empty = every attempt). Your real icons come back when you leave the level."
            );
        }

        [[nodiscard]] const char* getId() const override { return "Icon Randomiser"; }
    };

    REGISTER_HACK(IconicRandomiser)

    class $hack(IconicExtras) {
        void init() override {
            i18n::addExtra("player.switchdashfire", "Switch Dash Fire");
            i18n::addExtra("player.switchdashfire.desc", "Uses the secondary colour for the dash orb fire.");
            auto tab = gui::MenuTab::find("tab.player");
            tab->addToggle("player.switchdashfire")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Iconic Extras"; }
    };

    REGISTER_HACK(IconicExtras)

    class $modify(IconicFxHook, PlayerObject) {
        void update(float dt) override {
            PlayerObject::update(dt);
            for (int which = 0; which < 2; which++) {
                int mode = colorMode(m_isSecondPlayer, which);
                if (mode == 0) continue;
                auto color = modeColor(mode, which * 0.5f);
                if (which == 0) this->setColor(color);
                else this->setSecondColor(color);
            }
            if (m_dashFireSprite && config::get<bool>("player.switchdashfire", false)) {
                auto gm = GameManager::get();
                int index = m_isSecondPlayer ? gm->getPlayerColor() : gm->getPlayerColor2();
                m_dashFireSprite->setColor(gm->colorForIdx(index));
            }
        }
    };

    // Player 2 can use its own icons
    class $modify(IconicPlayerHook, PlayerObject) {
        void updatePlayerFrame(int id) {
            PlayerObject::updatePlayerFrame(p2Id(this, IconType::Cube, id));
            p2After(this, IconType::Cube);
        }
        void updatePlayerShipFrame(int id) {
            PlayerObject::updatePlayerShipFrame(p2Id(this, IconType::Ship, id));
            p2After(this, IconType::Ship);
        }
        void updatePlayerRollFrame(int id) {
            PlayerObject::updatePlayerRollFrame(p2Id(this, IconType::Ball, id));
            p2After(this, IconType::Ball);
        }
        void updatePlayerBirdFrame(int id) {
            PlayerObject::updatePlayerBirdFrame(p2Id(this, IconType::Ufo, id));
            p2After(this, IconType::Ufo);
        }
        void updatePlayerDartFrame(int id) {
            PlayerObject::updatePlayerDartFrame(p2Id(this, IconType::Wave, id));
            p2After(this, IconType::Wave);
        }
        void updatePlayerRobotFrame(int id) {
            PlayerObject::updatePlayerRobotFrame(p2Id(this, IconType::Robot, id));
            p2After(this, IconType::Robot);
        }
        void updatePlayerSpiderFrame(int id) {
            PlayerObject::updatePlayerSpiderFrame(p2Id(this, IconType::Spider, id));
            p2After(this, IconType::Spider);
        }
        void updatePlayerSwingFrame(int id) {
            PlayerObject::updatePlayerSwingFrame(p2Id(this, IconType::Swing, id));
            p2After(this, IconType::Swing);
        }
        void updatePlayerJetpackFrame(int id) {
            PlayerObject::updatePlayerJetpackFrame(p2Id(this, IconType::Jetpack, id));
            p2After(this, IconType::Jetpack);
        }
    };

    class $modify(IconicPauseLayerHook, PauseLayer) {
        void customSetup() override {
            PauseLayer::customSetup();

            if (!config::get<bool>("player.iconic", false)) return;

            auto gm = GameManager::get();
            auto left = this->getChildByID("left-button-menu");

            // same size as the buttons that are already there (like the quest button)
            float target = 28.f;
            if (left) {
                for (auto child : geode::cocos::CCArrayExt<cocos2d::CCNode*>(left->getChildren())) {
                    if (child->getContentWidth() > 1.f) {
                        target = child->getContentWidth() * child->getScaleX();
                        break;
                    }
                }
            }

            cocos2d::CCNode* sprite = makeLogo();
            if (sprite) {
                sprite->setScale(target / sprite->getContentWidth());
            } else {
                auto cube = SimplePlayer::create(0);
                cube->updatePlayerFrame(gm->activeIconForType(IconType::Cube), IconType::Cube);
                cube->setColor(gm->colorForIdx(gm->getPlayerColor()));
                cube->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
                sprite = geode::CircleButtonSprite::create(cube, geode::CircleBaseColor::Green, geode::CircleBaseSize::Medium);
                sprite->setScale(target / sprite->getContentWidth());
            }

            auto button = gui::cocos::createSpriteExtra(sprite, [](auto) {
                if (auto popup = IconicMenu::create()) popup->show();
            });
            button->setID("iconic-button"_spr);

            if (left) {
                left->addChild(button);
                left->updateLayout();
                // other mods add their buttons here too: lay everything out again once all of them are in
                geode::queueInMainThread([menu = geode::Ref<cocos2d::CCNode>(left)] { menu->updateLayout(); });
            } else {
                auto winSize = cocos2d::CCDirector::get()->getWinSize();
                auto menu = cocos2d::CCMenu::create();
                menu->setID("iconic-menu"_spr);
                menu->setPosition({0.f, 0.f});
                button->setPosition({35.f, winSize.height - 130.f});
                menu->addChild(button);
                this->addChild(menu);
            }
        }
    };

    class $modify(IconicPlayLayerHook, PlayLayer) {
        void resetLevel() override {
            PlayLayer::resetLevel();
            onLevelReset();
        }

        void onExit() override {
            PlayLayer::onExit();
            if (anyChange()) restoreAll();
            resetCounters();
        }
    };
}
