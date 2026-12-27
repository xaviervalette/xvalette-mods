// SPDX-License-Identifier: GPL-3.0-or-later
//
// His feet. A pose says where they would be under him; here they stay where they were put down, in the
// level, while he turns and moves above them, and one goes to its new place, in a step, when it is left too
// far behind. His hips, knees and ankles follow from there. So a foot on the ground never slides, and he walks
// forwards, sideways, backwards or around with the same two feet.
#pragma once
#include <algorithm>
#include <cmath>

#include "pose.h"

namespace body {

struct P3 {
    float x = 0, y = 0, z = 0;
};

class Feet {
public:
    struct Fall {  // a foot that came down in this tick
        bool now = false;
        float x = 0, y = 0, hard = 0;
    };
    Fall fallen[2];                 // left, right
    float side = 0, front = 0;      // where his weight goes: towards the foot that carries him
    float drop = 0;                 // how much lower than the pose he is, for his feet to reach
    float low = 0;                  // the pose's own height, under that of a man standing straight

    bool planted = false;           // both stay where they are, whatever he does above them
    bool stands = false;            // their places are those of his guard, whatever the pose's legs do: no step for a blow

    void forget() { m_known = false; }
    // Both down, and under him: no step is to follow.
    bool still() const { return !m_foot[0].up && !m_foot[1].up && m_late < 0.2f && std::fabs(m_foot[0].pitch) + std::fabs(m_foot[1].pitch) < 2; }
    float heading(int i) const { return m_foot[i].yaw; }
    // How much of a turn his legs allow: a foot on the ground is never left askew under him.
    float allowed(float by) const {
        for (int i = 0; i < 2 && m_known; ++i) {
            const Foot& f = m_foot[i];
            if (f.up || f.free > 0.5f || m_foot[1 - i].free > 0.5f) {
                continue;
            }
            const float off = turned(m_yaw - f.yaw);
            by = by > 0 ? std::min(by, std::max(kAskew - off, 0.f)) : std::max(by, std::min(-kAskew - off, 0.f));
        }
        return by;
    }
    // Feet that carry him, 0 to 2, and how far the step under way is, 0 to 1.
    float step() const { return m_foot[0].up ? m_foot[0].k : m_foot[1].up ? m_foot[1].k : 0; }
    // -1 to 1: 1 as his left foot is in the air, -1 his right one.
    float sway() const { return m_sway; }

    // `x`, `y`, `yaw`: where he is; `carried` 1 with his feet on the ground, 0 in the air, on his knees or down.
    // `quick` above 1 for a blow: the feet hurry too.
    void follow(Pose& p, float x, float y, float yaw, float carried, float quick) {
        fallen[0].now = fallen[1].now = false;
        if (!m_known) {
            m_x = x, m_y = y, m_yaw = yaw, side = front = drop = m_sway = 0;
            for (int i = 0; i < 2; ++i) {
                put(m_foot[i], wanted(p, i, x, y, yaw), yaw);
            }
            m_known = true;
        }
        const float vx = x - m_x, vy = y - m_y, vyaw = turned(yaw - m_yaw);
        m_x = x, m_y = y, m_yaw = yaw;
        m_vx += (vx - m_vx) * 0.25f, m_vy += (vy - m_vy) * 0.25f, m_vyaw += (vyaw - m_vyaw) * 0.25f;
        const float speed = std::hypot(m_vx, m_vy);
        const Leg legs[2] = {p.leg_left, p.leg_right};
        P3 want[2];
        float late[2];
        for (int i = 0; i < 2; ++i) {
            Foot& f = m_foot[i];
            const bool own = legs[i].free > 0.5f || f.own;  // the pose holds this one up, or just did
            f.own = legs[i].free > 0.5f;
            Pose ask = p;
            if (stands && !own) {
                (i == 0 ? ask.leg_left : ask.leg_right) = i == 0 ? Leg{14, 20, 0, 7} : Leg{4, 12, 0, 7};
            }
            want[i] = wanted(ask, i, x, y, yaw);
            const float by = turned(yaw - f.yaw);
            late[i] = f.up ? 0 : std::hypot(want[i].x - f.at.x, want[i].y - f.at.y) + 0.42f * std::fabs(by);
            // A foot the pose itself holds up, or no foot on the ground at all: the pose's.
            const float free = std::max(legs[i].free, 1 - carried);
            const bool was = f.free > 0.5f;
            f.free = free;
            if (free > 0.5f) {
                f.up = false, f.yaw += turned(yaw - f.yaw) * 0.3f;
                f.at.x += (want[i].x - f.at.x) * 0.3f, f.at.y += (want[i].y - f.at.y) * 0.3f, f.at.z *= 0.7f;
            } else if (was) {
                put(f, want[i], yaw);
                fallen[i] = {true, f.at.x, f.at.y, 1};
            } else if (!f.up && legs[1 - i].free > 0.5f && std::fabs(by) > 0.4f) {
                f.yaw = yaw - std::copysign(0.4f, by);  // on one leg he turns on its sole
            }
        }
        m_late = std::max(late[0], late[1]);
        // One at a time. Sideways, the foot on that side goes first.
        const float most = speed > 0.004f ? 0.15f : 0.2f;
        if (!planted && carried > 0.5f && !m_foot[0].up && !m_foot[1].up && m_foot[0].free <= 0.5f && m_foot[1].free <= 0.5f) {
            int next = late[0] > late[1] ? 0 : 1;
            if (std::fabs(late[0] - late[1]) < 0.12f) {
                const float left = -std::sin(yaw) * m_vx + std::cos(yaw) * m_vy;
                next = m_rest > 24 && std::fabs(left) > 0.006f ? (left > 0 ? 0 : 1) : 1 - m_last;
            }
            ++m_rest;
            if (late[next] < most * 0.6f) {
                next = 1 - next;
            }
            const float hold = quick > 1.2f ? 0.f : speed > 0.02f ? 1.f : 4.f;  // both feet down for a moment
            if (late[next] > most && static_cast<float>(m_rest) > hold) {
                Foot& f = m_foot[next];
                f.up = true, f.k = 0, f.from = f.at, f.yaw_from = f.yaw, f.far = 0;
                m_last = next, m_rest = 0;
            }
        }
        for (int i = 0; i < 2; ++i) {
            Foot& f = m_foot[i];
            f.pitch *= 0.72f;
            if (!f.up) {
                continue;
            }
            // It comes down ahead of where he is, so that he passes over it.
            const float length = std::clamp(24 - 170 * speed - 200 * std::fabs(m_vyaw), 12.f, 24.f) / std::max(quick, 1.f);
            f.k = std::min(f.k + 1 / length, 1.f);
            const float lead = (1 - f.k) * length + 0.32f * length;
            Pose ask = p;
            if (stands) {
                (i == 0 ? ask.leg_left : ask.leg_right) = i == 0 ? Leg{14, 20, 0, 7} : Leg{4, 12, 0, 7};
            }
            P3 to = wanted(ask, i, x + m_vx * lead, y + m_vy * lead, yaw + std::clamp(m_vyaw * lead, -0.5f, 0.5f));
            const float yaw_to = yaw + std::clamp(m_vyaw * lead, -0.5f, 0.5f), e = f.k * f.k * f.k * (f.k * (f.k * 6 - 15) + 10);
            f.at.x = f.from.x + (to.x - f.from.x) * e, f.at.y = f.from.y + (to.y - f.from.y) * e;
            f.yaw = f.yaw_from + turned(yaw_to - f.yaw_from) * e;
            f.far = std::hypot(to.x - f.from.x, to.y - f.from.y);
            const float on = std::cos(yaw) * (to.x - f.from.x) + std::sin(yaw) * (to.y - f.from.y);  // forwards
            f.at.z = (0.07f + 0.22f * std::min(f.far, 0.8f)) * std::pow(std::sin(3.14159265f * std::pow(f.k, 0.85f)), 1.2f);
            // Off the toes, and down on the heel when he goes forwards, on the toes backwards.
            const float roll = std::clamp(on / 0.5f, -1.f, 1.f);
            const float was = f.pitch / 0.72f;
            f.pitch = 24 * std::max(roll, 0.12f) * std::sin(3.14159265f * std::min(f.k / 0.62f, 1.f)) - 15 * roll * std::sin(3.14159265f * std::clamp((f.k - 0.5f) / 0.62f, 0.f, 1.f));
            f.pitch = was + std::clamp(f.pitch - was, -7.f, 7.f);
            if (f.k >= 1) {
                f.up = false, f.at.z = 0;
                fallen[i] = {true, f.at.x, f.at.y, std::clamp(f.far * 1.4f, 0.25f, 1.f)};
            }
        }
        // His weight over the foot that carries him, before the other leaves the ground.
        const float air = m_foot[0].up ? std::sin(3.14159265f * m_foot[0].k) : m_foot[1].up ? -std::sin(3.14159265f * m_foot[1].k) : 0;
        m_sway += (air - m_sway) * 0.2f;
        side += (-0.12f * air - side) * 0.16f;
        front += (std::clamp((std::cos(yaw) * m_vx + std::sin(yaw) * m_vy) * 1.6f, -0.08f, 0.08f) - front) * 0.1f;

        // Low enough for both feet to be reached, without a jump from one tick to the next.
        const float on = carried;
        low = sunk(p) - p.rise;
        const float to_front = front + p.over, to_side = side + p.aside;
        const float hx = x + std::cos(yaw) * to_front - std::sin(yaw) * to_side, hy = y + std::sin(yaw) * to_front + std::cos(yaw) * to_side;
        float need = 0.035f * std::min(speed / 0.02f, 1.f);
        for (int i = 0; i < 2; ++i) {
            if (m_foot[i].free <= 0.5f) {
                const P3 t = ankle(p, i, hx, hy, yaw, m_foot[i].base + m_foot[i].heel, low);
                need = std::max(need, short_of(t));
            }
        }
        const float more = std::min(need, 0.3f) - drop;
        drop += more > 0 ? std::min(more, 0.03f) : more * 0.15f;  // his knees give, and his soles stay flat
        for (int i = 0; i < 2; ++i) {
            Foot& f = m_foot[i];
            const float free = std::max(f.free, 1 - on);
            Leg& leg = i == 0 ? p.leg_left : p.leg_right;
            if (free >= 1) {
                f.base = std::clamp(leg.foot, 0.f, kToes), f.heel = 0;
                continue;
            }
            Leg out = leg;
            // His heel comes up and down over some ticks: never from flat to upright in one.
            f.base += std::clamp((f.up ? 0.f : std::clamp(leg.foot, 0.f, kToes)) - f.base, -3.5f, 3.5f);
            float high = 0;  // up on its toes, not off the ground, when even his bent knees leave the leg too short
            while (!f.up && !planted && f.base + high < kToes && reach(ankle(p, i, hx, hy, yaw, f.base + high, low + drop)) > kLong) {
                high += 2;
            }
            f.heel += std::clamp(high - f.heel, -2.5f, 2.5f);
            out.foot = std::min(f.base + f.heel + f.pitch, 30.f);
            const P3 t = ankle(p, i, hx, hy, yaw, out.foot, low + drop);
            solve(p, i, t, out);
            out.turn = std::clamp(turned(f.yaw - yaw) / kDegree, -50.f, 50.f);
            const auto between = [free](float a, float b) { return a + (b - a) * free; };
            leg.hip = between(out.hip, leg.hip), leg.knee = between(out.knee, leg.knee), leg.foot = between(out.foot, leg.foot), leg.out = between(out.out, leg.out), leg.turn = between(out.turn, leg.turn);
        }
        drop *= on, side *= on, front *= on;
    }

private:
    struct Foot {
        P3 at, from;
        float yaw = 0, yaw_from = 0, k = 0, far = 0, pitch = 0, free = 0;
        float base = 0, heel = 0;  // how far up its heel is: as the pose has it, and more to reach the ground
        bool up = false, own = false;
    };
    // His leg as it stands in the game's key, from his hip: how far to the front and down his knee is, then his ankle.
    static constexpr float kHipSide = 0.518f, kHip = 1.f, kSole = 0.3455f, kKneeOn = 0.084f, kKneeDown = 0.431f, kShinDown = 0.224f;
    static constexpr float kLong = 0.672f;  // his leg nearly straight
    static constexpr float kBall = 0.36f, kHeel = 0.17f;
    static constexpr float kAskew = 0.7f, kToes = 24;  // the most a foot is turned under him, and its heel is up

    static float turned(float a) { return std::remainder(a, 6.2831853f); }
    static P3 hips(const Pose& p, P3 v, bool back) {  // his hips' own turn: over to a side, then round
        const float d = -p.drop * kDegree, s = -p.swing * kDegree;
        const auto tip = [](P3 a, float t) { return P3{a.x, a.y * std::cos(t) - a.z * std::sin(t), a.y * std::sin(t) + a.z * std::cos(t)}; };
        const auto round = [](P3 a, float t) { return P3{a.x * std::cos(t) - a.y * std::sin(t), a.x * std::sin(t) + a.y * std::cos(t), a.z}; };
        return back ? tip(round(v, -s), -d) : round(tip(v, d), s);
    }
    // Where the pose has a foot, flat on the ground.
    static P3 wanted(const Pose& p, int i, float x, float y, float yaw) {
        const Leg& l = i == 0 ? p.leg_left : p.leg_right;
        const float s = i == 0 ? 1.f : -1.f, k = l.knee * kDegree, h = l.hip * kDegree, o = s * l.out * kDegree, f = std::max(l.foot, 0.f) * kDegree;
        const float ux = kKneeOn - kKneeOn * std::cos(k) - kShinDown * std::sin(k), w = kKneeDown + kShinDown * std::cos(k) - kKneeOn * std::sin(k);
        const P3 leg{ux * std::cos(h) + w * std::cos(o) * std::sin(h), w * std::sin(o), 0};
        const P3 hip = hips(p, {0, s * kHipSide, 0}, false);
        const float on = hip.x + leg.x - kBall * (1 - std::cos(f)) - kSole * std::sin(f), left = hip.y + leg.y;
        return {x + std::cos(yaw) * on - std::sin(yaw) * left, y + std::sin(yaw) * on + std::cos(yaw) * left, 0};
    }
    // From his hip to where his ankle must be, along his hips, for the foot to be on its place.
    P3 ankle(const Pose& p, int i, float x, float y, float yaw, float pitch, float low) const {
        const Foot& f = m_foot[i];
        const float dx = f.at.x - x, dy = f.at.y - y, a = pitch * kDegree, by = f.yaw - yaw;
        const float roll = pitch > 0 ? kBall * (1 - std::cos(a)) + kSole * std::sin(a) : -kHeel * (1 - std::cos(a)) + kSole * std::sin(a);
        const float high = kSole * std::cos(a) + (pitch > 0 ? kBall : -kHeel) * std::sin(a);
        const P3 v{std::cos(yaw) * dx + std::sin(yaw) * dy + roll * std::cos(by), -std::sin(yaw) * dx + std::cos(yaw) * dy + roll * std::sin(by), f.at.z + high + low - kHip};
        const P3 t = hips(p, v, true);
        return {t.x, t.y - (i == 0 ? kHipSide : -kHipSide), t.z};
    }
    static float reach(P3 t) { return std::sqrt(t.x * t.x + t.y * t.y + t.z * t.z); }
    static float short_of(P3 t) {  // how much lower his hip must be
        const float across = std::min(t.x * t.x + t.y * t.y, 0.3f);
        return std::max(-t.z - std::sqrt(kLong * kLong - across), 0.f);
    }
    static void solve(const Pose&, int i, P3 t, Leg& out) {
        const float thigh = std::hypot(kKneeOn, kKneeDown), shin = std::hypot(kKneeOn, kShinDown);
        const float bent = std::atan2(kKneeOn, kKneeDown) + std::atan2(kKneeOn, kShinDown);  // as he stands
        const float d = std::clamp(reach(t), 0.3f, thigh + shin - 0.001f);
        const float k = std::acos(std::clamp((d * d - thigh * thigh - shin * shin) / (2 * thigh * shin), -1.f, 1.f)) - bent;
        const float ux = kKneeOn - kKneeOn * std::cos(k) - kShinDown * std::sin(k), w = kKneeDown + kShinDown * std::cos(k) - kKneeOn * std::sin(k);
        const float o = std::asin(std::clamp(t.y / std::max(w, 0.1f), -0.8f, 0.8f));
        const float h = std::atan2(t.x, -t.z) - std::atan2(ux, w * std::cos(o));
        out.knee = k / kDegree, out.hip = h / kDegree, out.out = (i == 0 ? o : -o) / kDegree;
    }
    void put(Foot& f, P3 at, float yaw) { f.up = false, f.at = at, f.at.z = 0, f.yaw = yaw, f.pitch = 0; }

    bool m_known = false;
    float m_x = 0, m_y = 0, m_yaw = 0, m_vx = 0, m_vy = 0, m_vyaw = 0, m_sway = 0;
    float m_late = 0;  // how far from under him the worse of the two is
    int m_last = 1, m_rest = 0;
    Foot m_foot[2];
};

}  // namespace body
