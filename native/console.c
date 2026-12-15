#include "interior.h"
#include <math.h>
#include <stdio.h>
#define L(j, e) (english ? (e) : (j))
#define A 0x67f7efff
#define G 0xffc268ff
#define W 0xe8f6ffff
#define D 0x9fbad2ff
#define B 0x86c3ffff
static const SDL_Keycode keys[] = {SDLK_TAB, SDLK_m, SDLK_l, SDLK_t, SDLK_j, SDLK_p};
static const SDL_Keycode toggle[] = {SDLK_LEFTBRACKET, SDLK_RIGHTBRACKET};

static void center(float x, float y, int size, Color c, const char *s) {
    text(x - measure(size, s) * .5f, y, size, c, s);
}

void telemetry_sample(App *a) {
    Telemetry *t = &a->tele;
    const Game *g = &a->g;
    if (t->count && g->time < t->time)
        return;
    int i = t->next;
    t->energy[i] = g->energy;
    t->heat[i] = g->heat;
    t->shield[i] = g->shield;
    t->next = (i + 1) % 100;
    t->count = SDL_min(100, t->count + 1);
    t->time = fmaxf(t->time + .1f, g->time + .001f);
}
bool wrist_mission_active(const App *a) {
    if (a->cruising || preflight(a) || !a->p.wrist_mission || a->page != FLIGHT)
        return false;
    if (a->walk.active)
        return (a->console.mask & 4) || a->console.travel[2] > 0;
    return a->p.view == 1 && !a->aft_view && !a->front_view && !a->cinematic;
}
void console_tick(App *a, float dt) {
    ConsoleState *c = &a->console;
    bool show = wrist_mission_active(a);
    // Walking past the airlock is not a change of seated camera. Preserve the
    // pilot's open/closed choice, including a manually retracted mission leaf.
    if (!a->walk.active && show != c->wrist_auto) {
        if (show) {
            c->wrist_manual = (c->mask & 4) != 0;
            c->mask |= 4;
        } else if (!c->wrist_manual) {
            c->mask &= ~4;
            c->travel[2] = 0;
            c->hover = 0;
        }
        c->wrist_auto = show;
    }
    c->spring = fmaxf(0, c->spring - dt);
    for (int i = 0; i < 3; i++) {
        float v = c->travel[i];
        bool visible = c->mask & (1 << i);
        c->travel[i] = SDL_clamp(v + dt * (visible ? 5.f : -6.5f), 0, 1);
    }
}
static void reset_panel(Profile *p, int i) {
    p->hud_x[i] = p->hud_y[i] = p->hud_orbit[i] = 0;
    p->hud_yaw[i] = p->hud_pitch[i] = p->hud_roll[i] = 0;
}

static int adjustable(const App *a) {
    if (preflight(a) || (a->walk.active && (a->walk.station || a->walk.yard || a->page != FLIGHT)))
        return a->console.mask & 4;
    return a->console.mask;
}
// F1 may latch the pointer for navigation without entering layout mode.
// Only an explicit layout toggle enables both toolbar drawing and picking.
bool console_editing(const App *a) {
    return a->console.layout &&
           (a->walk.active || a->page == FLIGHT) && !a->op && !a->crew.open &&
           !a->crew.orders && !a->cinematic && adjustable(a);
}
static bool orbit_view(const App *a) {
    return a->free_look && a->p.view == 1 && !a->walk.active && !preflight(a);
}
static int editing_panel(const App *a) {
    int mask = adjustable(a), top = a->console.front;
    if (top && (mask & (1 << (top - 1))))
        return top - 1;
    return mask & 4 ? 2 : mask & 1 ? 0 : 1;
}
enum { TRACK = 415, SPACING = 243, SPAN = 204 };
static void adjust_panel(App *a, int axis, float x) {
    int i = editing_panel(a);
    Profile *p = &a->p;
    int *values[] = {p->hud_yaw, p->hud_pitch, p->hud_roll, p->hud_orbit};
    float position = (x - TRACK - SPACING * axis) / SPAN;
    int value = (int)roundf(SDL_clamp(2 * position - 1, -1, 1) * (axis == 3 ? 180 : 30));
    if (axis == 3) {
        if (!orbit_view(a))
            return;
        // Keep the chosen panel in view while the pilot sweeps it around the seat.
        a->look_yaw = remainderf(a->look_yaw + (value - p->hud_orbit[i]) * .017453293f, 6.2831853f);
    }
    values[axis][i] = value;
}
static bool on_toolbar(const App *a, float x, float y) {
    return console_editing(a) && x >= 50 && x < 1550 && y >= 797 && y < 894;
}
static bool toolbar_grab(App *a, float x, float y) {
    if (!on_toolbar(a, x, y))
        return false;
    if (x >= 67 && x < 385) {
        int i = (int)(x - 67) / 106;
        if (adjustable(a) & (1 << i)) {
            a->console.front = i + 1;
            if (orbit_view(a)) {
                a->look_yaw = a->p.hud_orbit[i] * .017453293f;
                a->look_pitch = 0;
                a->helm.goal = 0;
            }
        }
    } else if (x >= 1393 && x < 1535) {
        reset_panel(&a->p, editing_panel(a));
        if (orbit_view(a))
            a->look_yaw = a->look_pitch = 0;
        save_profile(a);
        audio_event(SOUND_PANEL);
    } else if (x >= TRACK - 10 && x < TRACK + 4 * SPACING - 10) {
        int axis = (int)(x - TRACK + 10) / SPACING;
        if ((axis < 3 || orbit_view(a)) && x <= TRACK + axis * SPACING + SPAN + 10) {
            a->console.drag = 4 + axis;
            adjust_panel(a, axis, x);
        }
    }
    return true;
}
void console_toolbar(const App *a) {
    if (!console_editing(a))
        return;
    int i = editing_panel(a);
    const Profile *p = &a->p;
    const int values[] = {p->hud_yaw[i], p->hud_pitch[i], p->hud_roll[i], p->hud_orbit[i]};
    const char *tabs[] = {L("左", "Left"), L("右", "Right"), L("手元", "Wrist")};
    const char *labels[] = {L("左右", "Yaw"), L("上下", "Pitch"), L("回転", "Roll"), L("座席周り", "Orbit")};
    box(50, 797, 1500, 97, 0x031323fa);
    box(50, 797, 1500, 2, 0x63ebff8f);
    for (int k = 0; k < 3; k++) {
        float x = 67 + k * 106;
        box(x, 814, 99, 63, i == k ? 0x145260ff : 0x0d2339ff);
        center(x + 49, 832, 19, !(adjustable(a) & (1 << k)) ? 0x577285ff : i == k ? A : W, tabs[k]);
        if (i == k)
            box(x, 874, 99, 3, A);
    }
    for (int k = 0; k < 4; k++) {
        float x = TRACK + k * SPACING;
        bool enabled = k < 3 || orbit_view(a);
        Color tint = a->console.drag == k + 4 ? G : enabled ? A : D;
        text(x, 811, 18, tint, labels[k]);
        if (!enabled) {
            text(x, 850, 16, D, L("F6 → F4 で調整", "Use F6 then F4"));
            continue;
        }
        char value[24];
        snprintf(value, sizeof value, "%+d°", values[k]);
        text(x + SPAN - measure(19, value), 810, 19, W, value);
        float dx = SPAN * .5f * values[k] / (k == 3 ? 180 : 30);
        box(x, 860, SPAN, 4, 0x34516aff);
        box(x + SPAN / 2 - 1, 853, 2, 18, D);
        box(x + SPAN / 2 + fminf(0, dx), 860, fabsf(dx), 4, tint);
        disk(x + SPAN / 2 + dx, 862, 8, tint);
    }
    box(1393, 814, 142, 63, 0x16334bff);
    center(1464, 832, 18, W, L("初期化", "Reset"));
    if (orbit_view(a))
        ring(800 + a->helm.dx, 450 + a->helm.dy, 7, 2, A);
}

bool console_key(App *a, SDL_Keycode k) {
    ConsoleState *c = &a->console;
    int next = c->mask;
    if (k == SDLK_DELETE && next) {
        for (int i = 0; i < 3; ++i)
            reset_panel(&a->p, i);
        if (orbit_view(a))
            a->look_yaw = a->look_pitch = 0;
        c->drag = c->front = 0;
        save_profile(a);
        notify(a, L("パネルを初期位置に戻しました", "Panel positions reset"));
        return true;
    }
    if (k == SDLK_F1) {
        c->layout = false;
        next ^= 4;
    }
    else if (k >= SDLK_5 && k <= SDLK_8 && ((next & 4) || a->p.seat[2] == 3)) {
        a->g.priority = k - SDLK_5;
        c->pressed = 9 + a->g.priority;
        c->spring = .18f;
        audio_event(SOUND_ROCKER);
        return true;
    } else if (k == SDLK_k)
        next = (next & 3) ? (next & 4) : (next | 3);
    else if (k == toggle[0])
        next ^= 1;
    else if (k == toggle[1])
        next ^= 2;
    else {
        for (int i = 0; i < 6; i++)
            if (k == keys[i] && (c->mask & (1 << (i / 3)))) {
                c->pressed = i + 1;
                c->spring = .14f;
                audio_event(SOUND_ROCKER);
            }
        return false;
    }
    audio_event(next > c->mask ? SOUND_DEPLOY : SOUND_RETRACT);
    if (c->wrist_auto && !(next & 4))
        c->wrist_manual = false;
    console_drop(a);
    c->mask = next;
    c->hover = 0;
    a->cinematic = a->front_view = false;
    return true;
}
// Paint and hit-test the same stack. A panel body shields buttons behind it.
static int layer(const ConsoleState *c, int n) {
    int top = c->front ? c->front - 1 : 2;
    return n == 2 ? top : n + (n >= top);
}
static int surface(const App *a, float x, float y, float *u, float *v) {
    const ConsoleState *c = &a->console;
    // In the berth view only the wrist is drawn. Do not let a remembered
    // dash panel intercept an itinerary click, even if it was on top in flight.
    if (preflight(a))
        return (c->mask & 4) && c->travel[2] >= .99f && glass_uv(a, 2, x, y, u, v) ? 2 : -1;
    for (int n = 2; n >= 0; n--) {
        // The wearable is painted above the cabin, regardless of which
        // dash panel was most recently dragged.
        int i = a->walk.active ? n : layer(c, n);
        if (a->walk.active && i != 2 &&
            (a->page != FLIGHT || a->walk.station || a->walk.yard))
            continue;
        if (c->travel[i] > .1f && glass_uv(a, i, x, y, u, v))
            return c->travel[i] >= .99f && (c->mask & (1 << i)) ? i : -1;
    }
    return -1;
}
static bool header(const App *a, int i, float u, float v) {
    if (i == 2 && v < 0)
        return v < -wrist_height(a) + 50;
    return u < 390 && v >= 0 && v < (i == 2 ? 45 : 56);
}
void console_drop(App *a) {
    if (a->console.drag) {
        a->console.drag = 0;
        save_profile(a);
    }
}
void console_move(App *a, float x, float y) {
    ConsoleState *c = &a->console;
    if (c->drag > 3)
        adjust_panel(a, c->drag - 4, x);
    else if (c->drag)
        glass_move(a, c->drag - 1, c->grab_u, c->grab_v, x, y);
}
bool console_grab(App *a, float x, float y, bool reset) {
    if (toolbar_grab(a, x, y))
        return true;
    ConsoleState *c = &a->console;
    float u, v;
    int i = surface(a, x, y, &u, &v);
    if (i < 0 || !header(a, i, u, v) || (i == 2 && wrist_ops_hit(a, u, v)))
        return false;
    c->front = i + 1;
    c->hover = 14 + i;
    c->grab_u = u;
    c->grab_v = v;
    c->drag = i + 1;
    if (reset) {
        reset_panel(&a->p, i);
        if (orbit_view(a))
            a->look_yaw = a->look_pitch = 0;
        console_drop(a);
    }
    return true;
}
void glass_handle(const App *a, int id, float x, float y) {
    const ConsoleState *c = &a->console;
    Color ink = c->drag == id+1 ? G : c->hover == 14+id ? W : 0x89c6ddbf;
    for (int k = -1; k <= 1; k++)
        box(x, y + k*6, 32, 2, ink);
}
SDL_Keycode console_hit(App *a, float x, float y) {
    ConsoleState *c = &a->console;
    c->hover = 0;
    if (on_toolbar(a, x, y))
        return 0;
    float u, v;
    int i = surface(a, x, y, &u, &v);
    if (i < 0 || c->drag)
        return 0;
    // The operations tab shares the wrist title strip with the grab handle.
    if (i == 2) {
        SDL_Keycode key = wrist_ops_hit(a, u, v);
        if (key) {
            c->hover = key == SDLK_APP1 ? 33
                     : key >= SDLK_KP_MEMSTORE && key <= SDLK_KP_MEMDIVIDE ? 34 + key - SDLK_KP_MEMSTORE
                     : key == SDLK_F17 ? 23 : key == SDLK_INSERT ? 24
                     : key == SDLK_9   ? 25 : 26 + key - SDLK_F18;
            return key;
        }
    }
    if (header(a, i, u, v)) {
        c->hover = 14+i;
        return 0;
    }
    if (i == 2) {
        SDL_Keycode route = wrist_nav_hit(a, u, v);
        if (route) {
            c->hover = route == SDLK_b ? 20 : route == SDLK_h ? 22 : route == SDLK_SEMICOLON ? 21 : 17 + route - SDLK_F13;
            return route;
        }
        if (u >= 395 && v >= 0 && v < 56) {
            c->hover = 13;
            return SDLK_F1;
        }
        if (!preflight(a) && !((c->operations || c->recovery || c->link) && wrist_ops_available(a)) &&
            (!a->walk.active || a->page == FLIGHT) &&
            v >= 180 && v <= 246 && u >= 14 && u < 446) {
            int n = (int)((u - 14) / 108);
            c->hover = 9 + n;
            return SDLK_5 + n;
        }
    } else {
        if (u >= 390 && u <= 448 && v >= 8 && v <= 58) {
            c->hover = 7 + i;
            return toggle[i];
        }
        for (int j = 0; j < 3; j++)
            if (u >= 20 + 142 * j && u < 154 + 142 * j && v >= 475 && v <= 535) {
                c->hover = i * 3 + j + 1;
                return keys[c->hover - 1];
            }
    }
    return 0;
}
static void switch_draw(const App *a, float x, float y, int i) {
    const ConsoleState *c = &a->console;
    const Game *g = &a->g;
    const char *labels[] = {L("目標", "TARGET"), L("距離", "RANGE"), L("自動", "AUTO"),
                            L("配電", "POWER"),  L("給電", "FEED"),  L("帰港", "HAVEN")};
    const char *cap[] = {"TAB", "M", "L", "T", "J", "P"};
    bool needs[] = {g->hp < 100, g->boost < 100, g->heat > 0, g->shield < 100};
    bool state[] = {
        g->target >= 0, a->p.range != 3, g->assist, g->priority != 0, g->energy >= 40 && needs[g->priority],
        a->nav == 1};
    bool on = state[i], over = c->hover == i + 1, press = c->pressed == i + 1 && c->spring > 0;
    Color lamp = over ? W : i < 3 ? A : G;
    box(x, y, 134, 60, over ? lamp : 0x415468ff);
    box(x + 1, y + 1, 132, 58, 0x030914ff);
    y += press ? 7 : 2;
    box(x + 4, y, 126, 48, 0x111d2cff);
    box(x + 4, y, 126, 42, press ? 0x172436ff : over ? 0x425c73ff : 0x314355ff);
    box(x + 5, y, 124, 2, press ? 0x26384bff : 0x8296a6ff);
    box(x + 5, y + 23, 124, 18, 0x000c1a36);
    box(x + 12, y + 7, 31, 3, on || press ? lamp : 0x132030ff);
    if (on || press)
        glow(x + 27, y + 8, 28, (lamp & 0xffffff00) | 61);
    text(x + 12, y + 15, 16, lamp, cap[i]);
    center(x + 85, y + 12, 17, W, labels[i]);
    for (int n = 0; n < 3; n++)
        box(x + 46, y + 44 + n * 2, 42, 1, 0x4c6071ff);
}
static void panel(const App *a, int id, float x, float y, bool remote) {
    Color ink = id == 0 ? A : id == 1 ? G : B;
    if (remote) {
        box(x, y, 460, 552, 0x536a80ff);
        box(x + 2, y + 2, 456, 548, 0x07121eff);
    } else {
        box(x, y, 460, 552, 0x021526aa);
        for (int i = 0; i < 2; i++) {
            float edge = x + i * 460;
            box(edge - 1, y, 2, 552, (ink & 0xffffff00) | 158);
            box(x, y + i * 551, 460, 1, ink);
            for (int j = 0; j < 2; j++) {
                float m = y + j * 552;
                line(edge, m, edge + (1 - 2 * i) * 46, m, 4, ink);
                line(edge, m, edge, m + (1 - 2 * j) * 44, 4, ink);
                glow(edge, m, 46, (ink & 0xffffff00) | 89);
            }
        }
        for (int k = 0; k < 36; k++)
            box(x + 5, y + 73 + k * 11, k % 4 ? 3 : 7, 1, ink);
    }
    box(x + 9, y + 10, 442, 46, 0x182e42ff);
    box(x + 10, y + 10, 4, 46, ink);
    if (remote)
        box(x + 18, y + 63, 424, 404, 0x04101cff);
    else
        box(x + 20, y + 65, 420, 400, 0x05213a40);
    for (int j = 0; j < 20; j++)
        box(x + 21, y + 66 + 20 * j, 418, 1, 0x5083a21c);
    if (remote)
        for (int n = 0; n < 2; n++) {
            float sy = y + 7 + n * 538;
            disk(x + 7, sy, 4, 0x50667bff);
            disk(x + 453, sy, 4, 0x50667bff);
            for (int k = 0; k < 2; k++)
                line(x + 5 + 446 * k, sy + 2, x + 9 + 446 * k, sy - 2, 1.4f, 0x030a12ff);
        }
    text(x + 28, y + 19, 20, W,
         id == 0   ? L("索敵管制", "CONTACTS")
         : id == 1 ? L("動力管理", "REACTOR")
                   : L("機体診断", "AIRFRAME"));
    text(x + 178, y + 23, 14, ink,
         id == 0   ? "01    /    VECTOR"
         : id == 1 ? "03    /    FLUX"
                   : "02    /    FRAME");
    if (!remote) {
        glass_handle(a, id, x+334, y+32);
        bool lit = a->console.hover == 7 + id;
        box(x + 394, y + 15, 48, 36, lit ? G : 0x354d60ff);
        for (int j = -1; j <= 1; j += 2)
            line(x + 410, y + 33 - 8 * j, x + 426, y + 33 + 8 * j, 2, lit ? 0x061321ff : W);
    } else
        box(x + 410, y + 30, 23, 4, ink);
    if (id == 0)
        scope_draw(a, x + 20, y + 65);
    if (id == 1)
        systems_draw(a, x + 20, y + 65);
    if (id == 2)
        vector_draw(a, x + 20, y + 65);
    if (!remote)
        for (int j = 0; j < 3; j++)
            switch_draw(a, x + 20 + j * 142, y + 475, id * 3 + j);
    else {
        char s[128];
        if (id == 0)
            snprintf(s, sizeof s,
                     L("撃墜   %02d      /      救助   %02d", "KILLS   %02d      /      RESCUES   %02d"),
                     a->g.kills, a->g.rescued);
        if (id == 1)
            snprintf(
                s, sizeof s,
                L("熱量   %.0f%%      /      電力   %.0f EN", "HEAT   %.0f%%      /      POWER   %.0f EN"),
                a->g.heat, a->g.energy);
        if (id == 2)
            snprintf(
                s, sizeof s,
                L("装甲   %.0f      /      ブースト   %.0f%%", "ARMOR   %.0f      /      BOOST   %.0f%%"),
                a->g.armor, a->g.boost);
        center(x + 230, y + 490, 20, ink, s);
    }
}
static void projected_panels(const App *a) {
    const ConsoleState *c = &a->console;
    for (int n = 0; n < 3; n++) {
        int i = layer(c,n);
        if (i == 2) {
            if (!a->walk.active && c->travel[i] > 0)
                wrist_draw(a);
            continue;
        }
        float t = c->travel[i];
        if (t <= 0)
            continue;
        int start = used;
        panel(a, i, 0, 0, false);
        if (t < 1)
            box(18, 64 + 400 * t, 425, 2, A);
        glass_project(a, i, start);
    }
}

void console_deck(const App *a) {
    if (!a->walk.active || a->page != FLIGHT || a->walk.station || a->walk.yard || mesh_count >= MAX_MESHES)
        return;
    // Share the physical monitors' read-only depth test. The seat, bulkheads
    // and other equipment can occlude the glass without clipping its text.
    int first = used;
    projected_panels(a);
    if (used > first)
        meshes[mesh_count++] = (MeshRun){first, used - first, true};
}

void console_draw(const App *a) {
    const Game *g = &a->g;
    const ConsoleState *c = &a->console;
    bool deployed = c->travel[0] > 0 || c->travel[1] > 0;
    projected_panels(a);
    if (a->free_look)
        return;
    if (deployed) {
        box(510, 112, 580, 66, 0x031122ed);
        char s[128];
        snprintf(s, sizeof s,
                 L("船体 %.0f    防壁 %.0f    熱 %.0f    推力 %.0f",
                   "HULL %.0f    SHIELD %.0f    HEAT %.0f    BOOST %.0f"),
                 g->hp, g->shield, g->heat, g->boost);
        center(800, 117, 18, g->heat > 80 ? G : W, s);
        center(800, 147, 16, A,
               L("K  収納    - または ALT + 上端ドラッグ  移動    DEL  配置リセット",
                 "K   Close     - or ALT + Drag header   Move     DEL   Reset layout"));
    } else if (g->time < 8) {
        center(800, 114, 16, A,
               L("INS  戦闘AI    ENTER  着艦    9  指示    F1  手元    K  計器    F12  副画面",
                 "INS  AI    ENTER  Dock    9  Orders    F1  Palm    K  Panels    F12  Display"));
    }
    if (g->counter > 0) {
        box(650, 337, 300, 43, 0x031522ec);
        center(800, 343, 20, G, L("ジャスト回避   /   反撃", "PHASE    /    COUNTER"));
        box(650, 378, 200 * g->counter, 3, A);
        for (int i = -1; i <= 1; i += 2)
            for (int n = 0; n < 3; n++) {
                float x = 800 + i * (95 + 18 * n + 70 * powf(g->counter / 1.5f, 6));
                line(x, 450, x + i * 9, 439, 2, A);
                line(x, 450, x + i * 9, 461, 2, A);
            }
    } else {
        float t = evade_window(g);
        if (t <= 0)
            return;
        for (int sign = -1; sign <= 1; sign += 2) {
            float x = 800 + sign * (73 + 220 * t);
            line(x, 450, x + sign * 14, 433, 3, t > .2f ? W : G);
            line(x, 450, x + sign * 14, 467, 3, t > .2f ? W : G);
        }
        if (t > .2f)
            return;
        box(666, 341, 268, 42, 0x381a0afb);
        center(800, 347, 20, G, L("<    /    回避    /    >", "<    /    EVADE    /    >"));
    }
}
void repeater_draw(const App *a) {
    box(0, 0, 1600, 900, 0x020812ff);
    for (int i = 0; i < 40; i++)
        box(i * 42, 0, 1, 900, 0x65b2ed0e);
    for (int i = 0; i < 22; i++)
        box(0, i * 42, 1600, 1, 0x65b2ed0e);
    text(68, 51, 32, W, "STARFALL    /    FLIGHT LINK");
    bool live = a->page == FLIGHT && !(a->walk.active && a->walk.docked) && !a->op && !a->crew.open;
    bool sortie = a->page == FLIGHT || a->page == PAUSE || a->flight_settings;
    const char *status = live ? "LIVE" : sortie ? "HOLD" : "STANDBY";
    disk(1330, 77, 6, live ? A : G);
    text(1350, 61, 22, W, status);
    box(68, 120, 1464, 2, 0x355568ff);
    if (sortie) {
        crew_strip(a, true);
        panel(a, 0, 68, 166, true);
        panel(a, 2, 570, 166, true);
        panel(a, 1, 1072, 166, true);
        char b[160];
        snprintf(b, sizeof b, "T + %02d:%02d      /      0%d      /      %06d CR", (int)a->g.time / 60,
                 (int)a->g.time % 60, a->mission + 1, a->p.credits);
        text(68, 790, 23, A, b);
    } else {
        center(800, 372, 36, A, L("機体接続待機中", "AWAITING FLIGHT LINK"));
        center(800, 444, 24, D, L("出撃すると機体の情報を表示します", "Launch a sortie to stream telemetry"));
    }
    text(1270, 792, 19, D, L("F12    副画面を閉じる", "F12    Close display"));
}
static bool wrist_click_test(App *a, int u, int v, SDL_Keycode key) {
    int first = used;
    box(u, v, 1, 1, W);
    glass_project(a, 2, first);
    if (used <= first)
        return false;
    float x = roundf(batch[first].x), y = roundf(batch[first].y);
    used = first;
    return x >= 0 && x < 1600 && y >= 0 && y < 900 && !console_grab(a, x, y, false) &&
           console_hit(a, x, y) == key;
}

int console_test(void) {
    App a = {0};
    a.g.focal = 730;
    for (int i = 0; i < 130; i++) {
        a.g.time = i * .11f;
        a.g.heat = i % 100;
        telemetry_sample(&a);
    }
    if (a.tele.count != 100 || a.tele.next != 30 || a.tele.heat[29] != 29)
        return 1;
    console_key(&a, SDLK_k);
    console_tick(&a, .1f);
    if (console_hit(&a, 143, 659))
        return 1;
    console_tick(&a, .11f);
    if (console_hit(&a, 143, 659) != SDLK_TAB || console_hit(&a, 1116, 640) != SDLK_t)
        return 1;
    if (!console_key(&a, console_hit(&a, 1532, 188)) || a.console.mask != 1)
        return 1;
    if (console_key(&a, SDLK_ESCAPE) || a.console.mask != 1)
        return 1;
    console_key(&a, SDLK_k);
    console_tick(&a, .3f);
    if (a.console.mask || a.console.travel[0] || a.console.travel[1])
        return 1;
    console_key(&a, SDLK_F1);
    console_tick(&a, .25f);
    console_key(&a, SDLK_k);
    console_key(&a, SDLK_k);
    if (a.console.mask != 4)
        return 1;
    for (int n = 0; n < 4; n++) {
        int first = used;
        box(65 + 108 * n, 209, 1, 1, 0xffffffff);
        glass_project(&a, 2, first);
        SDL_Keycode k = console_hit(&a, batch[first].x, batch[first].y);
        used = first;
        if (k != SDLK_5 + n || !console_key(&a, k) || a.g.priority != n)
            return 1;
    }
    a.page = FLIGHT;
    a.p.view = a.p.wrist_mission = 1;
    a.g.focal = 730;
    console_tick(&a, .25f);
    console_key(&a, SDLK_LEFTBRACKET);
    console_tick(&a, .25f);
    if (!a.console.travel[2] || !a.console.travel[0])
        return 1;
    console_key(&a, SDLK_F1);
    console_tick(&a, .25f);
    if (!a.console.travel[0] || a.console.travel[2])
        return 1;
    console_key(&a, SDLK_F1);
    console_tick(&a, .25f);
    if (!a.console.travel[0] || !a.console.travel[2])
        return 1;
    // Text above the switch must not activate the close button through the glass.
    for (int i = 0; i < 2; i++) {
        int first = used;
        box(416, i ? 24 : -92, 1, 1, 0xffffffff);
        glass_project(&a, 2, first);
        float x = batch[first].x, y = batch[first].y, u, v;
        used = first;
        if (!glass_uv(&a, 2, x, y, &u, &v) || console_hit(&a, x, y) != (i ? SDLK_F1 : 0))
            return 1;
    }
    console_key(&a, SDLK_RIGHTBRACKET);
    console_tick(&a, .25f);
    for (int side = 0; side < 3; ++side) {
        // Follow the projected tab, and operate a button in its new location.
        float v = side == 2 ? -wrist_height(&a) + 20 : 30;
        int start = used;
        box(220, v, 1, 1, W);
        glass_project(&a, side, start);
        float x = batch[start].x, y = batch[start].y;
        used = start;
        if (!console_grab(&a, x, y, false) || a.console.drag != side + 1)
            return 1;
        x += side == 1 ? -58 : 58;
        y -= 35;
        console_move(&a, x, y);
        console_drop(&a);
        float u, h;
        if (!glass_uv(&a, side, x, y, &u, &h) || fabsf(u-220) > 2 || fabsf(h-v) > 2)
            return 1;
        box(70, side == 2 ? 206 : 510, 1, 1, W);
        glass_project(&a, side, start);
        SDL_Keycode action = console_hit(&a, batch[start].x, batch[start].y);
        used = start;
        if (action != (side == 2 ? SDLK_5 : keys[3*side]))
            return 1;
        if (!console_grab(&a, x, y, true) || a.console.drag || a.p.hud_x[side] || a.p.hud_y[side])
            return 1;
    }
    if (a.console.mask != 7)
        return 1;
    a.walk = (Walk){.active = true, .z = 3};
    console_tick(&a, .3f);
    if (!wrist_mission_active(&a) || a.console.mask != 7 || wrist_height(&a) <= 0)
        return 1;
    a.walk.station = true;
    console_tick(&a, .3f);
    if (!wrist_mission_active(&a) || a.console.mask != 7)
        return 1;
    a.console.front = 2;
    for (int i = 0; i < 3; i++) {
        a.walk.station = i != 0;
        a.walk.yard = i == 2;
        a.walk.yaw = 3.1f;
        a.walk.z = -6;
        int first = used;
        box(280, 205, 1, 1, W);
        glass_project(&a, 2, first);
        if (used <= first)
            return 1;
        float x = batch[first].x, y = batch[first].y;
        used = first;
        if (console_hit(&a, x, y) != SDLK_7)
            return 1;
        a.page = HOME;
        if (console_hit(&a, x, y))
            return 1;
        a.page = FLIGHT;
    }
    a.walk.station = a.walk.yard = false;
    console_key(&a, SDLK_F1);
    console_tick(&a, .3f);
    a.walk.active = false;
    console_tick(&a, .3f);
    if (a.console.mask != 3 || a.console.travel[2])
        return 1;
    // H must pick the same control on the seated glass and the wearable.
    a.cruising = true;
    a.console = (ConsoleState){.front = 3};
    console_key(&a, SDLK_F1);
    console_tick(&a, .3f);
    for (int deck = 0; deck < 2; ++deck) {
        a.walk.active = deck;
        int first = used;
        box(230, -44, 1, 1, W);
        glass_project(&a, 2, first);
        if (used <= first)
            return 1;
        float x = batch[first].x, y = batch[first].y;
        used = first;
        if (console_hit(&a, x, y) != SDLK_h || a.console.hover != 22)
            return 1;
        a.market.approach = true;
        if (console_hit(&a, x, y))
            return 1;
        a.market.approach = false;
    }
    // Verify projected preflight clicks with a dash panel still in front,
    // including a carried wrist at the home port before a sortie exists.
    const struct {
        int u, v;
        SDL_Keycode key;
    } picks[] = {{155, -192, SDLK_F13}, {155, -146, SDLK_F14}, {230, -44, SDLK_h},
                 {370, -44, SDLK_SEMICOLON}, {60, 204, 0}, {421, 24, SDLK_F1}};
    for (int mode = 0; mode < 3; ++mode) {
        a = (App){.page = mode == 2 ? HOME : FLIGHT, .cruising = mode != 2,
                  .market.moored = mode != 2, .voyage.route = 2, .p.view = 1,
                  .walk = {.active = mode != 0, .docked = mode != 0, .yaw = 2.8f},
                  .g.focal = 940, .console = {.mask = 3, .front = 2, .pointer = true}};
        a.p.hud_orbit[2] = 150;
        a.p.hud_roll[2] = 8;
        console_key(&a, SDLK_F1);
        console_tick(&a, .3f);
        a.console.latched = true;
        if (console_editing(&a) || toolbar_grab(&a, 1450, 840))
            return 1;
        a.console.pointer = true;
        if (on_toolbar(&a, 1450, 840))
            return 1;
        a.console.pointer = false;
        a.console.layout = true;
        if (!on_toolbar(&a, 1450, 840))
            return 1;
        a.console.layout = false;
        a.console.drag = 3;
        if (console_editing(&a))
            return 1;
        a.console.drag = 0;
        for (size_t i = 0; i < SDL_arraysize(picks); ++i)
            if (!wrist_click_test(&a, picks[i].u, picks[i].v, picks[i].key))
                return 1;
        a.voyage.route = 0;
        if (!wrist_click_test(&a, 370, -44, SDLK_SEMICOLON) ||
            !wrist_click_test(&a, 90, -44, SDLK_b) || !wrist_click_test(&a, 230, -44, 0))
            return 1;
        a.walk.hatch = .5f;
        if (!wrist_click_test(&a, 370, -44, 0))
            return 1;
    }
    // The tab must win over header dragging. The supplies replace the
    // power buttons, including the dead space between adjacent controls.
    const struct {
        int u, v;
        SDL_Keycode key;
        int hover;
    } ops[] = {{345, 24, SDLK_F17, 23}, {128, 84, SDLK_INSERT, 24}, {366, 84, SDLK_9, 25},
               {80, 205, SDLK_F18, 26}, {230, 205, SDLK_F19, 27}, {380, 205, SDLK_F20, 28},
               {158, 205, 0, 0}, {345, 24, SDLK_F17, 23}, {80, 205, SDLK_5, 9}};
    for (int deck = 0; deck < 2; ++deck) {
        a = (App){.page = FLIGHT, .cruising = true, .p.view = 1, .g.focal = 730,
                  .walk.active = deck, .p.stock = {1, 1, 1}};
        console_key(&a, SDLK_F1);
        console_tick(&a, .3f);
        if (!wrist_click_test(&a, 180, 22, SDLK_F21) || a.console.hover != 29)
            return 1;
        a.console.recovery = true;
        for (int slot = 0; slot < 3; slot++)
            if (!wrist_click_test(&a, 80 + slot * 145, 182, SDLK_F18 + slot))
                return 1;
        if (!wrist_click_test(&a, 158, 182, 0))
            return 1;
        for (int slot = 0; slot < 3; slot++)
            if (!wrist_click_test(&a, 80 + slot * 145, 221, SDLK_F22 + slot) || a.console.hover != 30 + slot)
                return 1;
        if (!wrist_click_test(&a, 95, 24, SDLK_APP1) || a.console.hover != 33 ||
            !link_key(&a, SDLK_APP1) || !a.console.link || a.console.recovery)
            return 1;
        for (int slot = 0; slot < 3; slot++) {
            if (!wrist_click_test(&a, 80 + slot * 145, 85, SDLK_KP_MEMSTORE + slot) ||
                !wrist_click_test(&a, 80 + slot * 145, 205, SDLK_KP_MEMSUBTRACT + slot))
                return 1;
        }
        if (!wrist_click_test(&a, 158, 205, 0) || !wrist_click_test(&a, 90, 140, SDLK_KP_MEMADD))
            return 1;
        a.p.credits = 50;
        a.g.hyper = 1;
        link_key(&a, SDLK_KP_MEMSUBTRACT);
        if (a.p.credits != 50 || a.p.stock[0] != 1)
            return 1;
        a.g.hyper = 0;
        link_key(&a, SDLK_KP_MEMSUBTRACT);
        link_key(&a, SDLK_KP_MEMSUBTRACT);
        if (a.p.credits != 0 || a.p.stock[0] != 2)
            return 1;
        a.p.stock[2] = 9;
        a.p.credits = 66;
        link_key(&a, SDLK_KP_MEMDIVIDE);
        link_key(&a, SDLK_KP_MEMMULTIPLY);
        if (a.p.credits != 30 || a.p.stock[2] != 9 || a.p.stock[1] != 2)
            return 1;
        a.g.unit_count = 3;
        a.g.units[0] = (Unit){.hp = 100, .kind = 2};
        a.g.units[1] = (Unit){.hp = 100, .pos.z = 100};
        a.g.units[2] = (Unit){.hp = 100, .pos.x = 50};
        link_key(&a, SDLK_KP_MEMSTORE);
        link_key(&a, SDLK_KP_MEMRECALL);
        link_key(&a, SDLK_KP_MEMCLEAR);
        if (a.g.formation != 1 || a.g.order != 1 || a.g.order_cd <= 0)
            return 1;
        a.g.order_cd = 0;
        link_key(&a, SDLK_KP_MEMCLEAR);
        if (a.g.order || a.g.order_active <= 0)
            return 1;
        link_key(&a, SDLK_KP_MEMADD);
        if (a.g.target != 2 || !link_key(&a, SDLK_APP1) || a.console.link ||
            link_key(&a, SDLK_KP_MEMDIVIDE))
            return 1;
        for (size_t i = 0; i < SDL_arraysize(ops); ++i) {
            if (!wrist_click_test(&a, ops[i].u, ops[i].v, ops[i].key) ||
                a.console.hover != ops[i].hover)
                return 1;
            if (ops[i].key == SDLK_F17)
                a.console.operations = !a.console.operations;
        }
    }
    return 0;
}
