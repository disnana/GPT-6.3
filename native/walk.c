#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(jp, en) (english ? (en) : (jp))
#define AQUA 0x6cf3eaff
#define GOLD 0xffc879ff
#define WHITE 0xe9f6ffff
#define DIM 0xa2bbd4ff
#define INK 0x031325da
#define PI_F 3.141592654f

typedef struct {
    float x, z;
    int op;
    const char *jp, *en;
} Console;

enum { SEAT = -1, DOOR = -2 };
static const Console consoles[] = {
    {0, 4.4f, SEAT, "操縦席", "Helm"},  {-2.8f, 0, 4, "動力炉", "Reactor"}, {2.8f, 0, 7, "航法", "Nav"},
    {0, -4.9f, DOOR, "連絡口", "Dock"}, {0, -10.9f, DOOR, "自機", "Ship"},  {-7.4f, -3, 3, "交易所", "Trade"},
    {-7.4f, 5, 1, "ギルド", "Guild"},   {7.4f, -3, 2, "格納庫", "Fleet"},   {7.4f, 5, 6, "居住区", "Crew"},
};

static float console_z(const Console *c, float extra) { return c->z - (c == &consoles[3] ? extra : 0); }
static const Console *focus(const App *a) {
    const Walk *w = &a->walk;
    float extra = deck_extension(a->p.model);
    float nearest = 2.2f;
    const Console *best = NULL;
    for (int i = w->station ? 4 : 0; i < (w->station ? 9 : 4); ++i) {
        const Console *c = &consoles[i];
        // Both doorway prompts point aft in local space. Suppress the return
        // prompt until the pilot actually turns back across the threshold.
        if (c->op == DOOR && cosf(w->yaw) > -.55f)
            continue;
        float x = c->x - w->x, z = console_z(c, extra) - w->z, d = hypotf(x, z);
        if (d <= nearest && (d < .35f || x * sinf(w->yaw) + z * cosf(w->yaw) > .55f * d)) {
            best = c;
            nearest = d;
        }
    }
    return best;
}

void walk_enter(App *a, bool docked) {
    a->walk = (Walk){.active = true, .docked = docked, .z = 3};
    a->notice_until = 0;
}

static void move(Walk *w, float extra, float forward, float strafe, float dt, float motion) {
    float s = sinf(w->yaw), c = cosf(w->yaw);
    float blend = w->station ? SDL_clamp((w->z + 10.9f) * .5f, 0, 1) : 0;
    float speed = 3.7f + 1.3f * blend * blend * (3 - 2 * blend);
    speed *= 1 + .65f * w->pace;
    float step = dt * speed / fmaxf(1, hypotf(forward, strafe));
    float wall = w->station ? 7.f : 2.35f;
    float seam = w->station ? -10.9f : -5.f - extra;
    float rear = seam + (w->station ? 1.f : .48f);
    float x = SDL_clamp(w->x + (s * forward + c * strafe) * step, -wall, wall);
    float z = w->z + (c * forward - s * strafe) * step;
    // The bridge narrows at its aft machinery bulkhead. Slide along
    // the wall until clear instead of snapping the pilot to the aisle.
    if (extra && !w->station) {
        if (w->z < -4.36f)
            x = SDL_clamp(x, -1.29f, 1.29f);
        if (fabsf(x) > 1.29f)
            z = fmaxf(z, -4.36f);
    }
    // The two room frames share a sill and differ by half a turn. Preserve
    // lateral displacement, view direction, and the remainder of this step.
    bool doorway = w->docked && fabsf(x) < 1.15f;
    if (w->z < rear && !doorway && w->docked) {
        x = SDL_clamp(x, -1.149f, 1.149f);
        doorway = true;
    }
    z = SDL_clamp(z, doorway ? seam - step : rear, w->station ? 10.45f : 3.02f);
    // Use actual displacement so pushing against a wall cannot sustain a run.
    float travel = hypotf(x - w->x, z - w->z);
    bool running = w->sprint && travel > dt * .1f;
    w->pace += (running - w->pace) * (1 - expf(-dt * (running ? 8 : 13)));
    // Normalized phase keeps footfalls continuous when gait or surface changes.
    float stride = (1.27f + .28f * blend) * (1 + .34f * w->pace);
    w->stride += travel / stride;
    if (w->stride >= 1) {
        audio_event((w->station ? SOUND_PORT_L : SOUND_DECK_L) + !w->left_foot);
        w->left_foot = !w->left_foot;
        w->stride -= 1;
    }
    float bob = -.026f * motion * w->pace * cosf(w->stride * 2 * PI_F) / (1 + w->zoom);
    w->bob += (bob - w->bob) * (1 - expf(-dt * 24));
    w->x = x;
    w->z = z;
    if (doorway && w->z < seam) {
        w->x = -w->x;
        w->z = -15.9f - extra - w->z;
        w->yaw = remainderf(w->yaw + PI_F, 2 * PI_F);
        w->station = !w->station;
        audio_event(SOUND_SEAL);
    }
}

void walk_tick(App *a, float dx, float dy, float forward, float strafe, float dt) {
    Walk *w = &a->walk;
    if (!w->active || a->op)
        return;
    float gain = .0013f + .0003f * SDL_clamp(a->p.sensitivity, 1, 10);
    gain /= 1 + w->zoom;
    w->yaw = remainderf(w->yaw + dx * gain, 2 * PI_F);
    w->pitch = SDL_clamp(w->pitch - dy * gain, -1.28f, 1.28f);
    while (dt > 0) {
        float step = fminf(dt, 1.f / 60.f);
        move(w, deck_extension(a->p.model), forward, strafe, step, a->p.motion * .1f);
        dt -= step;
    }
}

void walk_key(App *a, SDL_Keycode key) {
    Walk *w = &a->walk;
    if (!w->active || a->op)
        return;
    if (key == SDLK_ESCAPE && !w->station) {
        w->active = false;
        return;
    }
    const Console *c = key == SDLK_ESCAPE ? &consoles[4] : focus(a);
    if ((key != SDLK_ESCAPE && key != SDLK_e) || !c)
        return;
    if (c->op != DOOR)
        audio_event(SOUND_PANEL);
    if (c->op == SEAT) {
        w->active = false;
    } else if (c->op == DOOR) {
        if (w->docked) {
            w->yaw = atan2f(-w->x, console_z(c, deck_extension(a->p.model)) - w->z - .3f);
            w->pitch = 0;
        }
    } else if (w->docked) {
        open_ops(a, c->op);
    } else if (c->op == 4) {
        step_game(&a->g, (Input){.action = 3}, 0);
    } else if (c->op == 7) {
        market_key(a, SDLK_p);
    }
}

static void center(float x, float y, int size, Color color, const char *s) {
    text(x - measure(size, s) * .5f, y, size, color, s);
}

static void plan(const App *a, const Console *selected) {
    const Walk *w = &a->walk;
    float extra = w->station ? 0 : deck_extension(a->p.model);
    const float cx = 1438, k = w->station ? 8.f : 170.f / (10 + extra), cy = 148 - extra * .5f * k;
    float x = (w->station ? 8.f : 3.2f) * k, y = (w->station ? 11.f : 5.f) * k;
    box(1320, 38, 236, 220, INK);
    box(cx - x, cy - y, 2 * x, 2 * y, 0x133554b0);
    box(cx - x, cy - y, 2 * x, 1, DIM);
    box(cx - x, cy + y, 2 * x, 1, DIM);
    box(cx - x, cy - y, 1, 2 * y, DIM);
    box(cx + x, cy - y, 1, 2 * y, DIM);
    if (extra > 0) {
        float half = 1.55f * k;
        box(cx - half, cy + y, 2 * half, extra * k, 0x245465ff);
        box(cx - half, cy + y + extra * k, 2 * half, 1, DIM);
    }
    for (int i = w->station ? 4 : 0; i < (w->station ? 9 : 4); i++) {
        const Console *c = &consoles[i];
        float px = cx + c->x * k, py = cy - console_z(c, extra) * k;
        Color ink = c == selected ? GOLD : WHITE;
        disk(px, py, 3.5f, ink);
        const char *name = L(c->jp, c->en);
        if (c->x < 0)
            text(px - measure(14, name) - 7, py - 10, 14, ink, name);
        else if (c->x > 0)
            text(px + 7, py - 10, 14, ink, name);
        else
            center(px, py + (c->z > 0 ? -23 : 4), 14, ink, name);
    }
    float px = cx + w->x * k, py = cy - w->z * k, s = sinf(w->yaw), c = cosf(w->yaw);
    tri(px + 11 * s, py - 11 * c, px - 5 * s + 5 * c, py + 5 * c + 5 * s, px - 5 * s - 5 * c,
        py + 5 * c - 5 * s, AQUA);
}

void walk_hud(App *a) {
    const Walk *w = &a->walk;
    if (!w->active || a->op)
        return;
    const Console *c = focus(a);
    plan(a, c);
    box(46, 40, 368, 79, INK);
    box(46, 40, 3, 79, AQUA);
    text(65, 49, 20, AQUA,
         w->station ? L("港湾ステーション", "HAVEN   /   Concourse")
                    : L("船内デッキ", "Ship   /   Flight deck"));
    text(65, 84, 16, DIM,
         w->docked ? L("停泊中   /   連絡口 開放", "Docked   /   Airlock open")
                   : L("航行中   /   一時停止", "In flight   /   Simulation paused"));
    ring(800, 450, c ? 7 : 5, 1.5f, c ? GOLD : WHITE);
    disk(800, 450, 1.5f, WHITE);
    if (c) {
        char msg[160];
        if (c->op == DOOR) {
            const char *label = !w->docked   ? L("航行中は開放できません", "Airlock sealed in flight")
                                : w->station ? L("W   自機へ戻る", "W   Board ship")
                                             : L("W   港に降りる", "W   Enter station");
            snprintf(msg, sizeof msg, "%s", label);
        } else if (!w->docked && c->op == 4) {
            const char *modes[] = {L("均等", "Balanced"), L("推進", "Drive"), L("冷却", "Cooling"),
                                   L("防壁", "Shield")};
            snprintf(msg, sizeof msg, L("E   電力配分を変更    /    現在 %s", "E   Cycle power    /    %s"),
                     modes[a->g.priority]);
        } else if (!w->docked && c->op == 7) {
            snprintf(msg, sizeof msg, "%s",
                     a->nav == 1 ? L("E   港への自動航行を解除", "E   Cancel HAVEN approach")
                                 : L("E   港への自動航行を設定", "E   Set HAVEN approach"));
        } else {
            snprintf(msg, sizeof msg, "E    /    %s",
                     c->op == 4   ? L("機体を改装", "Upgrade modules")
                     : c->op == 7 ? L("星図を開く", "Open star chart")
                                  : L(c->jp, c->en));
        }
        float width = measure(21, msg) + 46;
        box(800 - width / 2, 725, width, 49, INK);
        center(800, 736, 21, GOLD, msg);
    }
    const char *help =
        w->station
            ? L("WASD   移動     Shift   走る     Ctrl   拡大     E / 左クリック   使用     ESC   自機を向く",
                "WASD   Move      Shift   Run      Ctrl   Zoom      E / LMB   Use      ESC   Face ship")
            : L("WASD   移動     Shift   走る     Ctrl   拡大     E / 左クリック   使用     ESC   操縦席へ",
                "WASD   Move      Shift   Run      Ctrl   Zoom      E / LMB   Use      ESC   Return to seat");
    float width = measure(17, help) + 42;
    box(800 - width / 2, 816, width, 40, INK);
    center(800, 824, 17, WHITE, help);
}

int walk_test(void) {
    App a = {.preview = true, .page = HOME};
    Walk *w = &a.walk;
    for (int i = 0; i < 5; i++) {
        a.p.model = i;
        float extra = deck_extension(i);
        walk_enter(&a, true);
        w->yaw = PI_F;
        walk_tick(&a, 0, 0, 1, 0, (7.94f + extra) / 3.7f);
        if (w->station || focus(&a) != &consoles[3])
            return 1;
        walk_tick(&a, 0, 0, 1, 0, .03f);
        if (!w->station || fabsf(w->z + 10.849f) > .005f)
            return 1;
        walk_tick(&a, 0, 0, -1, 0, .03f);
        if (w->station || fabsf(w->z + 4.94f + extra) > .005f)
            return 1;
        walk_enter(&a, false);
        walk_tick(&a, 0, 0, -1, 0, 7);
        if (w->station || fabsf(w->z + 4.52f + extra) > .005f)
            return 1;
    }
    a.p.model = 2;
    a.p.motion = 10;
    walk_enter(&a, true);
    w->sprint = true;
    w->yaw = PI_F;
    walk_tick(&a, 0, 0, 1, 0, .1f);
    if (w->pace < .4f || w->pace > .7f || w->z >= 2.63f || w->z < 2.38f)
        return 1;
    walk_tick(&a, 0, 0, 1, 0, 3.4f);
    if (!w->station || w->pace < .99f || fabsf(w->bob) > .026f)
        return 1;
    walk_tick(&a, 0, 0, -1, 0, .45f);
    if (w->station || w->z < -17 || w->z > -14)
        return 1;
    w->sprint = false;
    walk_tick(&a, 0, 0, 0, 0, .6f);
    if (w->pace > .001f || fabsf(w->bob) > .001f)
        return 1;
    walk_enter(&a, false);
    a.p.motion = 0;
    w->sprint = true;
    walk_tick(&a, 0, 0, -1, 0, 3);
    if (w->bob || w->pace < .99f)
        return 1;
    walk_tick(&a, 0, 0, -1, 0, 1);
    if (w->station || w->pace > .001f || fabsf(w->z + 16.52f) > .005f)
        return 1;
    a.p.model = 1;
    walk_enter(&a, true);
    walk_key(&a, SDLK_e);
    if (w->active)
        return 1;
    walk_enter(&a, true);
    walk_tick(&a, 10, -40, 0, 0, .01f);
    if (w->yaw <= 0 || w->pitch <= 0)
        return 1;
    w->z = -4.99f;
    w->yaw = PI_F;
    if (focus(&a) != &consoles[3])
        return 1;
    walk_tick(&a, 0, 0, 1, 0, .01f);
    if (!w->station || focus(&a))
        return 1;
    w->yaw = PI_F;
    if (focus(&a) != &consoles[4])
        return 1;
    walk_enter(&a, true);
    // Cross the same sill off-centre in both directions, including overshoot.
    w->x = .6f;
    w->z = -4.98f;
    w->yaw = PI_F;
    walk_tick(&a, 0, 0, 1, 0, .01f);
    if (!w->station || fabsf(w->x + .6f) > .001f || fabsf(w->z + 10.883f) > .002f || cosf(w->yaw) < .999f)
        return 1;
    walk_tick(&a, 0, 0, -1, 0, .01f);
    if (w->station || fabsf(w->x - .6f) > .001f || fabsf(w->z + 4.980f) > .002f)
        return 1;
    w->x = 2;
    w->z = -4;
    walk_tick(&a, 0, 0, 1, 0, .5f);
    if (w->station || w->z < -4.6f)
        return 1;
    for (int i = 1; i < 9; i++) {
        const Console *c = &consoles[i];
        if (c->op == DOOR)
            continue;
        w->station = i >= 4;
        w->z = c->z;
        w->x = c->x * .78f;
        w->yaw = c->x > 0 ? PI_F / 2 : -PI_F / 2;
        walk_key(&a, SDLK_e);
        if (a.op != c->op)
            return 1;
        float before = w->x;
        walk_tick(&a, 0, 0, 1, 0, .05f);
        if (w->x != before)
            return 1;
        a.op = 0;
    }
    walk_key(&a, SDLK_ESCAPE);
    if (!w->active || !w->station || cosf(w->yaw) >= 0)
        return 1;
    a.page = FLIGHT;
    start_game(&a.g, 0, 0);
    walk_enter(&a, false);
    walk_tick(&a, 0, 0, -1, 0, 3);
    if (w->station || w->z < -4.6f)
        return 1;
    w->z = 0;
    w->x = -1.7f;
    w->yaw = -PI_F / 2;
    walk_key(&a, SDLK_e);
    if (a.g.priority != 1 || a.op)
        return 1;
    w->x = 1.7f;
    w->yaw = PI_F / 2;
    walk_key(&a, SDLK_e);
    if (a.nav != 1 || a.op)
        return 1;
    walk_key(&a, SDLK_ESCAPE);
    return w->active;
}
