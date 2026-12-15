#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(j, e) (english ? (e) : (j))
#define INK 0x031021ed
#define SKY 0x79edfaff
#define WHITE 0xe1f4ffff
#define GOLD 0xffbf66ff
#define STEEL 0x50657aff
#define FLOOR 0x29394cff
#define RAIL 0x94aabaff
#define VOID 0x0d1926ff
#define LIGHT 0xccf4fffe
#define AMBER 0xff992dfe
#define BLUE 0x30cceafe
#define CYCLE 3.2f

// Keep the mission's stable unit indices. Pirates can appear after the wing
// slots, and their indices are shared by target locks and interception logic.
static bool escort(const App *a, int i) {
    return i >= 0 && i < a->g.unit_count && a->g.units[i].kind == 2 &&
           (a->g.units[i].hp > 0 || a->hangar_hp[i] > 0);
}

static int next_ship(const App *a, int start, int parked) {
    int count = a->g.unit_count;
    for (int j = 1; j <= count; j++) {
        int i = (start + j) % count;
        if (escort(a, i) && (parked < 0 || parked == (a->hangar_hp[i] > 0)))
            return i;
    }
    return -1;
}

bool carrier_enter(App *a) {
    if (a->aboard || a->page != FLIGHT || !a->walk.active || a->walk.docked || a->g.status || a->op)
        return false;
    if (!a->p.carrier) {
        notify(a, L("艦隊編成の O で母船支援を要請", "Enable AEGIS in Fleet with O"));
        return false;
    }
    Vec c = a->market.carrier, p = a->g.pos;
    if (a->spool || a->g.hyper || a->market.clamp_time || a->market.outbound || a->market.approach ||
        hypotf(hypotf(c.x - p.x, c.y - p.y), c.z - p.z) > 260) {
        notify(a, L("通常航行中、母船の260 m以内で乗艦", "Board within 260 m at sublight"));
        return false;
    }
    a->carrier_pose = a->walk;
    a->walk = (Walk){.active = true, .x = -19, .yaw = .445f, .pitch = -.075f};
    a->aboard = true;
    if (!a->sortie_mode && !escort(a, a->sortie_unit)) {
        a->sortie_unit = next_ship(a, -1, 1);
        if (a->sortie_unit < 0)
            a->sortie_unit = next_ship(a, -1, 0);
    }
    a->notice_until = 0;
    a->suppress_click = true;
    audio_event(SOUND_HATCH);
    return true;
}

void carrier_key(App *a, SDL_Keycode key) {
    if (!a->aboard)
        return;
    if (key == SDLK_m || key == SDLK_ESCAPE) {
        bool docked = a->walk.docked;
        a->walk = a->carrier_pose;
        a->walk.docked |= docked;
        a->aboard = false;
        a->suppress_click = true;
        audio_event(SOUND_SEAL);
        return;
    }
    if (a->sortie_mode)
        return;
    int i = a->sortie_unit;
    if (key == SDLK_TAB) {
        a->sortie_unit = next_ship(a, i, -1);
        audio_event(SOUND_ROCKER);
        return;
    }
    if (key != SDLK_1 && key != SDLK_2 && key != SDLK_e)
        return;
    bool launch = key == SDLK_1 || (key == SDLK_e && escort(a, i) && a->hangar_hp[i] > 0);
    if (!escort(a, i) || launch != (a->hangar_hp[i] > 0))
        i = next_ship(a, -1, launch);
    if (i < 0) {
        notify(a, launch ? L("格納中の僚機なし", "No fighters in bay") : L("出撃中の僚機なし", "No fighters deployed"));
        return;
    }
    a->sortie_unit = i;
    a->sortie_mode = launch ? 1 : -1;
    a->sortie = 0;
    if (!launch) {
        Unit *u = &a->g.units[i];
        a->hangar_hp[i] = u->hp;
        u->hp = u->flash = 0;
        u->victim = -1;
        a->deployed--;
    }
    audio_event(launch ? SOUND_RELEASE : SOUND_DEPLOY);
}

void carrier_step(App *a, float dx, float dy, float fwd, float strafe, float dt) {
    if (a->sortie_mode && dt > 0) {
        int i = a->sortie_unit;
        if (!escort(a, i) || a->hangar_hp[i] <= 0) {
            a->sortie_mode = 0;
        } else {
            float before = a->sortie;
            a->sortie = fminf(1, before + dt / CYCLE);
            if (a->sortie_mode > 0 && before < .3f && a->sortie >= .3f && a->aboard)
                audio_event(SOUND_LAUNCH);
            if (a->sortie >= 1) {
                if (a->sortie_mode > 0) {
                    Unit *u = &a->g.units[i];
                    u->pos = a->market.carrier;
                    // Match the fixed heading of AEGIS in market_field.
                    float x = sinf(.73f), z = cosf(.73f);
                    u->pos.x += x * 95;
                    u->pos.z += z * 95;
                    u->vel = (Vec){x * 140, 0, z * 140};
                    u->hp = a->hangar_hp[i];
                    a->hangar_hp[i] = 0;
                    a->deployed++;
                    a->attitude[i] = (struct Attitude){.yaw = .73f, .power = 1};
                }
                if (a->aboard)
                    audio_event(a->sortie_mode > 0 ? SOUND_EXIT : SOUND_SEAL);
                a->sortie_mode = 0;
            }
        }
    }
    if (!a->aboard)
        return;
    if (a->market.clamp_time || a->walk.docked || a->g.status || a->page != FLIGHT) {
        carrier_key(a, SDLK_m);
        return;
    }
    Walk *w = &a->walk;
    float gain = (.0013f + .0003f * SDL_clamp(a->p.sensitivity, 1, 10)) / (1 + w->zoom);
    w->yaw = remainderf(w->yaw + dx * gain, 6.2831853f);
    w->pitch = SDL_clamp(w->pitch - dy * gain, -1.28f, 1.28f);
    float s = sinf(w->yaw), c = cosf(w->yaw);
    float step = dt * (w->sprint ? 7.6f : 4.3f) / fmaxf(1, hypotf(fwd, strafe));
    float x = SDL_clamp(w->x + step * (s * fwd + c * strafe), -29, 29);
    float z = SDL_clamp(w->z + step * (c * fwd - s * strafe), -6, 3.9f);
    w->stride += hypotf(w->x - x, w->z - z) / (w->sprint ? 1.94f : 1.48f);
    if (w->stride >= 1) {
        w->stride = fmodf(w->stride, 1);
        audio_event(w->left_foot ? SOUND_PORT_L : SOUND_PORT_R);
        w->left_foot = !w->left_foot;
    }
    w->x = x;
    w->z = z;
}

static void balcony(void) {
    room_box(0, -.48f, -1, 62, .94f, 12, VOID);
    room_box(0, 3.93f, -1, 62, .26f, 12, FLOOR);
    room_box(0, 1.9f, -7, 62, .3f, 4, VOID);
    room_box(0, .96f, 4.96f, 61, .08f, .11f, RAIL);
    room_box(0, .17f, 4.96f, 61, .25f, .16f, FLOOR);
    room_box(0, .29f, 4.96f, 61, .04f, .17f, BLUE);
    for (int s = -1; s <= 1; s += 2)
        room_box(s * 30, 1.9f, -1, .5f, 4, 12, STEEL);
    for (int i = -7; i <= 7; i++) {
        float x = i * 4;
        room_box(x, 0, -1, 3.96f, .028f, 11.9f, i % 2 ? FLOOR : 0x34475aff);
        room_box(x, .025f, 3.7f, 3.3f, .01f, .09f, GOLD);
        room_box(x, 3.69f, 3.49f, 3.34f, .1f, .15f, LIGHT);
        room_box(x, 3.77f, -.8f, .14f, .2f, 11.4f, STEEL);
        room_box(x, .59f, 4.96f, .08f, .82f, .14f, STEEL);
        room_box(x, 1.87f, -6.78f, 3.85f, 3.71f, .24f, FLOOR);
        room_box(x, 1.8f, -6.62f, 2.78f, 3.58f, .16f, STEEL);
        room_box(x, 1.77f, -6.51f, .07f, 3.5f, .08f, VOID);
        room_box(x, 2.9f, -6.49f, 1.8f, .047f, .08f, i ? LIGHT : BLUE);
        if (i % 3)
            continue;
        room_box(x, 1.95f, 4.97f, .18f, 3.9f, .22f, STEEL);
        room_box(x, 3.5f, 4.95f, .23f, .11f, .27f, AMBER);
        room_box(x, .52f, 4.59f, 2.4f, 1.02f, .64f, VOID);
        room_box(x, 1.12f, 4.69f, 2.2f, .36f, .26f, FLOOR);
        for (int j = -4; j <= 4; j++)
            room_box(x + j * .21f, 1.13f, 4.55f, .15f, .08f, .055f, j == 4 ? AMBER : BLUE);
        room_sign(x, 1.51f, 4.4f, L("E  発着管制", "E  FLIGHT OPS"), SKY);
    }
    room_sign(0, 2.5f, -6.36f, L("M  自機へ", "M  RETURN"), GOLD);
}

static void runway(const App *a, float lift) {
    room_box(0, -9.8f, 50, 79, 1, 100, VOID);
    room_box(0, 14, 50, 79, 1, 100, FLOOR);
    room_box(0, 2, -8, 80, 27, 1, VOID);
    for (int s = -1; s <= 1; s += 2) {
        room_box(40 * s, 2, 50, 1, 28, 100, VOID);
        room_box(35 * s, 2, 98, 10, 25, 2, STEEL);
        room_box(29.8f * s, 2, 97, .35f, 22, .35f, BLUE);
        room_box(s * 3.6f, -9, 49, 1.9f, .73f, 96, STEEL);
        room_box(s * 3.6f, -8.62f, 49, .34f, .06f, 96, BLUE);
        for (int i = 0; i < 12; i++) {
            float z = 5 + i * 8;
            room_box(20 * s, -9.26f, z, 39.8f, .23f, 7.92f, i % 2 ? FLOOR : 0x334455ff);
            room_box(38 * s, 2, z, 3, 22, 7.9f, FLOOR);
            room_box(36 * s, 1, z, 1.2f, 15, 6.6f, VOID);
            room_box(35 * s, 4, z, 1.12f, 4, 6.07f, STEEL);
            room_box(34.28f * s, 4, z, .45f, 2.12f, 5.8f, VOID);
            for (int k = -2; k <= 2; k++)
                room_box(33.99f * s, 4, z + k * 1.09f, .19f, 1.66f, .91f, (k+i) % 4 ? LIGHT : AMBER);
            room_box(34 * s, 1.6f, z, 1.4f, .52f, 8, RAIL);
            room_box(33.6f * s, 1.28f, z, .48f, .16f, 7.96f, BLUE);
            room_box(35 * s, 1.8f, z + 3.67f, 5, 23, .5f, STEEL);
            angled_box((Vec){32 * s, 10, z}, (Vec){1, 9.4f, 1}, 0, 0, .86f * s, RAIL);
            room_box(19 * s, 12.4f, z, 37, 1.6f, .64f, STEEL);
            room_box(14 * s, 11.48f, z, 20, .34f, .72f, LIGHT);
            room_box(28 * s, -9, z, .4f, .19f, 6.9f, GOLD);
            room_box(7 * s, -9, z, 1, .25f, 2.5f, VOID);
            float phase = fmodf(12 + i - a->sortie_mode * fmodf(a->time * 7, 12), 12);
            room_box(7 * s, -8.82f, z, .64f, .13f, 2.1f,
                     a->sortie_mode && fabsf(phase) < 2 ? LIGHT : AMBER);
        }
        float z = 40 + s * 7;
        room_box(0, -7.5f - lift, z, 7, 3, 3, VOID);
        room_box(0, -5.9f - lift, z, 9, .62f, 3.6f, STEEL);
        room_box(0, -5.52f - lift, z, 8, .17f, 3.2f, BLUE);
    }
}

static float ease(float v) {
    v = SDL_clamp(v, 0.f, 1.f);
    return v * v * (3 - 2 * v);
}

void carrier_draw(App *a) {
    static const char *const names[] = {"KITE", "SWIFT", "ATLAS", "MIRAGE", "HELIOS"};
    int slot = a->sortie_unit, count = 0, parked = 0, rank = 0;
    for (int i = 0; i < a->g.unit_count; ++i) {
        if (!escort(a, i))
            continue;
        count++;
        parked += a->hangar_hp[i] > 0;
        if (slot == i)
            rank = count;
    }
    float phase = a->sortie_mode < 0 ? 1 - a->sortie : a->sortie_mode > 0 ? a->sortie : 0;
    float lift = ease(phase * 3);
    float along = SDL_clamp((phase - .24f) / .76f, 0.f, 1.f);
    // Arrivals reverse along the magnetic rail, always facing the launch aperture.
    bool loaded = rank && a->hangar_hp[slot] > 0;
    room_begin(a, false);
    balcony();
    runway(a, lift);
    if (loaded) {
        int model = a->g.frame[slot];
        float center = -5.39f + fmaxf(2.8f, 8 * hull_scale(model)) + lift * 4.4f;
        yard_ship(a, model, center, 40 + 94 * along * along);
    }
    room_end();

    char line[192];
    box(48, 43, 446, 118, INK);
    box(48, 43, 4, 118, SKY);
    text(69, 57, 17, SKY, "AEGIS     /     FLIGHT DECK   01");
    text(69, 83, 26, WHITE, L("母船格納庫", "Carrier hangar"));
    snprintf(line, sizeof line, L("出撃中  %d     格納  %d     自機船体  %.0f%%",
                                 "Flying  %d    In bay  %d    Hull  %.0f%%"), count - parked, parked, a->g.hp);
    text(69, 125, 18, a->g.hp < 35 ? GOLD : SKY, line);
    box(1092, 43, 460, 118, INK);
    if (rank) {
        snprintf(line, sizeof line, "TAB    /    %03d   %s    /    %.0f%%", rank, names[a->g.frame[slot]],
                 loaded ? a->hangar_hp[slot] : a->g.units[slot].hp);
        text(1114, 59, 19, WHITE, line);
    }
    const char *status = a->sortie_mode > 0 ? L("射出中", "Launching")
                         : a->sortie_mode < 0 ? L("着艦誘導中", "Recovering")
                         : !rank ? L("艦隊編成で僚機を配備", "Assign escorts in Fleet")
                         : loaded ? L("E   カタパルト発進", "E   Launch from catapult")
                                  : L("E   僚機を呼び戻す", "E   Recall fighter");
    text(1114, 96, 24, GOLD, status);
    box(1114, 141, 416, 4, FLOOR);
    box(1114, 141, 416 * (a->sortie_mode ? a->sortie : 1), 4, a->sortie_mode ? GOLD : SKY);
    const char *hint = L("WASD  移動    Shift  走る    TAB  機体選択    1  発進    2  帰投    M / ESC  自機へ",
                         "WASD  Move    Shift  Run    TAB  Fighter    1  Launch    2  Recall    M / ESC  Return");
    float w = measure(20, hint);
    box(776 - w / 2, 820, w + 48, 52, INK);
    text(800 - w / 2, 832, 20, WHITE, hint);
}

int carrier_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    free_flight(&a);
    walk_enter(&a, false);
    a.walk.x = 1.28f;
    if (carrier_enter(&a))
        return 1;
    a.p.carrier = 1;
    a.market.carrier = (Vec){0, 0, 310};
    if (carrier_enter(&a))
        return 1;
    a.market.carrier.z = 185;
    if (!carrier_enter(&a) || !a.aboard || a.deployed != 2)
        return 1;
    int i = a.sortie_unit;
    if (!escort(&a, i))
        return 1;
    int n = a.g.unit_count;
    a.g.units[i].hp = 63;
    carrier_key(&a, SDLK_2);
    carrier_key(&a, SDLK_TAB);
    carrier_step(&a, 0, 0, 1, 1, 1.6f);
    if (a.sortie_mode != -1 || a.deployed != 1 || a.g.units[i].hp || a.sortie_unit != i || a.walk.x <= -19)
        return 1;
    carrier_step(&a, 0, 0, 0, 0, 1.7f);
    if (a.sortie_mode || a.hangar_hp[i] != 63)
        return 1;
    carrier_key(&a, SDLK_e);
    carrier_key(&a, SDLK_ESCAPE);
    if (a.aboard || a.walk.x != 1.28f || a.sortie_mode != 1)
        return 1;
    simulate(&a, (Input){0}, .05f);
    if (a.sortie <= 0 || a.g.time <= 0)
        return 1;
    carrier_step(&a, 0, 0, 0, 0, CYCLE);
    if (a.deployed != 2 || a.sortie_mode || a.g.units[i].hp != 63 || a.hangar_hp[i] || a.g.unit_count != n)
        return 1;
    if (!carrier_enter(&a))
        return 1;
    carrier_key(&a, SDLK_TAB);
    if (a.sortie_unit == i)
        return 1;
    a.market.clamp_time = .01f;
    carrier_step(&a, 0, 0, 0, 0, .02f);
    return a.aboard || a.walk.x != 1.28f || !a.walk.active;
}
