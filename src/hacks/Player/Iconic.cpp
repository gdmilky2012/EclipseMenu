// "Iconic": change your icons from the pause menu while playing a level.
// Shows the vanilla icons and, below them, the custom icons of the More Icons mod.
// The icons are put back to what they were when you leave the level.
#include <algorithm>
#include <map>
#include <set>
#include <string>

#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/cocos/nodes/CCMenuItemExt.hpp>
#include <modules/hack/hack.hpp>
#include <modules/i18n/translations.hpp>

#define MORE_ICONS_EVENTS
#if __has_include(<hiimjustin000.more_icons/MoreIcons.hpp>)
    #include <hiimjustin000.more_icons/MoreIcons.hpp>
#else
    #include <hiimjustin000.more_icons/include/MoreIcons.hpp>
#endif

#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

namespace eclipse::hacks::Player {
    // ------------------------------------------------------------------ state
    static std::map<IconType, int> s_originalVanilla;          // GameManager value before the first change
    static std::map<IconType, std::string> s_originalCustom;   // More Icons active icon name before the first change
    static std::set<IconType> s_changed;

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
            default: break;
        }
    }

    static void rememberOriginal(IconType type) {
        if (s_changed.contains(type)) return;
        s_changed.insert(type);
        s_originalVanilla[type] = GameManager::get()->activeIconForType(type);
        auto info = more_icons::activeIcon(type);
        s_originalCustom[type] = info ? info->getName() : std::string();
    }

    static void refreshPlayers(IconType type, int id, IconInfo* custom) {
        auto playLayer = utils::get<PlayLayer>();
        if (!playLayer) return;

        for (auto player : {playLayer->m_player1, playLayer->m_player2}) {
            if (!player) continue;
            switch (type) {
                case IconType::Cube: player->updatePlayerFrame(id); break;
                case IconType::Ship: player->updatePlayerShipFrame(id); break;
                case IconType::Ball: player->updatePlayerRollFrame(id); break;
                case IconType::Ufo: player->updatePlayerBirdFrame(id); break;
                case IconType::Wave: player->updatePlayerDartFrame(id); break;
                case IconType::Robot: player->updatePlayerRobotFrame(id); break;
                case IconType::Spider: player->updatePlayerSpiderFrame(id); break;
                case IconType::Swing: player->updatePlayerSwingFrame(id); break;
                default: break;
            }
            if (custom) more_icons::updatePlayerObject(player, custom);
        }
    }

    static void applyVanilla(IconType type, int id) {
        rememberOriginal(type);
        if (more_icons::activeIcon(type)) more_icons::setIcon(nullptr, type);
        setVanilla(type, id);
        refreshPlayers(type, id, nullptr);
    }

    static void applyCustom(IconType type, IconInfo* info) {
        rememberOriginal(type);
        more_icons::setIcon(info, type);
        refreshPlayers(type, GameManager::get()->activeIconForType(type), info);
    }

    static void restoreIcons() {
        for (auto type : s_changed) {
            setVanilla(type, s_originalVanilla[type]);
            auto const& name = s_originalCustom[type];
            more_icons::setIcon(name.empty() ? nullptr : more_icons::getIcon(name, type), type);
        }
        s_changed.clear();
        s_originalVanilla.clear();
        s_originalCustom.clear();
    }

    // ------------------------------------------------------------------ popup
    class IconicPopup : public geode::Popup {
    protected:
        static constexpr int VANILLA_PER_PAGE = 20; // 2 rows x 10
        static constexpr int CUSTOM_PER_PAGE = 10;  // 1 row x 10

        IconType m_type = IconType::Cube;
        int m_vanillaPage = 0;
        int m_customPage = 0;
        cocos2d::CCNode* m_content = nullptr;

        bool init() {
            if (!Popup::init(400.f, 275.f)) return false;
            this->setID("iconic-popup"_spr);

            auto title = cocos2d::CCLabelBMFont::create("Iconic", "goldFont.fnt");
            title->setScale(0.7f);
            m_mainLayer->addChildAtPosition(title, geode::Anchor::Top, {0.f, -16.f});

            this->refresh();
            return true;
        }

        cocos2d::CCMenuItem* makeCell(cocos2d::CCNode* sprite, Function<void()>&& onClick, bool selected) {
            auto button = gui::cocos::createSpriteExtra(sprite, [onClick = std::move(onClick)](auto) mutable { onClick(); });
            if (selected) {
                auto mark = cocos2d::CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png");
                if (mark) {
                    mark->setScale(0.45f);
                    mark->setPosition({sprite->getContentWidth() - 4.f, 4.f});
                    sprite->addChild(mark, 5);
                }
            }
            return button;
        }

        void addArrows(cocos2d::CCMenu* menu, float y, int page, int pages, Function<void(int)>&& setPage) {
            auto shared = std::make_shared<Function<void(int)>>(std::move(setPage));
            if (pages <= 1) return;

            auto label = cocos2d::CCLabelBMFont::create(fmt::format("{}/{}", page + 1, pages).c_str(), "bigFont.fnt");
            label->setScale(0.4f);
            label->setPosition({200.f, y});
            menu->addChild(label);

            auto left = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
            left->setScale(0.5f);
            auto leftBtn = gui::cocos::createSpriteExtra(left, [shared, page, pages](auto) {
                (*shared)((page + pages - 1) % pages);
            });
            leftBtn->setPosition({150.f, y});
            menu->addChild(leftBtn);

            auto right = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
            right->setScale(0.5f);
            right->setFlipX(true);
            auto rightBtn = gui::cocos::createSpriteExtra(right, [shared, page, pages](auto) {
                (*shared)((page + 1) % pages);
            });
            rightBtn->setPosition({250.f, y});
            menu->addChild(rightBtn);
        }

        void refresh() {
            if (m_content) m_content->removeFromParentAndCleanup(true);

            m_content = cocos2d::CCNode::create();
            m_content->setContentSize(m_mainLayer->getContentSize());
            m_content->setPosition({0.f, 0.f});
            m_content->setAnchorPoint({0.f, 0.f});
            m_mainLayer->addChild(m_content);

            auto menu = cocos2d::CCMenu::create();
            menu->setContentSize(m_mainLayer->getContentSize());
            menu->setPosition({0.f, 0.f});
            menu->setAnchorPoint({0.f, 0.f});
            m_content->addChild(menu);

            auto gm = GameManager::get();

            // ---- icon type tabs
            struct TypeName { IconType type; char const* name; };
            static constexpr TypeName types[] = {
                {IconType::Cube, "Cube"}, {IconType::Ship, "Ship"}, {IconType::Ball, "Ball"}, {IconType::Ufo, "UFO"},
                {IconType::Wave, "Wave"}, {IconType::Robot, "Robot"}, {IconType::Spider, "Spider"}, {IconType::Swing, "Swing"},
            };
            float tabX = 32.f;
            for (auto const& [type, name] : types) {
                auto sprite = ButtonSprite::create(
                    name, 40, true, "bigFont.fnt", type == m_type ? "GJ_button_02.png" : "GJ_button_01.png", 18.f, 0.45f
                );
                auto tab = gui::cocos::createSpriteExtra(sprite, [this, type = type](auto) {
                    m_type = type;
                    m_vanillaPage = 0;
                    m_customPage = 0;
                    geode::queueInMainThread([this] { this->refresh(); });
                });
                tab->setPosition({tabX, 232.f});
                menu->addChild(tab);
                tabX += 48.f;
            }

            auto type = m_type;
            auto selectedVanilla = gm->activeIconForType(type);
            auto selectedCustom = more_icons::activeIcon(type);

            auto makePlayer = [&](int id) {
                auto player = SimplePlayer::create(0);
                player->updatePlayerFrame(id, type);
                player->setColor(gm->colorForIdx(gm->getPlayerColor()));
                player->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
                player->setScale(0.8f);
                return player;
            };

            // ---- vanilla icons (2 rows)
            auto vanillaLabel = cocos2d::CCLabelBMFont::create("Vanilla", "goldFont.fnt");
            vanillaLabel->setScale(0.5f);
            vanillaLabel->setAnchorPoint({0.f, 0.5f});
            vanillaLabel->setPosition({20.f, 205.f});
            m_content->addChild(vanillaLabel);

            int vanillaCount = std::max(1, gm->countForType(type));
            int vanillaPages = (vanillaCount + VANILLA_PER_PAGE - 1) / VANILLA_PER_PAGE;
            m_vanillaPage = std::clamp(m_vanillaPage, 0, vanillaPages - 1);

            for (int i = 0; i < VANILLA_PER_PAGE; i++) {
                int id = m_vanillaPage * VANILLA_PER_PAGE + i + 1;
                if (id > vanillaCount) break;

                bool selected = !selectedCustom && selectedVanilla == id;
                auto cell = this->makeCell(makePlayer(id), [type, id] { applyVanilla(type, id); }, selected);
                cell->setPosition({35.f + (i % 10) * 36.f, 175.f - (i / 10) * 38.f});
                menu->addChild(cell);
            }
            this->addArrows(menu, 112.f, m_vanillaPage, vanillaPages, [this](int page) {
                m_vanillaPage = page;
                geode::queueInMainThread([this] { this->refresh(); });
            });

            // ---- More Icons (new icons below)
            auto customLabel = cocos2d::CCLabelBMFont::create("More Icons", "goldFont.fnt");
            customLabel->setScale(0.5f);
            customLabel->setAnchorPoint({0.f, 0.5f});
            customLabel->setPosition({20.f, 90.f});
            m_content->addChild(customLabel);

            auto customIcons = more_icons::getIcons(type);
            if (!customIcons || customIcons->empty()) {
                auto none = cocos2d::CCLabelBMFont::create(
                    geode::Loader::get()->isModLoaded("hiimjustin000.more_icons")
                        ? "No custom icons for this type"
                        : "Install the More Icons mod to see custom icons here",
                    "chatFont.fnt"
                );
                none->setScale(0.8f);
                none->setPosition({200.f, 55.f});
                m_content->addChild(none);
                return;
            }

            int customCount = static_cast<int>(customIcons->size());
            int customPages = (customCount + CUSTOM_PER_PAGE - 1) / CUSTOM_PER_PAGE;
            m_customPage = std::clamp(m_customPage, 0, customPages - 1);

            for (int i = 0; i < CUSTOM_PER_PAGE; i++) {
                int index = m_customPage * CUSTOM_PER_PAGE + i;
                if (index >= customCount) break;

                auto info = &(*customIcons)[index];
                auto player = SimplePlayer::create(0);
                player->setColor(gm->colorForIdx(gm->getPlayerColor()));
                player->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
                player->setScale(0.8f);
                more_icons::updateSimplePlayer(player, info);

                bool selected = selectedCustom && selectedCustom->getName() == info->getName();
                auto name = info->getName();
                auto cell = this->makeCell(player, [type, name] {
                    if (auto found = more_icons::getIcon(name, type)) applyCustom(type, found);
                }, selected);
                cell->setPosition({35.f + i * 36.f, 62.f});
                menu->addChild(cell);
            }
            this->addArrows(menu, 24.f, m_customPage, customPages, [this](int page) {
                m_customPage = page;
                geode::queueInMainThread([this] { this->refresh(); });
            });
        }

    public:
        static IconicPopup* create() {
            auto ret = new IconicPopup();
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
                "Adds an Iconic button to the pause menu to change your icon while playing, including icons from the More Icons mod."
            );

            gui::MenuTab::find("tab.player")->addToggle("player.iconic")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Iconic"; }
    };

    REGISTER_HACK(Iconic)

    class $modify(IconicPauseLayerHook, PauseLayer) {
        void customSetup() override {
            PauseLayer::customSetup();

            if (!config::get<"player.iconic", bool>(false)) return;

            auto gm = GameManager::get();

            // logo: the player's current cube inside a round green button
            auto cube = SimplePlayer::create(0);
            cube->updatePlayerFrame(gm->activeIconForType(IconType::Cube), IconType::Cube);
            cube->setColor(gm->colorForIdx(gm->getPlayerColor()));
            cube->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
            if (auto custom = more_icons::activeIcon(IconType::Cube)) more_icons::updateSimplePlayer(cube, custom);

            // Mega Hack's Iconic logo; falls back to the round cube button if the texture is missing
            cocos2d::CCNode* sprite = cocos2d::CCSprite::create("iconic_btn.png"_spr);
            if (!sprite) sprite = CircleButtonSprite::create(cube, CircleBaseColor::Green, CircleBaseSize::Medium);
            auto button = gui::cocos::createSpriteExtra(sprite, [onClick = std::move(onClick)](auto) mutable { onClick(); });
            if (selected) {
                auto mark = cocos2d::CCSprite::createWithSpriteFrameName("GJ_completesIcon_001.png");
                if (mark) {
                    mark->setScale(0.45f);
                    mark->setPosition({sprite->getContentWidth() - 4.f, 4.f});
                    sprite->addChild(mark, 5);
                }
            }
            return button;
        }

        void addArrows(cocos2d::CCMenu* menu, float y, int page, int pages, Function<void(int)>&& setPage) {
            auto shared = std::make_shared<Function<void(int)>>(std::move(setPage));
            if (pages <= 1) return;

            auto label = cocos2d::CCLabelBMFont::create(fmt::format("{}/{}", page + 1, pages).c_str(), "bigFont.fnt");
            label->setScale(0.4f);
            label->setPosition({200.f, y});
            menu->addChild(label);

            auto left = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
            left->setScale(0.5f);
            auto leftBtn = gui::cocos::createSpriteExtra(left, [shared, page, pages](auto) {
                (*shared)((page + pages - 1) % pages);
            });
            leftBtn->setPosition({150.f, y});
            menu->addChild(leftBtn);

            auto right = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
            right->setScale(0.5f);
            right->setFlipX(true);
            auto rightBtn = gui::cocos::createSpriteExtra(right, [shared, page, pages](auto) {
                (*shared)((page + 1) % pages);
            });
            rightBtn->setPosition({250.f, y});
            menu->addChild(rightBtn);
        }

        void refresh() {
            if (m_content) m_content->removeFromParentAndCleanup(true);

            m_content = cocos2d::CCNode::create();
            m_content->setContentSize(m_mainLayer->getContentSize());
            m_content->setPosition({0.f, 0.f});
            m_content->setAnchorPoint({0.f, 0.f});
            m_mainLayer->addChild(m_content);

            auto menu = cocos2d::CCMenu::create();
            menu->setContentSize(m_mainLayer->getContentSize());
            menu->setPosition({0.f, 0.f});
            menu->setAnchorPoint({0.f, 0.f});
            m_content->addChild(menu);

            auto gm = GameManager::get();

            // ---- icon type tabs
            struct TypeName { IconType type; char const* name; };
            static constexpr TypeName types[] = {
                {IconType::Cube, "Cube"}, {IconType::Ship, "Ship"}, {IconType::Ball, "Ball"}, {IconType::Ufo, "UFO"},
                {IconType::Wave, "Wave"}, {IconType::Robot, "Robot"}, {IconType::Spider, "Spider"}, {IconType::Swing, "Swing"},
            };
            float tabX = 32.f;
            for (auto const& [type, name] : types) {
                auto sprite = ButtonSprite::create(
                    name, 40, true, "bigFont.fnt", type == m_type ? "GJ_button_02.png" : "GJ_button_01.png", 18.f, 0.45f
                );
                auto tab = gui::cocos::createSpriteExtra(sprite, [this, type = type](auto) {
                    m_type = type;
                    m_vanillaPage = 0;
                    m_customPage = 0;
                    geode::queueInMainThread([this] { this->refresh(); });
                });
                tab->setPosition({tabX, 232.f});
                menu->addChild(tab);
                tabX += 48.f;
            }

            auto type = m_type;
            auto selectedVanilla = gm->activeIconForType(type);
            auto selectedCustom = more_icons::activeIcon(type);

            auto makePlayer = [&](int id) {
                auto player = SimplePlayer::create(0);
                player->updatePlayerFrame(id, type);
                player->setColor(gm->colorForIdx(gm->getPlayerColor()));
                player->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
                player->setScale(0.8f);
                return player;
            };

            // ---- vanilla icons (2 rows)
            auto vanillaLabel = cocos2d::CCLabelBMFont::create("Vanilla", "goldFont.fnt");
            vanillaLabel->setScale(0.5f);
            vanillaLabel->setAnchorPoint({0.f, 0.5f});
            vanillaLabel->setPosition({20.f, 205.f});
            m_content->addChild(vanillaLabel);

            int vanillaCount = std::max(1, gm->countForType(type));
            int vanillaPages = (vanillaCount + VANILLA_PER_PAGE - 1) / VANILLA_PER_PAGE;
            m_vanillaPage = std::clamp(m_vanillaPage, 0, vanillaPages - 1);

            for (int i = 0; i < VANILLA_PER_PAGE; i++) {
                int id = m_vanillaPage * VANILLA_PER_PAGE + i + 1;
                if (id > vanillaCount) break;

                bool selected = !selectedCustom && selectedVanilla == id;
                auto cell = this->makeCell(makePlayer(id), [type, id] { applyVanilla(type, id); }, selected);
                cell->setPosition({35.f + (i % 10) * 36.f, 175.f - (i / 10) * 38.f});
                menu->addChild(cell);
            }
            this->addArrows(menu, 112.f, m_vanillaPage, vanillaPages, [this](int page) {
                m_vanillaPage = page;
                geode::queueInMainThread([this] { this->refresh(); });
            });

            // ---- More Icons (new icons below)
            auto customLabel = cocos2d::CCLabelBMFont::create("More Icons", "goldFont.fnt");
            customLabel->setScale(0.5f);
            customLabel->setAnchorPoint({0.f, 0.5f});
            customLabel->setPosition({20.f, 90.f});
            m_content->addChild(customLabel);

            auto customIcons = more_icons::getIcons(type);
            if (!customIcons || customIcons->empty()) {
                auto none = cocos2d::CCLabelBMFont::create(
                    geode::Loader::get()->isModLoaded("hiimjustin000.more_icons")
                        ? "No custom icons for this type"
                        : "Install the More Icons mod to see custom icons here",
                    "chatFont.fnt"
                );
                none->setScale(0.8f);
                none->setPosition({200.f, 55.f});
                m_content->addChild(none);
                return;
            }

            int customCount = static_cast<int>(customIcons->size());
            int customPages = (customCount + CUSTOM_PER_PAGE - 1) / CUSTOM_PER_PAGE;
            m_customPage = std::clamp(m_customPage, 0, customPages - 1);

            for (int i = 0; i < CUSTOM_PER_PAGE; i++) {
                int index = m_customPage * CUSTOM_PER_PAGE + i;
                if (index >= customCount) break;

                auto info = &(*customIcons)[index];
                auto player = SimplePlayer::create(0);
                player->setColor(gm->colorForIdx(gm->getPlayerColor()));
                player->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
                player->setScale(0.8f);
                more_icons::updateSimplePlayer(player, info);

                bool selected = selectedCustom && selectedCustom->getName() == info->getName();
                auto name = info->getName();
                auto cell = this->makeCell(player, [type, name] {
                    if (auto found = more_icons::getIcon(name, type)) applyCustom(type, found);
                }, selected);
                cell->setPosition({35.f + i * 36.f, 62.f});
                menu->addChild(cell);
            }
            this->addArrows(menu, 24.f, m_customPage, customPages, [this](int page) {
                m_customPage = page;
                geode::queueInMainThread([this] { this->refresh(); });
            });
        }

    public:
        static IconicPopup* create() {
            auto ret = new IconicPopup();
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
                "Adds an Iconic button to the pause menu to change your icon while playing, including icons from the More Icons mod."
            );

            gui::MenuTab::find("tab.player")->addToggle("player.iconic")->setDescription()->handleKeybinds();
        }

        [[nodiscard]] const char* getId() const override { return "Iconic"; }
    };

    REGISTER_HACK(Iconic)

    class $modify(IconicPauseLayerHook, PauseLayer) {
        void customSetup() override {
            PauseLayer::customSetup();

            if (!config::get<"player.iconic", bool>(false)) return;

            auto gm = GameManager::get();

            // logo: the player's current cube inside a round green button
            auto cube = SimplePlayer::create(0);
            cube->updatePlayerFrame(gm->activeIconForType(IconType::Cube), IconType::Cube);
            cube->setColor(gm->colorForIdx(gm->getPlayerColor()));
            cube->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
            if (auto custom = more_icons::activeIcon(IconType::Cube)) more_icons::updateSimplePlayer(cube, custom);

            auto sprite = CircleButtonSprite::create(cube, CircleBaseColor::Green, CircleBaseSize::Medium);
            auto button = gui::cocos::createSpriteExtra(sprite, [](auto) {
                if (auto popup = IconicPopup::create()) popup->show();
            });
            button->setID("iconic-button"_spr);

            // below the other buttons in the left column (top-left of the screen)
            if (auto left = this->getChildByID("left-button-menu")) {
                left->addChild(button);
                left->updateLayout();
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
        void onExit() override {
            PlayLayer::onExit();
            if (!s_changed.empty()) restoreIcons();
        }
    };
}
