#pragma once
#include "Manager.hpp"
#include <cmath>

class MacroPanel : public CCLayerColor {
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;
    Slider* m_slider = nullptr;
    CCMenu* m_menu = nullptr;
    bool m_changed = false;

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

        m_slider = Slider::create(this, menu_selector(MacroPanel::onSlider), 1.f);
        m_slider->setPosition(c + ccp(0, -30));
        int n = (int)std::round((Manager::get().speed - 0.05f) / 0.05f);
        m_slider->setValue(std::clamp(n, 0, STEPS) / (float)STEPS);
        addChild(m_slider);

        auto hint = CCLabelBMFont::create("Switching mode restarts the attempt", "chatFont.fnt");
        hint->setScale(.5f);
        hint->setPosition(c + ccp(0, -112));
        addChild(hint);

        refresh();
        return true;
    }

    void onEnter() override {
        CCLayerColor::onEnter();
        m_menu->setHandlerPriority(-502);
        m_slider->m_touchLogic->setHandlerPriority(-502);
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -500, true);
    }
    bool ccTouchBegan(CCTouch*, CCEvent*) override { return true; }

    void refresh() {
        auto& m = Manager::get();
        char const* name = m.mode == Mode::Idle ? "IDLE" : m.mode == Mode::Record ? "RECORDING" : "PLAYBACK";
        m_status->setString(fmt::format("{} | ticks: {} | last checkpoint: {}",
            name, m.macro.snaps.size(), m.macro.lastCheckpoint).c_str());
        m_speedLabel->setString(fmt::format("Speed: {:.2f}x", m.speed).c_str());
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

    void onSlider(CCObject* sender) {
        float v = static_cast<SliderThumb*>(sender)->getValue();
        int n = std::clamp((int)std::round(v * STEPS), 0, STEPS);
        Manager::get().speed = std::round((0.05f + n * 0.05f) * 100.f) / 100.f;
        m_slider->setValue(n / (float)STEPS); // snap the thumb
        Manager::get().applySpeed();
        refresh();
    }

    void onClose(CCObject*) {
        if (m_changed) {
            if (auto pl = PlayLayer::get()) {
                pl->resetLevelFromStart();
                Manager::get().onReset(false);
            }
        }
        removeFromParent();
    }
};
