#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <cmath>
#include "Manager.hpp"
#include "Panel.hpp"

using namespace geode::prelude;

static bool isOurs(GJBaseGameLayer* l) {
    auto pl = PlayLayer::get();
    return pl && static_cast<GJBaseGameLayer*>(pl) == l;
}

static PlayerSnap snapOf(PlayerObject* p) {
    if (!p) return {};
    return { p->getPositionX(), p->getPositionY(), p->getRotation(), (float)p->m_yVelocity };
}

static void fixPlayer(PlayerObject* p, PlayerSnap const& s, float th) {
    if (!p) return;
    if (std::fabs(p->getPositionX() - s.x) > th || std::fabs(p->getPositionY() - s.y) > th)
        p->setPosition({ s.x, s.y });
    if (std::fabs((float)p->m_yVelocity - s.yVel) > th)
        p->m_yVelocity = s.yVel;
}

class $modify(TMBase, GJBaseGameLayer) {
    // Runs once per 240 TPS physics tick
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto& m = Manager::get();
        bool on = m.ready && m.mode != Mode::Idle && !isHalfTick && isOurs(this);

        if (on && m.mode == Mode::Record) {
            if (m.macro.snaps.size() > m.frame) m.macro.snaps.resize(m.frame);
            m.macro.snaps.push_back({ snapOf(m_player1), snapOf(m_player2) });
        }
        else if (on && m.mode == Mode::Playback) {
            if (Mod::get()->getSettingValue<bool>("correct-desync") && m.frame < m.macro.snaps.size()) {
                float th = (float)Mod::get()->getSettingValue<double>("correction-threshold");
                auto const& s = m.macro.snaps[m.frame];
                fixPlayer(m_player1, s.p1, th);
                fixPlayer(m_player2, s.p2, th);
            }
            m.injecting = true;
            while (m.nextAction < m.macro.actions.size() && m.macro.actions[m.nextAction].frame <= m.frame) {
                auto const& a = m.macro.actions[m.nextAction++];
                if (a.frame == m.frame) this->handleButton(a.down, a.button, a.player1);
            }
            m.injecting = false;
        }

        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        if (on) m.frame++;
    }

    // Every input (queued or direct) is applied here, on a specific tick
    void handleButton(bool down, int button, bool isPlayer1) {
        auto& m = Manager::get();
        bool on = m.ready && m.mode != Mode::Idle && isOurs(this);
        if (on && m.mode == Mode::Playback && !m.injecting) return; // block real input
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (on && m.mode == Mode::Record)
            m.macro.actions.push_back({ m.frame, (uint8_t)button, (uint8_t)down, (uint8_t)isPlayer1, 0 });
    }
};

class $modify(TMPlay, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        auto& m = Manager::get();

        auto lvl = m_level;
        if (lvl->m_levelID.value() > 0) m.levelKey = "level_" + std::to_string(lvl->m_levelID.value());
        else {
            std::string n = lvl->m_levelName.c_str();
            for (auto& ch : n) if (!std::isalnum((unsigned char)ch)) ch = '_';
            m.levelKey = "local_" + n;
        }
        m.checkpoints.clear();
        if (m.mode == Mode::Playback) m.macro.load(m.macroPath());
        m.onReset(false);
        m.applySpeed();

        // floating logo button (bottom right)
        auto win = CCDirector::get()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition(0, 0);
        auto spr = CCSprite::create("fll-logo.png"_spr);
        if (!spr) spr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn02_001.png");
        spr->setScale(38.f / spr->getContentWidth());
        spr->setID("macro-icon"_spr);
        spr->setOpacity(m.mode == Mode::Idle ? 90 : 255);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(TMPlay::onMacro));
        btn->setPosition(win.width - 32, 32);
        menu->addChild(btn);
        m_uiLayer->addChild(menu, 100);
    }

    void onMacro(CCObject*) {
        this->pauseGame(false);
        CCDirector::get()->getRunningScene()->addChild(MacroPanel::create(), 10000);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto& m = Manager::get();
        size_t n = m_checkpointArray ? m_checkpointArray->count() : 0;
        while (m.checkpoints.size() > n) m.checkpoints.pop_back();
        m.onReset(m_isPracticeMode);
    }

    void createCheckpoint() {
        PlayLayer::createCheckpoint();
        auto& m = Manager::get();
        if (m.ready && m.mode != Mode::Idle) {
            m.checkpoints.push_back(m.frame);
            m.macro.lastCheckpoint = m.frame;
        }
    }

    void togglePracticeMode(bool practice) {
        auto& m = Manager::get();
        if (!practice) { m.autosave(); m.checkpoints.clear(); }
        PlayLayer::togglePracticeMode(practice);
    }

    void levelComplete() {
        Manager::get().autosave();
        PlayLayer::levelComplete();
    }

    void onQuit() {
        auto& m = Manager::get();
        m.autosave();
        m.checkpoints.clear();
        m.ready = false;
        m.resetSpeed();
        PlayLayer::onQuit();
    }
};
