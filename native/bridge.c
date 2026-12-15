#include "interior.h"
#include <math.h>
#include <stdio.h>

// Independent 600 x 220 glass displays. The room renderer projects these
// primitives onto the instrument panel, including the type atlas UVs.
#define BG 0x04131dffu
#define GRID 0x284658ffu
#define INK 0xeefaffffu
#define AQUA 0x4ceaffffu
#define GREEN 0x7cffb8ffu
#define ALERT 0xff6e60ffu
#define AMBER 0xffbe56ffu
#define DEG 57.2957795f

static void center(float x, float y, float size, Color c, const char *s) {
    text(x - measure(size, s) * .5f, y, size, c, s);
}

static void tape(float x, float y, float width, float height, float value, Color c) {
    for (int i = 0; i < 10; i++) {
        float w = width / 10 - 5, left = x + width * .1f * i;
        box(left, y, w, height, GRID);
        float part = fminf(1, value * .1f - i);
        if (part > 0)
            box(left, y, w * part, height, c);
    }
}

static void integrity(const Game *g, bool dock) {
    for (int i = 0; i < 2; i++) {
        float value = dock ? 100 : i ? g->hp : g->shield;
        Color tint = value <= 20 ? ALERT : i ? GREEN : AQUA;
        float y = 10 + i * 104;
        text(21, y, 49, tint, i ? (english ? "HULL" : "船体") : (english ? "SHIELD" : "防壁"));
        char label[16];
        snprintf(label, sizeof label, "%.0f%%", value);
        text(576 - measure(55, label), y - 3, 55, INK, label);
        tape(22, y + 61, 562, 26, value, tint);
    }
}

static void speed(const Game *g, bool dock) {
    float v = dock ? 0 : hypotf(hypotf(g->vel.x, g->vel.z), g->vel.y);
    text(19, 11, 45, AQUA, english ? "SPEED" : "速度");
    text(20, 67, 46, INK, "m/s");
    char label[24];
    snprintf(label, sizeof label, "%.0f", v);
    text(573 - measure(106, label), 0, 106, INK, label);
    line(21, 119, 577, 119, 4, GRID);
    text(19, 143, 42, AMBER, english ? "BOOST" : "加速残量");
    tape(206, 150, 377, 32, dock ? 100 : g->boost, AMBER);
}

static void attitude(const Game *g, bool dock) {
    float pitch = dock ? 0 : g->pitch * DEG;
    float bank = dock ? 0 : g->bank;
    float cs = cosf(bank), sn = sinf(bank);
    // Pitch ladder spans +/-30 degrees and rotates around the fixed wings.
    disk(300, 110, 100, 0x103044ffu);
    for (int i = -9; i <= 9; i++) {
        float d = (pitch - i * 10) * 3;
        if (fabsf(d) > 90)
            continue;
        float span = i ? (i % 2 ? 24 : 44) : sqrtf(92 * 92 - d * d);
        float x = 300 - d * sn, y = 110 + d * cs;
        line(x - span * cs, y - span * sn, x + span * cs, y + span * sn, i ? 4 : 6,
             i < 0 ? AMBER
             : i   ? AQUA
                   : INK);
    }
    for (int s = -1; s <= 1; s += 2) {
        line(300 + 73 * s, 110, 300 + 29 * s, 110, 10, BG);
        line(300 + 73 * s, 110, 300 + 29 * s, 110, 6, AMBER);
        line(300 + 29 * s, 107, 300 + 29 * s, 127, 6, AMBER);
    }
    disk(300, 110, 7, AMBER);
    tri(300 + sn * 81, 110 - cs * 81, 300 + sn * 98 + cs * 9, 110 - cs * 98 + sn * 9, 300 + sn * 98 - cs * 9,
        110 - cs * 98 - sn * 9, INK);
    center(102, 21, 43, AQUA, english ? "HDG" : "方位");
    center(499, 21, 43, AQUA, english ? "PITCH" : "ピッチ");
    if (dock) {
        center(102, 96, 61, INK, "---");
        center(499, 96, 61, INK, "---");
    } else {
        char label[24];
        int heading = ((int)lroundf(fmodf(g->yaw * DEG, 360)) + 360) % 360;
        snprintf(label, sizeof label, "%03d", heading);
        center(102, 92, 69, INK, label);
        snprintf(label, sizeof label, "%+d", (int)lroundf(pitch));
        center(499, 92, 69, INK, label);
    }
}

static void power(const App *a) {
    const Game *g = &a->g;
    bool dock = a->page != FLIGHT && a->walk.docked;
    for (int i = 0; i < 2; i++) {
        float v = dock ? (i ? 0 : 100) : (i ? g->heat : g->energy);
        float y = 9 + 65 * i;
        Color c = i ? (v >= 80 ? ALERT : AMBER) : (v < 20 ? ALERT : AQUA);
        text(19, y, 42, c, i ? (english ? "HEAT" : "熱量") : (english ? "PWR" : "電力"));
        tape(168, y + 10, 291, 27, v, c);
        char label[16];
        snprintf(label, sizeof label, "%.0f", v);
        text(578 - measure(49, label), y - 4, 49, INK, label);
    }
    box(17, 140, 566, 68, GRID);
    text(29, 150, 43, AQUA, "FTL");
    char label[32];
    if (!dock && g->hyper > 0)
        snprintf(label, sizeof label, "%s", english ? "ON   H  Exit" : "航行中   H  解除");
    else if (!dock && g->drive_cd > 0)
        snprintf(label, sizeof label, "CD  %.1f s", g->drive_cd);
    else
        snprintf(label, sizeof label, "%d EN", ftl_cost(dock ? a->p.drive : g->drive));
    text(565 - measure(43, label), 150, 43, INK, label);
}

static void scope(const Game *g, bool dock) {
    // Heading-up plan position display. Keep the total cost bounded even
    // in full fleet battles by plotting only threats within two kilometres.
    ring(115, 110, 98, 4, AQUA);
    ring(115, 110, 49, 3, GRID);
    line(17, 110, 213, 110, 3, GRID);
    line(115, 12, 115, 208, 3, GRID);
    if (dock) {
        center(406, 41, 45, AQUA, english ? "RADAR" : "レーダー");
        center(406, 109, 50, GREEN, english ? "DOCKED" : "停泊中");
    } else {
        int count = 0;
        float s = sinf(g->yaw), c = cosf(g->yaw);
        for (int i = 0; i < g->unit_count; i++) {
            const Unit *u = &g->units[i];
            if (u->hp <= 0 || u->kind > 1)
                continue;
            float x = u->pos.x - g->pos.x, y = u->pos.y - g->pos.y, z = u->pos.z - g->pos.z;
            if (x * x + y * y + z * z > 2000 * 2000)
                continue;
            count++;
            float u0 = 115 + (x * c - z * s) * .045f;
            float v0 = 110 - (x * s + z * c) * .045f;
            tri(u0 - 6, v0 - 5, u0 + 6, v0 - 5, u0, v0 + 6, g->target == i ? AMBER : ALERT);
        }
        center(406, 15, 42, AQUA, english ? "RADAR  2 km" : "索敵  2 km");
        char label[32];
        snprintf(label, sizeof label, english ? "HOSTILE  %d" : "敵影  %d", count);
        center(406, 103, 42, count ? ALERT : GREEN, label);
    }
    tri(115, 99, 105, 121, 125, 121, INK);
}

void bridge_panel(const App *a, int id) {
    box(0, 0, 599, 219, BG);
    bool dock = a->page != FLIGHT && a->walk.docked;
    switch (id) {
    case 0:
        integrity(&a->g, dock);
        break;
    case 1:
        speed(&a->g, dock);
        break;
    case 2:
        attitude(&a->g, dock);
        break;
    case 3:
        power(a);
        break;
    case 4:
        scope(&a->g, dock || a->market.moored);
        break;
    }
}
