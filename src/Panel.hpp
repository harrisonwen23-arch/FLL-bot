#pragma once
#include "Manager.hpp"
#include <cmath>

class MacroPanel : public geode::Popup {
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_speedLabel = nullptr;
    CCLayerColor* m_track = nullptr;
    CCLayerColor* m_fill = nullptr;
    CCLayerColor* m_thumb = nullptr;
    bool m_changed = false;
    bool m_dragging = false;

    static constexpr float BAR_W = 220.f;
    static constexpr int STEPS = 199; // 0.05 .. 10.00 in 0.05 steps

    // position for node `n` that sits (dx,dy) from the centre of the panel background
    CCPoint at(CCNode* n, float dx, float dy) {
        auto cw = m_bgSprite->getParent()->convertToWorldSpace(m_bgSprite->getPosition());
        return n->convertToNodeSpace(cw + ccp(dx, dy));
    }

public:
    static MacroPanel* create() {
        auto r = new MacroPanel();
        if (r->init()) { r->autorelease(); return r; }
        delete r;
        return nullptr;
    }

    bool init() {
        if (!Popup::init(330.f, 250.f)) return false;
        this->setTitle("FLL Bot");

        m_status = CCLabelBMFont::create("", "chatFont.fnt");
        m_status->setScale(.7f);
        m_status->setPosition(at(m_mainLayer, 0, 72));
        m_mainLayer->addChild(m_status);

        auto mk = [&](char const* t, SEL_MenuHandler h, float x, float y) {
            auto s = ButtonSprite::create(t);
            s->setScale(.75f);
            auto i = CCMenuItemSpriteExtra::create(s, this, h);
            i->setPosition(at(m_buttonMenu, x, y));
            m_buttonMenu->addChild(i);
        };
        mk("Idle",   menu_selector(MacroPanel::onIdle),   -100, 38);
        mk("Record", menu_selector(MacroPanel::onRecord),    0, 38);
        mk("Play",   menu_selector(MacroPanel::onPlay),    100, 38);
        mk("Clear",  menu_selector(MacroPanel::onClear),   -60, -88);
        mk("Close",  menu_selector(MacroPanel::onClose),    60, -88);

        m_speedLabel = CCLabelBMFont::create("", "bigFont.fnt");
        m_speedLabel->setScale(.6f);
        m_speedLabel->setPosition(at(m_mainLayer, 0, 2));
        m_mainLayer->addChild(m_speedLabel);

        // custom slider bar
        m_track = CCLayerColor::create(ccc4(0, 0, 0, 200), BAR_W, 8);
        m_track->setPosition(at(m_mainLayer, -BAR_W / 2, -34));
        m_mainLayer->addChild(m_track);
        m_fill = CCLayerColor::create(ccc4(120, 190, 255, 255), 1, 8);
        m_fill->setPosition(m_track->getPosition());
        m_mainLayer->addChild(m_fill);
        m_thumb = CCLayerColor::create(ccc4(255, 255, 255, 255), 14, 24);
        m_mainLayer->addChild(m_thumb);

        auto hint = CCLabelBMFont::create("Switching mode restarts the attempt", "chatFont.fnt");
        hint->setScale(.5f);
        hint->setPosition(at(m_mainLayer, 0, -112));
        m_mainLayer->addChild(hint);

        refresh();
        return true;
    }

    // ---- slider touches (world space, so the pop-in animation doesn't matter) ----
    float barLeftX() { return m_track->getParent()->convertToWorldSpace(m_track->getPosition()).x; }
    float barRightX() {
        auto p = m_track->getPosition();
        return m_track->getParent()->convertToWorldSpace(ccp(p.x + BAR_W, p.y)).x;
    }
    float barY() { return m_track->getParent()->convertToWorldSpace(m_track->getPosition()).y + 4; }

    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        auto p = t->getLocation();
        float l = barLeftX(), r = barRightX();
        if (p.x > l - 20 && p.x < r + 20 && std::fabs(p.y - barY()) < 30) {
            m_dragging = true;
            setFromWorldX(p.x);
        }
        return true; // swallow everything else
    }
    void ccTouchMoved(CCTouch* t, CCEvent*) override {
        if (m_dragging) setFromWorldX(t->getLocation().x);
    }
    void ccTouchEnded(CCTouch*, CCEvent*) override { m_dragging = false; }
    void ccTouchCancelled(CCTouch*, CCEvent*) override { m_dragging = false; }

    void setFromWorldX(float x) {
        float l = barLeftX(), r = barRightX();
        if (r <= l) return;
        float v = std::clamp((x - l) / (r - l), 0.f, 1.f);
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
        auto tp = m_track->getPosition();
        m_thumb->setPosition(ccp(tp.x + v * BAR_W - 7, tp.y - 8));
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

    void onClose(CCObject* sender) override {
        bool changed = m_changed;
        Popup::onClose(sender);
        if (changed) {
            if (auto pl = PlayLayer::get()) {
                pl->resetLevelFromStart();
                Manager::get().onReset(false);
            }
        }
    }
};
