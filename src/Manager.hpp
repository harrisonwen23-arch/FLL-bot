#pragma once
#include <Geode/Geode.hpp>
#include "Macro.hpp"

using namespace geode::prelude;

enum class Mode { Idle, Record, Playback };

class Manager {
public:
    static Manager& get() { static Manager m; return m; }

    Mode mode = Mode::Idle;
    float speed = 1.f;
    Macro macro;
    uint32_t frame = 0;            // physics tick counter (our own, 240 TPS)
    size_t nextAction = 0;
    bool ready = false;            // true once the attempt was (re)started under the current mode
    bool injecting = false;
    std::vector<uint32_t> checkpoints; // tick of every practice checkpoint
    std::string levelKey = "unknown";

    std::filesystem::path macroPath() const {
        std::filesystem::path base(Mod::get()->getSaveDir().string());
        auto dir = base / "macros";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return dir / (levelKey + ".tmm");
    }

    void autosave() {
        if (mode != Mode::Record || (macro.actions.empty() && macro.snaps.empty())) return;
        macro.save(macroPath());
    }

    void applySpeed() {
        CCDirector::get()->getScheduler()->setTimeScale(mode == Mode::Idle ? 1.f : speed);
    }
    void resetSpeed() { CCDirector::get()->getScheduler()->setTimeScale(1.f); }

    void refreshIcon() {
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene) return;
        if (auto n = static_cast<CCSprite*>(scene->getChildByIDRecursive("macro-icon"_spr)))
            n->setOpacity(mode == Mode::Idle ? 120 : 255);
    }

    void setMode(Mode m) {
        if (m == mode) return;
        if (mode == Mode::Record) autosave();
        mode = m;
        ready = false;
        checkpoints.clear();
        if (m == Mode::Record) macro.clear();
        if (m == Mode::Playback && macro.actions.empty()) macro.load(macroPath());
        applySpeed();
        refreshIcon();
    }

    // Called after every PlayLayer::resetLevel
    void onReset(bool practice) {
        bool useCp = practice && !checkpoints.empty();
        if (!useCp) checkpoints.clear();
        uint32_t f = useCp ? checkpoints.back() : 0;
        frame = f;
        if (mode == Mode::Record) { macro.truncateTo(f); macro.lastCheckpoint = f; }
        if (mode == Mode::Playback) nextAction = macro.firstActionAt(f);
        ready = true;
    }
};
