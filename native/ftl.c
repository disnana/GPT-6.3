#include "ops.h"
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

static bool ready(App *a, bool hit) {
    const Game *g = &a->g;
    int cost = ftl_cost(g->drive);
    char info[128];
    const char *reason = NULL;
    if (hit)
        reason = english ? "Charge interrupted by damage" : "被弾で充填中断";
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

void ftl_key(App *a) {
    Game *g = &a->g;
    if (g->hyper > 0) {
        step_game(g, (Input){.action = 4}, 0);
        notify(a, english ? "H    /    Manual brake" : "H    /    手動減速");
    } else if (a->spool > 0) {
        a->spool = 0;
        notify(a, english ? "H    /    Charge cancelled" : "H    /    充填解除");
    } else if (ready(a, false)) {
        a->spool = a->p.estate == 3 ? .4f : .7f;
        char msg[128];
        snprintf(msg, sizeof msg,
                 english ? "Charging   %d EN    /    H to cancel" : "充填中   %d EN    /    H で解除",
                 ftl_cost(g->drive));
        notify(a, msg);
    }
}

void ftl_tick(App *a, float dt, bool hit) {
    Game *g = &a->g;
    if (g->hyper > 0) {
        const char *reason =
            gravity_well(a) ? (english ? "Pirate gravity well" : "海賊の人工重力井戸") : hazard(g);
        if (reason) {
            if (g->realistic) {
                Vec v = g->vel;
                float speed = hypotf(v.x, hypotf(v.y, v.z));
                if (speed > 80)
                    g->vel = (Vec){80 * v.x / speed, 80 * v.y / speed, 80 * v.z / speed};
            }
            step_game(g, (Input){.action = 4}, 0);
            char msg[128];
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
    a->spool = 0;
    // The simulation debits the reactor once, at ignition.
    step_game(g, (Input){.action = 4}, 0);
    char msg[128];
    snprintf(msg, sizeof msg,
             english ? "FTL   %d EN left    /    H to brake" : "超光速航行   残り %d EN    /    H で減速",
             (int)g->energy);
    notify(a, msg);
}

int ftl_test(void) {
    App a = {.page = FLIGHT, .preview = true};
    Game *g = &a.g;
    for (int drive = 0; drive < 3; ++drive) {
        start_game(g, 0, 0);
        a.p.drive = g->drive = drive;
        a.p.estate = drive == 1 ? 3 : 0;
        int cost = (int[]){35, 22, 50}[drive];
        float duration = (float[]){1.65f, 1.5f, 1.55f}[drive];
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
        if (a.spool || g->energy || fabsf(g->hyper - duration) > .001f ||
            fabsf(g->drive_cd - duration - delay) > .001f)
            return 1;
        ftl_key(&a);
        if (g->hyper || g->drive_cd <= 0)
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
