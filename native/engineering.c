#include "ops.h"
#include <math.h>
#include <stdio.h>

#define L(j, e) (english ? (e) : (j))
#define ICE 0x77f5eaff
#define GOLD 0xffc768ff
#define PAPER 0xeaf8ffff
#define DIM 0x9fb7cdff
#define ALARM 0xff826aff

static const float duration = 6, recovery = 16;
static const char *const items[][2] = {{"補修材", "Patch"}, {"冷却剤", "Coolant"}, {"電力セル", "Cell"}};

static bool on_deck(const App *a) {
    return a->page == FLIGHT && a->walk.active && !a->walk.docked && !a->walk.station && !a->op &&
           !a->g.status && a->g.hp > 0;
}

static bool nearby(const App *a) { return hypotf(a->walk.x + 2.8f, a->walk.z) <= 2.2f; }

static bool trip(const App *a) { return a->arsenal.jam || a->g.cold || a->g.hyper > 0; }

static bool needed(const App *a, int slot) {
    switch (slot) {
    case 0:
        return a->g.hp < 100;
    case 1:
        return a->g.heat > 0 || a->overload > 0 || a->arsenal.jam;
    default:
        return a->g.energy < 100;
    }
}

void engineering_key(App *a, SDL_Keycode key) {
    if (!on_deck(a))
        return;
    Game *g = &a->g;
    if (key == SDLK_g) {
        if (!nearby(a))
            notify(a, L("左舷の動力炉に近づいてください", "Move to the port reactor"));
        else if (a->generator > 0)
            notify(a, L("発電機は増出力中です", "Generator boost already active"));
        else if (a->overload > 0)
            notify(a,
                   L("発電機を冷却中    /    2  冷却剤で短縮", "Generator cooling    /    2  Use coolant"));
        else if (trip(a))
            notify(a,
                   L("過熱・潜航・超光速中は増出力不可", "Boost locked during overheat, stealth or transit"));
        else {
            a->generator = duration;
            audio_event(SOUND_DEPLOY);
            notify(a, L("発電機を増出力    /    電力と防壁を回復",
                        "Generator boost    /    Recharging energy and shields"));
        }
        return;
    }

    if (key < SDLK_1 || key > SDLK_3)
        return;
    int slot = key - SDLK_1;
    if (a->p.stock[slot] <= 0) {
        notify(a, L("在庫なし    /    港で補充してください", "Empty    /    Restock at a station"));
        return;
    }
    if (!needed(a, slot)) {
        notify(a, L("使用の必要はありません", "No repairs or replenishment needed"));
        return;
    }
    if (slot == 0)
        g->hp = fminf(100, g->hp + 35);
    else if (slot == 1) {
        g->heat = fmaxf(0, g->heat - 90);
        a->overload = fmaxf(0, a->overload - 8);
        if (a->arsenal.jam && g->heat < 16) {
            a->arsenal.jam = false;
            g->fire_cd = 0;
        }
    } else
        g->energy = fminf(100, g->energy + 50);
    a->p.stock[slot]--;
    save_profile(a);
    audio_event(SOUND_SEAL);
    char msg[128];
    snprintf(msg, sizeof msg, L("%s 使用    /    残り %d", "%s used    /    %d left"), items[slot][english],
             a->p.stock[slot]);
    notify(a, msg);
}

// The regulator stays engaged after the pilot returns to the chair.
// Only credit the portion of this simulation step spent in boost.
void engineering_tick(App *a, float dt) {
    if (dt <= 0 || a->page != FLIGHT || a->g.status || (a->walk.active && a->walk.docked))
        return;
    if (a->generator > 0) {
        bool interrupted = trip(a);
        float t = interrupted ? 0 : fminf(a->generator, dt);
        a->g.energy = fminf(100, a->g.energy + 8 * t);
        a->g.shield = fminf(100, a->g.shield + 4 * t);
        a->generator = interrupted ? 0 : a->generator - t;
        if (a->generator > 0)
            return;
        dt -= t;
        a->overload = recovery;
        audio_event(SOUND_RETRACT);
        if (interrupted)
            notify(a, L("発電機    /    増出力を緊急停止", "Generator    /    Boost interrupted"));
    }
    a->overload = fmaxf(0, a->overload - dt);
}

static void gauge(float x, float y, const char *name, float v, bool high) {
    bool danger = high ? v >= 80 : v < 30;
    Color c = danger ? ALARM : ICE;
    char buf[12];
    snprintf(buf, sizeof buf, "%.0f", v);
    text(x, y, 15, DIM, name);
    text(x + 150 - measure(16, buf), y - 1, 16, c, buf);
    box(x, y + 23, 150, 4, 0x284359ff);
    box(x, y + 23, 1.5f * SDL_clamp(v, 0, 100), 4, c);
}

void engineering_hud(App *a) {
    if (!on_deck(a))
        return;
    const Game *g = &a->g;
    box(46, 130, 368, 254, 0x031325e2);
    box(46, 130, 3, 254, g->hp < 30 ? ALARM : ICE);
    gauge(65, 143, L("船体", "Hull"), g->hp, false);
    gauge(245, 143, L("防壁", "Shields"), g->shield, false);
    gauge(65, 181, L("電力", "Energy"), g->energy, false);
    gauge(245, 181, L("熱量", "Heat"), g->heat, true);
    char buf[96];
    Color c = ICE;
    if (a->generator > 0)
        snprintf(buf, sizeof buf, L("発電機   増出力   %.1f 秒", "Generator   Boost   %.1f s"), a->generator);
    else if (a->overload > 0) {
        c = GOLD;
        snprintf(buf, sizeof buf, L("発電機   冷却中   %.1f 秒", "Generator   Cooling   %.1f s"),
                 a->overload);
    } else {
        bool near = nearby(a);
        c = near ? ICE : DIM;
        snprintf(buf, sizeof buf, "%s",
                 near ? L("G   発電機を増出力   6 秒", "G   Generator boost   6 s")
                      : L("G   左舷の動力炉で増出力", "G   Boost at port reactor"));
    }
    text(65, 220, 18, c, buf);
    box(65, 250, 330, 2, 0x35536eff);
    if (a->generator > 0 || a->overload > 0)
        box(65, 250, 330 * (a->generator > 0 ? a->generator / duration : 1 - a->overload / recovery), 2, c);
    const char *effect[] = {L("船体 +35", "Hull +35"), L("熱 −90   冷却 −8秒", "Heat −90   CD −8s"),
                            L("電力 +50", "Energy +50")};
    for (int i = 0; i < 3; i++) {
        float y = 263 + i * 39;
        int count = a->p.stock[i];
        Color tint = !count ? ALARM : needed(a, i) ? ICE : DIM;
        snprintf(buf, sizeof buf, "%d", 1 + i);
        box(65, y, 27, 27, 0x14354eff);
        text(73, y + 2, 16, tint, buf);
        text(101, y + 2, 16, PAPER, items[i][english]);
        text(196, y + 3, 15, DIM, effect[i]);
        snprintf(buf, sizeof buf, "×%d", count);
        text(395 - measure(17, buf), y + 1, 17, tint, buf);
    }
}

int engineering_test(void) {
    App a = {.preview = true, .page = FLIGHT};
    a.walk.active = true;
    a.g.hp = a.g.energy = 100;
    for (int i = 0; i < 3; i++) {
        a.p.stock[i] = 2;
        engineering_key(&a, SDLK_1 + i);
        if (a.p.stock[i] != 2)
            return 1;
    }
    engineering_key(&a, SDLK_g);
    if (a.generator > 0)
        return 1;
    a.walk.x = -2;
    a.g.hp = 40;
    a.g.energy = 2;
    a.walk.docked = true;
    engineering_key(&a, SDLK_1);
    if (a.g.hp != 40)
        return 1;
    a.walk.docked = false;
    engineering_key(&a, SDLK_1);
    engineering_key(&a, SDLK_3);
    if (a.g.hp != 75 || a.g.energy != 52 || a.p.stock[0] != 1 || a.p.stock[2] != 1)
        return 1;
    engineering_key(&a, SDLK_g);
    engineering_tick(&a, 1);
    engineering_key(&a, SDLK_g);
    if (a.generator != 5 || a.g.energy != 60 || a.g.shield != 4)
        return 1;
    a.walk.active = false;
    engineering_tick(&a, 6);
    if (a.g.energy != 100 || a.g.shield != 24 || a.generator || a.overload != 15)
        return 1;
    a.walk.active = true;
    engineering_key(&a, SDLK_g);
    if (a.generator)
        return 1;
    a.g.heat = 100;
    a.arsenal.jam = true;
    engineering_key(&a, SDLK_2);
    if (a.arsenal.jam || a.g.heat != 10 || a.overload != 7 || a.p.stock[1] != 1)
        return 1;
    engineering_tick(&a, 7);
    engineering_key(&a, SDLK_g);
    a.g.hyper = 1;
    engineering_tick(&a, 1);
    if (a.generator || a.g.shield != 24 || a.overload != 15)
        return 1;
    a.p.stock[0] = 0;
    engineering_key(&a, SDLK_1);
    return a.g.hp != 75 || a.p.stock[0] != 0;
}
