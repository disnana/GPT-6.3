#include "app.h"
#include <math.h>
#include <stdio.h>

#define CYAN 0x55ebffffu
#define GOLD 0xffc05affu
#define ICE 0xe6fcffffu
#define DIM 0x87b9d4ffu
#define GRID 0x4fb9e768u
#define RED 0xff7067ffu
#define TAU 6.2831853f
#define TILT .56f
#define RAD 184.f

static void plane(float x, float y, float t) {
    // The sweep uses simulation time, so a paused scene remains stationary.
    float phase = t * 1.82f;
    for (int i = 0; i < 32; i++) {
        float a = phase - i * .023f, b = a - .023f;
        tri(x, y, x + RAD * sinf(a), y - TILT * RAD * cosf(a), x + RAD * sinf(b), y - TILT * RAD * cosf(b),
            0x36eaff00u + (32 - i) * 2);
    }
    line(x, y, x + RAD * sinf(phase), y - RAD * TILT * cosf(phase), 1.6f, 0x64fbffbeu);
    for (int i = 0; i < 96; i++) {
        float a = i * TAU / 96, b = (i + 1) * TAU / 96;
        float dx = sinf(a), dy = -TILT * cosf(a);
        for (int j = 1; j <= 3; j++) {
            if (j == 1 && i % 2)
                continue;
            float r = RAD * j / 3;
            line(x + dx * r, y + dy * r, x + sinf(b) * r, y - TILT * cosf(b) * r, j == 3 ? 1.6f : 1,
                 j == 3 ? 0x63daffbbu : GRID);
        }
        bool major = i % 12 == 0;
        if (major)
            line(x, y, x + dx * RAD, y + dy * RAD, 1, GRID);
        float outer = RAD + (major ? 14 : i % 4 ? 5 : 9);
        line(x + dx * (RAD + 2), y + dy * (RAD + 2), x + dx * outer, y + dy * outer, major ? 2 : 1,
             major ? CYAN : GRID);
    }
    tri(x, y - 10, x - 54, y - 99, x + 54, y - 99, 0x31beff1du);
    tri(x - 6, y - 118, x + 6, y - 118, x, y - 112, ICE);
    tri(x, y - 13, x - 9, y + 9, x, y + 4, ICE);
    tri(x, y - 13, x + 9, y + 9, x, y + 4, CYAN);
}

static void mark(float x, float y, int kind, bool selected, float stem, float t) {
    Color c = selected ? GOLD : kind < 2 ? RED : kind == 3 ? 0xa3ff92ffu : CYAN;
    if (fabsf(stem) > 2) {
        line(x, y, x, y - stem, 1.4f, (c & 0xffffff00u) | 0xa0u);
        box(x - 3, y - 1, 6, 2, c);
        y -= stem;
    }
    float w = kind == 1 || selected ? 7 : 5;
    if (kind < 2) {
        tri(x - w, y - w * .5f, x + w, y - w * .5f, x, y + w, c);
        if (kind == 1)
            box(x - w, y - 8, 2 * w, 2, c);
    } else if (kind == 2)
        tri(x - w, y + 3, x + w, y + 3, x, y - w, c);
    else if (kind == 3) {
        box(x - 2, y - 6, 4, 12, c);
        box(x - 6, y - 2, 12, 4, c);
    } else
        box(x - 5, y - 5, 10, 10, c);
    if (!selected)
        return;
    float r = 14 + 1.5f * sinf(t * 6);
    for (int u = -1; u <= 1; u += 2)
        for (int v = -1; v <= 1; v += 2) {
            line(x + u * r, y + v * r, x + u * (r - 7), y + v * r, 2, GOLD);
            line(x + u * r, y + v * r, x + u * r, y + v * (r - 7), 2, GOLD);
        }
}

static void metric(float x, float y, const char *label, const char *value) {
    text(x, y, 16, DIM, label);
    float size = 25;
    while (size > 12 && measure(size, value) > 130)
        size--;
    text(x, y + 22, size, ICE, value);
}

void scope_draw(const App *a, float x, float y) {
    const Game *g = &a->g;
    int range = (int[]){300, 600, 1200, 600}[a->p.range];
    float cx = x + 210, cy = y + 157;
    plane(cx, cy, g->time);
    float yaw = g->yaw + (a->free_look ? a->look_yaw : 0);
    float pitch = a->free_look ? SDL_clamp(g->pitch + a->look_pitch, -1.55f, 1.55f) : g->pitch;
    float s = sinf(yaw), c = cosf(yaw), p = sinf(pitch), q = cosf(pitch);
    float sn = sinf(g->bank), cs = cosf(g->bank);
    bool allies[24][32] = {0};
    int hostile = 0;
    float distance = 0, closing = 0, altitude = 0;
    bool locked = false;
    // Render the tracked unit last. Only friendlies in a dense formation share a symbol.
    for (int i = 0; i <= g->unit_count; ++i) {
        bool selected = i == g->unit_count;
        int id = selected ? g->target : i;
        if (id < 0 || id >= g->unit_count || (!selected && id == g->target))
            continue;
        const Unit *u = &g->units[id];
        if (u->hp <= 0)
            continue;
        hostile += u->kind < 2;
        float dx = u->pos.x - g->pos.x, dy = u->pos.y - g->pos.y, dz = u->pos.z - g->pos.z;
        float d = sqrtf(dx * dx + dy * dy + dz * dz);
        float f = dx * s + dz * c, r = dx * c - dz * s, h = dy * q - f * p;
        float right = r * cs + h * sn, up = h * cs - r * sn, forward = f * q + dy * p;
        float scale = RAD / fmaxf(range, d);
        float px = cx + right * scale, py = cy - forward * scale * TILT;
        float stem = up * scale * .45f;
        if (selected) {
            locked = true;
            distance = d;
            altitude = up;
            closing =
                d > .01f
                    ? ((g->vel.x - u->vel.x) * dx + (g->vel.y - u->vel.y) * dy + (g->vel.z - u->vel.z) * dz) /
                          d
                    : 0;
            line(cx, cy, px, py, 1.5f, 0xffc05a88u);
        } else if (u->kind == 2 && g->unit_count > 32) {
            int col = SDL_clamp((int)((px - x) / 14), 0, 31);
            int row = SDL_clamp((int)((py - stem - y) / 14), 0, 23);
            if (allies[row][col])
                continue;
            allies[row][col] = true;
        }
        mark(px, py, u->kind, selected, stem, g->time);
    }
    char buf[64];
    snprintf(buf, sizeof buf, english ? "HOSTILE  %02d" : "敵影  %02d", hostile);
    text(x + 8, y + 3, 17, hostile ? RED : DIM, buf);
    snprintf(buf, sizeof buf, "%d m", range);
    text(x + 412 - measure(17, buf), y + 3, 17, CYAN, buf);
    box(x + 8, y + 306, 404, 1, GRID);
    if (!locked) {
        const char *hint = english ? "TAB    Acquire target" : "TAB    目標を選択";
        text(cx - measure(20, hint) * .5f, y + 340, 20, DIM, hint);
        return;
    }
    snprintf(buf, sizeof buf, english ? "TRACK   %03d" : "追跡中   %03d", g->target + 1);
    text(x + 8, y + 278, 17, GOLD, buf);
    snprintf(buf, sizeof buf, "%.0f m", distance);
    metric(x + 8, y + 321, english ? "RANGE" : "目標距離", buf);
    snprintf(buf, sizeof buf, "%+.0f m/s", closing);
    metric(x + 146, y + 321, english ? "CLOSING" : "接近速度", buf);
    snprintf(buf, sizeof buf, "%+.0f m", altitude);
    metric(x + 282, y + 321, english ? "HEIGHT" : "相対高度", buf);
}
