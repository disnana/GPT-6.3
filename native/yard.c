#include "interior.h"
#include <math.h>
#include <stdio.h>
#define L(j, e) (english ? (e) : (j))
#define STEEL 0x52657bff
#define WALL 0x243447ff
#define VOID 0x101e32ff
#define TRIM 0x93a4b7ff
#define LAMP 0xacdbfffe
#define ICE 0x55d5ebfe
#define GOLD 0xffae49fe
#define INK 0x031225ec

static bool at_lift(const Walk *w) { return w->station && !w->yard && w->x > 2.6f && w->z >= 7.2f && w->z < 10.6f; }
void yard_gate(const App *a) {
    (void)a;
    room_box(7.8f, 1.9f, 9.05f, .38f, 3.8f, 3.2f, VOID);
    for (int i = -1; i <= 1; i += 2) {
        room_box(7.55f, 1.61f, 9.05f + i * .67f, .15f, 3.21f, 1.26f, STEEL);
        room_box(7.43f, 1.61f, 9.05f + i * 1.32f, .12f, 3.22f, .07f, GOLD);
        room_box(7.45f, 1.77f, 9.05f + i * .63f, .09f, .41f, 1.1f, VOID);
    }
    room_sign(7.38f, 3.45f, 9, L("H   整備ドック", "H   DRY DOCK"), GOLD);
    for (int i = 0; i < 5; i++)
        room_box(3.4f + i * .79f, .009f, 9, .41f, .015f, .13f, GOLD);
}
void yard_hint(const App *a) {
    if (!at_lift(&a->walk))
        return;
    box(590, 721, 420, 53, INK);
    text(617, 735, 19, GOLD,
         L("H    整備ドックへ   /   自機を見学", "H    Dry dock   /   Inspect your ship"));
}
static float half_x(int model) { return hull_beam(model) * .5f + 2; }
static float half_z(int model) { return hull_length(model) * .65f + 2; }
static int displayed_model(const App *a) {
    return a->page == HANGAR ? a->inspection_model : a->p.model;
}

static void enter_yard(App *a) {
    int model = displayed_model(a);
    float x = half_x(model) + 5, z = half_z(model) + 6;
    a->walk = (Walk){.active = true, .station = true, .docked = true, .yard = true,
                     .x = -x, .z = -z, .yaw = atan2f(x, z), .pitch = .018f};
    audio_event(SOUND_SEAL);
    a->notice_until = 0;
}

// A showroom visit must never replace the deployed hull or reset a paused walk.
void yard_inspect(App *a, int model) {
    if (!a->walk.yard)
        a->before_inspection = a->walk;
    a->inspection_model = model;
    a->refit_offer = false;
    enter_yard(a);
    a->walk.yard_time = 3;
}

bool yard_key(App *a, SDL_Keycode k) {
    Walk *w = &a->walk;
    if (!w->yard) {
        if (!at_lift(w) || k != SDLK_h)
            return false;
        enter_yard(a);
    } else if (a->page == HANGAR && (k == SDLK_LEFT || k == SDLK_RIGHT)) {
        yard_inspect(a, (a->inspection_model + (k == SDLK_LEFT ? 4 : 1)) % 5);
    } else if (k == SDLK_ESCAPE || k == SDLK_h) {
        if (a->page == HANGAR) {
            *w = a->before_inspection;
            audio_event(SOUND_RETRACT);
            return true;
        }
        *w = (Walk){.active = true, .station = true, .docked = true, .x = 5.9f, .z = 9, .yaw = -2.6f};
        audio_event(SOUND_SEAL);
    } else if (k == SDLK_SPACE && w->yard_time >= 3) {
        w->yard_time = -3;
        audio_event(SOUND_DEPLOY);
    }
    return true;
}

void yard_tick(App *a, float dx, float dy, float forward, float strafe, float dt) {
    Walk *w = &a->walk;
    float gain = (.0013f + .0003f * a->p.sensitivity) / (1 + w->zoom);
    w->yaw = remainderf(w->yaw + dx * gain, 6.2831853f);
    w->pitch = SDL_clamp(w->pitch - dy * gain, -1.48f, 1.48f);
    float x = half_x(displayed_model(a)) + .75f, z = half_z(displayed_model(a)) + .75f;
    float s = sinf(w->yaw), c = cosf(w->yaw);
    while (dt > 0) {
        float d = fminf(dt, 1.f / 60);
        float step = d * (w->sprint ? 9.5f : 4.9f) / fmaxf(1, hypotf(forward, strafe));
        float u = SDL_clamp(w->x + step * (forward * s + strafe * c), -x - 8, x + 8);
        float v = SDL_clamp(w->z + step * (forward * c - strafe * s), -z - 8, z + 8);
        if (fabsf(w->z) < z && fabsf(u) < x)
            u = copysignf(x, w->x);
        if (fabsf(u) < x && fabsf(v) < z)
            v = copysignf(z, w->z);
        w->stride += hypotf(u - w->x, v - w->z) / (w->sprint ? 2.2f : 1.6f);
        if (w->stride >= 1) {
            w->stride -= 1;
            audio_event(SOUND_DECK_L + w->left_foot);
            w->left_foot = !w->left_foot;
        }
        w->x = u;
        w->z = v;
        if (w->yard_time < 3 && w->yard_time + d >= 3)
            audio_event(SOUND_SEAL);
        w->yard_time = fminf(3, w->yard_time + d);
        dt -= d;
    }
}

// A guarded promenade surrounds the recessed maintenance bed. Dimensions
// are in metres; u follows the edge and d increases away from the ship.
typedef struct {
    float edge;
    int sign;
    bool transverse;
} DockFace;

#define GRATE 0x192636ff
#define PORCELAIN 0xc2c8caff
#define OCHRE 0xdb8937ff
#define COPPER 0xa85f3aff
#define GLASS 0x244c67ff
#define WARM 0xffda9cfe
static void dock_box(DockFace f, float u, float y, float d, float w, float h, float depth, Color c) {
    float p = f.sign * (f.edge + d);
    if (f.transverse)
        room_box(u, y, p, w, h, depth, c);
    else
        room_box(p, y, u, depth, h, w, c);
}

static void catwalk(DockFace f, float length) {
    float deck = 2 * length + (f.transverse ? 22 : 0);
    dock_box(f, 0, -.27f, 5.5f, deck, .52f, 11, WALL);
    dock_box(f, 0, -.015f, 5.61f, deck, .03f, 10.76f, 0x44566aff);
    dock_box(f, 0, -5.28f, .12f, 2 * length, 10.5f, .27f, GRATE);
    // 104 cm handrail, knee rail and continuous kick plate.
    dock_box(f, 0, .084f, .1f, 2 * length + .2f, .168f, .115f, STEEL);
    dock_box(f, 0, .53f, .1f, 2 * length + .2f, .039f, .047f, TRIM);
    dock_box(f, 0, 1.009f, .1f, 2 * length + .2f, .065f, .074f, OCHRE);
    dock_box(f, 0, -.51f, -.029f, 2 * length, .27f, .14f, STEEL);
    dock_box(f, 0, .004f, .59f, 2 * length, .009f, .49f, GRATE);
    dock_box(f, 0, .004f, 1.f, 2 * length, .009f, .072f, OCHRE);
    dock_box(f, 0, .004f, 3.63f, deck, .009f, .062f, PORCELAIN);
    dock_box(f, 0, .004f, 6.88f, deck, .009f, .062f, PORCELAIN);
    int count = (int)ceilf(2 * length / 2.05f);
    float step = 2 * length / count;
    for (int i = 0; i < count; ++i) {
        float u = -length + i * step, mid = u + .5f * step;
        dock_box(f, u, .52f, .10f, .068f, 1.04f, .083f, STEEL);
        dock_box(f, u, .176f, .112f, .153f, .27f, .138f, WALL);
        dock_box(f, u, .981f, .107f, .135f, .115f, .096f, TRIM);
        dock_box(f, u, .009f, 4.88f, .024f, .012f, 9.22f, GRATE);
        dock_box(f, mid, .012f, .59f, step - .086f, .011f, .36f, WALL);
        dock_box(f, mid, .009f, 5.255f, .71f, .011f, .10f, TRIM);
        if (!(i % 3)) {
            dock_box(f, u, .22f, .19f, .094f, .048f, .027f, WARM);
            dock_box(f, mid, -.52f, -.106f, 1.23f, .083f, .046f, ICE);
            dock_box(f, mid, -2.14f, -.075f, .28f, 3.92f, .25f, STEEL);
            dock_box(f, mid, .012f, 2.27f, .06f, .01f, 1.84f, TRIM);
        }
    }
}

// Alternate single personnel hatches, pallet shutters and recessed tooling.
// The lower floor and the control gallery above share structural columns.
static void service_bay(DockFace f, float u, float pitch, int id) {
    bool door = id % 3 == 0, cargo = id % 3 == 1;
    float w = pitch - .57f;
    Color zone = door ? ICE : cargo ? GOLD : LAMP;
    dock_box(f, u, 1.72f, 10.55f, w, 3.44f, .24f, STEEL);
    dock_box(f, u, .19f, 10.34f, w, .38f, .26f, GRATE);
    dock_box(f, u, 1.22f, 10.38f, w, .12f, .16f, door ? 0x326e80ff : OCHRE);
    if (door) {
        float p = u - .63f;
        dock_box(f, p, 1.19f, 10.20f, 1.77f, 2.38f, .29f, VOID);
        for (int s = -1; s <= 1; s += 2) {
            float q = p + s * .34f;
            dock_box(f, q, 1.09f, 10.028f, .648f, 2.18f, .099f, TRIM);
            dock_box(f, q, 1.58f, 9.97f, .49f, .48f, .035f, GRATE);
            dock_box(f, q, 1.58f, 9.941f, .393f, .38f, .03f, GLASS);
            dock_box(f, q, 1.715f, 9.919f, .34f, .034f, .018f, LAMP);
            dock_box(f, p + s * .824f, 1.17f, 9.97f, .129f, 2.34f, .19f, PORCELAIN);
            dock_box(f, p + s * .671f, .77f, 9.94f, .043f, 1.42f, .09f, OCHRE);
        }
        dock_box(f, p, 2.29f, 9.97f, 1.57f, .183f, .19f, WALL);
        dock_box(f, p, 2.29f, 9.864f, .72f, .046f, .038f, ICE);
        dock_box(f, p + 1.19f, 1.17f, 10.23f, .28f, .45f, .26f, VOID);
        dock_box(f, p + 1.19f, 1.24f, 10.085f, .19f, .17f, .04f, zone);
        dock_box(f, p + 1.19f, 1.05f, 10.076f, .13f, .056f, .048f, TRIM);
    } else if (cargo) {
        dock_box(f, u, 1.47f, 10.12f, w - .46f, 2.94f, .36f, VOID);
        for (int j = 0; j < 8; j++)
            dock_box(f, u, .186f + j * .344f, 9.91f, w - .85f, .314f, .094f, j == 3 ? OCHRE : STEEL);
        for (int s = -1; s <= 1; s += 2)
            dock_box(f, u + s * (w * .5f - .34f), 1.41f, 9.87f, .18f, 2.82f, .25f, TRIM);
        dock_box(f, u, 2.88f, 9.825f, w - .44f, .3f, .39f, WALL);
    } else {
        // Coolant plant: alternating supply and return with retaining collars.
        dock_box(f, u, 1.62f, 10.27f, w - .55f, 2.86f, .25f, VOID);
        for (int j = 0; j < 4; j++) {
            float p = u - 1.81f + j * .47f;
            dock_box(f, p, 1.55f, 9.96f, .29f, 2.47f, .29f, j % 2 ? COPPER : STEEL);
            for (int s = -1; s <= 1; s += 2)
                dock_box(f, p, 1.55f + s * .8f, 9.96f, .35f, .15f, .36f, TRIM);
        }
        dock_box(f, u + 1.21f, 1.5f, 9.90f, 1.64f, 2.43f, .64f, STEEL);
        dock_box(f, u + 1.21f, 1.85f, 9.55f, 1.38f, .76f, .083f, WALL);
        for (int j = 0; j < 4; j++)
            dock_box(f, u + 1.21f, 1.60f + j * .16f, 9.481f, 1.21f, .048f, .067f, GRATE);
        dock_box(f, u + 1.21f, .87f, 9.53f, .39f, .068f, .14f, ICE);
    }

    dock_box(f, u, 3.26f, 9.63f, 1.82f, .18f, .46f, GRATE);
    dock_box(f, u, 3.18f, 9.53f, 1.46f, .055f, .34f, zone);
    // Inset observation booths with mullions and individual interior lights.
    dock_box(f, u, 5.24f, 10.53f, w, 3.42f, .34f, WALL);
    dock_box(f, u, 5.17f, 10.27f, w - .35f, 1.79f, .23f, VOID);
    int panes = cargo ? 2 : 4;
    float span = (w - .64f) / panes;
    for (int j = 0; j < panes; j++) {
        float q = u + (j - (panes - 1) * .5f) * span;
        dock_box(f, q, 5.19f, 10.135f, span - .09f, 1.45f, .055f,
                 cargo ? STEEL : ((j + id) % 3 ? GLASS : 0x456278ff));
        if (!cargo)
            dock_box(f, q, 5.72f, 10.084f, span - .27f, .064f, .063f, door ? WARM : LAMP);
    }
    dock_box(f, u, 4.26f, 10.08f, w - .23f, .23f, .56f, TRIM);
    dock_box(f, u, 6.35f, 10.14f, w - .21f, .28f, .65f, STEEL);
    dock_box(f, u, 8.78f, 10.22f, w, 2.28f, .64f, STEEL);
    dock_box(f, u, 8.81f, 9.85f, w - .42f, 1.73f, .16f, WALL);
    for (int j = 0; j < 3; j++)
        dock_box(f, u, 8.30f + .43f * j, 9.72f, w - .85f, .17f, .24f, j == 1 ? COPPER : TRIM);
    for (int s = -1; s <= 1; s += 2)
        dock_box(f, u + s * w * .33f, 8.77f, 9.55f, .16f, 1.69f, .23f, GRATE);
    // Diagonal braces in the clerestory space.
    float run = w - .29f;
    float angle = atan2f(4.61f, run) * (id % 2 ? 1 : -1);
    float depth = f.sign * (f.edge + 10.14f);
    if (f.transverse)
        angled_box((Vec){u, 12.37f, depth}, (Vec){hypotf(run, 4.61f), .28f, .33f}, 0, 0, angle, STEEL);
    else
        angled_box((Vec){depth, 12.37f, u}, (Vec){.33f, .28f, hypotf(run, 4.61f)}, 0, angle, 0, STEEL);
    dock_box(f, u, 15.69f, 10.34f, w, 1.53f, .49f, WALL);
    dock_box(f, u, 15.69f, 10.05f, w - .68f, .76f, .16f, GRATE);
}

static void dock_wall(DockFace f, float center, float length) {
    int bays = SDL_max(1, (int)roundf(length / 7.25f));
    float pitch = length / bays;
    dock_box(f, center, 8.45f, 10.99f, length, 17, .53f, VOID);
    dock_box(f, center, 3.51f, 9.88f, length, .34f, 1.77f, WALL);
    dock_box(f, center, 3.51f, 8.98f, length, .12f, .09f, TRIM);
    dock_box(f, center, 4.68f, 9.07f, length, .061f, .064f, TRIM);
    dock_box(f, center, 4.13f, 9.07f, length, .043f, .046f, STEEL);
    dock_box(f, center, 7.11f, 10.05f, length, .35f, 1.34f, GRATE);
    dock_box(f, center, 7.13f, 9.31f, length, .10f, .17f, TRIM);
    dock_box(f, center, 10.01f, 10.06f, length, .36f, 1.33f, WALL);
    for (int k = 0; k <= bays; k++) {
        float u = center - length * .5f + pitch * k;
        dock_box(f, u, 8.38f, 9.93f, .54f, 16.77f, 1.4f, WALL);
        dock_box(f, u, 8.38f, 9.25f, .29f, 16.77f, .19f, STEEL);
        dock_box(f, u, 1.2f, 9.23f, .61f, 2.4f, .48f, GRATE);
        dock_box(f, u, 1.51f, 8.954f, .47f, .13f, .076f, OCHRE);
        dock_box(f, u, 2.37f, 9.18f, .68f, .18f, .5f, STEEL);
        if (k == bays)
            break;
        service_bay(f, u + pitch * .5f, pitch, k + (f.sign > 0));
        for (int j = 0; j < 4; j++)
            dock_box(f, u + pitch * j * .25f, 4.16f, 9.07f, .056f, 1.04f, .067f, TRIM);
    }
}

static void facility(float x, float z, float t) {
    room_box(0, -10.75f, 0, 2 * x + 2, .5f, 2 * z + 2, VOID);
    room_box(0, 17.17f, 0, 2 * x + 22, .57f, 2 * z + 22, GRATE);
    dock_wall((DockFace){z, -1, true}, 0, 2 * x + 22);
    for (int side = -1; side <= 1; side += 2) {
        catwalk((DockFace){x, side, false}, z);
        catwalk((DockFace){z, side, true}, x);
        dock_wall((DockFace){x, side, false}, 0, 2 * z + 22);
        dock_wall((DockFace){z, 1, true}, side * (x + 5.72f), 10.56f);
        // Casting pit, conduit troughs and inspection bays.
        room_box(side * x * .42f, -8, 0, .8f, 5, 2 * z, WALL);
        room_box(side * x * .42f, -5.44f, 0, .14f, .12f, 2 * z, OCHRE);
        for (int k = -4; k <= 4; k++) {
            float q = k * z / 4.5f;
            for (int j = 0; j < 3; j++)
                room_box(side * (j + .5f) * x / 3, -10.34f, q, x / 3 - .18f, .32f, z / 4.5f - .15f, WALL);
            room_box(side * (x - .22f), -7.1f, q, .37f, 6.6f, .58f, STEEL);
            room_box(side * (x - .26f), -4.23f, q, .4f, .09f, 1.47f, WARM);
        }
        // Equal-width illuminated runway jambs; keep the central launch lane clear.
        room_box(side * (x + .22f), 7.4f, z + 10, .81f, 14.8f, 1.62f, STEEL);
        for (int k = 0; k < 7; k++) {
            room_box(side * (x + .22f), 1.08f + k * 2.03f, z + 9.12f, .52f, 1.76f, .19f, GRATE);
            room_box(side * (x + .22f), 1.08f + k * 2.03f, z + 9, .087f, 1.42f, .094f, k % 3 ? ICE : GOLD);
        }
        // Twin overhead hoists travel beside the ship, above its highest fin.
        float q = side * z * .66f * sinf(t * .24f), p = side * (x - 1.6f);
        room_box(p, 15.22f, 0, .37f, .7f, 2 * z, STEEL);
        room_box(p, 14.87f, 0, .73f, .09f, 2 * z, TRIM);
        room_box(p, 14.37f, q, 1.61f, .83f, 2.92f, OCHRE);
        room_box(p, 13.92f, q, 1.32f, .16f, 2.64f, VOID);
        for (int k = -1; k <= 1; k += 2) {
            room_box(p + .83f * k, 14.39f, q, .18f, .57f, 1.32f, WALL);
            room_box(p + .39f * k, 13.47f, q, .071f, .93f, .071f, TRIM);
            room_box(p + .56f * k, 13.81f, q, .083f, .08f, 1.57f, WARM);
        }
        room_box(p, 12.91f, q, 1.07f, .29f, 1.22f, STEEL);
        room_box(p, 12.73f, q, .74f, .097f, .64f, LAMP);
    }
    room_box(0, 15.73f, z + 10, 2 * x + 1, 2.46f, 1.6f, WALL);
    room_box(0, 14.58f, z + 9.14f, 2 * x, .24f, .32f, STEEL);
    for (int i = -4; i <= 4; i++)
        room_box(i * x / 4.5f, 14.53f, z + 8.96f, .97f, .082f, .13f, i ? LAMP : GOLD);
    // Cross frames and discrete pairs of work lamps replace the luminous ceiling.
    int beams = (int)ceilf((2 * z + 18) / 6.6f);
    for (int j = 0; j <= beams; j++) {
        float q = (z + 9) * (2.f * j / beams - 1);
        room_box(0, 16.29f, q, 2 * x + 20, 1.22f, .48f, WALL);
        room_box(0, 15.64f, q, 2 * x + 20, .19f, .89f, STEEL);
        for (int k = -2; k <= 2; k++) {
            float p = k * (x + 5) * .47f;
            room_box(p, 15.45f, q, 3.15f, .26f, .71f, VOID);
            for (int s = -1; s <= 1; s += 2)
                room_box(p + .73f * s, 15.29f, q, 1.28f, .077f, .42f, LAMP);
        }
    }
}

// Tapered octagonal sections keep helmets and pressure suits legible at
// human scale. The adjacent rings share a rim, including the visor band.
static void dock_ring(Mount m, float y, float w, float d, float y1, float w1, float d1, Color shell,
                      Color front) {
    static const float u[] = {-.42f, .42f, 1, 1, .42f, -.42f, -1, -1};
    static const float v[] = {1, 1, .42f, -.42f, -1, -1, -.42f, .42f};
    Vec a = mounted(m, u[0] * w, y, d), b = mounted(m, u[0] * w1, y1, d1);
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) % 8;
        Vec c = mounted(m, u[j] * w, y, v[j] * d), e = mounted(m, u[j] * w1, y1, v[j] * d1);
        room_hull_face(a, c, e, b, (i == 0 || i == 7 || i == 1) ? front : shell);
        a = c;
        b = e;
    }
}

static void dock_sleeve(Vec p, Vec q, float width, Color c) {
    float x = q.x - p.x, y = q.y - p.y, z = q.z - p.z;
    Vec mid = {(p.x + q.x) * .5f, (p.y + q.y) * .5f, (p.z + q.z) * .5f};
    angled_box(mid, (Vec){width, width, sqrtf(x * x + y * y + z * z) + .027f}, atan2f(x, z),
               atan2f(y, hypotf(x, z)), 0, c);
}

static void dock_tech(float x, float z, float yaw, float time, bool reader) {
    const Color seal = 0x101929ff, stripe = 0xdddcc8ff, suit = reader ? 0xe37927ff : 0x287390ff;
    float lift = .006f * sinf(time * 2), look = .5f + .5f * sinf(time * .85f);
    Mount m = basis_at((Vec){x, 0, z}, yaw, 0, 0);
    mount_box(m, 0, .87f, 0, .34f, .22f, .24f, WALL);
    mount_box(m, 0, .98f, 0, .37f, .084f, .267f, seal);
    mount_box(m, 0, .98f, .14f, .09f, .054f, .025f, TRIM);
    dock_ring(m, .996f, .17f, .12f, 1.36f + lift, .218f, .148f, suit, suit);
    dock_ring(m, 1.36f + lift, .218f, .148f, 1.455f + lift, .124f, .11f, suit, suit);
    mount_box(m, 0, 1.275f + lift, 0, .448f, .045f, .297f, stripe);
    mount_box(m, 0, 1.22f + lift, -.172f, .24f, .365f, .095f, WALL);
    mount_box(m, 0, 1.31f + lift, -.224f, .163f, .039f, .018f, ICE);
    mount_box(m, 0, 1.462f + lift, 0, .233f, .08f, .214f, seal);
    Mount h = basis_at(mounted(m, 0, 1.62f + lift, 0), yaw + (reader ? .52f : -.23f) * look,
                       reader ? -.73f + .68f * look : .07f + .15f * look, 0);
    dock_ring(h, -.146f, .106f, .115f, -.069f, .15f, .154f, stripe, seal);
    dock_ring(h, -.069f, .15f, .154f, .064f, .15f, .163f, stripe, 0x132e47ff);
    dock_ring(h, .064f, .15f, .163f, .127f, .12f, .116f, stripe, stripe);
    dock_ring(h, .127f, .12f, .116f, .154f, .001f, .001f, stripe, stripe);
    mount_box(h, 0, .07f, .075f, .29f, .028f, .234f, suit);
    mount_box(h, 0, .035f, .163f, .112f, .009f, .006f, 0x548ea4ff);
    for (int s = -1; s <= 1; s += 2) {
        mount_box(h, .148f * s, 0, -.031f, .032f, .129f, .118f, seal);
        mount_box(h, .167f * s, .003f, -.03f, .018f, .08f, .074f, suit);
        mount_box(m, .101f * s, .684f, 0, .166f, .344f, .195f, WALL);
        mount_box(m, .177f * s, .693f, .017f, .048f, .183f, .143f, suit);
        float foot = .139f * s, step = .074f * s;
        dock_sleeve(mounted(m, .106f * s, .515f, .024f), mounted(m, foot, .151f, step), .145f, WALL);
        mount_box(m, .109f * s, .503f, .05f, .168f, .138f, .162f, seal);
        mount_box(m, foot, .22f, step, .169f, .043f, .192f, stripe);
        mount_box(m, foot, .126f, step, .175f, .167f, .197f, seal);
        mount_box(m, foot, .078f, step + .044f, .186f, .111f, .291f, seal);
        mount_box(m, foot, .014f, step + .044f, .233f, .028f, .345f, 0x0b101aff);
        // Forearms flank the inspection slate. The other worker checks
        // their headset with one hand while signalling with the other.
        bool headset = !reader && s < 0;
        Vec shoulder = mounted(m, s * .212f, 1.355f + lift, 0);
        Vec elbow = reader ? mounted(m, s * .253f, 1.093f, .101f)
                           : mounted(m, s * .341f, headset ? 1.326f : 1.179f, headset ? .223f : .206f);
        Vec glove = reader    ? mounted(m, s * .158f, 1.152f + lift, .331f)
                    : headset ? mounted(h, -.202f, 0, .012f)
                              : mounted(m, .371f, 1.225f + look * .222f, .472f - .119f * look);
        dock_sleeve(shoulder, elbow, .132f, suit);
        mount_box(m, s * .231f, 1.343f + lift, 0, .137f, .109f, .178f, suit);
        mount_box(m, s * .232f, 1.31f + lift, 0, .143f, .032f, .184f, stripe);
        dock_sleeve(elbow, glove, .108f, suit);
        angled_box(elbow, (Vec){.131f, .132f, .123f}, yaw, 0, 0, seal);
        angled_box(glove, (Vec){.083f, .127f, .112f}, yaw, 0, 0, seal);
    }
    if (reader) {
        Mount slate = basis_at(mounted(m, 0, 1.16f + lift, .347f), yaw, -.73f, 0);
        mount_box(slate, 0, 0, 0, .317f, .196f, .027f, seal);
        mount_box(slate, 0, 0, -.016f, .277f, .164f, .01f, 0x174263ff);
        for (int i = 0; i < 4; i++)
            mount_box(slate, -.04f, .052f - i * .032f, -.023f, .173f - .02f * i, .009f, .006f, ICE);
        mount_box(slate, .091f, .076f * look - .04f, -.024f, .052f, .051f, .006f, GOLD);
    }
}

static void dock_staff(float x, float z, float time) {
    // Service ledge inside the promenade rail, clear of both the walking
    // path and the hull's widest point during launch.
    float p = -x + .61f, q = -z + 6.15f;
    room_box(p, -.12f, q, 1.32f, .24f, 3.47f, STEEL);
    room_box(p + .624f, -.041f, q, .08f, .097f, 3.47f, GOLD);
    for (int s = -1; s <= 1; s += 2) {
        room_box(p + .61f, .416f, q + s * 1.68f, .07f, .844f, .08f, WALL);
        room_box(p, .83f, q + s * 1.68f, 1.29f, .063f, .08f, TRIM);
        room_box(p, .415f, q + s * 1.68f, 1.29f, .04f, .072f, WALL);
    }
    room_box(p + .61f, .83f, q, .07f, .063f, 3.45f, TRIM);
    room_box(p + .61f, .415f, q, .055f, .04f, 3.45f, WALL);
    // Rolling chest with drawer pulls, castors and a latched tool case.
    room_box(p, .006f, q, .64f, .012f, .81f, VOID);
    room_box(p, .438f, q, .547f, .608f, .735f, 0xab4825ff);
    room_box(p, .757f, q, .601f, .056f, .79f, VOID);
    for (int s = -1; s <= 1; s += 2) {
        for (int j = -1; j <= 1; j += 2)
            room_box(p + s * .199f, .082f, q + j * .284f, .083f, .147f, .13f, VOID);
        room_box(p + .142f, .866f, q + s * .132f, .023f, .073f, .047f, TRIM);
    }
    for (int i = 0; i < 4; i++) {
        room_box(p - .276f, .255f + .126f * i, q, .014f, .111f, .656f, 0xd76226ff);
        room_box(p - .293f, .28f + .126f * i, q, .025f, .02f, .496f, TRIM);
    }
    room_box(p - .05f, .864f, q, .355f, .157f, .416f, WALL);
    room_box(p - .05f, .959f, q, .217f, .034f, .055f, VOID);
    dock_tech(p - .146f, q - .911f, .33f, time, true);
    dock_tech(p + .078f, q + .863f, 2.27f, time + 1.63f, false);
}

void yard_draw(App *a) {
    const Walk *w = &a->walk;
    int model = displayed_model(a);
    float x = half_x(model), z = half_z(model);
    float u = 1 - fabsf(w->yard_time) / 3;
    float rise = u * u * (3 - 2 * u);
    room_begin(a, false);
    facility(x, z, a->time);
    dock_staff(x, z, a->time);
    // Paired magnetic saddles retract below the aircraft before translation.
    float zTravel = SDL_clamp((u - .18f) / .82f, 0, 1);
    float away = zTravel * zTravel * (3 - 2 * zTravel);
    for (int i = -1; i <= 1; i += 2) {
        float p = i * hull_length(model) * .21f;
        room_box(0, -6.3f, p, 4.6f, 8.1f, 2.8f, VOID);
        room_box(0, -2.7f - 1.1f * rise, p, 6.8f, 1.7f, 3.2f, STEEL);
        room_box(0, -1.8f - 1.1f * rise, p, 5.8f, .18f, 2.7f, ICE);
        for (int j = -1; j <= 1; j += 2) {
            room_box(j * 3.58f, -2.2f - 1.1f * rise, p, .77f, 2.42f, 2.3f, 0xd29042ff);
            room_box(j * 3.58f, -.95f - 1.1f * rise, p, .75f, .12f, 2.3f, GOLD);
        }
    }
    yard_ship(a, model, 1.58f + 5.3f * rise, 42 * away);
    room_end();
    static const char *names[] = {"KITE", "SWIFT", "ATLAS", "MIRAGE", "HELIOS"};
    char b[100];
    box(46, 40, 395, 96, INK);
    box(46, 40, 4, 96, GOLD);
    snprintf(b, sizeof b, "DOCK    /    07      %s", names[model]);
    text(66, 52, 22, LAMP, b);
    snprintf(b, sizeof b, L("全長 %.0f m    全幅 %.1f m", "Length %.0f m    Span %.1f m"), hull_length(model),
             hull_beam(model));
    text(66, 93, 18, ICE, b);
    box(1102, 40, 452, 70, INK);
    text(1121, 61, 19, GOLD,
         w->yard_time < 0   ? L("試験離床   /   発進中", "LAUNCH TEST")
         : w->yard_time < 3 ? L("自動係留   /   入庫中", "DOCKING")
                            : L("SPACE   発進・係留テスト", "SPACE   Launch and dock test"));
    box(1102, 108, 452 * (1 - rise), 3, ICE);
    const char *s = L("WASD   移動     Shift   走る     Ctrl   拡大     H / ESC   港に戻る",
                      "WASD   Move      Shift   Sprint      Ctrl   Zoom      H / ESC   Return to port");
    if (a->page == HANGAR)
        s = L("WASD   移動     Shift   走る     Ctrl   拡大     ← / →   展示機を変更     H / ESC   格納庫に戻る",
              "WASD   Move     Shift   Sprint     Ctrl   Zoom     Left / Right   Browse ships     H / ESC   Hangar");
    float width = measure(18, s);
    box(775 - width * .5f, 814, width + 50, 44, INK);
    text(800 - width * .5f, 825, 18, LAMP, s);
}

int yard_test(void) {
    App a = {.preview = true, .walk = {.active = true, .station = true, .docked = true, .x = 5, .z = 9}};
    for (int i = 0; i < 5; i++) {
        a.p.model = i;
        if (!yard_key(&a, SDLK_h) || !a.walk.yard)
            return 1;
        a.walk.sprint = true;
        yard_tick(&a, 0, 0, 1, 0, 7);
        if (fabsf(a.walk.x) < half_x(i) && fabsf(a.walk.z) < half_z(i))
            return 1;
        yard_key(&a, SDLK_SPACE);
        if (a.walk.yard_time >= 0)
            return 1;
        yard_tick(&a, 0, 0, 0, 0, 7);
        if (a.walk.yard_time != 3)
            return 1;
        yard_key(&a, SDLK_ESCAPE);
        if (a.walk.yard || !a.walk.station)
            return 1;
    }
    return 0;
}
