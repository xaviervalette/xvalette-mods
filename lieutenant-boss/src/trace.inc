// Only in the tests' build: what the fight does, and orders from a file.
static bool frozen = false, feet_told = false;
static float cam[7] = {};  // tests: a camera held where one wants it
static int held[7] = {};    // tests: 1, then the pad's report
void trace() {
    static long done = 0;
    static int n = 0, last_act = -1, last_hurt = 0;
    static bool hold = false;
    static int shown = -1;
    std::ifstream in("boss.txt");
    std::string l;
    long k = 0;
    while (in && std::getline(in, l)) {
        if (++k <= done) {
            continue;
        }
        done = k;
        char what[32] = {};
        float a = 0, b2 = 0, c2 = 0;
        std::sscanf(l.c_str(), "%31s %f %f %f", what, &a, &b2, &c2);
        const std::string w = what;
        if (w == "act") { g->from = g->at; begin(static_cast<Act>(static_cast<int>(a))); }
        if (w == "hp") { g->health = a; }
        if (w == "on") { g->enabled = a != 0; }
        if (w == "phase") { g->phase = static_cast<int>(a); }
        if (w == "hold") { hold = a != 0; g->lift = 0; stalk(); }
        if (w == "pose") { shown = static_cast<int>(a); }
        if (w == "at") { g->at = {a, b2, kFloor}; g->yaw = c2; }
        if (w == "facing") { g_facing = a; }
        if (w == "stance") { g_stance = static_cast<int>(a); if (g->film > 0) { g->mod->api().hero_release(g->mod->handle()); g->mod->api().hero_grab(g->mod->handle(), g_stance, 0); } }
        if (w == "feet") { feet_told = a != 0; }
        if (w == "go") { g->mod->hero_place({a, b2, c2}, 1.57f); }
        if (w == "pad") { std::sscanf(l.c_str(), "%*s %d %d %d %d %d %d %d", held, held + 1, held + 2, held + 3, held + 4, held + 5, held + 6); }
        if (w == "again") { g->again = a != 0; }
        if (w == "calls") { g->calls = static_cast<int>(a); }
        if (w == "aside") { g->aside = a; }
        if (w == "cam") {
            if (cam[6] == 0) { g->mod->api().camera_script_play(g->mod->handle(), 0); }
            std::sscanf(l.c_str(), "%*s %f %f %f %f %f %f %f", cam, cam + 1, cam + 2, cam + 3, cam + 4, cam + 5, cam + 6);
        }
        if (w == "still") { g_still = static_cast<int>(a); }
        if (w == "fov") { g_fov = a; }
        if (w == "bot") { g_bot[0] = a, g_bot[1] = b2, g_bot[2] = c2; }
        if (w == "mark") { const std::uint8_t kept[] = {1, 0, 1}; g->ready = true; g->mod->save_data_set(kept, sizeof kept); }
    }
    if (cam[6] > 0 && g->film == 0) {
        aim_camera({cam[0], cam[1], cam[2]}, {cam[3], cam[4], cam[5]}, cam[6]);
    }
    if (feet_told && g->slot >= 0) {
        const V l = joint(73, {}), r = joint(79, {}), lt = joint(74, {}), rt = joint(80, {}), hip = joint(3, {});
        char b[400];
        std::snprintf(b, sizeof b, "F n=%d act=%d at=%.3f,%.3f yaw=%.3f L=%.3f,%.3f,%.3f R=%.3f,%.3f,%.3f lt=%.3f,%.3f,%.3f rt=%.3f,%.3f,%.3f hip=%.3f step=%.2f drop=%.3f lift=%.2f ly=%.3f ry=%.3f lturn=%.1f sg=%d c=%d t=%.0f", g->ticks, static_cast<int>(g->act), g->at.x, g->at.y, g->yaw, l.x, l.y, l.z, r.x, r.y, r.z, lt.x, lt.y, lt.z, rt.x, rt.y, rt.z, hip.z, g->feet.step(), g->feet.drop, g->lift, g->feet.heading(0), g->feet.heading(1), wrapped(g->feet.heading(0) - g->yaw) * 57.3f, g->stage_of, g->count, g->t);
        g->mod->info(b);
    }
    if (hold && g->act == Act::Stalk) {
        g->t = 1, g->pause = 100;
        using namespace body;
        const Pose all[] = {guard(0), grab(), gathered(), overhead(28), slammed(), foot_up(), foot_down(), guard(20), dizzy(0), dizzy(40), roar(0), guard(4), drawn_back(), hooked(), hooked_through(), crouched(), in_the_air(), guard(0), throwing(true, kBack), throwing(true, kAcross), kneeling(), on_his_knees(0), mix(on_his_knees(0), fallen(), 0.5f), fallen()};
        if (shown >= 0 && shown < 24) {
            g->start = g->pose = all[shown], g->t = 0.5f;
        }
        g->weight.set(g->pose), frozen = shown >= 0;
    } else {
        frozen = false;
    }
    const bool change = static_cast<int>(g->act) != last_act || g->hurt > last_hurt;
    last_act = static_cast<int>(g->act), last_hurt = g->hurt;
    if (g->slot >= 0 && (++n % 4 == 0 || change)) {
        float ring = 99;
        for (const auto& r : g->rings) {
            const float off = length(flat(g->hero - r.at)) - r.radius;
            ring = off > -0.4f ? std::min(ring, off) : ring;
        }
        V orb{0, 0, 0}, robot{0, 0, 0};
        float when = 99;
        for (const auto& o : g->orbs) {
            if (length(flat(o.to - g->hero)) < 2.2f && o.time - o.t < when) {
                when = o.time - o.t, orb = o.to;
            }
        }
        g->robots.each([&](int slot) {
            const auto moby = g->world.moby(slot);
            const V at{g->world.read<float>(moby + kPos), g->world.read<float>(moby + kPos + 4), 0};
            if (robot.x == 0 || length(flat(at - g->hero)) < length(flat(robot - g->hero))) {
                robot = at;
            }
        });
        char b[400];
        std::snprintf(b, sizeof b, "B act=%d t=%.0f phase=%d hp=%.2f at=%.2f,%.2f lift=%.2f yaw=%.2f hero=%.2f,%.2f,%.2f d=%.2f hurt=%d robots=%d ring=%.2f orb=%.2f,%.2f,%.0f robot=%.2f,%.2f c=%d", static_cast<int>(g->act), g->t, g->phase, g->health, g->at.x, g->at.y,
                      g->lift, g->yaw, g->hero.x, g->hero.y, g->hero.z, distance(), g->hurt, g->robots.count(), ring, orb.x, orb.y, when, robot.x, robot.y, g->count);
        g->mod->info(b);
    }
}
