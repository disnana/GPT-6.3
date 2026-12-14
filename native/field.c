#include "app.h"
#include <math.h>
#include <stdlib.h>

typedef struct {
    float x, y, z, w;
    int id;
} Contact;

static Color fade(Color c, float a) { return (c & 0xffffff00u) | (unsigned)(255 * fminf(1, fmaxf(a, 0))); }

static void stars(const Game *g, float speed) {
    float warp = g->hyper > 0 ? 1.f : 0.f;
    for (int i = 0; i < 130; i++) {
        float a = i * 2.39996f;
        float phase = fmodf(i * .641f + g->time * (.21f + (i % 9) * .015f), 1.f);
        float r = 80 + phase * phase * 960;
        float len = (1 + speed * .04f + warp * 130) * phase;
        float x = cosf(a), y = sinf(a);
        line(800 + x * r, 450 + y * r, 800 + x * (r + len), 450 + y * (r + len), 1.3f + warp,
             fade(0x84eaff00, phase * (.34f + warp * .55f)));
    }
    if (g->warp_cd > 9.55f) {
        float k = (10 - g->warp_cd) / .45f;
        ring(800, 450, 64 + 960 * k, 8, fade(0x70ffff00, 1 - k));
        glow(800, 450, 1100, fade(0x5aefff00, 1 - k));
    }
}
static void escape_pod(float x, float y, float w, float t) {
    float r = w * .36f;
    glow(x, y, w * 1.3f, 0xffa115a0);
    for (int s = -1; s <= 1; s += 2) {
        line(x + s * r * .74f, y - r * .7f, x + s * r * .74f, y + r * .7f, r * .46f, 0xcd640fff);
        line(x + s * r * .74f, y - r * .6f, x + s * r * .74f, y, r * .28f, 0xffefadff);
    }
    disk(x, y, r * .78f, 0xffbc41ff);
    disk(x, y, r * .55f, 0x172139ff);
    disk(x - r * .14f, y - r * .17f, r * .25f, 0x97eeffff);
    float f = fmodf(t, 1.f);
    ring(x, y, r * (1.2f + f * 1.6f), 1.6f, fade(0xffcb4a00, 1 - f));
}
static void carrier(float x, float y, float w, float t) {
    // Twin armored hangars and chase lights along the landing deck.
    float k = w / 100;
    ship(x, y, w, 1.02f, .37f, 0, 2, .24f, t);
    for (int j = -1; j <= 1; j += 2) {
        float a = x - 32 * k, b = y + (j * 9 + 5) * k;
        line(a, b, a + 55 * k, b - 14 * k, 10 * k, 0x20344aff);
        line(a, b - 2 * k, a + 55 * k, b - 16 * k, 5 * k, 0x91a9bdff);
        for (int i = 0; i < 13; i++) {
            float q = (i + fmodf(t * 4, 1)) * 4;
            disk(a + k * q, b - k * q * .25f, k * .75f, 0x9dffffff);
        }
        glow(a, b, k * 14, 0x43dcffff);
    }
}
static void burst(Contact p, float f, bool dead) {
    float size = dead ? p.w * 1.7f : p.w * .68f;
    float radius = size * (1 - f + .08f);
    Color flare = dead ? 0xff762200 : 0xffd58600;
    glow(p.x, p.y, size * 1.6f, fade(flare, f));
    glow(p.x, p.y, size * .85f, fade(0xffffff00, f));
    if (dead)
        ring(p.x, p.y, radius, 2, fade(flare, f));
    for (int i = 0; i < (dead ? 28 : 8); i++) {
        float a = i * 2.4f + p.id, x = cosf(a) * radius, y = sinf(a) * radius;
        float q = .5f + (i % 7) * .15f;
        line(p.x + x * q, p.y + y * q, p.x + x * (q + .22f), p.y + y * (q + .22f), 2, fade(0xffcf5600, f));
    }
}
static void bolt(float x, float y, float u, float v, float f, Color ink) {
    float travel = 1 - f;
    float a = x + (u - x) * travel, b = y + (v - y) * travel;
    float c = x + (u - x) * fminf(1, travel + .48f), d = y + (v - y) * fminf(1, travel + .48f);
    line(a, b, c, d, 10, fade(ink, .32f));
    line(a, b, c, d, 4, fade(ink, .93f));
    line(a, b, c, d, 1.7f, 0xffffffff);
    glow(c, d, 32, fade(ink, .97f));
}
// Unit indices remain stable throughout the sortie, including the death flash.
static void tracer(const Game *g, Contact p, bool cockpit) {
    const Unit *u = &g->units[p.id];
    float x = 800, y = cockpit ? 850 : 635, z;
    if (u->victim >= 0 && !project(g, g->units[u->victim].pos, &x, &y, &z))
        return;
    bolt(p.x, p.y, x, y, -u->flash, u->kind == 2 ? 0x62baff00 : 0xff442200);
}
static int compare_depth(const void *a, const void *b) {
    float d = ((const Contact *)b)->z - ((const Contact *)a)->z;
    return (d > 0) - (d < 0);
}

void playfield(App *a) {
    Game *g = &a->g;
    Vec v = g->vel;
    float speed = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    stars(g, speed);
    Contact contacts[SDL_arraysize(g->units)];
    int n = 0;
    float tx = 800, ty = 450;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = g->units + i;
        if (u->hp <= 0 && u->flash <= 0)
            continue;
        Contact p = {.id = i};
        if (!project(g, u->pos, &p.x, &p.y, &p.z))
            continue;
        float span = (float[]){15, 24, 17, 10, 95}[u->kind];
        p.w = fminf(span * 730 / p.z, u->kind == 4 ? 630 : 215);
        if (p.x < -p.w || p.x > 1600 + p.w || p.y < -p.w || p.y > 900 + p.w)
            continue;
        contacts[n++] = p;
        if (i == g->victim) {
            tx = p.x;
            ty = p.y;
        }
    }
    qsort(contacts, n, sizeof(*contacts), compare_depth);
    bool cockpit = a->p.view == 1;
    int traces = 0;
    for (int i = 0; i < n; i++) {
        Contact p = contacts[i];
        const Unit *u = g->units + p.id;
        if (u->hp > 0) {
            if (u->kind == 3)
                escape_pod(p.x, p.y, p.w, g->time);
            else if (u->kind == 4)
                carrier(p.x, p.y, p.w, g->time);
            else {
                float heading = atan2f(u->vel.x, u->vel.z) - g->yaw;
                float bank = .34f * sinf(g->time * 1.6f + p.id);
                int model = u->kind == 2 ? 7 + g->frame[p.id] : 3;
                // Reserve full detail for the nearest contacts and the target.
                if (n - i > 24 && g->target != p.id)
                    model |= 16;
                if (u->kind == 2 && a->deployed > 12)
                    p.w = fminf(p.w, 94.f);
                ship(p.x, p.y, p.w, heading, .26f, bank, model, .55f, g->time);
                if (u->kind == 1 && u->shield > 0)
                    ring(p.x, p.y, p.w * .55f, 1.6f, 0xff6b727a);
            }
        }
        if (u->flash > 0)
            burst(p, u->flash, u->hp <= 0);
        if (u->flash < 0 && (u->kind != 2 || traces < 8)) {
            tracer(g, p, cockpit);
            if (u->kind == 2)
                traces++;
        }
    }
    float scale = a->p.view == 2 ? 350 : 270;
    if (g->shot > 0) {
        for (int j = -1; j <= 1; j += 2) {
            float x = 800 + j * (cockpit ? 492 : scale * .32f),
                  y = cockpit ? 771 : 635 - j * sinf(g->roll) * scale * .32f;
            glow(x, y, 66, fade(0x4aeaff00, g->shot));
            bolt(x, y, tx, ty, g->shot, 0x29eaff00);
        }
    }
    if (!cockpit) {
        ship(800, 635, scale, .06f * g->roll, .32f, g->roll, g->model >= 3 ? g->model + 2 : g->model,
             fminf(speed / 225, 1), g->time);
        if (g->hurt > 0)
            glow(800, 635, 230, fade(g->shield > 0 ? 0x4bceff00 : 0xff632400, g->hurt * .84f));
    }
    hud(&a->g, a->p.view, (int[]){300, 600, 1200, 0}[a->p.range]);
}
