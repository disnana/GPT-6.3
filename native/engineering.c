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
static const float transfer_time = 2.5f, transfer_rate = 20;
static const char *const items[][2] = {{"補修材", "Patch"}, {"冷却剤", "Coolant"}, {"電力セル", "Cell"}};

static const float eclipse_time = 2, eclipse_cost = 60, eclipse_recovery = 4;

static bool stellar_target(const Game *g) {
    if ((unsigned)g->target >= (unsigned)g->unit_count)
        return false;
    const Unit *u = &g->units[g->target];
    return u->hp > 0 && (u->kind == 0 || u->kind == 1);
}

static bool interrupted(const App *a) {
    return a->page != FLIGHT || a->g.status || a->g.hp <= 0 || a->walk.active || a->op || a->crew.open ||
           a->crew.orders || a->console.pointer || a->free_look || a->nav || a->market.approach ||
           a->market.clamp_time > 0 || a->spool > 0 || a->g.hyper > 0;
}

void eclipse_input(App *a, bool held, float dt) {
    Game *g = &a->g;
    bool pressed = held && !a->eclipse_held;
    a->eclipse_held = held;
    if (interrupted(a) || a->eclipse_lock > 0) {
        a->eclipse_charge = 0;
        return;
    }
    if (held && dt <= 0) {
        if (pressed)
            a->eclipse_held = false;
        return;
    }
    if (!pressed && !a->eclipse_charge)
        return;
    if (!stellar_target(g) || (!pressed && g->target != a->eclipse_target)) {
        a->eclipse_charge = 0;
        notify(a, L("星蝕   /   敵を選択してください", "Starfall   /   Select a hostile"));
        return;
    }
    if (pressed) {
        if (g->energy < eclipse_cost) {
            notify(a, L("星蝕   /   電力 60 EN が必要です", "Starfall   /   60 EN required"));
            return;
        }
        a->eclipse_target = g->target;
        audio_event(SOUND_DEPLOY);
    }
    a->eclipse_point = g->units[g->target].pos;
    if (!held) {
        bool ready = a->eclipse_charge >= eclipse_time;
        a->eclipse_charge = 0;
        if (!ready) {
            notify(a, L("星蝕   /   充填中止", "Starfall   /   Charge cancelled"));
            audio_event(SOUND_RETRACT);
            return;
        }
        a->eclipse_lock = eclipse_recovery;
        g->recharge_delay = fmaxf(g->recharge_delay, eclipse_recovery);
        g->shot = 1;
        g->victim = g->target;
        g->cold = 0;
        bool boss = (a->mode == 1 || a->mode == 2) && a->battle.boss == g->target && a->battle.maximum > 0;
        damage_unit(g, g->target, boss ? fminf(420, a->battle.maximum * .25f) : 420);
        audio_module(2, 2);
        audio_event(SOUND_COUNTER);
        return;
    }
    // Rust decrements this timer before crediting each passive generation step.
    // Do not shorten a longer lock already imposed by another ship system.
    g->recharge_delay = fmaxf(g->recharge_delay, dt + .0001f);
    if (a->eclipse_charge >= eclipse_time)
        return;
    float next = a->eclipse_charge + dt;
    if (next >= eclipse_time - .00005f)
        next = eclipse_time;
    float cost = (next - a->eclipse_charge) * (eclipse_cost / eclipse_time);
    if (g->energy + .001f < cost) {
        a->eclipse_charge = 0;
        notify(a, L("星蝕   /   電力不足で中止", "Starfall   /   Out of energy"));
        audio_event(SOUND_RETRACT);
        return;
    }
    g->energy = fmaxf(0, g->energy - cost);
    a->eclipse_charge = next;
    if (next >= eclipse_time)
        audio_event(SOUND_PANEL);
}

void eclipse_hud(const App *a) {
    if ((!a->eclipse_charge && !a->eclipse_lock) || interrupted(a))
        return;
    bool locked = a->eclipse_lock > 0;
    bool ready = a->eclipse_charge >= eclipse_time;
    float fraction = locked ? 1 - a->eclipse_lock / eclipse_recovery : a->eclipse_charge / eclipse_time;
    Color tint = locked ? GOLD : ready ? ICE : 0xcbb2ffff;
    char state[96];
    if (locked)
        snprintf(state, sizeof state, L("発電停止   %.1f 秒", "Generator offline   %.1f s"), a->eclipse_lock);
    else if (ready)
        snprintf(state, sizeof state, "%s", L("キーを離して解放", "Release / to unleash"));
    else
        snprintf(state, sizeof state, L("充填   %d%%    %.0f EN", "Charging   %d%%    %.0f EN"),
                 (int)(100 * fraction), a->g.energy);
    box(608, 627, 384, 41, 0x061327ee);
    text(624, 635, 17, tint, L("/    星蝕", "/    STARFALL"));
    text(976 - measure(17, state), 635, 17, PAPER, state);
    box(608, 665, 384, 3, 0x384360ff);
    box(608, 665, 384 * fraction, 3, tint);
}

static bool on_deck(const App *a) {
    return a->page == FLIGHT && a->walk.active && !a->walk.docked && !a->walk.station && !a->op &&
           !a->g.status && a->g.hp > 0;
}

static bool nearby(const App *a) { return hypotf(a->walk.x + 2.8f, SDL_max(0, fabsf(a->walk.z + 1) - 1)) <= 2.2f; }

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
    if (key == SDLK_v || key == SDLK_j) {
        if (!nearby(a))
            notify(a, L("左舷の動力炉に近づいてください", "Move to the port reactor"));
        else if (key == SDLK_v) {
            a->coolant_bus = (a->coolant_bus + 1) % 3;
            audio_event(SOUND_ROCKER);
        } else if (a->maintenance > 0 || a->g.hp >= 100)
            notify(a, L("修理中または船体損傷なし", "Repair active or hull intact"));
        else if (!a->p.spares)
            notify(a, L("F1 回収   /   拿捕した船を解体して部品を確保", "F1 Salvage   /   Strip a captured hull for parts"));
        else {
            a->p.spares--;
            a->maintenance = 5;
            save_profile(a);
            audio_event(SOUND_SEAL);
        }
        return;
    }
    if (key == SDLK_g || key == SDLK_4) {
        if (!nearby(a))
            notify(a, L("左舷の動力炉に近づいてください", "Move to the port reactor"));
        else if (a->eclipse_lock > 0)
            notify(a, L("星蝕   /   発電停止中", "Starfall   /   Generator offline"));
        else if (a->shield_transfer > 0)
            notify(a, L("防壁に送電中です", "Shield transfer already active"));
        else if (a->generator > 0)
            notify(a, L("発電機は増出力中です", "Generator boost already active"));
        else if (a->overload > 0)
            notify(a,
                   L("発電機を冷却中    /    2  冷却剤で短縮", "Generator cooling    /    2  Use coolant"));
        else if (trip(a) || a->spool > 0)
            notify(a, L("過熱・潜航・超光速中は操作不可", "Reactor locked during overheat, stealth or transit"));
        else if (key == SDLK_4) {
            if (a->g.shield >= 100)
                notify(a, L("防壁は満充填です", "Shields already full"));
            else if (a->g.energy <= 0)
                notify(a, L("電力不足    /    3  電力セル", "No power    /    3  Use cell"));
            else {
                a->shield_transfer = transfer_time;
                audio_event(SOUND_DEPLOY);
                notify(a, L("防壁に緊急送電    /    最大 50 EN", "Emergency shield transfer    /    Up to 50 EN"));
            }
        } else {
            a->generator = duration;
            audio_event(SOUND_DEPLOY);
            notify(a, L("発電機を増出力    /    電力と防壁を回復",
                        "Generator boost    /    Recharging energy and shields"));
        }
        return;
    }

    if (key < SDLK_1 || key > SDLK_3)
        return;
    use_supply(a, key - SDLK_1);
}

void use_supply(App *a, int slot) {
    Game *g = &a->g;
    if ((unsigned)slot >= 3 || a->page != FLIGHT || a->walk.docked || a->market.moored ||
        a->market.clamp_time || a->market.outbound || a->op || g->status || g->hp <= 0)
        return;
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
    if (a->g.hp > 0 && a->maintenance > 0) {
        float t = fminf(dt, a->maintenance);
        a->g.hp = fminf(100, a->g.hp + 10 * t);
        a->maintenance = a->g.hp >= 100 ? 0 : a->maintenance - t;
        if (!a->maintenance)
            audio_event(SOUND_RETRACT);
    }
    if (a->eclipse_charge > 0)
        return;
    if (a->eclipse_lock > 0) {
        float locked = fminf(dt, a->eclipse_lock);
        a->eclipse_lock -= locked;
        if (a->eclipse_lock < .00001f)
            a->eclipse_lock = 0;
        dt -= locked;
        if (dt <= 0)
            return;
    }
    // The auxiliary bus only draws power while its load needs it.
    if (a->coolant_bus && !a->spool && !a->g.hyper && !a->g.cold) {
        Game *g = &a->g;
        float headroom = fmaxf(0, g->energy - 25);
        if (a->coolant_bus == 1) {
            float removed = fminf(g->heat, fminf(headroom * 2, 14 * dt));
            g->heat -= removed;
            g->energy -= removed * .5f;
        } else {
            float replenished = fminf(100 - g->shield, fminf(headroom, 7 * dt));
            g->shield += replenished;
            g->energy -= replenished;
        }
    }
    // Limit both the debit and the timer to actual transfer. A nearly full
    // shield must not consume a whole frame of reactor power.
    if (a->shield_transfer > 0) {
        Game *g = &a->g;
        bool offline = trip(a) || a->spool > 0;
        float available = fmaxf(0, fminf(g->energy, 100 - g->shield));
        float amount = offline ? 0 : fminf(available, transfer_rate * fminf(dt, a->shield_transfer));
        g->energy = fmaxf(0, g->energy - amount);
        g->shield = fminf(100, g->shield + amount);
        a->shield_transfer -= amount / transfer_rate;
        if (!offline && amount < available && a->shield_transfer > .00001f)
            return;
        a->shield_transfer = 0;
        dt = fmaxf(0, dt - amount / transfer_rate);
        a->overload = recovery;
        audio_event(SOUND_RETRACT);
        if (offline)
            notify(a, L("防壁への送電を緊急停止", "Emergency shield transfer interrupted"));
    }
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
    if (nearby(a) || a->maintenance > 0 || a->coolant_bus || a->p.carrier) {
        char detail[128];
        float y = 394;
        if (nearby(a) || a->maintenance > 0 || a->coolant_bus) {
            const char *mode[] = {L("停止", "Off"), L("冷却", "Cooling"), L("防壁", "Shield")};
            box(46, y, 368, 72, 0x06172be8);
            snprintf(detail, sizeof detail, L("V  補助出力  %s    予備 25 EN", "V  Aux  %s    Reserve 25 EN"), mode[a->coolant_bus]);
            text(65, y + 7, 17, ICE, detail);
            if (a->maintenance > 0)
                snprintf(detail, sizeof detail, L("船体修理  +10/秒    残り %.1f 秒", "Repair  +10/s    %.1f s"), a->maintenance);
            else
                snprintf(detail, sizeof detail, L("J  船体修理 +50    予備部品 ×%d", "J  Repair +50    Spares ×%d"), a->p.spares);
            text(65, y + 38, 17, a->maintenance ? GOLD : PAPER, detail);
            y += 77;
        }
        if (a->p.carrier) {
            Vec c = a->market.carrier, p = g->pos;
            float d = hypotf(hypotf(c.x - p.x, c.y - p.y), c.z - p.z);
            box(46, y, 368, 36, 0x06172be8);
            snprintf(detail, sizeof detail, L("M  母艦格納庫    %.0f / 260 m", "M  Carrier bay    %.0f / 260 m"), d);
            text(65, y + 7, 17, d <= 260 ? GOLD : DIM, detail);
        }
    }
    gauge(65, 143, L("船体", "Hull"), g->hp, false);
    gauge(245, 143, L("防壁", "Shields"), g->shield, false);
    gauge(65, 181, L("電力", "Energy"), g->energy, false);
    gauge(245, 181, L("熱量", "Heat"), g->heat, true);
    char buf[96];
    Color c = ICE;
    if (a->eclipse_lock > 0) {
        c = GOLD;
        snprintf(buf, sizeof buf, L("星蝕   発電停止   %.1f 秒", "Starfall   Offline   %.1f s"),
                 a->eclipse_lock);
    } else if (a->shield_transfer > 0)
        snprintf(buf, sizeof buf, L("防壁へ送電   20 EN/秒   %.1f 秒", "Shields   20 EN/s   %.1f s"),
                 a->shield_transfer);
    else if (a->generator > 0)
        snprintf(buf, sizeof buf, L("発電機   増出力   %.1f 秒", "Generator   Boost   %.1f s"), a->generator);
    else if (a->overload > 0) {
        c = GOLD;
        snprintf(buf, sizeof buf, L("発電機   冷却中   %.1f 秒", "Generator   Cooling   %.1f s"),
                 a->overload);
    } else {
        bool near = nearby(a);
        c = near ? ICE : DIM;
        snprintf(buf, sizeof buf, "%s",
                 near ? L("G 増出力   /   4 防壁へ送電  最大50", "G Boost   /   4 Shields up to +50")
                      : L("左舷の動力炉   G 増出力   4 防壁", "Port reactor   G Boost   4 Shield"));
    }
    text(65, 220, 18, c, buf);
    box(65, 250, 330, 2, 0x35536eff);
    if (a->shield_transfer > 0)
        box(65, 250, 330 * a->shield_transfer / transfer_time, 2, c);
    else if (a->generator > 0 || a->overload > 0)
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

static int eclipse_test(void) {
    App a = {.preview = true, .page = FLIGHT};
    Game *g = &a.g;
    start_game(g, 0, 1);
    g->unit_count = 2;
    g->target = 0;
    g->units[0] = (Unit){.hp = 100, .kind = 3};
    g->units[1] = (Unit){.hp = 100, .pos = {0, 0, 186}};
    eclipse_input(&a, true, 1);
    if (a.eclipse_charge || g->energy != 100)
        return 1;
    eclipse_input(&a, false, .01f);
    g->units[0].kind = 0;
    eclipse_input(&a, true, .5f);
    eclipse_input(&a, false, .01f);
    if (a.eclipse_charge || a.eclipse_lock || g->energy != 85 || g->units[0].hp != 100)
        return 1;
    eclipse_input(&a, true, .5f);
    g->target = 1;
    eclipse_input(&a, true, 2);
    eclipse_input(&a, false, .01f);
    if (a.eclipse_charge || a.eclipse_lock || g->energy != 70 || g->units[1].hp != 100)
        return 1;
    a.generator = 5;
    g->energy = 60;
    float dt = 1.f / 60;
    for (int i = 0; i < 140; i++) {
        eclipse_input(&a, true, dt);
        step_game(g, (Input){0}, dt);
        engineering_tick(&a, dt);
    }
    if (a.eclipse_charge != eclipse_time || g->energy > .001f || a.generator != 5)
        return 1;
    eclipse_input(&a, false, dt);
    if (g->units[1].hp || g->units[0].hp != 100 || a.eclipse_lock != eclipse_recovery || a.eclipse_charge ||
        a.eclipse_point.z != g->units[1].pos.z)
        return 1;
    for (int i = 0; i < 239; i++) {
        step_game(g, (Input){0}, dt);
        engineering_tick(&a, dt);
    }
    if (!a.eclipse_lock || g->energy > .001f || a.generator != 5)
        return 1;
    engineering_tick(&a, .5f);
    if (a.eclipse_lock || g->energy <= 0 || a.generator >= 5)
        return 1;

    g->target = 0;
    g->energy = 100;
    g->units[0] = (Unit){.kind = 1, .hp = 900};
    a.mode = 2;
    a.battle.maximum = 900;
    a.battle.boss = 0;
    eclipse_input(&a, true, 2);
    a.page = PAUSE;
    eclipse_input(&a, false, dt);
    if (a.eclipse_charge || a.eclipse_lock || g->units[0].hp != 900)
        return 1;
    a.page = FLIGHT;
    g->energy = 100;
    eclipse_input(&a, true, 2);
    eclipse_input(&a, false, 0);
    return g->units[0].hp < 675 || g->units[0].hp >= 900;
}

static int transfer_test(void) {
    App a = {.preview = true, .page = FLIGHT, .walk.active = true};
    a.g.hp = a.g.energy = 100;
    engineering_key(&a, SDLK_4);
    if (a.shield_transfer)
        return 1;
    a.walk.x = -2;
    a.walk.docked = true;
    engineering_key(&a, SDLK_4);
    a.walk.docked = false;
    a.g.shield = 100;
    engineering_key(&a, SDLK_4);
    if (a.shield_transfer || a.overload)
        return 1;
    a.g.shield = 12;
    engineering_key(&a, SDLK_4);
    engineering_tick(&a, .5f);
    engineering_key(&a, SDLK_g);
    engineering_key(&a, SDLK_4);
    if (a.generator || a.shield_transfer != 2 || a.g.shield != 22 || a.g.energy != 90)
        return 1;
    a.walk.active = false;
    engineering_tick(&a, 3);
    if (a.shield_transfer || a.overload != 15 || a.g.energy != 50 || a.g.shield != 62)
        return 1;
    a.walk.active = true;
    engineering_key(&a, SDLK_4);
    if (a.shield_transfer)
        return 1;
    engineering_tick(&a, 15);
    a.g.shield = 96;
    engineering_key(&a, SDLK_4);
    engineering_tick(&a, 1);
    if (a.shield_transfer || a.g.energy != 46 || a.g.shield != 100 || fabsf(a.overload - 15.2f) > .001f)
        return 1;
    engineering_tick(&a, 16);
    a.g.shield = 10;
    a.g.energy = 5;
    engineering_key(&a, SDLK_4);
    engineering_tick(&a, .5f);
    if (a.shield_transfer || a.g.energy || a.g.shield != 15)
        return 1;
    engineering_tick(&a, 16);
    a.g.energy = 50;
    engineering_key(&a, SDLK_4);
    a.g.hyper = 1;
    engineering_tick(&a, .5f);
    return a.shield_transfer || a.g.energy != 50 || a.g.shield != 15 || a.overload != 15.5f;
}

static int maintenance_test(void) {
    App a = {.preview = true, .page = FLIGHT, .walk = {.active = true, .x = -2}, .p.spares = 2};
    a.g.hp = 40;
    a.g.heat = 76;
    a.g.energy = 32;
    engineering_key(&a, SDLK_j);
    engineering_key(&a, SDLK_j);
    engineering_key(&a, SDLK_v);
    engineering_tick(&a, 2);
    if (a.p.spares != 1 || a.g.hp != 60 || a.g.heat != 62 || a.g.energy != 25)
        return 1;
    engineering_key(&a, SDLK_v);
    a.g.energy = 50;
    a.walk.active = false;
    engineering_tick(&a, 4);
    return a.g.shield != 25 || a.g.energy != 25 || a.g.hp != 90 || a.maintenance;
}

int engineering_test(void) {
    if (maintenance_test() || eclipse_test() || transfer_test())
        return 1;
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
