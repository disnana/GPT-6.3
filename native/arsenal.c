#include "ops.h"
#include <math.h>
#include <stdio.h>

static const float period[] = {.105f, 1.35f, 3.8f, 5.f};
static const float cost[] = {7.7f, 40, 34, 24};
static const Color tint[] = {0x69f4efff, 0xffc477ff, 0x9e97ffff, 0x87bdffff};
static const Color white = 0xe9f8ffff, amber = 0xffca65ff, cyan = 0x68f4eeff;
static Vec sub(Vec p, Vec q) { return (Vec){p.x - q.x, p.y - q.y, p.z - q.z}; }
static Vec move(Vec p, Vec d, float t) { return (Vec){p.x + t * d.x, p.y + t * d.y, p.z + t * d.z}; }
static float dot(Vec p, Vec q) { return p.x * q.x + p.y * q.y + p.z * q.z; }
static float len(Vec v) { return sqrtf(dot(v, v)); }
static Vec norm(Vec v) { return move((Vec){0}, v, 1 / fmaxf(.001f, len(v))); }
static float reduce(float t, float dt) { return fmaxf(0, t - dt); }
static Vec aim(const Game *g) {
    return (Vec){sinf(g->yaw) * cosf(g->pitch), sinf(g->pitch), cosf(g->yaw) * cosf(g->pitch)};
}
static bool enemy(const Game *g, int i) {
    return i >= 0 && i < g->unit_count && g->units[i].hp > 0 && g->units[i].kind <= 1;
}
static float power(const App *a) {
    static const float impact[] = {1, .9f, 1.05f, .96f, 1.23f};
    return impact[a->g.model] * (1 + .12f * a->p.gear[0]) * (a->p.gear[5] ? 1.25f : 1) *
           (a->g.overdrive > 0 ? 1.55f : 1);
}

void arsenal_start(App *a) {
    a->arsenal = (arsenalState){.charge = 45};
    for (int i = 0; i < 6; i++)
        a->arsenal.darts[i].target = -1;
    if (!(a->p.mask & 15))
        a->p.mask = 15;
}

void arsenal_draw(App *a) { (void)a; }

static void discharge(App *a) {
    Game *g = &a->g;
    arsenalState *s = &a->arsenal;
    if (s->charge < 100) {
        notify(a, "敵機をかすめて蓄電");
        return;
    }
    s->charge = 0;
    g->shield = fminf(100, g->shield + 20);
    s->jumps = 0;
    s->arc_time = .4f;
    Vec origin = g->pos;
    bool visited[256] = {0};
    // Select the nearest valid hop, independent of spawn order.
    for (;;) {
        int pick = -1;
        float best = 285;
        for (int i = 0; i < g->unit_count; i++) {
            if (visited[i] || !enemy(g, i))
                continue;
            float d = len(sub(origin, g->units[i].pos));
            if (d < best) {
                best = d;
                pick = i;
            }
        }
        if (pick < 0)
            break;
        visited[pick] = true;
        origin = s->chain[s->jumps++] = g->units[pick].pos;
        damage_unit(g, pick, 95 * power(a));
    }
    audio_event(2);
    notify(a, "連鎖放電");
}

void arsenal_key(App *a, SDL_Keycode key) {
    if (a->page != FLIGHT || a->g.status)
        return;
    arsenalState *s = &a->arsenal;
    if (key >= SDLK_1 && key <= SDLK_4) {
        int slot = key - SDLK_1;
        if (SDL_GetModState() & KMOD_ALT) {
            int next = a->p.mask ^ (1 << slot);
            if (!next) {
                notify(a, "連動する装備を1つ以上選択");
                return;
            }
            a->p.mask = next;
            a->p.linked = 1;
        } else
            s->selected = slot;
        audio_event(0);
    } else if (key == SDLK_i) {
        a->p.linked = !a->p.linked;
        notify(a, a->p.linked ? "連動射撃　ALT + 1～4 で装備を変更" : "単独射撃");
    } else if (key == SDLK_b) {
        if (!a->p.gear[5]) {
            notify(a, "格納庫でセラフコアを購入");
            return;
        }
        if (s->core_cd > 0)
            return;
        s->core_cd = 24;
        s->jam = false;
        a->g.overdrive = 6;
        a->g.heat = a->g.fire_cd = 0;
        a->g.shield = a->g.boost = 100;
        notify(a, "覚醒　6秒間");
        audio_event(3);
    } else if (key == SDLK_r)
        discharge(a);
}

void arsenal_input(App *a, Input *in) {
    a->arsenal.fire = in->fire != 0;
    in->fire = 0;
}

static int ready(const App *a, float *heat) {
    const arsenalState *s = &a->arsenal;
    int mask = a->p.linked ? a->p.mask : 1 << s->selected;
    int count = 0;
    float total = 0;
    for (int i = 0; i < 4; i++) {
        if (s->cooldown[i] > 0)
            mask &= ~(1 << i);
        if (mask & (1 << i)) {
            total += cost[i];
            count++;
        }
    }
    *heat = a->g.overdrive > 0 ? 0 : total * (1 - .05f * (count - 1));
    return mask;
}

static void emit(App *a, int slot) {
    Game *g = &a->g;
    arsenalState *s = &a->arsenal;
    static const float range[] = {650, 960, 490, 340};
    static const float cone[] = {.987f, .995f, .953f, .88f};
    Vec forward = aim(g);
    int target = -1;
    float best = cone[slot], mult = power(a);
    for (int i = 0; i < g->unit_count; i++) {
        if (!enemy(g, i))
            continue;
        Vec d = sub(g->units[i].pos, g->pos);
        float c = dot(forward, norm(d));
        if (c > best && len(d) < range[slot] && !market_blocked(g->pos, g->units[i].pos)) {
            best = c;
            target = i;
        }
    }
    Vec point = target >= 0 ? g->units[target].pos : move(g->pos, forward, slot == 2 ? 175 : range[slot]);
    s->cooldown[slot] = period[slot];
    s->flash[slot] = slot == 0 ? .09f : .25f;
    s->beam[slot] = point;
    switch (slot) {
    case 0:
        if (target >= 0) {
            Unit *u = &g->units[target];
            float pressure =
                u->kind == 1 && u->shield <= 0 && u->since_hit < 3.6f && len(sub(point, g->pos)) <= 125
                    ? 1.65f
                    : 1;
            g->victim = target;
            damage_unit(g, target, 19 * pressure * mult);
        }
        break;
    case 1: {
        Vec ray = norm(sub(point, g->pos));
        for (int i = 0; i < g->unit_count; i++) {
            if (!enemy(g, i))
                continue;
            Vec d = sub(g->units[i].pos, g->pos);
            float z = dot(ray, d);
            if (z > 0 && z <= range[slot] && len(move(d, ray, -z)) < 13 &&
                !market_blocked(g->pos, g->units[i].pos))
                damage_unit(g, i, 85 * mult);
        }
        break;
    }
    case 2:
        s->well = point;
        s->well_life = 1.8f;
        s->well_tick = 0;
        s->well_power = mult;
        break;
    case 3:
        for (int i = 0; i < g->unit_count; i++) {
            if (!enemy(g, i))
                continue;
            Vec d = sub(g->units[i].pos, g->pos);
            if (len(d) < 340 && dot(norm(d), forward) > .83f) {
                g->stasis[i] = 2.7f;
                damage_unit(g, i, 24 * mult);
            }
        }
        break;
    }
}

static bool visible(const Game *g, int i) {
    float x, y, z;
    return enemy(g, i) && len(sub(g->units[i].pos, g->pos)) < 780 &&
           project(g, g->units[i].pos, &x, &y, &z) && x >= 0 && x <= 1600 && y >= 0 && y <= 900 &&
           !market_blocked(g->pos, g->units[i].pos);
}

static void scan(App *a, float dt, bool held) {
    Game *g = &a->g;
    arsenalState *s = &a->arsenal;
    s->reload = reduce(s->reload, dt);
    if (s->reload > 0)
        return;
    int kept = 0;
    for (int j = 0; j < s->count; j++)
        if (visible(g, s->locks[j]))
            s->locks[kept++] = s->locks[j];
    s->count = kept;
    if (held) {
        s->scanning = true;
        s->progress += dt;
        while (s->progress >= .14f) {
            s->progress -= .14f;
            if (s->count == 6)
                continue;
            int id = -1;
            float best = -10;
            Vec forward = aim(g);
            for (int i = 0; i < g->unit_count; i++) {
                if (!visible(g, i))
                    continue;
                int used = 0;
                for (int j = 0; j < s->count; j++)
                    used += s->locks[j] == i;
                if (used >= (a->mode == 2 && a->battle.boss == i ? 3 : 1))
                    continue;
                Vec d = sub(g->units[i].pos, g->pos);
                float score = dot(norm(d), forward) - .17f * len(d) / 780 - 3 * used;
                if (score > best) {
                    best = score;
                    id = i;
                }
            }
            if (id >= 0) {
                s->locks[s->count++] = id;
                audio_event(0);
            }
        }
    } else if (s->scanning) {
        s->scanning = false;
        s->progress = 0;
        if (!s->count) {
            notify(a, "捕捉なし");
            return;
        }
        Vec right = {cosf(g->yaw), 0, -sinf(g->yaw)};
        for (int i = 0; i < s->count; i++) {
            Vec dir = move(aim(g), right, (i % 2 ? 1 : -1) * (.61f + .23f * (i / 2)));
            dir.y += .35f - .41f * (i / 2);
            s->darts[i] = (Dart){g->pos, norm(dir), 0, power(a), s->locks[i]};
        }
        s->count = 0;
        s->reload = 4.6f;
        g->cold = 0;
        audio_event(2);
    }
}

static void guidance(Game *g, Dart *m, float dt) {
    if (!enemy(g, m->target) || (m->age += dt) > 3.3f) {
        m->target = -1;
        return;
    }
    Unit *u = &g->units[m->target];
    Vec off = sub(u->pos, m->pos);
    float distance = len(off);
    Vec goal = norm(move(off, u->vel, fminf(.23f, distance / 550)));
    float k = distance < 45 ? 45 : fminf(17, 4 + m->age * 55);
    m->dir = norm(move(m->dir, sub(goal, m->dir), 1 - expf(-k * dt)));
    float step = dt * (174 + 312 * fminf(1, m->age / .29f));
    float along = fminf(step, fmaxf(0, dot(off, m->dir)));
    bool hit = len(move(off, m->dir, -along)) < (u->kind == 1 ? 7 : 5);
    Vec end = move(m->pos, m->dir, hit ? along : step);
    if (market_blocked(m->pos, end))
        m->target = -1;
    else if (hit) {
        damage_unit(g, m->target, 49 * m->power);
        m->target = -1;
    } else
        m->pos = end;
}

void arsenal_tick(App *a, Input in, float dt) {
    (void)in;
    Game *g = &a->g;
    if (g->status)
        return;
    arsenalState *s = &a->arsenal;
    s->arc_time = reduce(s->arc_time, dt);
    s->core_cd = reduce(s->core_cd, dt);
    g->overdrive = reduce(g->overdrive, dt);
    for (int i = 0; i < 4; i++) {
        s->cooldown[i] = reduce(s->cooldown[i], dt * (g->overdrive > 0 ? 2 : g->counter > 0 ? 1.5f : 1));
        s->flash[i] = reduce(s->flash[i], dt);
    }
    if (s->jam && g->heat < 16) {
        s->jam = false;
        g->fire_cd = 0;
    }
    if (s->fire && !s->jam && g->fire_cd <= 0) {
        float heat;
        int mask = ready(a, &heat);
        if (mask) {
            g->victim = -1;
            g->shot = 1;
            g->cold = 0;
            for (int j = 0; j < 4; j++) {
                int i = (s->selected + j) % 4;
                if (mask & (1 << i))
                    emit(a, i);
            }
            g->heat = fminf(100, g->heat + heat);
            s->jam = g->heat >= 100;
            g->fire_cd = s->jam ? 1.45f : (g->overdrive > 0 ? .055f : g->counter > 0 ? .070f : .105f);
        }
    }
    s->fire = false;
    if (s->well_life > 0) {
        s->well_life = reduce(s->well_life, dt);
        s->well_tick -= dt;
        for (int i = 0; i < g->unit_count; i++) {
            if (!enemy(g, i))
                continue;
            Unit *u = &g->units[i];
            Vec d = sub(s->well, u->pos);
            if (len(d) > 85)
                continue;
            if (s->well_tick <= 0)
                damage_unit(g, i, 12 * s->well_power);
            if (a->mode != 2 || a->battle.boss != i)
                u->pos = move(u->pos, norm(d), fminf(len(d), dt * 54));
        }
        if (s->well_tick <= 0)
            s->well_tick += .25f;
    }
    for (int i = 0; i < 6; i++)
        if (s->darts[i].target >= 0)
            guidance(g, &s->darts[i], dt);
    bool held = SDL_WasInit(SDL_INIT_EVENTS) && (SDL_GetKeyboardState(NULL)[SDL_SCANCODE_N] ||
                                                 (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_MMASK));
    scan(a, dt, held);
    if (g->kills > s->kills)
        s->charge = fminf(100, s->charge + 9 * (g->kills - s->kills));
    s->kills = g->kills;
    for (int i = 0; i < g->unit_count; i++) {
        s->skim[i] = reduce(s->skim[i], dt);
        if (enemy(g, i) && !s->skim[i] && len(sub(g->pos, g->units[i].pos)) < 24 && len(g->vel) > 56) {
            s->skim[i] = 4;
            s->charge = fminf(100, s->charge + 36);
            g->boost = fminf(100, g->boost + 25);
            notify(a, s->charge == 100 ? "R　放電可能" : "すれ違い　蓄電 +36%");
        }
    }
}

static bool screen(const Game *g, Vec p, float *x, float *y) {
    float depth;
    return project(g, p, x, y, &depth) && *x > -100 && *x < 1700 && *y > -100 && *y < 1000;
}

static void effects(const Game *g, const arsenalState *s) {
    float x, y;
    for (int i = 0; i < 4; i++) {
        if (i == 0 || s->flash[i] <= 0 || !screen(g, s->beam[i], &x, &y))
            continue;
        for (int sign = -1; sign <= 1; sign += 2) {
            float u = 800 + sign * (100 + i * 33);
            line(u, 618, x, y, i == 1 ? 10 : 4, (tint[i] & 0xffffff00) | 0x77);
            line(u, 618, x, y, 1.5f, white);
        }
        glow(x, y, 52, tint[i]);
    }
    if (s->well_life > 0 && screen(g, s->well, &x, &y)) {
        float radius = fminf(170, 62050 / fmaxf(1, len(sub(s->well, g->pos))));
        glow(x, y, radius, 0x967dff65);
        for (int i = 0; i < 3; i++)
            ring(x, y, radius * fmodf(s->well_life + i / 3.f, 1), 2, 0xbd95ffae);
    }
    for (int i = 0; i < 6; i++) {
        Dart m = s->darts[i];
        if (m.target < 0 || !screen(g, m.pos, &x, &y))
            continue;
        float u, v;
        if (screen(g, move(m.pos, m.dir, -20), &u, &v))
            line(u, v, x, y, 3, amber);
        glow(x, y, 26, amber);
        disk(x, y, 3, white);
    }
    if (s->arc_time > 0) {
        float u = 800, v = 450;
        ring(u, v, 350 * (.4f - s->arc_time) + 20, 3, cyan);
        for (int i = 0; i < s->jumps; i++)
            if (screen(g, s->chain[i], &x, &y)) {
                float x2 = (x + u) * .5f + 17 * sinf(90 * g->time + i), y2 = (y + v) * .5f;
                line(u, v, x2, y2, 3, cyan);
                line(x2, y2, x, y, 3, cyan);
                glow(x, y, 34, white);
                u = x;
                v = y;
            }
    }
    for (int i = 0; i < s->count; i++)
        if (screen(g, g->units[s->locks[i]].pos, &x, &y)) {
            ring(x, y, 32 + 3 * sinf(8 * g->time + i), 2, amber);
            disk(x, y - 32, 4, amber);
        }
    if (g->overdrive > 0) {
        for (int i = -1; i <= 1; i += 2) {
            glow(800 + 440 * i, 580, 230, 0xffc44b42);
            for (int j = 0; j < 5; j++)
                line(800 + i * (140 + j * 20), 642, 800 + i * (462 - j * 21), 454 + j * 36, 3, 0xffce7580);
        }
    }
}

void arsenal_hud(App *a) {
    static const char *names[] = {"パルス", "ランス", "ノヴァ", "停滞"};
    const arsenalState *s = &a->arsenal;
    const Game *g = &a->g;
    effects(g, s);
    if (a->console.travel[0] || a->console.travel[1])
        return;
    if (a->p.view == 1 && a->p.detailed) {
        char line[92];
        snprintf(line, sizeof line,
                 english ? "BANK  %d    /    HEAT  %.0f%%    /    ARC  %.0f%%"
                         : "装備  %d    /    熱量  %.0f%%    /    放電  %.0f%%",
                 s->selected + 1, g->heat, s->charge);
        float y = wrist_mission_active(a) ? 96 : 555;
        box(55, y, 374, 37, 0x031123de);
        text(68, y + 7, 17, g->heat > 80 ? amber : cyan, line);
        return;
    }
    char buf[128];
    box(18, 767, 440, 115, 0x031123de);
    float heat;
    ready(a, &heat);
    snprintf(buf, sizeof buf, "I   %s    /    ALT + 1～4    /    次弾熱  %.0f%%",
             a->p.linked ? "連動" : "単独", g->heat + heat);
    text(28, 774, 16, g->heat + heat >= 100 ? 0xff6955ff : cyan, buf);
    for (int i = 0; i < 4; i++) {
        float x = 26 + i * 107;
        bool active = a->p.linked ? (a->p.mask & (1 << i)) != 0 : s->selected == i;
        Color col = active ? tint[i] : 0x9cb3c5ff;
        box(x, 802, 102, 35, active ? 0x215064ca : 0x15243688);
        if (s->cooldown[i] > 0)
            snprintf(buf, sizeof buf, "%d  %.1fs", i + 1, s->cooldown[i]);
        else
            snprintf(buf, sizeof buf, "%d  %s", i + 1, names[i]);
        text(x + 7, 808, 16, col, buf);
        box(x, 837, 102 * (1 - s->cooldown[i] / period[i]), 3, col);
    }
    snprintf(buf, sizeof buf, "R   放電  %.0f%%", s->charge);
    text(30, 850, 17, s->charge >= 100 ? amber : white, buf);
    if (a->p.gear[5]) {
        float t = g->overdrive > 0 ? g->overdrive : s->core_cd;
        if (t > 0)
            snprintf(buf, sizeof buf, "B   %s  %.1fs", g->overdrive > 0 ? "覚醒中" : "再使用", t);
        else
            snprintf(buf, sizeof buf, "B   覚醒可能");
        text(238, 850, 17, amber, buf);
    }
    box(574, 826, 300, 48, 0x031123ce);
    if (s->reload > 0)
        snprintf(buf, sizeof buf, "再装填  %.1fs", s->reload);
    else if (s->scanning)
        snprintf(buf, sizeof buf, "捕捉 %d / 6   離して発射", s->count);
    else
        snprintf(buf, sizeof buf, "N / 中ボタン長押しで捕捉");
    text(724 - measure(16, buf) * .5f, 829, 16, s->scanning ? amber : white, buf);
    for (int i = 0; i < 6; i++) {
        float x = 609 + i * 39;
        box(x, 855, 35, 5, 0x49627aff);
        float fill = s->reload > 0 ? 1 - s->reload / 4.6f : (s->scanning ? (i < s->count ? 1 : 0) : 1);
        if (fill > 0)
            box(x, 855, 35 * fill, 5, s->scanning ? amber : cyan);
    }
}

int arsenal_test(void) {
    App a = {.page = FLIGHT, .preview = true};
    a.g.unit_count = 6;
    for (int i = 0; i < 6; i++)
        a.g.units[i] = (Unit){.pos = {0, 0, 98 + 20 * i}, .hp = 600};
    arsenal_start(&a);
    Input in = {.fire = 1};
    arsenal_input(&a, &in);
    arsenal_tick(&a, in, .01f);
    if (in.fire || a.g.units[0].hp != 581 || a.g.units[1].hp != 600 || a.g.heat < 7)
        return 1;
    a.g.heat = a.g.fire_cd = 0;
    arsenal_key(&a, SDLK_i);
    in.fire = 1;
    arsenal_input(&a, &in);
    arsenal_tick(&a, in, .12f);
    if (a.g.heat < 89 || a.g.heat > 91 || !a.g.stasis[1] || a.g.units[5].hp > 500)
        return 1;
    if (a.arsenal.well_life <= 0 || a.arsenal.jam)
        return 1;
    a.p.gear[5] = 1;
    arsenal_key(&a, SDLK_b);
    if (a.g.heat > 0 || a.g.overdrive != 6 || a.g.shield != 100)
        return 1;
    scan(&a, .86f, true);
    if (a.arsenal.count != 6)
        return 1;
    scan(&a, 0, false);
    if (a.arsenal.count || a.arsenal.reload <= 0)
        return 1;
    float before = a.g.units[5].hp;
    for (int j = 0; j < 120; j++)
        guidance(&a.g, &a.arsenal.darts[5], 1.f / 120);
    if (a.g.units[5].hp >= before || a.arsenal.darts[5].target != -1)
        return 1;
    a.arsenal.charge = 100;
    arsenal_key(&a, SDLK_r);
    if (a.arsenal.jumps != 6 || a.arsenal.charge > 0)
        return 1;
    return 0;
}
