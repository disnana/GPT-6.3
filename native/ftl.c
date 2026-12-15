#include "interior.h"
#include <math.h>
#include <stdio.h>

// Reserve room to slow down after the field disengages, even while banking.
// market_blocked is a centre-line query, so sample the sides of the hull too.
static const char *shadow(bool cruise, Vec p, Vec direction, float distance) {
    Vec end = {p.x + direction.x * distance, p.y + direction.y * distance, p.z + direction.z * distance};
    if (!cruise && end.x * end.x + end.y * end.y + end.z * end.z > 1360.f * 1360.f)
        return english ? "Sector edge" : "宙域境界";
    Vec right = {direction.z, 0, -direction.x};
    float size = hypotf(right.x, right.z);
    if (size < .001f)
        right = (Vec){1, 0, 0};
    else {
        right.x /= size;
        right.z /= size;
    }
    Vec up = {right.z * direction.y, right.x * direction.z - right.z * direction.x, -right.x * direction.y};
    const float ring[][2] = {{0, 0},   {10, 0},  {7, 7},   {0, 10}, {-7, 7},
                             {-10, 0}, {-7, -7}, {0, -10}, {7, -7}};
    for (size_t i = 0; i < SDL_arraysize(ring); i++) {
        Vec offset = {right.x * ring[i][0] + up.x * ring[i][1], up.y * ring[i][1],
                      right.z * ring[i][0] + up.z * ring[i][1]};
        Vec a = {p.x + offset.x, p.y + offset.y, p.z + offset.z};
        Vec b = {end.x + offset.x, end.y + offset.y, end.z + offset.z};
        if (market_blocked(a, b))
            return english ? "Asteroid mass shadow" : "小惑星の重力圏";
    }
    return NULL;
}

static const char *hazard(const Game *g) {
    float pitch = cosf(g->pitch);
    Vec nose = {sinf(g->yaw) * pitch, sinf(g->pitch), cosf(g->yaw) * pitch};
    float cruise = g->drive == 2 ? 710 : g->drive == 1 ? 440 : 560;
    const char *cause = shadow(g->mission == 3, g->pos, nose, .35f * cruise);
    if (cause)
        return cause;
    // The velocity may differ from the nose after turns or a lateral burn.
    Vec v = g->vel;
    float speed = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (speed < 40)
        return NULL;
    return shadow(g->mission == 3, g->pos, (Vec){v.x / speed, v.y / speed, v.z / speed}, .35f * speed);
}

// Heavy pirates carry local gravity projectors. More massive frames couple at
// longer range. Stasis halves the projector radius while the field is active.
static bool gravity_well(const App *a) {
    const Game *g = &a->g;
    static const float radius[] = {65, 54, 100, 59, 77};
    int first = a->mode == 3 && a->mission == 2 ? 3 : 0;
    for (int i = first; i < g->unit_count; ++i) {
        const Unit *u = &g->units[i];
        if (u->kind != 1 || u->hp <= 0)
            continue;
        float d = radius[g->model] * (g->stasis[i] > 0 ? .5f : 1.f);
        float x = u->pos.x - g->pos.x, y = u->pos.y - g->pos.y, z = u->pos.z - g->pos.z;
        if (x * x + y * y + z * z <= d * d)
            return true;
    }
    return false;
}

static const char *unsynced(const Game *g) {
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->hp <= 0 || u->kind == 2 || u->kind == 4)
            continue;
        float x = u->pos.x - g->pos.x, y = u->pos.y - g->pos.y, z = u->pos.z - g->pos.z;
        if (x * x + y * y + z * z <= 70.f * 70.f) {
            if (u->kind == 3)
                return english ? "Clear pod by 70 m" : "ポッドから 70 m 離脱";
            return english ? "Clear hostile by 70 m" : "敵機から 70 m 離脱";
        }
    }
    return NULL;
}

static float range_to(const Game *g, Vec aim) {
    return hypotf(hypotf(aim.x - g->pos.x, aim.z - g->pos.z), aim.y - g->pos.y);
}

static float heading_cosine(const Game *g, Vec aim) {
    float x = aim.x - g->pos.x, y = aim.y - g->pos.y, z = aim.z - g->pos.z;
    return ((x * sinf(g->yaw) + z * cosf(g->yaw)) * cosf(g->pitch) + y * sinf(g->pitch)) /
           fmaxf(1, range_to(g, aim));
}

// Reserve the final approach before the 760 m holding corridor. At the
// fastest drive's 710 m/s even a long .25 s simulation step fits the margin.
static bool final_approach(const App *a, float limit) {
    if (!a->cruising)
        return false;
    if (a->market.approach || a->market.moored || a->market.clamp_time > 0 || a->market.outbound > 0)
        return true;
    if (a->nav)
        return range_to(&a->g, a->waypoint) < limit;
    // Leaving the seat must not change the pilot's manual drive setting.
    return false;
}

// Keep the exit plane fixed in space while the pilot turns or looks away.
void warp_exit(App *a, enum WakeKind kind) {
    a->wake.left = 1;
    a->wake.kind = kind;
    a->wake.yaw = a->g.yaw;
    a->wake.pitch = a->g.pitch;
    audio_event(kind == WAKE_FORCED ? SOUND_INTERDICT : SOUND_EXIT);
}

static void disengage(Game *g, float cap) {
    step_game(g, (Input){.action = 4}, 0);
    Vec v = g->vel;
    float speed = hypotf(v.x, hypotf(v.y, v.z));
    if (speed > cap)
        g->vel = (Vec){cap * v.x / speed, cap * v.y / speed, cap * v.z / speed};
}

static bool ready(App *a, bool hit) {
    const Game *g = &a->g;
    int cost = ftl_cost(g->drive);
    char info[128];
    const char *reason = NULL;
    if (hit)
        reason = english ? "Charge interrupted by damage" : "被弾で充填中断";
    else if (final_approach(a, 1100))
        reason = english ? "Final approach   /   Sublight only" : "港への進入中   /   通常航行のみ";
    else if (gravity_well(a))
        reason = english ? "Hostile interference" : "敵の干渉を検出";
    else if (g->warp_cd > 7)
        reason = english ? "Return anchor active" : "帰還アンカー作動中";
    else if (g->drive_cd > 0) {
        snprintf(info, sizeof info, english ? "Cooling   %.1f s" : "冷却中   %.1f 秒", g->drive_cd);
        reason = info;
    } else if (g->energy < cost) {
        snprintf(info, sizeof info, english ? "Recharge   %d / %d EN" : "電力不足   %d / %d EN",
                 (int)g->energy, cost);
        reason = info;
    } else {
        reason = unsynced(g);
        if (!reason)
            reason = hazard(g);
    }
    if (!reason)
        return true;
    a->spool = 0;
    char msg[170];
    snprintf(msg, sizeof msg, "H    /    %s", reason);
    notify(a, msg);
    return false;
}

static void begin_charge(App *a) {
    Game *g = &a->g;
    if (g->hyper || a->spool || !ready(a, false))
        return;
    a->spool = a->p.estate == 3 ? .4f : .7f;
    char msg[128];
    snprintf(msg, sizeof msg,
             english ? "Charging   %d EN    /    H to cancel" : "充填中   %d EN    /    H で解除",
             ftl_cost(g->drive));
    notify(a, msg);
}

void ftl_departure(App *a) {
    Voyage *v = &a->voyage;
    Game *g = &a->g;
    if (!v->pending)
        return;
    // Both requests belong to this route only. Manual braking never queues a restart.
    if (!a->cruising || a->nav != 3 || !v->route || g->status || g->hyper || a->spool ||
        final_approach(a, 1100) || a->interdict.left > 0) {
        v->pending = FTL_NONE;
        return;
    }
    if (v->pending == FTL_RESUME && (a->interdict.raiders || a->interdict.warning))
        return;
    if (gravity_well(a) || unsynced(g)) {
        v->pending = FTL_NONE;
        notify(a, english ? "FTL request interrupted" : "干渉検知   /   超光速予約解除");
        return;
    }
    if (range_to(g, berth_center(a)) < 220 || heading_cosine(g, a->waypoint) < .985f ||
        g->drive_cd > 0 || g->warp_cd > 7 || g->energy < ftl_cost(g->drive) || hazard(g))
        return;
    v->pending = FTL_NONE;
    begin_charge(a);
}

void ftl_key(App *a) {
    Game *g = &a->g;
    if (a->voyage.pending) {
        a->voyage.pending = FTL_NONE;
        if (!g->hyper && !a->spool) {
            notify(a, english ? "H   /   FTL request cancelled" : "H   /   超光速予約解除");
            return;
        }
    }
    if (g->hyper > 0) {
        disengage(g, a->cruising ? 137 : INFINITY);
        warp_exit(a, WAKE_DRIVE);
        notify(a, english ? "H    /    Manual brake" : "H    /    手動減速");
    } else if (a->spool > 0) {
        a->spool = 0;
        notify(a, english ? "H    /    Charge cancelled" : "H    /    充填解除");
    } else
        begin_charge(a);
}

void ftl_tick(App *a, float dt, bool hit) {
    Game *g = &a->g;
    if (g->hyper > 0) {
        bool inbound = final_approach(a, 960);
        bool jammed = gravity_well(a);
        const char *reason = jammed ? (english ? "Hostile interference" : "敵の干渉で超光速解除")
                             : inbound ? (english ? "Final approach" : "目的地に接近")
                             : a->cruising ? NULL : hazard(g);
        if (reason) {
            disengage(g, jammed ? 80 : inbound ? 137 : g->realistic ? 80 : INFINITY);
            warp_exit(a, jammed ? WAKE_FORCED : WAKE_DRIVE);
            char msg[128];
            if (jammed && a->cruising && a->nav == 3 && a->voyage.route && a->interdict.raiders &&
                !final_approach(a, 1100)) {
                a->voyage.pending = FTL_RESUME;
                snprintf(msg, sizeof msg, "%s", english ? "Jammed   /   FTL will resume after contact   H to cancel"
                                                       : "妨害で減速   /   離脱後に超光速再開   H で取消");
            } else
                snprintf(msg, sizeof msg, english ? "Auto-brake    /    %s" : "自動減速    /    %s", reason);
            notify(a, msg);
        }
        return;
    }
    if (a->spool <= 0 || g->status || !ready(a, hit))
        return;
    a->spool = fmaxf(0, a->spool - dt);
    if (a->spool > .00001f)
        return;
    if (a->cruising && a->nav) {
        if (heading_cosine(g, a->waypoint) < .985f) {
            // H can be pressed as soon as a destination is selected. Hold
            // the charge through the turn, with no reactor debit until aligned.
            a->spool = .01f;
            notify(a, english ? "Aligning to course    /    H to cancel" : "針路を調整中    /    H で解除");
            return;
        }
    }
    a->spool = 0;
    // The simulation debits the reactor once, at ignition.
    step_game(g, (Input){.action = 4}, 0);
    char msg[128];
    snprintf(msg, sizeof msg,
             english ? "FTL   %d EN left    /    H to brake" : "超光速航行   残り %d EN    /    H で減速",
             (int)g->energy);
    notify(a, msg);
}

static int voyage_drive_test(int drive, bool hold) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.realistic = hold;
    a.p.drive = drive;
    a.p.port = 1;
    free_flight(&a);
    walk_enter(&a, false);
    Game *g = &a.g;
    voyage_key(&a, SDLK_F15);
    if (hold)
        voyage_key(&a, SDLK_F16);
    voyage_key(&a, SDLK_SEMICOLON);
    ftl_key(&a);
    if (!a.spool)
        return 1;
    // Cancelling navigation must cancel the pending burn without charging EN.
    voyage_key(&a, SDLK_SEMICOLON);
    if (a.spool || a.nav || g->energy != 100)
        return 1;
    voyage_key(&a, SDLK_SEMICOLON);
    ftl_key(&a);
    for (int i = 0; i < 60 && !g->hyper; i++)
        simulate(&a, (Input){0}, .1f);
    if (!g->hyper || heading_cosine(g, a.waypoint) < .985f || g->energy != 100 - ftl_cost(drive))
        return 1;
    simulate(&a, (Input){0}, .2f);
    ftl_key(&a);
    if (g->hyper || a.nav != 3 || hypotf(hypotf(g->vel.x, g->vel.y), g->vel.z) > 137.01f)
        return 1;

    // Cross the actual Ring–Umbra patrol and escape without leaving the deck.
    for (int i = 0; i < 400 && !a.interdict.warning; i++)
        simulate(&a, (Input){0}, .1f);
    if (!a.interdict.warning)
        return 1;
    if (hold) {
        a.copilot.mode = 1;
        for (int i = 0; i < 60 && !a.interdict.raiders; i++)
            simulate(&a, (Input){0}, .1f);
        if (!a.interdict.raiders)
            return 1;
    }
    ftl_key(&a);
    for (int i = 0; i < 15 && !g->hyper; i++)
        simulate(&a, (Input){0}, .1f);
    simulate(&a, (Input){0}, .1f);
    if (!g->hyper || a.interdict.warning || a.interdict.raiders || a.nav != 3)
        return 1;
    for (int i = 0; i < 900 && voyage_range(&a, 2) > 1360; i++)
        simulate(&a, (Input){0}, .1f);
    // The same activation carries us all the way to the final kilometre.
    if (!g->hyper)
        return 1;
    for (int i = 0; i < 15 && g->hyper; i++)
        simulate(&a, (Input){0}, .1f);
    if (g->hyper || voyage_range(&a, 2) < 760 || voyage_range(&a, 2) > 960)
        return 1;
    g->drive_cd = 0;
    ftl_key(&a);
    if (a.spool)
        return 1;
    for (int i = 0; i < 160 && !a.walk.docked && !a.voyage.holding; i++)
        simulate(&a, (Input){0}, .1f);
    if (a.nav || !a.walk.active || a.mission != 2)
        return 1;
    return hold ? (!a.voyage.holding || fabsf(voyage_range(&a, 2) - 500) > 10)
                : (!a.walk.docked || a.p.port != 2);
}

static int departure_charge_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    free_flight(&a);
    a.voyage = (Voyage){.route = 2, .fast = true};
    a.g.pos = berth_center(&a);
    clear_berth(&a);
    ftl_departure(&a);
    if (!a.voyage.pending || a.spool || a.g.hyper)
        return 1;
    ftl_key(&a);
    if (a.voyage.pending || a.spool || a.g.energy != 100)
        return 1;
    a.g.pos = (Vec){3000, 0, 0};
    a.waypoint = (Vec){3000, 0, 3000};
    a.g.pitch = 0;
    a.g.yaw = 1;
    a.voyage.pending = FTL_DEPART;
    ftl_departure(&a);
    if (!a.voyage.pending || a.spool)
        return 1;
    a.g.yaw = 0;
    a.g.drive_cd = .2f;
    ftl_departure(&a);
    if (!a.voyage.pending || a.spool)
        return 1;
    a.g.drive_cd = 0;
    ftl_departure(&a);
    if (a.voyage.pending || !a.spool || a.g.energy != 100)
        return 1;
    float remaining = a.spool;
    a.voyage.fast = true;
    clear_berth(&a);
    if (a.spool != remaining || a.voyage.pending)
        return 1;
    a.spool = 0;
    a.g.hyper = 1;
    a.voyage.fast = true;
    clear_berth(&a);
    return !a.g.hyper || a.voyage.pending || a.spool;
}

int ftl_test(void) {
    if (departure_charge_test())
        return 1;
    for (int drive = 0; drive < 3; drive++)
        if (voyage_drive_test(drive, false) || voyage_drive_test(drive, true))
            return 1;
    App a = {.page = FLIGHT, .preview = true};
    Game *g = &a.g;
    for (int drive = 0; drive < 3; ++drive) {
        start_game(g, 0, 0);
        a.p.drive = g->drive = drive;
        a.p.estate = drive == 1 ? 3 : 0;
        int cost = (int[]){35, 22, 50}[drive];
        float delay = (float[]){6, 4, 9}[drive];
        g->energy = cost - 1;
        ftl_key(&a);
        if (a.spool || g->hyper)
            return 1;
        g->energy = cost;
        ftl_key(&a);
        if (a.spool != (drive == 1 ? .4f : .7f))
            return 1;
        ftl_tick(&a, .2f, false);
        if (!a.spool || g->energy != cost)
            return 1;
        ftl_tick(&a, .5f, false);
        if (a.spool || g->energy || g->hyper != 1 || g->drive_cd)
            return 1;
        ftl_key(&a);
        if (g->hyper || g->drive_cd != delay)
            return 1;
    }
    start_game(g, 0, 0);
    a.p.drive = 0;
    g->unit_count = 3;
    g->units[0] = (Unit){.kind = 4, .hp = 100};
    g->units[1] = (Unit){.kind = 2, .hp = 100};
    g->units[2] = (Unit){.kind = 3, .hp = 100, .pos = {71, 0, 0}};
    ftl_key(&a);
    if (!a.spool)
        return 1;
    g->units[2].pos.x = 69;
    ftl_tick(&a, .1f, false);
    if (a.spool || g->energy != 100)
        return 1;
    g->units[2].kind = 0;
    ftl_key(&a);
    if (a.spool)
        return 1;
    g->units[2].hp = 0;
    ftl_key(&a);
    ftl_tick(&a, .1f, true);
    if (a.spool || g->energy != 100)
        return 1;
    ftl_key(&a);
    g->pos = (Vec){-397, 102, 340};
    ftl_tick(&a, .7f, false);
    if (a.spool || g->energy != 100)
        return 1;
    g->pos = (Vec){0, 0, 1270};
    ftl_key(&a);
    if (a.spool)
        return 1;
    g->pos = (Vec){0};
    ftl_key(&a);
    ftl_tick(&a, .7f, false);
    g->units[2] = (Unit){.kind = 1, .hp = 100, .pos = {80, 0, 0}};
    ftl_tick(&a, 0, false);
    if (!g->hyper)
        return 1;
    g->model = 2;
    g->stasis[2] = 1;
    ftl_tick(&a, .01f, false);
    if (!g->hyper)
        return 1;
    g->stasis[2] = 0;
    ftl_tick(&a, .01f, false);
    if (g->hyper || g->energy != 65)
        return 1;
    g->hyper = 1;
    g->pos = (Vec){-397, 102, 340};
    ftl_tick(&a, 0, false);
    return g->hyper > 0;
}
