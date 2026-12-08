// Mega Hack style Iconic window + garage (included from Iconic.cpp)
namespace iconicui {
    static constexpr float W = 650.f;
    static constexpr float H = 293.f;
    static float tx(float px) { return (px - 104.f) / 2.25f; }
    static float ty(float py) { return H - (py - 30.f) / 2.25f; }

    static constexpr IconType kOrder[] = {
        IconType::Cube, IconType::Ship, IconType::Jetpack, IconType::Ball, IconType::Ufo,
        IconType::Wave, IconType::Robot, IconType::Spider, IconType::Swing,
    };

    static constexpr unsigned char kTargets[107][3] = { {253,212,206},
        {255,125,125},
        {254,58,59},
        {254,0,0},
        {150,0,1},
        {112,0,0},
        {82,2,1},
        {61,47,47},
        {175,0,75},
        {128,80,80},
        {122,54,53},
        {80,36,35},
        {255,185,115},
        {254,160,64},
        {255,125,1},
        {255,75,0},
        {175,75,0},
        {163,98,70},
        {76,65,61},
        {86,52,40},
        {150,50,0},
        {72,59,53},
        {91,39,0},
        {64,55,46},
        {255,255,191},
        {255,249,127},
        {255,255,0},
        {125,126,0},
        {253,223,159},
        {255,185,1},
        {150,100,1},
        {80,50,14},
        {98,88,76},
        {87,77,67},
        {109,83,58},
        {67,62,58},
        {95,110,87},
        {177,255,109},
        {125,255,0},
        {0,255,1},
        {210,255,50},
        {75,175,0},
        {100,150,0},
        {0,174,76},
        {0,255,125},
        {0,150,0},
        {0,96,0},
        {0,65,1},
        {95,110,103},
        {84,111,104},
        {1,255,193},
        {0,255,255},
        {78,111,90},
        {67,161,137},
        {59,74,71},
        {56,68,66},
        {0,150,99},
        {0,126,125},
        {0,96,95},
        {0,64,64},
        {160,255,255},
        {0,199,254},
        {0,125,254},
        {0,0,254},
        {0,75,176},
        {47,47,83},
        {47,48,76},
        {47,48,66},
        {0,100,150},
        {0,73,108},
        {0,50,75},
        {47,56,61},
        {118,189,255},
        {80,128,174},
        {50,83,116},
        {55,62,68},
        {189,181,254},
        {78,79,110},
        {125,0,254},
        {100,0,150},
        {183,128,255},
        {74,0,175},
        {62,6,141},
        {54,8,96},
        {78,77,143},
        {112,73,164},
        {84,54,126},
        {63,57,71},
        {252,182,255},
        {254,0,124},
        {150,0,100},
        {102,2,62},
        {255,0,254},
        {185,0,254},
        {125,1,125},
        {71,1,53},
        {250,127,254},
        {175,87,174},
        {129,67,130},
        {95,49,95},
        {255,255,255},
        {224,224,224},
        {175,175,175},
        {128,128,128},
        {90,90,90},
        {64,64,64},
        {0,0,0} };

    static bool hasFrame(char const* name) {
        return cocos2d::CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name) != nullptr;
    }

    static cocos2d::CCMenuItem* mk(cocos2d::CCNode* sprite, Function<void()>&& onClick) {
        return gui::cocos::createSpriteExtra(sprite, [onClick = std::move(onClick)](auto) mutable { onClick(); });
    }

    // palette cell positions (window coordinates), same order as kTargets
    static std::vector<cocos2d::CCPoint> const& paletteCells() {
        static std::vector<cocos2d::CCPoint> cells;
        if (cells.empty()) {
            auto add = [&](float px, float py) { cells.push_back({tx(px), ty(py)}); };
            for (int g = 0; g < 4; g++)
                for (int r = 0; r < 3; r++)
                    for (int c = 0; c < 4; c++) add(153.f + 180.f * g + 40.f * c, 355.f + 41.f * r);
            for (int g = 0; g < 4; g++) {
                for (int r = 0; r < 3; r++)
                    for (int c = 0; c < 4; c++) add(153.f + 180.f * g + 40.f * c, 499.f + 41.f * r);
                if (g == 1) for (int c = 0; c < 4; c++) add(333.f + 40.f * c, 622.f);
            }
            for (int i = 0; i < 7; i++) add(572.f + 40.f * i, 643.f);
        }
        return cells;
    }

    // which colour index goes into which cell (matched by nearest colour so it also works on other GD versions)
    static std::vector<int> const& cellToIndex() {
        static std::vector<int> map;
        if (map.empty()) {
            auto gm = GameManager::get();
            struct Pair { int d; int cell; int idx; };
            std::vector<Pair> pairs;
            for (int cell = 0; cell < 107; cell++) {
                for (int idx = 0; idx < 107; idx++) {
                    auto c = gm->colorForIdx(idx);
                    int dr = c.r - kTargets[cell][0], dg = c.g - kTargets[cell][1], db = c.b - kTargets[cell][2];
                    pairs.push_back({dr * dr + dg * dg + db * db, cell, idx});
                }
            }
            std::sort(pairs.begin(), pairs.end(), [](Pair const& a, Pair const& b) { return a.d < b.d; });
            map.assign(107, -1);
            std::vector<bool> usedIdx(107, false);
            for (auto const& p : pairs) {
                if (map[p.cell] != -1 || usedIdx[p.idx]) continue;
                map[p.cell] = p.idx;
                usedIdx[p.idx] = true;
            }
        }
        return map;
    }

    static int curId(IconType type, bool p2) {
        if (p2) {
            auto it = s_p2Icon.find(type);
            if (it != s_p2Icon.end()) return it->second;
        }
        return GameManager::get()->activeIconForType(type);
    }

    static std::string curCustom(IconType type, bool p2) {
        if (p2) {
            if (s_p2Icon.contains(type)) return {};
            auto it = s_p2Custom.find(type);
            if (it != s_p2Custom.end()) return it->second;
        }
        auto info = more_icons::activeIcon(type);
        return info ? info->getName() : std::string();
    }

    static SimplePlayer* makeIconNode(IconType type, int id, IconInfo* custom, bool p2) {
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

    static cocos2d::CCDrawNode* bracket(float half) {
        auto d = cocos2d::CCDrawNode::create();
        float a = half * 0.45f;
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                cocos2d::CCPoint corner(sx * half, sy * half);
                d->drawSegment(corner, {corner.x - sx * a, corner.y}, 0.8f, {1.f, 1.f, 1.f, 1.f});
                d->drawSegment(corner, {corner.x, corner.y - sy * a}, 0.8f, {1.f, 1.f, 1.f, 1.f});
            }
        }
        return d;
    }

    static cocos2d::extension::CCScale9Sprite* box(float w, float h, cocos2d::ccColor3B color, float x, float y, bool center = false) {
        auto s = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
        s->setContentSize({w, h});
        s->setColor(color);
        s->setAnchorPoint(center ? cocos2d::CCPoint{0.5f, 0.5f} : cocos2d::CCPoint{0.f, 0.f});
        s->setPosition({x, y});
        return s;
    }

    // rainbow background (the strip at the top)
    class HueLayer : public cocos2d::CCLayerColor {
    protected:
        float m_val = 1.f;
    public:
        static HueLayer* create(float w, float h, float val) {
            auto ret = new HueLayer();
            if (ret->initWithColor({0, 0, 0, 255}, w, h)) {
                ret->m_val = val;
                ret->autorelease();
                ret->scheduleUpdate();
                ret->update(0.f);
                return ret;
            }
            delete ret;
            return nullptr;
        }
        void update(float) override {
            auto c = modeColor(1, 0.f);
            this->setColor({static_cast<GLubyte>(c.r * m_val), static_cast<GLubyte>(c.g * m_val), static_cast<GLubyte>(c.b * m_val)});
        }
    };

    class Ticker : public cocos2d::CCNode {
    protected:
        std::function<void()> m_fn;
    public:
        static Ticker* create(std::function<void()> fn) {
            auto ret = new Ticker();
            if (ret->init()) {
                ret->m_fn = std::move(fn);
                ret->autorelease();
                ret->scheduleUpdate();
                return ret;
            }
            delete ret;
            return nullptr;
        }
        void update(float) override { if (m_fn) m_fn(); }
    };

    static void addStrip(cocos2d::CCNode* parent) {
        auto bg = HueLayer::create(W - 7.f, 84.4f, 0.5f);
        bg->setPosition({3.5f, H - 91.1f});
        parent->addChild(bg, -1);
        auto ground = HueLayer::create(W - 7.f, 25.8f, 1.f);
        ground->setPosition({3.5f, H - 91.1f});
        parent->addChild(ground, -1);
        auto line = cocos2d::CCLayerColor::create({255, 255, 255, 255}, W - 7.f, 0.8f);
        line->setPosition({3.5f, H - 91.1f + 25.8f});
        parent->addChild(line, -1);
    }

    // common Mega Hack look: grey window with a white outline, close/back button in the corner
    class Base : public geode::Popup {
    protected:
        float m_w = W;
        float m_h = H;
        cocos2d::CCNode* m_content = nullptr;

        bool initBase(float w, float h, bool back) {
            m_w = w;
            m_h = h;
            if (!Popup::init(w, h)) return false;
            if (m_bgSprite) m_bgSprite->setVisible(false);
            if (m_closeBtn) {
                m_closeBtn->setVisible(false);
                m_closeBtn->setEnabled(false);
            }
            m_mainLayer->addChild(box(w + 6.f, h + 6.f, {25, 25, 25}, w / 2, h / 2, true), -10);
            m_mainLayer->addChild(box(w + 2.f, h + 2.f, {240, 240, 240}, w / 2, h / 2, true), -9);
            m_mainLayer->addChild(box(w - 1.f, h - 1.f, {64, 64, 64}, w / 2, h / 2, true), -8);

            auto menu = cocos2d::CCMenu::create();
            menu->setPosition({0.f, 0.f});
            auto sprite = cocos2d::CCSprite::createWithSpriteFrameName(back ? "GJ_backBtn_001.png" : "GJ_closeBtn_001.png");
            if (!sprite) sprite = cocos2d::CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
            sprite->setScale(0.8f);
            auto button = mk(sprite, [this] { this->onClose(nullptr); });
            button->setPosition({11.f, h - 8.f});
            menu->addChild(button);
            m_mainLayer->addChild(menu, 20);
            return true;
        }

        void later() {
            geode::queueInMainThread([this] { this->refresh(); });
        }

        void resetContent() {
            if (m_content) m_content->removeFromParentAndCleanup(true);
            m_content = cocos2d::CCNode::create();
            m_content->setContentSize({m_w, m_h});
            m_content->setAnchorPoint({0.f, 0.f});
            m_content->setPosition({0.f, 0.f});
            m_mainLayer->addChild(m_content);
        }

        cocos2d::CCMenu* newMenu(cocos2d::CCNode* parent, float w, float h) {
            auto menu = cocos2d::CCMenu::create();
            menu->setContentSize({w, h});
            menu->setAnchorPoint({0.f, 0.f});
            menu->setPosition({0.f, 0.f});
            parent->addChild(menu);
            return menu;
        }

        virtual void refresh() = 0;
    };

    static void styleToggle(ButtonSprite* sprite, bool on) {
        sprite->updateBGImage(on ? "GJ_button_01.png" : "GJ_button_04.png");
        sprite->setColor(on ? cocos2d::ccColor3B{255, 255, 255} : cocos2d::ccColor3B{190, 200, 255});
    }

    static ButtonSprite* makeButtonSprite(std::string const& text, float width, char const* texture, float height = 30.f, float scale = 0.6f) {
        return ButtonSprite::create(text.c_str(), static_cast<int>(width), true, "bigFont.fnt", texture, height, scale);
    }

    static bool cfg(std::string const& key) { return config::get<bool>(key, false); }

    // chain button: "unlinked" = Player 2 has its own icons and colours; linked = P2 follows P1
    static bool unlinked() { return cfg("iconic.unlinked"); }
    // same dual colours: P2 colours always equal P1 colours
    static bool sdcOn() { return cfg("iconic.sdc"); }

    static void copyColorsToP2() {
        auto c = colorsFor(false);
        setColorValue(0, c.c1, true);
        setColorValue(1, c.c2, true);
        setColorValue(2, c.glowCol, true);
        setGlow(c.glow, true);
    }

    // P2 goes back to following P1 (used when the chain is closed again)
    static void mirrorP2FromP1() {
        s_p2Icon.clear();
        s_p2Custom.clear();
        s_p2Col1 = s_p2Col2 = s_p2GlowCol = s_p2Glow = -1;
        auto gm = GameManager::get();
        for (auto type : kTypes) {
            if (auto info = more_icons::activeIcon(type)) applyCustom(type, info);
            else applyVanilla(type, gm->activeIconForType(type));
        }
        refreshColors();
    }

    // ------------------------------------------------------------------ small option lists
    class OptionsPopup : public Base {
    protected:
        struct Entry { std::string key; std::string label; };
        std::string m_title;
        std::vector<Entry> m_entries;
        bool m_settings = false;

        bool init() {
            if (!this->initBase(380.f, 230.f, false)) return false;
            this->refresh();
            return true;
        }

        void refresh() override {
            this->resetContent();
            auto menu = this->newMenu(m_content, m_w, m_h);

            auto title = cocos2d::CCLabelBMFont::create(m_title.c_str(), "bigFont.fnt");
            title->setScale(0.7f);
            title->setPosition({m_w / 2, m_h - 28.f});
            m_content->addChild(title);

            for (size_t i = 0; i < m_entries.size(); i++) {
                auto key = m_entries[i].key;
                bool on = cfg(key);
                auto sprite = makeButtonSprite(m_entries[i].label, 140.f, "GJ_button_04.png");
                styleToggle(sprite, on);
                auto button = mk(sprite, [this, sprite, key] {
                    config::set(key, !cfg(key));
                    styleToggle(sprite, cfg(key));
                });
                button->setPosition({m_w / 2 + (i % 2 == 0 ? -92.f : 92.f), m_h - 72.f - (i / 2) * 35.f});
                menu->addChild(button);
            }

            if (m_settings) {
                auto label = cocos2d::CCLabelBMFont::create("Attempts To Enable Icon Randomiser", "bigFont.fnt");
                label->setScale(0.42f);
                label->setPosition({m_w / 2, 110.f});
                m_content->addChild(label);

                auto hint = cocos2d::CCLabelBMFont::create("Empty = every attempt", "chatFont.fnt");
                hint->setScale(0.7f);
                hint->setPosition({m_w / 2, 92.f});
                m_content->addChild(hint);

                auto input = geode::TextInput::create(120.f, "every attempt");
                input->setFilter("0123456789");
                input->setMaxCharCount(7);
                int current = config::get<int>("player.iconicrandomiser.attempts", 0);
                input->setString(current > 0 ? std::to_string(current) : std::string());
                input->setCallback([](std::string const& text) {
                    config::set("player.iconicrandomiser.attempts", text.empty() ? 0 : std::atoi(text.c_str()));
                });
                input->setPosition({m_w / 2, 60.f});
                m_content->addChild(input);
            }
        }

    public:
        static OptionsPopup* create(char const* title, std::vector<std::pair<std::string, std::string>> entries, bool settings = false) {
            auto ret = new OptionsPopup();
            ret->m_title = title;
            for (auto& e : entries) ret->m_entries.push_back({e.first, e.second});
            ret->m_settings = settings;
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };

    // hex colour input for the "Custom" palette column
    class HexPopup : public Base {
    protected:
        std::string m_modeKey;
        std::string m_colorKey;
        std::string m_text;

        bool init() {
            if (!this->initBase(300.f, 150.f, false)) return false;
            this->refresh();
            return true;
        }

        void refresh() override {
            this->resetContent();
            auto menu = this->newMenu(m_content, m_w, m_h);
            auto title = cocos2d::CCLabelBMFont::create("Custom Colour (hex)", "bigFont.fnt");
            title->setScale(0.55f);
            title->setPosition({m_w / 2, m_h - 28.f});
            m_content->addChild(title);

            auto input = geode::TextInput::create(140.f, "RRGGBB");
            input->setFilter("0123456789abcdefABCDEF");
            input->setMaxCharCount(6);
            input->setString(m_text);
            input->setCallback([this](std::string const& text) { m_text = text; });
            input->setPosition({m_w / 2, m_h / 2 + 10.f});
            m_content->addChild(input);

            auto apply = makeButtonSprite("Apply", 70.f, "GJ_button_01.png");
            auto button = mk(apply, [this] {
                if (m_text.size() != 6) return;
                config::set(m_colorKey, static_cast<int>(std::strtol(m_text.c_str(), nullptr, 16)));
                config::set(m_modeKey, 3);
                this->onClose(nullptr);
            });
            button->setPosition({m_w / 2, 32.f});
            menu->addChild(button);
        }

    public:
        static HexPopup* create(std::string modeKey, std::string colorKey) {
            auto ret = new HexPopup();
            ret->m_modeKey = std::move(modeKey);
            ret->m_colorKey = std::move(colorKey);
            int current = config::get<int>(ret->m_colorKey, 0);
            ret->m_text = fmt::format("{:06X}", current & 0xFFFFFF);
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };

    // ------------------------------------------------------------------ the garage (icons, colours, effects)
    enum class Group { Mode, Streak, Death, Dash, Ghost };

    class Picker : public Base {
    protected:
        Group m_group = Group::Mode;
        IconType m_type = IconType::Cube;
        int m_tab = 0;
        bool m_p2 = false;
        int m_page = 0;

        std::vector<std::string> tabNames() const {
            switch (m_group) {
                case Group::Mode: {
                    std::vector<std::string> names = {"Icons", "Col 1", "Col 2", "Glow", "Extra"};
                    if (m_type == IconType::Ship || m_type == IconType::Jetpack) names.push_back("Ship Fire");
                    if (m_type == IconType::Wave) names.push_back("Wave Trail");
                    return names;
                }
                case Group::Streak: return {"Trail", "Trail Col"};
                case Group::Death: return {"Death Effect"};
                case Group::Dash: return {"Base", "Dash Effect"};
                case Group::Ghost: return {"Ghost Trail"};
            }
            return {};
        }

        std::string screen() const {
            auto names = this->tabNames();
            if (m_tab < 0 || m_tab >= static_cast<int>(names.size())) return "icons";
            return names[m_tab];
        }

        bool isGrid() const {
            auto s = this->screen();
            return s == "Icons" || s == "Ship Fire" || s == "Trail" || s == "Death Effect";
        }

        bool init() {
            if (!this->initBase(W, H, true)) return false;
            this->refresh();
            return true;
        }

        // ---- palette helpers
        std::string palKey(bool p2) const {
            auto s = this->screen();
            return fmt::format("iconic.pal.{}{}.{}", s, s == "Extra" ? fmt::format(".{}", static_cast<int>(m_type)) : std::string(), p2 ? 2 : 1);
        }

        int selectedColor(bool p2) const {
            auto s = this->screen();
            auto c = colorsFor(p2);
            if (s == "Col 1") return c.c1;
            if (s == "Col 2") return c.c2;
            if (s == "Glow") return c.glowCol;
            return config::get<int>(this->palKey(p2), -1);
        }

        void applyColor(int idx) {
            auto s = this->screen();
            for (int p = 0; p < 2; p++) {
                bool p2 = p == 1;
                if (unlinked() && !sdcOn() && p2 != m_p2) continue;
                if (s == "Col 1") setColorValue(0, idx, p2);
                else if (s == "Col 2") setColorValue(1, idx, p2);
                else if (s == "Glow") setColorValue(2, idx, p2);
                else config::set(this->palKey(p2), idx);
            }
        }

        std::string modeKeyFor(bool p2) const {
            auto s = this->screen();
            if (s == "Col 1") return modeKey(p2, 0);
            if (s == "Col 2") return modeKey(p2, 1);
            return fmt::format("iconic.pmode.{}.{}", s, p2 ? 2 : 1);
        }

        int whichFor() const {
            auto s = this->screen();
            return s == "Col 1" ? 0 : (s == "Col 2" ? 1 : -1);
        }

        void buildPreview(cocos2d::CCMenu* menu) {
            addStrip(m_content);
            for (int p = 0; p < 2; p++) {
                bool p2 = p == 1;
                float x = p2 ? 455.f : 196.9f;
                auto type = m_group == Group::Mode ? m_type : IconType::Cube;
                auto name = curCustom(type, p2);
                IconInfo* custom = name.empty() ? nullptr : more_icons::getIcon(name, type);
                auto icon = makeIconNode(type, curId(type, p2), custom, p2);
                icon->setScale(1.1f);
                auto button = mk(icon, [this, p2] {
                    m_p2 = p2;
                    this->later();
                });
                button->setPosition({x, H - 49.8f});
                menu->addChild(button);
                if (p2 == m_p2 || !unlinked()) {
                    auto b = bracket(24.f);
                    b->setPosition({x, H - 49.8f});
                    m_content->addChild(b, 5);
                }
            }

            // chain: closed = P2 follows P1, open = P2 has its own icons and colours
            bool open = unlinked();
            cocos2d::CCNode* chain = nullptr;
            if (hasFrame("gj_linkBtn_001.png")) chain = cocos2d::CCSprite::createWithSpriteFrameName("gj_linkBtn_001.png");
            else {
                auto label = cocos2d::CCLabelBMFont::create("L", "goldFont.fnt");
                chain = geode::CircleButtonSprite::create(label, open ? geode::CircleBaseColor::Blue : geode::CircleBaseColor::Green, geode::CircleBaseSize::Small);
            }
            chain->setScale(30.f / chain->getContentWidth());
            if (open) if (auto sp = geode::cast::typeinfo_cast<cocos2d::CCSprite*>(chain)) sp->setColor({120, 200, 255});
            auto chainBtn = mk(chain, [this, open] {
                config::set("iconic.unlinked", !open);
                if (open) mirrorP2FromP1(); // closing the chain again: P2 copies P1
                this->later();
            });
            chainBtn->setPosition({W / 2, H - 32.4f});
            menu->addChild(chainBtn);

            // same dual colours: P2 uses exactly the colours of P1
            bool same = sdcOn();
            auto swap = same ? makeTex("eclipse-iconic-sdcon", kIconicSdcOnPng, kIconicSdcOnPngSize)
                             : makeTex("eclipse-iconic-sdcoff", kIconicSdcOffPng, kIconicSdcOffPngSize);
            if (swap) {
                swap->setScale(30.f / swap->getContentWidth());
                auto swapBtn = mk(swap, [this, same] {
                    config::set("iconic.sdc", !same);
                    if (!same) copyColorsToP2();
                    this->later();
                });
                swapBtn->setPosition({W / 2, H - 64.4f});
                menu->addChild(swapBtn);
            }
        }

        void buildTabs(cocos2d::CCMenu* menu) {
            auto names = this->tabNames();
            float step = 80.f;
            float start = W / 2 - step * (static_cast<float>(names.size()) - 1.f) / 2.f;
            for (size_t i = 0; i < names.size(); i++) {
                bool selected = static_cast<int>(i) == m_tab;
                auto sprite = makeButtonSprite(names[i], 58.f, selected ? "GJ_button_01.png" : "GJ_button_04.png", 23.f, 0.55f);
                int index = static_cast<int>(i);
                auto tab = mk(sprite, [this, index] {
                    m_tab = index;
                    m_page = 0;
                    this->later();
                });
                tab->setPosition({start + step * static_cast<float>(i), H - 108.4f});
                menu->addChild(tab);
            }
        }

        // ---- grids
        struct Cell { std::string frame; int id = 0; std::string custom; bool locked = false; bool selected = false; };

        void buildGrid(cocos2d::CCMenu* menu) {
            auto gm = GameManager::get();
            auto s = this->screen();
            m_content->addChild(box(564.8f, 145.6f, {64, 64, 64}, tx(202.f), H - 287.6f), -2);
            m_content->addChild(box(564.8f, 145.6f, {58, 58, 58}, tx(202.f), H - 287.6f), -2);

            std::vector<Cell> cells;
            std::function<void(Cell const&)> pick;
            IconType iconType = m_type;

            if (s == "Icons") {
                int count = std::max(1, gm->countForType(m_type));
                int selId = curId(m_type, m_p2);
                auto selCustom = curCustom(m_type, m_p2);
                for (int id = 1; id <= count; id++) {
                    Cell c;
                    c.id = id;
                    c.locked = !gm->isIconUnlocked(id, m_type);
                    c.selected = selCustom.empty() && selId == id;
                    cells.push_back(c);
                }
                if (auto customs = more_icons::getIcons(m_type)) {
                    for (auto& info : *customs) {
                        Cell c;
                        c.custom = info.getName();
                        c.selected = selCustom == c.custom;
                        cells.push_back(c);
                    }
                }
                pick = [this, iconType](Cell const& c) {
                    if (c.locked) return;
                    for (int p = 0; p < 2; p++) {
                        bool p2 = p == 1;
                        if (unlinked() && p2 != m_p2) continue;
                        if (!c.custom.empty()) {
                            auto info = more_icons::getIcon(c.custom, iconType);
                            if (!info) continue;
                            if (p2) applyP2Custom(iconType, info);
                            else applyCustom(iconType, info);
                        } else {
                            if (p2) applyP2Vanilla(iconType, c.id);
                            else applyVanilla(iconType, c.id);
                        }
                    }
                };
            } else {
                IconType special = IconType::Special;
                char const* pattern = "streakIcon_{:02}_001.png";
                int fallbackCount = 7;
                int selected = gm->getPlayerStreak();
                if (s == "Death Effect") {
                    special = IconType::DeathEffect;
                    pattern = "explosionIcon_{:02}_001.png";
                    fallbackCount = 20;
                    selected = gm->getPlayerDeathEffect();
                } else if (s == "Ship Fire") {
                    special = IconType::ShipFire;
                    pattern = "shipfireIcon_{:02}_001.png";
                    fallbackCount = 6;
                    selected = gm->getPlayerShipFire();
                }
                int count = std::max(fallbackCount, gm->countForType(special));
                for (int id = 1; id <= count; id++) {
                    Cell c;
                    c.id = id;
                    c.frame = fmt::format(fmt::runtime(pattern), id);
                    c.locked = !gm->isIconUnlocked(id, special);
                    c.selected = selected == id;
                    cells.push_back(c);
                }
                pick = [this, special](Cell const& c) {
                    if (c.locked) return;
                    auto gm = GameManager::get();
                    if (special == IconType::DeathEffect) gm->setPlayerDeathEffect(c.id);
                    else if (special == IconType::ShipFire) gm->setPlayerShipStreak(c.id);
                    else gm->setPlayerStreak(c.id);
                };
            }

            constexpr int perPage = 64;
            int pages = std::max(1, (static_cast<int>(cells.size()) + perPage - 1) / perPage);
            m_page = std::clamp(m_page, 0, pages - 1);

            auto shared = std::make_shared<std::function<void(Cell const&)>>(pick);
            for (int i = 0; i < perPage; i++) {
                int index = m_page * perPage + i;
                if (index >= static_cast<int>(cells.size())) break;
                auto const& cell = cells[index];

                cocos2d::CCNode* node = nullptr;
                if (s == "Icons") {
                    IconInfo* custom = cell.custom.empty() ? nullptr : more_icons::getIcon(cell.custom, m_type);
                    auto icon = makeIconNode(m_type, cell.id > 0 ? cell.id : 1, custom, m_p2);
                    icon->setScale(1.f);
                    node = icon;
                } else if (hasFrame(cell.frame.c_str())) {
                    auto sprite = cocos2d::CCSprite::createWithSpriteFrameName(cell.frame.c_str());
                    sprite->setScale(31.f / sprite->getContentWidth());
                    node = sprite;
                } else {
                    auto label = cocos2d::CCLabelBMFont::create(std::to_string(cell.id).c_str(), "bigFont.fnt");
                    label->setScale(0.5f);
                    node = label;
                }
                if (cell.locked) {
                    if (auto sp = geode::cast::typeinfo_cast<cocos2d::CCRGBAProtocol*>(node)) sp->setOpacity(110);
                }
                auto holder = cocos2d::CCNode::create();
                holder->setContentSize({32.f, 32.f});
                node->setPosition({16.f, 16.f});
                holder->addChild(node);
                if (cell.locked) {
                    if (hasFrame("GJ_lock_001.png")) {
                        auto lock = cocos2d::CCSprite::createWithSpriteFrameName("GJ_lock_001.png");
                        lock->setScale(0.55f);
                        lock->setPosition({16.f, 14.f});
                        holder->addChild(lock, 3);
                    }
                }
                if (cell.selected) {
                    auto b = bracket(18.f);
                    b->setPosition({16.f, 16.f});
                    holder->addChild(b, 5);
                }
                Cell copy = cell;
                auto button = mk(holder, [this, shared, copy] {
                    (*shared)(copy);
                    this->later();
                });
                button->setPosition({tx(242.f) + (i % 16) * 35.2f, ty(390.f) - (i / 16) * 36.3f});
                menu->addChild(button);
            }

            // arrows
            for (int dir = 0; dir < 2; dir++) {
                auto arrow = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
                if (!arrow) continue;
                arrow->setScale(0.55f);
                if (dir == 1) arrow->setFlipX(true);
                auto button = mk(arrow, [this, dir, pages] {
                    m_page = (m_page + (dir == 0 ? pages - 1 : 1)) % pages;
                    this->later();
                });
                button->setPosition({dir == 0 ? tx(152.f) : tx(1522.f), ty(468.f)});
                menu->addChild(button);
            }
        }

        // ---- palette
        void buildPalette(cocos2d::CCMenu* menu) {
            auto gm = GameManager::get();
            auto s = this->screen();
            m_content->addChild(box(643.6f, 161.f, {58, 58, 58}, 4.4f, 5.f), -2);

            int selected = this->selectedColor(m_p2);
            auto const& cells = paletteCells();
            auto const& map = cellToIndex();
            UnlockType unlockType = s == "Col 1" ? UnlockType::Col1 : UnlockType::Col2;

            for (size_t cell = 0; cell < cells.size(); cell++) {
                int idx = map[cell];
                if (idx < 0) continue;
                bool unlocked = gm->isColorUnlocked(idx, unlockType);
                auto holder = cocos2d::CCNode::create();
                holder->setContentSize({17.f, 17.f});
                holder->addChild(box(17.f, 17.f, {20, 20, 20}, 8.5f, 8.5f, true));
                auto inner = box(15.f, 15.f, gm->colorForIdx(idx), 8.5f, 8.5f, true);
                if (!unlocked) inner->setOpacity(90);
                holder->addChild(inner, 1);
                if (idx == selected) {
                    auto b = bracket(11.f);
                    b->setPosition({8.5f, 8.5f});
                    holder->addChild(b, 5);
                }
                auto button = mk(holder, [this, idx, unlocked] {
                    if (!unlocked) return;
                    this->applyColor(idx);
                    this->later();
                });
                button->setPosition(cells[cell]);
                menu->addChild(button);
            }

            // RGB / Pastel / Custom / Fade 2 / Fade 3
            static constexpr char const* names[] = {"RGB", "Pastel", "Custom", "Fade 2", "Fade 3"};
            int which = this->whichFor();
            int mode = which >= 0 ? config::get<int>(this->modeKeyFor(m_p2), 0) : config::get<int>(this->modeKeyFor(m_p2), 0);
            auto c = colorsFor(m_p2);
            cocos2d::ccColor3B previews[5] = {
                modeColor(1, 0.f), modeColor(2, 0.f), {0, 0, 0}, gm->colorForIdx(c.c1), gm->colorForIdx(c.c2),
            };
            if (which >= 0) previews[2] = hueColor(0.f, 0.f, 0.f);
            for (int i = 0; i < 5; i++) {
                float x = tx(871.f + 80.f * i);
                auto label = cocos2d::CCLabelBMFont::create(names[i], "bigFont.fnt");
                label->setScale(0.3f);
                label->setOpacity(mode == i + 1 ? 255 : 170);
                label->setPosition({x, ty(327.f)});
                m_content->addChild(label);

                auto holder = cocos2d::CCNode::create();
                holder->setContentSize({16.f, 16.f});
                holder->addChild(box(16.f, 16.f, {20, 20, 20}, 8.f, 8.f, true));
                holder->addChild(box(14.f, 14.f, previews[i], 8.f, 8.f, true), 1);
                holder->setPosition({x - 8.f, ty(356.f) - 8.f});
                m_content->addChild(holder);
                if (mode == i + 1) {
                    auto b = bracket(10.f);
                    b->setPosition({x, ty(356.f)});
                    m_content->addChild(b, 5);
                }

                auto plus = makeButtonSprite("+", 8.f, "GJ_button_01.png", 16.f, 0.6f);
                int modeValue = i + 1;
                auto button = mk(plus, [this, modeValue, which] {
                    for (int p = 0; p < 2; p++) {
                        bool p2 = p == 1;
                        if (unlinked() && p2 != m_p2) continue;
                        auto key = this->modeKeyFor(p2);
                        int current = config::get<int>(key, 0);
                        if (modeValue == 3) {
                            auto popup = HexPopup::create(key, fmt::format("iconic.custom.{}.{}", p2 ? 2 : 1, std::max(which, 0)));
                            if (popup) popup->show();
                        } else {
                            config::set(key, current == modeValue ? 0 : modeValue);
                        }
                    }
                    this->later();
                });
                button->setPosition({x, ty(397.f)});
                menu->addChild(button);
            }

            // bottom left: Override / Glow check box
            bool glowScreen = s == "Glow";
            bool checked = glowScreen ? colorsFor(m_p2).glow : config::get<bool>(fmt::format("iconic.override.{}.{}", s, m_p2 ? 2 : 1), false);
            auto check = cocos2d::CCSprite::createWithSpriteFrameName(checked ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png");
            if (check) {
                check->setScale(1.f);
                auto button = mk(check, [this, glowScreen, checked, s] {
                    if (glowScreen) setGlow(!checked, m_p2);
                    else config::set(fmt::format("iconic.override.{}.{}", s, m_p2 ? 2 : 1), !checked);
                    this->later();
                });
                button->setPosition({21.3f, ty(643.f)});
                menu->addChild(button);
            }
            auto text = cocos2d::CCLabelBMFont::create(glowScreen ? "Glow" : "Override", "bigFont.fnt");
            text->setScale(0.45f);
            text->setAnchorPoint({0.f, 0.5f});
            text->setPosition({31.6f, ty(643.f)});
            m_content->addChild(text);
        }

        void refresh() override {
            this->resetContent();
            auto menu = this->newMenu(m_content, m_w, m_h);
            this->buildPreview(menu);
            this->buildTabs(menu);
            if (this->isGrid()) this->buildGrid(menu);
            else this->buildPalette(menu);
        }

    public:
        static Picker* create(Group group, IconType type, bool p2, int tab = 0) {
            auto ret = new Picker();
            ret->m_group = group;
            ret->m_type = type;
            ret->m_p2 = p2;
            ret->m_tab = tab;
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };

    // ------------------------------------------------------------------ main window
    class Menu : public Base {
    protected:
        enum class Kind { Toggle, Soon, Icons, Colours, Settings, Save, Load, Clear };
        struct Item { std::string key; std::string label; Kind kind = Kind::Toggle; };

        bool m_p2 = false;
        float m_savedPane = 1e9f;
        float m_savedTabs = 1e9f;
        geode::ScrollLayer* m_pane = nullptr;
        geode::ScrollLayer* m_tabsScroll = nullptr;
        std::vector<ButtonSprite*> m_tabSprites;
        std::vector<float> m_sectionTop;
        float m_paneContentH = 0.f;
        float m_paneViewH = 145.3f;
        int m_activeTab = -1;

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
            if (!this->initBase(W, H, false)) return false;
            this->setID("iconic-menu-popup"_spr);
            this->refresh();
            return true;
        }

        void onItem(Item const& item) {
            switch (item.kind) {
                case Kind::Toggle: break;
                case Kind::Soon:
                    geode::Notification::create(item.label + ": not available yet", geode::NotificationIcon::Info)->show();
                    break;
                case Kind::Icons:
                    if (auto p = OptionsPopup::create("Randomised Icons", {
                        {"player.iconicrandomiser.cube", "Cube"}, {"player.iconicrandomiser.ship", "Ship"},
                        {"player.iconicrandomiser.ball", "Ball"}, {"player.iconicrandomiser.ufo", "UFO"},
                        {"player.iconicrandomiser.wave", "Wave"}, {"player.iconicrandomiser.robot", "Robot"},
                        {"player.iconicrandomiser.spider", "Spider"}, {"player.iconicrandomiser.swing", "Swing"},
                    })) p->show();
                    break;
                case Kind::Colours:
                    if (auto p = OptionsPopup::create("Randomised Colours", {
                        {"player.iconicrandomiser.col1", "Colour 1"}, {"player.iconicrandomiser.col2", "Colour 2"},
                    })) p->show();
                    break;
                case Kind::Settings:
                    if (auto p = OptionsPopup::create("Randomiser Settings", {
                        {"player.iconicrandomiser.sets", "Icon Set Randomiser"},
                    }, true)) p->show();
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

        void scrollPaneTo(int section) {
            if (!m_pane || section < 0 || section >= static_cast<int>(m_sectionTop.size())) return;
            float top = m_paneViewH - m_paneContentH;
            float y = std::min(0.f, top + m_sectionTop[section]);
            m_pane->m_contentLayer->setPositionY(y);
        }

        void buildTop(cocos2d::CCMenu* menu) {
            addStrip(m_content);

            for (size_t i = 0; i < std::size(kOrder); i++) {
                auto type = kOrder[i];
                auto name = curCustom(type, m_p2);
                IconInfo* custom = name.empty() ? nullptr : more_icons::getIcon(name, type);
                auto icon = makeIconNode(type, curId(type, m_p2), custom, m_p2);
                icon->setScale(1.1f);
                auto button = mk(icon, [type, p2 = m_p2] {
                    if (auto popup = Picker::create(Group::Mode, type, p2)) popup->show();
                });
                button->setPosition({tx(258.f) + 64.4f * static_cast<float>(i), H - 49.8f});
                menu->addChild(button);
            }

            // circle buttons: every gamemode, trail, death effect, dash effect, ghost trail and the player switch
            struct Circle { char const* frame; char const* label; };
            static constexpr Circle circles[] = {
                {"gj_iconBtn_off_001.png", "C"}, {"gj_shipBtn_off_001.png", "S"}, {"gj_jetpackBtn_off_001.png", "J"},
                {"gj_ballBtn_off_001.png", "B"}, {"gj_birdBtn_off_001.png", "U"}, {"gj_dartBtn_off_001.png", "W"},
                {"gj_robotBtn_off_001.png", "R"}, {"gj_spiderBtn_off_001.png", "S"}, {"gj_swingBtn_off_001.png", "S"},
                {"gj_specialBtn_off_001.png", "T"}, {"gj_explosionBtn_off_001.png", "D"},
            };
            for (int i = 0; i < 14; i++) {
                cocos2d::CCNode* sprite = nullptr;
                if (i == 9) {
                    sprite = geode::CircleButtonSprite::createWithSpriteFrameName("GJ_starsIcon_001.png", 1.f, geode::CircleBaseColor::Gray, geode::CircleBaseSize::Small);
                    if (!sprite) {
                        auto label = cocos2d::CCLabelBMFont::create("T", "bigFont.fnt");
                        sprite = geode::CircleButtonSprite::create(label, geode::CircleBaseColor::Gray, geode::CircleBaseSize::Small);
                    }
                } else if (i < 11) {
                    if (hasFrame(circles[i].frame)) sprite = cocos2d::CCSprite::createWithSpriteFrameName(circles[i].frame);
                    else {
                        auto label = cocos2d::CCLabelBMFont::create(circles[i].label, "bigFont.fnt");
                        sprite = geode::CircleButtonSprite::create(label, geode::CircleBaseColor::Gray, geode::CircleBaseSize::Small);
                    }
                } else if (i == 11) {
                    sprite = makeTex("eclipse-iconic-particles", kIconicParticlesPng, kIconicParticlesPngSize);
                } else if (i == 12) {
                    sprite = makeTex("eclipse-iconic-ghost", kIconicGhostPng, kIconicGhostPngSize);
                } else {
                    auto label = cocos2d::CCLabelBMFont::create(m_p2 ? "2" : "1", "goldFont.fnt");
                    sprite = geode::CircleButtonSprite::create(label, geode::CircleBaseColor::Gray, geode::CircleBaseSize::Small);
                }
                if (!sprite) continue;
                sprite->setScale(29.f / sprite->getContentWidth());

                auto button = mk(sprite, [this, i] {
                    bool p2 = m_p2;
                    if (i < 9) {
                        if (auto p = Picker::create(Group::Mode, kOrder[i], p2)) p->show();
                    } else if (i == 9) {
                        if (auto p = Picker::create(Group::Streak, IconType::Cube, p2)) p->show();
                    } else if (i == 10) {
                        if (auto p = Picker::create(Group::Death, IconType::Cube, p2)) p->show();
                    } else if (i == 11) {
                        if (auto p = Picker::create(Group::Dash, IconType::Cube, p2)) p->show();
                    } else if (i == 12) {
                        if (auto p = Picker::create(Group::Ghost, IconType::Cube, p2)) p->show();
                    } else {
                        m_p2 = !m_p2;
                        this->later();
                    }
                });
                button->setPosition({tx(166.f) + 45.9f * static_cast<float>(i), H - 115.6f});
                menu->addChild(button);
            }
        }

        void buildPane() {
            float paneX = 102.7f;
            float paneW = 545.6f;
            float paneY = 6.3f;
            float paneH = m_paneViewH;

            auto all = sections();

            // layout pass
            struct Placed { int section; int item; float x; float y; };
            std::vector<Placed> placed;
            std::vector<float> headerY;
            m_sectionTop.clear();
            float y = 14.f;
            for (int s = 0; s < static_cast<int>(all.size()); s++) {
                m_sectionTop.push_back(y - 14.f);
                headerY.push_back(y);
                y += 32.f;
                int count = static_cast<int>(all[s].second.size());
                for (int i = 0; i < count; i++) {
                    placed.push_back({s, i, 89.8f + 182.4f * static_cast<float>(i % 3), y + 35.f * static_cast<float>(i / 3)});
                }
                int rows = (count + 2) / 3;
                y += 35.f * static_cast<float>(rows - 1);
                if (all[s].first == "More") y += 24.f;
                y += 33.f;
            }
            float contentH = std::max(paneH, y - 33.f + 24.f + 20.f);
            m_paneContentH = contentH;

            m_content->addChild(box(paneW, paneH, {76, 76, 76}, paneX, paneY), -1);

            m_pane = geode::ScrollLayer::create({paneW, paneH});
            m_pane->setPosition({paneX, paneY});
            m_pane->m_contentLayer->setContentSize({paneW, contentH});
            m_pane->m_contentLayer->ignoreAnchorPointForPosition(false);
            m_pane->m_contentLayer->setAnchorPoint({0.f, 0.f});
            m_pane->m_contentLayer->setLayout(nullptr);
            m_content->addChild(m_pane);

            auto menu = cocos2d::CCMenu::create();
            menu->setContentSize({paneW, contentH});
            menu->setAnchorPoint({0.f, 0.f});
            menu->setPosition({0.f, 0.f});
            m_pane->m_contentLayer->addChild(menu);

            for (int s = 0; s < static_cast<int>(all.size()); s++) {
                auto header = cocos2d::CCLabelBMFont::create(all[s].first.c_str(), "bigFont.fnt");
                header->setScale(0.62f);
                header->setPosition({paneW / 2, contentH - headerY[s]});
                m_pane->m_contentLayer->addChild(header);
            }

            for (auto const& p : placed) {
                auto const& item = all[p.section].second[p.item];
                bool toggle = item.kind == Kind::Toggle;
                bool randomiser = item.key == "player.iconicrandomiser";

                auto sprite = makeButtonSprite(item.label, randomiser ? 112.f : 158.f, "GJ_button_04.png");
                styleToggle(sprite, toggle && cfg(item.key));
                if (item.kind == Kind::Soon) sprite->setOpacity(150);

                auto button = mk(sprite, [this, item, sprite, toggle] {
                    if (toggle) {
                        config::set(item.key, !cfg(item.key));
                        styleToggle(sprite, cfg(item.key));
                    } else {
                        this->onItem(item);
                    }
                });
                button->setPosition({randomiser ? p.x - 20.f : p.x, contentH - p.y});
                menu->addChild(button);

                if (randomiser) {
                    // randomiser settings right next to the Icon Randomiser button
                    auto gear = makeButtonSprite("Set", 16.f, "GJ_button_04.png", 30.f, 0.5f);
                    gear->setColor({190, 200, 255});
                    auto gearBtn = mk(gear, [this] { this->onItem({"", "Settings", Kind::Settings}); });
                    gearBtn->setPosition({p.x + 70.f, contentH - p.y});
                    menu->addChild(gearBtn);
                }
            }

            // explanation of Consecutive Repeat under the More section
            auto moreIndex = static_cast<int>(all.size()) - 1;
            auto hint = cocos2d::CCLabelBMFont::create(
                "Consecutive Repeat off: sets may repeat (1 > 4 > 2 > 2 > 3 > 1 > 1)   on: no repeats (1 > 2 > 4 > 3 > 2 > 3 > 4)",
                "chatFont.fnt"
            );
            hint->setScale(0.6f);
            hint->setPosition({paneW / 2, contentH - (y - 33.f + 12.f)});
            hint->setColor({200, 200, 200});
            m_pane->m_contentLayer->addChild(hint);
            (void)moreIndex;

            if (m_savedPane > 1e8f) m_pane->moveToTop();
            else m_pane->m_contentLayer->setPositionY(std::clamp(m_savedPane, paneH - contentH, 0.f));
        }

        void buildTabs() {
            auto all = sections();
            float x = 4.9f, w = 89.f, y = 6.3f, h = m_paneViewH;
            m_content->addChild(box(w, h, {76, 76, 76}, x, y), -1);

            float contentH = std::max(h, 15.f + 32.f * static_cast<float>(all.size() - 1) + 24.f);
            m_tabsScroll = geode::ScrollLayer::create({w, h});
            m_tabsScroll->setPosition({x, y});
            m_tabsScroll->m_contentLayer->setContentSize({w, contentH});
            m_tabsScroll->m_contentLayer->ignoreAnchorPointForPosition(false);
            m_tabsScroll->m_contentLayer->setLayout(nullptr);
            m_tabsScroll->m_contentLayer->setAnchorPoint({0.f, 0.f});
            m_content->addChild(m_tabsScroll);

            auto menu = cocos2d::CCMenu::create();
            menu->setContentSize({w, contentH});
            menu->setAnchorPoint({0.f, 0.f});
            menu->setPosition({0.f, 0.f});
            m_tabsScroll->m_contentLayer->addChild(menu);

            m_tabSprites.clear();
            for (int i = 0; i < static_cast<int>(all.size()); i++) {
                auto sprite = makeButtonSprite(all[i].first, 74.f, "GJ_button_01.png", 24.f, 0.55f);
                m_tabSprites.push_back(sprite);
                auto tab = mk(sprite, [this, i] { this->scrollPaneTo(i); });
                tab->setPosition({w / 2, contentH - 15.f - 32.f * static_cast<float>(i)});
                menu->addChild(tab);
            }

            if (m_savedTabs > 1e8f) m_tabsScroll->moveToTop();
            else m_tabsScroll->m_contentLayer->setPositionY(std::clamp(m_savedTabs, h - contentH, 0.f));

            m_activeTab = -1;
            m_content->addChild(Ticker::create([this] { this->syncTabs(); }));
        }

        void syncTabs() {
            if (!m_pane || m_sectionTop.empty()) return;
            float top = m_paneViewH - m_paneContentH;
            float scrolled = m_pane->m_contentLayer->getPositionY() - top;
            int active = 0;
            for (int i = 0; i < static_cast<int>(m_sectionTop.size()); i++) {
                if (m_sectionTop[i] <= scrolled + 20.f) active = i;
            }
            if (scrolled >= m_paneContentH - m_paneViewH - 1.f) active = static_cast<int>(m_sectionTop.size()) - 1;
            if (active == m_activeTab) return;
            m_activeTab = active;
            for (int i = 0; i < static_cast<int>(m_tabSprites.size()); i++) {
                m_tabSprites[i]->updateBGImage(i == active ? "GJ_button_02.png" : "GJ_button_01.png");
            }
        }

        void refresh() override {
            if (m_pane) m_savedPane = m_pane->m_contentLayer->getPositionY();
            if (m_tabsScroll) m_savedTabs = m_tabsScroll->m_contentLayer->getPositionY();
            m_pane = nullptr;
            m_tabsScroll = nullptr;

            this->resetContent();
            auto menu = this->newMenu(m_content, m_w, m_h);
            this->buildTop(menu);
            this->buildTabs();
            this->buildPane();
        }

    public:
        static Menu* create() {
            auto ret = new Menu();
            if (ret->init()) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };
}
