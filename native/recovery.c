#include "interior.h"
#include <math.h>
#include <stdio.h>

#include "recovery_art.inc"

static const int value[] = {1, 3, 6};

void fabricate(App *a, int slot) {
    if ((unsigned)slot >= 3 || !wrist_ops_available(a) || a->g.status || a->g.hp <= 0)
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
    int received = 0;
    for (size_t i = 0; i < SDL_arraysize(a->recovery.wrecks); i++) {
        Wreck *w = &a->recovery.wrecks[i];
        if (w->life <= 0)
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
        a->recovery.goods[w->grade-1]++;
        a->market.salvage += value[w->grade-1];
        received += value[w->grade-1];
        *w = (Wreck){0};
    }
    if (received && !a->interdict.warning && a->time >= a->notice_until) {
        char line[112];
        snprintf(line, sizeof line, english ? "Drones   /   Salvage +%d CR at port" : "ドローン回収   /   港での売却額 +%d CR",
                 received * (10 + grade(a)));
        notify(a, line);
        audio_event(SOUND_ROCKER);
    }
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
    return a.p.credits != expected || a.market.salvage || a.recovery.goods[2];
}
