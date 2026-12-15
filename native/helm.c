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
static Eye view_eye(const App *a, float orbit) {
    float yaw = a->free_look ? a->look_yaw : 0, pitch = a->free_look ? a->look_pitch : 0;
    if (a->walk.active) {
        yaw = a->walk.yaw;
        pitch = a->walk.pitch;
    }
    yaw -= orbit;
    return (Eye){a->g.focal > 1 ? a->g.focal : 730, cosf(yaw), sinf(yaw), cosf(pitch), sinf(pitch)};
}
static Eye eye(const App *a) { return view_eye(a, 0); }
static Vec eye_ray(Eye e, float x, float y) {
    float h = (x - 800) / e.f, v = (450 - y) / e.f, z = e.p - e.q * v;
    return (Vec){h * e.c + z * e.s, e.p * v + e.q, z * e.c - h * e.s};
}
Vec helm_ray(const App *a, float x, float y) {
    return eye_ray(eye(a), x, y);
}
// A pitched view must see the same point that the cursor will actuate.
// The glass wings hinge toward the pilot. Positions use metres.
typedef struct {
    float x, z, tilt, scale, y, slope, half;
} Glass;
// F1 is carried by the observer on foot and while preparing for departure.
// Use a fixed lens for both rendering and picking regardless of head pose,
// zoom, or the orbital offset saved for the pilot's in-flight layout.
static bool portable(const App *a, int side) {
    return side == 2 && (a->walk.active || preflight(a));
}
// Work in an orbit frame around the seated eye. Turning both the camera
// and its origin into that frame leaves the panel drag plane unchanged.
static const float rad = .01745329252f;
static float glass_orbit(const App *a, int side) {
    return (a->free_look || a->walk.active) && !portable(a, side) ? a->p.hud_orbit[side] * rad : 0;
}
static Eye glass_eye(const App *a, int side) {
    return portable(a, side) ? (Eye){730, 1, 0, 1, 0} : view_eye(a, glass_orbit(a, side));
}
static Vec glass_origin(const App *a, int side) {
    if (!a->walk.active || portable(a, side))
        return (Vec){0};
    float angle = glass_orbit(a, side), c = cosf(angle), s = sinf(angle);
    float x = a->walk.x, z = a->walk.z - 3;
    return (Vec){c * x - s * z, a->walk.bob, s * x + c * z};
}
// Rotation about the glass centre follows the same convention as the
// instrument mounts. The factory hinge and slope live inside this frame.
static Mount glass_rotation(const App *a, int side) {
    return basis_at((Vec){0}, a->p.hud_yaw[side] * rad, a->p.hud_pitch[side] * rad,
                    a->p.hud_roll[side] * rad);
}
static float dot3(Vec u, Vec v) {
    return u.x * v.x + u.y * v.y + u.z * v.z;
}
static Vec inverse_rotation(Mount m, Vec d) {
    return (Vec){dot3(m.right, d), dot3(m.up, d), dot3(m.forward, d)};
}
static Vec glass_normal(Mount m, Glass b) {
    return mounted(m, -b.tilt, -b.slope, 1);
}
// User offsets are the displacement of the panel centre in the unzoomed
// forward view. Keep them independent of head turns and magnification.
static float base_focal(const App *a, int side) {
    if (portable(a, side))
        return 730;
    float zoom = a->walk.active ? a->walk.zoom : a->free_look ? a->helm.zoom : 0;
    return (a->g.focal > 1 ? a->g.focal : 730) / (1 + zoom);
}
static Glass resting_glass(const App *a, int side, float base) {
    if (side != 2) {
        float k = 1.f / fmaxf(730, base), sign = side ? 1 : -1;
        return (Glass){sign * 493 * k, 1, -sign * .24f, k, 0, 0, 276};
    }
    if (portable(a, side)) {
        // Keep the wrist below the map and above interaction prompts. The
        // mission leaf extends upward without shifting the power buttons.
        float k = .52f / base;
        return (Glass){410 * k, .52f, -.095f, .78f * k, -136 * k, .10f, 130};
    }
    bool mission = wrist_mission_active(a) || wrist_navigation(a);
    Glass b = mission ? (Glass){-.27f, .52f * base / 730, .14f, .00047f, -.116f, .18f, 130}
                      : (Glass){-.187f, .52f, .22f, .00047f, -.104f, .26f, 130};
    // In external views leave the fixed telemetry column uncovered.
    if (mission && a->p.view != 1 && a->cruising)
        b.x = -.171f;
    // Clear the reticle before sliding across from the left armrest.
    // With both wings open the longest mission leaf spans y=526..805.
    float t = a->console.travel[0], f = t * t * (3 - 2 * t);
    float z = .52f * base / 730;
    b.x *= 1 - f;
    b.z += (z - b.z) * f;
    b.tilt *= 1 - f;
    b.slope *= 1 - f;
    b.scale += ((mission ? .53f : .625f) * z / base - b.scale) * f;
    b.y += (-(mission ? 286 : 210) * z / base - b.y) * f * (2 - f);
    return b;
}

// At fixed tilt the projected corner constraints are linear in the offset.
// Bound all four corners, including the negative-v mission leaf, so even a
// layout saved at another FOV can still be grabbed in the forward view.
static void constrain_glass(const App *a, int side, Glass b, Mount m, float base, float *x, float *y) {
    float x0 = -1450, x1 = 1450, y0 = -850, y1 = 850;
    float extra = side == 2 ? wrist_height(a) : 0;
    for (int i = 0; i < 4; i++) {
        float u = (i & 1 ? 230 : -230) * b.scale;
        float v = (i & 2 ? b.half + extra : -b.half) * b.scale;
        Vec corner = mounted(m, u, v, u * b.tilt + v * b.slope);
        float z = b.z + corner.z;
        x0 = fmaxf(x0, (-790 * z - base * (b.x + corner.x)) / b.z);
        x1 = fminf(x1, (790 * z - base * (b.x + corner.x)) / b.z);
        y0 = fmaxf(y0, (-440 * z + base * (b.y + corner.y)) / b.z);
        y1 = fminf(y1, (440 * z + base * (b.y + corner.y)) / b.z);
    }
    *x = SDL_clamp(*x, ceilf(x0), floorf(x1));
    *y = SDL_clamp(*y, ceilf(y0), floorf(y1));
    // A rotated plane dragged to the far edge of a wide view can turn
    // edge-on. Keep a readable front face within the same corner bounds.
    Vec n = glass_normal(m, b);
    float cx = -base * b.x / b.z, cy = base * b.y / b.z;
    float facing = n.z + (n.x * (*x - cx) - n.y * (*y - cy)) / base;
    if (facing < .2f && n.z > .2f) {
        float t = (.2f - facing) / (n.z - facing);
        *x += t * (SDL_clamp(cx, ceilf(x0), floorf(x1)) - *x);
        *y += t * (SDL_clamp(cy, ceilf(y0), floorf(y1)) - *y);
    }
}
static Glass deploy_glass(const App *a, int side, Glass b) {
    float t = a->console.travel[side], fold = 1 - t * t * (3 - 2 * t);
    if (side == 2) {
        b.y -= fold * .28f;
        b.slope += fold * .48f;
    } else {
        float sign = side ? 1 : -1;
        b.x += sign * 410 * fold * b.scale;
        b.tilt -= sign * .5f * fold;
    }
    return b;
}
static Glass glass(const App *a, int side, Mount m) {
    float base = base_focal(a, side);
    Glass b = resting_glass(a, side, base);
    float x = a->p.hud_x[side], y = a->p.hud_y[side];
    constrain_glass(a, side, b, m, base, &x, &y);
    b.x += x * b.z / base;
    b.y -= y * b.z / base;
    b = deploy_glass(a, side, b);
    // Deployment is relative to the seat. Move the eye only after resolving the
    // hinge and saved layout, using the same origin as room_begin().
    Vec origin = glass_origin(a, side);
    b.x -= origin.x;
    b.y -= origin.y;
    b.z -= origin.z;
    return b;
}

void glass_move(App *a, int side, float u, float v, float x, float y) {
    if ((unsigned)side >= 3)
        return;
    float base = base_focal(a, side);
    Glass rest = resting_glass(a, side, base), b = deploy_glass(a, side, rest);
    Vec d = eye_ray(glass_eye(a, side), x, y);
    if (fabsf(d.z) <= .001f)
        return;
    // A parallel translation leaves each texel's depth unchanged. Intersect
    // the pointer ray at the grabbed texel's depth, not the bezel centre.
    float h = (u - 230) * b.scale;
    float k = (b.half - v) * (.3f + .7f * a->console.travel[side]) * b.scale;
    Vec origin = glass_origin(a, side);
    Mount m = glass_rotation(a, side);
    Vec pixel = mounted(m, h, k, h * b.tilt + k * b.slope);
    float z = b.z + pixel.z - origin.z;
    if (z / d.z <= 0)
        return;
    float dx = (origin.x + d.x * z / d.z - b.x - pixel.x) * base / b.z;
    float dy = (b.y + pixel.y - origin.y - d.y * z / d.z) * base / b.z;
    constrain_glass(a, side, rest, m, base, &dx, &dy);
    a->p.hud_x[side] = (int)roundf(dx);
    a->p.hud_y[side] = (int)roundf(dy);
}
bool glass_uv(const App *a, int side, float x, float y, float *u, float *v) {
    Mount m = glass_rotation(a, side);
    Glass b = glass(a, side, m);
    Vec d = eye_ray(glass_eye(a, side), x, y);
    Vec n = glass_normal(m, b);
    float den = dot3(n, d);
    if (den <= .001f)
        return false;
    float t = dot3(n, (Vec){b.x, b.y, b.z}) / den;
    if (t < .05f)
        return false;
    Vec local = inverse_rotation(m, (Vec){d.x * t - b.x, d.y * t - b.y, d.z * t - b.z});
    *u = 230 + local.x / b.scale;
    *v = b.half - local.y / (b.scale * (.3f + .7f * a->console.travel[side]));
    return *u >= 0 && *u < 460 && *v >= (side == 2 ? -wrist_height(a) : 0) && *v < 2 * b.half;
}
void glass_project(const App *a, int side, int first) {
    Mount m = glass_rotation(a, side);
    Glass b = glass(a, side, m);
    Eye e = glass_eye(a, side);
    float t = a->console.travel[side], height = .3f + .7f * t;
    int end = used;
    used = first;
    // A one-sided projection must not appear mirrored from behind the glass.
    if (dot3(glass_normal(m, b), (Vec){b.x, b.y, b.z}) <= 0)
        return;
    bool factory = !a->p.hud_yaw[side] && !a->p.hud_pitch[side] && !a->p.hud_roll[side];
    Vec right = mounted(m, 1, 0, b.tilt), up = mounted(m, 0, 1, b.slope);
    for (int i = first; i < end; i += 3) {
        Vertex tri[3];
        bool show = true;
        for (int k = 0; k < 3; k++) {
            Vertex r = batch[i + k];
            float u = (r.x - 230) * b.scale, dv = (b.half - r.y) * height * b.scale;
            float x, y, z;
            if (factory) {
                x = b.x + u;
                y = b.y + dv;
                z = b.z + u * b.tilt + (y - b.y) * b.slope;
            } else {
                x = b.x + u * right.x + dv * up.x;
                y = b.y + u * right.y + dv * up.y;
                z = b.z + u * right.z + dv * up.z;
            }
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
static const Function actions[] = {{SDLK_t, "配電優先", "Power priority"},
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
                                   {SDLK_t, "配電優先", "Power priority"},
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
                                   {SDLK_t, "配電優先", "Power priority"},
                                   {SDLK_TAB, "目標切替", "Cycle contact"},
                                   {SDLK_t, "配電優先", "Power priority"},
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
static int grip_focus(const App *a) {
    if (!a->free_look || a->p.view != 1 || a->walk.active || a->crew.orders || a->console.hover ||
        a->market.clamp_time > 0 || a->market.approach)
        return 0;
    float x = 800 + a->helm.dx, y = 450 + a->helm.dy, u, v;
    for (int i = 0; i < 3; ++i)
        if (a->console.travel[i] > .1f && glass_uv(a, i, x, y, &u, &v))
            return 0;
    return grip_pick(a, helm_ray(a, x, y));
}

void helm_drag(App *a, Input *in, float dx, float dy) {
    float gain = a->p.sensitivity / (620.f * (1 + a->helm.zoom));
    a->drag_x = SDL_clamp(a->drag_x + dx * gain, -1.f, 1.f);
    a->drag_y = SDL_clamp(a->drag_y - dy * gain, -1.f, 1.f);
    switch (a->grip) {
    case 1:
        in->throttle = a->drag_y;
        break;
    case 2:
        in->turn = a->drag_x;
        in->lift = a->drag_y;
        break;
    case 3:
    case 4:
        in->bank = a->grip == 3 ? 1 : -1;
        break;
    }
}

static void grip_hint(const App *a, int id, float x, float y) {
    const char *tips[] = {"", L("推力レバー    上下にドラッグ", "Throttle    Drag up / down"),
                          L("操縦桿    ドラッグで旋回・上昇", "Stick    Drag to steer"),
                          L("左ペダル    長押しで左ロール", "Left pedal    Hold to roll left"),
                          L("右ペダル    長押しで右ロール", "Right pedal    Hold to roll right")};
    char label[180];
    if (!a->grip)
        snprintf(label, sizeof label, "%s", tips[id]);
    else if (id == 1)
        snprintf(label, sizeof label, L("推力レバー    %+d%%", "Throttle    %+d%%"), (int)(100*a->drag_y));
    else if (id == 2)
        snprintf(label, sizeof label, L("旋回    %+d%%     上下    %+d%%", "Turn    %+d%%     Pitch    %+d%%"),
                 (int)(100*a->drag_x), (int)(100*a->drag_y));
    else
        snprintf(label, sizeof label, "%s", id == 3 ? L("左ロール", "Rolling left") : L("右ロール", "Rolling right"));
    float width = measure(18, label) + 36, l = SDL_clamp(x - width/2, 12, 1588-width);
    float top = y < 155 ? y + 85 : fminf(760, y - 124);
    box(l, top, width, 40, 0x061624e9);
    box(l, top, 3, 40, GOLD);
    text(l+18, top+8, 18, 0xedffffff, label);
    if (a->grip && id < 3) {
        float tx = x + (id == 2 ? 52*a->drag_x : 0), ty = y - 52*a->drag_y;
        line(x,y,tx,ty,2,GOLD);
        disk(tx,ty,5,GOLD);
    }
}

SDL_Keycode helm_select(App *a) {
    if (preflight(a))
        return console_hit(a, 800 + a->helm.dx, 450 + a->helm.dy);
    int i = helm_focus(a);
    if (i < 0 && (a->grip = grip_focus(a))) {
        a->drag_x = a->drag_y = 0;
        audio_event(SOUND_ROCKER);
        return 0;
    }
    if (i < 0)
        return console_hit(a, 800 + a->helm.dx, 450 + a->helm.dy);
    a->helm.pressed = i + 1;
    a->helm.pressed_at = a->time;
    audio_event(SOUND_ROCKER);
    return actions[i].key;
}
// Keep the tooltip outside the whole active instrument, including the
// switch row, even when a pitched or zoomed view skews its silhouette.
static float tooltip_top(const App *a, int id, float y) {
    float upper = y - 44, lower = y + 39;
    if (id < 25) {
        Mount m = instrument(id < 20 ? id / 4 : id - 20);
        Eye e = eye(a);
        for (int i = 0; i < 4; ++i) {
            float dx = (i & 1 ? 1 : -1) * (.5f * m.width + .032f);
            float dy = i & 2 ? .5f * m.height + .04f : -.5f * m.height - .107f;
            Vec p = mounted(m, dx, dy, -.02f);
            float z = e.s * p.x + e.c * (p.z - 3), h = p.y - 1.62f;
            float py = 450 - e.f * (e.p * h - e.q * z) / fmaxf(.05f, e.p * z + e.q * h);
            upper = fminf(upper, py - 12);
            lower = fmaxf(lower, py + 12);
        }
    }
    if (lower < 770 && (id < 20 || upper < 55))
        return lower;
    if (upper >= 55)
        return upper - 40;
    return y > 411 ? 14 : 766;
}

void helm_draw(const App *a) {
    if (a->p.view != 1)
        return;
    float x = 800 + a->helm.dx, y = 450 + a->helm.dy;
    int i = helm_focus(a);
    int grip = a->grip ? a->grip : i < 0 ? grip_focus(a) : 0;
    bool hot = grip || i >= 0 || a->console.hover;
    Color color = hot ? GOLD : AQUA;
    if (a->helm.hand) {
        line(1110, 900, x, y, 3, 0x49dcff36);
        line(1110, 900, x, y, 1, 0xbdffff9a);
    }
    ring(x, y, hot ? 11 : 6, 1.6f, color);
    disk(x, y, 2, color);
    if (grip) {
        grip_hint(a, grip, x, y);
        return;
    }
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
          top = tooltip_top(a, i, y);
    box(l, top, width, 40, 0x061624e9);
    box(l, top, 3, 40, GOLD);
    text(l + 18, top + 8, 18, 0xedffffff, label);
    line(x, y + (top < y ? -14 : 14), l + width / 2, top + (top < y ? 40 : 0), 1.3f, GOLD);
}
static bool verify_pixel(const App *a, int side, float u, float v, float x, float y) {
    int first = used;
    box(u, v, 1, 1, 0xffffffff);
    glass_project(a, side, first);
    if (used == first)
        return false;
    Vertex sample = batch[first];
    used = first;
    float h, k;
    if (!glass_uv(a, side, sample.x, sample.y, &h, &k) || fabsf(h - u) > .01f || fabsf(k - v) > .01f)
        return false;
    if (x < 0)
        return sample.x >= 10 && sample.x <= 1590 && sample.y >= 10 && sample.y <= 890;
    return fabsf(x - sample.x) < 1 && fabsf(y - sample.y) < 1;
}
static bool verify_angles(void) {
    App a = {.page = FLIGHT, .p.view = 1, .p.wrist_mission = 1, .p.deal = 1, .bounty.price = 1};
    for (int side = 0; side < 3; ++side) {
        a.console.travel[side] = 1;
        a.p.hud_orbit[side] = 180;
        for (int j = 0; j < 8; ++j) {
            a.p.hud_yaw[side] = j & 1 ? 30 : -30;
            a.p.hud_pitch[side] = j & 2 ? 30 : -30;
            a.p.hud_roll[side] = j & 4 ? 30 : -30;
            // Fixed view ignores orbit. All four corners must remain visible
            // even with an extreme saved offset and the longest mission leaf.
            for (int f = 0; f < 2; ++f) {
                a.g.focal = f ? 1011 : 482;
                a.p.hud_x[side] = j & 1 ? -1450 : 1450;
                a.p.hud_y[side] = j & 2 ? 850 : -850;
                float top = side == 2 ? -wrist_height(&a) : 0;
                for (int k = 0; k < 4; ++k)
                    if (!verify_pixel(&a, side, k & 1 ? 1 : 459,
                                      k & 2 ? top + 1 : side == 2 ? 259 : 551, -1, -1))
                        return false;
            }
            // Orbit behind the pilot, then turn and drag a point off-centre.
            a.free_look = true;
            a.g.focal = 730;
            a.look_yaw = 0;
            int first = used;
            box(220, 81, 1, 1, 0xffffffff);
            glass_project(&a, side, first);
            bool hidden = used == first;
            used = first;
            if (!hidden)
                return false;
            a.look_yaw = 180 * rad;
            float row = side == 2 ? 95 : 247;
            glass_move(&a, side, 201, row, 788, 427);
            if (!verify_pixel(&a, side, 201, row, 788, 427))
                return false;
            a.free_look = false;
        }
    }
    // At +90 degrees the side panel faces a walker on the seat's left.
    a.walk = (Walk){.active = true, .x = -.4f, .z = 3, .yaw = 90 * rad};
    a.p.hud_orbit[0] = 90;
    glass_move(&a, 0, 171, 190, 722, 420);
    return verify_pixel(&a, 0, 171, 190, 722, 420);
}
int helm_test(void) {
    if (!verify_angles())
        return 1;
    App hands = {.free_look = true, .p.view = 1, .p.sensitivity = 5};
    Vec points[] = {{-.25f, -.47f, .36f}, {.245f, -.43f, .357f},
                    {-.087f, -1.1f, .565f}, {.087f, -1.1f, .565f}};
    for (int i = 0; i < 4; i++) {
        Vec p = points[i];
        hands.look_yaw = atan2f(p.x, p.z);
        hands.look_pitch = atan2f(p.y, hypotf(p.x, p.z));
        if (helm_select(&hands) || hands.grip != i + 1)
            return 1;
        Input input = {0};
        helm_drag(&hands, &input, 150, -150);
        if (input.fire || input.throttle != (i == 0) || input.turn != (i == 1) ||
            input.lift != (i == 1) || input.bank != (i == 2) - (i == 3))
            return 1;
    }
    App a = {.free_look = true, .p.view = 1};
    for (int n = 0; n < 25; n++) {
        Vec aim = helm_target(n);
        a.look_yaw = atan2f(aim.x, aim.z);
        a.look_pitch = atan2f(aim.y, hypotf(aim.x, aim.z));
        if (helm_focus(&a) != n || helm_select(&a) != actions[n].key)
            return 1;
    }
    // The two outer consoles are viewed obliquely from the seat.
    // Project all switches back into the pointer plane, not just its centre.
    for (int side = -1; side <= 1; side += 2) {
        a.look_yaw = side * 1.08f;
        a.look_pitch = -.625f;
        for (int j = 0; j < 4; j++) {
            int id = (side < 0 ? 0 : 16) + j;
            Vec target = helm_target(id);
            Eye e = eye(&a);
            float z = e.s * target.x + e.c * target.z, depth = e.p * z + e.q * target.y;
            a.helm.dx = e.f * (e.c * target.x - e.s * target.z) / depth;
            a.helm.dy = e.f * (e.q * z - e.p * target.y) / depth;
            if (helm_focus(&a) != id || helm_select(&a) != actions[id].key)
                return 1;
        }
    }
    a.helm.dx = a.helm.dy = 0;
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
    // Aim from an offset aisle position at exactly the same physical pixel
    // at two magnifications. The panel must not follow the observer.
    a.g.focal = 730;
    Glass b = glass(&a, 0, glass_rotation(&a, 0));
    a.walk = (Walk){.active = true, .x = .67f, .z = 1.3f, .bob = .024f};
    float dx = b.x - a.walk.x, dy = b.y - a.walk.bob, dz = b.z + 3 - a.walk.z;
    a.walk.yaw = atan2f(dx, dz);
    a.walk.pitch = atan2f(dy, hypotf(dx, dz));
    int before = used;
    for (int zoom = 0; zoom < 2; ++zoom) {
        a.walk.zoom = zoom;
        a.g.focal = 730 * (1 + zoom);
        box(230, b.half, 1, 1, 0xffffffff);
        glass_project(&a, 0, before);
        bool centered = used > before && fabsf(batch[before].x - 800) < .01f &&
                        fabsf(batch[before].y - 450) < .01f &&
                        fabsf(batch[before].u + 2 + hypotf(dy, hypotf(dx, dz))) < .001f;
        used = before;
        if (!centered)
            return 1;
    }
    glass_move(&a, 0, 230, b.half, 902, 410);
    float u, v;
    if (!glass_uv(&a, 0, 902, 410, &u, &v) || fabsf(u - 230) > 1 || fabsf(v - b.half) > 1)
        return 1;
    a.walk = (Walk){.active = true, .z = 5, .yaw = 3.14159265f};
    box(230, b.half, 1, 1, 0xffffffff);
    glass_project(&a, 0, before);
    if (used != before)
        return 1;
    // Carry a dragged wrist pixel through the ship, station, and yard.
    // Neither the world camera nor the flight panels can move it.
    a.console.travel[2] = 1;
    a.p.wrist_mission = 1;
    a.page = FLIGHT;
    for (int room = 0; room < 3; ++room) {
        a.walk = (Walk){.active = true, .station = room != 0, .yard = room == 2,
                        .x = 3 - room, .z = -8 + room, .bob = .02f * room,
                        .yaw = 3.1f - room, .pitch = -.95f + room, .zoom = .5f * room};
        a.g.focal = (500 + 200 * room) * (1 + a.walk.zoom);
        a.console.travel[0] = room == 1;
        a.p.hud_orbit[2] = -180 + room * 180;
        if (!room)
            glass_move(&a, 2, 255, 22, 481, 420);
        box(255, 22, 1, 1, 0xffffffff);
        glass_project(&a, 2, before);
        bool fixed = used > before && fabsf(batch[before].x - 481) < 1 &&
                     fabsf(batch[before].y - 420) < 1;
        used = before;
        if (!fixed || !glass_uv(&a, 2, 481, 420, &u, &v) ||
            fabsf(u - 255) > 1 || fabsf(v - 22) > 1)
            return 1;
    }
    return 0;
}
