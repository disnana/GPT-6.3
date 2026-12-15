#include "app.h"
#include <math.h>
#include <stdio.h>

static const float range_m = 450.f;
static const Color gold = 0xffc562ff, mint = 0x68f4eeff, dim = 0xb2c8dcff;
static const char *const names[][2] = {
    {"錆色のノクタ", "Rust Nocta"},    {"灰環のイゼル", "Ashring Izel"},   {"虚星のナロ", "Hollow Naro"},
    {"霧笛のカイサ", "Foghorn Kaisa"}, {"双尾のセイガ", "Twinwake Seiga"}, {"暮潮のロウ", "Dusktide Ro"},
};

static float distance_m(const Game *g, int id) {
    Vec p = g->units[id].pos;
    return hypotf(hypotf(p.x - g->pos.x, p.y - g->pos.y), p.z - g->pos.z);
}

void bounty_start(App *a) {
    bountyState *b = &a->bounty;
    *b = (bountyState){.target = -1};
    if (a->mode != 0 && a->mode != 3)
        return;
    Game *g = &a->g;
    // The first three contacts in campaign sector 3 are stationary relays.
    int first = a->mode == 3 && a->mission == 2 ? 3 : 0;
    int ids[256], count = 0;
    for (int i = first; i < g->unit_count; i++) {
        Unit *u = &g->units[i];
        if (u->hp > 0 && (u->kind == 0 || u->kind == 1))
            ids[count++] = i;
    }
    if (!count)
        return;
    int serial = a->p.missions + a->p.claims + a->mission;
    b->target = ids[serial % count];
    b->alias = (a->p.claims + a->mission + a->mode) % SDL_arraysize(names);
    b->price = 90 + a->mission * 30 + a->p.level * 20 + (g->units[b->target].kind == 1 ? 40 : 0);
    if (a->p.staff & 4)
        b->price += b->price / 5;
}

void bounty_tick(App *a, Input in, float dt) {
    bountyState *b = &a->bounty;
    const Game *g = &a->g;
    if (!b->price || b->down || b->settled || b->target >= g->unit_count)
        return;
    // Latch the kill before campaign reinforcements can reuse the slot.
    if (g->units[b->target].hp <= 0) {
        b->down = true;
        return;
    }
    if (g->status || b->scan >= 1)
        return;
    if (g->target == b->target && in.track && distance_m(g, b->target) <= range_m) {
        b->scan += dt;
        if (b->scan >= .99999f) {
            b->scan = 1;
            if (!a->preview)
                audio_event(1);
        }
    } else {
        b->scan = 0;
    }
}

void bounty_pay(App *a) {
    bountyState *b = &a->bounty;
    if (!b->price || b->settled || !a->g.status)
        return;
    b->settled = true;
    if (a->g.status != 1 || !b->down || b->scan < 1)
        return;
    b->earned = SDL_min(b->price, 9999999 - a->p.credits);
    a->p.credits += b->earned;
    a->reward += b->earned;
    a->p.claims = SDL_min(999999, a->p.claims + 1);
}

static int tabs_to(const Game *g, int id) {
    int steps = 0;
    for (int n = 1; n <= g->unit_count; n++) {
        int i = (g->target + n) % g->unit_count;
        const Unit *u = &g->units[i];
        if (u->hp > 0 && (u->kind <= 1 || u->kind == 3))
            steps++;
        if (id == i)
            break;
    }
    return steps;
}

static void mark(const Game *g, int id, Color tint) {
    float x, y, z;
    if (!project(g, g->units[id].pos, &x, &y, &z) || x < 40 || x > 1560 || y < 90 || y > 750)
        return;
    y -= SDL_clamp(8500.f / z, 45.f, 115.f);
    for (int s = -1; s <= 1; s += 2) {
        line(x, y - 9, x + s * 8, y, 2.5f, tint);
        line(x, y + 9, x + s * 8, y, 2.5f, tint);
    }
    disk(x, y, 2.6f, tint);
}

void wrist_bounty(const App *a, char *title, size_t cap, char *detail, size_t length) {
    const bountyState *b = &a->bounty;
    const Game *g = &a->g;
    const char *name = names[b->alias][english];
    bool verified = b->scan >= 1;
    snprintf(title, cap, english ? "BOUNTY    %s     %d CR" : "懸賞首    %s     %d CR", name, b->price);
    if (b->down) {
        snprintf(detail, length, "%s",
                 verified ? (english ? "Finish mission to collect" : "討伐済み   任務成功で精算")
                          : (english ? "No scan before kill" : "識別前に撃破   報酬なし"));
    } else {
        int d = (int)ceilf(distance_m(g, b->target));
        if (verified)
            snprintf(detail, length,
                     english ? "Verified    Destroy target   %d m" : "識別済み   撃破せよ   %d m", d);
        else if (g->target != b->target)
            snprintf(detail, length,
                     english ? "TAB ×%d    Select target   %d m" : "TAB ×%d   標的を選択   %d m",
                     tabs_to(g, b->target), d);
        else if (d > range_m)
            snprintf(detail, length,
                     english ? "SPACE    Close to 450 m    %d m" : "SPACE   450 m 以内に接近   %d m", d);
        else
            snprintf(detail, length,
                     english ? "Hold SPACE  1s to scan     %d%%" : "SPACE 長押し   1 秒で識別    %d%%",
                     (int)(100 * b->scan));
    }
}
void bounty_hud(App *a) {
    const bountyState *b = &a->bounty;
    const Game *g = &a->g;
    if (!b->price)
        return;
    const char *name = names[b->alias][english];
    char title[128], detail[144];
    bool verified = b->scan >= 1;
    if (a->page == REPORT) {
        bool ok = g->status == 1 && b->down && verified;
        if (ok)
            snprintf(detail, sizeof detail,
                     english ? "Bounty   %s     +%d CR     Claims  %d"
                             : "懸賞金   %s     +%d CR     累計  %d 件",
                     name, b->earned, a->p.claims);
        else {
            const char *reason = g->status != 1 ? (english ? "Mission failed" : "作戦失敗")
                                 : !b->down     ? (english ? "Escaped" : "逃走")
                                                : (english ? "No ID scan" : "識別未完了");
            snprintf(detail, sizeof detail, english ? "Bounty   %s     %s" : "懸賞首   %s     %s", name,
                     reason);
        }
        text(96, 499, 18, ok ? mint : dim, detail);
        return;
    }
    if (a->page != FLIGHT)
        return;
    Color tint = verified ? mint : b->down ? dim : gold;
    if (!b->down)
        mark(g, b->target, tint);
    if (wrist_mission_active(a))
        return;
    wrist_bounty(a, title, sizeof title, detail, sizeof detail);
    box(55, 326, 374, 66, 0x031123df);
    box(55, 326, 3, 66, tint);
    text(71, 332, 17, tint, title);
    text(71, 359, 16, 0xe9f8ffff, detail);
    if (!b->down && b->scan > 0)
        box(58, 388, 371 * b->scan, 4, tint);
}

int bounty_test(void) {
    App a = {.preview = true, .page = FLIGHT, .mission = 2, .mode = 3};
    Game *g = &a.g;
    a.p.staff = 4;
    a.p.level = 1;
    g->unit_count = 6;
    for (int i = 0; i < 6; i++)
        g->units[i] = (Unit){.hp = 100, .kind = i == 3 ? 3 : i == 4 ? 2 : 1};
    bounty_start(&a);
    Input scan = {.track = 1};
    if (a.bounty.target != 5 || a.bounty.price != 252 || tabs_to(g, 3) != 3)
        return 1;
    bounty_tick(&a, scan, 1);
    if (a.bounty.scan)
        return 1;
    g->target = 5;
    g->units[5].pos.z = 451;
    bounty_tick(&a, scan, 1);
    if (a.bounty.scan)
        return 1;
    g->units[5].pos.z = 450;
    bounty_tick(&a, scan, .8f);
    bounty_tick(&a, (Input){0}, .1f);
    if (a.bounty.scan)
        return 1;
    for (int i = 0; i < 120; i++)
        bounty_tick(&a, scan, 1.f / 120);
    g->units[5].hp = 0;
    bounty_tick(&a, (Input){0}, .1f);
    bounty_pay(&a);
    if (a.p.credits || !a.bounty.down)
        return 1;
    g->status = 1;
    bounty_pay(&a);
    bounty_pay(&a);
    if (a.p.credits != 252 || a.reward != 252 || a.p.claims != 1)
        return 1;
    for (int loss = 0; loss < 2; loss++) {
        g->status = 0;
        g->units[5].hp = 100;
        bounty_start(&a);
        if (loss)
            bounty_tick(&a, scan, 1);
        g->units[5].hp = 0;
        g->status = loss ? 2 : 1;
        bounty_tick(&a, scan, .5f);
        bounty_pay(&a);
        if (a.p.credits != 252 || a.p.claims != 1)
            return 1;
    }
    a.mode = 0;
    a.p.claims = 999999;
    a.p.credits = 9999989;
    a.reward = 0;
    g->status = 0;
    g->unit_count = 1;
    g->target = 0;
    bounty_start(&a);
    bounty_tick(&a, scan, 1);
    g->units[0].hp = 0;
    g->status = 1;
    bounty_tick(&a, scan, .1f);
    bounty_pay(&a);
    if (a.p.credits != 9999999 || a.reward != 10 || a.p.claims != 999999)
        return 1;
    a.mode = 1;
    bounty_start(&a);
    return a.bounty.price != 0;
}
