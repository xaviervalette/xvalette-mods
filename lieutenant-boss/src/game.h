// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the fight needs of the game: its memory, the hero, the mobys, and robots of the level made
// anew. Structure offsets are those of OpenRAC's rac1-decomp (hero.h, moby.h).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "openrac/games/rac1.hpp"
#include "openrac/mod.hpp"

namespace game {

struct V {
    float x = 0, y = 0, z = 0;
};
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(V a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline V unit(V a) { return a * (1 / std::max(length(a), 1e-4f)); }
inline V flat(V a) { return {a.x, a.y, 0}; }
inline V heading(float yaw) { return {std::cos(yaw), std::sin(yaw), 0}; }
inline float yaw_of(V a) { return std::atan2(a.y, a.x); }
inline float wrapped(float a) { return std::remainder(a, 6.2831853f); }

constexpr std::uint32_t kHero = 0x0013F350u, kLevelMode = 0x0015F5C4u;
constexpr std::uint32_t kHeroPos = 0x80u, kHeroBody = 0x2080u, kVehicle = 0x20A4u;
constexpr std::uint32_t kMobySize = 0x100u, kPos = 0x10u, kState = 0x20u, kClass = 0x24u, kFlags = 0x34u;
constexpr std::uint32_t kVars = 0x78u, kCollision = 0x94u, kHitSlot = 0xA4u, kOclass = 0xA6u, kSlot = 0xACu;
constexpr std::uint32_t kMission = 0xB0u, kBoltSource = 0xB1u, kSaveId = 0xB2u;
constexpr std::uint32_t kClassCollision = 0x10u, kClassType = 0x46u;
constexpr std::uint32_t kHitBy = 0x20u, kHitDamage = 0x2Cu;
constexpr std::uint16_t kSolidTarget = 0x5430;  // a robot's flags: aimed at (0x1000), takes hits (0x4000)
constexpr std::uint8_t kGone = 0x80;            // states from here on: dead
constexpr std::uint32_t kPlainHit = 0x10001u;   // the blow of any robot of the level

class World {
public:
    openrac::Mod* mod = nullptr;

    template <class T> T read(std::uint32_t at) const { return mod->memory().read<T>(at); }
    template <class T> void write(std::uint32_t at, T value) const { mod->memory().write<T>(at, value); }
    template <class T> T hero(std::uint32_t at) const { return read<T>(mod->relocate(kHero) + at); }
    V hero_at() const { return {hero<float>(kHeroPos), hero<float>(kHeroPos + 4), hero<float>(kHeroPos + 8)}; }
    int hero_slot() const { return read<std::int32_t>(hero<std::uint32_t>(kHeroBody) + kSlot); }
    std::uint32_t moby(int slot) const {
        const auto body = hero<std::uint32_t>(kHeroBody);
        return body + static_cast<std::uint32_t>(slot - read<std::int32_t>(body + kSlot)) * kMobySize;
    }
    bool alive(int slot, int oclass) const {
        return slot >= 0 && read<std::int16_t>(moby(slot) + kOclass) == oclass && read<std::uint8_t>(moby(slot) + kState) < kGone;
    }
    // The level runs: not a menu, a scene, a load, nor the weapon wheel holding the game still.
    bool runs() const {
        return mod->loaded_level() >= 0 && mod->play_status().phase == OPENRAC_PLAY_PLAYING
               && read<std::int32_t>(mod->relocate_level(0, kLevelMode)) == 0 && hero<std::uint32_t>(kHeroBody) != 0;
    }
    bool hit(int victim, float damage, V at, V push) const {
        openrac_hit h{};
        h.size = sizeof h, h.victim = victim, h.attacker = -1, h.mask = kPlainHit, h.damage = damage;
        h.position[0] = at.x, h.position[1] = at.y, h.position[2] = at.z;
        h.velocity[0] = push.x, h.velocity[1] = push.y, h.velocity[2] = push.z;
        return mod->moby_hit(h);
    }
    int spawn(int oclass, V at, float yaw) const {
        openrac_moby m{};
        m.size = sizeof m, m.position[0] = at.x, m.position[1] = at.y, m.position[2] = at.z, m.rotation[2] = yaw;
        return mod->moby_spawn(oclass, m);
    }
};

// Robots (and crates) of the level called into the fight. One made by the API has no variables of its class: it
// is given a copy of those of a robot the level placed, in memory of the mod's, and the game's own
// code then runs it as it does the others.
class Robots {
public:
    Robots(const World& w, const char* name) : m(w), m_name(name) {}

    // A look at the level's own, before any of them has moved.
    void learn(int oclass) {
        const auto mobys = m.mod->moby_list();
        std::vector<std::uint32_t> all;
        std::uint32_t from = 0;
        for (const auto& it : mobys) {
            const auto vars = m.read<std::uint32_t>(m.moby(it.slot) + kVars);
            if (it.key < 0 || vars == 0) {
                continue;
            }
            all.push_back(vars);
            if (from == 0 && it.oclass == oclass && !(it.flags & OPENRAC_MOBY_DEAD)) {
                from = vars;
            }
        }
        if (from == 0) {
            return;  // what was learnt on an earlier visit still holds
        }
        auto end = from + kMostVars;
        for (const auto vars : all) {
            end = vars > from ? std::min(end, vars) : end;
        }
        Kind k;
        k.from = from;
        for (auto at = from; at < end; at += 4) {
            k.words.push_back(m.read<std::uint32_t>(at));
        }
        m_kinds[oclass] = std::move(k);
    }
    bool knows(int oclass) const { return m_kinds.count(oclass) != 0; }

    // `alone`: the words of its variables that name another moby (a crate's neighbours in a pile).
    bool call(int oclass, V at, float yaw, std::initializer_list<std::uint32_t> alone = {}) {
        const auto kind = m_kinds.find(oclass);
        const auto block = free_block();
        const int slot = kind == m_kinds.end() || block < 0 ? -1 : m.spawn(oclass, at, yaw);
        if (slot < 0) {
            return false;
        }
        const auto moby = m.moby(slot), to = m_blocks[block].at;
        const auto& k = kind->second;
        const auto size = static_cast<std::uint32_t>(k.words.size() * 4);
        for (std::uint32_t i = 0; i < k.words.size(); ++i) {
            const auto word = k.words[i];
            m.write(to + i * 4, word >= k.from && word < k.from + size ? word - k.from + to : word);
        }
        for (const auto word : alone) {
            m.write<std::uint32_t>(to + word, 0);
        }
        m_blocks[block].slot = slot, m_blocks[block].oclass = oclass, m_blocks[block].old = m.read<std::uint32_t>(moby + kVars);
        m.write(moby + kVars, to);
        // In no list of the save's: its death is not the death of one the level placed.
        m.write<std::uint8_t>(moby + kMission, 255), m.write<std::uint8_t>(moby + kBoltSource, 254);
        m.write<std::uint16_t>(moby + kSaveId, 0xFFFF);
        return m.mod->moby_drive(slot, false);
    }
    // Lets go of the dead. How many are left.
    int count() {
        int left = 0;
        for (auto& b : m_blocks) {
            if (b.slot >= 0 && !m.alive(b.slot, b.oclass)) {
                release(b);
            }
            left += b.slot >= 0;
        }
        return left;
    }
    template <class F> void each(F&& f) const {
        for (const auto& b : m_blocks) {
            if (b.slot >= 0) {
                f(b.slot);
            }
        }
    }
    void dismiss() {
        for (auto& b : m_blocks) {
            if (b.slot >= 0) {
                const bool there = m.alive(b.slot, b.oclass);
                if (there) {
                    m.mod->moby_kill(b.slot);  // runs once more, with the variables it has
                    b.slot = -1, b.rest = 120;
                } else {
                    release(b);
                }
            }
        }
    }
    void forget() {  // the level went, they with it
        for (auto& b : m_blocks) {
            b.slot = -1, b.rest = 0;
        }
    }
    void tick() {
        for (auto& b : m_blocks) {
            b.rest = std::max(b.rest - 1, 0);
        }
    }

private:
    static constexpr std::uint32_t kMostVars = 0x3D0u;
    static constexpr std::size_t kMost = 10;
    struct Kind {
        std::uint32_t from = 0;
        std::vector<std::uint32_t> words;
    };
    struct Block {
        std::uint32_t at = 0, old = 0;
        int slot = -1, oclass = 0, rest = 0;
    };
    void release(Block& b) {
        const auto moby = m.moby(b.slot);
        if (m.read<std::uint32_t>(moby + kVars) == b.at) {
            m.write(moby + kVars, b.old);
        }
        b.slot = -1, b.rest = 120;
    }
    int free_block() {
        for (std::size_t i = 0; i < m_blocks.size(); ++i) {
            if (m_blocks[i].slot < 0 && m_blocks[i].rest == 0) {
                return static_cast<int>(i);
            }
        }
        if (m_blocks.size() >= kMost) {
            return -1;
        }
        // Memory the game can read: a text of the mod's, each one its own as no two are alike.
        const std::string text = m_name + std::to_string(m_blocks.size()) + std::string(1000, '.');
        const auto at = m.mod->guest_text(text.c_str());
        if (at == 0) {
            return -1;
        }
        Block b;
        b.at = (at + 15) & ~15u;
        m_blocks.push_back(b);
        return static_cast<int>(m_blocks.size()) - 1;
    }

    const World& m;
    std::string m_name;
    std::map<int, Kind> m_kinds;
    std::vector<Block> m_blocks;
};

}  // namespace game
