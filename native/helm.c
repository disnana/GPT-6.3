#include "interior.h"
#include <math.h>
#include <stdio.h>
#define L(j, e) (english ? (e) : (j))
#define AQUA 0x75fff4ff
#define GOLD 0xffbe57ff
// Coordinates are relative to the seated eye (0,1.62,3) in the hull frame.
typedef struct {
    float f, c, s, p, q;
} Eye;
static Eye eye(const App *a) {
    float yaw = a->free_look ? a->look_yaw : 0, pitch = a->free_look ? a->look_pitch : 0;
    return (Eye){a->g.focal > 1 ? a->g.focal : 730, cosf(yaw), sinf(yaw), cosf(pitch), sinf(pitch)};
}
Vec helm_ray(const App *a, float x, float y) {
    Eye e = eye(a);
    float h = (x - 800) / e.f, v = (450 - y) / e.f, z = e.p - e.q * v;
    return (Vec){h * e.c + z * e.s, e.p * v + e.q, z * e.c - h * e.s};
}
// A pitched view must see the same point that the cursor will actuate.
// The glass wings hinge toward the pilot. Positions use metres.
typedef struct {
    float x, z, tilt, scale, y, slope, half;
} Glass;
static Glass glass(const App *a, int side) {
    float t = a->console.travel[side], f = t * t * (3 - 2 * t), sign = side ? 1 : -1;
    if (side == 2) {
        // Keep the mission display clear of the reticle at every base FOV.
        if (wrist_mission_active(a)) {
            float base = a->g.focal / (a->free_look ? 1 + a->helm.zoom : 1);
            float z = .52f * fmaxf(1, base) / 730;
            return (Glass){-.27f, z, .14f, .00047f, -.116f - (1 - f) * .28f, .18f + .48f * (1 - f), 130};
        }
        // A small 21.6 by 12.2 cm projector near the left armrest.
        return (Glass){-.187f, .52f, .22f, .00047f, -.104f - (1 - f) * .28f, .26f + .48f * (1 - f), 130};
    }
    float scale = 1.f / fmaxf(730, a->g.focal / (a->free_look ? 1 + a->helm.zoom : 1));
    return (Glass){sign * (493 + (1 - f) * 410) * scale, 1, -sign * (.24f + .5f * (1 - f)), scale, 0, 0, 276};
}
bool glass_uv(const App *a, int side, float x, float y, float *u, float *v) {
    Glass b = glass(a, side);
    Vec d = helm_ray(a, x, y);
    float den = d.z - d.x * b.tilt - d.y * b.slope;
    if (den <= .001f)
        return false;
    float t = (b.z - b.tilt * b.x - b.slope * b.y) / den;
    *u = 230 + (d.x * t - b.x) / b.scale;
    *v = b.half - (d.y * t - b.y) / (b.scale * (.3f + .7f * a->console.travel[side]));
    return *u >= 0 && *u < 460 && *v >= (side == 2 ? -wrist_height(a) : 0) && *v < 2 * b.half;
}
void glass_project(const App *a, int side, int first) {
    Glass b = glass(a, side);
    Eye e = eye(a);
    float t = a->console.travel[side], height = .3f + .7f * t;
    int end = used;
    used = first;
    for (int i = first; i < end; i += 3) {
        Vertex tri[3];
        bool show = true;
        for (int k = 0; k < 3; k++) {
            Vertex r = batch[i + k];
            float u = (r.x - 230) * b.scale, x = b.x + u, y = b.y + (b.half - r.y) * height * b.scale,
                  z = b.z + u * b.tilt + (y - b.y) * b.slope;
            float h = e.c * x - e.s * z, w = e.s * x + e.c * z, v = e.p * y - e.q * w,
                  depth = e.q * y + e.p * w;
            if (depth < .05f) {
                show = false;
                break;
            }
            r.x = 800 + e.f * h / depth;
            r.y = 450 - e.f * v / depth;
            // Same atlas representation as the physical room monitors.
            int code = r.u < 0 ? 0 : 1 + (int)roundf(r.u * 4096) + 4096 * (int)roundf(r.v * 4096);
            r.u = -2 - depth;
            r.v = -1 - code;
            tri[k] = r;
        }
        if (show)
            for (int k = 0; k < 3; k++)
                batch[used++] = tri[k];
    }
}
typedef struct {
    SDL_Keycode key;
    const char *jp, *en;
} Function;
static const Function actions[] = {{SDLK_t, "配電優先先", "Power priority"},
                                   {SDLK_j, "緊急給電", "Transfer power"},
                                   {SDLK_c, "慣性制御", "Inertia"},
                                   {SDLK_RIGHTBRACKET, "動力パネル", "Reactor panel"},
                                   {SDLK_l, "自動操縦", "Autopilot"},
                                   {SDLK_x, "反転", "Flip"},
                                   {SDLK_p, "帰港誘導", "Dock guidance"},
                                   {SDLK_o, "母船誘導", "Carrier guidance"},
                                   {SDLK_LEFTBRACKET, "索敵パネル", "Sensor panel"},
                                   {SDLK_k, "両面展開・収納", "Both panels"},
                                   {SDLK_y, "編隊変更", "Formation"},
                                   {SDLK_9, "指示一覧", "Crew commands"},
                                   {SDLK_t, "配電優先先", "Power priority"},
                                   {SDLK_j, "緊急給電", "Transfer power"},
                                   {SDLK_h, "超光速航行", "FTL drive"},
                                   {SDLK_RIGHTBRACKET, "動力パネル", "Reactor panel"},
                                   {SDLK_TAB, "目標切替", "Cycle contact"},
                                   {SDLK_m, "索敵距離", "Radar range"},
                                   {SDLK_LEFTBRACKET, "索敵パネル", "Sensor panel"},
                                   {SDLK_k, "両面展開・収納", "Both panels"},
                                   {SDLK_j, "緊急給電", "Transfer power"},
                                   {SDLK_c, "慣性制御", "Inertia"},
                                   {SDLK_l, "自動操縦", "Autopilot"},
                                   {SDLK_t, "配電優先先", "Power priority"},
                                   {SDLK_TAB, "目標切替", "Cycle contact"},
                                   {SDLK_t, "配電優先先", "Power priority"},
                                   {SDLK_p, "帰港誘導", "Dock guidance"}};
static int pick_ray(Vec d) {
    int bay = rack_pick(d);
    if (bay >= 0)
        return bay;
    if (fabsf(d.x) > .001f) {
        float t = 2.78f / fabsf(d.x);
        if (fabsf(d.y * t + .02f) < .32f && fabsf(d.z * t + 3.23f) < .58f)
            return d.x < 0 ? 25 : 26;
    }
    return -1;
}
int helm_focus(const App *a) {
    if (!a->free_look || a->p.view != 1 || a->walk.active)
        return -1;
    float x = 800 + a->helm.dx, y = 450 + a->helm.dy, u, v;
    for (int i = 0; i < 3; i++)
        if (a->console.travel[i] > .1f && glass_uv(a, i, x, y, &u, &v))
            return -1;
    return pick_ray(helm_ray(a, x, y));
}
float helm_press(const App *a, int i) {
    float age = a->time - a->helm.pressed_at;
    return a->helm.pressed == i + 1 ? SDL_clamp((.22f - age) * 10, 0, 1) : 0;
}
bool helm_lit(const App *a, int i) {
    const Game *g = &a->g;
    switch (actions[i].key) {
    case SDLK_l:
        return g->assist;
    case SDLK_p:
        return a->nav == 1;
    case SDLK_o:
        return a->nav == 2;
    case SDLK_t:
        return g->priority != 0;
    case SDLK_j:
        return g->energy >= 40 && (g->priority == 0   ? g->hp < 100
                                   : g->priority == 1 ? g->boost < 100
                                   : g->priority == 2 ? g->heat > 0
                                                      : g->shield < 100);
    case SDLK_c:
        return (g->inertia != 0) != (g->realistic != 0);
    case SDLK_h:
        return g->hyper > 0 || a->spool > 0;
    case SDLK_y:
        return g->formation != 0;
    case SDLK_9:
        return a->crew.orders;
    case SDLK_m:
        return a->p.range != 3;
    case SDLK_TAB:
        return g->target >= 0;
    case SDLK_LEFTBRACKET:
        return a->console.mask & 1;
    case SDLK_RIGHTBRACKET:
        return a->console.mask & 2;
    case SDLK_k:
        return a->console.mask;
    default:
        return g->pivot > 0;
    }
}
SDL_Keycode helm_select(App *a) {
    int i = helm_focus(a);
    if (i < 0)
        return console_hit(a, 800 + a->helm.dx, 450 + a->helm.dy);
    a->helm.pressed = i + 1;
    a->helm.pressed_at = a->time;
    audio_event(SOUND_ROCKER);
    return actions[i].key;
}
void helm_draw(const App *a) {
    if (a->p.view != 1)
        return;
    float x = 800 + a->helm.dx, y = 450 + a->helm.dy;
    int i = helm_focus(a);
    bool hot = i >= 0 || a->console.hover;
    Color color = hot ? GOLD : AQUA;
    if (a->helm.hand) {
        line(1110, 900, x, y, 3, 0x49dcff36);
        line(1110, 900, x, y, 1, 0xbdffff9a);
    }
    ring(x, y, hot ? 11 : 6, 1.6f, color);
    disk(x, y, 2, color);
    if (i < 0)
        return;
    char label[160];
    const char *status = helm_lit(a, i) ? L("点灯", "ON") : L("消灯", "OFF");
    if (actions[i].key == SDLK_t) {
        const char *modes[] = {L("均等", "Balance"), L("推進", "Thrust"), L("冷却", "Cooling"),
                               L("防壁", "Shield")};
        status = modes[a->g.priority];
    } else if (actions[i].key == SDLK_j)
        status = helm_lit(a, i) ? "40 EN" : L("給電不可", "Unavailable");
    snprintf(label, sizeof label, L("左クリック    %s    /    %s", "LMB    %s    /    %s"),
             L(actions[i].jp, actions[i].en), status);
    float width = measure(18, label) + 36, l = SDL_clamp(x - width / 2, 12, 1588 - width),
          top = y > 156 ? y - 84 : y + 39;
    box(l, top, width, 40, 0x061624e9);
    box(l, top, 3, 40, GOLD);
    text(l + 18, top + 8, 18, 0xedffffff, label);
    line(x, y + (top < y ? -14 : 14), l + width / 2, top + (top < y ? 40 : 0), 1.3f, GOLD);
}
int helm_test(void) {
    App a = {.free_look = true, .p.view = 1};
    for (int n = 0; n < 25; n++) {
        Vec aim = helm_target(n);
        a.look_yaw = atan2f(aim.x, aim.z);
        a.look_pitch = atan2f(aim.y, hypotf(aim.x, aim.z));
        if (helm_focus(&a) != n || helm_select(&a) != actions[n].key)
            return 1;
    }
    a.g.pivot = 1;
    if (helm_lit(&a, 11))
        return 1;
    a.crew.orders = true;
    if (!helm_lit(&a, 11))
        return 1;
    a.crew.orders = false;
    a.g.pivot = 0;
    a.look_yaw = a.look_pitch = 0;
    for (int f = 0; f < 3; f++) {
        a.g.focal = (float[]){500, 730, 1010}[f];
        for (int side = 0; side < 3; side++) {
            a.console.travel[side] = 1;
            int before = used;
            float sample_y = side == 2 ? 201 : 500;
            box(80, sample_y, 1, 1, 0xffffffff);
            glass_project(&a, side, before);
            float u, v;
            bool correct = glass_uv(&a, side, batch[before].x, batch[before].y, &u, &v);
            used = before;
            if (!correct || fabsf(u - 80) > .01f || fabsf(v - sample_y) > .01f)
                return 1;
        }
    }
    return 0;
}
