#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(j,e) (english ? (e) : (j))
#define AQUA 0x73fbfffeu
#define AMBER 0xffbd53feu
#define PALE 0xdaf5ffffu
#define WIRE 0x5dcfeab0u

// Rotate the entire plan (including the heading vector) so the bow or
// observation deck points right. Both axes have the same metres/pixel.
typedef struct { float x, y, k; } Plan;

static void housing(float x, float y, bool port) {
    const float px[] = {0, 12, 368, 368, 354, 0}, py[] = {12, 0, 0, 242, 256, 256};
    for (int i = 0; i < 6; i++) {
        int j = (i + 1) % 6;
        tri(x + 184, y + 128, x + px[i], y + py[i], x + px[j], y + py[j], 0x041729ce);
        line(x + px[i], y + py[i], x + px[j], y + py[j], 1.3f, WIRE);
    }
    for (int i = 16; i <= 352; i += 21)
        box(x + i, y + 40, 1, 176, 0x63cfff16);
    for (int i = 65; i < 216; i += 21)
        box(x + 2, y + i, 364, 1, 0x63cfff16);
    box(x + 12, y, 88, 2, AQUA);
    box(x + 266, y + 254, 88, 2, AQUA);
    box(x + 2, y + 40, 364, 1, WIRE);
    box(x + 2, y + 216, 364, 1, WIRE);
    for (int i = 0; i < 3; ++i)
        line(x + 15 + i * 6, y + 26, x + 21 + i * 6, y + 14, 3, AQUA);
    text(x + 45, y + 8, 18, PALE, port ? L("港内マップ", "Station") : L("船内マップ", "Deck plan"));
    const char *hint = L("TAB   拡大", "TAB   Expand");
    text(x + 351 - measure(16, hint), y + 10, 16, AQUA, hint);
}

static void bay(Plan m, float from, float to, float half) {
    float x = m.x + from*m.k, y = m.y - half*m.k;
    float w = (to-from)*m.k, h = 2*half*m.k;
    box(x, y, w, h, 0x14668f71);
    box(x, y, w, 1.5f, WIRE);
    box(x, y+h-1.5f, w, 1.5f, WIRE);
    box(x, y, 1, h, WIRE);
    box(x+w-1, y, 1, h, WIRE);
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            box(x + (w-7)*i, y + (h-3)*j, 7, 3, 0x6ff9ffce);
}

static void placard(const App *a, Plan m, int id, int target, float x, float y) {
    Vec p = deck_point(a, id);
    const char *s = deck_label(id);
    float size = 15, width = measure(size, s);
    if (width > 76)
        size *= 76 / width;
    line(m.x + p.z*m.k, m.y + p.x*m.k, x, y + (y < m.y ? 10 : -10), 1, id == target ? AMBER : WIRE);
    text(x - measure(size, s)*.5f, y-10, size, id == target ? AMBER : PALE, s);
}

static void route(Plan m, float x, float z, float tx, float tz) {
    float ax = m.x + z*m.k, ay = m.y + x*m.k;
    float bx = m.x + tz*m.k, by = m.y + tx*m.k;
    line(ax, ay, bx, by, 6, 0xffac3c42);
    line(ax, ay, bx, by, 2, AMBER);
}

void deck_map(const App *a, float x, float y) {
    const Walk *w = &a->walk;
    bool port = w->station;
    int target = deck_target(a);
    if (target > 18 || ((target >= 4 && target <= 16) != port))
        target = -1;
    housing(x, y, port);
    float extra = deck_extension(a->p.model);
    float k = port ? 4.25f : fminf(18, 312 / (10 + extra));
    Plan m = {x + 184 + (port ? -16 : extra * .5f)*k, y + 128, k};
    if (port) {
        bay(m, -11, 10.5f, 8);
        bay(m, 10.5f, 23.5f, 3);
        bay(m, 23.5f, 43, 13);
        placard(a,m,6,target,x+132,y+54);
        placard(a,m,12,target,x+224,y+54);
        placard(a,m,11,target,x+312,y+54);
        placard(a,m,7,target,x+101,y+203);
        placard(a,m,13,target,x+216,y+203);
        placard(a,m,14,target,x+301,y+203);
    } else {
        bay(m, -5-extra, -5, 1.55f);
        bay(m, -5, 5, 3.2f);
        for (int i = 1; i <= 4; ++i)
            box(m.x - (5 + i*extra/5)*k, m.y - k, 1, k*2, WIRE);
        placard(a,m,3,target,x+55,y+54);
        placard(a,m,17,target,x+153,y+54);
        placard(a,m,1,target,x+249,y+54);
        placard(a,m,18,target,x+153,y+203);
        placard(a,m,2,target,x+249,y+203);
        placard(a,m,0,target,x+325,y+203);
    }
    for (int i = 0; i <= 18; ++i) {
        if ((i >= 4 && i <= 16) != port)
            continue;
        Vec p = deck_point(a, i);
        box(m.x + p.z*k - 2.5f, m.y + p.x*k - 2.5f, 5, 5, PALE);
    }
    if (target >= 0) {
        Vec t = deck_point(a, target);
        float z = w->z, u = w->x;
        // Pin the route to both ends of the narrow connecting passage.
        float lo = port ? 10.5f : -5, hi = port ? 23.5f : -5;
        bool increasing = z < t.z;
        for (int i = 0; i < (port ? 2 : 1); i++) {
            float gate = increasing == (i == 0) ? lo : hi;
            if (increasing ? z < gate && t.z > gate : z > gate && t.z < gate) {
                route(m, u, z, 0, gate);
                u = 0;
                z = gate;
            }
        }
        route(m, u, z, t.x, t.z);
        float tx = m.x + t.z*k, ty = m.y + t.x*k;
        disk(tx, ty, 4, AMBER);
        ring(tx, ty, 9 + 2*sinf(a->time*4), 1.5f, AMBER);
        char d[32];
        snprintf(d, sizeof d, "%.1f m", deck_distance(a, target));
        text(x + 17, y + 225, 18, AMBER, deck_label(target));
        text(x + 346 - measure(18,d), y + 225, 18, AMBER, d);
    } else {
        tri(x+15, y+230, x+27, y+236, x+15, y+242, AQUA);
        text(x + 36, y + 226, 16, PALE, L("現在地", "Position"));
        const char *hint = L("目的地を選択", "Set waypoint");
        text(x + 346 - measure(16,hint), y + 226, 16, AQUA, hint);
    }
    float px = m.x + w->z*k, py = m.y + w->x*k;
    float dx = cosf(w->yaw), dy = sinf(w->yaw);
    disk(px, py, 10, 0x001529ec);
    tri(px + 11*dx, py + 11*dy, px - 5*dx - 6*dy, py - 5*dy + 6*dx,
        px - 5*dx + 6*dy, py - 5*dy - 6*dx, AQUA);
}
