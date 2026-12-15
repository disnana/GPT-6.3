#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(j, e) (english ? (e) : (j))
#define DARK 0x091723ffu
#define SEAL 0x172939ffu
#define METAL 0x425768ffu
#define EDGE 0x80949bffu
#define BONE 0xddd7c6ffu
#define LIGHT 0xecffffffu
#define WARM 0xffdb9bfeu
#define CYAN 0x70effffeu
#define ORANGE 0xffb35bfeu
#define LILAC 0xc9a1fffeu
#define WARN 0xff715afeu

// Seat ids match crew_owner. Berths are numbered from the lower port bunk.
enum { TACTICAL = 1, ENGINEERING, BERTH };
static const float desk_x = 1.91f, screen_z = 4.28f, bunk_z = -6.76f;
static int focus(const App *a) {
    const Walk *w = &a->walk;
    if (!w->active || w->station || w->yard || a->op || a->crew.open)
        return 0;
    float s = sinf(w->yaw), c = cosf(w->yaw);
    int side = w->x + s * 1.4f < 0 ? -1 : 1;
    float x = side * desk_x - w->x, z = screen_z - w->z;
    float d = hypotf(x, z);
    if (d < 2.52f && s * x + c * z > .89f * d && w->pitch > -.72f && w->pitch < .43f)
        return side > 0 ? TACTICAL : ENGINEERING;
    // Intersect the sight line with the open edge of the berth. Allow both
    // levels to be selected from the central aisle, without reaching through
    // walls.
    side = s < 0 ? -1 : 1;
    if (w->z > -5.25f || w->z < -7.99f || s * side < .53f || !deck_extension(a->p.model))
        return 0;
    d = (side * 2.19f - w->x) / s;
    float y = 1.62f + w->bob + d * tanf(w->pitch);
    if (fabsf(w->z + d * c - bunk_z) > 1.10f || y < .16f || y > 2.72f)
        return 0;
    return BERTH + (side > 0 ? 2 : 0) + (y >= 1.55f);
}
bool quarters_focus(const App *a) { return focus(a) != 0; }

static bool live(const App *a) { return a->page == FLIGHT && !a->walk.docked; }
bool quarters_key(App *a, SDL_Keycode key) {
    if (key != SDLK_e && key != SDLK_r)
        return false;
    int id = focus(a);
    if (!id)
        return false;
    if (key == SDLK_e) {
        if (id >= BERTH) {
            a->walk.berth_lights ^= 1u << (id - BERTH);
            audio_event(SOUND_ROCKER);
        } else {
            crew_key(a, SDLK_BACKSPACE);
            a->crew.row = id;
        }
        return true;
    }
    if (id >= BERTH || !live(a) || a->p.seat[id] == 3)
        return false;
    step_game(&a->g, (Input){.action = id == TACTICAL ? 1 : 3}, 0);
    a->crew.hold[id] = 4;
    if (id == TACTICAL)
        a->copilot.retarget = 4;
    audio_event(SOUND_ROCKER);
    return true;
}

static const char *occupant(const App *a, int i) {
    const char *names[] = {L("ノア", "NOA"), L("イロ", "IRO"), L("エナ", "ENA"), L("船長", "CAPTAIN")};
    const int staff[] = {2, 1, 4, 0};
    return !staff[i] || (a->p.staff & staff[i]) ? names[i] : L("空床", "VACANT");
}
static Color stripe(int i) { return (Color[]){ORANGE, CYAN, LILAC, LIGHT}[i]; }

static void stateroom(const App *a, int s) {
    // A 2.14 m berth and slim personal lockers fit the shortest 3 m bay.
    // The lower mattress top and clear headroom are shared with social.c.
    float z = bunk_z;
    for (int edge = -1; edge <= 1; edge += 2)
        room_box(s * 2.68f, 1.34f, z + edge * 1.066f, .98f, 2.67f, .052f, SEAL);
    for (int half = 0; half < 2; ++half) {
        int i = (s > 0 ? 2 : 0) + half;
        float y = 1.20f * half;
        bool lit = (a->walk.berth_lights & (1u << i)) != 0;
        Color accent = stripe(i), cloth = (Color[]){0xaa5535ff, 0x266082ff, 0x684d81ff, 0x326b64ff}[i];
        // Dark recess with a quilt, folded sheet, pillow, light strip and pleated
        // screen.
        room_box(s * 3.12f, y + 1.01f, z, .095f, 1.13f, 2.09f, lit ? 0x6e5443ff : DARK);
        room_box(s * 2.67f, y + .38f, z, 1.08f, .10f, 2.20f, METAL);
        room_box(s * 2.67f, y + .475f, z, .97f, .09f, 2.04f, BONE);
        room_box(s * 2.66f, y + .57f, z + .79f, .69f, .10f, .35f, lit ? 0xffe7c1ff : BONE);
        room_box(s * 2.69f, y + .54f, z - .52f, .94f, .05f, .99f, cloth);
        room_box(s * 2.69f, y + .572f, z - .10f, .94f, .03f, .11f, EDGE);
        room_box(s * 2.80f, y + 1.48f, z + .69f, .43f, .04f, .14f, lit ? WARM : EDGE);
        room_box(s * 2.15f, y + 1.47f, z + .71f, .046f, .034f, .49f, lit ? WARM : SEAL);
        room_box(s * 2.125f, y + .38f, z + .57f, .03f, .074f, .51f, accent);
        for (int j = 0; j < 4; ++j)
            room_box(s * (2.19f + .026f * (j % 2)), y + .98f, z - .96f + .07f * j, .07f, 1.06f, .067f,
                     j % 2 ? cloth : METAL);
        float ly = .8f + half * 1.1f;
        room_box(s * 2.70f, ly, -5.415f, .89f, 1.09f, .47f, SEAL);
        room_box(s * 2.258f, ly, -5.415f, .064f, 1.024f, .417f, EDGE);
        room_box(s * 2.217f, ly, -5.415f, .035f, .19f, .27f, DARK);
        room_box(s * 2.19f, ly, -5.415f, .023f, .042f, .17f, accent);
        for (int j = 0; j < 3; ++j)
            room_box(s * 2.224f, ly + .31f + .05f * j, -5.415f, .014f, .022f, .234f, SEAL);
        if (a->walk.active && a->walk.z < -4.8f && a->walk.z > -8.9f && s * sinf(a->walk.yaw) > .35f)
            room_sign(s * 2.11f, y + .36f, z - .29f, occupant(a, i), accent);
    }
    room_box(s * 2.66f, .16f, z, 1.02f, .29f, 2.23f, METAL);
    room_box(s * 2.14f, .17f, z, .045f, .16f, 1.97f, DARK);
    room_box(s * 2.11f, .16f, z, .026f, .022f, 1.57f, WARM);
    room_box(s * 2.63f, 2.74f, z, 1.08f, .084f, 2.24f, METAL);
}

static void chair(float x, float z, Color accent) {
    // Compact shock seat; low back keeps the console visible on approach.
    room_box(x, .07f, z, .61f, .14f, .60f, METAL);
    room_box(x, .26f, z, .28f, .31f, .25f, SEAL);
    room_box(x, .40f, z, .66f, .09f, .60f, EDGE);
    room_box(x, .48f, z, .56f, .08f, .53f, DARK);
    angled_box((Vec){x, .82f, z - .28f}, (Vec){.57f, .84f, .105f}, 0, .13f, 0, METAL);
    room_box(x, .97f, z - .26f, .52f, .53f, .10f, SEAL);
    room_box(x, 1.15f, z - .384f, .39f, .034f, .015f, accent);
    for (int k = -1; k <= 1; k += 2) {
        room_box(x + .31f * k, .59f, z - .05f, .062f, .35f, .27f, METAL);
        room_box(x + .31f * k, .77f, z - .02f, .098f, .058f, .44f, DARK);
        room_box(x + .31f * k, .783f, z - .23f, .065f, .021f, .038f, accent);
    }
}
static void station(const App *a, int s) {
    float x = s * desk_x;
    int role = s > 0 ? TACTICAL : ENGINEERING;
    Color accent = s > 0 ? LILAC : ORANGE;
    chair(x, 3.56f, accent);
    for (int k = -1; k <= 1; k += 2) {
        room_box(x + .46f * k, .46f, 4.46f, .11f, .92f, .52f, SEAL);
    }
    room_box(x, .89f, 4.32f, 1.22f, .092f, .81f, METAL);
    room_box(x, .94f, 4.06f, 1.13f, .029f, .26f, DARK);
    for (int row = 0; row < 3; row++)
        for (int j = 0; j < 10; j++) {
            bool hot = row == 2 && (s > 0 ? j == 0 && a->crew.hold[role] > 0 : j == a->g.priority);
            room_box(x + (j - 4.5f) * .099f, .968f, 3.991f + .068f * row, .09f, .032f, .051f,
                     hot      ? LIGHT
                     : j == 9 ? accent
                              : METAL);
        }
    room_box(x, 1.13f, 4.44f, .29f, .43f, .19f, SEAL);
    room_box(x, 1.493f, screen_z + .082f, 1.18f, .69f, .133f, METAL);
    room_box(x, 1.493f, screen_z + .015f, 1.121f, .633f, .021f, DARK);
    room_box(x, 1.862f, 4.31f, 1.196f, .05f, .24f, SEAL);
    room_box(x, 1.843f, 4.186f, .77f, .013f, .014f, accent);
    room_box(x + .48f, 1.843f, 4.186f, .061f, .013f, .014f, a->p.seat[role] ? CYAN : EDGE);
}
void quarters_draw(const App *a) {
    if (a->walk.station)
        return;
    if (a->walk.active)
        chair(0, 3.10f, CYAN);
    for (int s = -1; s <= 1; s += 2) {
        station(a, s);
        if (deck_extension(a->p.model) && (a->walk.active || fabsf(a->walk.yaw) > 1.0f))
            stateroom(a, s);
    }
}

static void tactical(const App *a) {
    const Game *g = &a->g;
    int enemies = 0, allies = 0;
    float c = cosf(g->yaw), s = sinf(g->yaw);
    ring(158, 197, 105, 2, METAL);
    ring(158, 197, 56, 2, METAL);
    line(42, 197, 274, 197, 2, METAL);
    line(158, 81, 158, 313, 2, METAL);
    if (live(a)) {
        for (int i = 0; i < g->unit_count; ++i) {
            const Unit *u = &g->units[i];
            if (u->hp <= 0)
                continue;
            enemies += u->kind <= 1;
            allies += u->kind == 2;
            float x = u->pos.x - g->pos.x, z = u->pos.z - g->pos.z;
            float scale = 100.f / fmaxf(750, hypotf(x, z));
            float px = 158 + (x * c - z * s) * scale, py = 197 - (x * s + z * c) * scale;
            Color color = u->kind <= 1 ? WARN : u->kind == 3 ? ORANGE : CYAN;
            box(px - 4, py - 4, 8, 8, color);
            if (i == g->target)
                ring(px, py, 11, 3, LIGHT);
        }
    } else
        allies = fleet_active(a);
    tri(158, 184, 149, 206, 167, 206, LIGHT);
    char linebuf[64];
    snprintf(linebuf, sizeof linebuf, L("敵影    %03d", "HOSTILE   %03d"), enemies);
    text(295, 91, 34, enemies ? WARN : EDGE, linebuf);
    snprintf(linebuf, sizeof linebuf, L("僚機    %03d", "ESCORT   %03d"), allies);
    text(295, 162, 34, CYAN, linebuf);
    if (live(a) && (unsigned)g->target < (unsigned)g->unit_count && g->units[g->target].hp > 0) {
        Vec p = g->units[g->target].pos;
        float range = hypotf(hypotf(p.x - g->pos.x, p.z - g->pos.z), p.y - g->pos.y);
        snprintf(linebuf, sizeof linebuf, "%.0f m", range);
    } else
        snprintf(linebuf, sizeof linebuf, "%s", live(a) ? L("未選択", "NO LOCK") : L("停泊中", "DOCKED"));
    text(295, 240, 35, LIGHT, linebuf);
}
static void engineering(const App *a) {
    const Game *g = &a->g;
    const char *names[] = {L("電力", "EN"), L("熱量", "HEAT"), L("防壁", "SHD"), L("船体", "HULL")};
    float values[] = {g->energy, g->heat, g->shield, g->hp};
    for (int i = 0; i < 4; i++) {
        float v = a->page == FLIGHT ? SDL_clamp(values[i], 0.f, 100.f) : i == 1 ? 0 : 100;
        Color col = (i == 1 ? v > 80 : v < 25) ? WARN : i == 1 ? ORANGE : CYAN;
        float y = 84 + 58 * i;
        text(24, y, 32, LIGHT, names[i]);
        for (int k = 0; k < 12; k++) {
            box(145 + 28 * k, y + 7, 24, 27, METAL);
            float fill = SDL_clamp(.12f * v - k, 0.f, 1.f);
            if (fill > 0)
                box(145 + 28 * k, y + 7, 24 * fill, 27, col);
        }
        char value[16];
        snprintf(value, sizeof value, "%.0f", v);
        text(574 - measure(33, value), y, 33, col, value);
    }
}
// 600 x 330, projected onto the bezel by room_monitors.
void quarters_panel(const App *a, int role) {
    Color accent = role == TACTICAL ? LILAC : ORANGE;
    box(0, 0, 600, 330, DARK);
    box(0, 0, 12, 64, accent);
    box(0, 64, 600, 2, METAL);
    text(26, 8, 37, accent, role == TACTICAL ? L("戦術席", "TACTICAL") : L("機関席", "ENGINEERING"));
    const char *name = crew_owner(a, role);
    text(574 - measure(37, name), 8, 37, LIGHT, name);
    if (role == TACTICAL)
        tactical(a);
    else
        engineering(a);
}

void quarters_hud(const App *a) {
    int id = focus(a);
    if (!id)
        return;
    char hint[200];
    Color accent;
    if (id >= BERTH) {
        int i = id - BERTH;
        if (i == 3)
            return; // The captain's lamp and rest prompt share the activity HUD.
        bool lit = (a->walk.berth_lights & (1u << i)) != 0;
        accent = stripe(i);
        snprintf(hint, sizeof hint,
                 L("寝台 %02d    /    %s      E   読書灯を%s", "Berth %02d    /    %s      E   %s"), i + 1,
                 occupant(a, i), lit ? L("消す", "Light off") : L("つける", "Light on"));
    } else {
        bool tactical_seat = id == TACTICAL;
        accent = tactical_seat ? LILAC : ORANGE;
        const char *mode = live(a) ? crew_activity(a, id) : L("停泊中", "Docked");
        const char *quick = (!live(a) || a->p.seat[id] == 3) ? ""
                            : tactical_seat                  ? L("     R   次の目標", "     R   Next contact")
                                                             : L("     R   電力配分", "     R   Cycle power");
        snprintf(hint, sizeof hint,
                 L("%s    /    %s    %s      E   担当変更%s", "%s    /    %s    %s      E   Assign%s"),
                 tactical_seat ? L("戦術席", "Tactical") : L("機関席", "Engineering"), crew_owner(a, id),
                 mode, quick);
    }
    float left = 800 - measure(21, hint) * .5f;
    box(left - 23, 725, 1646 - 2 * left, 49, 0x031325ed);
    box(left - 23, 725, 4, 49, accent);
    text(left, 736, 21, LIGHT, hint);
}
int quarters_test(void) {
    App a = {.preview = true, .page = FLIGHT};
    Walk *w = &a.walk;
    start_game(&a.g, 0, 0);
    *w = (Walk){.active = true, .z = 3};
    if (quarters_focus(&a))
        return 1;
    w->x = desk_x;
    if (!quarters_key(&a, SDLK_e) || !a.crew.open || a.crew.row != TACTICAL)
        return 1;
    crew_key(&a, SDLK_ESCAPE);
    if (!quarters_key(&a, SDLK_r) || a.crew.hold[TACTICAL] != 4)
        return 1;
    w->x = -desk_x;
    if (!quarters_key(&a, SDLK_r) || a.g.priority != 1 || a.crew.hold[ENGINEERING] != 4)
        return 1;
    a.p.seat[ENGINEERING] = 3;
    if (quarters_key(&a, SDLK_r) || a.g.priority != 1)
        return 1;
    for (int model = 0; model < 5; model++) {
        a.p.model = model;
        *w = (Walk){.active = true, .docked = true, .z = bunk_z};
        for (int i = 0; i < 4; i++) {
            w->yaw = i < 2 ? -1.5707963f : 1.5707963f;
            w->pitch = i % 2 ? .18f : -.31f;
            if (focus(&a) != BERTH + i || !quarters_key(&a, SDLK_e))
                return 1;
        }
        if (w->berth_lights != 15)
            return 1;
        w->station = true;
        if (quarters_key(&a, SDLK_e))
            return 1;
    }
    return 0;
}
