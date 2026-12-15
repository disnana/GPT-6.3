#include "crew_ai.h"
#include "ops.h"
#include <math.h>

enum { COP_OFF, COP_FULL, COP_FIRE_ONLY };
enum {
    COP_SEEK,
    COP_ALIGN,
    COP_ESCORT,
    COP_RESCUE,
    COP_FIRING,
    COP_COOL,
    COP_MANUAL,
    COP_TRANSIT,
    COP_EVADE,
    COP_STANDBY,
    COP_CLEAR
};

void auto_key(App *a) {
    int mode = (a->copilot.mode + 1) % 3;
    a->copilot = (AutoState){.mode = mode};
    static const char *const names[][2] = {{"戦闘AI　解除", "Combat AI off"},
                                           {"戦闘AI　操縦と射撃", "Combat AI   Flight + fire"},
                                           {"戦闘AI　射撃のみ", "Combat AI   Fire only"}};
    notify(a, names[mode][english]);
    audio_event(SOUND_ROCKER);
}

static float gap(Vec a, Vec b) {
    float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return sqrtf(x * x + y * y + z * z);
}

static bool valid(const Game *g) {
    return (unsigned)g->target < (unsigned)g->unit_count && g->units[g->target].hp > 0;
}

// Assigned tacticians keep ownership of their orders. A solo ship follows mission objectives.
static void choose_contact(App *a) {
    Game *g = &a->g;
    if (a->p.seat[1] || a->crew.hold[1] > 0 || (a->copilot.retarget > 0 && valid(g)))
        return;
    a->copilot.retarget = .35f;
    float best = INFINITY;
    bool escort = g->mission == 2 && g->unit_count && g->units[0].kind == 4;
    int contact = -1;
    for (int i = 0; i < g->unit_count; i++) {
        Unit *u = &g->units[i];
        if (u->hp <= 0 || (u->kind > 1 && u->kind != 3))
            continue;
        float score = gap(u->pos, escort ? g->units[0].pos : g->pos);
        if (u->kind == 3)
            score -= 5000;
        else {
            if (i == g->target)
                score -= 120;
            if (i == a->market.raider && a->market.cargo > 0)
                score -= 350;
            if (a->mode == 3 && a->mission == 2 && !a->battle.stage && i < 3)
                score = -10000.f + i;
        }
        if (score < best) {
            best = score;
            contact = i;
        }
    }
    g->target = contact;
}

static void guide(App *a, Input *in) {
    Game *g = &a->g;
    AutoState *s = &a->copilot;
    choose_contact(a);
    if (!valid(g))
        return;
    const Unit *u = &g->units[g->target];
    bool rescue = u->kind == 3;
    s->activity = rescue ? COP_RESCUE : g->mission == 2 ? COP_ESCORT : COP_ALIGN;
    // Tracking is requested for this frame only; leave the pilot's L setting intact.
    in->track = 1;
    if (g->realistic)
        in->brake = 2;
    if (market_blocked(g->pos, u->pos)) {
        in->strafe = 1;
        s->activity = COP_CLEAR;
    }
    float window = evade_window(g);
    if (!rescue && window > 0 && window < .17f && !in->action) {
        in->action = g->roll > 0 ? 12 : 13;
        s->activity = COP_EVADE;
    }
    // Use the same action codes and cooldowns as the pilot. Reserve the SWIFT
    // phase dash for the pilot, since it commits to a full second of thrust.
    if (!in->action && !g->skill_cd && !s->firing_hold) {
        bool reset = g->model == 0 && (g->heat > 85 || g->boost < 35);
        bool defend = (g->model == 2 || g->model == 3) && g->shield < 42;
        bool flare = g->model == 4 && !rescue && gap(u->pos, g->pos) < 265;
        if (reset || defend || flare)
            in->action = 9;
    }
}

// Submit ordinary one-frame slot taps. The existing module resolver owns cooldowns,
// damage, visuals, sound and the actual heat cost, including linked discounts.
static int request(const App *a, float dt) {
    const Game *g = &a->g;
    if (!valid(g) || g->units[g->target].kind > 1)
        return 0;
    const Unit *u = &g->units[g->target];
    float d = gap(g->pos, u->pos);
    if (d < .01f || d > 930)
        return 0;
    float along =
        cosf(g->pitch) * (sinf(g->yaw) * (u->pos.x - g->pos.x) + cosf(g->yaw) * (u->pos.z - g->pos.z)) +
        sinf(g->pitch) * (u->pos.y - g->pos.y);
    float aim = along / d;
    if (aim < .9f || market_blocked(g->pos, u->pos))
        return 0;
    bool cluster = false;
    if (a->arsenal.cooldown[2] <= 0 && d < 460) {
        for (int i = 0; i < g->unit_count; i++) {
            if (i != g->target && g->units[i].kind <= 1 && g->units[i].hp > 0 &&
                gap(u->pos, g->units[i].pos) < 82) {
                cluster = true;
                break;
            }
        }
    }
    bool restore = a->p.module[3] == 2 && g->shield < 65;
    bool use[4] = {aim > .990f && d < 625, aim > .997f && (u->hp + u->shield > 60 || d > 625),
                   aim > .97f && d < 460 && (cluster || (u->kind == 1 && g->stasis[g->target] <= 0)),
                   d < (a->p.module[3] == 1 ? 180 : 320) &&
                       (restore || (u->kind == 1 && g->stasis[g->target] <= 0))};
    if (a->p.module[1] == 3 && aim > .997f && d < 230 && a->p.module[3] == 3)
        use[1] = true;
    if (a->p.module[3] == 3) {
        bool branded = g->stasis[g->target] > 0;
        bool combo = use[1] && a->p.module[1] == 3 && a->arsenal.cooldown[1] <= 0;
        use[3] = d < 230 && (branded || combo || cluster || u->hp <= 20);
    }
    int order[4] = {restore ? 3 : 1, cluster ? 2 : 0, restore ? 1 : 3, cluster ? 0 : 2};
    int mask = 0;
    for (int j = 0; j < 4; j++) {
        int i = order[j];
        if (!use[i] || a->arsenal.cooldown[i] > 0)
            continue;
        int candidate = mask | (1 << i);
        if (g->overdrive > dt || g->heat + link_heat(a, candidate) <= 92)
            mask = candidate;
    }
    return mask;
}

void auto_tick(App *a, Input *in, float dt) {
    AutoState *s = &a->copilot;
    Game *g = &a->g;
    if (!s->mode || dt <= 0 || g->status)
        return;
    s->flash = fmaxf(0, s->flash - dt);
    s->retarget = fmaxf(0, s->retarget - dt);
    s->helm_hold = fmaxf(0, s->helm_hold - dt);
    s->firing_hold = fmaxf(0, s->firing_hold - dt);
    s->activity = s->mode == COP_FIRE_ONLY && valid(g) ? COP_STANDBY : COP_SEEK;
    // Keep the route queued. Full AI can take the helm for the intercept,
    // while fire-only AI leaves the current course intact.
    bool contact = a->cruising && a->nav == 3 && a->interdict.raiders;
    if ((a->nav && !contact) || a->market.approach || a->market.clamp_time > 0 || a->spool > 0 || g->hyper > 0 ||
        (a->walk.active && a->walk.docked) || a->op) {
        s->activity = COP_TRANSIT;
        return;
    }
    if (a->crew.directive[1] == AI_STANDBY || a->crew.orders || a->crew.open) {
        s->activity = COP_STANDBY;
        return;
    }
    if (fabsf(in->turn) > .01f || fabsf(in->lift) > .01f || in->bank || in->strafe || in->climb ||
        in->throttle || in->track || in->brake == 1 || in->action || (in->boost && !a->crew.piloting))
        s->helm_hold = 1.5f;
    if (in->fire || a->arsenal.held || a->arsenal.tapped)
        s->firing_hold = .7f;
    if (s->mode == COP_FULL && s->helm_hold <= 0 && a->crew.hold[0] <= 0 &&
        a->crew.directive[0] < AI_STANDBY && !g->pivot)
        guide(a, in);
    else if (s->helm_hold > 0 && s->mode == COP_FULL)
        s->activity = COP_MANUAL;
    if (s->firing_hold > 0) {
        s->activity = COP_MANUAL;
        return;
    }
    if (g->pivot > 0 || g->cold || a->arsenal.jam || (g->overdrive <= 0 && g->heat > 85)) {
        if (s->activity != COP_EVADE && s->activity != COP_RESCUE)
            s->activity = a->arsenal.jam || g->heat > 85 ? COP_COOL : COP_STANDBY;
        return;
    }
    int mask = request(a, dt);
    if (mask) {
        a->arsenal.tapped |= mask;
        s->last_mask = mask;
        s->flash = .21f;
    }
    if (s->flash > 0 && s->activity != COP_EVADE && s->activity != COP_RESCUE && s->activity != COP_MANUAL)
        s->activity = COP_FIRING;
}

void auto_hud(App *a) {
    const AutoState *s = &a->copilot;
    if (!s->mode || a->crew.orders || a->free_look)
        return;
    static const char *const status[][2] = {
        {"索敵", "Scanning"}, {"追尾", "Tracking"}, {"護衛", "Escort"},       {"救助", "Rescue"},
        {"射撃中", "Firing"}, {"冷却", "Cooling"},  {"手動優先", "Override"}, {"航行優先", "Transit"},
        {"回避", "Evade"},    {"待機", "Standby"},  {"迂回", "Detour"}};
    float y = (a->console.mask & 3 || a->console.travel[0] > 0 || a->console.travel[1] > 0) ? 185 : 140;
    if (a->p.seat[0] || a->p.seat[1] || a->p.seat[2])
        y += 45;
    Color c = s->activity == COP_COOL || s->activity == COP_MANUAL ? 0xffbf67ff : 0x72efedff;
    box(612, y, 376, 35, 0x031426e0);
    box(612, y, 3, 35, c);
    text(626, y + 6, 16, c,
         s->mode == COP_FULL ? (english ? "INS   AI / FULL" : "INS   AI / 全自動")
                             : (english ? "INS   AI / FIRE" : "INS   AI / 射撃"));
    text(786, y + 6, 16, 0xf3faffff, status[s->activity][english]);
    for (int i = 0; i < 4; i++) {
        bool lit = s->flash > 0 && (s->last_mask & (1 << i));
        box(882 + 25 * i, y + 14, 19, 7, lit ? 0xffd986ff : a->arsenal.cooldown[i] > 0 ? 0x375267ff : c);
    }
}

int auto_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    start_sortie(&a, 1);
    const float dt = 1.f / 60;
    Input in = {0};
    auto_tick(&a, &in, dt);
    if (in.track || in.fire || a.arsenal.tapped)
        return 1;
    auto_key(&a);
    a.nav = 1;
    auto_tick(&a, &in, dt);
    if (in.track || a.arsenal.tapped)
        return 1;
    a.nav = 0;
    in.turn = 1;
    auto_tick(&a, &in, dt);
    if (in.track || in.turn != 1 || a.copilot.helm_hold <= 0)
        return 1;
    a.arsenal.tapped = 0;
    auto_key(&a);
    int target = a.g.target;
    in = (Input){.fire = 1};
    auto_tick(&a, &in, dt);
    if (!in.fire || a.arsenal.tapped || a.g.target != target || in.track)
        return 1;
    in = (Input){0};
    a.g.heat = 99;
    auto_tick(&a, &in, 1);
    if (a.arsenal.tapped)
        return 1;
    a.g.heat = 0;
    a.g.units[target].kind = 3;
    auto_tick(&a, &in, dt);
    if (a.arsenal.tapped)
        return 1;
    a.g.units[target].kind = 0;
    simulate(&a, in, dt);
    if (!a.arsenal.flash[0] || a.g.assist || a.g.target != target || a.arsenal.selected)
        return 1;
    auto_key(&a);
    if (a.copilot.mode != COP_OFF)
        return 1;

    {
        App combo = a;
        start_sortie(&combo, 1);
        combo.p.module[1] = combo.p.module[3] = 3;
        combo.g.yaw = combo.g.pitch = 0;
        combo.g.pos = (Vec){0};
        Unit *foe = &combo.g.units[combo.g.target];
        foe->pos = (Vec){0, 0, 175};
        if ((request(&combo, dt) & 10) != 10)
            return 1;
        foe->pos.z = 265;
        if (request(&combo, dt) & 8)
            return 1;
    }

    // Run the actual game loop, not a special AI-only simulation.
    for (int model = 0; model < 5; ++model)
        for (int real = 0; real < 2; ++real)
            for (int mode = 0; mode <= 3; mode += 3)
                for (int mission = 0; mission < 3; mission++) {
                    a = (App){.preview = true};
                    load_profile(&a);
                    a.p.realistic = real;
                    a.p.model = model;
                    a.mode = mode;
                    start_sortie(&a, mission);
                    auto_key(&a);
                    int fired = 0;
                    for (int i = 0; i < 60 * 120 && a.page == FLIGHT; i++) {
                        simulate(&a, (Input){0}, dt);
                        fired |= a.copilot.last_mask;
                        if (a.arsenal.jam)
                            return 1;
                    }
                    if (a.g.status != 1 || (mission ? !fired : a.g.rescued != (mode ? 4 : 3)))
                        return 1;
                }
    return 0;
}
