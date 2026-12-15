#include "ops.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PAPER 0xf1f7ffffu
#define DIM 0xa7bed4ffu
#define ICE 0x7debf9ffu
#define GOLD 0xffbb54ffu
#define INK 0x071426ffu
#define FIRE 0xff725bffu

static const char *const names[] = {"IRIS", "MOLOCH", "ZENITH"};
static const char *const warnings[] = {"光線  /  射線を離脱", "突進  /  横移動で回避",
                                       "空間崩壊  /  爆心を離脱"};
static const Vec rescue[] = {{0, 0, 250}, {265, 90, 405}, {400, -55, 75}, {-130, -80, -190}, {80, 90, 300}};
static const Vec relays[] = {{-164, 68, 385}, {129, -60, 520}, {48, 129, 655}};
static const Vec tunnel[] = {{0, 0, 355}, {0, 0, 417}, {0, 0, 520}, {0, 0, 645}, {68, 20, 940}};
static Vec add(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y, a.z + b.z}; }
static Vec mul(Vec v, float s) { return (Vec){v.x * s, v.y * s, v.z * s}; }
static Vec sub(Vec a, Vec b) { return add(a, mul(b, -1)); }
static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float len(Vec v) { return sqrtf(dot(v, v)); }
static Vec unit(Vec v) { return mul(v, 1 / fmaxf(.001f, len(v))); }
static Vec clamp_pos(Vec p) { return len(p) > 1300 ? mul(unit(p), 1300) : p; }
static int enemies(const Game *g) {
    int n = 0;
    for (int i = 0; i < g->unit_count; i++)
        if (g->units[i].hp > 0 && g->units[i].kind <= 1)
            n++;
    return n;
}
static int spawn(Game *g, int kind, Vec pos, float hp) {
    int i = 0;
    while (i < g->unit_count && (g->units[i].hp > 0 || g->units[i].kind > 1))
        i++;
    if (i >= 256)
        return -1;
    if (i == g->unit_count)
        g->unit_count++;
    g->stasis[i] = 0;
    g->units[i] = (Unit){.kind = kind,
                         .pos = clamp_pos(pos),
                         .hp = hp,
                         .shield = kind == 1   ? 35
                                   : kind == 4 ? 100
                                               : 0,
                         .victim = -1};
    return i;
}
static void squad(Game *g, int n) {
    for (int i = 0; i < n; i++) {
        float t = i * 2.4f + g->time;
        Vec offset = {sinf(t) * 236, cosf(t) * 125, 280 + (i % 5) * 55};
        if (g->pos.z > 800)
            offset.z *= -1;
        int id = spawn(g, i % 6 == 5, add(g->pos, offset), 100);
        if (g->target < 0)
            g->target = id;
    }
}
static void summon(App *a, int type) {
    Game *g = &a->g;
    battleState *b = &a->battle;
    b->type = type;
    b->maximum = (875 + type * 225) * (1 + .10f * a->p.level);
    b->last_hp = b->maximum;
    Vec offset = {0, 0, g->pos.z > 800 ? -420 : 420};
    b->boss = spawn(g, 1, add(g->pos, offset), b->maximum);
    b->timer = 1.25f;
    b->phase = 1;
    b->charge = b->flash = b->warning = b->collision = 0;
    g->target = b->boss;
}
static void wave(App *a) {
    Game *g = &a->g;
    g->target = -1;
    g->status = 0;
    a->battle.boss = -1;
    squad(g, a->wave >= 8 ? 20 : 4 + 2 * a->wave);
    if (a->wave % 3 == 0)
        summon(a, (a->wave / 3 - 1) % 3);
    g->hp = fminf(100, g->hp + 20);
}
void battle_start(App *a) {
    if (!a->mode)
        return;
    battleState *b = &a->battle;
    battleState next = {.boss = -1, .spawn = 7};
    if (a->mode == 2 && a->wave > 1)
        memcpy(next.perks, b->perks, sizeof next.perks);
    *b = next;
    Game *g = &a->g;
    // Preserve the two starter escorts at the tail for fleet_start.
    Unit wing[2];
    int count = 0;
    for (int i = 0; i < g->unit_count && count < 2; i++)
        if (g->units[i].kind == 2)
            wing[count++] = g->units[i];
    g->unit_count = 0;
    g->target = -1;
    g->mission = 1;
    if (a->mode == 1)
        wave(a);
    else if (a->mode == 2) {
        summon(a, a->mission);
        squad(g, 1 + a->mission);
    } else if (a->mission == 0) {
        g->target = spawn(g, 3, rescue[0], 100);
        squad(g, 5);
    } else if (a->mission == 1) {
        g->mission = 2;
        spawn(g, 4, (Vec){0, -24, 94}, 100);
        squad(g, 7);
    } else {
        for (int i = 0; i < 3; i++)
            spawn(g, 1, relays[i], 105);
        g->target = 0;
        squad(g, 4);
    }
    for (int i = 0; i < count; i++)
        g->units[g->unit_count++] = wing[i];
}

static void impact(Game *g, float damage) {
    if (g->pivot > 0 || (g->skill_active > 0 && (g->model == 1 || g->model == 2)))
        return;
    const float hull[] = {100, 76, 160, 85, 110}, shield[] = {60, 42, 90, 54, 50};
    float scale = (shield[g->model] + 15 * g->gear[2]) / 60;
    float absorbed = fminf(damage, g->shield * scale);
    g->shield = fmaxf(0, g->shield - absorbed / scale);
    hull_damage(g, (damage - absorbed) * 100 / hull[g->model]);
    g->quiet = 3.7f;
    g->hurt = 1;
    if (g->hp <= 0)
        g->status = 2;
}
static void duel(App *a, float dt) {
    battleState *b = &a->battle;
    Game *g = &a->g;
    Unit *boss = &g->units[b->boss];
    if (b->perks[0] && boss->hp < b->last_hp)
        damage_unit(g, b->boss, (b->last_hp - boss->hp) * .21f * b->perks[0]);
    b->last_hp = boss->hp;
    if (boss->hp <= 0)
        return;
    g->shield = fminf(100, g->shield + dt * 4 * b->perks[1]);
    g->skill_cd = fmaxf(0, g->skill_cd - dt * .5f * b->perks[2]);
    int phase = boss->hp < b->maximum * .32f ? 3 : boss->hp < b->maximum * .68f ? 2 : 1;
    if (phase > b->phase) {
        b->phase = phase;
        if (enemies(g) < 12)
            squad(g, phase - 1);
        notify(a, phase == 2 ? "第二形態  /  増援接近" : "最終形態  /  攻撃加速");
    }
    b->flash = fmaxf(0, b->flash - dt);
    b->collision = fmaxf(0, b->collision - dt);
    if (b->charge > 0) {
        b->charge -= dt;
        boss->vel = b->velocity;
    }
    if (len(sub(g->pos, boss->pos)) < 30 && b->collision <= 0) {
        impact(g, 24);
        b->collision = 1;
    }
    if (g->stasis[b->boss] > 0)
        return;
    if (b->warning <= 0) {
        b->timer -= dt;
        if (b->timer <= 0) {
            b->warning = 1.7f - .15f * phase;
            b->mark = g->model == 3 && g->skill_active > 0 ? g->decoy : add(g->pos, mul(g->vel, .33f));
            audio_event(0);
        }
    } else if ((b->warning -= dt) <= 0) {
        Vec d = unit(sub(b->mark, boss->pos));
        if (!b->type) {
            Vec delta = sub(g->pos, boss->pos);
            float along = fminf(800, fmaxf(0, dot(delta, d)));
            if (len(sub(delta, mul(d, along))) < 24)
                impact(g, 34);
        } else if (b->type == 1) {
            b->velocity = mul(d, 298);
            b->charge = 1.2f;
        } else if (len(sub(b->mark, g->pos)) < 65)
            impact(g, 40);
        b->flash = .42f;
        b->timer = 5.25f - phase * .65f;
        audio_event(2);
    }
}

static void campaign(App *a, float dt) {
    Game *g = &a->g;
    battleState *b = &a->battle;
    g->status = 0;
    if (a->mission == 1) {
        Unit *ship = &g->units[0];
        ship->pos = (Vec){0, -24, 94 + 27 * g->time};
        ship->vel = (Vec){0, 0, 27};
        if (ship->hp <= 0)
            g->status = 2;
        else if (ship->pos.z >= 950)
            g->status = 1;
    } else if (!a->mission) {
        Unit *pod = &g->units[0];
        if (pod->hp <= 0) {
            if (b->stage == 4) {
                g->rescued = 4;
                g->status = 1;
                return;
            }
            pod->hp = 100;
            pod->pos = rescue[++b->stage];
            g->target = 0;
            g->shield = fminf(100, g->shield + 18);
            notify(a, b->stage == 4 ? "全員救助  /  ゲートへ" : "救助成功  /  防壁回復");
        }
    } else {
        if (!b->stage) {
            int next = -1;
            for (int i = 2; i >= 0; i--)
                if (g->units[i].hp > 0) {
                    g->units[i].pos = relays[i];
                    g->units[i].vel = (Vec){0};
                    next = i;
                }
            if (next >= 0) {
                if (g->assist)
                    g->target = next;
            } else {
                b->stage = 1;
                g->units[0] = (Unit){.kind = 3, .hp = 100, .pos = tunnel[0]};
                g->target = 0;
                notify(a, "防壁解除  /  金の環を順に通過");
            }
        } else if (g->units[0].hp <= 0) {
            g->rescued = 0;
            if (b->stage == 5) {
                g->status = 1;
                return;
            }
            g->units[0].hp = 100;
            g->units[0].pos = tunnel[b->stage++];
            g->target = 0;
            if (b->stage == 5)
                notify(a, "炉心崩壊  /  脱出せよ");
        }
    }
    if (!g->status && (b->spawn -= dt) <= 0 && enemies(g) <= 3) {
        b->spawn = 8;
        // Preserve fixed relay indices until the entire shield grid falls.
        if (a->mission != 2 || b->stage)
            squad(g, 3);
    }
}

void battle_tick(App *a, Input input, float dt) {
    (void)input;
    Game *g = &a->g;
    battleState *b = &a->battle;
    if (!a->mode || b->waiting || g->status == 2)
        return;
    if (g->hp <= 0) {
        g->status = 2;
        return;
    }
    if (a->mode == 3) {
        campaign(a, dt);
        return;
    }
    if (b->boss >= 0 && g->units[b->boss].hp > 0)
        duel(a, dt);
    if (g->status == 2)
        return;
    if (a->mode == 1) {
        if (!enemies(g)) {
            a->wave++;
            wave(a);
        }
        return;
    }
    if (b->boss < 0 || g->units[b->boss].hp > 0)
        return;
    g->status = 1;
    if (a->mission < 2) {
        b->waiting = 1;
        career_pay(a);
        save_profile(a);
        g->status = 0;
        open_ops(a, 5);
    }
}

static void center(float x, float y, float n, Color c, const char *s) {
    text(x - measure(n, s) * .5f, y, n, c, s);
}

void battle_key(App *a, SDL_Keycode key) {
    if (a->op != 5 || !a->battle.waiting)
        return;
    if (key == SDLK_UP || key == SDLK_LEFT)
        a->cursor = (a->cursor + 2) % 3;
    else if (key == SDLK_DOWN || key == SDLK_RIGHT)
        a->cursor = (a->cursor + 1) % 3;
    else {
        if (key >= SDLK_1 && key <= SDLK_3)
            a->cursor = key - SDLK_1;
        else if (key != SDLK_RETURN && key != SDLK_KP_ENTER)
            return;
        a->battle.perks[a->cursor]++;
        a->wave++;
        int next = a->mission + 1;
        open_ops(a, 0);
        start_sortie(a, next);
    }
}
void battle_draw(App *a) {
    if (!a->battle.waiting || a->mission >= 2)
        return;
    const char *titles[] = {"共振弾頭", "再生防壁", "技能加速"};
    const char *body[] = {"旗艦の装甲への追加ダメージ 15%", "毎秒シールドを 4 回復",
                          "機体スキルの再使用速度 +50%"};
    char buf[96];
    box(279, 104, 1042, 690, 0x061424ee);
    box(279, 104, 4, 690, GOLD);
    snprintf(buf, sizeof buf, "HUNT   /   %s   撃破      +%d CR", names[a->mission], a->reward);
    text(344, 162, 26, GOLD, buf);
    text(344, 221, 40, PAPER, "次の戦闘に備えて強化を選択");
    for (int i = 0; i < 3; i++) {
        float y = 322 + i * 105;
        bool active = a->cursor == i;
        box(344, y, 917, 92, active ? 0x153a4bffu : 0x0e2031ffu);
        if (active)
            box(344, y, 4, 92, ICE);
        snprintf(buf, sizeof buf, "%d    %s", i + 1, titles[i]);
        text(370, y + 28, 25, active ? ICE : PAPER, buf);
        text(633, y + 30, 22, DIM, body[i]);
    }
    snprintf(buf, sizeof buf, "次の標的    /    %s     連戦終了まで有効", names[a->mission + 1]);
    text(344, 664, 21, GOLD, buf);
    text(344, 722, 19, DIM, "1 - 3   選択して出撃       ENTER   決定       ESC   離脱");
}

static void boss_overlay(const Game *g, const battleState *b) {
    const Unit *u = &g->units[b->boss];
    if (u->hp <= 0)
        return;
    Color tint = (Color[]){GOLD, FIRE, 0xd497ffffu}[b->type];
    char msg[96];
    snprintf(msg, sizeof msg, "%s     /     第 %d 形態     %d %%", names[b->type], b->phase,
             (int)ceilf(100 * u->hp / b->maximum));
    box(465, 764, 516, 61, 0x071426e8);
    center(723, 771, 20, tint, msg);
    box(483, 804, 480, 9, 0x355165ffu);
    box(483, 804, 480 * u->hp / b->maximum, 9, tint);
    for (int j = 0; j < 2; j++)
        box(483 + 480 * (j ? .68f : .32f), 802, 3, 15, INK);
    float x, y, z;
    bool seen = project(g, u->pos, &x, &y, &z);
    if (seen && z > 15) {
        float r = fminf(130, 26 * g->focal / z);
        // Keep the central silhouette visible under a moving crown of phase armor.
        if (!b->type) {
            ring(x, y, r * .89f, 2, tint);
            for (int i = 0; i < 6; i++) {
                float a = g->time * .55f + i * 1.0472f;
                float sx = x + r * .89f * cosf(a), sy = y + r * .89f * sinf(a);
                glow(sx, sy, r * .46f, 0xffb94da0u);
                disk(sx, sy, r * .06f, PAPER);
            }
        } else if (b->type == 1) {
            for (int s = -1; s <= 1; s += 2) {
                float reach = r * (b->charge > 0 ? 1.58f : 1.24f);
                tri(x + s * r * .38f, y - r * .25f, x + s * reach, y - r * .66f, x + s * r * .64f,
                    y + r * .48f, 0x772931ebu);
                line(x + s * reach, y - r * .66f, x + s * r * .64f, y + r * .48f, 3, FIRE);
            }
        } else {
            for (int i = 0; i < 3 + b->phase; i++) {
                float a = i * 6.283185f / (3 + b->phase) - g->time * .8f;
                float tip = x + cosf(a) * r * 1.32f, top = y + sinf(a) * r * 1.32f;
                float ex = x + cosf(a + .42f) * r * .6f, ey = y + sinf(a + .42f) * r * .6f;
                tri(tip, top, ex, ey, x + cosf(a) * r * .52f, y + sinf(a) * r * .52f, 0xb27cfd77u);
                line(tip, top, ex, ey, 2, tint);
            }
        }
        for (int j = 0; j < 12; j++) {
            float a = g->time * .55f + j * .523599f;
            float dx = cosf(a), dy = sinf(a);
            line(x + r * dx, y + r * dy, x + (r + 8) * dx, y + (r + 8) * dy, 2, tint);
        }
    }
    if (b->warning > 0) {
        snprintf(msg, sizeof msg, "%s     %.1f s", warnings[b->type], b->warning);
        box(578, 149, 444, 44, 0x240f17e8);
        center(800, 158, 21, FIRE, msg);
    }
    if (b->warning > 0 || b->flash > 0) {
        float mx, my, mz;
        if (project(g, b->mark, &mx, &my, &mz)) {
            float radius = fminf(310, (b->type == 2 ? 65 : 24) * g->focal / mz);
            if (b->flash > 0)
                glow(mx, my, radius * 1.5f, 0xff632180);
            ring(mx, my, radius, 3, FIRE);
            if (seen && b->type != 2)
                line(x, y, mx, my, b->flash > 0 ? 9 : 2, FIRE);
        }
    }
}

static void gates(const Game *g, const battleState *b, int mission) {
    if (mission == 1 || (mission == 2 && !b->stage))
        return;
    int first = mission == 0 ? b->stage : b->stage - 1;
    for (int i = 4; i >= first; i--) {
        if (i > first && (mission == 0 || i == 4))
            continue;
        Vec p = mission == 0 ? rescue[i] : tunnel[i];
        float x, y, z;
        if (!project(g, p, &x, &y, &z) || z < 16)
            continue;
        float radius = fminf(460, 36 * g->focal / z);
        Color c = i == first ? GOLD : 0x89eee78au;
        ring(x, y, radius, 2, c);
        for (int j = 0; j < 8; j++) {
            float a = j * .785398f + g->time * .6f;
            float dx = cosf(a), dy = sinf(a);
            line(x + dx * radius, y + dy * radius, x + dx * (radius + 9), y + dy * (radius + 9), 3, c);
        }
    }
}
void battle_hud(App *a) {
    if (!a->mode)
        return;
    Game *g = &a->g;
    battleState *b = &a->battle;
    char title[96], detail[128], stats[96];
    snprintf(stats, sizeof stats, "残敵 %d     撃墜 %d      %02d:%02d", enemies(g), g->kills,
             (int)g->time / 60, (int)g->time % 60);
    if (a->mode == 1) {
        snprintf(title, sizeof title, "無限戦    /    WAVE %02d", a->wave);
        snprintf(detail, sizeof detail, "全機撃破で報酬確定・船体回復");
    } else if (a->mode == 2) {
        snprintf(title, sizeof title, "旗艦連戦    /    %s", names[b->type]);
        snprintf(detail, sizeof detail, "旗艦を撃破    強化 %d", b->perks[0] + b->perks[1] + b->perks[2]);
    } else {
        const char *sector[] = {"BLUE MERIDIAN", "RING RUNNER", "UMBRA"};
        snprintf(title, sizeof title, "%s", sector[a->mission]);
        if (!a->mission)
            snprintf(detail, sizeof detail, "救助 %d / 4    %s", b->stage,
                     b->stage < 4 ? "金の環に接近" : "ゲートへ");
        if (a->mission == 1)
            snprintf(detail, sizeof detail, "船体 %.0f%%    護衛残り %.0f m", g->units[0].hp,
                     fmaxf(0, 950 - g->units[0].pos.z));
        if (a->mission == 2) {
            if (b->stage)
                snprintf(detail, sizeof detail, b->stage < 5 ? "炉心突入    環 %d / 4" : "脱出ゲートへ",
                         b->stage);
            else {
                int n = 0;
                for (int i = 0; i < 3; i++)
                    n += g->units[i].hp <= 0;
                snprintf(detail, sizeof detail, "中継器を破壊    %d / 3", n);
            }
        }
        gates(g, b, a->mission);
    }
    if (b->boss >= 0)
        boss_overlay(g, b);
    if (wrist_mission_active(a))
        return;
    box(54, 42, 380, 151, INK);
    box(54, 42, 4, 151, GOLD);
    text(76, 56, 23, GOLD, title);
    text(76, 100, 21, PAPER, detail);
    text(76, 149, 18, ICE, stats);
}

int battle_test(void) {
    // No health edits or forced objective transitions. Fly on assist and
    // trigger the normal pulse weapon, including its heat budget.
    for (int mode = 1; mode <= 3; mode++) {
        for (int id = mode == 2 ? 2 : 0; id < 3; id++) {
            App a = {.preview = true, .wave = 1, .mode = mode, .mission = id};
            Game *g = &a.g;
            start_game(g, 2, id);
            g->difficulty = 0;
            battle_start(&a);
            g->assist = 1;
            for (int i = 0; i < 5400 && !g->status; i++) {
                Input in = {.fire = g->heat < 90};
                step_game(g, in, 1.f / 60);
                battle_tick(&a, in, 1.f / 60);
                if (mode == 1 && a.wave >= 3)
                    break;
            }
            if (mode == 1) {
                if (a.wave != 3 || a.battle.boss < 0 || g->status)
                    return 1;
                break;
            }
            if (g->status != 1 || (mode == 2 && a.battle.phase != 3))
                return 1;
        }
    }
    return 0;
}
