#include "interior.h"
#include <math.h>

// HAVEN is built around a clear, two-way 60 m flight corridor. Only the
// pressure rings follow the approach axis; docks and solar farms are aligned
// to the world grid so their decks remain parallel across the entire port.
#define CARBON 0x142333ffu
#define RIB 0x394e63ffu
#define IRON 0x667c8dffu
#define SHELL 0xc4cbd0ffu
#define CERAMIC 0xede8d9ffu
#define COPPER 0xcf7434ffu
#define GLASS 0x0c2842ffu
#define LIGHT 0x9adefffeu
#define LAMP 0xffb658feu
#define MARKER 0xff4931feu

typedef struct {
    Vec center, side, up, axis;
    Color light;
    int lod;
    bool industrial;
} Port;

static Vec scaled(Vec v, float k) { return (Vec){v.x * k, v.y * k, v.z * k}; }
static Vec along(Vec p, Vec v, float k) { return (Vec){p.x + v.x * k, p.y + v.y * k, p.z + v.z * k}; }
static Vec cross(Vec a, Vec b) {
    return (Vec){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static float length(Vec v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
static void block(Vec o, float x, float y, float z, float w, float h, float d, Color c) {
    room_box(o.x + x, o.y + y, o.z + z, w, h, d, c);
}

static void collar(const Port *p) {
    // Short overlapping pressure cells form the central torus. Leave the
    // seams visible: the deep shadows between outer ribs give a speed cue.
    for (int i = 0; i < 32; i++) {
        float angle = i * .19634954f;
        Vec dir = along(scaled(p->side, cosf(angle)), p->up, sinf(angle));
        Vec hull = along(p->center, dir, 46);
        block(hull, 0, 0, 0, 12, 12, 13, i % 4 ? IRON : CARBON);
        Vec lip = along(p->center, dir, 37.5f);
        block(lip, 0, 0, 0, 3.7f, 3.7f, 5, p->light);
        if (p->lod > 0) {
            Vec crown = along(p->center, dir, 50);
            block(crown, 0, 0, 0, 8.9f, 8.9f, 14, i % 4 ? SHELL : COPPER);
            Vec liner = along(p->center, dir, 40);
            block(liner, 0, 0, 0, 6, 6, 7.6f, CARBON);
        }
        if (i % 4)
            continue;
        Vec gantry = along(p->center, dir, 54);
        block(gantry, 0, 0, 0, 13, 13, 18, SHELL);
        block(gantry, 0, 0, 0, 8, 8, 21, COPPER);
        for (int sign = -1; sign <= 1; sign += 2) {
            Vec pier = along(hull, p->axis, sign * 12);
            block(pier, 0, 0, 0, 11, 11, 15, RIB);
            Vec gate = along(hull, p->axis, sign * 23);
            block(gate, 0, 0, 0, 10, 10, 12, CERAMIC);
            block(along(gate, p->axis, sign * 6), 0, 0, 0, 6, 6, 5, i % 8 ? LAMP : p->light);
            if (p->lod > 0) {
                block(along(pier, dir, -5.6f), 0, 0, 0, 3, 3, 9, p->light);
                block(along(gate, dir, -5), 0, 0, 0, 4.6f, 4.6f, 6, CARBON);
            }
        }
    }
}

// Revolve a chamfered pressure vessel about the approach axis. Keep both
// faces closed since a pilot can inspect the station from either side.
static Vec meridian(const Port *p, float angle) {
    return along(scaled(p->side, cosf(angle)), p->up, sinf(angle));
}

static void band(const Port *p, Vec u, Vec v, float r, float z, float r2, float z2, Color c) {
    Vec a = along(p->center, p->axis, z), b = along(p->center, p->axis, z2);
    room_hull_face(along(a, u, r), along(a, v, r), along(b, v, r2), along(b, u, r2), c);
}

static void pressure_vessel(const Port *p) {
    const float step = .19634954f;
    Vec u = meridian(p, -.5f * step);
    for (int i = 0; i < 32; ++i) {
        Vec v = meridian(p, (i + .5f) * step);
        Vec normal = meridian(p, i * step);
        Mount m = {.center = p->center, .right = cross(normal, p->axis),
                   .up = normal, .forward = p->axis};
        Color tile = i % 8 == 2 ? 0xa66537ff : i % 3 ? 0x89939bff : 0xb7b7adff;
        band(p, u, v, 40, -10, 40, 10, CARBON);
        band(p, u, v, 56, -8, 56, 8, RIB);
        for (int side = -1; side <= 1; side += 2) {
            band(p, u, v, 40, side * 10, 43, side * 14, IRON);
            band(p, u, v, 43, side * 14, 52, side * 14, CARBON);
            band(p, u, v, 52, side * 14, 56, side * 8, tile);
            if (!p->lod)
                continue;
            // Reveal the observation gallery between projecting armour lips.
            mount_box(m, 0, 50.3f, side * 14.4f, 9.42f, 3.1f, 1.6f, tile);
            mount_box(m, 0, 44, side * 14.5f, 8.18f, 2.65f, 1.45f, IRON);
            mount_box(m, 0, 42.8f, side * 15.3f, 6.8f, .34f, .46f, p->light);
            if (p->lod > 1 && i % 4) {
                for (int j = -2; j <= 2; ++j) {
                    int on = (i * 7 + j * 3 + side + 9) % 11;
                    Color c = on < 3 ? GLASS : on < 6 ? 0xffd797fe : 0xb6dceffe;
                    mount_box(m, j * 1.68f, 47, side * 14.12f, 1.15f, .84f, .32f, c);
                }
                mount_box(m, -2.4f, 50.7f, side * 15.25f, 3.2f, .78f, .24f, RIB);
                mount_box(m, 2, 50, side * 15.3f, 3.5f, 1.52f, .45f, SHELL);
            }
        }
        if (!(i % 4)) {
            mount_box(m, 0, 51, 0, 9, 17, 34, RIB);
            mount_box(m, 0, 57, 0, 11.6f, 5, 24, tile);
            mount_box(m, 0, 60, 0, 6.5f, 1.2f, 21, CARBON);
            for (int side = -1; side <= 1; side += 2) {
                mount_box(m, 0, 48, side * 20, 10.4f, 13, 8, IRON);
                mount_box(m, 0, 48, side * 24, 8.6f, 10, 2, CARBON);
                mount_box(m, 0, 44.2f, side * 25, 6.5f, .58f, .7f, p->light);
                if (p->lod) {
                    for (int k = -1; k <= 1; k += 2) {
                        mount_box(m, k * 4.7f, 48, side * 22, 1.4f, 12, 9, SHELL);
                        mount_box(m, k * 2.5f, 55, side * 18, 1.2f, 1.7f, 10, COPPER);
                    }
                    mount_box(m, 0, 56, side * 17, 3.5f, .7f, 1.6f, LAMP);
                    for (int j = 0; j < 5; ++j)
                        mount_box(m, 0, 46 + j * 1.38f, side * 25.3f, 6.8f, .62f, 1, IRON);
                }
            }
        } else if (p->lod) {
            mount_box(m, 0, 56, 0, 10.4f, .8f, 14, tile);
            mount_box(m, 0, 40, 0, 6.8f, 1.4f, 17, RIB);
            if (i % 2)
                mount_box(m, 0, 39.25f, 0, .55f, .42f, 13, LAMP);
        }
        u = v;
    }
}

// Trussed service bridges connect the ring's lateral hardpoints to each
// end of the rectangular airlock, outside the 66 m wide corridor.
static void dock_braces(const Port *p) {
    Mount m = {.center = p->center, .right = p->side, .up = p->up, .forward = p->axis};
    for (int side = -1; side <= 1; side += 2) {
        for (int end = -1; end <= 1; end += 2) {
            Mount boom = m;
            boom.center = mounted(m, side * 41, 0, end * 40);
            float s = side * end * .26963f, c = .96296f;
            boom.forward = along(scaled(p->axis, c), p->side, -s);
            boom.right = along(scaled(p->side, c), p->axis, s);
            mount_box(boom, 0, 0, 0, 5, 7, 36, CARBON);
            for (int k = -1; k <= 1; k += 2) {
                mount_box(boom, 0, k * 4, 0, 6.1f, 1.6f, 36, IRON);
                mount_box(m, side * 36.6f, k * 10.8f, end * 56, 4.4f, 16, 5, RIB);
                mount_box(m, side * 36.6f, k * 16, end * 56, 6, 5.5f, 8, SHELL);
                mount_box(m, side * 36.6f, k * 16, end * 60, 4.8f, 2.6f, 1, CARBON);
                mount_box(m, side * 36.6f, k * 16, end * 60.6f, 3.5f, .55f, .36f, LAMP);
            }
            if (p->lod > 1)
                for (int j = -2; j <= 2; ++j) {
                    mount_box(boom, 0, 0, j * 6, 6.2f, 10.1f, .9f, j ? RIB : COPPER);
                    mount_box(boom, -side * 2.5f, .5f, j * 6 + 2, .52f, .42f, 2, LIGHT);
                }
        }
    }
}

static void radiator(const Port *p, Vec base, int sign) {
    // Three deployed double-sided radiator blades per outrigger. Under
    // minification collapse the panel grid into an uninterrupted blue strip.
    const Color photovoltaic = p->industrial ? 0x152841ffu : 0x254680ffu;
    block(base, sign * 38, 3, 7, 61, 3.4f, 4, RIB);
    for (int i = 0; i < 3; i++) {
        float x = sign * (28 + i * 16);
        block(base, x, 3, 7, 14.8f, 89, 1.7f, i == 1 ? COPPER : IRON);
        block(base, x, 3, 7, 13.5f, 86, 2.1f, GLASS);
        if (!p->lod) {
            block(base, x, 3, 7, 12, 84, 2.4f, photovoltaic);
        } else {
            for (int j = 0; j < 10; j++)
                block(base, x, 3 + (j - 4.5f) * 8.46f, 7, 12.9f, 7.9f, 2.4f,
                      j % 3 ? photovoltaic : p->industrial ? 0x283b55ffu : 0x365894ffu);
            block(base, x, 3, 7, .58f, 87, 2.8f, IRON);
        }
        block(base, x, 3, 7, 15, 2.6f, 4.4f, SHELL);
        if (i == 2)
            for (int k = -1; k <= 1; k += 2)
                block(base, x + sign * 6, 3 + k * 44, 7, 1.6f, 1.8f, 2.5f, MARKER);
    }
}

static void mast(const Port *p, Vec base, int sign) {
    float height = sign > 0 ? 41 : 28;
    Vec roof = along(base, (Vec){0, 1, 0}, height);
    block(base, 0, height * .5f, 7, 9, height, 13, IRON);
    block(roof, 0, -7, 7, 14, 8, 14, SHELL);
    block(roof, 0, -3, 7, 20, 3, 18, CARBON);
    block(roof, 0, 0, 7, 23, 4, 18, GLASS);
    block(roof, 0, 3, 7, 24, 2, 19, CERAMIC);
    block(roof, 0, 0, 7, 23.3f, 1.4f, 18.3f, p->light);
    block(roof, 3, 13, 7, 1.6f, 18, 1.6f, RIB);
    block(roof, 3, 22, 7, 2.6f, 2.8f, 2.6f, MARKER);
    if (p->lod > 0) {
        block(roof, -5, 8, 7, 2, 10, 2, IRON);
        block(roof, -5, 13, 7, 4, 2, 3, LAMP);
        for (int i = -3; i <= 3; i++)
            block(roof, i * 3, 0, 7, .7f, 4.2f, 18.7f, CARBON);
    }
}

static void berths(const Port *p, int sign) {
    Vec base = along(p->center, p->side, sign * 84);
    // Split spine: freight lifts in the lower strut and a pedestrian tube above.
    for (int i = 0; i < 4; i++) {
        Vec joint = along(p->center, p->side, sign * (56 + i * 7));
        block(joint, 0, -5, 0, 10, 6, 9, RIB);
        block(joint, 0, 4, 0, 10, 6, 9, i % 2 ? IRON : SHELL);
        if (p->lod)
            block(joint, 0, 4, 0, 7, 1.4f, 9.8f, LIGHT);
    }
    block(base, 0, -3, 2, 29, 36, 45, CARBON);
    block(base, 0, -4, 0, 32, 16, 49, IRON);
    block(base, 0, 9, 0, 30, 13, 54, SHELL);
    for (int end = -1; end <= 1; end += 2) {
        Vec dock = along(base, (Vec){0, 0, 1}, end * 27);
        block(dock, 0, -3, 0, 28, 18, 7, CERAMIC);
        block(dock, 0, -3, end * 3, 22, 14, 3, CARBON);
        block(dock, 0, -3, end * 4, 16, 9, 2, GLASS);
        block(dock, 0, -9, end * 8, 25, 2, 16, RIB);
        block(dock, 0, 3, end * 4, 20, 1.4f, 2, p->light);
        block(dock, 0, 10, 0, 24, 4, 3, GLASS);
        for (int k = -1; k <= 1; k += 2) {
            block(dock, k * 10, -7.6f, end * 9, 1, 1, 13, LAMP);
            block(dock, k * 11, -1, end * 4, 2, 10, 2, COPPER);
        }
        if (p->lod > 0) {
            for (int i = -3; i <= 3; i++)
                block(dock, i * 3, 10, end * 1.6f, 1.9f, 1.6f, .6f, (i + end) % 3 ? LIGHT : LAMP);
            for (int j = 0; j < 3; j++)
                block(dock, 0, -7.91f, end * (7 + j * 2.6f), 5, .28f, .52f, LAMP);
        }
    }
    // Segmented pressure housings and service windows on the outer flanks.
    for (int i = -2; i <= 2; i++) {
        float z = 10 * i;
        block(base, 0, 10, z, 32, 9, 9, i == 0 ? COPPER : CERAMIC);
        block(base, 0, -17, z, 24, 11, 9, i % 2 ? SHELL : IRON);
        block(base, 0, 11, z, 33, 3, 7, GLASS);
        if (p->lod > 0)
            block(base, 0, 11, z, 33.4f, 1.3f, 4.9f, i % 2 ? LIGHT : LAMP);
    }
    block(base, 0, -26, 1, 11, 14, 15, RIB);
    block(base, 0, -33, 1, 19, 7, 23, COPPER);
    block(base, 0, -37, 1, 14, 2, 17, SHELL);
    block(base, 0, -44, 1, 2, 13, 2, IRON);
    block(base, 0, -51, 1, 2.5f, 2.5f, 2.5f, MARKER);
    mast(p, base, sign);
    radiator(p, base, sign);
}

void habitat_draw(const App *a, Vec center, Color accent) {
    Vec axis = scaled(center, 1.f / length(center));
    Vec side = cross((Vec){0, 1, 0}, axis);
    side = scaled(side, 1.f / length(side));
    float distance = length(along(center, a->g.pos, -1));
    float radius = 46 * a->g.focal / fmaxf(1, distance);
    Port p = {center, side, cross(axis, side), axis, (accent & 0xffffff00u) | 0xfeu, radius >= 37,
              a->p.detailed == 2};
    if (p.industrial) {
        if (radius >= 72)
            p.lod = 2;
        pressure_vessel(&p);
        dock_braces(&p);
    } else {
        collar(&p);
    }
    berths(&p, -1);
    berths(&p, 1);
}
