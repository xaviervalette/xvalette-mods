// SPDX-License-Identifier: GPL-3.0-or-later
//
// What is seen and heard of the attacks: meshes and sounds made for this mod (tools/make_assets.py).
#pragma once
#include <array>
#include <random>

#include "game.h"

namespace effects {
using game::V;

struct Colour {
    float r = 1, g = 1, b = 1, a = 1;
};
inline Colour faded(Colour c, float k) { return {c.r, c.g, c.b, c.a * k}; }
constexpr Colour kRed{1.f, 0.16f, 0.05f, 0.9f}, kOrange{1.f, 0.5f, 0.1f, 0.9f}, kGold{1.f, 0.82f, 0.25f, 1.f};
constexpr Colour kBlue{0.25f, 0.65f, 1.f, 0.8f}, kGreen{0.45f, 1.f, 0.35f, 1.f}, kWhite{1.f, 1.f, 1.f, 1.f}, kSmoke{0.35f, 0.33f, 0.32f, 0.5f};

enum Mesh { kMarker, kGlow, kLane, kWave, kShield, kOrb, kMeshes };
constexpr const char* kMeshFiles[] = {"marker", "glow", "lane", "wave", "shield", "orb"};
enum Sound {
    kStep, kSlam, kWaveSound, kWarn, kRoar, kCharge, kSwing, kLob, kBoom, kHit, kPing, kCrash, kBreak, kBeam, kFinal, kStepRight, kGrunt, kSounds
};
constexpr const char* kSoundFiles[] = {"step", "slam", "wave", "warn", "roar", "charge", "swing", "lob",
                                       "boom", "hit", "ping", "crash", "break", "beam", "final", "step2", "grunt"};

inline float random(float low, float high) {
    static std::minstd_rand source{std::random_device{}()};
    return std::uniform_real_distribution<float>(low, high)(source);
}

class Stage {
public:
    explicit Stage(const game::World& w) : m(w) { m_sounds.fill(-2); }

    void play(Sound s, float volume = 1, float pitch = 1) {
        if (m_sounds[s] == -2) {
            m_sounds[s] = m.mod->sound_load(std::string("assets/") + kSoundFiles[s] + ".wav");
        }
        if (m_sounds[s] >= 0) {
            m.mod->sound_play(m_sounds[s], volume, pitch);
        }
    }
    // Shown for this tick: the mesh's own axes at x, y, z.
    void show(Mesh mesh, V x, V y, V z, V at, Colour c, bool add = true) {
        auto& pool = m_pools[mesh];
        if (pool.used == pool.ids.size()) {
            const int id = m_total < kMost ? m.mod->prop_create(std::string("assets/") + kMeshFiles[mesh] + ".glb") : -1;
            if (id < 0) {
                return;
            }
            ++m_total, pool.ids.push_back(id);
        }
        const float matrix[16] = {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, at.x, at.y, at.z, 1};
        const float tint[4] = {c.r, c.g, c.b, c.a};
        m.mod->prop_pose(pool.ids[pool.used], matrix, tint, add ? OPENRAC_PROP_ADD : OPENRAC_PROP_ALPHA);
        m.mod->prop_hide(pool.ids[pool.used++], false);
    }
    void ground(Mesh mesh, V at, float size, Colour c, float turn = 0) {
        const V x = game::heading(turn) * size;
        show(mesh, x, {-x.y, x.x, 0}, {0, 0, size}, at, c, mesh != kMarker);
    }
    void lane(V from, float yaw, float reach, float half, Colour c) {
        const V x = game::heading(yaw);
        show(kLane, x * reach, V{-x.y, x.x, 0} * half, {0, 0, 1}, from, c, false);
    }
    void ring(V at, float radius, float height, Colour c) { show(kWave, {radius, 0, 0}, {0, radius, 0}, {0, 0, height}, at, c); }
    void ball(Mesh mesh, V at, V size, Colour c, float turn = 0) {
        const V x = game::heading(turn);
        show(mesh, x * size.x, V{-x.y, x.x, 0} * size.y, {0, 0, size.z}, at, c);
    }
    void glow(V at, float size, Colour c, bool add = true) {  // turned to the eye
        const V back = game::unit(m_eye - at), side = game::unit(game::cross({0, 0, 1}, back));
        show(kGlow, side * size, game::cross(back, side) * size, back * size, at, c, add);
    }
    void spark(V at, V speed, float size, int life, Colour c, float weight = 0.006f, bool add = true) {
        if (m_sparks.size() < 110) {
            m_sparks.push_back({at, speed, size, weight, life, life, c, add});
        }
    }
    void burst(V at, int count, float speed, float size, Colour c, float up = 0.6f) {
        for (int i = 0; i < count; ++i) {
            const V way = game::heading(random(0, 6.283f)) * random(0.4f, 1);
            spark(at, V{way.x, way.y, random(0, up)} * speed, size * random(0.6f, 1.2f), static_cast<int>(random(16, 38)), c);
        }
    }
    void flash(V at, float size, int life, Colour c) { m_flashes.push_back({at, {}, size, 0, life, life, c, true}); }
    void blast(V at, float size) {
        flash(at, size * 1.6f, 14, kOrange), flash(at, size * 0.8f, 9, kWhite);
        burst(at, 9, 0.11f * size, 0.16f, kOrange);
        for (int i = 0; i < 4; ++i) {
            spark(at, {random(-.02f, .02f), random(-.02f, .02f), random(.012f, .035f)}, size * random(.4f, .7f), 45, kSmoke, 0, false);
        }
    }
    void begin(float floor) {
        m_floor = floor;
        float eye[3];
        if (m.mod->camera_position(eye)) {
            m_eye = {eye[0], eye[1], eye[2]};
        }
        for (auto& p : m_pools) {
            p.used = 0;
        }
    }
    void end() {
        move(m_sparks), move(m_flashes);
        for (const auto& s : m_sparks) {
            const float k = static_cast<float>(s.left) / static_cast<float>(s.life);
            glow(s.at, s.add ? s.size * (0.3f + 0.7f * k) : s.size * (1.6f - 0.6f * k), faded(s.colour, s.add ? k : k * std::min(1.f, 4 * (1 - k))), s.add);
        }
        for (const auto& s : m_flashes) {
            const float k = static_cast<float>(s.left) / static_cast<float>(s.life);
            glow(s.at, s.size * (1.25f - 0.6f * k), faded(s.colour, k));
        }
        for (auto& p : m_pools) {
            for (auto i = p.used; i < p.shown; ++i) {
                m.mod->prop_hide(p.ids[i], true);
            }
            p.shown = p.used;
        }
    }
    void clear() { m_sparks.clear(), m_flashes.clear(); }
    bool busy() const { return !m_sparks.empty() || !m_flashes.empty() || shown(); }
    void forget() {  // the props went with their level
        clear(), m_total = 0;
        for (auto& p : m_pools) {
            p = {};
        }
    }

private:
    static constexpr int kMost = 190;  // of the 256 all mods share
    struct Pool {
        std::vector<int> ids;
        std::size_t used = 0, shown = 0;
    };
    struct Spark {
        V at, speed;
        float size, weight;
        int left, life;
        Colour colour;
        bool add;
    };
    bool shown() const {
        return std::any_of(m_pools.begin(), m_pools.end(), [](const Pool& p) { return p.shown != 0; });
    }
    void move(std::vector<Spark>& all) {
        for (auto& s : all) {
            s.at = s.at + s.speed, s.speed.z -= s.weight, --s.left;
            if (s.at.z < m_floor + 0.05f && s.weight > 0) {
                s.at.z = m_floor + 0.05f, s.speed = {s.speed.x * 0.7f, s.speed.y * 0.7f, -s.speed.z * 0.45f};
            }
        }
        all.erase(std::remove_if(all.begin(), all.end(), [](const Spark& s) { return s.left <= 0; }), all.end());
    }

    const game::World& m;
    std::array<int, kSounds> m_sounds{};
    std::array<Pool, kMeshes> m_pools;
    std::vector<Spark> m_sparks, m_flashes;
    V m_eye;
    float m_floor = 0;
    int m_total = 0;
};

}  // namespace effects
