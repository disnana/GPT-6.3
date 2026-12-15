#include "ops.h"
#include <math.h>
#include <stdio.h>

// The first jump out leaves a trace. A pirate sends a boarding capsule
// along it and must maintain the link until touchdown.
static const float window = 6.f, radius = 170.f;
static float gap(Vec a, Vec b) { return hypotf(hypotf(a.x - b.x, a.z - b.z), a.y - b.y); }

static int boarder(const App *a) {
    const Game *g = &a->g;
    int best = -1;
    float range = INFINITY;
    for (int i = 1; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->kind > 1 || u->hp <= 0)
            continue;
        // Prefer a separate pirate so the pilot can still scan the bounty.
        float d = gap(u->pos, g->units[0].pos) + (i == a->bounty.target ? 4000.f : 0.f);
        if (d < range) {
            best = i;
            range = d;
        }
    }
    return best;
}

void interdict_tick(App *a, Input in, float dt) {
    (void)in;
    Game *g = &a->g;
    interdictState *s = &a->interdict;
    Unit *carrier = &g->units[0];
    if (a->mode || a->mission != 2 || g->status || g->unit_count < 2 || carrier->kind != 4 ||
        carrier->hp <= 0 || g->hp <= 0)
        return;
    if (!s->triggered && g->warp_cd > 9.f) {
        s->triggered = true;
        s->pirate = boarder(a);
        if (s->pirate < 0)
            return;
        s->left = window;
        if (!a->preview)
            audio_event(0);
    }
    if (s->left <= 0)
        return;
    bool close = gap(g->pos, carrier->pos) <= radius;
    // Keyboard commands can be applied as zero-time steps before simulate().
    // Confirm the jump at the anchor, not just a key press or timer expiry.
    bool recalled = s->returning && g->warp_cd <= 7.f && gap(g->pos, g->anchor) < 8.f;
    bool stopped = g->units[s->pirate].hp <= 0 || (recalled && close);
    s->returning = g->warp_cd > 7.f;
    s->left -= dt;
    if (!stopped && s->left > .0001f)
        return;
    s->left = 0;
    if (stopped || close) {
        carrier->shield += 25;
        notify(a, english ? "Boarding repelled    /    Carrier shield +25"
                          : "強襲阻止    /    母船シールド +25");
        if (!a->preview)
            audio_event(1);
    } else {
        float loss = fminf(25.f, fmaxf(0.f, carrier->hp - 1.f));
        carrier->hp -= loss;
        carrier->flash = 1;
        char msg[128];
        snprintf(msg, sizeof msg,
                 english ? "Boarding breach    /    Carrier hull -%.0f"
                         : "強襲艇が侵入    /    母船耐久 -%.0f",
                 loss);
        notify(a, msg);
    }
}

static int tabs(const Game *g, int target) {
    int steps = 0;
    for (int i = 1; i <= g->unit_count; i++) {
        int id = (g->target + i) % g->unit_count;
        const Unit *u = &g->units[id];
        if (u->hp > 0 && u->kind <= 1)
            steps++;
        if (id == target)
            break;
    }
    return steps;
}
void interdict_hud(App *a) {
    const interdictState *s = &a->interdict;
    const Game *g = &a->g;
    if (s->left <= 0 || g->status || a->page != FLIGHT)
        return;
    const Unit *pirate = &g->units[s->pirate];
    if (pirate->hp <= 0)
        return;
    Vec carrier = g->units[0].pos;
    float distance = gap(g->pos, carrier);
    bool guard = distance <= radius;
    bool recall = g->warp_cd > 7.f && gap(g->anchor, carrier) <= radius;
    Color tone = guard ? 0x72f5dfff : 0xff8864ff;
    char title[128], hint[144], select[48];
    if (g->target == s->pirate)
        snprintf(select, sizeof select, "%s", english ? "LOCKED" : "捕捉中");
    else
        snprintf(select, sizeof select, "TAB x%d", tabs(g, s->pirate));
    snprintf(title, sizeof title,
             english ? "BOARDING   %.1fs     Carrier   %.0f m     %s"
                     : "母船強襲まで %.1f 秒    母船 %.0f m    %s",
             s->left, distance, select);
    const char *order = guard    ? (english ? "Hold within 170 m" : "母船の170 m圏内を維持")
                        : recall ? (english ? "G to recall now" : "G で母船へ帰還")
                                 : (english ? "Guard within 170 m" : "母船の170 m圏内へ");
    snprintf(hint, sizeof hint, english ? "%s  or destroy the marked pirate" : "%s、または赤印の海賊を撃破",
             order);
    box(530, 150, 540, 69, 0x041224f5);
    box(530, 215, 540 * s->left / window, 4, tone);
    text(548, 154, 20, tone, title);
    text(548, 185, 17, 0xe1f5ffff, hint);
    float x, y, z;
    if (project(g, pirate->pos, &x, &y, &z) && x > 38 && x < 1562 && y > 240 && y < 730) {
        float r = 32 + 3 * sinf(9 * g->time);
        for (int side = -1; side <= 1; side += 2)
            for (int dy = -1; dy <= 1; dy += 2)
                line(x + side * r, y, x + side * (r + 12), y + dy * 9, 3, 0xff6858ff);
    }
}

int interdict_test(void) {
    App a = {.mission = 2, .preview = true};
    Game *g = &a.g;
    start_game(g, 0, 2);
    const Input jump = {.action = 6}, idle = {0};
    interdict_tick(&a, idle, .01f);
    if (a.interdict.triggered)
        return 1;
    // Exercise both real jumps. Initial position is inside guard range.
    g->pos = g->units[0].pos;
    step_game(g, jump, 0);
    interdict_tick(&a, idle, .01f);
    if (a.interdict.left <= 0)
        return 1;
    step_game(g, jump, 0);
    interdict_tick(&a, idle, .01f);
    if (a.interdict.left > 0 || g->units[0].shield != 125)
        return 1;
    for (int i = 0; i < 4; i++) {
        a.interdict = (interdictState){0};
        start_game(g, 0, 2);
        g->warp_cd = 10;
        a.mode = 1;
        interdict_tick(&a, idle, .01f);
        if (a.interdict.triggered)
            return 1;
        a.mode = 0;
        interdict_tick(&a, idle, .01f);
        if (i == 0)
            damage_unit(g, a.interdict.pirate, 500);
        if (i == 1)
            g->pos = g->units[0].pos;
        if (i == 3)
            g->units[0].hp = 12;
        interdict_tick(&a, idle, 5.9f);
        if (i > 0 && a.interdict.left <= 0)
            return 1;
        interdict_tick(&a, idle, .1f);
        interdict_tick(&a, idle, 7);
        if (a.interdict.left > 0 || g->units[0].shield != (i < 2 ? 125 : 100) ||
            g->units[0].hp != (i < 2    ? 100
                               : i == 2 ? 75
                                        : 1))
            return 1;
    }
    return 0;
}
