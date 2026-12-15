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

static bool at_lift(const Walk *w) { return w->station && !w->yard && w->x > 2.6f && w->z >= 7.2f; }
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
bool yard_key(App *a, SDL_Keycode k) {
    Walk *w = &a->walk;
    if (!w->yard) {
        if (!at_lift(w) || k != SDLK_h)
            return false;
        float x = half_x(a->p.model), z = half_z(a->p.model);
        *w = (Walk){.active = true,
                    .station = true,
                    .docked = true,
                    .yard = true,
                    .x = -x - .8f,
                    .z = -z - 6,
                    .yaw = atan2f(x + .8f, z + 6),
                    .pitch = .018f};
        audio_event(SOUND_SEAL);
        a->notice_until = 0;
    } else if (k == SDLK_ESCAPE || k == SDLK_h) {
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
    float x = half_x(a->p.model) + .75f, z = half_z(a->p.model) + .75f;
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

// A guarded promenade surrounds the recessed maintenance bed.
static void catwalk(int side, float x, float z, bool rotate) {
    float length = rotate ? x : z;
    float off = side * (rotate ? z : x);
    Mount m = basis_at(rotate ? (Vec){0, 0, off} : (Vec){off, 0, 0}, rotate ? 1.57079633f : 0, 0, 0);
    int sign = rotate ? -side : side;
    mount_box(m, sign * 5, -.25f, 0, 10, .5f, 2 * length + (rotate ? 20 : 0), STEEL);
    mount_box(m, sign * .1f, .86f, 0, .1f, .1f, 2 * length, VOID);
    mount_box(m, sign * .1f, .92f, 0, .06f, .025f, 2 * length, GOLD);
    mount_box(m, sign * .1f, -1.6f, 0, .3f, 3.2f, 2 * length, WALL);
    mount_box(m, sign * .1f, -.58f, 0, .36f, .17f, 2 * length, ICE);
    mount_box(m, sign * 2, .003f, 0, .12f, .009f, 2 * length, GOLD);
    int n = (int)ceilf(length / 2);
    for (int i = -n; i <= n; i++) {
        float pos = i * length / n;
        mount_box(m, sign * .1f, .42f, pos, .12f, .84f, .12f, TRIM);
        mount_box(m, sign * .85f, .01f, pos, .92f, .015f, .24f, VOID);
        mount_box(m, sign * 5, .009f, pos, 9.9f, .012f, .04f, WALL);
    }
}

static void facility(float x, float z, float t) {
    room_box(0, -11, 0, 120, 1, 120, VOID);
    room_box(0, 24, 0, 120, 1, 120, WALL);
    room_box(0, 6, -z - 10, 120, 34, 1, VOID);
    for (int side = -1; side <= 1; side += 2) {
        catwalk(side, x, z, false);
        catwalk(side, x, z, true);
        room_box(side * (x + 10), 6, 0, 1, 34, 2 * z + 24, VOID);
        room_box(side * (x + 10), 8, z + 10, 21, 32, 1, STEEL);
        room_box(side * x, 7.5f, z + 9.1f, .55f, 30, .3f, ICE);
        room_box(side * x * .42f, -8, 0, 1, 5, 2 * z, WALL);
        room_box(side * x * .42f, -5.45f, 0, .15f, .14f, 2 * z, GOLD);
        for (int i = -4; i <= 4; i++) {
            float q = (z + 7) * i / 4;
            float p = side * (x + 9.45f);
            room_box(p, 6, q, 1.15f, 34, 1.32f, STEEL);
            room_box(p - side * .65f, 9, q, .3f, 15, .37f, TRIM);
            room_box(p - side * .84f, 9, q, .12f, 11, .22f, LAMP);
            room_box(side * (x * .5f + 4), 21, q, x + 10, 2, 1.14f, STEEL);
            room_box(side * (x * .5f + 4), 19.92f, q, x * .61f, .13f, .84f, LAMP);
            for (int j = 0; j < 4; j++) {
                room_box(p - side * .45f, 3 + j * 4.4f, q + 2.6f, .8f, 3.55f, 3.9f, WALL);
                room_box(p - side * .92f, 3 + j * 4.4f, q + 2.6f, .18f, .48f, 3.4f,
                         ((i + j) % 4) ? 0x598aabfe : GOLD);
            }
            for (int j = 0; j < 4; j++)
                room_box(side * (j + .5f) * x / 4, -10.28f, q, x / 4 - .16f, .5f, (z + 7) / 4 - .14f, WALL);
        }
        float q = side * (z * .66f) * sinf(t * .24f);
        float p = side * (x - 1.6f);
        room_box(p, 19, 0, .46f, 1, 2 * z, WALL);
        room_box(p, 17.5f, q, 2.2f, 2.1f, 4, 0xd98933ff);
        room_box(p, 13, q, .43f, 8, .43f, TRIM);
        room_box(p, 8.1f, q, 1, 2.6f, 1.6f, WALL);
        room_box(p, 6.69f, q, 1.3f, .25f, 1.9f, ICE);
    }
    room_box(0, 18, z + 9.4f, 2 * x, 8, 1, VOID);
    for (int i = -5; i <= 5; i++) {
        room_box(i * x / 6, 14, z + 9, .12f * x, .26f, .5f, i ? LAMP : GOLD);
        room_box(i * (x + 8) / 5, 7, -z - 9, 1.76f, 29, .54f, STEEL);
        room_box(i * (x + 8) / 5, 8, -z - 8.69f, .19f, 12, .1f, ICE);
    }
}
void yard_draw(App *a) {
    const Walk *w = &a->walk;
    int model = a->p.model;
    float x = half_x(model), z = half_z(model);
    float u = 1 - fabsf(w->yard_time) / 3;
    float rise = u * u * (3 - 2 * u);
    room_begin(a, false);
    facility(x, z, a->time);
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
    yard_ship(a, 1.58f + 5.3f * rise, 42 * away);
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
