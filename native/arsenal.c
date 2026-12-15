#include "ops.h"
#include <math.h>
#include <stdio.h>

static const float period[] = {.105f, 1.35f, 3.8f, 5.f};
static const float cost[4][4] = {
    {7.7f, 9, 7, 10}, {40, 39, 54, 42}, {34, 29, 46, 37}, {24, 29, 36, 28}};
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
    return impact[a->g.model] * (1 + .12f * a->g.gear[0]) * (a->p.gear[5] ? 1.25f : 1) *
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

void link_toggle(App *a, int slot) {
    int next = a->p.mask ^ (1 << slot);
    if (!next) {
        notify(a, "連動する装備を1つ以上選択");
        return;
    }
    a->p.mask = next;
    a->p.linked = 1;
}

void arsenal_key(App *a, SDL_Keycode key) {
    if (a->page != FLIGHT || a->g.status)
        return;
    arsenalState *s = &a->arsenal;
    if (key >= SDLK_1 && key <= SDLK_4) {
        int slot = key - SDLK_1;
        if (SDL_GetModState() & KMOD_ALT) {
            link_toggle(a, slot);
        } else if (s->direct) {
            s->held |= 1 << slot;
            s->tapped |= 1 << slot;
            return;
        } else
            s->selected = slot;
        audio_event(0);
    } else if (key == SDLK_0) {
        s->direct = !s->direct;
        s->held = s->tapped = 0;
        notify(a, s->direct ? (english ? "1-4   Direct fire" : "1～4   個別射撃")
                            : (english ? "1-4   Select slot" : "1～4   装備切替"));
        audio_event(SOUND_ROCKER);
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

float link_heat(const App *a, int mask) {
    int count = 0;
    float total = 0;
    for (int i = 0; i < 4; i++)
        if (mask & (1 << i)) {
            total += cost[i][a->p.module[i]];
            count++;
        }
    return total * (1 - .05f * (count - 1));
}

static int ready(const App *a, int direct, bool trigger, float *heat) {
    const arsenalState *s = &a->arsenal;
    int mask = direct;
    if (trigger)
        mask |= a->p.linked ? a->p.mask : 1 << s->selected;
    for (int i = 0; i < 4; i++)
        if (s->cooldown[i] > 0)
            mask &= ~(1 << i);
    *heat = a->g.overdrive > 0 ? 0 : link_heat(a, mask);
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
    int variant = a->p.module[slot];
    if (slot || variant)
        audio_module(slot, variant);
    switch (slot) {
    case 0:
        s->split = false;
        if (target >= 0) {
            Unit *u = &g->units[target];
            float pressure =
                u->kind == 1 && u->shield <= 0 && u->since_hit < 3.6f && len(sub(point, g->pos)) <= 125
                    ? 1.65f
                    : 1;
            g->victim = target;
            float impact = (float[]){19, 14, 11, 12}[variant];
            if (variant == 3 && g->energy >= 3) {
                impact = 30;
                g->energy -= 3;
            }
            damage_unit(g, target, impact * pressure * mult);
            if (variant == 2)
                g->energy = fminf(100, g->energy + 1.6f);
            if (variant == 1) {
                int other = -1;
                float nearest = 145;
                for (int i = 0; i < g->unit_count; i++) {
                    if (i == target || !enemy(g, i))
                        continue;
                    float d = len(sub(point, g->units[i].pos));
                    if (d < nearest && !market_blocked(point, g->units[i].pos)) {
                        other = i;
                        nearest = d;
                    }
                }
                if (other >= 0) {
                    s->echo = g->units[other].pos;
                    s->split = true;
                    damage_unit(g, other, 11 * mult);
                }
            }
        }
        break;
    case 1: {
        if (variant == 3) {
            if (target >= 0) {
                damage_unit(g, target, (g->stasis[target] > 0 ? 139 : 78) * mult);
                g->stasis[target] = fmaxf(g->stasis[target], 2.2f);
            }
            break;
        }
        if (variant == 2) {
            if (target >= 0)
                damage_unit(g, target, 144 * mult);
            break;
        }
        if (variant == 1) {
            for (int i = 0; i < g->unit_count; i++)
                if (enemy(g, i) && len(sub(g->units[i].pos, point)) < 92 &&
                    !market_blocked(point, g->units[i].pos))
                    damage_unit(g, i, (target == i ? 68 : 42) * mult);
            break;
        }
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
    case 3: {
        bool hit = false;
        for (int i = 0; i < g->unit_count; i++) {
            if (!enemy(g, i))
                continue;
            Vec d = sub(g->units[i].pos, g->pos);
            if (variant == 3) {
                if (len(d) < 230 && !market_blocked(g->pos, g->units[i].pos)) {
                    damage_unit(g, i, (g->stasis[i] > 0 ? 94 : 20) * mult);
                    g->stasis[i] = 0;
                }
                continue;
            }
            if (variant == 1 ? len(d) < 190 : len(d) < 340 && dot(norm(d), forward) > .83f) {
                hit = true;
                g->stasis[i] = fmaxf(g->stasis[i], (float[]){2.7f, 1.55f, 1.8f}[variant]);
                damage_unit(g, i, (variant == 2 ? 12 : 24) * mult);
            }
        }
        if (hit && variant == 2)
            g->shield = fminf(100, g->shield + 18);
        break;
    }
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
    // Consume short taps even when keydown and keyup arrive in one frame.
    int direct = s->held | s->tapped;
    s->tapped = 0;
    bool trigger = s->fire && g->fire_cd <= 0;
    if ((trigger || direct) && !s->jam) {
        float heat;
        int mask = ready(a, direct, trigger, &heat);
        if (mask) {
            g->victim = -1;
            g->shot = 1;
            g->cold = 0;
            // A simultaneous Brand always sets up Echo, regardless of the highlighted slot.
            int first = a->p.module[1] == 3 && a->p.module[3] == 3 ? 0 : s->selected;
            for (int j = 0; j < 4; j++) {
                int i = (first + j) % 4;
                if (mask & (1 << i))
                    emit(a, i);
            }
            g->heat = fminf(100, g->heat + heat);
            s->jam = g->heat >= 100;
            if (s->jam)
                g->fire_cd = 1.45f;
            else if (trigger && (mask & (a->p.linked ? a->p.mask : 1 << s->selected)))
                g->fire_cd = g->overdrive > 0 ? .055f : g->counter > 0 ? .070f : .105f;
        }
    }
    s->fire = false;
    if (s->well_life > 0) {
        int field = a->p.module[2];
        bool burst = field == 2 && s->well_life > .35f && s->well_life - dt <= .35f;
        if (burst)
            audio_module(2, 2);
        s->well_life = reduce(s->well_life, dt);
        s->well_tick -= dt;
        if (field != 2 || burst)
            for (int i = 0; i < g->unit_count; i++) {
                if (!enemy(g, i))
                    continue;
                Unit *u = &g->units[i];
                Vec d = sub(s->well, u->pos);
                if (len(d) > (float[]){85, 113, 125, 145}[field])
                    continue;
                if (burst || s->well_tick <= 0)
                    damage_unit(g, i, (float[]){12, 6, 128, 13}[field] * s->well_power);
                if (field == 1)
                    g->stasis[i] = fmaxf(g->stasis[i], .65f);
                if ((a->mode == 1 || a->mode == 2) && a->battle.boss == i)
                    continue;
                if (field == 3) {
                    // A foe at the exact center follows the initial cast direction.
                    Vec outward = len(d) < .001f ? norm(sub(s->well, g->pos)) : norm(sub(u->pos, s->well));
                    Vec end = move(u->pos, outward, dt * 80);
                    if (!market_blocked(u->pos, end))
                        u->pos = end;
                } else if (!field)
                    u->pos = move(u->pos, norm(d), fminf(len(d), dt * 54));
            }
        if (s->well_tick <= 0)
            s->well_tick += .25f;
    }
    for (int i = 0; i < 6; i++)
        if (s->darts[i].target >= 0)
            guidance(g, &s->darts[i], dt);
    // The wheel button belongs to the virtual stick, including on release.
    bool held = !a->walk.active && SDL_WasInit(SDL_INIT_EVENTS) && SDL_GetKeyboardState(NULL)[SDL_SCANCODE_N];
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

    const arsenalState *s = &a->arsenal;
    const Game *g = &a->g;
    module_fx(a);
    effects(g, s);
    if (a->console.travel[0] || a->console.travel[1])
        return;
    if (s->direct) {
        float x = a->p.view == 1 && a->p.detailed ? 55 : 18;
        float y = a->p.view == 1 && a->p.detailed ? (wrist_mission_active(a) ? 133 : 592) : 732;
        box(x, y, 374, 34, 0x031123de);
        text(x + 12, y + 6, 16, cyan, english ? "0   DIRECT" : "0   個別射撃");
        for (int i = 0; i < 4; i++) {
            char id[8];
            snprintf(id, sizeof id, "%d", i + 1);
            float left = x + 127 + 60 * i;
            box(left, y + 5, 50, 24, (s->held & (1 << i)) ? 0x327278ff : 0x163044ff);
            text(left + 20, y + 6, 16, s->jam ? amber : s->cooldown[i] > 0 ? 0x92a5bbff : white, id);
            box(left, y + 28, 50 * (1 - s->cooldown[i] / period[i]), 2, tint[i]);
        }
    }
    if (a->p.view == 1 && a->p.detailed) {
        char line[92], group[24];
        int mask = a->p.mask;
        snprintf(group, sizeof group, english ? "LINK %c%c%c%c" : "連動 %c%c%c%c", mask & 1 ? '1' : '-',
                 mask & 2 ? '2' : '-', mask & 4 ? '3' : '-', mask & 8 ? '4' : '-');
        snprintf(line, sizeof line,
                 english ? "%s    /    HEAT  %.0f%%    /    ARC  %.0f%%"
                         : "%s    /    熱量  %.0f%%    /    放電  %.0f%%",
                 a->p.linked ? group : module_name(s->selected, a->p.module[s->selected]), g->heat,
                 s->charge);
        float y = wrist_mission_active(a) ? 96 : 555;
        box(55, y, 374, 37, 0x031123de);
        text(68, y + 7, 17, g->heat > 80 ? amber : cyan, line);
        return;
    }
    char buf[128];
    box(18, 767, 440, 115, 0x031123de);
    float heat;
    ready(a, s->held, true, &heat);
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
            snprintf(buf, sizeof buf, "%d  %s", i + 1, module_name(i, a->p.module[i]));
        text(x + 7, 808, fminf(16, 88 * 16 / fmaxf(1, measure(16, buf))), col, buf);
        box(x, 837, 102 * (1 - s->cooldown[i] / period[i]), 3, col);
    }
    snprintf(buf, sizeof buf, "R   放電  %.0f%%", s->charge);
    text(30, 850, 17, s->charge >= 100 ? amber : white, buf);
    if (!a->cruising && a->p.gear[5]) {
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
        snprintf(buf, sizeof buf, english ? "Hold N to lock" : "N 長押しで捕捉");
    text(724 - measure(16, buf) * .5f, 829, 16, s->scanning ? amber : white, buf);
    for (int i = 0; i < 6; i++) {
        float x = 609 + i * 39;
        box(x, 855, 35, 5, 0x49627aff);
        float fill = s->reload > 0 ? 1 - s->reload / 4.6f : (s->scanning ? (i < s->count ? 1 : 0) : 1);
        if (fill > 0)
            box(x, 855, 35 * fill, 5, s->scanning ? amber : cyan);
    }
}

static int module_test(void) {
    App a = {.preview = true, .page = FLIGHT};
    for (int i = 0; i < 4; i++)
        for (int v = 0; v < 4; v++) {
            a.g = (Game){.unit_count = 3, .energy = 10};
            a.p.module[i] = v;
            for (int j = 0; j < 3; j++)
                a.g.units[j] = (Unit){.pos = {j == 1 ? 50 : 0, 0, j == 2 ? -80 : 90}, .hp = 500};
            arsenal_start(&a);
            if (i == 3 && v == 3)
                a.g.stasis[2] = 1;
            emit(&a, i);
            Unit *u = a.g.units;
            if (i == 0) {
                if (u[0].hp != (float[]){481, 486, 489, 470}[v])
                    return 1;
                if (v == 1 && (!a.arsenal.split || u[1].hp != 489))
                    return 1;
                if (v == 2 && a.g.energy <= 10)
                    return 1;
                if (v == 3) {
                    if (a.g.energy != 7)
                        return 1;
                    a.g.energy = 2;
                    emit(&a, i);
                    if (u[0].hp != 458 || a.g.energy != 2)
                        return 1;
                }
            }
            if (i == 1) {
                if (u[0].hp != (float[]){415, 432, 356, 422}[v] || u[1].hp != (v == 1 ? 458 : 500))
                    return 1;
                if (v == 3) {
                    emit(&a, i);
                    if (u[0].hp != 283 || a.g.stasis[0] != 2.2f)
                        return 1;
                }
            }
            if (i == 2) {
                arsenal_tick(&a, (Input){0}, .1f);
                if (v == 0 && (u[1].hp != 488 || u[1].pos.x >= 50))
                    return 1;
                if (v == 3 && (u[1].hp != 487 || u[1].pos.x <= 50 || u[0].pos.z <= 90))
                    return 1;
                if (v == 1 && !a.g.stasis[1])
                    return 1;
                if (v == 2) {
                    if (u[0].hp != 500)
                        return 1;
                    for (int t = 0; t < 17; t++)
                        arsenal_tick(&a, (Input){0}, .1f);
                    if (u[0].hp != 372 || u[1].hp != 372)
                        return 1;
                }
            }
            if (i == 3) {
                if (v == 3 && (u[2].hp != 406 || u[0].hp != 480 || a.g.stasis[2]))
                    return 1;
                if (v != 3 && (!a.g.stasis[0] || (a.g.stasis[2] > 0) != (v == 1)))
                    return 1;
                if (v == 2 && a.g.shield != 18)
                    return 1;
            }
        }
    return 0;
}

static int linked_test(void) {
    App a = {.preview = true, .page = FLIGHT};
    a.p.linked = 1;
    a.p.mask = 10;
    a.p.module[1] = a.p.module[3] = 3;
    for (int slot = 0; slot < 4; slot++) {
        a.g = (Game){.unit_count = 1};
        a.g.units[0] = (Unit){.pos = {0, 0, 100}, .hp = 500};
        arsenal_start(&a);
        a.arsenal.selected = slot;
        a.arsenal.fire = true;
        arsenal_tick(&a, (Input){0}, .01f);
        if (a.g.units[0].hp != 328 || a.g.stasis[0])
            return 1;
    }
    for (int loadout = 0; loadout < 256; loadout++) {
        for (int i = 0, n = loadout; i < 4; i++, n /= 4)
            a.p.module[i] = n % 4;
        for (int mask = 1; mask <= 15; mask++) {
            a.g = (Game){0};
            a.p.mask = mask;
            arsenal_start(&a);
            a.arsenal.selected = loadout % 4;
            Input in = {.fire = 1};
            arsenal_input(&a, &in);
            arsenal_tick(&a, in, .01f);
            float heat = 0;
            int count = 0;
            for (int i = 0; i < 4; i++) {
                bool fired = (mask & (1 << i)) != 0;
                if (a.arsenal.cooldown[i] != (fired ? period[i] : 0) || (a.arsenal.flash[i] > 0) != fired)
                    return 1;
                if (fired) {
                    heat += cost[i][a.p.module[i]];
                    count++;
                }
            }
            heat *= (105 - 5 * count) / 100.f;
            if (fabsf(a.g.heat - fminf(100, heat)) > .001f || a.arsenal.jam != (heat >= 100))
                return 1;
            // Once the trigger delay expires only the first slot can repeat.
            a.g.fire_cd = 0;
            in.fire = 1;
            arsenal_input(&a, &in);
            arsenal_tick(&a, in, .12f);
            bool repeat = (mask & 1) && heat < 100;
            if ((a.arsenal.cooldown[0] > 0) != repeat)
                return 1;
            for (int i = 1; i < 4; i++)
                if (a.arsenal.cooldown[i] != ((mask & (1 << i)) ? period[i] - .12f : 0))
                    return 1;
        }
    }
    return 0;
}

static int direct_test(void) {
    App a = {.preview = true, .page = FLIGHT};
    arsenal_start(&a);
    arsenal_key(&a, SDLK_0);
    a.arsenal.fire = true;
    arsenal_tick(&a, (Input){0}, .01f);
    float cd = a.g.fire_cd;
    arsenal_key(&a, SDLK_3);
    a.arsenal.held = 0;
    arsenal_tick(&a, (Input){0}, .01f);
    if (cd <= 0 || a.g.fire_cd != cd || a.arsenal.cooldown[2] != period[2] || a.arsenal.selected ||
        a.arsenal.tapped)
        return 1;
    arsenal_key(&a, SDLK_0);
    arsenal_key(&a, SDLK_2);
    if (a.arsenal.selected != 1 || a.arsenal.held)
        return 1;
    arsenal_start(&a);
    a.g = (Game){0};
    arsenal_key(&a, SDLK_0);
    arsenal_key(&a, SDLK_1);
    arsenal_key(&a, SDLK_2);
    a.arsenal.fire = true;
    arsenal_tick(&a, (Input){0}, .01f);
    if (fabsf(a.g.heat - link_heat(&a, 3)) > .001f)
        return 1;
    arsenal_tick(&a, (Input){0}, .12f);
    return a.arsenal.cooldown[0] != period[0] || a.arsenal.cooldown[1] >= period[1];
}

int arsenal_test(void) {
    if (module_test() || linked_test() || direct_test())
        return 1;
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
