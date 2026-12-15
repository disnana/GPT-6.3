#include "interior.h"
#include <math.h>
#define BLACK 0x0c1420ff
#define RUBBER 0x17212bff
#define CASE 0x2e4152ff
#define ALLOY 0x526979ff
#define TRIM 0x8a9ba3ff
#define ICE 0x58effffe
#define GOLD 0xffb051fe

static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec add(Vec a, Vec b, float f) { return (Vec){a.x + b.x * f, a.y + b.y * f, a.z + b.z * f}; }
Mount basis_at(Vec center, float yaw, float pitch, float roll) {
    float c = cosf(yaw), s = sinf(yaw), p = cosf(pitch), q = sinf(pitch), r = cosf(roll), k = sinf(roll);
    Vec x = {c, 0, -s}, y = {-s * q, p, -c * q}, z = {s * p, q, c * p};
    return (Mount){center, add(add((Vec){0}, x, r), y, k), add(add((Vec){0}, y, r), x, -k), z, 0, 0};
}
Vec mounted(Mount m, float x, float y, float z) {
    return add(add(add(m.center, m.right, x), m.up, y), m.forward, z);
}
// One coordinate frame for the bezel, glass, switches, labels and pick ray.
Mount instrument(int bay) {
    int side = bay < 2 ? -1 : 1;
    Mount m;
    if (bay == 2) {
        m = basis_at((Vec){0, 1.304f, 3.938f}, 0, -.29f, 0);
        m.width = .442f;
        m.height = .179f;
    } else if (bay == 1 || bay == 3) {
        m = basis_at((Vec){side * .467f, 1.229f, 3.813f}, side * .475f, -.41f, -side * .076f);
        m.width = .364f;
        m.height = .154f;
    } else {
        m = basis_at((Vec){side * .764f, 1.097f, 3.403f}, side * 1.072f, -.58f, -side * .055f);
        m.width = .324f;
        m.height = .151f;
    }
    return m;
}
static float key_x(Mount m, int n) { return (n - 1.5f) * m.width * .25f; }
static float key_y(Mount m) { return -.5f * m.height - .061f; }
Vec helm_target(int id) {
    Mount m = instrument(id < 20 ? id / 4 : id - 20);
    Vec p = id < 20 ? mounted(m, key_x(m, id % 4), key_y(m), -.017f) : m.center;
    return add(p, (Vec){0, 1.62f, 3}, -1);
}
int rack_pick(Vec d) {
    int result = -1;
    float best = 100;
    for (int i = 0; i < 5; i++) {
        Mount m = instrument(i);
        Vec eye = add((Vec){0, 1.62f, 3}, m.center, -1);
        float den = dot(d, m.forward);
        if (den <= .001f)
            continue;
        for (int k = 0; k < 2; k++) {
            float t = -(dot(eye, m.forward) + (k ? .017f : 0)) / den;
            if (t <= 0 || t >= best)
                continue;
            Vec p = add(eye, d, t);
            float x = dot(p, m.right), y = dot(p, m.up);
            if (!k && fabsf(x) <= m.width * .5f && fabsf(y) <= m.height * .5f) {
                best = t;
                result = 20 + i;
            } else if (k && fabsf(y - key_y(m)) < .031f) {
                for (int j = 0; j < 4; j++)
                    if (fabsf(x - key_x(m, j)) < .115f * m.width) {
                        best = t;
                        result = i * 4 + j;
                    }
            }
        }
    }
    return result;
}
static void rocker(const App *a, Mount m, int id, bool hot, Color light) {
    float x = key_x(m, id % 4), y = key_y(m), w = .21f * m.width;
    bool live = !a->walk.docked, lit = live && helm_lit(a, id);
    float travel = live ? helm_press(a, id) : 0, z = -.017f + .009f * travel;
    mount_box(m, x, y, .002f, w + .005f, .062f, .013f, hot ? GOLD : BLACK);
    mount_box(m, x, y, z + .012f, w - .005f, .049f, .023f, hot ? ALLOY : CASE);
    mount_box(m, x, y + .014f, z - .001f, w * .7f, .006f, .002f, hot ? GOLD : lit ? light : BLACK);
    for (int j = 0; j < 3; j++)
        mount_box(m, x, y - .003f - j * .007f, z - .001f, w * .58f, .002f, .003f, j ? RUBBER : TRIM);
}
void rack_draw(const App *a) {
    int hover = helm_focus(a);
    // Recessed footwell and two wraparound side rails.
    room_box(0, .56f, 4.438f, 2.25f, 1.1f, .98f, RUBBER);
    room_box(0, .41f, 3.803f, .85f, .82f, .16f, BLACK);
    angled_box((Vec){0, .897f, 3.792f}, (Vec){.39f, .30f, .16f}, 0, -.42f, 0, CASE);
    Mount tunnel = basis_at((Vec){0, .897f, 3.792f}, 0, -.42f, 0);
    mount_box(tunnel, 0, 0, -.082f, .343f, .25f, .014f, RUBBER);
    for (int s = -1; s <= 1; s += 2) {
        mount_box(tunnel, .082f * s, .08f, -.096f, .144f, .05f, .012f, BLACK);
        for (int j = 0; j < 6; j++)
            mount_box(tunnel, s * (.031f + j * .021f), .08f, -.103f, .013f, .024f, .003f,
                      a->g.energy > j * 16 + 3 ? (s > 0 ? ICE : GOLD) : CASE);
        for (int j = 0; j < 7; j++)
            mount_box(tunnel, .082f * s, .029f - j * .019f, -.094f, .14f, .009f, .011f, ALLOY);
        room_box(.244f * s, .39f, 3.36f, .19f, .64f, .255f, RUBBER);
        room_box(.244f * s, .63f, 3.36f, .204f, .117f, .271f, CASE);
    }
    for (int s = -1; s <= 1; s += 2) {
        room_box(.56f * s, .33f, 3.585f, .84f, .66f, 1.12f, CASE);
        angled_box((Vec){.67f * s, .79f, 3.66f}, (Vec){.32f, .44f, .9f}, -.43f * s, 0, 0, RUBBER);
        angled_box((Vec){.88f * s, .92f, 3.545f}, (Vec){.17f, .64f, 1.06f}, -.2f * s, 0, 0, CASE);
        angled_box((Vec){.89f * s, 1.25f, 3.55f}, (Vec){.11f, .03f, 1.06f}, -.2f * s, 0, 0, BLACK);
        angled_box((Vec){.93f * s, 1.27f, 3.55f}, (Vec){.008f, .01f, .92f}, -.2f * s, 0, 0, ICE);
        // Sloping shoulders carry the coaming into the nose.
        angled_box((Vec){.46f * s, .89f, 4.45f}, (Vec){.87f, .32f, .77f}, 0, -.22f, 0, RUBBER);
        Mount pedal = basis_at((Vec){.13f * s, .52f, 3.59f}, 0, -.39f, 0);
        mount_box(pedal, 0, 0, 0, .17f, .28f, .05f, ALLOY);
        for (int n = 0; n < 8; n++)
            mount_box(pedal, 0, -.11f + .031f * n, -.027f, .144f, .012f, .009f, RUBBER);
    }
    for (int i = 0; i < 5; i++) {
        Mount m = instrument(i);
        float w = m.width, h = m.height, lip = h * .5f + .027f;
        Color light = i == 3 || i == 0 ? GOLD : ICE;
        mount_box(m, 0, -.05f, .137f, w + .071f, h + .181f, .223f, BLACK);
        mount_box(m, 0, -.04f, .038f, w + .058f, h + .136f, .067f, CASE);
        mount_box(m, 0, 0, .009f, w + .018f, h + .018f, .015f, BLACK);
        mount_box(m, 0, lip, -.017f, w + .066f, .023f, .095f, RUBBER);
        mount_box(m, 0, lip - .011f, -.055f, w * .78f, .004f, .004f, hover == 20 + i ? GOLD : light);
        for (int s = -1; s <= 1; s += 2) {
            float edge = s * (w * .5f + .019f);
            mount_box(m, edge, 0, -.015f, .017f, h + .037f, .042f, RUBBER);
            mount_box(m, edge, 0, -.037f, .004f, h * .73f, .003f, ALLOY);
            for (int n = -1; n <= 1; n += 2)
                mount_box(m, edge, n * h * .445f, -.038f, .008f, .008f, .004f, TRIM);
            for (int n = 0; n < 6; n++)
                mount_box(m, s * (w * .25f + .014f * n), lip + .013f, -.01f, .007f, .004f, .058f, BLACK);
        }
        for (int j = 0; j < 4; j++)
            rocker(a, m, i * 4 + j, hover == i * 4 + j, light);
    }
}
