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
static bool flagship(const App *a, int i) { return (a->mode == 1 || a->mode == 2) && a->battle.boss == i; }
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
static void incoming(const Game *g) {
    for (int i = 0; i < g->bolt_count; ++i) {
        const EnemyBolt *b = g->bolts + i;
        float x, y, z, tx, ty, tz;
        if (!project(g, b->pos, &x, &y, &z) || x < -160 || x > 1760 || y < -160 || y > 1060)
            continue;
        if (b->guard >= 0) {
            float f = b->life / .16f;
            if (b->guard < g->unit_count && project(g, g->units[b->guard].pos, &tx, &ty, &tz) && tz > 6) {
                line(x, y, tx, ty, 6, fade(0x17ccff00, f * .55f));
                line(x, y, tx, ty, 1.8f, fade(0xeaffff00, f));
            }
            glow(x, y, 46, fade(0x29eeff00, f));
            ring(x, y, 4 + (1 - f) * 24, 2, fade(0x98ffff00, f));
            continue;
        }
        // Project the actual projectile and 55 ms of its flight path. A direct
        // incoming shot can be head-on, so the bright core stays visible alone.
        float r = fminf(13, 1.9f + (b->heavy ? 455 : 286) / z);
        Color tint = b->heavy ? 0xff8b1600 : 0xff234600;
        Vec tail = {b->pos.x - b->vel.x * .055f, b->pos.y - b->vel.y * .055f, b->pos.z - b->vel.z * .055f};
        if (project(g, tail, &tx, &ty, &tz) && tz > 4) {
            float length = hypotf(tx - x, ty - y);
            if (length > 1) {
                float k = fminf(1, 125 / length);
                tx = x + (tx - x) * k;
                ty = y + (ty - y) * k;
                line(tx, ty, x, y, r * 2.2f, fade(tint, .28f));
                line(tx, ty, x, y, r, fade(tint, .97f));
            }
        }
        glow(x, y, 6 * r, fade(tint, .85f));
        disk(x, y, r, fade(tint, .95f));
        disk(x, y, r * .56f, 0xfff8cbff);
    }
}
static int compare_depth(const void *a, const void *b) {
    float d = ((const Contact *)b)->z - ((const Contact *)a)->z;
    return (d > 0) - (d < 0);
}

void playfield(App *a) {
    Game *g = &a->g;
    Vec v = g->vel;
    float speed = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!a->cinematic)
        stars(g, speed);
    Contact contacts[SDL_arraysize(g->units)];
    int n = 0;

    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = g->units + i;
        if (u->hp <= 0 && u->flash <= 0)
            continue;
        Contact p = {.id = i};
        if (!project(g, u->pos, &p.x, &p.y, &p.z))
            continue;
        float span = u->kind == 2 ? 112 * hull_scale(g->frame[i]) : (float[]){15, 24, 0, 10, 95}[u->kind];
        if (flagship(a, i))
            span = (float[]){112, 142, 126}[a->battle.type];
        if (u->kind == 4)
            span = 156;
        p.w = fminf(span * g->focal / p.z, (u->kind == 4 || flagship(a, i)) ? 755 : 215);
        if (p.x < -p.w || p.x > 1600 + p.w || p.y < -p.w || p.y > 900 + p.w)
            continue;
        contacts[n++] = p;
    }
    qsort(contacts, n, sizeof(*contacts), compare_depth);
    bool cockpit = a->p.view == 1 || a->p.view == 3;
    int traces = 0;
    for (int i = 0; i < n; i++) {
        Contact p = contacts[i];
        const Unit *u = g->units + p.id;
        const struct Attitude *rot = &a->attitude[p.id];
        float heading = rot->yaw - g->yaw;
        float pitch = rot->pitch * cosf(heading) - g->pitch;
        float bank = rot->bank - g->bank + rot->pitch * sinf(heading);
        if (u->hp > 0) {
            if (u->kind == 3)
                escape_pod(p.x, p.y, p.w, g->time);
            else if (u->kind == 4 || flagship(a, p.id))
                capital_ship(p.x, p.y, p.w, heading, pitch, bank, u->kind == 4 ? 3 : a->battle.type,
                             rot->power, g->time);
            else {
                int model = u->kind == 2 ? 7 + g->frame[p.id] : 3;
                // Reserve full detail for the nearest contacts and the target.
                if (n - i > 24 && g->target != p.id)
                    model |= 16;
                if (u->kind == 2 && a->deployed > 12) {
                    // A rigid size cap made a line of escorts look like a flat
                    // row of identical markers. Compress only the largest spans.
                    if (detailed && p.w > 72) {
                        float extra = p.w - 72;
                        p.w = 72 + 64 * extra / (64 + extra);
                    } else if (!detailed)
                        p.w = fminf(p.w, 94.f);
                }
                if (detailed) {
                    // Each ship is drawn in a local camera frame. Account for
                    // the sightline to off-axis contacts at the window edges.
                    float dx = p.x - 800, dy = 450 - p.y;
                    heading -= atan2f(dx, g->focal);
                    pitch -= atan2f(dy, hypotf(g->focal, dx));
                    // Use projected area, not distance alone. Separate thresholds
                    // on approach and retreat stop detail flicker in formation.
                    float range = (float[]){.78f, 1.f, 1.32f, 1.65f}[a->p.preload];
                    float pixels = p.w * range * (1 - .28f * a->budget_scale);
                    unsigned char *tier = &a->lod[p.id];
                    if (pixels > (*tier >= 2 ? 91 : 110))
                        *tier = 2;
                    else if (pixels > (*tier >= 1 ? 37 : 47))
                        *tier = 1;
                    else
                        *tier = 0;
                    if (!(model & 16))
                        model |= *tier == 2 ? 32 : *tier == 1 ? 64 : 16;
                }
                ship(p.x, p.y, p.w, heading, pitch, bank, model, rot->power, g->time);
                if (u->kind == 1 && u->shield > 0)
                    ring(p.x, p.y, p.w * .55f, 1.6f, 0xff6b727a);
            }
        }
        if (u->flash > 0)
            burst(p, u->flash, u->hp <= 0);
        if (u->flash < 0 && u->kind == 2 && traces < 8 && u->victim >= 0 && u->victim < g->unit_count) {
            float x, y, z;
            if (project(g, g->units[u->victim].pos, &x, &y, &z)) {
                bolt(p.x, p.y, x, y, -u->flash, 0x62baff00);
                traces++;
            }
        } else if (u->flash < 0 && u->kind <= 1) {
            glow(p.x, p.y, fminf(50, p.w), fade(0xff632400, -u->flash * .8f));
        }
    }
    incoming(g);
    if (a->cinematic)
        return;
    // Track larger frames from farther back, retaining visible differences in silhouette.
    float beam = hull_beam(g->model);
    float scale = (a->p.view == 2 ? 1.30f : 1.f) * (213 + beam * 5.2f) * 112 * hull_scale(g->model) / beam;
    float center_y = a->p.view == 2 ? 593 : 613;
    if (!cockpit) {
        ship(800, center_y, scale, .06f * g->roll, .32f, g->roll, g->model >= 3 ? g->model + 2 : g->model,
             fminf(speed / 225, 1), g->time);
        if (g->hurt > 0)
            glow(800, center_y, 230, fade(g->shield > 0 ? 0x4bceff00 : 0xff632400, g->hurt * .84f));
    }
}
