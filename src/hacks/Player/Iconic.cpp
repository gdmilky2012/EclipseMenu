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

#include <cstdlib>
#include <functional>
#include <memory>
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
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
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

    // the icon type of the gamemode a player object is in right now
    static IconType currentType(PlayerObject* player) {
        if (player->m_isShip) return IconType::Ship;
        if (player->m_isBall) return IconType::Ball;
        if (player->m_isBird) return IconType::Ufo;
        if (player->m_isDart) return IconType::Wave;
        if (player->m_isRobot) return IconType::Robot;
        if (player->m_isSpider) return IconType::Spider;
        if (player->m_isSwing) return IconType::Swing;
        return IconType::Cube;
    }

    // puts the icon of the player's current gamemode back on screen (after another type was updated)
    static void refreshCurrent(PlayerObject* player, IconType justUpdated) {
        auto cur = currentType(player);
        if (cur == justUpdated) return;
        int id = GameManager::get()->activeIconForType(cur);
        IconInfo* info = more_icons::activeIcon(cur);
        if (player->m_isSecondPlayer) {
            if (auto it = s_p2Icon.find(cur); it != s_p2Icon.end()) {
                id = it->second;
                info = nullptr;
            } else if (auto ic = s_p2Custom.find(cur); ic != s_p2Custom.end()) {
                info = more_icons::getIcon(ic->second, cur);
            }
        }
        callUpdate(player, cur, id);
        if (info) more_icons::updatePlayerObject(player, info);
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
            // updating another gamemode's icon (applying a whole set / the randomiser updates every
            // gamemode, the swing last) must not leave that icon on screen: show the icon of the
            // gamemode the player is in right now again
            refreshCurrent(player, type);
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

    // the randomiser really changes your icons: forget the "original" ones so nothing is put back
    // when the level is left
    static void commitChanges() {
        s_originalVanilla.clear();
        s_originalCustom.clear();
        s_colorsChanged = false;
    }

    // ---------------------------------------------------------------- randomiser
    static std::mt19937& rng() {
        static std::mt19937 gen{std::random_device{}()};
        return gen;
    }

    // ---------------------------------------------------------------- icon sets (saved looks used by the randomiser)
    static int setCount() { return config::get<int>("iconic.sets.count", 0); }
    // sets ticked in "Choose Icon Set" (all of them by default) are the ones the Icon Set Randomiser uses
    static bool setSelected(int index) { return config::get<bool>(fmt::format("iconic.setsel.{}", index), true); }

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
        config::set(fmt::format("iconic.setsel.{}", n), true);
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
            // only the sets ticked in "Choose Icon Set" (all saved sets are ticked by default)
            std::vector<int> pool;
            for (int i = 0; i < count; i++) {
                if (setSelected(i)) pool.push_back(i);
            }
            // nothing ticked = every saved set is used
            if (pool.empty()) {
                for (int i = 0; i < count; i++) pool.push_back(i);
            }
            if (!pool.empty()) {
                int index = pool[0];
                if (pool.size() > 1) {
                    bool noRepeat = config::get<bool>("player.iconicrandomiser.consecutive", false);
                    for (int tries = 0; tries < 50; tries++) {
                        index = pool[rng()() % pool.size()];
                        if (!noRepeat || index != s_lastSet) break;
                    }
                }
                s_lastSet = index;
                if (applySet(index)) {
                    commitChanges();
                    return;
                }
            }
        }
        randomise();
        commitChanges();
    }

    // ---------------------------------------------------------------- hooks helpers (Player 2)
    // Iconic only touches the icons/colours while it is switched on (or the Icon Randomiser is), so
    // another mod (Mega Hack Iconic) can be used instead without the two fighting over Player 2
    static bool iconicActive() {
        return config::get<bool>("player.iconic", false) || config::get<bool>("player.iconicrandomiser", false);
    }

    static int p2Id(PlayerObject* self, IconType type, int id) {
        if (!iconicActive()) return id;
        if (!self->m_isSecondPlayer) return id;
        auto it = s_p2Icon.find(type);
        return it != s_p2Icon.end() ? it->second : id;
    }

    static void p2After(PlayerObject* self, IconType type) {
        if (!iconicActive()) return;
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
            config::set(fmt::format("iconic.setsel.{}", i), setSelected(i + 1));
        }
        if (n > 0) config::set("iconic.sets.count", n - 1);
    }

    // Window that lists the saved icon sets with every gamemode
    class IconicSetsPopup : public geode::Popup {
    protected:
        static constexpr float W = 560.f;
        static constexpr float H = 290.f;
        static constexpr int PER_PAGE = 5;

        int m_page = 0;
        bool m_choose = false; // "Choose Icon Set": a checkbox per set instead of Load / X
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

            auto title = cocos2d::CCLabelBMFont::create(m_choose ? "Choose Icon Set" : "Load Icon Set", "bigFont.fnt");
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
                    icon->setScale(0.7f);
                    icon->setPosition({100.f + i * 38.f, y});
                    m_content->addChild(icon);
                }

                if (m_choose) {
                    auto box = cocos2d::CCSprite::createWithSpriteFrameName(setSelected(index) ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png");
                    box->setScale(1.1f);
                    auto boxBtn = this->makeButton(box, [index, box] {
                        bool now = !setSelected(index);
                        config::set(fmt::format("iconic.setsel.{}", index), now);
                        if (auto frame = cocos2d::CCSpriteFrameCache::get()->spriteFrameByName(now ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png")) {
                            box->setDisplayFrame(frame);
                        }
                    });
                    boxBtn->setPosition({W - 58.f, y});
                    menu->addChild(boxBtn);
                    continue;
                }

                auto load = ButtonSprite::create("Load", 50, true, "bigFont.fnt", "GJ_button_01.png", 24.f, 0.5f);
                auto loadBtn = this->makeButton(load, [this, index] {
                    if (applySet(index)) {
                        geode::Notification::create(fmt::format("Icon set {} loaded", index + 1), geode::NotificationIcon::Success)->show();
                    }
                });
                loadBtn->setPosition({W - 88.f, y});
                menu->addChild(loadBtn);

                auto del = ButtonSprite::create("X", 22, true, "bigFont.fnt", "GJ_button_06.png", 24.f, 0.5f);
                auto delBtn = this->makeButton(del, [this, index] {
                    removeSet(index);
                    this->later();
                });
                delBtn->setPosition({W - 38.f, y});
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
        static IconicSetsPopup* create(bool choose = false) {
            auto ret = new IconicSetsPopup();
            ret->m_choose = choose;
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };

    #include "IconicWindow.hpp"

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

    // Only hooked while the Iconic toggle is on: when it is off, Iconic does not touch the player at all
    class $modify(IconicFxHook, PlayerObject) {
        ADD_HOOKS_DELEGATE("player.iconic");

        void update(float dt) override {
            PlayerObject::update(dt);
            auto gm = GameManager::get();
            bool p2 = m_isSecondPlayer;
            bool active = iconicActive();
            for (int which = 0; which < 2 && active; which++) {
                int mode = colorMode(p2, which);
                if (mode == 0) continue;
                cocos2d::ccColor3B color;
                if (mode == 3) {
                    int packed = config::get<int>(fmt::format("iconic.custom.{}.{}", p2 ? 2 : 1, which), 0);
                    color = {static_cast<GLubyte>((packed >> 16) & 255), static_cast<GLubyte>((packed >> 8) & 255), static_cast<GLubyte>(packed & 255)};
                } else if (mode == 4 || mode == 5) {
                    auto c = colorsFor(p2);
                    std::vector<cocos2d::ccColor3B> stops = {gm->colorForIdx(c.c1), gm->colorForIdx(c.c2)};
                    if (mode == 5) stops.push_back(gm->colorForIdx(c.glowCol));
                    static auto start = std::chrono::steady_clock::now();
                    float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count() * 0.6f;
                    float pos = std::fmod(t, static_cast<float>(stops.size()));
                    size_t i = static_cast<size_t>(pos);
                    float f = pos - static_cast<float>(i);
                    auto a = stops[i % stops.size()];
                    auto b = stops[(i + 1) % stops.size()];
                    color = {static_cast<GLubyte>(a.r + (b.r - a.r) * f), static_cast<GLubyte>(a.g + (b.g - a.g) * f), static_cast<GLubyte>(a.b + (b.b - a.b) * f)};
                } else {
                    color = modeColor(mode, which * 0.5f);
                }
                if (which == 0) this->setColor(color);
                else this->setSecondColor(color);
            }

            int trailCol = active ? config::get<int>(fmt::format("iconic.pal.Trail Col.{}", p2 ? 2 : 1), -1) : -1;
            if (trailCol >= 0 && m_regularTrail) m_regularTrail->setColor(gm->colorForIdx(trailCol));

            if (m_dashFireSprite) {
                int dashCol = active ? config::get<int>(fmt::format("iconic.pal.Dash Effect.{}", p2 ? 2 : 1), -1) : -1;
                if (dashCol >= 0) m_dashFireSprite->setColor(gm->colorForIdx(dashCol));
            }
        }
    };

    // Switch Dash Fire has its own toggle, so it has its own hook
    class $modify(IconicDashFireHook, PlayerObject) {
        ADD_HOOKS_DELEGATE("player.switchdashfire");

        void update(float dt) override {
            PlayerObject::update(dt);
            if (!m_dashFireSprite) return;
            auto gm = GameManager::get();
            int index = m_isSecondPlayer ? gm->getPlayerColor() : gm->getPlayerColor2();
            m_dashFireSprite->setColor(gm->colorForIdx(index));
        }
    };

    // Player 2 can use its own icons (only hooked while the Iconic toggle is on)
    class $modify(IconicPlayerHook, PlayerObject) {
        ADD_HOOKS_DELEGATE("player.iconic");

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

    // true while the garage was opened from the pause menu (back must return to the pause menu)
    static bool s_garageFromPause = false;
    // the game remembers which scene a level was started from (to return there); the garage overwrites it
    static int s_savedSceneEnum = -1;

    // The garage is a separate scene: when it is closed the old scene enters again and the game
    // starts running behind the pause menu. Pause the level again as soon as that happens.
    class RepauseWatcher : public cocos2d::CCNode {
    public:
        bool m_armed = false;

        static RepauseWatcher* create() {
            auto ret = new RepauseWatcher();
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        void onEnter() override {
            cocos2d::CCNode::onEnter();
            if (!m_armed) return;
            m_armed = false;
            if (s_savedSceneEnum >= 0) GameManager::get()->m_sceneEnum = s_savedSceneEnum;
            geode::queueInMainThread([] {
                if (auto playLayer = PlayLayer::get()) playLayer->pauseSchedulerAndActions();
            });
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

            // the pause button now opens the normal garage; the Iconic features live behind a button there
            auto watcher = RepauseWatcher::create();
            if (watcher) this->addChild(watcher);
            auto button = gui::cocos::createSpriteExtra(sprite, [watcher = geode::Ref<RepauseWatcher>(watcher)](auto) {
                if (watcher) watcher->m_armed = true;
                s_savedSceneEnum = GameManager::get()->m_sceneEnum;
                s_garageFromPause = true; // read by the garage's init, which runs inside scene()
                auto scene = GJGarageLayer::scene();
                s_garageFromPause = false;
                if (scene) cocos2d::CCDirector::get()->pushScene(cocos2d::CCTransitionFade::create(0.5f, scene));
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

    class $modify(IconicGarageHook, GJGarageLayer) {
        struct Fields {
            bool m_fromPause = false;
        };

        // opened from the pause menu: going back pops to the level (pause menu), not the main menu
        void onBack(cocos2d::CCObject* sender) {
            if (m_fields->m_fromPause) {
                m_fields->m_fromPause = false;
                if (s_savedSceneEnum >= 0) GameManager::get()->m_sceneEnum = s_savedSceneEnum;
                cocos2d::CCDirector::get()->popSceneWithTransition(0.5f, cocos2d::PopTransition::kPopTransitionFade);
                return;
            }
            GJGarageLayer::onBack(sender);
        }

        bool init() override {
            m_fields->m_fromPause = s_garageFromPause;
            s_garageFromPause = false;
            if (!GJGarageLayer::init()) return false;
            if (!config::get<bool>("player.iconic", false)) return true;

            cocos2d::CCNode* sprite = makeLogo();
            if (sprite) {
                sprite->setScale(31.f / sprite->getContentWidth());
            } else {
                auto cube = SimplePlayer::create(0);
                cube->updatePlayerFrame(GameManager::get()->activeIconForType(IconType::Cube), IconType::Cube);
                sprite = geode::CircleButtonSprite::create(cube, geode::CircleBaseColor::Green, geode::CircleBaseSize::Medium);
                sprite->setScale(31.f / sprite->getContentWidth());
            }
            auto button = gui::cocos::createSpriteExtra(sprite, [](auto) {
                if (auto popup = iconicui::Menu::create()) popup->show();
            });
            button->setID("iconic-button"_spr);

            auto winSize = cocos2d::CCDirector::get()->getWinSize();
            auto menu = cocos2d::CCMenu::create();
            menu->setID("iconic-menu"_spr);
            menu->setPosition({0.f, 0.f});
            // under the other buttons of the left column (below the "customize" buttons)
            button->setPosition({29.5f, 78.f});
            menu->addChild(button);
            this->addChild(menu, 20);
            return true;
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
