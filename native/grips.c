#include "interior.h"
#include <math.h>

#define RUBBER 0x0d1620ffu
#define LEATHER 0x243342ffu
#define GRAPHITE 0x364959ffu
#define TITANIUM 0x889da8ffu
#define CERAMIC 0xd3dcd9ffu
#define OCHRE 0xeb872affu
#define VERMILION 0xc64132ffu
#define ICE 0x4ef4fffeu
#define JADE 0x76ffc4feu
#define AMBER 0xffb454feu
#define RED 0xff5a3dfeu

// Millimetres relative to the pilot. All moving parts share a gimbal so
// the painted stripes and thumb keys track the same arc as the grip.
static void part(const Mount *g, float x, float y, float z, float w, float h, float d, Color color) {
    mount_box(*g, x * .001f, y * .001f, z * .001f, w * .001f, h * .001f, d * .001f, color);
}

static void pedestal(float x, float z) {
    room_box(x, .766f, z, .140f, .172f, .194f, GRAPHITE);
    room_box(x, .857f, z, .164f, .010f, .224f, TITANIUM);
    room_box(x, .890f, z, .170f, .056f, .238f, LEATHER);
    room_box(x, .924f, z, .178f, .012f, .250f, GRAPHITE);
    room_box(x, .933f, z, .164f, .006f, .236f, RUBBER);
    for (int side = -1; side <= 1; side += 2) {
        room_box(x + side * .077f, .940f, z, .009f, .008f, .230f, TITANIUM);
        for (int end = -1; end <= 1; end += 2)
            room_box(x + side * .077f, .945f, z + end * .104f, .005f, .002f, .006f, RUBBER);
    }
}

// The same local frames drive both geometry and pointer intersections.
// Positive pitch pulls the stick toward the seat, positive roll in this
// basis leans local up to the left, so right steering uses negative roll.
static Mount cyclic_axis(Vec axis) {
    return basis_at((Vec){.245f, .968f, 3.35f}, 0, .225f * axis.y - .035f, -.155f * axis.x);
}
static Mount throttle_axis(Vec axis, int side) {
    return basis_at((Vec){-.250f + side * .031f, .940f, 3.36f}, 0, -axis.z * .448f, 0);
}
static Mount pedal_axis(float press, int side) {
    return basis_at((Vec){.087f * side, .52f, 3.565f + .044f * press}, 0, -.39f - .135f * press, 0);
}

static void cyclic(const App *a, Vec axis, bool live) {
    pedestal(.245f, 3.35f);
    // Concertina boot narrows to a floating collar over the ball joint.
    for (int i = 0; i < 5; i++) {
        float x = .245f + axis.x * .001f * i, z = 3.35f - axis.y * .0015f * i;
        room_box(x, .942f + .012f * i, z, .131f - .014f * i, .012f, .152f - .015f * i,
                 i % 2 ? RUBBER : LEATHER);
    }
    float shot = live ? SDL_clamp(a->g.shot, 0.f, 1.f) : 0;
    Mount joint = cyclic_axis(axis);
    const Mount *g = &joint;
    part(g, 0, 36, 0, 44, 56, 48, TITANIUM);
    part(g, 0, 61, 0, 56, 12, 62, RUBBER);
    part(g, 0, 73, 0, 74, 12, 84, GRAPHITE);
    part(g, 0, 81, 0, 66, 4, 78, live ? ICE : TITANIUM);
    // Palm swell and front finger ridges.
    part(g, 0, 128, 0, 56, 91, 58, LEATHER);
    part(g, 0, 132, -31, 42, 82, 8, RUBBER);
    for (int i = 0; i < 6; i++) {
        part(g, 0, 100 + i * 11, -36, 38, 4, 3, GRAPHITE);
        for (int s = -1; s <= 1; s += 2)
            part(g, s * 29, 100 + i * 11, 0, 3, 4, 53, GRAPHITE);
    }
    for (int i = 0; i < 3; i++)
        part(g, 0, 94 + i * 21, 32, 48, 13, 10, RUBBER);
    // Trigger linkage and raised shroud.
    part(g, 0, 163, 40, 31, 28, 17, RUBBER);
    part(g, 0, 163 + shot * 4, 50 - shot * 6, 20, 31, 11, VERMILION);
    part(g, 0, 180, 4, 76, 18, 88, GRAPHITE);
    part(g, 0, 208, 1, 85, 39, 81, LEATHER);
    part(g, 0, 230, 1, 77, 5, 74, TITANIUM);
    part(g, 0, 235, 1, 72, 5, 68, RUBBER);
    // Rear annunciator shows heat, firing pulses and flight assistance.
    for (int i = 0; i < 5; i++)
        part(g, -28 + i * 14, 216, -41, 10, 5, 4,
             !live                ? GRAPHITE
             : shot > .3f         ? AMBER
             : a->g.heat >= 80    ? RED
             : a->g.heat > 20 * i ? ICE
                                  : GRAPHITE);
    part(g, -18, 199, -42, 29, 14, 6, RUBBER);
    part(g, -18, 199, -46, 22, 7, 3, live && a->g.assist ? JADE : TITANIUM);
    part(g, 21, 199, -43, 19, 12, 8, OCHRE);
    // Four-way hat, guarded red push cap and ceramic thumb wheel.
    part(g, -15, 241, -10, 30, 7, 30, GRAPHITE);
    part(g, -15, 247, -10, 25, 5, 9, CERAMIC);
    part(g, -15, 248, -10, 9, 7, 25, TITANIUM);
    part(g, 19, 240, -11, 25, 5, 27, GRAPHITE);
    part(g, 19, 247 - shot * 3, -11, 17, 10, 18, VERMILION);
    for (int i = -1; i <= 1; i += 2)
        part(g, 19 + i * 12, 248, -11, 4, 12, 25, TITANIUM);
    part(g, -1, 241, 19, 46, 7, 14, GRAPHITE);
    for (int i = -2; i <= 2; i++)
        part(g, i * 8, 246, 19, 4, 4, 14, CERAMIC);
}

static void throttle(const App *a, Vec axis, bool live) {
    pedestal(-.25f, 3.36f);
    // Fixed gate and detents with a bidirectional position tape.
    for (int i = -5; i <= 5; i++) {
        bool active = live && fabsf(i - axis.z * 5) <= .5f;
        room_box(-.312f, .938f, 3.36f + i * .019f, i % 5 ? .012f : .018f, .004f, .005f,
                 active ? (i < 0 ? AMBER : ICE) : TITANIUM);
    }
    for (int s = -1; s <= 1; s += 2) {
        float x = -250 + s * 31;
        room_box(x * .001f, .943f, 3.36f, .039f, .014f, .207f, GRAPHITE);
        room_box(x * .001f, .951f, 3.36f, .025f, .002f, .190f, RUBBER);
        Mount joint = throttle_axis(axis, s);
        const Mount *g = &joint;
        part(g, 0, 82, 0, 18, 164, 36, TITANIUM);
        part(g, 0, 86, -19, 10, 122, 4, LEATHER);
        part(g, 0, 159, 0, 37, 27, 54, RUBBER);
        part(g, 0, 173, 0, 48, 9, 76, OCHRE);
        part(g, 0, 196, 0, 58, 39, 96, LEATHER);
        part(g, 0, 222, 0, 54, 13, 85, GRAPHITE);
        part(g, 0, 230, 0, 52, 4, 73, RUBBER);
        // Serrated caps, thrust ticks and boost reservoir.
        for (int i = 0; i < 5; i++) {
            part(g, 0, 234, -24 + i * 12, 47, 4, 5, TITANIUM);
            part(g, -18 + 9 * i, 204, -49, 6, 6, 3,
                 live && a->g.boost > 10 * (i + (s > 0 ? 5 : 0)) ? (a->g.boost < 35 ? AMBER : ICE)
                                                                 : GRAPHITE);
        }
        part(g, 0, 189, -49, 41, 6, 3, axis.z < 0 ? OCHRE : CERAMIC);
        part(g, s * 32, 199, 0, 7, 31, 62, RUBBER);
        part(g, s * 38, 199, -12, 6, 18, 22, s > 0 ? OCHRE : GRAPHITE);
        part(g, s * 38, 199, 15, 6, 18, 20, TITANIUM);
    }
}

static void pedals(float bank, bool live) {
    for (int side = -1; side <= 1; side += 2) {
        // Linked pedals: Q presses the left and brings the right one back.
        float press = -side * bank;
        Mount p = pedal_axis(press, side);
        room_box(p.center.x, .52f, 3.68f, .054f, .072f, 3.74f - p.center.z, GRAPHITE);
        part(&p, 0, 0, 0, 126, 253, 38, TITANIUM);
        part(&p, 0, 0, -19, 117, 245, 6, GRAPHITE);
        part(&p, 0, -119, -30, 121, 13, 28, LEATHER);
        for (int n = 0; n < 7; ++n)
            part(&p, 0, -88 + 29 * n, -25, 105, 15, 8, RUBBER);
        part(&p, 0, 111, -24, 92, 8, 5, live && press > .08f ? ICE : LEATHER);
    }
}

static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Slab intersection in the moving handle frame. helm_ray is not normalized.
static float hit(Mount m, Vec d, Vec offset, Vec half) {
    Vec c = mounted(m, offset.x, offset.y, offset.z);
    c.y -= 1.62f;
    c.z -= 3;
    Vec axes[] = {m.right, m.up, m.forward};
    float h[] = {half.x, half.y, half.z};
    float begin = 0, end = INFINITY;
    for (int i = 0; i < 3; ++i) {
        float center = dot(c, axes[i]), v = dot(d, axes[i]);
        if (fabsf(v) < 1e-6f) {
            if (fabsf(center) > h[i])
                return INFINITY;
            continue;
        }
        float a = (center - h[i]) / v, b = (center + h[i]) / v;
        begin = fmaxf(begin, fminf(a, b));
        end = fminf(end, fmaxf(a, b));
        if (end < begin)
            return INFINITY;
    }
    return begin;
}

int grip_pick(const App *a, Vec d) {
    if (a->walk.active || a->walk.docked)
        return 0;
    Vec axis = a->stick;
    Mount stick = cyclic_axis(axis);
    float best = fminf(hit(stick, d, (Vec){0, .127f, 0}, (Vec){.032f, .056f, .039f}),
                       hit(stick, d, (Vec){0, .212f, 0}, (Vec){.043f, .042f, .05f}));
    int id = best < INFINITY ? 2 : 0;
    for (int s = -1; s <= 1; s += 2) {
        Mount lever = throttle_axis(axis, s);
        float t = fminf(hit(lever, d, (Vec){0, .197f, 0}, (Vec){.033f, .041f, .051f}),
                        hit(lever, d, (Vec){0, .089f, 0}, (Vec){.012f, .074f, .022f}));
        if (t < best) {
            best = t;
            id = 1;
        }
        Mount p = pedal_axis(-s * a->pedals, s);
        t = hit(p, d, (Vec){0, 0, -.006f}, (Vec){.063f, .127f, .026f});
        if (t < best) {
            best = t;
            id = s < 0 ? 3 : 4;
        }
    }
    return id;
}

void grips_draw(const App *a) {
    bool live = !a->walk.docked;
    Vec axis = live ? a->stick : (Vec){0};
    cyclic(a, axis, live);
    throttle(a, axis, live);
    pedals(live ? a->pedals : 0, live);
}

static Vec seat_ray(Vec p) { return (Vec){p.x, p.y - 1.62f, p.z - 3}; }
int grip_test(void) {
    App a = {0};
    for (int i = -4; i <= 4; ++i)
        for (int j = -4; j <= 4; ++j) {
            a.stick = (Vec){i * .25f, j * .25f, j * .25f};
            a.pedals = i * .25f;
            Mount stick = cyclic_axis(a.stick);
            if (grip_pick(&a, seat_ray(mounted(stick, 0, .237f, 0))) != 2 ||
                grip_pick(&a, seat_ray(mounted(stick, 0, .115f, -.03f))) != 2)
                return 1;
            for (int side = -1; side <= 1; side += 2) {
                Mount lever = throttle_axis(a.stick, side);
                Mount pedal = pedal_axis(-side * a.pedals, side);
                if (grip_pick(&a, seat_ray(mounted(lever, 0, .215f, 0))) != 1 ||
                    grip_pick(&a, seat_ray(pedal.center)) != (side < 0 ? 3 : 4))
                    return 1;
            }
            if (grip_pick(&a, (Vec){0, 0, 1}) || grip_pick(&a, (Vec){0, -1.1f, .565f}) ||
                grip_pick(&a, (Vec){0, 0, 0}) || grip_pick(&a, (Vec){0, 0, -1}))
                return 1;
            for (int n = 0; n < 25; ++n)
                if (grip_pick(&a, helm_target(n)))
                    return 1;
        }
    return 0;
}
