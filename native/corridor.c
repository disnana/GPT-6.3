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
        if (!state->approach || distance > 300 || along < .92f * distance)
            return;
    }
    static const Color lamps[] = {0x44dffafe, 0xffb963fe, 0xbf87fffe};
    Color accent = lamps[a->mission];
    int direction = departing ? -1 : 1;
    float lock = departing ? 1 - ease(state->outbound * 2.8f) : ease((state->clamp_time - 1) / .65f);
    float open = departing ? ease(state->outbound) : ease((172 - distance) / 76) * (1 - lock);
    room_begin_space(a);
    for (int i = 0; i < 10; i++) {
        float local = i * 12 - 54;
        bool pulse = cosf(local * .16f - direction * a->time * 5) > .72f;
        segment(m, local, direction, pulse ? LAMP : accent, a->p.structures && distance < 180);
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
