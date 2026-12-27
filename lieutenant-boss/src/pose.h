// SPDX-License-Identifier: GPL-3.0-or-later
//
// The lieutenant's body: the game gives him one animation (he stands and breathes), so every move
// of the fight is a pose of this file's, laid over that animation joint by joint.
#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "openrac/openrac_mod.h"

namespace body {

constexpr float kDegree = 3.14159265f / 180;

struct Q {
    float x = 0, y = 0, z = 0, w = 1;
};
inline Q operator*(Q a, Q b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Q back(Q a) { return {-a.x, -a.y, -a.z, a.w}; }
#include "rest_pose.inc"

// Turns in degrees. Pitch above 0 leans or swings back to front from the top (a hanging arm goes
// back); an arm's `lift` is how far it is raised to the front, `out` to its side, `in` across him.
struct Arm {
    float lift = 0, out = 0, in = 0, elbow = 0;
    float fist = 0;    // 0 loose, 90 shut, under 0 the fingers spread as claws
    float cross = 0;   // the forearm, towards his middle
    float palm = 0;    // the hand turned about the forearm: 90 shows the palm
    float wrist = 0;   // the hand bent up
};
struct Leg {
    float hip = 0, knee = 0;  // the thigh to the front, the shin back
    float foot = 0;           // the foot against the ground: above 0 on its toes, below on its heel
    float out = 0;
    float toes = 0.7f;        // how much of `foot` his toes give back, to stay on the ground
    float turn = 0;           // the foot, to his left
    float free = 0;           // 1: held off the ground by the pose, and not by a step (feet.h)
};
struct Pose {
    float lean = 0, twist = 0, tip = 0;  // the back: to the front, to his left, to his right
    float nod = 0, look = 0, jaw = 0;    // the head
    float tall = 1;                      // 1: his back straight and his neck up; 0: stooped as the game's one key
    float eyes = 1;                      // 1: open, 0: shut (as in that key)
    float rise = 0;                      // off the ground
    float ahead = 0;                     // his hips before the place of his feet
    float knees = 0;                     // 1: on both his knees
    float fall = 0;                      // the whole of him to the front, 90 on his face
    float swing = 0, drop = 0;           // his hips: the left one to the front, and down
    float over = 0, aside = 0;           // his weight over his feet: to the front, to his left
    Arm left, right;
    Leg leg_left, leg_right;
};
constexpr int kNumbers = sizeof(Pose) / sizeof(float);
inline Pose mix(const Pose& a, const Pose& b, float k) {
    Pose out;
    const auto *x = reinterpret_cast<const float*>(&a), *y = reinterpret_cast<const float*>(&b);
    auto* o = reinterpret_cast<float*>(&out);
    for (int i = 0; i < kNumbers; ++i) {
        o[i] = x[i] + (y[i] - x[i]) * k;
    }
    return out;
}
inline Pose both(Pose p, Arm a) { return p.left = a, p.right = a, p; }

enum Ease { kSmooth, kStrike, kSettle };  // even; slow then all at once; fast then soft
struct Key {
    float at;  // ticks
    Pose pose;
    Ease ease = kSmooth;
};
inline float eased(Ease e, float k) {
    k = std::clamp(k, 0.f, 1.f);
    return e == kSmooth ? k * k * (3 - 2 * k) : e == kStrike ? k * k * k : 1 - (1 - k) * (1 - k) * (1 - k);
}
inline Pose sample(const Pose& from, const std::vector<Key>& keys, float t) {
    const Pose* last = &from;
    float since = 0;
    for (const auto& k : keys) {
        if (t < k.at) {
            return mix(*last, k.pose, eased(k.ease, (t - since) / std::max(k.at - since, 0.01f)));
        }
        last = &k.pose, since = k.at;
    }
    return *last;
}

// How far his hips come down for his feet to stay on the ground (his own size).
inline float sunk(const Leg& l) {
    const float f = std::fabs(l.foot) * kDegree, sole = 0.345f * std::cos(f) + (l.foot > 0 ? 0.36f : 0.17f) * std::sin(f);
    return 1 - (0.431f * std::cos(l.hip * kDegree) + 0.224f * std::cos((l.knee - l.hip) * kDegree)) * std::cos(l.out * kDegree) - sole;
}
inline float sunk(const Pose& p) { return std::max(std::min(sunk(p.leg_left), sunk(p.leg_right)), 0.44f * p.knees * p.knees); }

class Joints {
public:
    explicit Joints(std::vector<openrac_joint_offset>& out) : m_out(out) { m_out.clear(); }
    // Turns `joint` about his own axes: to his right (x), to the front (y), to his left (z).
    // `first` is a turn about z before the others.
    void turn(int joint, float x, float y, float z, float first = 0) { set(joint, about(x, y, z, first)); }
    static Q about(float x, float y, float z, float first = 0) {
        const auto half = [](float d) { return d * kDegree / 2; };
        const Q rx{std::sin(half(x)), 0, 0, std::cos(half(x))}, ry{0, std::sin(half(y)), 0, std::cos(half(y))};
        const Q rz{0, 0, std::sin(half(z)), std::cos(half(z))};
        const Q rf{0, 0, std::sin(half(first)), std::cos(half(first))};
        return rz * ry * rx * rf;
    }
    void set(int joint, Q turned) {
        const Q local = back(kRest[joint]) * back(turned) * kRest[joint];
        openrac_joint_offset o{};
        o.joint = static_cast<std::uint32_t>(joint);
        o.rotation[0] = local.x, o.rotation[1] = local.y, o.rotation[2] = local.z, o.rotation[3] = local.w;
        m_out.push_back(o);
    }

private:
    std::vector<openrac_joint_offset>& m_out;
};

inline void apply(const Pose& p, std::vector<openrac_joint_offset>& out) {
    Joints j(out);
    j.turn(1, 0, std::clamp(p.fall, 0.f, 90.f), 0);  // the whole of him, about his feet
    // `tall` is measured on him in the original scene, where he stands as he should.
    const float up[] = {0, -8, -4, -6};
    for (int i = 0; i < 4; ++i) {
        j.turn(5 + i, p.tip / 4, p.lean / 4 + up[i] * p.tall, p.twist / 4);
    }
    j.turn(9, 0, -18 * p.tall, 0);
    j.turn(10, 0, p.nod / 2 + 6 * p.tall, p.look / 2);
    j.turn(12, 0, p.nod / 2 + 13 * p.tall, p.look / 2);
    j.turn(25, 11 * p.eyes, -18 * p.eyes, -4 * p.eyes);
    j.turn(27, -13 * p.eyes, -21 * p.eyes, 6 * p.eyes);
    j.turn(35, 0, p.jaw - 12, 0);
    const auto arm = [&](const Arm& a, int shoulder, float side) {
        j.turn(shoulder, side * a.out * 0.45f, -a.lift * 0.2f, -side * a.in * 0.3f);
        j.turn(shoulder + 1, side * a.out * 0.55f, -a.lift * 0.8f, -side * a.in * 0.7f);
        j.turn(shoulder + 3, 0, -a.elbow, -side * a.cross);
        j.turn(shoulder + 4, side * a.palm, -a.wrist, 0);
        const float shut = std::max(a.fist, 0.f), claw = std::max(-a.fist, 0.f) / 90;
        for (const int finger : {6, 7, 9, 10}) {
            j.turn(shoulder + finger, -side * shut * 0.6f + side * claw * 16, -claw * 12, finger < 8 ? side * claw * 9 : -side * claw * 9);
        }
        j.turn(shoulder + 14, side * 31, 50, -side * 10);
    };
    arm(p.left, 41, 1), arm(p.right, 56, -1);
    j.turn(3, -p.drop, 0, -p.swing);
    const auto leg = [&](const Leg& l, int hip, float side) {
        j.turn(hip, side * l.out, -l.hip, 0);
        j.turn(hip + 1, 0, l.knee, 0);
        // The foot as it is asked against the ground, whatever his hips and his knee do.
        const Q above = Joints::about(-p.drop, 0, -p.swing) * Joints::about(side * l.out, -l.hip, 0) * Joints::about(0, l.knee, 0);
        j.set(hip + 2, back(above) * Joints::about(0, l.foot, l.turn));
        j.turn(hip + 3, 0, -std::max(l.foot, 0.f) * l.toes, 0);  // the toes stay on the ground
    };
    leg(p.leg_left, 71, 1), leg(p.leg_right, 77, -1);
}

// ---- weight ---------------------------------------------------------------------------------

// What is asked of him is not where he is at once: his back leads, his arms follow, his hands come
// last and go a little past. So nothing in him starts or stops all together.
class Weight {
public:
    const Pose& follow(const Pose& to, float quick = 1) {  // quick: above 1 for a blow
        const auto* t = reinterpret_cast<const float*>(&to);
        auto* x = reinterpret_cast<float*>(&m_at);
        static const Pose kind = kinds();
        const auto* k = reinterpret_cast<const float*>(&kind);
        for (int i = 0; i < kNumbers; ++i) {
            const float w = std::min(k[i] * quick, 0.85f);
            m_speed[i] += (t[i] - x[i]) * w * w - m_speed[i] * 1.5f * w;
            x[i] += m_speed[i];
        }
        return m_at;
    }
    void set(const Pose& p) { m_at = p, std::fill(m_speed, m_speed + kNumbers, 0.f); }

private:
    static Pose kinds() {  // how fast each part answers
        const Arm arm{0.38f, 0.33f, 0.34f, 0.30f, 0.38f, 0.28f, 0.23f, 0.20f};
        const Leg leg{0.6f, 0.6f, 0.6f, 0.5f, 0.6f, 0.7f, 0.9f};
        Pose k;
        k.lean = 0.42f, k.twist = 0.42f, k.tip = 0.34f, k.nod = 0.28f, k.look = 0.25f, k.jaw = 0.5f, k.tall = 0.4f, k.eyes = 0.7f, k.rise = 0.9f, k.over = k.aside = 0.42f, k.swing = k.drop = k.knees = k.ahead = 0.7f, k.fall = 0.6f;
        k.left = k.right = arm, k.leg_left = k.leg_right = leg;
        return k;
    }
    Pose m_at;
    float m_speed[kNumbers] = {};
};

// ---- the poses ------------------------------------------------------------------------------

inline Pose guard(float t = 0) {  // at ease on his feet, his weight from one leg to the other
    const float s = std::sin(t * 0.035f), b = std::sin(t * 0.07f);
    Pose p = both({}, {24 + 3 * b, -4 + 3 * b, -5, -56 + 4 * b, 24, 22, 8, -4 + 4 * b});
    p.left.lift += 5 * s, p.right.lift -= 5 * s, p.left.wrist += 6 * s, p.right.wrist -= 6 * s;
    p.lean = 2 - 1.5f * b, p.tip = 3 * s, p.twist = 3 * s, p.look = -3 * s, p.nod = -2 + 1.5f * b;
    p.leg_left = {14, 20, 0, 7}, p.leg_right = {4, 12, 0, 7};
    return p;
}
inline Pose grab() {  // the last of the scene: he bends to the player, his hands open to take him
    Pose p = both({}, {14, 40, 14, 66, -80, 36, 72, 22});
    p.lean = 18, p.nod = -12, p.eyes = 1.2f, p.leg_left = {24, 26, 0, 6}, p.leg_right = {-8, 14, 6, 6};
    return p;
}
inline Pose gathered() {  // both fists low, before they go up
    Pose p = both({}, {12, 12, 18, 40, 85, 20, 0, 0});
    p.lean = 26, p.nod = -14, p.tall = 0.7f, p.leg_left = {42, 62, 0, 8}, p.leg_right = {30, 52, 0, 8};
    return p;
}
inline Pose overhead(float back) {  // both fists above his head, up on his toes
    Pose p = both({}, {172, 10, 20, 46, 90, 8, 0, -10});
    p.lean = -back, p.nod = -4, p.jaw = 18, p.eyes = 1.2f, p.leg_left = {10, 10, 16, 6}, p.leg_right = {-8, 12, 26, 6};
    return p;
}
inline Pose slammed(float t = 0) {  // both fists in the ground
    Pose p = both({}, {72, 6, 12, 6 + 3 * std::sin(t * 0.12f), 90, 6, 0, 0});
    p.lean = 60 + 2 * std::sin(t * 0.12f), p.nod = -34, p.tall = 0.25f, p.jaw = 10, p.leg_left = {66, 92, 0, 10}, p.leg_right = {46, 84, 12, 10};
    return p;
}
inline Pose dizzy(float t) {
    const float s = std::sin(t * 0.075f), c = std::cos(t * 0.075f);
    Pose p;
    p.left = {34 + 16 * c, -6 + 12 * s, 8, -58 + 10 * s, 10, 20, 14, -8 + 14 * c}, p.right = {34 - 16 * c, -6 - 12 * s, 8, -58 - 10 * s, 10, 20, 14, -8 - 14 * c};
    p.lean = 16 + 6 * c, p.tip = 14 * s, p.twist = 9 * c, p.tall = 0.6f, p.nod = 12 + 6 * c, p.look = 22 * std::sin(t * 0.075f + 0.8f), p.jaw = 20;
    p.eyes = 0.45f + 0.15f * s, p.leg_left = {24 - 8 * s, 40 - 12 * s, 0, 10}, p.leg_right = {18 + 8 * s, 34 + 12 * s, 0, 10};
    return p;
}
inline Pose roar(float t) {  // his chest out, his arms wide, his hands open
    const float s = std::sin(t * 0.5f), w = std::sin(t * 0.09f);
    Pose p = both({}, {34 + 4 * w, 58 + 5 * w, -6, 66 + 5 * s, -90, 0, 58, 34 + 6 * s});
    p.lean = -14, p.nod = -12 + 4 * s, p.look = 9 * w, p.jaw = 34 + 5 * s, p.eyes = 1.3f, p.leg_left = {20, 22, 0, 12}, p.leg_right = {8, 18, 0, 12};
    return p;
}
inline Pose foot_up() {  // his right knee high, all of him on the other leg
    Pose p;
    p.left = {58, 52, 6, 20, 50, 10, 0, 12}, p.right = {86, 46, 14, 58, 60, 10, 0, 6};
    p.lean = -12, p.nod = -6, p.tip = -9, p.twist = 8, p.look = -6, p.jaw = 12, p.eyes = 1.2f, p.drop = 6;
    p.leg_left = {10, 24, 0, 2}, p.leg_right = {92, 84, 14, 12, 0.7f, 0, 1};
    return p;
}
inline Pose foot_down(float t = 0) {  // and down, his weight after it
    const float s = std::sin(t * 0.12f);
    Pose p;
    p.left = {-8, 30, -10, -30, 70, 8, 0, 20}, p.right = {30, 24, 6, -20 + 3 * s, 80, 14, 0, -8};
    p.lean = 34 + 2 * s, p.nod = -24, p.tip = 6, p.twist = -14, p.look = 10, p.tall = 0.6f, p.jaw = 22, p.eyes = 1.2f;
    p.leg_left = {8, 62, 24, 6}, p.leg_right = {62, 70, 0, 9};
    return p;
}
inline Pose drawn_back() {  // the hook: his right arm far back, his weight on the leg behind
    Pose p;
    p.left = {62, 20, 16, 70, 30, 14, 40, 10}, p.right = {-26, 62, -14, 96, 90, 0, 0, 0};
    p.twist = -52, p.lean = -4, p.look = 40, p.nod = -4, p.tip = 8, p.eyes = 1.2f, p.leg_left = {34, 28, -10, 6}, p.leg_right = {-4, 34, 0, 8};
    return p;
}
inline Pose hooked() {
    Pose p;
    p.left = {7, 14, 20, -48, 40, 8, 0, 14}, p.right = {68, 60, 42, -48, 95, 32, 0, 0};
    p.twist = 48, p.lean = 22, p.look = -28, p.nod = -10, p.jaw = 18, p.eyes = 1.2f, p.leg_left = {44, 48, 0, 6}, p.leg_right = {-24, 24, 34, 6};
    return p;
}
inline Pose hooked_through() {  // where the blow carries him
    Pose p = hooked();
    p.right = {63, 56, 49, -14, 90, -34, 0, 0}, p.twist = 66, p.lean = 28, p.tip = -10, p.look = -44;
    return p;
}
inline Pose crouched() {
    Pose p = both({}, {-14, 14, -30, -42, 70, 12, 0, 16});
    p.lean = 34, p.nod = -28, p.tall = 0.7f, p.leg_left = {78, 122, 0, 10}, p.leg_right = {66, 116, 10, 10};
    return p;
}
inline Pose in_the_air() {  // a leg up, his fists over him
    Pose p = overhead(20);
    p.leg_left = {76, 98, 10, 8}, p.leg_right = {10, 74, 40, 8};
    return p;
}
// `leg` with its knee bent to `knee`, and its foot where it was.
inline Leg bent(Leg leg, float knee) {
    const auto shape = [](float k) {  // his ankle under his hip: to the front, down
        const float c = std::cos(k * kDegree), s = std::sin(k * kDegree);
        return std::pair<float, float>{0.084f * (1 - c) - 0.224f * s, 0.431f + 0.224f * c - 0.084f * s};
    };
    const auto [x, down] = shape(leg.knee);
    const float h = leg.hip * kDegree, o = leg.out * kDegree, on = x * std::cos(h) + down * std::cos(o) * std::sin(h), off = down * std::sin(o);
    const auto [x2, down2] = shape(knee);
    const float o2 = std::asin(std::clamp(off / down2, -0.9f, 0.9f)), under = down2 * std::cos(o2);
    leg.knee = knee, leg.out = o2 / kDegree;
    leg.hip = (std::asin(std::clamp(on / std::hypot(x2, under), -0.95f, 0.95f)) - std::atan2(x2, under)) / kDegree;
    return leg;
}
// An orb thrown, both feet where they are: gathered before his belly, taken back over his shoulder with his
// weight on that side, his hips round first, his arm over the top, and on down across him as his knees give.
enum Throw { kGather, kBack, kHips, kOver, kAcross };
inline Pose throwing(bool left, Throw part) {
    Pose p = guard();
    Arm &a = left ? p.left : p.right, &b = left ? p.right : p.left;
    const float side = left ? 1.f : -1.f;
    float knees = 20;
    p.eyes = 1.1f;
    switch (part) {
    case kGather:
        a = {46, 4, 20, 34, -50, 26, 62, 14}, b = {52, 6, 24, 26, -45, 30, -50, 10};
        p.lean = 12, p.twist = side * 8, p.look = -side * 6, p.nod = 4, p.tip = side * -2;
        p.over = 0.02f, knees = 42;
        break;
    case kBack:
        a = {96, 52, -26, 88, -60, 0, 34, 38}, b = {78, 20, 14, 6, -30, 6, 30, 8};
        p.lean = -8, p.twist = side * 40, p.look = -side * 36, p.nod = -6, p.tip = side * 6, p.jaw = 6;
        p.over = -0.07f, p.aside = side * 0.1f, p.swing = -side * 9, p.drop = side * 3, knees = 36;
        break;
    case kHips:  // his hips have come round, his shoulders follow, the arm does not yet
        a = {112, 50, -22, 98, -60, 0, 26, 46}, b = {66, 34, 0, -8, -20, 8, 24, 10};
        p.lean = 2, p.twist = side * 22, p.look = -side * 18, p.nod = -8, p.tip = side * 1, p.jaw = 14;
        p.over = 0.03f, p.aside = 0, p.swing = side * 4, knees = 40;
        break;
    case kOver:
        a = {150, 26, 14, -18, -70, 0, 10, 6}, b = {24, 30, -18, 20, 30, 10, 10, 10};
        p.lean = 15, p.twist = -side * 16, p.look = side * 12, p.nod = -10, p.tip = -side * 8, p.jaw = 20;
        p.over = 0.09f, p.aside = -side * 0.07f, p.swing = side * 9, p.drop = -side * 3, knees = 32;
        break;
    case kAcross:
        a = {44, -4, 52, -44, -10, 22, 6, -26}, b = {-12, 26, -20, 6, 40, 10, 6, 12};
        p.lean = 28, p.twist = -side * 40, p.look = side * 32, p.nod = -20, p.tip = -side * 5, p.jaw = 10;
        p.over = 0.08f, p.aside = -side * 0.09f, p.swing = side * 8, p.drop = -side * 3, knees = 54;
        break;
    }
    p.leg_left = bent(p.leg_left, knees), p.leg_right = bent(p.leg_right, knees);
    return p;
}
constexpr float kFollows = 22;  // ticks from the throw until he is up again
// The whole of it, thrown at tick `w`.
inline Pose throw_at(const Pose& from, bool left, float w, float t) {
    const Pose across = throwing(left, kAcross);
    return sample(from, {{0.36f * w, throwing(left, kGather)}, {0.8f * w, throwing(left, kBack)}, {w - 5, throwing(left, kHips)}, {w + 2, throwing(left, kOver)},
                         {w + 9, across, kSettle}, {w + kFollows, mix(across, throwing(!left, kGather), 0.45f)}}, t);
}
inline Pose on_his_knees(float t = 0) {  // both, his arms hanging
    const float s = std::sin(t * 0.09f);
    Pose p = both({}, {30, -8, 6, -58, 10, 20, 14, -12});
    p.lean = 16 + 6 * s, p.tip = 4 * std::sin(t * 0.06f), p.nod = 20 + 5 * s, p.tall = 0.6f, p.jaw = 14, p.eyes = 0.45f;
    p.leg_left = {4, 100, 128, 9, 0}, p.leg_right = {9, 104, 128, 9, 0}, p.knees = 1, p.ahead = 0.8f;
    return p;
}
inline Pose fallen() {  // flat on his face, his arms thrown out before him
    Pose p;
    p.left = {158, 26, 14, -52, 0, 6, 10, 0}, p.right = {14, 34, 6, -52, 0, 8, 10, 0};
    p.lean = -4, p.nod = -14, p.look = 50, p.tall = 0.9f, p.jaw = 16, p.eyes = 0, p.leg_left = {46, 20, 34, 12, 0}, p.leg_right = {40, 14, 30, 16, 0}, p.knees = 1, p.fall = 90, p.ahead = 0.8f;
    return p;
}
inline Pose kneeling(float t = 0) {
    const float s = std::sin(t * 0.11f);
    Pose p;
    p.left = {48, 10, 10, 10, 60, 6, 0, 0}, p.right = {30 + 4 * s, -6, 8, -54, 10, 20, 14, -10};
    p.lean = 34 + 4 * s, p.nod = 16 + 4 * s, p.tall = 0.45f, p.jaw = 18, p.eyes = 0.5f, p.leg_left = {84, 104, 0, 8}, p.leg_right = {38, 122, 40, 8}, p.ahead = 0.35f;
    return p;
}

}  // namespace body
