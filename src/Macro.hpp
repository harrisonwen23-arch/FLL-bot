#pragma once
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

// One input, applied at physics tick `frame`
struct MacroAction {
    uint32_t frame;
    uint8_t button;
    uint8_t down;
    uint8_t player1;
    uint8_t pad;
};
static_assert(sizeof(MacroAction) == 8);

struct PlayerSnap { float x, y, rot, yVel; };
// Player state at the START of tick `index`
struct FrameSnap { PlayerSnap p1, p2; };
static_assert(sizeof(FrameSnap) == 32);

struct Macro {
    std::vector<MacroAction> actions;
    std::vector<FrameSnap> snaps;
    uint32_t lastCheckpoint = 0;

    void clear() { actions.clear(); snaps.clear(); lastCheckpoint = 0; }

    size_t firstActionAt(uint32_t f) const {
        return std::lower_bound(actions.begin(), actions.end(), f,
            [](MacroAction const& a, uint32_t v) { return a.frame < v; }) - actions.begin();
    }

    // Keep everything BEFORE tick f, drop the rest (used on checkpoint respawn)
    void truncateTo(uint32_t f) {
        actions.resize(firstActionAt(f));
        if (snaps.size() > f) snaps.resize(f);
    }

    bool save(std::filesystem::path const& p) const {
        auto tmp = p; tmp += ".tmp";
        {
            std::ofstream f(tmp, std::ios::binary);
            if (!f) return false;
            uint32_t a = actions.size(), s = snaps.size();
            f.write("TMM1", 4);
            f.write((char const*)&lastCheckpoint, 4);
            f.write((char const*)&a, 4);
            f.write((char const*)&s, 4);
            f.write((char const*)actions.data(), a * sizeof(MacroAction));
            f.write((char const*)snaps.data(), s * sizeof(FrameSnap));
            if (!f.good()) return false;
        }
        std::error_code ec;
        std::filesystem::rename(tmp, p, ec);
        return !ec;
    }

    bool load(std::filesystem::path const& p) {
        std::ifstream f(p, std::ios::binary);
        if (!f) return false;
        char magic[4];
        uint32_t cp, a, s;
        f.read(magic, 4);
        if (!f || std::string(magic, 4) != "TMM1") return false;
        f.read((char*)&cp, 4); f.read((char*)&a, 4); f.read((char*)&s, 4);
        if (!f || a > 50'000'000 || s > 50'000'000) return false;
        Macro m;
        m.lastCheckpoint = cp;
        m.actions.resize(a);
        m.snaps.resize(s);
        f.read((char*)m.actions.data(), a * sizeof(MacroAction));
        f.read((char*)m.snaps.data(), s * sizeof(FrameSnap));
        if (!f) return false;
        *this = std::move(m);
        return true;
    }
};
