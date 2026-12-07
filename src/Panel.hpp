#pragma once
#include "Manager.hpp"
#include <cmath>

class MacroPanel : public CCLayerColor {
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;
    CCMenu* m_menu = nullptr;
    CCLayerColor* m_fill = nullptr;
    CCLayerColor* m_thumb = nullptr;
    bool m_changed = false;
    bool m_dragging = false;

    float m_barL = 0.f, m_barY = 0.f;
    static constexpr float BAR_W = 220.f;
    static constexpr int STEPS = 199; // 0.05 .. 10.00 in 0.05 steps

public:
    static MacroPanel* create() {
        auto r = new MacroPanel();
        if (r && r->init()) { r->autorelease(); return r; }
        CC_SAFE_DELETE(r);
        return nullptr;
    }

    bool init() override {
        if (!CCLayerColor::initWithColor(ccc4(0, 0, 0, 150))) return false;
        setTouchEnabled(true);
        auto win = CCDirector::get()->getWinSize();
        auto c = ccp(win.width / 2, win.height / 2);

        auto bg = cocos2d::extension::CCScale9Sprite::create("GJ_square01.png");
        bg->setContentSize({330, 250});
        bg->setPosition(c);
        addChild(bg);

        auto title = CCLabelBMFont::create("FLL Bot", "goldFont.fnt");
        title->setScale(.8f);
        title->setPosition(c + ccp(0, 100));
        addChild(title);

        m_status = CCLabelBMFont::create("", "chatFont.fnt");
        m_status->setScale(.7f);
        m_status->setPosition(c + ccp(0, 72));
        addChild(m_status);

        m_menu = CCMenu::create();
        m_menu->setPosition(c);
        addChild(m_menu);

        auto mk = [&](char const* t, SEL_MenuHandler h, float x, float y) {
            auto s = ButtonSprite::create(t);
            s->setScale(.75f);
            auto i = CCMenuItemSpriteExtra::create(s, this, h);
            i->setPosition(x, y);
            m_menu->addChild(i);
        };
        mk("Idle",   menu_selector(MacroPanel::onIdle),   -100, 38);
        mk("Record", menu_selector(MacroPanel::onRecord),    0, 38);
        mk("Play",   menu_selector(MacroPanel::onPlay),    100, 38);
        mk("Clear",  menu_selector(MacroPanel::onClear),   -60, -88);
        mk("Close",  menu_selector(MacroPanel::onClose),    60, -88);

        m_speedLabel = CCLabelBMFont::create("", "bigFont.fnt");
        m_speedLabel->setScale(.6f);
        m_speedLabel->setPosition(c + ccp(0, 2));
        addChild(m_speedLabel);

        // custom slider bar
        m_barL = c.x - BAR_W / 2;
        m_barY = c.y - 30;
        auto track = CCLayerColor::create(ccc4(0, 0, 0, 200), BAR_W, 8);
        track->setPosition(m_barL, m_barY - 4);
        addChild(track);
        m_fill = CCLayerColor::create(ccc4(120, 190, 255, 255), 1, 8);
        m_fill->setPosition(m_barL, m_barY - 4);
        addChild(m_fill);
        m_thumb = CCLayerColor::create(ccc4(255, 255, 255, 255), 14, 24);
        addChild(m_thumb);

        auto hint = CCLabelBMFont::create("Switching mode restarts the attempt", "chatFont.fnt");
        hint->setScale(.5f);
        hint->setPosition(c + ccp(0, -112));
        addChild(hint);

        refresh();
        return true;
    }

    void onEnter() override {
        CCLayerColor::onEnter();
        m_menu->setHandlerPriority(-702); // buttons first, then our slider/swallow layer (-700)
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -700, true);
    }

    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        auto p = convertToNodeSpace(t->getLocation());
        if (p.x > m_barL - 20 && p.x < m_barL + BAR_W + 20 && std::fabs(p.y - m_barY) < 30) {
            m_dragging = true;
            setFromX(p.x);
        }
        return true; // swallow everything else
    }
    void ccTouchMoved(CCTouch* t, CCEvent*) override {
        if (m_dragging) setFromX(convertToNodeSpace(t->getLocation()).x);
    }
    void ccTouchEnded(CCTouch*, CCEvent*) override { m_dragging = false; }
    void ccTouchCancelled(CCTouch*, CCEvent*) override { m_dragging = false; }

    void setFromX(float x) {
        float v = std::clamp((x - m_barL) / BAR_W, 0.f, 1.f);
        int n = (int)std::round(v * STEPS);
        Manager::get().speed = std::round((0.05f + n * 0.05f) * 100.f) / 100.f;
        Manager::get().applySpeed();
        refresh();
    }

    void refresh() {
        auto& m = Manager::get();
        char const* name = m.mode == Mode::Idle ? "IDLE" : m.mode == Mode::Record ? "RECORDING" : "PLAYBACK";
        m_status->setString(fmt::format("{} | ticks: {} | last checkpoint: {}",
            name, m.macro.snaps.size(), m.macro.lastCheckpoint).c_str());
        m_speedLabel->setString(fmt::format("Speed: {:.2f}x", m.speed).c_str());
        float v = std::clamp((m.speed - 0.05f) / 9.95f, 0.f, 1.f);
        m_fill->setContentSize(CCSize(std::max(1.f, v * BAR_W), 8.f));
        m_thumb->setPosition(m_barL + v * BAR_W - 7, m_barY - 12);
    }

    void setMode(Mode md) {
        if (Manager::get().mode == md) return;
        Manager::get().setMode(md);
        m_changed = true;
        refresh();
    }
    void onIdle(CCObject*) { setMode(Mode::Idle); }
    void onRecord(CCObject*) { setMode(Mode::Record); }
    void onPlay(CCObject*) { setMode(Mode::Playback); }

    void onClear(CCObject*) {
        auto& m = Manager::get();
        m.macro.clear();
        std::error_code ec;
        std::filesystem::remove(m.macroPath(), ec);
        m_changed = true;
        refresh();
    }

    void onClose(CCObject*) {
        bool changed = m_changed;
        removeFromParent();
        if (changed) {
            if (auto pl = PlayLayer::get()) {
                pl->resetLevelFromStart();
                Manager::get().onReset(false);
            }
        }
    }
};
