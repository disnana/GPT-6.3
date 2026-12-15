#include "crew_ai.h"
#include "ops.h"
#include "watch.inc"
#include <math.h>
#include <string.h>

// Capped practice bonuses apply only to hired seats. No action cost or
// captain override time changes with seniority.
static int training(const App *a, int role) {
    const int member[] = {0, 2, 1};
    return a->p.seat[role] == 2 ? SDL_min(4, a->p.experience[member[role]] / 3) : 0;
}

static bool automated(const App *a, int role) {
    static const int license[] = {1, 4, 2};
    int seat = a->p.seat[role];
    return seat == 1 || (seat == 2 && (a->p.staff & license[role]));
}

const char *crew_activity(const App *a, int role) {
    static const char *const states[][2] = {
        {"待機", "Ready"},        {"手動介入", "Override"},   {"追尾", "Tracking"},
        {"急行", "Closing"},      {"自動航行", "Navigation"}, {"高速航行", "Transit"},
        {"救助誘導", "Rescue"},   {"集中指示", "Focus"},      {"護衛指示", "Guard"},
        {"賞金首追跡", "Bounty"}, {"目標選択", "Select"},     {"均等配電", "Balanced"},
        {"推進優先", "Thrust"},   {"冷却優先", "Cooling"},    {"防壁優先", "Shields"},
        {"船体修復", "Repair"},   {"防壁給電", "Restore"},    {"緊急冷却", "Venting"},
        {"針路維持", "Heading"},  {"制動", "Braking"},        {"推進給電", "Boost"},
        {"追跡固定", "Locked"}};
    if ((unsigned)role >= 3)
        return "";
    if (!automated(a, role))
        return english ? "Manual" : "手動";
    int id = a->crew.hold[role] > 0 ? CREW_MANUAL : a->crew.action[role];
    return states[(unsigned)id < SDL_arraysize(states) ? id : CREW_IDLE][english];
}

static float distance(Vec a, Vec b) {
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return sqrtf(x * x + y * y + z * z);
}

static bool valid_target(const Game *g) {
    if ((unsigned)g->target >= (unsigned)g->unit_count)
        return false;
    const Unit *u = &g->units[g->target];
    return u->hp > 0 && (u->kind <= 1 || u->kind == 3);
}

static void tactical(App *a) {
    Game *g = &a->g;
    int directive = a->crew.directive[1];
    bool ena = a->p.seat[1] == 2;
    if (a->crew.timer[1] > 0 && valid_target(g))
        return;
    a->crew.timer[1] = ena ? .25f - .025f * training(a, 1) : .5f;
    bool convoy = g->mission == 2 && g->unit_count > 0 && g->units[0].kind == 4;
    int mark = ena && a->bounty.price && !a->bounty.down && !a->bounty.settled ? a->bounty.target : -1;
    bool wing = false;
    float best = INFINITY;
    int target = -1;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->hp <= 0)
            continue;
        if (u->kind == 2)
            wing = true;
        if (u->kind > 1 && u->kind != 3)
            continue;
        bool precise = directive == AI_NEAREST || directive == AI_HEAVY || directive == AI_RESCUE;
        float score = distance(u->pos, convoy && !precise ? g->units[0].pos : g->pos);
        if (precise) {
            if (u->kind == 3)
                score += directive == AI_RESCUE ? -10000 : 10000;
            if (directive == AI_HEAVY && u->kind == 1)
                score -= 5000;
        } else {
            if (i == g->target)
                score -= 50;
            if (i == mark && !convoy)
                score -= 240;
            if (u->kind == 3)
                score -= 10000;
        }
        if (directive == AI_LOCK && i == g->target)
            score = -12000;
        if (a->mode == 3 && u->kind == 3)
            score = -15000;
        // Keep campaign relays in the same order as battle.c.
        if (a->mode == 3 && a->mission == 2 && !a->battle.stage && i < 3)
            score = -20000.f + i;
        if (score < best) {
            best = score;
            target = i;
        }
    }
    bool protect = directive == AI_PROTECT;
    if (target < 0 && !(protect && wing)) {
        a->crew.action[1] = CREW_IDLE;
        return;
    }
    if (target >= 0)
        g->target = target;
    bool pod = target >= 0 && g->units[target].kind == 3;
    bool escort = convoy && g->units[0].shield < 55;
    bool defensive = g->shield < 30 && directive != AI_PURSUIT;
    int order = pod || protect || escort || defensive ? 0 : 1;
    if (wing && g->order_cd <= 0) {
        // Rust action 10 toggles the order and owns the cooldown.
        g->order = 1 - order;
        step_game(g, (Input){.action = 10}, 0);
    }
    a->crew.action[1] = directive == AI_LOCK                        ? CREW_LOCK
                        : pod                                       ? CREW_RESCUE
                        : target >= 0 && target == mark && !protect ? CREW_MARK
                        : wing && g->order_active > 0               ? (g->order ? CREW_FOCUS : CREW_SCREEN)
                                                                    : CREW_SEARCH;
}

static void helm(App *a, Input *in) {
    Game *g = &a->g;
    int directive = a->crew.directive[0];
    bool course = directive == AI_COURSE || directive == AI_BRAKE;
    if (!automated(a, 0) || directive == AI_STANDBY || a->crew.hold[0] > 0 || a->nav || a->spool > 0 ||
        g->hyper > 0 || (!course && !valid_target(g))) {
        if (a->crew.piloting)
            g->assist = 0;
        a->crew.piloting = false;
        a->crew.action[0] = a->nav ? CREW_NAV : a->spool > 0 || g->hyper > 0 ? CREW_TRANSIT : CREW_IDLE;
        return;
    }
    if (course) {
        g->assist = 0;
        a->crew.piloting = false;
        if (directive == AI_BRAKE && g->realistic)
            in->brake = 1;
        a->crew.action[0] = in->brake ? CREW_BRAKE : CREW_COURSE;
        return;
    }
    if (!g->assist) {
        a->crew.piloting = true;
        g->assist = 1;
    }
    const Unit *target = &g->units[g->target];
    bool closing = a->crew.action[0] == CREW_CATCHUP;
    a->crew.action[0] = target->kind == 3 ? CREW_RESCUE : CREW_FOLLOW;
    bool pursuit = directive == AI_PURSUIT && target->kind <= 1;
    if ((!pursuit && a->p.seat[0] != 2) || g->boost < (closing ? 55 : 85) || directive == AI_PROTECT ||
        directive == AI_COOL)
        return;
    // Iro closes long gaps autonomously. Pursuit also authorizes AI to boost.
    float d = distance(g->pos, target->pos);
    if (d < (pursuit ? 380 : 460) - 15 * training(a, 0))
        return;
    float c = cosf(g->pitch);
    float along = (target->pos.x - g->pos.x) * sinf(g->yaw) * c +
                  (target->pos.y - g->pos.y) * sinf(g->pitch) + (target->pos.z - g->pos.z) * cosf(g->yaw) * c;
    if (along > d * .95f) {
        in->boost = 1;
        a->crew.action[0] = CREW_CATCHUP;
    }
}

static void engineering(App *a) {
    Game *g = &a->g;
    if (a->crew.timer[2] > 0)
        return;
    bool noa = a->p.seat[2] == 2;
    a->crew.timer[2] = noa ? .25f - .025f * training(a, 2) : .5f;
    // A captain's directive takes precedence over adaptive resource spending.
    // Action 7 retains the same cost and recharge delay as manual transfer.
    int directive = a->crew.directive[2];
    if (directive >= AI_PURSUIT && directive <= AI_BOOST) {
        static const int priority[] = {0, 1, 3, 2, 0, 0, 0, 1};
        g->priority = priority[directive];
        bool repair = directive == AI_REPAIR && g->hp <= 78;
        bool boost = directive == AI_BOOST && g->boost <= 35;
        bool recharge = g->priority == 3 && g->shield <= 46;
        bool vent = g->priority == 2 && g->heat >= 75;
        a->crew.action[2] = CREW_BALANCE + g->priority;
        if ((recharge || vent || repair || boost) && g->energy >= 40) {
            step_game(g, (Input){.action = 7}, 0);
            a->crew.action[2] = repair ? CREW_REPAIR : boost ? CREW_BOOST : vent ? CREW_VENT : CREW_RECHARGE;
            a->crew.timer[2] = 2.f;
        }
        return;
    }
    // Noa repairs early. Automatic distribution alone reserves the last 40 EN
    // for critical damage. Never draw power from a charging drive.
    bool repair = g->hp < (noa ? 65 : 35);
    bool recharge = g->shield < (noa ? 25 : 12);
    if ((repair || recharge) && g->energy >= 40) {
        g->priority = repair ? 0 : 3;
        step_game(g, (Input){.action = 7}, 0);
        a->crew.action[2] = repair ? CREW_REPAIR : CREW_RECHARGE;
        a->crew.timer[2] = 2.f;
        return;
    }
    if (g->shield < 30)
        g->priority = 3;
    else if (g->heat > (g->priority == 2 ? 38 : noa ? 56 : 72))
        g->priority = 2;
    else if (g->shield < (g->priority == 3 ? 85 : 55))
        g->priority = 3;
    else if (g->boost < (g->priority == 1 ? 80 : 40))
        g->priority = 1;
    else
        g->priority = 0;
    a->crew.action[2] = CREW_BALANCE + g->priority;
}

// Split a frame spanning a handover so neither specialist gets double time.
static void watch_tick(App *a, float dt) {
    if (!a->watch || a->walk.docked || a->market.moored || a->g.hyper > 0 || a->spool > 0)
        return;
    if (!(a->p.staff & 7)) {
        a->watch = 0;
        return;
    }
    if ((unsigned)a->shift >= 3)
        a->shift = 2;
    if (!on_watch(a))
        a->watch_time = 0;
    while (dt > 0 || a->watch_time <= 0) {
        if (a->watch_time <= 0) {
            do
                a->shift = (a->shift + 1) % 3;
            while (!on_watch(a));
            a->watch_time = WATCH_SECONDS;
            continue;
        }
        float t = fminf(dt, a->watch_time);
        Game *g = &a->g;
        switch (a->shift) {
        case 0:
            g->dash_cd = fmaxf(0, g->dash_cd - .25f * t);
            break;
        case 1:
            g->heat = fmaxf(0, g->heat - 4 * t);
            break;
        case 2:
            g->order_cd = fmaxf(0, g->order_cd - .25f * t);
            break;
        }
        a->watch_time -= t;
        dt -= t;
    }
}

void crew_ai(App *a, Input *in, float dt) {
    if (a->g.status || dt <= 0)
        return;
    watch_tick(a, dt);
    for (int i = 0; i < 3; i++) {
        a->crew.hold[i] = fmaxf(0, a->crew.hold[i] - dt);
        a->crew.timer[i] = fmaxf(0, a->crew.timer[i] - dt);
    }
    if (automated(a, 0) && (fabsf(in->turn) > .01f || fabsf(in->lift) > .01f || in->strafe || in->bank ||
                            in->throttle || in->climb || in->boost || in->brake == 1 || in->track))
        a->crew.hold[0] = 4;
    if (in->track && automated(a, 1))
        a->crew.hold[1] = 4;
    bool transit = a->spool > 0 || a->g.hyper > 0;
    if (automated(a, 1) && a->crew.hold[1] <= 0) {
        if (a->crew.directive[1] == AI_STANDBY)
            a->crew.action[1] = CREW_IDLE;
        else if (transit)
            a->crew.action[1] = CREW_TRANSIT;
        else
            tactical(a);
    }
    helm(a, in);
    if (automated(a, 2) && a->crew.hold[2] <= 0) {
        if (a->crew.directive[2] == AI_STANDBY)
            a->crew.action[2] = CREW_IDLE;
        else if (transit)
            a->crew.action[2] = CREW_TRANSIT;
        else
            engineering(a);
    }
}

static void assign_all(App *a, int directive) {
    for (int i = 0; i < 3; i++)
        a->crew.directive[i] = directive;
}
static int directive_test(void) {
    App a = {0};
    Game *g = &a.g;
    start_game(g, 0, 1);
    g->unit_count = 2;
    g->target = 0;
    g->units[0] = (Unit){.hp = 100, .pos = {0, 0, 540}};
    g->units[1] = (Unit){.hp = 100, .kind = 2};
    g->shield = 25;
    a.p.staff = 7;
    Input in = {0};
    for (int i = 0; i < 3; i++)
        a.p.seat[i] = 1;
    assign_all(&a, AI_PURSUIT);
    crew_ai(&a, &in, .01f);
    if (!g->assist || !in.boost || g->order != 1 || !g->order_active || g->priority != 1 || g->energy != 100)
        return 1;
    assign_all(&a, AI_STANDBY);
    in = (Input){0};
    crew_ai(&a, &in, 1);
    if (g->assist || in.boost || g->energy != 100 || g->priority != 1)
        return 1;
    g->assist = 1;
    crew_ai(&a, &in, 1);
    if (!g->assist)
        return 1;

    assign_all(&a, AI_PROTECT);
    crew_ai(&a, &in, .1f);
    if (g->priority != 3 || g->energy != 60 || g->shield != 79 || g->order != 1 || in.boost)
        return 1;
    g->order_cd = 0;
    crew_ai(&a, &in, .6f);
    if (g->order != 0 || !g->order_active)
        return 1;

    assign_all(&a, AI_COOL);
    g->heat = 90;
    a.crew.hold[2] = 4;
    crew_ai(&a, &in, 3);
    if (g->heat != 90 || g->energy != 60 || g->priority != 3)
        return 1;
    a.spool = .7f;
    crew_ai(&a, &in, 1);
    if (g->heat != 90 || g->energy != 60)
        return 1;
    a.spool = 0;
    a.p.seat[2] = 2;
    crew_ai(&a, &in, .1f);
    if (g->priority != 2 || g->heat != 0 || g->energy != 20 || g->recharge_delay != 2)
        return 1;
    g->heat = 95;
    crew_ai(&a, &in, 3);
    if (g->heat != 95 || g->energy != 20)
        return 1;

    assign_all(&a, AI_PURSUIT);
    g->order_cd = 0;
    g->units[0].kind = 3;
    crew_ai(&a, &in, 1);
    return g->order != 0 || g->target != 0 || in.boost;
}

static int specific_order_test(void) {
    App a = {0};
    Game *g = &a.g;
    start_game(g, 0, 1);
    g->unit_count = 3;
    g->target = 0;
    g->units[0] = (Unit){.hp = 100, .pos = {0, 0, 540}};
    g->units[1] = (Unit){.hp = 100, .kind = 1, .pos = {0, 0, 690}};
    g->units[2] = (Unit){.hp = 100, .kind = 3, .pos = {0, 0, 120}};
    g->assist = 1;
    g->hp = 30;
    g->priority = 1;
    g->boost = 25;
    a.p.staff = 7;
    for (int i = 0; i < 3; i++)
        a.p.seat[i] = 2;
    Input in = {0};
    a.crew.directive[0] = AI_COURSE;
    a.crew.directive[1] = AI_HEAVY;
    a.crew.directive[2] = AI_SAVE;
    crew_ai(&a, &in, 1);
    if (g->assist || in.boost || g->target != 1 || g->energy != 100 || g->priority != 0)
        return 1;
    a.crew.directive[0] = AI_BRAKE;
    a.crew.directive[1] = AI_LOCK;
    a.crew.directive[2] = AI_REPAIR;
    crew_ai(&a, &in, 1);
    if (in.brake || g->assist || g->target != 1 || g->hp != 52 || g->energy != 60)
        return 1;
    g->realistic = 1;
    a.crew.directive[1] = AI_NEAREST;
    a.crew.directive[2] = AI_BOOST;
    crew_ai(&a, &in, 2);
    if (in.brake != 1 || g->assist || g->target != 0 || g->boost != 90 || g->energy != 20)
        return 1;
    in = (Input){0};
    a.nav = 1;
    a.crew.directive[1] = AI_RESCUE;
    crew_ai(&a, &in, 1);
    if (in.brake || g->target != 2)
        return 1;
    a.nav = 0;
    a.mode = 3;
    a.crew.directive[1] = AI_HEAVY;
    in.throttle = 1;
    crew_ai(&a, &in, 1);
    return in.brake || !a.crew.hold[0] || g->target != 2;
}

int crew_ai_test(void) {
    if (directive_test() || specific_order_test())
        return 1;
    App a = {0};
    Game *g = &a.g;
    start_game(g, 0, 1);
    g->unit_count = 3;
    g->units[0] = (Unit){.hp = 100, .pos = {0, 0, 600}};
    g->units[1] = (Unit){.hp = 100, .pos = {0, 0, 500}};
    g->units[2] = (Unit){.hp = 100, .kind = 2};
    g->target = 0;
    g->hp = 55;
    g->shield = 20;
    Input in = {0};
    Game before = *g;
    for (int seat = 0; seat <= 3; seat++) {
        if (seat == 1)
            continue;
        for (int i = 0; i < 3; i++)
            a.p.seat[i] = seat;
        for (int directive = AI_ADAPTIVE; directive <= AI_STANDBY; ++directive) {
            assign_all(&a, directive);
            crew_ai(&a, &in, .01f);
            if (memcmp(g, &before, sizeof before) || in.boost)
                return 1;
        }
        assign_all(&a, AI_ADAPTIVE);
    }
    for (int i = 0; i < 3; i++)
        a.p.seat[i] = 1;
    crew_ai(&a, &in, .01f);
    if (!g->assist || g->target != 1 || g->order != 0 || !g->order_active || g->priority != 3 ||
        g->energy != 100)
        return 1;
    in.turn = .5f;
    crew_ai(&a, &in, .01f);
    if (g->assist || !a.crew.hold[0])
        return 1;
    in.turn = 0;
    a.crew.hold[1] = a.crew.hold[2] = 4;
    a.p.staff = 7;
    for (int i = 0; i < 3; i++)
        a.p.seat[i] = 2;
    a.bounty.price = 100;
    a.bounty.target = 0;
    crew_ai(&a, &in, 3.9f);
    if (g->assist || g->target != 1 || g->energy != 100)
        return 1;
    a.spool = .3f;
    crew_ai(&a, &in, .2f);
    if (g->assist || g->target != 1 || g->energy != 100 || g->hyper)
        return 1;
    a.spool = 0;
    a.nav = 1;
    crew_ai(&a, &in, .1f);
    if (g->assist || in.boost || g->target != 0 || g->hp != 77 || g->energy != 60)
        return 1;
    a.nav = 0;
    crew_ai(&a, &in, .1f);
    if (!g->assist || !in.boost || g->energy != 60 || g->hyper)
        return 1;
    in = (Input){0};
    g->hyper = 1;
    crew_ai(&a, &in, .1f);
    if (g->assist || in.boost || g->energy != 60 || g->hyper != 1)
        return 1;
    g->hyper = 0;
    g->units[1].kind = 3;
    crew_ai(&a, &in, 2);
    return g->target != 1 || g->shield != 74 || g->energy != 20;
}
