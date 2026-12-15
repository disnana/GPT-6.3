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

static void radiator(const Port *p, Vec base, int sign) {
    // Three deployed double-sided radiator blades per outrigger. Under
    // minification collapse the panel grid into an uninterrupted blue strip.
    const Color photovoltaic = 0x254680ffu;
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
                      j % 3 ? photovoltaic : 0x365894ffu);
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
    Port p = {center, side, cross(axis, side), axis, (accent & 0xffffff00u) | 0xfeu, radius >= 37};
    collar(&p);
    berths(&p, -1);
    berths(&p, 1);
}
