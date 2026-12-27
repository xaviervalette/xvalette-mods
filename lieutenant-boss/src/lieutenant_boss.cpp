// SPDX-License-Identifier: GPL-3.0-or-later
//
// Lieutenant Boss: Ratchet & Clank (NTSC-U), Drek's lieutenant on Eudora fought instead of met.
//
// The original scene, the infobot it gives and the planet it opens are the game's and are left
// alone. Only when they are over, and he has gone, does the mod bring its own copy of him into the
// round room, with a mind, moves (pose.h) and effects (effects.h) of its own. So nothing here can
// hold the adventure back: the room stays open, and the fight ends when the player leaves it.
//
// The camera is never touched: no shake, no zoom, no turn.
#include <dlfcn.h>

#include <array>
#include <cstdio>
#include <fstream>
#include <memory>

#include "effects.h"
#include "feet.h"
#include "game.h"
#include "pose.h"

namespace {

using namespace effects;
using namespace game;
using body::Pose;

constexpr int kEudora = 4, kLieutenant = 1190, kSaw = 340, kTrooper = 427, kDoorLow = 1531, kDoorHigh = 1532;
constexpr int kInfobot = 750, kNext = 6, kTalk = 1;  // his infobot, the planet it shows, and the scene in which the two talk about it
constexpr int kCrate = 500, kExplosive = 505, kAmmo = 511;
constexpr V kCentre{256.f, 150.5f, 55.2968f};
constexpr float kDoorShut = 55.25f;
constexpr V kDoorstep{247.f, 167.2f, 55.6f};  // before the open door on the ship's side
constexpr int kScene = 0, kCut = 217;            // the scene he comes in, and its frame at the end of Clank's karate, before he is seen again
constexpr float kFloor = kCentre.z;
constexpr float kRoom = 8.6f;       // how far from the centre he goes
constexpr int kSides = 180;
constexpr float kInside = 9.6f;     // the player is in the room
constexpr float kOutside = 17;      // the player has left: past the doors, that are shut in the fight
constexpr float kPost = 7.3f;       // how far from the centre he stands, at the back of the room
constexpr float kAside = 2.1f;      // and how far to each side he goes from there
constexpr float kFar = 14.5f;       // how far his waves go
constexpr int kCalls = 2, kCallsAgain = 1;  // of robots, after the first, under each of his shields
constexpr float kBody = 2.05f;      // from his middle to a wall, his arms and his head with him
constexpr float kShin = 0.55f, kKnee = 0.15f, kThick = 0.6f;  // he falls about his knees: how far they are from his feet, their own height, and that of his middle when he lies
constexpr float kSize = 0.25f;      // his, as in the original
constexpr unsigned kStill = 0;
constexpr float kPi = 3.14159265f;
constexpr int kSpared = 90;         // ticks after a blow in which the player takes no other from him
constexpr int kReload = 14;         // ticks before the same weapon hurts him again
constexpr float kMostDamage = 3;    // of one hit
constexpr float kSecond = 0.66f, kThird = 0.33f;  // of his health: where the phases begin

struct Level {
    float health, warning;      // the warnings' length, against hard's
    int pause, saws, more;  // the robots of his first call, and of the second
    int reward;
};
constexpr Level kLevels[] = {{38, 1.3f, 70, 2, 2, 1500}, {54, 1.f, 46, 3, 3, 3000}, {73, 0.8f, 28, 4, 4, 5000}};
constexpr float kBlow = 2.6f;  // how wide his fists' blow is
constexpr int kAgain = 500;  // the reward of a rematch
constexpr const char* kLevelNames[] = {"easy", "hard", "brutal"};

enum class After { No, Shows, Asked, Talks };  // what follows his end: the movie on the infobot's screen, then the original's talk
enum class Act { Enter, Stalk, Crack, Slam, Leap, Lobs, Punch = 7, Back, Shield, Overheat, Die };

struct Ring {
    V at;
    float radius;
    bool hit;
};
struct Crack {  // runs along the ground, from his foot
    V from;
    float yaw, reach, front;
    bool hit;
};
struct Orb {
    V from, to;
    float t, time;
};
struct Delivery {  // a robot on its way in, in a beam
    int oclass;
    V at;
    int left;
};

struct Fight {
    openrac::Mod* mod = nullptr;
    World world;
    Stage stage{world};
    Robots robots{world, "lieutenant-boss-robot"};
    int calls = 0;                      // of robots, after the first
    bool again = false;                 // his second shield, that ends his second phase
    float called = 0;                   // when
    int bar_back = 0, bar_front = 0;

    // settings
    bool enabled = true, rematch = false;
    int level = 1;
    // the game in progress
    bool beaten = false;   // kept with the save
    bool retry = false;    // the level was made again by his death in the fight
    bool done = false;     // beaten in this visit
    int blows = 1;                      // of this slam
    bool shut = false;                  // by the fight, and not yet open again
    int door = 0, low = -1, high = -1;  // the door on the ship's side, its two halves
    bool ready = false;    // the save is marked: it starts at the doorstep, and he can always be fought
    bool place = false;    // ... and this load has not put the player there yet
    std::uint32_t loads = 0;
    bool learnt = false;
    int waited = 0;        // ticks the player has been in the room before he comes
    int owed = 0, paid = 0;  // bolts

    // the fight
    int slot = -1;
    std::int16_t old_type = 0;
    std::uint32_t old_collision = 0;
    Act act = Act::Enter, last = Act::Enter;
    float t = 0;           // ticks into the act
    int stage_of = 0, count = 0;  // the act's own
    float speed = 1;       // of the act
    V at = kCentre, from, to;
    float yaw = 0, turning = 0, lift = 0, aimed = 0, reach = 0;
    float facing = 0;      // where his feet are turned to, for a blow or a throw
    bool stood = false;    // both are down for it
    float home = 0, post = kPost;       // his place at the back of the room: on which side of the centre, how far
    float aside = 0, pace = 0;          // where he goes to from it, to his left or right; how fast
    bool open = false;                  // he is slow to be on guard again: a blow does more
    int phase = 1;
    float health = 0, shown = 0;  // the bar's second colour follows
    Pose pose, start;
    float age = 0, recoil = 0, struck = 0;  // struck: from which side, to his left
    float quake = 0;       // the floor's answer to his foot, in his knees
    body::Weight weight;
    body::Feet feet;
    float quick = 1;       // how fast his body answers: more for a blow
    bool seen = false;     // the scene he comes in was shown in this visit
    bool cut = false;      // ... and was cut: the fight is next
    bool showing = false;  // it is on now
    int asked = 0, late = 0;  // ticks it was asked for and has not begun; ticks since it was cut
    bool met = false;      // this fight began where the scene was cut
    std::array<float, kSides> room{};
    int pause = 0, hurt = 0, cover = 0, away = 0, ticks = 0;
    int raised = 0;        // the shield, 0 to 20
    V hero, hero_speed;
    std::map<std::uint32_t, int> reload;  // by what hit him
    std::vector<Ring> rings;
    std::vector<Orb> orbs;
    std::vector<Crack> cracks;
    std::vector<Delivery> deliveries;
    int film = 0;          // the tick of the film of his end, 0 without
    bool passed = false;   // the player passes it
    bool gift = false;     // the infobot comes out of the fight: the first time he is beaten
    int bot = -1;          // it, in the film
    std::uint32_t vars = 0;  // its own, while the game shows its movie
    After after = After::No;
    int since = 0;         // ticks of it
    int grounded = 0;      // attacks since he last leapt
    int polls = 0;         // of the pad since the last tick: many as a movie plays, that has no ticks
    bool quiet = false;    // the buttons held as it ended are not the game's until let go
    int won = 0;           // ticks since he died, for the reward's line
};
std::unique_ptr<Fight> g;

const Level& level() { return kLevels[g->level]; }
float warning(float ticks) { return ticks * level().warning * (g->phase == 3 ? 0.86f : 1.f); }
float distance() { return length(flat(g->hero - g->at)); }
float to_hero() { return yaw_of(g->hero - g->at); }
float hero_height() { return g->hero.z - kFloor; }
V hand(bool left) {
    float p[3];
    if (g->mod->moby_joint_position(g->slot, left ? 46 : 61, p)) {
        return {p[0], p[1], p[2]};
    }
    const V side = heading(g->yaw + (left ? 1.2f : -1.2f));
    return g->at + side * 0.8f + V{0, 0, 1.4f + g->lift};
}
// The walls, as the level's own collision has them: how far he goes from the centre on each side. The
// room is round, but its pillars come forward.
void measure_walls() {
    float wall[kSides];
    for (int i = 0; i < kSides; ++i) {
        const V way = heading(static_cast<float>(i) * 2 * kPi / kSides);
        wall[i] = 99;
        for (const float up : {1.f, 2.2f, 3.6f}) {
            const V a = kCentre + V{0, 0, up}, b = a + way * 16.f;
            const float from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z};
            openrac_line_hit hit{};
            if (g->mod->collision_line(from, to, hit, OPENRAC_LINE_LEVEL) && hit.hit != 0) {
                wall[i] = std::min(wall[i], length(flat(V{hit.point[0], hit.point[1], hit.point[2]} - kCentre)));
            }
        }
    }
    for (int i = 0; i < kSides; ++i) {
        float most = kRoom;
        for (int k = -kSides / 8; k <= kSides / 8; ++k) {
            const float d = wall[(i + k + kSides) % kSides], turned = static_cast<float>(k) * 2 * kPi / kSides, aside = d * std::sin(turned);
            if (std::fabs(aside) < kBody) {
                most = std::min(most, d * std::cos(turned) - std::sqrt(kBody * kBody - aside * aside));
            }
        }
        g->room[i] = std::max(most, 4.f);
    }
}
float room_towards(V off) {
    const float at = (yaw_of(off) / (2 * kPi) + 1) * kSides;
    const int i = static_cast<int>(at);
    return g->room[i % kSides] + (g->room[(i + 1) % kSides] - g->room[i % kSides]) * (at - static_cast<float>(i));
}
V in_room(V p, float most = 0) {  // most: a circle; without it, as far as the walls let him
    const V off = flat(p - kCentre);
    const float d = length(off);
    if (most <= 0) {
        most = d > 0.1f ? room_towards(off) : kRoom;
    }
    const V in = d > most ? off * (most / d) : off;
    return {kCentre.x + in.x, kCentre.y + in.y, kFloor};
}
// All of him, no faster than `most` in a tick: he gets going, and slows down before he is there.
void turn(float to, float most) {
    const float left = wrapped(to - g->yaw), want = std::clamp(left * 0.16f, -most, most);
    g->turning += (want - g->turning) * 0.2f;
    g->turning = g->feet.allowed(g->turning);
    g->yaw = wrapped(g->yaw + g->turning);
}
// His place at the back of the room, seen from the player: about `side` of the centre, where the walls leave
// him the most to go to his left and his right.
void find_post(float side) {
    float best = -99;
    for (int i = -8; i <= 8; ++i) {
        const float at = side + static_cast<float>(i) * 0.06f;
        float room = kPost;
        for (int k = -4; k <= 4; ++k) {
            room = std::min(room, room_towards(heading(at + static_cast<float>(k) * 0.25f * kAside / kPost)));
        }
        if (const float good = room - 0.06f * std::fabs(static_cast<float>(i)); good > best) {
            best = good, g->home = wrapped(at), g->post = room;
        }
    }
}
V post(float aside) { return in_room(kCentre + heading(g->home - aside / g->post) * g->post); }  // to his left, as he faces the room

void hurt_hero(V push) {
    if (g->hurt > 0 || g->act == Act::Die) {
        return;
    }
    g->hurt = kSpared;
    g->world.hit(g->world.hero_slot(), 1, g->hero + V{0, 0, 0.5f}, push);
}
bool strikes(V where, float radius, float height) {
    const V off = flat(g->hero - where);
    if (length(off) > radius || hero_height() > height) {
        return false;
    }
    const V push = unit(off);
    hurt_hero({push.x * 0.17f, push.y * 0.17f, 0});
    return true;
}
void break_crates(V where, float radius) {
    for (const auto& it : g->mod->moby_list()) {
        if ((it.oclass == kCrate || it.oclass == kExplosive || it.oclass == kAmmo) && !(it.flags & OPENRAC_MOBY_DEAD) && std::hypot(it.position[0] - where.x, it.position[1] - where.y) < radius
            && std::fabs(it.position[2] - kFloor) < 3) {
            g->world.hit(it.slot, 1, {it.position[0], it.position[1], it.position[2]}, {0, 0, 0.1f});
        }
    }
}
void impact(V where, float radius, bool wave) {
    g->stage.play(kSlam);
    g->stage.flash(where + V{0, 0, 0.3f}, radius, 12, kOrange);
    g->stage.burst(where, 16, 0.16f, 0.17f, kOrange, 0.9f);
    for (int i = 0; i < 10; ++i) {
        const V way = heading(static_cast<float>(i) * 0.628f);
        g->stage.spark(where + way * 0.7f + V{0, 0, 0.25f}, way * 0.07f + V{0, 0, 0.008f}, 0.8f, 40, kSmoke, 0, false);
    }
    strikes(where, radius, 0.9f);
    break_crates(where, radius);
    if (wave) {
        g->stage.play(kWaveSound);
        g->rings.push_back({where, radius * 0.5f, g->hurt == kSpared});
    }
}

void begin(Act act, float speed = 1) {
    g->last = g->act != Act::Stalk && g->act != Act::Back ? g->act : g->last;
    g->act = act, g->t = 0, g->stage_of = 0, g->count = 0, g->speed = speed, g->start = g->pose, g->stood = false;
}
// Both feet stay down for a blow: he turns no more than his hips can.
void planted_turn(float hips = 0.25f) {
    g->feet.planted = true;
    turn(wrapped(g->facing + std::clamp(wrapped(to_hero() - g->facing), -hips, hips)), 0.05f);
}
// Before a blow: to the player on free feet, until `most`, then he stands, and turns with his hips up to `aimed`.
void stand(float most, float aimed, float hips = 0.25f) {
    if (!g->stood) {
        const float off = std::fabs(wrapped(to_hero() - g->yaw));
        const bool turns = g->t < most && off > (g->t > 1 ? 0.12f : 0.3f);
        if (g->t < aimed && (turns || !g->feet.still())) {
            turn(turns ? to_hero() : g->yaw, 0.08f);
            return;
        }
        g->stood = true, g->facing = g->yaw;
    }
    g->feet.planted = true;
    if (g->t < aimed) {
        planted_turn(hips);
    }
}
void stalk(float pauses = 1) {
    begin(Act::Stalk);
    g->pause = static_cast<int>(static_cast<float>(level().pause) * pauses * (g->phase == 3 ? 0.7f : 1.f)) + 12;
}
// ---- him, in and out of the level --------------------------------------------------------------

std::uint32_t class_of(int slot) { return g->world.read<std::uint32_t>(g->world.moby(slot) + kClass); }

void remove_boss() {
    if (g->slot >= 0 && g->world.alive(g->slot, kLieutenant)) {
        const auto k = class_of(g->slot);
        g->world.write(k + kClassType, g->old_type), g->world.write(k + kClassCollision, g->old_collision);
        g->mod->moby_kill(g->slot);
    }
    g->slot = -1;
}
void end_film();
void end_fight() {
    if (g->act == Act::Enter) {
        g->mod->api().hud_hide(g->mod->handle(), 0);
    }
    remove_boss();
    g->robots.dismiss();
    g->rings.clear(), g->orbs.clear(), g->cracks.clear(), g->deliveries.clear();
    g->raised = 0, g->waited = 0, g->away = 0;
}
// Where the camera looks, flat. It is not turned towards him: he is put where it looks.
V ahead() {
    float eye[3];
    const V at = g->mod->camera_position(eye) ? flat(g->hero - V{eye[0], eye[1], eye[2]}) : V{};
    return length(at) > 0.5f ? unit(at) : V{0, 1, 0};
}
void face_to_face() {
    const V to = ahead();
    g->mod->hero_place({kCentre.x, kCentre.y, kCentre.z + 0.05f}, yaw_of(to));
    g->hero = kCentre, g->aimed = yaw_of(to);
}

bool start_fight(bool met = false) {  // met: where and as the scene left them, face to face
    // Solid as one of the level's robots: his class has no collision, as nobody was to touch him.
    std::uint32_t collision = 0;
    for (const auto& it : g->mod->moby_list()) {
        if (it.oclass == kTrooper && collision == 0) {
            collision = g->world.read<std::uint32_t>(class_of(it.slot) + kClassCollision);
        }
    }
    if (collision == 0) {
        return false;
    }
    measure_walls();
    if (met) {
        face_to_face();
    }
    g->door = 29;  // the doors, at once
    find_post(met ? g->aimed : yaw_of(length(flat(kCentre - g->hero)) > 1 ? flat(kCentre - g->hero) : ahead()));
    const V land = post(0);
    g->slot = g->world.spawn(kLieutenant, land + V{0, 0, met ? 0.f : 14.f}, yaw_of(g->hero - land));
    if (g->slot < 0) {
        return false;
    }
    const auto k = class_of(g->slot), moby = g->world.moby(g->slot);
    g->old_type = g->world.read<std::int16_t>(k + kClassType), g->old_collision = g->world.read<std::uint32_t>(k + kClassCollision);
    g->world.write<std::int16_t>(k + kClassType, 5);  // a robot, to the weapons that seek one
    g->world.write(k + kClassCollision, collision), g->world.write(moby + kCollision, collision);
    g->mod->moby_drive(g->slot);
    g->at = land, g->yaw = yaw_of(g->hero - land), g->lift = met ? 0.f : 14.f, g->phase = 1, g->pose = met ? body::grab() : body::crouched();
    g->start = g->pose, g->weight.set(g->pose), g->feet.forget(), g->met = met, g->quick = 1, g->turning = g->aside = g->pace = g->quake = 0;
    g->health = g->shown = level().health;
    g->ticks = g->hurt = g->away = g->raised = 0, g->recoil = 0;
    g->reload.clear(), g->last = Act::Enter, g->grounded = 0;
    begin(Act::Enter);
    return true;
}

// ---- the attacks -------------------------------------------------------------------------------

void warn(V marker, float radius, float k) {  // k: 0 to 1, how near the blow is
    const float beat = 0.55f + 0.45f * std::sin(g->age * (0.25f + 0.5f * k));
    const V low = marker + V{0, 0, 0.06f};
    g->stage.ground(kMarker, low, radius, faded(kRed, 0.45f + 0.55f * k * beat), g->age * 0.02f);
    g->stage.ground(kGlow, low + V{0, 0, 0.01f}, radius * k, faded(kRed, 0.55f));
}
void charged_fists(float k) {
    for (const bool left : {true, false}) {
        g->stage.glow(hand(left), 0.35f + 0.5f * k, faded(kOrange, 0.35f + 0.5f * k));
        if (g->ticks % 4 == 0) {
            g->stage.spark(hand(left) + V{random(-.4f, .4f), random(-.4f, .4f), random(-.3f, .4f)}, {0, 0, 0.012f}, 0.12f, 18, kGold, 0);
        }
    }
}

void choose() {
    const float d = distance();
    struct Choice {
        Act act;
        float weight;
    };
    std::vector<Choice> all;
    if (d < 2.9f) {
        all = {{Act::Punch, 4}, {Act::Slam, 3}};
    } else {
        all = {{Act::Lobs, 3.5f}, {Act::Crack, 3}};
        if (d < kFar - 2) {
            all.push_back({Act::Slam, 4});
        }
        if (g->phase >= 2 && d > 3.5f && g->grounded >= 4) {  // his place is at the back: he leaves it now and then only
            all.push_back({Act::Leap, 1.5f});
        }
    }
    ++g->grounded;
    float sum = 0;
    for (auto& c : all) {
        c.weight *= c.act == g->last ? 0.25f : 1.f;
        sum += c.weight;
    }
    float pick = random(0, sum);
    Act act = all.back().act;
    for (const auto& c : all) {
        if ((pick -= c.weight) <= 0) {
            act = c.act;
            break;
        }
    }
    if (act == Act::Leap) {
        g->grounded = 0;
    }
    begin(act);
}

// Towards `target`, his feet under him: he goes on while one is in the air, and hardly between two steps.
void walk_to(V target, float speed) {
    const V way = flat(target - g->at);
    const float d = length(way), k = g->feet.step();
    const float want = speed * std::min(d / 0.5f, 1.f) * (0.55f + 0.75f * std::sin(kPi * k));
    g->pace += (want - g->pace) * 0.16f;
    if (d > 0.02f) {
        g->at = in_room(g->at + unit(way) * std::min(g->pace, d));
    }
}

void do_enter() {
    if (g->met) {  // as the scene left him, his hands open; then what he wanted to say
        g->pose = body::sample(body::grab(), {{24, body::grab()}, {58, body::guard(g->age)}, {90, body::roar(g->t)}, {160, body::roar(g->t)}, {200, body::guard(g->age)}}, g->t);
        if (g->t <= 14) {  // the game's camera, or a mod's, takes its place again after the scene
            if (std::fabs(wrapped(yaw_of(ahead()) - g->aimed)) > 0.15f) {
                face_to_face();
            }
            find_post(g->aimed);
            g->at = post(0), g->yaw = to_hero(), g->turning = 0, g->feet.forget();
        }
        turn(to_hero(), 0.05f);
        if (g->t == 1 || g->t == 188) {  // the infobot is not to be spoken of yet
            g->mod->api().hud_hide(g->mod->handle(), g->t == 1 ? 1 : 0);
        }
        if (g->t == 74) {
            g->stage.play(kRoar);
        }
        if (g->t >= 200) {
            stalk(0.3f);
        }
        return;
    }
    const float fall = 46, warn_for = 50;
    if (g->t <= warn_for + fall) {
        warn(g->at, 2.6f, std::min(g->t / (warn_for + fall), 1.f));
    }
    if (g->t == 1) {
        g->stage.play(kWarn);
    }
    const float k = std::clamp((g->t - warn_for) / fall, 0.f, 1.f);
    g->lift = 14 * (1 - k * k);
    if (g->t == warn_for + fall) {
        impact(g->at, 2.6f, false);
        g->start = body::crouched();
    }
    const float since = g->t - warn_for - fall;
    if (since < 0) {
        g->pose = body::crouched();
        return;
    }
    g->pose = body::sample(g->start, {{26, body::crouched()}, {58, body::guard(g->age)}, {74, body::roar(g->t)}, {150, body::roar(g->t)}, {176, body::guard(g->age)}}, since);
    if (since == 70) {
        g->stage.play(kRoar);
    }
    if (since > 26) {
        turn(to_hero(), 0.05f);
    }
    if (since >= 176) {
        stalk(0.4f);
    }
}

// Between two attacks: at his post, some steps to a side, to be before the player.
void do_stalk() {
    if (g->t <= 1) {
        const V across = heading(g->home - kPi / 2);
        const float hero = (g->hero.x - kCentre.x) * across.x + (g->hero.y - kCentre.y) * across.y;
        const float to = std::clamp(hero * 0.4f + random(-0.9f, 0.9f), -kAside, kAside);
        g->aside = std::fabs(to - g->aside) > 0.5f || random(0, 1) < 0.4f ? to : std::clamp(to > 0 ? to - 1.2f : to + 1.2f, -kAside, kAside);
        g->pace = 0;
    }
    turn(to_hero(), 0.045f);
    const V to = post(g->aside);
    const float left = length(flat(to - g->at));
    if (left > 3.2f) {
        begin(Act::Back);
        return;
    }
    walk_to(to, g->phase == 3 ? 0.044f : g->phase == 2 ? 0.038f : 0.033f);
    if (g->ticks % 10 == 0) {
        break_crates(g->at, 1.1f);
    }
    g->pose = body::mix(g->start, body::guard(g->age), body::eased(body::kSmooth, g->t / 34));
    const bool faces = std::fabs(wrapped(to_hero() - g->yaw)) < 0.4f, there = left < 0.3f || g->t > static_cast<float>(g->pause) + 50;
    if (((g->t >= static_cast<float>(g->pause) && there) || (distance() < 2.f && g->t > 24)) && faces) {
        choose();
    }
}

// A jump back to his post, when an attack has taken him from it.
void do_back() {
    const float low = 26, flight = 46;
    if (g->t < low) {
        g->from = g->at, g->to = post(g->aside = 0);
        g->pose = body::sample(g->start, {{low, body::crouched()}}, g->t);
        turn(yaw_of(flat(kCentre - g->to)), 0.03f);
        return;
    }
    const float k = std::min((g->t - low) / flight, 1.f);
    if (g->stage_of == 0) {
        if (g->t < low + 1) {
            g->stage.play(kSwing, 0.8f, 0.7f);
        }
        const V now = g->from + (g->to - g->from) * k;
        g->at = {now.x, now.y, kFloor}, g->lift = 2.6f * 4 * k * (1 - k);
        turn(to_hero(), 0.05f);
        warn(g->to, 1.7f, k);
        Pose up = body::crouched();
        up.lean = 10, up.leg_left = {60, 90, 14, 10}, up.leg_right = {30, 70, 26, 10};
        g->pose = body::sample(body::crouched(), {{10, up}, {flight - 10, up}, {flight, body::crouched()}}, g->t - low);
        g->quick = 1.4f;
        if (k >= 1) {
            g->lift = 0, g->stage_of = 1, g->quake = 1;
            g->stage.play(kSlam, 0.6f, 1.1f);
            for (int i = 0; i < 12; ++i) {
                const V way = heading(static_cast<float>(i) * 0.5236f);
                g->stage.spark(g->at + way * 0.8f + V{0, 0, 0.2f}, way * 0.05f + V{0, 0, 0.01f}, 0.8f, 36, kSmoke, 0, false);
            }
            strikes(g->at, 1.7f, 0.9f), break_crates(g->at, 1.7f);
        }
        return;
    }
    g->pose = body::mix(body::crouched(), body::guard(g->age), body::eased(body::kSmooth, (g->t - low - flight - 8) / 26));
    if (g->t >= low + flight + 30) {
        stalk(0.4f);
    }
}

// His foot into the ground: it opens before him in a line, or in three. One steps aside.
void do_crack() {
    const float w = g->count > 0 ? std::max(warning(58), 46.f) : warning(74), strike = 8;
    const float set = w * 0.52f;  // from then on the line no longer follows the player, and lights up to say so
    const bool fan = g->phase == 3;
    const float turned[] = {0, 0.42f, -0.42f};
    const V foot = g->at + heading(g->yaw) * 0.9f;
    if (g->t < w) {
        if (g->t == 1 && g->count == 0) {
            g->stage.play(kCharge, 0.8f, 1.1f);
            g->blows = g->phase == 1 ? 1 : 2;
        }
        stand(w * 0.3f, set, 0.5f);
        for (int i = 0; i < (fan ? 3 : 1); ++i) {
            g->stage.lane(foot + V{0, 0, 0.07f}, g->yaw + turned[i], kFar, 0.95f, g->t < set ? faded(kRed, 0.16f + 0.24f * g->t / set) : faded(g->t < set + 5 ? kOrange : kRed, 0.7f + 0.2f * (g->t - set) / (w - set)));
        }
    }
    g->pose = body::sample(g->start, {{w * 0.62f, body::foot_up()}, {w, body::foot_up()}, {w + strike, body::foot_down(), body::kStrike}, {w + strike + 400, body::foot_down(g->age)}}, g->t);
    if (g->t > w * 0.62f && g->t < w) {
        g->pose.leg_right.hip += 10 * std::sin(kPi * (g->t / w - 0.62f) / 0.38f), g->pose.lean -= 5 * (g->t / w - 0.62f) / 0.38f;  // higher still, before it comes down
    }
    g->quick = g->t >= w && g->t < w + strike + 6 ? 2.f : 1.f;
    g->feet.planted = g->feet.planted || g->t >= w;
    if (g->t >= w + strike && g->stage_of == 0) {
        g->stage_of = 1, g->quake = 1;
        g->stage.play(kSlam), g->stage.play(kCrash, 0.6f, 0.8f);
        g->stage.flash(foot + V{0, 0, 0.3f}, 1.8f, 10, kOrange);
        strikes(foot, 1.5f, 0.9f), break_crates(foot, 1.5f);
        for (int i = 0; i < (fan ? 3 : 1); ++i) {
            g->cracks.push_back({foot, g->yaw + turned[i], kFar, 0.6f, g->hurt == kSpared});
        }
    }
    if (g->stage_of == 1) {
        const float end = w + strike + (g->count + 1 < g->blows ? 26.f : 70.f);
        if (g->t >= end) {
            if (g->count + 1 < g->blows) {
                const int n = g->count + 1;
                begin(Act::Crack);
                g->count = n;
            } else {
                stalk();
            }
        } else if (g->count + 1 >= g->blows) {
            g->open = true;
            if (g->t > end - 34) {
                g->feet.planted = false;  // the foot he stamped with goes back beside the other
                g->pose = body::mix(body::foot_down(g->age), body::guard(g->age), body::eased(body::kSmooth, (g->t - end + 34) / 34));
            }
        }
    }
}

// Both fists into the ground; a wave goes out from them, to be jumped.
void do_slam() {
    const bool more = g->count > 0;
    const float w = more ? std::max(warning(54), 44.f) : warning(74), strike = 9;
    const V blow = g->at + heading(g->yaw) * 1.5f;
    if (g->t < w) {
        if (g->t == 1 && !more) {
            g->stage.play(kWarn, 0.8f);
            g->blows = std::min(g->phase, 2) + (random(0, 1) < (g->phase == 1 ? 0.6f : 0.5f) ? 1 : 0);
        }
        stand(w * 0.4f, w * 0.7f);
        warn(g->at + heading(g->yaw) * 1.5f, kBlow, g->t / w), charged_fists(g->t / w);
    } else if (g->t < w + strike) {
        warn(blow, kBlow, 1);
    }
    g->pose = body::sample(g->start, {{w * 0.3f, more ? body::overhead(10) : body::gathered()}, {w * 0.78f, body::overhead(18)}, {w, body::overhead(28)}, {w + strike, body::slammed(), body::kStrike}, {w + strike + 400, body::slammed(g->age)}}, g->t);
    g->quick = g->t >= w && g->t < w + strike + 6 ? 2.f : 1.f;
    g->feet.planted = g->feet.planted || g->t >= w;
    if (g->t >= w + strike && g->stage_of == 0) {
        g->stage_of = 1;
        impact(blow, kBlow, true);
    }
    if (g->stage_of == 1) {
        g->open = g->count + 1 >= g->blows;
        if (g->count + 1 < g->blows && g->t >= w + strike + 18) {
            const int n = g->count + 1;
            begin(Act::Slam);
            g->count = n;
        } else if (const float end = w + strike + (g->blows > 1 ? 104.f : 84.f); g->t >= end) {
            stalk();
        } else if (g->t > end - 36) {  // up again
            g->pose = body::mix(body::slammed(g->age), body::guard(g->age), body::eased(body::kSmooth, (g->t - end + 36) / 36));
        }
    }
}

// Up, and down where the player was.
void do_leap() {
    const float w = warning(56), flight = 56;
    if (g->t < w) {
        turn(to_hero(), 0.1f);
        g->pose = body::sample(g->start, {{w, body::crouched()}}, g->t);
        // Just short of the player: on the far side he would stand before the camera, and hide it all.
        const V way = flat(g->hero - g->at);
        g->from = g->at, g->to = in_room(g->at + unit(way) * std::max(length(way) - 1.5f, 0.f));
        g->stage.ground(kMarker, g->to + V{0, 0, 0.06f}, kBlow * (1.6f - 0.6f * g->t / w), faded(kRed, 0.4f));
        if (g->t == 1) {
            g->stage.play(kWarn, 0.8f, 1.15f);
        }
        return;
    }
    const float k = std::min((g->t - w) / flight, 1.f);
    if (g->stage_of == 0) {
        if (g->t < w + 1) {
            g->stage.play(kSwing, 1, 0.6f);
            g->stage.burst(g->at, 8, 0.08f, 0.14f, kOrange);
        }
        const V now = g->from + (g->to - g->from) * k;
        g->at = {now.x, now.y, kFloor}, g->lift = 4.6f * 4 * k * (1 - k);
        warn(g->to, kBlow, 0.3f + 0.7f * k), charged_fists(k);
        const Pose up = body::in_the_air();
        g->pose = body::sample(body::crouched(), {{12, up}, {flight - 9, up}, {flight, body::slammed(), body::kStrike}}, g->t - w);
        g->quick = k > 0.8f ? 2.f : 1.3f;
        if (k >= 1) {
            g->lift = 0, g->stage_of = 1;
            impact(g->at, kBlow, true);
        }
        return;
    }
    const float up_at = w + flight + 48;
    g->open = true, g->feet.planted = g->t < up_at;
    g->pose = body::mix(body::slammed(g->age), body::guard(g->age), body::eased(body::kSmooth, (g->t - up_at) / 36));
    if (g->t >= w + flight + 80) {
        length(flat(post(0) - g->at)) > 1.2f ? begin(Act::Back) : stalk();
    }
}

void throw_orb(V target) {
    g->orbs.push_back({hand(g->count % 2 == 0), {target.x, target.y, kFloor}, 0, 56});
    g->stage.play(kLob);
}
V aimed_orb() {
    const float ahead = g->count % 3 == 0 ? 0.f : 26.f;  // one where he is, the others where he goes
    return in_room(g->hero + flat(g->hero_speed) * ahead + V{random(-.5f, .5f), random(-.5f, .5f), 0}, 10);
}
// The orb grows between his hands, then in the one that throws it.
void hold_orb(bool left, float k) {
    const V one = hand(left) + V{0, 0, 0.3f}, both = (hand(true) + hand(false)) * 0.5f + V{0, 0, 0.12f};
    const V at = both + (one - both) * body::eased(body::kSmooth, (k - 0.3f) / 0.25f);
    const float size = body::eased(body::kSmooth, k / 0.6f);
    g->stage.ball(kOrb, at, V{1, 1, 1} * (0.3f * size), kBlue), g->stage.glow(at, 0.9f * size, kBlue);
}
// Orbs in the air, each with its place on the ground.
void do_lobs() {
    const int many = 3 + g->phase;
    const float w = g->count == 0 ? warning(56) : std::max(warning(38), 32.f);
    const bool left = g->count % 2 == 0;
    if (g->stage_of == 0) {  // to the player first, should he be too far round
        const float off = std::fabs(wrapped(to_hero() - g->yaw));
        const bool turns = g->t < 36 && off > (g->t > 1 ? 0.2f : g->count == 0 ? 0.35f : 0.75f);
        if ((turns || !g->feet.still()) && g->t < 90) {
            turn(turns ? to_hero() : g->yaw, 0.08f);
            g->pose = body::sample(g->start, {{18, body::guard(g->age)}}, g->t);
            return;
        }
        g->stage_of = 1, g->t = 0, g->start = g->pose, g->facing = g->yaw;
    }
    planted_turn();
    if (g->t < w) {
        hold_orb(left, g->t / w);
    }
    g->pose = body::throw_at(g->start, left, w, g->t);
    g->quick = g->t >= w - 6 && g->t < w + 10 ? 1.8f : 1.15f;
    if (g->t >= w && g->stage_of == 1) {
        g->stage_of = 2;
        throw_orb(aimed_orb());
        g->stage.play(kSwing, 0.35f, 1.25f);
    }
    if (g->t >= w + body::kFollows - 4) {
        if (g->count + 1 < many) {
            g->t = 0, g->stage_of = 0, ++g->count, g->start = g->pose;
        } else {
            stalk(0.8f);
        }
    }
}

// A hook at who stands against him.
void do_punch() {
    const float w = std::max(warning(62), 48.f), strike = 8;
    stand(w * 0.4f, w * 0.7f, 0.35f);
    if (g->t == 1) {
        g->stage.play(kWarn, 0.5f, 1.4f);
    }
    if (g->t < w) {
        g->stage.glow(hand(false), 0.4f + 0.6f * g->t / w, faded(kRed, 0.8f));
        warn(g->at + heading(g->yaw) * 1.7f, 1.6f, g->t / w);
    }
    g->pose = body::sample(g->start, {{w, body::drawn_back()}, {w + strike, body::hooked(), body::kStrike}, {w + strike + 10, body::hooked_through(), body::kSettle}, {w + strike + 24, body::hooked_through()}, {w + strike + 62, body::guard(g->age)}}, g->t);
    g->quick = g->t >= w && g->t < w + strike + 6 ? 2.f : 1.f;
    if (g->t >= w + 2 && g->stage_of == 0) {
        g->stage_of = 1;
        g->stage.play(kSwing);
    }
    if (g->t >= w + strike - 2 && g->t < w + strike + 3 && std::fabs(wrapped(to_hero() - g->yaw)) < 1.f) {
        strikes(g->at, 2.5f, 1.f);
    }
    if (g->t >= w + strike + 62) {
        stalk(0.6f);
    }
}

void beam_in(int oclass, V at, int in) { g->deliveries.push_back({oclass, at, in}); }
// Where a robot comes in: on his sides, away from the player, from him, and from the others.
V beside_him(int n) {
    V best = kCentre;
    float most = -99;
    for (int i = 0; i < 24; ++i) {
        const V way = heading(static_cast<float>(i) * kPi / 12), at = kCentre + way * std::min(6.4f, room_towards(way) + 0.8f);
        float good = std::min(length(flat(at - g->hero)), 6.f) + 0.5f * std::min(length(flat(at - g->at)), 4.f) - 0.25f * length(flat(at - g->at));
        for (const auto& d : g->deliveries) {
            good -= 4 * std::max(2.4f - length(flat(at - d.at)), 0.f);
        }
        if (n % 2 == (i < 12 ? 0 : 1)) {  // one from each side in turn
            good += 0.6f;
        }
        if (good > most) {
            most = good, best = at;
        }
    }
    return {best.x, best.y, kFloor};
}

// Phase 2: behind a shield at his post, until his robots are dead.
void do_shield() {
    const float call = 150;
    if (g->t < call) {
        if (g->t == 54) {
            g->stage.play(kRoar);
        }
        if (g->t <= 1) {
            g->to = length(flat(post(0) - g->from)) > kAside + 0.4f ? post(g->aside = 0) : g->from;  // he was off his post
        }
        if (const float far = length(flat(g->to - g->from)); g->t < 34 && far > 0.1f) {
            const V way = flat(g->to - g->from) * body::eased(body::kSmooth, g->t / 33);
            g->at = in_room(g->from + way), g->lift = std::sin(kPi * std::min(g->t / 33, 1.f)) * 1.8f;
        } else {
            g->lift = 0;
        }
        turn(to_hero(), 0.06f);
        g->pose = body::sample(g->start, {{16, body::crouched()}, {34, body::crouched()}, {70, body::roar(g->t)}, {call, body::roar(g->t)}}, g->t);
        if (g->t == 80) {
            // The first come together, from the far side.
            const int all = level().saws + (g->again ? 1 : 0);
            for (int i = 0; i < all; ++i) {
                beam_in(kSaw, beside_him(i), 40 + i * 14);
            }
            g->calls = 0, g->called = g->t;
        }
        g->count = 0, g->reach = 0;
        return;
    }
    // The orbs go on, slower than in the open.
    const float every = (g->again ? 128 : 170) * level().warning, w = 52;
    ++g->reach;
    const float since = std::fmod(g->reach, every);
    const bool left = g->count % 2 == 0;
    if (since < 1) {
        g->start = g->pose, g->facing = g->yaw;
    }
    if (since < w + body::kFollows) {
        planted_turn();
    } else {
        turn(since < every - (g->again ? 26 : 40) ? to_hero() : g->yaw, 0.06f);  // both feet are down again for the next
    }
    if (since < w) {
        hold_orb(left, since / w);
        g->pose = body::throw_at(g->start, left, w, since);
    } else if (since < w + body::kFollows) {
        if (since < w + 1) {
            throw_orb(aimed_orb()), ++g->count;
        }
        g->pose = body::throw_at(g->start, since < w + 1 ? left : !left, w, since), g->quick = 1.7f;
    } else {
        g->pose = body::mix(g->pose, body::guard(g->age), 0.06f);
    }
    // Then more, one robot after the other, from the sides: when one is left, or they last.
    const int calls = g->again ? kCallsAgain : kCalls;
    const bool alone = g->robots.count() <= 1 && g->deliveries.empty();
    if (g->calls < calls && (alone || g->t > g->called + 1500)) {
        ++g->calls, g->called = g->t;
        g->stage.play(kRoar, 0.7f);
        for (int i = 0; i < level().more; ++i) {
            beam_in(kSaw, beside_him(i), 60 + i * (g->again ? 45 : 90));
        }
    }
    // Never without an end, should one of them be out of reach.
    if (g->calls == calls && ((g->robots.count() == 0 && g->deliveries.empty()) || g->t > g->called + 2400)) {
        g->stage.play(kBreak);
        g->stage.flash(g->at + V{0, 0, 1.3f}, 3.4f, 16, kBlue), g->stage.burst(g->at + V{0, 0, 1.3f}, 26, 0.17f, 0.17f, kBlue, 0.8f);
        g->raised = 0, g->recoil = 0.8f;
        if (g->again) {  // it was the last he had: it takes him with it
            ++g->phase;
            begin(Act::Overheat);
        } else {
            stalk(0.7f);
        }
    }
}

// Phase 3: something in him has given way.
void do_overheat() {
    if (g->t == 1) {
        g->stage.play(kBoom), g->stage.blast(g->at + V{0, 0, 1.6f}, 1.2f);
    }
    if (g->t == 104) {
        g->stage.play(kRoar, 1, 0.85f);
    }
    turn(to_hero(), 0.05f);
    g->pose = body::sample(g->start, {{34, body::kneeling(g->age)}, {84, body::kneeling(g->age)}, {124, body::roar(g->t)}, {200, body::roar(g->t)}, {236, body::guard(g->age)}}, g->t);
    if (g->t >= 236) {
        stalk(0.1f);
    }
}

void pay_bolts() {
    if (g->paid < g->owed) {
        const int n = std::min(std::max(g->owed / 110, 1), g->owed - g->paid);
        g->mod->bolts(n), g->paid += n;
    }
}
void smoke(V at, float speed, float size, int life) {
    const float grey = random(0.09f, 0.2f);
    g->stage.spark(at, {random(-speed, speed) * 0.5f, random(-speed, speed) * 0.5f, random(0.2f, 1) * speed}, size * random(0.8f, 1.2f), life, {grey, grey, grey * 1.1f, 0.5f}, 0, false);
}
void play_movie();
void fall_apart(V chest) {
    if (g->film == 0) {
        g->stage.play(kFinal);
        for (int i = 0; i < 22; ++i) {
            const V way = heading(random(0, 6.283f)) * random(0.2f, 1.8f);
            smoke(chest + way + V{0, 0, random(-.3f, .8f)}, 0.03f, 1.2f, static_cast<int>(random(50, 85)));
        }
    }
    if (g->gift) {  // he lies there until the last of it
        g->robots.dismiss(), g->rings.clear(), g->orbs.clear(), g->cracks.clear(), g->deliveries.clear();
        g->after = After::Shows, g->since = 0, g->cover = 16;
        end_film(), play_movie();
    } else {
        end_fight();
    }
    g->owed += g->beaten ? kAgain : level().reward;
    g->beaten = g->done = true, g->won = 1;
    const std::uint8_t kept[] = {1, 1, static_cast<std::uint8_t>(g->ready)};
    g->mod->save_data_set(kept, sizeof kept);
}
int g_stance = 1;  // the player's animation in the film: he stands
#include "film.inc"

void do_die() {
    g->raised = 0;
    if (g->after != After::No) {
        g->pose = body::fallen();
        return;
    }
    if (g->t >= kLead && g->t < kLead + kAsk && g->film == 0) {
        if (g->t == kLead) {
            g->mod->api().camera_script_play(g->mod->handle(), 0);
        }
        g->cover = 14;
        if (!begin_film() && g->t == kLead + kAsk - 1) {  // the camera is not to be had: he dies as before
            g->mod->warn("no camera for the film of his end");
            g->mod->api().camera_script_play(g->mod->handle(), OPENRAC_CAMERA_SCRIPT_CUT);
        }
    }
    const V chest = g->at + (g->t < 240 ? V{0, 0, 1.5f} : heading(g->yaw) * 1.7f + V{0, 0, 0.6f});
    if (g->t == 1) {
        g->robots.dismiss(), g->rings.clear(), g->orbs.clear(), g->cracks.clear(), g->deliveries.clear();
    }
    if (g->film > 0) {
        if (film_boss()) {
            fall_apart(g->at + heading(g->yaw) * 1.7f + V{0, 0, 0.6f});
        }
        return;
    }
    // He staggers on some steps, stops, goes down on his knees, sways, and falls on his belly.
    const float stop = 104, drop = 118, knees = 150, sway = 214, down = 262;
    const V in = flat(kCentre - g->at);
    if (g->t < stop) {
        const float pace = 0.024f * std::min({g->t / 20, (stop - g->t) / 24, 1.f});
        if (length(in) > 1) {
            turn(yaw_of(in), 0.03f);  // the room is before him, to fall in
        }
        g->at = in_room(g->at + heading(g->yaw) * pace);
        g->pose = body::mix(g->start, body::dizzy(g->age), body::eased(body::kSmooth, g->t / 24));
        g->start = g->t < 24 ? g->start : g->pose;
    } else {
        g->pose = body::sample(g->start, {{drop - stop, body::dizzy(stop)}, {knees - stop, body::on_his_knees(g->age), body::kStrike}, {sway - stop, body::on_his_knees(g->age)}, {down - stop, body::fallen(), body::kStrike}}, g->t - stop);
    }
    if (g->t == knees || g->t == down) {
        break_crates(g->at, 1.7f);
        g->stage.play(kSlam, g->t == down ? 1.f : 0.7f, g->t == down ? 0.8f : 1.f);
        for (int i = 0; i < 14; ++i) {
            const V way = heading(static_cast<float>(i) * 0.4488f);
            g->stage.spark(g->at + heading(g->yaw) * (g->t == down ? 2.f : 0.9f) + way * 1.1f + V{0, 0, 0.15f}, way * 0.035f + V{0, 0, 0.012f}, 0.9f, 46, kSmoke, 0, false);
        }
    }
    if (static_cast<int>(g->t) % 23 == 5 && g->t < sway) {
        g->stage.blast(chest + V{random(-.7f, .7f), random(-.7f, .7f), random(-.9f, .9f)}, random(0.5f, 0.9f));
        g->stage.play(kBoom, 0.7f, random(0.85f, 1.2f));
    }
    if (g->t < 366) {
        return;
    }
    fall_apart(chest);
}

// ---- what goes on beside him ---------------------------------------------------------------------

void do_rings() {
    for (auto& r : g->rings) {
        r.radius += 0.145f;
        const float k = std::clamp((kFar - r.radius) / 4, 0.f, 1.f);
        g->stage.ring(r.at + V{0, 0, 0.02f}, r.radius, 0.85f, faded(g->won ? kGold : kOrange, k));
        g->stage.ring(r.at + V{0, 0, 0.02f}, r.radius * 0.96f, 0.4f, faded(kRed, k * 0.7f));
        const float off = length(flat(g->hero - r.at)) - r.radius;
        if (!r.hit && k > 0.15f && std::fabs(off) < 0.35f && hero_height() < 0.3f) {
            r.hit = true;
            const V push = unit(flat(g->hero - r.at));
            hurt_hero({push.x * 0.14f, push.y * 0.14f, 0});
        }
    }
    g->rings.erase(std::remove_if(g->rings.begin(), g->rings.end(), [](const Ring& r) { return r.radius > kFar; }), g->rings.end());
}
void do_cracks() {
    for (auto& c : g->cracks) {
        const V way = heading(c.yaw);
        const float before = c.front;
        c.front += 0.36f;
        const V at = c.from + way * c.front;
        const float k = std::clamp((c.reach - c.front) / 3, 0.2f, 1.f);
        if (std::floor(before / 0.72f) != std::floor(c.front / 0.72f)) {
            const V here = at + V{-way.y, way.x, 0} * random(-.35f, .35f);
            g->stage.flash(here + V{0, 0, 0.35f}, 1.7f * k, 11, kOrange), g->stage.burst(here, 5, 0.13f, 0.15f, kOrange, 1.1f);
            for (int i = 0; i < 3; ++i) {
                g->stage.spark(here + V{random(-.4f, .4f), random(-.4f, .4f), 0.2f}, {random(-.02f, .02f), random(-.02f, .02f), random(0.03f, 0.07f)}, 0.75f * k, 34, kSmoke, 0, false);
            }
            break_crates(here, 1.f);
        }
        g->stage.lane(c.from + way * std::max(c.front - 3, 0.f) + V{0, 0, 0.07f}, c.yaw, std::min(c.front, 3.f), 0.5f, faded(kOrange, 0.9f * k));
        const V off = flat(g->hero - c.from);
        const float on = off.x * way.x + off.y * way.y, aside = std::fabs(off.y * way.x - off.x * way.y);
        if (!c.hit && aside < 0.95f && on > c.front - 0.8f && on < c.front + 0.6f && hero_height() < 0.9f) {
            c.hit = true;
            hurt_hero({way.x * 0.15f, way.y * 0.15f, 0});
        }
    }
    g->cracks.erase(std::remove_if(g->cracks.begin(), g->cracks.end(), [](const Crack& c) { return c.front >= c.reach || length(flat(c.from + heading(c.yaw) * c.front - kCentre)) > 11.5f; }), g->cracks.end());
}
void do_orbs() {
    for (auto& o : g->orbs) {
        const float k = std::min(++o.t / o.time, 1.f);
        const V now = o.from + (o.to - o.from) * k + V{0, 0, 4 * 3.4f * k * (1 - k)};
        warn(o.to, 1.5f, k);
        g->stage.ball(kOrb, now, {0.3f, 0.3f, 0.3f}, kBlue), g->stage.glow(now, 0.85f, kBlue);
        if (static_cast<int>(o.t) % 3 == 0) {
            g->stage.spark(now, {0, 0, 0}, 0.3f, 16, kBlue, 0);
        }
        if (k >= 1) {
            g->stage.play(kBoom, 0.8f, 1.1f);
            g->stage.flash(o.to + V{0, 0, 0.5f}, 2.2f, 13, kBlue), g->stage.burst(o.to, 12, 0.13f, 0.15f, kBlue, 1.f);
            strikes(o.to, 1.5f, 1.6f), break_crates(o.to, 1.3f);
        }
    }
    g->orbs.erase(std::remove_if(g->orbs.begin(), g->orbs.end(), [](const Orb& o) { return o.t >= o.time; }), g->orbs.end());
}
void do_deliveries() {
    for (auto& d : g->deliveries) {
        --d.left;
        const float k = std::clamp(1 - static_cast<float>(d.left) / 40, 0.f, 1.f);
        const Colour c = kBlue;
        g->stage.ground(kMarker, d.at + V{0, 0, 0.06f}, 1, faded(c, k), -g->age * 0.06f);
        g->stage.ring(d.at, 0.55f, 5 * k, faded(c, k)), g->stage.glow(d.at + V{0, 0, 0.7f}, 1.4f * k, faded(c, k));
        if (d.left == 24) {
            g->stage.play(kBeam, 0.6f);
        }
        if (d.left <= 0) {
            g->stage.flash(d.at + V{0, 0, 0.7f}, 1.8f, 14, c);
            g->robots.call(d.oclass, d.at, yaw_of(g->hero - d.at));
        }
    }
    g->deliveries.erase(std::remove_if(g->deliveries.begin(), g->deliveries.end(), [](const Delivery& d) { return d.left <= 0; }), g->deliveries.end());
}

void take_hits() {
    for (auto& [who, left] : g->reload) {
        left = std::max(left - 1, 0);
    }
    const auto moby = g->world.moby(g->slot);
    if (g->world.read<std::uint8_t>(moby + kHitSlot) == 255) {
        return;
    }
    const auto record = g->mod->hook_entry<openrac::rac1::Moby_GetHitMessage>()(moby, -1, 0);
    g->world.write<std::uint8_t>(moby + kHitSlot, 255);  // taken; the game leaves that to its own robots
    if (record == 0) {
        return;
    }
    const auto who = g->world.read<std::uint32_t>(record + kHitBy);
    float damage = g->world.read<float>(record + kHitDamage);
    int again = kReload;
    const auto first = g->world.moby(0);
#ifdef TRACE
    {
        char b[160];
        std::snprintf(b, sizeof b, "H n=%d who=%d class=%d mask=%x dmg=%.2f reload=%d after=%d", g->ticks, static_cast<int>(who - first) / 256, g->world.read<std::int16_t>(who + kOclass),
                      g->world.read<std::uint32_t>(record + 0x24), damage, g->reload[who], g->world.read<std::uint8_t>(moby + kHitSlot));
        g->mod->info(b);
    }
#endif
    if (who >= first && who < first + 0x100000u) {
        const int by = g->world.read<std::int16_t>(who + kOclass);
        if (by == kSaw || by == kTrooper || by == kLieutenant) {
            return;
        }
        again = by == kExplosive ? 150 : again;  // one blast, posted for as long as it is seen
    }
    if (!(damage > 0) || g->reload[who] > 0 || g->act == Act::Enter || g->act == Act::Die) {
        return;
    }
    g->reload[who] = again;
    const V side = unit(flat(g->hero - g->at)), where = g->at + side * 0.7f + V{0, 0, 1.5f + g->lift};
    if (g->raised > 0 || g->act == Act::Overheat) {
        g->stage.play(kPing), g->stage.flash(where + side * 1.1f, 0.9f, 8, kBlue);
        return;
    }
    // The Blaster's shots are many and light; taken as they are he would laugh at them.
    damage = std::min(damage < 0.5f ? damage * 2 : damage, kMostDamage) * (g->open ? 1.5f : 1.f);
    const float gate = g->phase == 1 ? kSecond : g->phase == 2 ? kThird : 0;
    g->health = std::max(g->health - damage, gate * level().health);
    g->recoil = std::min(g->recoil + 0.35f + 0.4f * damage, 1.2f), g->struck = std::sin(wrapped(yaw_of(side) - g->yaw));
    g->stage.play(kHit, 0.8f, random(0.92f, 1.08f)), g->stage.burst(where, 7, 0.1f, 0.13f, kGold);
    if (g->health > gate * level().health) {
        return;
    }
    g->from = g->at, g->lift = 0;
    if (g->phase == 3) {
        begin(Act::Die);
        return;
    }
    g->again = g->phase == 2;
    g->phase = 2;
    begin(Act::Shield);  // the third phase begins as the second shield falls
}

void put_boss() {
    // The act's pose; then his weight, his steps, his breath, and the blows he takes.
    Pose want = g->pose;
    const bool alive = g->act != Act::Die, upright = want.knees < 0.3f && want.fall < 10;
    if (g->ticks % 190 < 7 && want.eyes > 0.8f) {
        want.eyes = 0;  // he blinks
    }
    if (alive && (g->act == Act::Stalk || g->act == Act::Enter || g->act == Act::Shield)) {
        // His eyes are on the player before his back and his feet are.
        const float to = std::clamp(wrapped(to_hero() - g->yaw) / body::kDegree, -70.f, 70.f);
        want.look += 0.6f * to, want.twist += 0.25f * to;
    } else if (alive && g->act == Act::Lobs) {
        const float to = std::clamp(wrapped(to_hero() - g->yaw) / body::kDegree, -50.f, 50.f);
        want.look += 0.4f * to, want.twist += 0.3f * to;
    }
    if (alive) {
        const float breath = std::sin(g->age * (g->phase == 3 ? 0.11f : 0.07f));
        want.lean -= 0.9f * breath, want.left.out += 1.6f * breath, want.right.out += 1.6f * breath, want.nod += 0.8f * breath;
    }
    Pose p = g->weight.follow(want, g->quick);
    const float quick = g->quick;
    g->quick = 1;
    if (upright) {  // each step, from his hips to his hands
        const float s = g->feet.sway(), on = std::clamp(g->feet.front * 14, -1.f, 1.f);
        p.drop += 5 * s, p.tip += 4.5f * s, p.swing += 9 * s * on, p.twist -= 11 * s * on, p.look += 5 * s * on;
        p.left.lift -= 20 * s * on, p.right.lift += 20 * s * on, p.left.out += 5 * std::max(s, 0.f), p.right.out += 5 * std::max(-s, 0.f), p.left.wrist += 6 * s, p.right.wrist -= 6 * s;
    }
    g->quake *= 0.86f;
    p.lean += 5 * g->quake, p.nod += 7 * g->quake;
    p.lean -= 11 * g->recoil, p.nod += 11 * g->recoil, p.tip += 10 * g->recoil * g->struck, p.twist -= 12 * g->recoil * g->struck, p.left.out += 10 * g->recoil, p.right.out += 10 * g->recoil;
    g->recoil *= 0.86f;
    const float carried = std::clamp(1 - g->lift / 0.3f, 0.f, 1.f) * std::clamp(1 - 2.5f * p.knees, 0.f, 1.f) * std::clamp(1 - p.fall / 20, 0.f, 1.f);
    g->feet.stands = g->act != Act::Enter && g->act != Act::Die;
    g->feet.follow(p, g->at.x, g->at.y, g->yaw, carried, quick);
    g->feet.planted = false;
    for (int i = 0; i < 2; ++i) {
        const auto& f = g->feet.fallen[i];
        if (f.now && g->lift < 0.05f) {
            g->stage.play(i == 0 ? kStep : kStepRight, 0.25f + 0.35f * f.hard, random(0.94f, 1.05f));
            g->quake = std::max(g->quake, 0.45f * f.hard);
            for (int n = 0; n < 1 + static_cast<int>(3 * f.hard); ++n) {
                g->stage.spark({f.x, f.y, kFloor + 0.1f}, {random(-.03f, .03f), random(-.03f, .03f), random(.006f, .016f)}, 0.3f + 0.45f * f.hard, 28, kSmoke, 0, false);
            }
        }
    }

    std::vector<openrac_joint_offset> joints;
    body::apply(p, joints);
    g->mod->moby_set_joints(g->slot, joints);
    openrac_moby m{};
    m.size = sizeof m, m.slot = g->slot, m.oclass = kLieutenant, m.scale = kSize;
    const float fall = std::clamp(p.fall, 0.f, 90.f) * kPi / 180, low = std::sin(fall);  // his feet slide back as he falls
    const V foot = g->at + heading(g->yaw) * (p.ahead - kShin * low + g->feet.front + p.over) + heading(g->yaw + kPi / 2) * (g->feet.side + p.aside);
    m.position[0] = foot.x, m.position[1] = foot.y;
    m.position[2] = kFloor + g->lift - (g->feet.low * std::clamp(1 - g->lift / 0.3f, 0.f, 1.f) + g->feet.drop) * std::cos(fall) + kKnee * (1 - std::cos(fall)) + (kThick - kKnee) * low * low * low * low;
    m.rotation[2] = g->yaw;
    m.frame = m.next_frame = kStill;  // the poses are measured from this key of his one animation
    g->mod->moby_pose(g->slot, m);

    const auto moby = g->world.moby(g->slot);
    g->world.write<std::uint16_t>(moby + kFlags, kSolidTarget);
    std::uint32_t material = OPENRAC_MOBY_MATERIAL_NONE, rgb = 0xFFFFFF;
    if (g->phase == 3 && g->act != Act::Die) {
        const float k = 0.6f + 0.4f * std::sin(g->age * 0.12f);
        material = OPENRAC_MOBY_MATERIAL_ENERGY_AT(10), rgb = 0xFF0000 | static_cast<std::uint32_t>(0x58 * k) << 8 | 0x08;
    }
    g->mod->moby_material(moby, material, rgb);
}

void do_boss() {
    ++g->ticks, g->age += 1, g->t = std::floor(g->t + 1);
    g->hurt = std::max(g->hurt - 1, 0);
    g->shown = std::max(g->health, g->shown - level().health * 0.004f);
    take_hits();
    g->open = false;
    switch (g->act) {
    case Act::Enter: do_enter(); break;
    case Act::Stalk: do_stalk(); break;
    case Act::Crack: do_crack(); break;
    case Act::Slam: do_slam(); break;
    case Act::Leap: do_leap(); break;
    case Act::Lobs: do_lobs(); break;
    case Act::Punch: do_punch(); break;
    case Act::Back: do_back(); break;
    case Act::Shield: do_shield(); break;
    case Act::Overheat: do_overheat(); break;
    case Act::Die: do_die(); break;
    }
    if (g->slot < 0) {
        return;
    }
    if (g->act == Act::Shield) {
        g->raised = std::min(g->raised + 1, 20);
        const float k = static_cast<float>(g->raised) / 20;
        g->stage.ball(kShield, g->at + V{0, 0, 1.25f + g->lift}, V{1.75f, 1.75f, 1.75f} * k, faded(kBlue, 0.55f + 0.12f * std::sin(g->age * 0.12f)), g->age * 0.012f);
    }
    if (g->phase == 3 && g->ticks % 7 == 0) {
        g->stage.spark(g->at + V{random(-.4f, .4f), random(-.4f, .4f), 2.f + g->lift}, {0, 0, 0.03f}, 0.45f, 40, kSmoke, 0, false);
    }
    put_boss();
}

// ---- when he comes, and when it ends ---------------------------------------------------------------

// The scene he comes in is shown up to the end of Clank's karate, and the rest is passed as
// the player could pass it: the game itself gives the infobot and opens the planet then.
void watch_scene() {
    if (!g->enabled || g->slot >= 0) {
        g->cut = false;
        return;
    }
    int frame = 0;
    const bool showing = g->mod->scene_playing(&frame) == kScene;
    const int phase = g->mod->play_status().phase;
    if (showing && !g->done && (!g->beaten || g->rematch || g->ready)) {
        g->seen = true, g->asked = 0, g->late = 0;
        g->cut = g->cut || frame >= kCut;
    } else if (g->showing && !showing && !g->cut && g->seen) {
        g->cut = true, g->late = 0;  // the player passed it
    }
#ifdef TRACE
    static int told = -1;
    if (const int is = phase * 1000 + (showing ? 100 + frame / 60 : 0) + (g->cut ? 500 : 0); is != told) {
        told = is, g->mod->info(("SCENE phase " + std::to_string(phase) + " showing " + std::to_string(showing) + " frame " + std::to_string(frame) + " cut " + std::to_string(g->cut)).c_str());
    }
#endif
    g->showing = showing;
    if (g->cut && phase == OPENRAC_PLAY_SCENE && g->late++ % 6 == 0) {
        g->mod->play_skip();
    } else if (g->cut && phase == OPENRAC_PLAY_PLAYING && ++g->late > 900) {
        g->cut = false;  // never without an end
    }
}

bool scene_over() {  // the original's: he has given the infobot, and gone
    for (const auto& it : g->mod->moby_list()) {
        if (it.oclass == kLieutenant && it.key >= 0) {
            const auto moby = g->world.moby(it.slot);
            return g->world.read<std::uint8_t>(moby + kState) == 3 && (g->world.read<std::uint16_t>(moby + kFlags) & 1) != 0;
        }
    }
    return false;
}

// The door on the ship's side. The scene opens it, but the game does not keep it open: when the level
// is made again (a death, a load) it is shut, and the player would be locked in. So it is kept open,
// but from the fight to the end of what is shown after it: nobody leaves then, and it opens as the player has
// the controls again. (The other door, to the south, is shut from the inside.)
void do_door() {
    const bool fight = g->slot >= 0 && g->enabled;  // and as long as he lies there: to the end of the film, the movie and the talk
    g->shut = g->shut || fight;
    if (!g->enabled && !g->shut) {
        return;
    }
    if (++g->door % 30 == 0) {
        g->low = g->high = -1;
        if (scene_over()) {
            for (const auto& it : g->mod->moby_list()) {
                if (it.key >= 0 && (it.oclass == kDoorLow || it.oclass == kDoorHigh)) {
                    (it.oclass == kDoorLow ? g->low : g->high) = it.slot;
                }
            }
        }
    }
    const auto slide = [fight](int slot, int oclass, float open, float step) {
        if (slot < 0 || !g->world.alive(slot, oclass)) {
            return false;
        }
        const auto moby = g->world.moby(slot);
        const float z = g->world.read<float>(moby + kPos + 8), left = (fight ? kDoorShut : open) - z;
        if (std::fabs(left) < 0.001f) {
            return true;
        }
        const float by = std::clamp(left, -step, step);
        g->world.write<float>(moby + kPos + 8, z + by);
        g->world.write<float>(moby + 8, g->world.read<float>(moby + 8) + by * 1024);  // the sphere it is seen and touched by
        g->world.write<std::uint8_t>(moby + kState, 3);  // as the scene leaves it: it does nothing by itself
        return false;
    };
    const float pace = fight ? 2.f : 1.f;
    const bool low = slide(g->low, kDoorLow, 52.6997f, 0.0425f * pace), high = slide(g->high, kDoorHigh, 56.5498f, 0.0217f * pace);
    if (!fight && low && high) {
        g->shut = false;
    }
}

void finish() {  // the room is the player's again
    g->after = After::No, g->since = 0, g->gift = false, g->bot = -1, g->cover = 16, g->quiet = true;
    if (g->mod->loaded_level() == kEudora && g->slot >= 0) {
        remove_boss();
    }
}

#ifdef TRACE
#include "trace.inc"
#else
void trace() {}
#endif

// After the film: the movie plays on the infobot's screen, that filled the picture, then comes the original's
// own talk, that begins as this screen folds up. Both are only shown: the planet is open since the first
// scene. What the game does not start in time is left out.
void follow_up() {
    if (g->after == After::No) {
        return;
    }
    const auto phase = g->mod->play_status().phase;
    const int now = g->after == After::Shows ? 0 : g->mod->scene_playing();
    ++g->since;
#ifdef TRACE
    static int told = -1;
    if (const int is = static_cast<int>(g->after) * 100 + phase; is != told) {
        told = is, g->mod->info(("AFTER " + std::to_string(static_cast<int>(g->after)) + " scene " + std::to_string(now) + " phase " + std::to_string(phase) + " since " + std::to_string(g->since)).c_str());
    }
#endif
    if (g->after == After::Shows) {
        g->cover = 16;
        if (phase == OPENRAC_PLAY_PLAYING && movie_over()) {
            g->after = After::Asked, g->since = 0;
            g->mod->play_scene(kTalk);
        }
    } else if (g->after == After::Asked) {
        g->cover = 16;
        if (now == kTalk) {
            g->after = After::Talks, g->since = 0, g->cover = 0;  // its first picture is the screen, as it was left
        } else if (g->since > 240) {
            g->mod->play_scene(-1), finish();
        }
    } else if (now != kTalk) {
        finish();
    }
}

void frame() {
    g->polls = 0;
    g->cover = std::max(g->cover - 1, 0);
    if (g->mod->loaded_level() != kEudora) {
        end_film();
        g->after = After::No, g->gift = false, g->bot = -1;
        if (g->mod->loaded_level() >= 0) {
            g->retry = g->done = g->seen = g->cut = g->showing = false;
        }
        if (g->slot >= 0 || g->learnt) {
            g->slot = -1, g->learnt = false, g->loads = 0;
            g->rings.clear(), g->orbs.clear(), g->cracks.clear(), g->deliveries.clear(), g->robots.forget(), g->stage.forget();
        }
        if (g->paid < g->owed && g->world.runs()) {
            g->mod->bolts(g->owed - g->paid), g->paid = g->owed;
        }
        return;
    }
    watch_scene();
    follow_up();
    if (!g->world.runs()) {
        return;
    }
    if (const auto loads = g->mod->play_status().loads; loads != g->loads) {  // all that was in the level is gone
        g->retry = g->retry || (g->loads != 0 && g->slot >= 0);
        end_film();
        g->after = After::No, g->gift = false, g->bot = -1;
        g->low = g->high = -1;
        g->loads = loads, g->slot = -1, g->learnt = false, g->waited = 0, g->won = 0;
        g->rings.clear(), g->orbs.clear(), g->cracks.clear(), g->deliveries.clear(), g->robots.forget(), g->stage.forget();
    }
    if (!g->learnt) {
        g->learnt = true;
        g->robots.learn(kSaw);
    }
    const V now = g->world.hero_at();
    g->hero_speed = g->hero_speed * 0.7f + (now - g->hero) * 0.3f, g->hero = now;
    if (length(g->hero_speed) > 1) {
        g->hero_speed = {};
    }
    if (g->place && g->enabled) {
        g->place = false, g->retry = false;
        g->mod->hero_place({kDoorstep.x, kDoorstep.y, kDoorstep.z}, yaw_of(flat(kCentre - kDoorstep)));
    }
    do_door();
    pay_bolts();
    if (g->won > 0 && ++g->won > 420) {
        g->won = 0;
    }
    trace();
    const float out = length(flat(now - kCentre));
    if (g->slot >= 0 && (!g->world.alive(g->slot, kLieutenant) || !g->enabled)) {
        end_film(), end_fight();
        g->after = After::No, g->gift = false, g->bot = -1;
    }
    const bool wanted = g->enabled && !g->done && (!g->beaten || g->rematch || g->ready);
    if (!wanted) {
        g->retry = false;
    }
    if (g->film == 0 && g->slot < 0 && !wanted && !g->stage.busy() && g->rings.empty()) {
        return;
    }
    g->stage.begin(kFloor);
    do_film();
    if (g->slot < 0) {
        g->age += 1;
        if (wanted && g->retry) {
            // Only the fight is lost: back in front of him at once, and not to the ship.
            g->cover = 16;
            if (scene_over() && start_fight(true)) {
                g->retry = false, g->waited = 0, g->seen = true;
            } else if (++g->waited > 180) {
                g->retry = false, g->waited = 0;
            }
        } else if (wanted && !g->retry) {
            g->waited = out < kInside && std::fabs(hero_height()) < 3 && scene_over() && g->world.hero<std::uint8_t>(kVehicle) == 0 ? g->waited + 1 : 0;
            if (g->cut && scene_over()) {
                g->cut = false;
                g->waited = start_fight(true) ? 0 : -600;
            } else if (g->waited == 8 && !g->seen) {  // he has gone before: the scene again
                g->seen = g->mod->play_scene(kScene);
                g->asked = g->seen ? 300 : 0;
            } else if (g->asked > 0) {
                --g->asked;
            } else if (g->waited > 70 && !start_fight()) {
                g->waited = -600;
            }
        }
    } else {
        g->away = out > kOutside || std::fabs(hero_height()) > 9 ? g->away + 1 : 0;
        if (g->away > 120 && g->act != Act::Die) {
            end_fight();
        } else {
            do_boss();
        }
    }
    do_rings(), do_cracks(), do_orbs(), do_deliveries();
    g->robots.count(), g->robots.tick();
    g->stage.end();
}

// ---- the picture --------------------------------------------------------------------------------------

std::uint32_t ink(std::uint32_t rgb, float alpha) { return rgb << 8 | static_cast<std::uint32_t>(std::clamp(alpha, 0.f, 1.f) * 255); }
// The plan, the place and the colours of the last boss's bar (level 18). That one is made of icons
// only that level holds, so this one is the mod's (tools/make_bar.py). Its places are those of a
// 4:3 picture, kept in the middle of a wider one as the game keeps its own.
void health_bar(const openrac_overlay* o, float alpha) {
    const float share = std::clamp(g->shown / level().health, 0.f, 1.f);
    const auto part = [](float k) { return static_cast<std::uint32_t>(std::clamp(25 + 454 * k, 25.f, 252.f)); };
    const std::uint32_t colour = g->raised > 0 ? 0x4AA8FF : part(1 - share) << 16 | part(share) << 8 | 25;
    const bool pictures = openrac::overlay_has_images(o) && g->bar_back > 0 && g->bar_front > 0;
    const float narrow = pictures ? 4.f / 3 / o->aspect : 1;
    const auto across = [&](float x) { return 256 + (x - 256) * narrow; };
    const auto shade = 0xFFFFFF00u | static_cast<std::uint32_t>(alpha * 255);
    const float left = across(170), right = across(171.6f + (376 - 171.6f) * share);
    if (pictures) {
        openrac::overlay_image(o, g->bar_back, across(256.57f), 410.5f, 314, 56, 0, shade);
    } else {
        o->rect(o->context, across(168), 398, across(378) - across(168), 24.6f, ink(0x2C3135, alpha));
    }
    if (share > 0) {
        o->rect(o->context, left, 400, right - left, 20.6f, ink(colour, alpha));
    }
    if (pictures) {
        openrac::overlay_image(o, g->bar_front, across(256.57f), 410.5f, 314, 56, 0, shade);
    }
}
// A picture of the mod's own (tools/make_bar.py): its width, its height, its pixels.
int picture(const char* name) {
    Dl_info self{};
    if (dladdr(reinterpret_cast<const void*>(&health_bar), &self) == 0 || self.dli_fname == nullptr) {
        return 0;
    }
    std::string folder = self.dli_fname;  // <mod>/lib/<platform>/<library>
    for (int i = 0; i < 3; ++i) {
        folder = folder.substr(0, folder.find_last_of('/'));
    }
    std::ifstream file(folder + "/assets/" + name, std::ios::binary);
    std::uint32_t size[2] = {};
    if (!file.read(reinterpret_cast<char*>(size), sizeof size) || size[0] == 0 || size[1] == 0 || size[0] > 4096 || size[1] > 4096) {
        g->mod->warn((std::string("no picture ") + name + " in " + folder).c_str());
        return 0;
    }
    std::vector<std::uint8_t> pixels(std::size_t{size[0]} * size[1] * 4);
    if (!file.read(reinterpret_cast<char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()))) {
        return 0;
    }
    return g->mod->overlay_image_create(static_cast<int>(size[0]), static_cast<int>(size[1]), pixels.data());
}

void draw(void*, const openrac_overlay* o) {
    if (g->mod->loaded_level() != kEudora) {
        return;
    }
    if (g->cover > 0) {  // the level is made again and the player is put back: not to be seen
        o->rect(o->context, -600, -200, 1712, 1000, ink(0, static_cast<float>(g->cover) / 6));
    }
    if (g->film > 0) {
        const float fade = g->gift ? 6 : kFade;  // with the infobot, its screen is what goes black
        if (g->film > film_end() - fade) {
            o->rect(o->context, -600, -200, 1712, 1000, ink(0, (static_cast<float>(g->film - film_end()) + fade + 2) / fade));
        }
        return;
    }
    if (g->slot < 0) {
        return;
    }
    const float in = g->act == Act::Enter ? std::clamp((g->t - 150) / 40, 0.f, 1.f) : g->act == Act::Die ? std::clamp((30 - g->t) / 12, 0.f, 1.f) : 1.f;
    if (in <= 0) {
        return;
    }
    health_bar(o, in);
}
}

void read_settings() {
    g->enabled = g->mod->setting<bool>("enabled");
    g->rematch = g->mod->setting<bool>("rematch");
    const auto wanted = g->mod->setting<std::string>("difficulty");
    int level_wanted = 1;
    for (int i = 0; i < 3; ++i) {
        level_wanted = wanted == kLevelNames[i] ? i : level_wanted;
    }
    if (level_wanted != g->level && g->slot >= 0) {  // the fight goes on, as far as it was
        const float share = g->health / level().health;
        g->level = level_wanted, g->health = g->shown = share * level().health;
    }
    g->level = level_wanted;
}

void load(openrac::Mod& mod) {
    g = std::make_unique<Fight>();
    g->mod = g->world.mod = &mod;
    if (!mod.has_overlay() || !mod.has_hook_entry() || !mod.has_save_data() || !mod.has_moby_material()) {
        mod.warn("this OpenRAC lacks what the fight needs; the lieutenant stays as in the original");
        return;
    }
    g->bar_back = picture("bar_back.rgba"), g->bar_front = picture("bar_front.rgba");
    read_settings();
    mod.on_settings(read_settings);
    mod.on_save_data([] {
        const auto kept = g->mod->save_data();
        g->beaten = kept.size() >= 2 && kept[1] != 0;
        g->ready = g->place = kept.size() >= 3 && kept[2] != 0;
        g->retry = g->done = g->seen = g->cut = g->showing = false, g->owed = g->paid = 0;
    });
    mod.on_overlay(draw);
    mod.on_frame(frame);
    mod.on_pad([](int port, std::uint8_t* report, int size) {  // the player only watches, or passes it
        // The game shows the infobot's movie as soon as the scene is cut. It comes later, when he is beaten: this
        // one is passed as the player would.
        ++g->polls;
#ifdef TRACE
        static bool there = std::getenv("LB_SKIP") == nullptr;  // tests: the movies before the level are passed too
        there = there || g->mod->loaded_level() == kEudora;
        const bool away = !there;
        if (held[0] != 0 && port == 0 && size >= 6 && g->film == 0) {  // tests: the pad held as asked for, also while a picture is taken
            for (int i = 0; i < 6; ++i) {
                report[i] = static_cast<std::uint8_t>(held[i + 1]);
            }
        }
#else
        const bool away = false;
#endif
        if (port == 0 && size >= 2 && g->polls > 6 && (away || (g->cut && g->slot < 0))) {
            report[0] = g->polls % 48 >= 8 && g->polls % 48 < 12 ? static_cast<std::uint8_t>(~OPENRAC_PAD_START & 0xFF) : 0xFF;
            return;
        }
        if ((g->film == 0 && !g->quiet) || port != 0 || size < 6) {
            return;
        }
        const auto down = static_cast<std::uint32_t>(static_cast<std::uint8_t>(~report[0]) | static_cast<std::uint8_t>(~report[1]) << 8);
        if (g->film == 0) {
            g->quiet = down != 0, report[0] = report[1] = 0xFF;
            return;
        }
        g->passed = g->passed || (g->film > 40 && (down & (OPENRAC_PAD_CROSS | OPENRAC_PAD_START)) != 0);
        report[0] = report[1] = 0xFF;
        std::fill(report + 2, report + 6, std::uint8_t{0x80});
    });
}


OPENRAC_MOD_CPP("lieutenant-boss", "0.14.0", load)
