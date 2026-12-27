// His end, as a short film in the level itself: two still shots, no zoom, no shake. He and the player are
// put on fixed marks as the picture is black, so that each shot is always framed the same. A (or start) passes it.
struct Shot {
    V eye, to;      // from his mark: along what he faces, to his left, up
    float fov;
};
// The second shot is the one the original's talk opens with: the infobot folds up its screen there, so it opens
// it there too, and nothing cuts between them. He falls towards that camera, and lies on in the talk.
constexpr V kEye{253.287f, 147.496f, 57.01f}, kAim{-0.3701f, 0.9262f, -0.0722f};
constexpr float kFov = 38;
constexpr V kMark{251.36f, 152.33f, kFloor};
constexpr float kFacing = -1.1909f, kApart = 6.3f;
constexpr int kAsk = 10;         // ticks the camera is asked for
constexpr int kLead = 34;        // ticks of the old death first: the last blow is seen where it fell
constexpr int kKneel = 86, kLook = 180, kSnap = kLook + 92, kLand = kSnap + 46, kFade = 36, kBlast = kLand + 100, kEnd = kBlast + 8;  // kBlast: the picture is black, and he is taken away;  // kSnap: his eyes go out, and he falls
constexpr int kPeeps = kLand + 64, kGift = kPeeps + 296;  // the infobot is seen; its screen is all there is to see
int film_end() { return g->gift ? kGift : kBlast; }
float g_facing = kFacing;
int g_still = 0;  // tests: the film held at this tick
Shot g_first{{4.6f, 2.6f, 0.7f}, {0.f, 0.f, 1.35f}, 48};
float g_fov = kFov;

V from_mark(V off) {
    const V on = heading(g_facing);
    return kMark + on * off.x + V{-on.y, on.x, 0} * off.y + V{0, 0, off.z};
}
bool aim_camera(V eye, V to, float fov) {
    const V on = unit(to - eye), left = unit(cross({0, 0, 1}, on)), up = cross(on, left);
    openrac_camera c{};
    c.size = sizeof c;
    const V rows[] = {eye, on, left, up};
    float* out[] = {c.eye, c.forward, c.left, c.up};
    for (int i = 0; i < 4; ++i) {
        out[i][0] = rows[i].x, out[i][1] = rows[i].y, out[i][2] = rows[i].z;
    }
    const auto& api = g->mod->api();
    // A camera mod holds the camera while the game's own is the one behind the player. So the game is given a
    // camera of a scene, far off: such a mod then lets go at once, and stays away until the film ends.
    const float far[] = {eye.x, eye.y, eye.z + 40}, level[] = {0, 0, 0};
    api.camera_script_show(g->mod->handle(), far, level);
    if (api.camera_set(g->mod->handle(), &c) != OPENRAC_HOOK_OK) {
        return false;
    }
    api.camera_fov(g->mod->handle(), fov);
    return true;
}
bool aim_camera(const Shot& s) { return aim_camera(from_mark(s.eye), from_mark(s.to), s.fov); }
void end_film() {
    if (g->film == 0) {
        return;
    }
    const auto& api = g->mod->api();
    g->film = 0, g->passed = false, g->quiet = true;
    if (g->bot >= 0 && g->after == After::No && g->mod->loaded_level() == kEudora && g->world.alive(g->bot, kInfobot)) {
        g->mod->moby_kill(g->bot);
    }
    g->bot = g->after == After::No ? -1 : g->bot;  // it goes on to its movie
    api.camera_set(g->mod->handle(), nullptr), api.camera_script_play(g->mod->handle(), OPENRAC_CAMERA_SCRIPT_CUT), api.hud_hide(g->mod->handle(), 0), api.hero_release(g->mod->handle());
    api.music_volume(g->mod->handle(), 1);
}
// Asked for some ticks, the picture black: true once the camera is had.
bool begin_film() {
    if (!aim_camera(g_first)) {
        return false;
    }
    const auto& api = g->mod->api();
    g->film = 1, g->passed = false, g->cover = 14, g->gift = !g->beaten || g->ready;  // on a save made for the fight, each time
    api.hud_hide(g->mod->handle(), 1), api.music_volume(g->mod->handle(), 0.45f);
    const V hero = from_mark({kApart, 0, 0.05f});
    g->mod->hero_place({hero.x, hero.y, hero.z}, wrapped(g_facing + kPi));
    api.hero_grab(g->mod->handle(), g_stance, 0);
    g->at = kMark, g->yaw = g_facing, g->lift = 0;
    for (const auto& it : g->mod->moby_list()) {  // what stands on the marks or before the camera is taken away, unseen
        const V at{it.position[0], it.position[1], it.position[2]};
        const bool near = length(flat(at - from_mark({1.6f, 0, 0}))) < 3.2f || length(flat(at - hero)) < 2.5f || length(flat(at - kEye)) < 1.5f || length(flat(at - from_mark(g_first.eye))) < 1.5f;
        if ((it.oclass == kCrate || it.oclass == kExplosive || it.oclass == kAmmo) && near && std::fabs(at.z - kFloor) < 4 && g->world.alive(it.slot, it.oclass)) {
            g->mod->moby_kill(it.slot);
        }
    }
    return true;
}
void dust(V at, float size) {
    for (int i = 0; i < 14; ++i) {
        const V way = heading(static_cast<float>(i) * 0.4488f);
        g->stage.spark(at + way * 1.1f + V{0, 0, 0.15f}, way * 0.035f + V{0, 0, 0.012f}, size, 46, kSmoke, 0, false);
    }
}
V joint(int n, V otherwise) {
    float p[3];
    return g->mod->moby_joint_position(g->slot, n, p) ? V{p[0], p[1], p[2]} : otherwise;
}
// The movie of the next planet, as the game's own infobots start it: one of them that waits for its scene to end,
// and has a movie to show, shows it at once. So it is given back to the game, as such a one.
constexpr std::uint8_t kWaits = 9, kShown = 10;  // its states
void play_movie() {
    constexpr std::uint32_t kMovie = 0x0D, kHangsOn = 0x50, kRoomy = 0xD0;
    static std::uint32_t vars = 0;
    if (g->bot < 0) {  // the film was passed before it was seen
        g->bot = g->world.spawn(kInfobot, kEye + kAim * 2.f, g_facing);
    }
    vars = vars != 0 ? vars : g->mod->guest_text(("lieutenant-boss-infobot" + std::string(kRoomy + 16, '.')).c_str());
    if (g->bot < 0 || vars == 0) {
        return;  // straight to the talk
    }
    const auto& w = g->world;
    const auto moby = w.moby(g->bot), at = (vars + 15) & ~15u;
    for (std::uint32_t i = 0; i < kRoomy; i += 4) {  // no scene, no path, nobody who carries it
        w.write<std::uint32_t>(at + i, i == 0x0C || (i >= kHangsOn && i < kHangsOn + 8) ? 0xFFFFFFFFu : 0);
    }
    w.write<std::uint8_t>(at + kMovie, kNext);
    g->vars = w.read<std::uint32_t>(moby + kVars);
    w.write(moby + kVars, at), w.write<std::uint8_t>(moby + kState, kWaits);
    g->mod->moby_drive(g->bot, false);
}
// True once it was shown, or cannot be. It is gone then: the game has more for it to do.
bool movie_over() {
    if (g->bot < 0) {
        return true;
    }
    const auto moby = g->world.moby(g->bot);
    const bool there = g->world.alive(g->bot, kInfobot);
    if (there && g->world.read<std::uint8_t>(moby + kState) == kWaits && g->since < 120) {
        return false;
    }
    if (there) {
        g->world.write(moby + kVars, g->vars), g->mod->moby_kill(g->bot);
    }
    g->bot = -1;
    return true;
}
#ifdef TRACE
float g_bot[3] = {-1, 0, 0};
#endif
// The infobot he had taken: from behind him as he lies, first its eyes, that look around, then all of it, over
// him and up to the picture, where it opens its screen until there is nothing else to see. The original's talk
// begins there, as the same screen folds up again.
void film_infobot(float f) {
    const float t = f - static_cast<float>(kPeeps);
    if (t < 0 || !g->gift) {
        return;
    }
    if (g->bot < 0) {
        g->bot = g->world.spawn(kInfobot, from_mark({-0.5f, 0, -0.45f}), g_facing);
        if (g->bot < 0) {
            g->gift = false;  // the film ends without it
            return;
        }
        g->mod->moby_drive(g->bot);
        g->stage.play(kBeam, 0.35f, 1.3f);
    }
    constexpr float kOpens = 236, kUnfolded = 34;
    const auto ease = [t](float from, float to) { return body::eased(body::kSmooth, (t - from) / (to - from)); };
    const V on = heading(g_facing), eye = flat(kEye) + V{0, 0, kFloor};
    const float bob = std::sin(t * 0.09f), up = ease(96, 146), way = ease(108, 200), opens = ease(254, 288);
    // A look to one side, to the other, and straight on; its head leads, all of it leans into its way.
    const float look = 0.75f * ease(28, 42) - 1.45f * ease(52, 68) + 0.7f * ease(84, 100);
    const V behind = from_mark({-0.5f, 0, -0.45f + 1.66f * ease(0, 38) - 0.2f * ease(74, 94) + 0.5f * up + 0.04f * bob});
    const V before = eye - on * (1.795f - 0.717f * opens) + V{0, 0, 0.948f - 0.316f * opens + 0.02f * bob * (1 - opens)};
    V at = behind + (before - behind) * way;
    openrac_moby m{};
    m.size = sizeof m, m.slot = g->bot, m.oclass = kInfobot, m.scale = 0.125f;
    // Its arms go wide as it comes up; then it hovers and blinks, as the game has it; then the screen.
    const bool wide = t > 100 && t < 196;
    float pace = wide ? 0.05f : 0.13f;  // keys a tick; the game itself goes from one to the next, at that pace
    float at_key = wide ? std::fmod((t - 100) * pace, 4.f) : std::fmod(t * pace, 12.f);
    int keys = wide ? 4 : 12;
    m.seq = wide ? 4 : 0;
    if (t >= kOpens) {  // its head folds back and the screen unfolds from it
        pace = 0.6f;
        const float k = 8 + (t - kOpens) * pace;
        m.seq = k < kUnfolded ? 1 : 2, at_key = k < kUnfolded ? k : 1, keys = 99;
        if (t == kOpens + 24) {
            g->stage.play(kSwing, 0.35f, 1.6f);
        }
    }
#ifdef TRACE
    if (g_bot[0] >= 0) {
        m.seq = static_cast<int>(g_bot[0]), at_key = g_bot[1], keys = 99, pace = 0;
        const float k = g_bot[2];
        at = eye - on * (1.795f - 0.717f * k) + V{0, 0, 0.948f - 0.316f * k};
    }
#endif
    m.position[0] = at.x, m.position[1] = at.y, m.position[2] = at.z;
    m.rotation[2] = wrapped(g_facing + look), m.rotation[1] = 0.2f * std::sin(kPi * way) - 0.04f * bob * (1 - opens);
    const int key = static_cast<int>(at_key) % keys;
    m.frame = key, m.next_frame = (key + 1) % keys, m.anim_time = at_key - std::floor(at_key), m.anim_speed = pace * 2;
    g->mod->moby_pose(g->bot, m);
    const V jet = at - V{0, 0, 0.05f};
    const Colour pink{1.f, 0.35f, 0.55f, 1};
    g->stage.glow(jet, 0.42f + 0.05f * std::sin(t * 0.8f), faded(pink, 0.7f)), g->stage.glow(jet - V{0, 0, 0.12f}, 0.2f, faded(pink, 0.9f));
    if (static_cast<int>(t) % 4 == 0) {
        g->stage.spark(jet, {random(-.006f, .006f), random(-.006f, .006f), -0.02f}, 0.12f, 16, faded(pink, 0.8f), 0);
    }
}
// He, in the film, without a voice: only his feet, his knees and his fall are heard; `f` is its tick. True when he is to go up in smoke.
bool film_boss() {
    const float f = static_cast<float>(g->film);
    const V on = heading(g->yaw);
    if (f < kLook) {
        const float stop = 58;
        if (f < stop) {
            g->pose = body::dizzy(g->age), g->start = g->pose;
        } else {
            g->pose = body::sample(g->start, {{14, body::dizzy(stop)}, {kKneel - stop, body::on_his_knees(g->age), body::kStrike}, {kLook - stop, body::on_his_knees(g->age)}}, f - stop);
        }
        g->at = kMark - on * (0.5f * std::max(0.f, (stop - f) / stop));
        if (f == kKneel) {
            g->stage.play(kSlam, 0.8f), dust(g->at + on * 0.9f, 0.9f);
        }
        if (static_cast<int>(f) % 31 == 12) {
            smoke(g->at + V{random(-.6f, .6f), random(-.6f, .6f), random(0.7f, 1.9f)}, 0.02f, 0.5f, 40);
        }
    } else {  // he looks up at the player once more, his eyes go out and down he goes, all in one
        const float k = f - kLook, snap = kSnap - kLook, land = kLand - kLook;
        Pose low = body::on_his_knees(0), up = low;
        low.nod = 30, low.look = 0, low.eyes = 0.4f, low.jaw = 6;
        up.lean = 6, up.nod = -14, up.eyes = 1.25f, up.jaw = 22, up.look = 0;
        g->pose = body::sample(low, {{14, low}, {52, up}, {snap, up}, {land, body::fallen(), body::kStrike}}, k);
        const float lit = std::clamp((k - 14) / 30, 0.f, 1.f) * std::clamp((snap - k) / 22, 0.f, 1.f);
        g->pose.eyes = k < snap - 22 ? g->pose.eyes : 1.25f * std::clamp((snap - k) / 22, 0.f, 1.f);
        for (const int eye : {25, 27}) {
            g->stage.glow(joint(eye, from_mark({0.9f, 0, 1.6f})) + on * 0.12f, 0.24f, faded(kRed, 0.6f * lit));
        }
        if (f == kLand) {
            g->stage.play(kSlam, 1, 0.8f), dust(g->at + on * 2.f, 1.1f);
        }
        if (f > kLand + 14 && static_cast<int>(f) % 9 == 0) {  // he lies there, and smokes a little
            g->stage.spark(g->at + on * random(0.8f, 2.4f) + V{random(-.6f, .6f), random(-.6f, .6f), 0.9f}, {0, 0, 0.014f}, 0.5f, 60, {0.4f, 0.4f, 0.42f, 0.3f}, 0, false);
        }
    }
    film_infobot(f);
    if (f == 1 || f == kLook) {  // a cut: his body does not swing from one to the next
        g->weight.set(g->pose), g->feet.forget();
    }
    return g->film >= film_end() || g->passed;
}
// The shots and the end of it, whether he is there or gone.
void do_film() {
    if (g->film == 0) {
        return;
    }
    const int f = g->film = g_still > 0 && g->film >= g_still ? g_still : g->film + 1;
    const V hero = from_mark({kApart, 0, 0});
    const float at[] = {hero.x, hero.y, hero.z};
    g->mod->api().hero_hold_at(g->mod->handle(), at, wrapped(g_facing + kPi));
    if (f < kLook) {
        aim_camera(g_first);
    } else {
        aim_camera(kEye, kEye + kAim, g_fov);
    }
    if (g->slot < 0 && (g->passed || f >= kEnd)) {
        g->cover = 14, end_film();
    }
}
