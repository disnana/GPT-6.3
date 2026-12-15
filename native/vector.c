#include "app.h"
#include <math.h>
#include <stdio.h>

#define AQUA 0x6effedff
#define ICE 0x71bdffff
#define GOLD 0xffc273ff
#define WHITE 0xeffbffff
#define DIM 0x9bbdd5ff
#define WARN 0xff7862ff
#define EDGE 0x67d9f1cf

// Top plan in local station coordinates. Sweep and chord follow the five hull families.
typedef struct {
    float span, tip, chord, nose, nacelle;
    const char *name;
} Plan;
static const Plan plans[] = {{124, 195, 28, 22, 45, "KITE"},
                             {97, 222, 24, 12, 40, "SWIFT"},
                             {136, 158, 67, 42, 57, "ATLAS"},
                             {112, 67, 42, 24, 44, "MIRAGE"},
                             {137, 204, 62, 28, 48, "HELIOS"}};

static void half(float x, float y, float s, Plan p, float flow, Color hull) {
    float tip = x + s * p.span, lead = y + p.tip, aft = lead + p.chord, root = x + s * 13;
    float engine = x + s * p.nacelle;
    tri(root, y + 90, tip, lead, root, y + 216, 0x175485c9);
    tri(root, y + 216, tip, lead, tip, aft, 0x103655f0);
    line(root, y + 90, tip, lead, 2, EDGE);
    line(root, y + 216, tip, aft, 2, EDGE);
    line(tip, lead, tip, aft, 3, GOLD);
    for (int i = 1; i < 6; i++) {
        float t = i / 6.f, u = root + (tip - root) * t, a = y + 90 + (p.tip - 90) * t,
              b = y + 216 + (p.tip + p.chord - 216) * t;
        line(u, a, u, b, i == 5 ? 3 : 1, i == 5 ? GOLD : 0x51cef790);
    }
    line(root, y + 115, tip, lead + p.chord * .28f, 1, ICE);
    line(root, y + 194, tip, aft - p.chord * .16f, 1, ICE);
    line(tip, lead - 18, tip, lead, 1, GOLD);
    disk(tip, lead - 18, 2, WHITE);
    glow(tip, lead - 18, 10, GOLD);
    // Armoured nacelle, split vanes and speed-dependent exhaust.
    box(engine - 12, y + 122, 24, 108, 0x081f33ff);
    tri(engine - 12, y + 122, engine + 12, y + 122, engine, y + 91, 0x195273ff);
    for (int l = -1; l <= 1; l += 2) {
        float edge = engine + l * 12;
        line(edge, y + 230, edge, y + 122, 2, EDGE);
        line(edge, y + 122, engine, y + 91, 1.5f, EDGE);
        line(edge, y + 177, engine + l * 6, y + 188, 1, ICE);
        line(engine + l * 6, y + 188, engine + l * 6, y + 215, 1, ICE);
    }
    box(engine - 3, y + 117, 6, 45, 0x3694bfe0);
    for (int i = 0; i < 5; i++)
        box(engine - 8, y + 131 + i * 6, 16, 2, ICE);
    box(engine - 12, y + 219, 24, 4, GOLD);
    box(engine - 10, y + 228, 20, 3, WHITE);
    if (flow > 0) {
        glow(engine, y + 232, 17 + 7 * flow, 0x2deaffad);
        tri(engine - 8, y + 232, engine + 8, y + 232, engine, y + 236 + 28 * flow, 0x70ffff9f);
    }
    float spine = x + s * 23;
    tri(x, y + p.nose, x, y + 224, spine, y + 147, 0x154c6bff);
    tri(x, y + 224, spine, y + 147, spine, y + 208, 0x113051ff);
    line(x, y + p.nose, spine, y + 147, 2, hull);
    line(spine, y + 147, spine, y + 208, 2, hull);
    line(spine, y + 208, x, y + 224, 2, hull);
    line(x + s * 5, y + 159, x + s * 5, y + 205, 2, GOLD);
    line(x + s * 12, y + 165, x + s * 12, y + 197, 1, ICE);
    tri(x, y + 78, x, y + 128, x + s * 11, y + 115, 0x56c8e6ce);
    line(x, y + 78, x + s * 11, y + 115, 1.4f, WHITE);
    line(x + s * 11, y + 115, x, y + 128, 1.4f, WHITE);
    line(spine, y + 181, engine - s * 12, y + 157, 2, EDGE);
    line(spine, y + 192, engine - s * 12, y + 168, 1, ICE);
}

static void metric(float x, float y, const char *label, float n, Color c) {
    char value[16];
    n = SDL_clamp(n, 0, 100);
    if (n <= 20)
        c = WARN;
    snprintf(value, sizeof value, "%.0f%%", n);
    text(x, y + 4, 17, DIM, label);
    text(x + 180 - measure(23, value), y, 23, c, value);
    for (int i = 0; i < 18; i++) {
        box(x + i * 10, y + 35, 8, 7, 0x214052ff);
        float filled = SDL_clamp(n * .18f - i, 0, 1);
        if (filled > 0)
            box(x + i * 10, y + 35, 8 * filled, 7, c);
    }
}

void vector_draw(const App *a, float x, float y) {
    const Game *g = &a->g;
    bool dock = a->walk.docked || a->page == HOME;
    int model = dock ? a->p.model : g->model;
    Plan p = plans[SDL_clamp(model, 0, 4)];
    float speed = dock ? 0 : hypotf(g->vel.y, hypotf(g->vel.x, g->vel.z));
    float hull = dock ? 100 : g->hp;
    float cx = x + 210;
    float t = dock ? a->time : g->time;
    for (int i = -9; i <= 9; i++)
        box(cx + i * 20, y + 7, 1, 262, 0x4497d425);
    for (int i = 0; i <= 13; i++)
        box(x + 12, y + 8 + i * 20, 396, 1, 0x4497d425);
    for (int i = 0; i < 27; i++) {
        int w = i % 5 ? 4 : 10;
        box(x + 8, y + 8 + i * 10, w, 1, 0x61bceca0);
        box(x + 412 - w, y + 8 + i * 10, w, 1, 0x61bceca0);
    }
    ring(cx, y + 145, 103, 1, 0x61bcec50);
    glow(cx, y + 145, 126, 0x155d9065);
    for (int s = -1; s <= 1; s += 2)
        half(cx, y, s, p, fminf(speed / 260, 1) * (.9f + .09f * sinf(t * 28)), hull <= 20 ? WARN : AQUA);
    line(cx, y + p.nose, cx, y + 224, 1, EDGE);
    ring(cx, y + 145, 11, 1, GOLD);
    disk(cx, y + 145, 4, WHITE);
    float scan = y + 139 - 124 * cosf(t * 1.9f);
    box(x + 19, scan - 5, 382, 11, 0x50ffed17);
    box(x + 19, scan, 382, 1.4f, 0x83fffbdc);
    for (int s = -1; s <= 1; s += 2)
        tri(cx + s * 191, scan - 5, cx + s * 191, scan + 5, cx + s * 182, scan, AQUA);
    text(x + 24, y + 12, 20, WHITE, p.name);
    char b[48];
    snprintf(b, sizeof b, "SF / %02d", model + 1);
    text(x + 396 - measure(16, b), y + 15, 16, DIM, b);
    metric(x + 18, y + 278, english ? "HULL" : "船体", hull, GOLD);
    metric(x + 222, y + 278, english ? "SHIELD" : "防壁", dock ? 100 : g->shield, AQUA);
    int alive = 0, total = 0;
    if (dock) {
        for (int i = 0; i < a->p.count; i++)
            alive += !!a->p.wing[i].active;
        total = a->p.count;
    } else {
        for (int i = 0; i < g->unit_count; i++)
            if (g->units[i].kind == 2) {
                total++;
                alive += g->units[i].hp > 0;
            }
    }
    box(x + 18, y + 333, 384, 1, 0x649ace70);
    text(x + 18, y + 343, 16, DIM, english ? "VELOCITY" : "速度");
    text(x + 222, y + 343, 16, DIM,
         dock ? (english ? "ASSIGNED" : "出撃指定") : (english ? "WING ACTIVE" : "僚機稼働数"));
    snprintf(b, sizeof b, "%.0f m/s", speed);
    text(x + 18, y + 363, 23, WHITE, b);
    snprintf(b, sizeof b, "%d / %d", alive, total);
    text(x + 222, y + 363, 23, alive < total && !dock ? GOLD : WHITE, b);
}
