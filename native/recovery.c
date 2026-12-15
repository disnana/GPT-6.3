#include "interior.h"
#include <math.h>
#include <stdio.h>

enum { MAX_PRIZES = 99, MAX_SPARES = 999 };

static bool can_capture(const App *a, const Wreck *w) {
    return a->capture_mode && w->grade == 3 && a->p.prizes < MAX_PRIZES;
}

#include "recovery_art.inc"

static const int value[] = {1, 3, 6};

static bool workshop_open(const App *a) {
    return wrist_ops_available(a) && !a->g.status && a->g.hp > 0;
}

void capture_key(App *a) {
    if (!workshop_open(a))
        return;
    a->capture_mode = !a->capture_mode;
    if (a->capture_mode)
        notify(a, english ? "Capture intact heavy hulls first" : "拿捕優先   /   損傷の少ない重艦を確保");
    else
        notify(a, english ? "Salvage all hulls" : "素材優先   /   すべての残骸から素材を回収");
    audio_event(SOUND_ROCKER);
}

void prize_action(App *a, int action) {
    if ((unsigned)action > 1 || !workshop_open(a))
        return;
    Profile *p = &a->p;
    if (!p->prizes) {
        notify(a, english ? "No captured hulls" : "拿捕した船体がありません");
        return;
    }
    if (!action) {
        if (p->spares > MAX_SPARES - 3) {
            notify(a, english ? "Need room for 3 spares" : "部品の空きが 3 個分必要です");
            return;
        }
        p->spares += 3;
        notify(a, english ? "Hull stripped   /   Spares +3" : "拿捕艦を解体   /   部品 +3");
    } else {
        if (p->count >= (int)SDL_arraysize(p->wing)) {
            notify(a, english ? "Fleet full" : "艦隊の機数が上限です");
            return;
        }
        if (p->spares < 2) {
            notify(a, english ? "Restoration needs 2 spares" : "復元には部品が 2 個必要です");
            return;
        }
        // Apply the new roster at next launch, preserving live unit indices.
        p->spares -= 2;
        p->wing[p->count++] = (Wing){.model = 2, .active = 1, .chip = 4, .chips = 1 | (1 << 4), .parts = 1};
        notify(a, english ? "ATLAS restored   /   Salvage wing ready next sortie"
                          : "ATLAS 復元   /   次回出撃から回収役として参加");
    }
    p->prizes--;
    save_profile(a);
    audio_event(SOUND_SEAL);
}

void fabricate(App *a, int slot) {
    if ((unsigned)slot >= 3 || !workshop_open(a))
        return;
    if (a->p.stock[slot] >= 9) {
        notify(a, english ? "Fabricator   /   Storage full" : "船内工房   /   補給品の在庫上限です");
        return;
    }
    if (a->recovery.goods[slot] < 1 || a->market.salvage < value[slot]) {
        notify(a, english ? "Fabricator   /   Missing salvage" : "船内工房   /   回収素材が不足しています");
        return;
    }
    a->recovery.goods[slot]--;
    a->market.salvage -= value[slot];
    a->p.stock[slot]++;
    save_profile(a);
    const char *items[][2] = {{"補修材", "Patch"}, {"冷却剤", "Coolant"}, {"電力セル", "Cell"}};
    char msg[100];
    snprintf(msg, sizeof msg, english ? "Fabricated %s   /   %d in stock" : "船内工房   /   %sを製造    在庫 %d",
             items[slot][english], a->p.stock[slot]);
    notify(a, msg);
    audio_event(SOUND_SEAL);
}

static float distance_to(Vec p, Vec q) {
    return hypotf(p.y-q.y, hypotf(p.x-q.x, p.z-q.z));
}

static void register_wreck(App *a, Vec pos, int quality) {
    Wreck *free_slot = NULL;
    for (size_t i = 0; i < SDL_arraysize(a->recovery.wrecks); i++) {
        Wreck *w = &a->recovery.wrecks[i];
        if (w->life <= 0) {
            free_slot = w;
            break;
        }
        if (!w->working && (!free_slot || w->life < free_slot->life))
            free_slot = w;
    }
    if (free_slot)
        *free_slot = (Wreck){.pos = pos, .grade = quality, .life = 60};
}

void recovery_tick(App *a, float dt) {
    Game *g = &a->g;
    if (dt <= 0 || g->hp <= 0)
        return;
    int teams = a->p.carrier ? 3 : 1;
    for (int i = 0; i < g->unit_count; i++) {
        Unit *u = &g->units[i];
        if (g->wreck[i]) {
            register_wreck(a, u->pos, g->wreck[i]);
            g->wreck[i] = 0;
        }
        if (u->hp > 0 && u->kind == 2 && g->chip[i] == 4 && teams < 6)
            teams++;
    }
    a->recovery.teams = teams;
    a->recovery.range = a->p.carrier ? 950 : 580;
    bool standby = g->hyper || a->spool || a->market.approach;
    int received = 0, captured = 0;
    // Keep the partition fixed for the tick, even when the last berth fills.
    bool prioritize = a->capture_mode && a->p.prizes < MAX_PRIZES;
    for (int priority = prioritize; priority >= 0; priority--) {
        for (size_t i = 0; i < SDL_arraysize(a->recovery.wrecks); i++) {
            Wreck *w = &a->recovery.wrecks[i];
            if (w->life <= 0 || (prioritize && w->grade == 3) != priority)
                continue;
            w->life -= dt;
            w->age += dt;
            float d = distance_to(g->pos, w->pos);
            w->working = !standby && teams && d <= a->recovery.range && w->life > 0;
            if (!w->working)
                continue;
            teams--;
            w->progress += dt / (1.25f + .32f*w->grade + d*.002f);
            if (w->progress < 1)
                continue;
            if (can_capture(a, w)) {
                a->p.prizes++;
                captured++;
            } else {
                a->recovery.goods[w->grade-1]++;
                a->market.salvage += value[w->grade-1];
                received += value[w->grade-1];
            }
            *w = (Wreck){0};
        }
    }
    if (captured) {
        save_profile(a);
        if (!a->interdict.warning) {
            char line[112];
            snprintf(line, sizeof line, english ? "Heavy hull captured +%d   /   In reserve %d"
                                                : "重艦を拿捕 +%d   /   保管船体 %d", captured, a->p.prizes);
            notify(a, line);
            audio_event(SOUND_SEAL);
        }
        return;
    }
    if (received && !a->interdict.warning && a->time >= a->notice_until) {
        char line[112];
        snprintf(line, sizeof line, english ? "Drones   /   Salvage +%d CR at port" : "ドローン回収   /   港での売却額 +%d CR",
                 received * (10 + grade(a)));
        notify(a, line);
        audio_event(SOUND_ROCKER);
    }
}

static int capture_test(App *a) {
    Game *g = &a->g;
    Profile *p = &a->p;
    capture_key(a);
    if (!a->capture_mode)
        return 1;
    // A single team must choose the intact heavy hull over the damaged one.
    p->carrier = 0;
    g->difficulty = 1;
    g->unit_count = 3;
    for (int i = 0; i < 3; i++) {
        g->units[i] = (Unit){.kind = 1, .pos.z = 100, .hp = 10};
        damage_unit(g, i, i == 0 ? 40 : i == 1 ? 16 : 500);
    }
    recovery_tick(a, .1f);
    if (a->recovery.wrecks[0].working || !a->recovery.wrecks[1].working || a->recovery.wrecks[2].life)
        return 1;
    for (int i = 0; i < 55; i++)
        recovery_tick(a, .1f);
    if (p->prizes != 1 || a->recovery.goods[1] != 1 || a->recovery.goods[2] || a->market.salvage != 3)
        return 1;
    int count = p->count;
    prize_action(a, 1);
    if (p->count != count || p->prizes != 1 || p->spares)
        return 1;
    p->spares = MAX_SPARES - 2;
    prize_action(a, 0);
    if (p->prizes != 1 || p->spares != MAX_SPARES - 2)
        return 1;
    p->spares = 0;
    prize_action(a, 0);
    prize_action(a, 0);
    if (p->prizes || p->spares != 3)
        return 1;
    p->prizes = MAX_PRIZES - 1;
    p->carrier = 1;
    register_wreck(a, g->pos, 3);
    register_wreck(a, g->pos, 3);
    for (int i = 0; i < 30; i++)
        recovery_tick(a, .1f);
    if (p->prizes != MAX_PRIZES || a->recovery.goods[2] != 1 || a->market.salvage != 9)
        return 1;
    p->count = SDL_arraysize(p->wing);
    prize_action(a, 1);
    if (p->prizes != MAX_PRIZES || p->spares != 3)
        return 1;
    p->count = count;
    prize_action(a, 1);
    Wing w = p->wing[count];
    capture_key(a);
    return a->capture_mode || p->count != count + 1 || p->prizes != MAX_PRIZES - 1 ||
           p->spares != 1 || !w.active || w.model != 2 || w.chip != 4 || w.chips != 17 ||
           w.parts != 1 || g->unit_count != 3;
}

int recovery_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    free_flight(&a);
    Game *g = &a.g;
    g->difficulty = 1;
    g->unit_count = 3;
    for (int i = 0; i < 3; i++)
        g->units[i] = (Unit){.kind = i != 0, .pos.z = i == 1 ? 700 : 100, .hp = 10};
    damage_unit(g, 0, 20);
    damage_unit(g, 1, 16);
    damage_unit(g, 2, 500);
    recovery_tick(&a, .1f);
    if (!a.recovery.wrecks[0].working || a.recovery.wrecks[1].working || a.recovery.wrecks[2].life)
        return 1;
    a.p.carrier = 1;
    for (int i = 0; i < 55; i++)
        recovery_tick(&a, .1f);
    if (a.recovery.goods[0] != 1 || a.recovery.goods[2] != 1 || a.market.salvage != 7)
        return 1;
    a.p.stock[2] = 9;
    fabricate(&a, 2);
    if (a.market.salvage != 7 || a.p.stock[2] != 9)
        return 1;
    a.p.stock[2] = 2;
    fabricate(&a, 2);
    fabricate(&a, 2);
    if (a.p.stock[2] != 3 || a.recovery.goods[2] || a.market.salvage != 1)
        return 1;
    int expected = a.p.credits + 1*(10 + grade(&a));
    g->pos = a.market.previous = berth_center(&a);
    market_tick(&a, (Input){0}, .01f);
    market_tick(&a, (Input){0}, .01f);
    if (a.p.credits != expected || a.market.salvage || a.recovery.goods[2])
        return 1;
    free_flight(&a);
    return capture_test(&a);
}
