#include "interior.h"
#include <math.h>

#define VOID_PLATE 0x0b1420ff
#define GRAPHITE 0x26374bff
#define STEEL 0x52677cff
#define CERAMIC 0xa7b5baff
#define OCHRE 0xc66728ff
#define AMBER 0xffaa42fe
#define LAMP 0xd3f8fffe

static float ease(float t) {
    t = SDL_clamp(t, 0, 1);
    return t * t * (3 - 2 * t);
}

// Split shutters retract into the upper and lower bulkheads. Even when
// secured the central observation slot stays open to the starfield.
static void gate(Mount m, int end, float open, Color accent) {
    float z = end * 58.f;
    Color lamp = open > .94f ? accent : AMBER;
    for (int s = -1; s <= 1; s += 2) {
        float y = s * (5.6f + open * 11);
        mount_box(m, 0, y + s * 6, z, 65, 12, 1.6f, GRAPHITE);
        mount_box(m, 0, y + s * .5f, z, 65, 1, 2.4f, STEEL);
        mount_box(m, 0, y + s * .23f, z, 14, .14f, 2.5f, lamp);
        mount_box(m, s * 33, 0, z, 4, 38, 5, GRAPHITE);
        mount_box(m, s * 31, 0, z, 1, 17, 5.4f, STEEL);
        mount_box(m, s * 30.35f, 0, z, .32f, 13, 5.6f, lamp);
        for (int i = -3; i <= 3; i++) {
            mount_box(m, i * 9, y + s * 6, z, 8.6f, 9, 2, STEEL);
            mount_box(m, i * 9, y + s * 3, z, 7.2f, 2.4f, 2.12f, VOID_PLATE);
            mount_box(m, i * 9, y + s * 3, z, 5.8f, .24f, 2.2f, lamp);
            mount_box(m, i * 9 + 4, y + s * 4, z, .8f, 7.9f, 2.65f, GRAPHITE);
        }
        for (int side = -1; side <= 1; side += 2)
            for (int i = 0; i < 9; i++)
                mount_box(m, side * (10 + 2 * i), y + s * .5f, z, 1, .85f, 2.5f, OCHRE);
    }
}

static void cradle(Mount m, int s, float z, float stroke, Color lamp) {
    float jaw = 29.8f - stroke;
    mount_box(m, s * 31, 0, z, 4, 20, 5, VOID_PLATE);
    mount_box(m, s * 30, 0, z, 3, 11, 3.5f, STEEL);
    for (int i = -1; i <= 1; i += 2) {
        mount_box(m, s * (jaw + stroke / 2), i * 2, z, stroke + 1, 1, 1.5f, CERAMIC);
        mount_box(m, s * 29, i * 2, z, 2.2f, 2, 2.4f, GRAPHITE);
        mount_box(m, s * jaw, i * 2, z, 1.8f, 2.6f, 3, OCHRE);
        mount_box(m, s * jaw, i * 2, z, .55f, 1.7f, 3.1f, lamp);
        mount_box(m, s * 28.9f, i * 7, z, .45f, 2.5f, 5.1f, lamp);
    }
    mount_box(m, s * (jaw - .8f), 0, z, 1, 5.9f, 2.4f, VOID_PLATE);
}

// The maintenance deck sits above the clamp housings. Dimensions in metres,
// with the railing 1.1 m above the grating. Keep the central flight path clear.
static void gallery(Mount m, int s, float z, int bay, bool near_detail) {
    Color warm = 0xffd49bfe, cold = 0x88d5eafe;
    bool watch = (bay + (s > 0)) % 3 == 1;
    mount_box(m, s * 30.2f, 5.35f, z, 4.8f, .4f, 12, 0x182534ff);
    mount_box(m, s * 27.82f, 5.53f, z, .14f, .3f, 12, OCHRE);
    mount_box(m, s * 27.92f, 6.65f, z, .1f, .1f, 12, CERAMIC);
    mount_box(m, s * 30.4f, 7.45f, z, 2.6f, 3.8f, 10, 0x354658ff);
    if (watch) {
        // Recessed control booth, with lit return windows visible on approach.
        mount_box(m, s * 29.4f, 7.6f, z, 1.8f, 1.55f, 10.2f, VOID_PLATE);
        mount_box(m, s * 29.4f, 7.65f, z, 1.88f, .97f, 10.26f, warm);
        for (int i = -4; i <= 4; i += 2)
            mount_box(m, s * 28.36f, 7.6f, z + i, .3f, 1.65f, .21f, GRAPHITE);
        mount_box(m, s * 29.3f, 8.58f, z, 2.73f, .42f, 10.65f, STEEL);
    } else {
        mount_box(m, s * 29.05f, 7, z, .26f, 2.9f, 2.6f, VOID_PLATE);
        mount_box(m, s * 28.88f, 6.73f, z, .18f, 2.36f, 2.05f, STEEL);
        mount_box(m, s * 28.75f, 8.1f, z, .38f, .16f, 2.1f, cold);
    }
    // A dark underside, projecting safety lights and a continuous pipe rack.
    mount_box(m, s * 28.34f, 5.09f, z, .64f, .16f, 5, watch ? warm : cold);
    mount_box(m, s * 29.85f, -6.6f, z, 1.15f, 2.9f, 12, VOID_PLATE);
    for (int i = 0; i < 2; ++i)
        mount_box(m, s * 29.15f, -6.05f - i, z, .46f, .52f, 12, i ? STEEL : 0xa46742ff);
    mount_box(m, s * 29.35f, -6.6f, z, 1.4f, 2.64f, .66f, GRAPHITE);
    if (!near_detail)
        return;
    mount_box(m, s * 27.92f, 6.11f, z, .08f, .07f, 12, STEEL);
    for (int i = -5; i <= 5; i += 2)
        mount_box(m, s * 27.92f, 6.1f, z + i, .1f, 1.1f, .1f, CERAMIC);
    for (int end = -1; end <= 1; end += 2) {
        mount_box(m, s * 28.65f, 4.96f, z + end * 5, 1.6f, .55f, .5f, GRAPHITE);
        mount_box(m, s * 27.81f, 5.1f, z + end * 5, .24f, .23f, .57f, AMBER);
        if (!watch)
            for (int i = 0; i < 4; i++)
                mount_box(m, s * 29, 6.6f + .31f * i, z + end * 3.2f, .35f, .18f, 2.5f, VOID_PLATE);
    }
}

// Alternating overhead crane rails and inset inspection lights. Near details
// scale with axial separation, not global distance to the centre of the port.
static void roof(Mount m, float z, int bay, bool near_detail) {
    for (int s = -1; s <= 1; s += 2) {
        mount_box(m, s * 9, 15.52f, z, 1.3f, 2.1f, 12, GRAPHITE);
        mount_box(m, s * 9, 14.42f, z, 1.82f, .28f, 12, STEEL);
        mount_box(m, s * 9, 14.21f, z, .52f, .16f, 12, VOID_PLATE);
        mount_box(m, s * 22, 15.73f, z, 4.7f, 1.66f, 11.5f, 0x304154ff);
        if (bay % 2) {
            mount_box(m, s * 21.8f, 14.44f, z, 4, 1.18f, 3.9f, VOID_PLATE);
            mount_box(m, s * 21.8f, 13.85f, z, 3.55f, .49f, 3, 0x94b5caff);
            mount_box(m, s * 21.8f, 13.63f, z, 3, .28f, 2.65f, LAMP);
        } else {
            mount_box(m, s * 9, 14.08f, z, 2.9f, 1.76f, 3.46f, 0x975224ff);
            mount_box(m, s * 9, 13.6f, z, 3.23f, .86f, 3.83f, GRAPHITE);
            mount_box(m, s * 9, 13.65f, z, 1.33f, .19f, 3.9f, AMBER);
        }
        if (near_detail)
            for (int i = -4; i <= 4; i += 2) {
                mount_box(m, s * 4.6f, 16.35f, z + i, 7.8f, .45f, .45f, GRAPHITE);
                mount_box(m, s * 14, 16.22f, z + i, 5.33f, .76f, .36f, STEEL);
            }
    }
}

static void segment(Mount m, float z, int direction, Color light, bool detail) {
    mount_box(m, 0, -17, z, 66, 1, 12, GRAPHITE);
    mount_box(m, 0, 17, z, 66, 1, 12, VOID_PLATE);
    mount_box(m, 0, 16, z, 64, 1.6f, 1.5f, STEEL);
    mount_box(m, 0, 15, z, 12, .5f, 2, GRAPHITE);
    mount_box(m, 0, 14.7f, z, 8, .14f, .54f, light);
    for (int s = -1; s <= 1; s += 2) {
        mount_box(m, 33 * s, 0, z, 1, 34, 12, GRAPHITE);
        mount_box(m, 32 * s, 0, z, 2, 32, 1.5f, STEEL);
        mount_box(m, 31 * s, 0, z, .6f, 9, 1.65f, light);
        mount_box(m, s * 18, 15.3f, z, 4, 2, 12, GRAPHITE);
        mount_box(m, s * 17, 14.2f, z, .55f, .24f, 8.7f, LAMP);
        mount_box(m, s * 14, -16.35f, z, 3, .4f, 12, VOID_PLATE);
        mount_box(m, s * 13, -16, z, .3f, .5f, 11.9f, OCHRE);
        mount_box(m, s * 14.5f, -16, z, .82f, .52f, 4, light);
        float tip = z + direction * 2;
        room_hull_face(mounted(m, 0, -16.4f, tip), mounted(m, s * 5, -16.4f, z - direction),
                       mounted(m, s * 5, -16.4f, z - direction * 2),
                       mounted(m, 0, -16.4f, tip - direction), light);
        for (int h = -1; h <= 1; h += 2) {
            Mount r = m;
            r.center = mounted(m, s * 29, h * 13, z);
            Mount basis = m;
            basis.center = (Vec){0};
            r.right = mounted(basis, .7071f, -.7071f * s * h, 0);
            r.up = mounted(basis, .7071f * s * h, .7071f, 0);
            mount_box(r, 0, 0, 0, 10, 1, 12, STEEL);
            mount_box(r, 0, -h, 0, 11, 1.6f, 2, GRAPHITE);
            mount_box(r, 0, -h * 1.9f, 0, 6.5f, .35f, .62f, light);
            if (!detail)
                continue;
            mount_box(r, 0, -h * .55f, 5, 8, .2f, .56f, VOID_PLATE);
            mount_box(m, s * 32, h * 6, z + 2.9f, 1.4f, 6, 3.6f, STEEL);
            mount_box(m, s * 31, h * 6, z + 2.9f, .65f, 3.8f, 2, GRAPHITE);
            mount_box(m, s * 31, h * 7, z + 2.9f, .9f, .4f, 2.1f, AMBER);
            for (int i = 0; i < 4; i++)
                mount_box(r, 0, -h * .6f, -2 - i, 4.7f, .4f, .63f, VOID_PLATE);
        }
    }
}

void corridor_draw(const App *a) {
    const marketState *state = &a->market;
    bool departing = state->outbound > 0 || state->moored;
    Vec c = berth_center(a), p = a->g.pos;
    Mount m = basis_at(c, atan2f(c.x, c.z), atan2f(c.y, hypotf(c.x, c.z)), 0);
    float x = c.x - p.x, y = c.y - p.y, z = c.z - p.z;
    float distance = sqrtf(x * x + y * y + z * z);
    if (!departing && state->clamp_time <= 0) {
        float along = x * m.forward.x + y * m.forward.y + z * m.forward.z;
        if (!state->approach || distance > (a->p.detailed == 2 ? 740 : 300) || along < .92f * distance)
            return;
    }
    static const Color lamps[] = {0x44dffafe, 0xffb963fe, 0xbf87fffe};
    Color accent = lamps[a->mission];
    int direction = departing ? -1 : 1;
    float lock = departing ? 1 - ease(state->outbound * 2.8f) : ease((state->clamp_time - 1) / .65f);
    float open = departing ? ease(state->outbound) : ease((172 - distance) / 76) * (1 - lock);
    room_begin_space(a);
    if (a->p.detailed == 2)
        room_dock(m);
    for (int i = 0; i < 10; i++) {
        float local = i * 12 - 54;
        bool pulse = cosf(local * .16f - direction * a->time * 5) > .72f;
        segment(m, local, direction, pulse ? LAMP : accent, a->p.structures && distance < 180);
        if (a->p.detailed == 2 && a->p.structures && distance < 300) {
            bool near_detail = fabsf(local + x * m.forward.x + y * m.forward.y + z * m.forward.z) < 95;
            roof(m, local, i, near_detail);
            for (int s = -1; s <= 1; s += 2)
                gallery(m, s, local, i, near_detail);
        }
    }
    gate(m, -1, open, accent);
    gate(m, 1, 0, accent);
    float stroke = lock * fmaxf(0, 28.5f - hull_beam(a->g.model) * .5f);
    for (int s = -1; s <= 1; s += 2) {
        cradle(m, s, -21, stroke, lock > .97f ? accent : AMBER);
        cradle(m, s, 21, stroke, lock > .97f ? accent : AMBER);
    }
    room_end();
}
