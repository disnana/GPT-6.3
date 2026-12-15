#include "ops.h"
#include <math.h>
#include <stdio.h>

#define INK 0x06111fffu
#define PALE 0xf3f8ffffu
#define DIM 0x9fb8cbffu
#define AQUA 0x75f1edffu
#define AMBER 0xffc16bffu
#define TAU 6.283185307f
#define L(ja, en) (english ? (en) : (ja))

typedef struct {
    float x, y, r;
    Color c;
    const char *jp, *en;
} System;
static const System systems[] = {{251, 405, 59, AQUA, "メリディアン", "Meridian"},
                                 {668, 302, 47, AMBER, "リング", "Ring"},
                                 {738, 578, 46, 0xc8a8ffffu, "アンブラ", "Umbra"}};
static const char *name(int i) { return english ? systems[i].en : systems[i].jp; }
static void mid(float x, float y, float n, Color col, const char *s) {
    text(x - measure(n, s) * .5f, y, n, col, s);
}
static void right(float x, float y, float n, Color col, const char *s) {
    text(x - measure(n, s), y, n, col, s);
}
static Color alpha(Color c, unsigned a) { return (c & 0xffffff00u) | a; }
static float sat(float x) { return fminf(1, fmaxf(0, x)); }

static void arc(float x, float y, float rx, float ry, float angle, float start, float end, float width,
                Color c) {
    float ca = cosf(angle), sa = sinf(angle), px = 0, py = 0;
    int count = 4 + (int)(fabsf(end - start) * 16);
    for (int i = 0; i <= count; i++) {
        float a = start + (end - start) * i / count;
        float u = rx * cosf(a), v = ry * sinf(a), sx = x + u * ca - v * sa, sy = y + u * sa + v * ca;
        if (i)
            line(px, py, sx, sy, width, c);
        px = sx;
        py = sy;
    }
}

static void belt(float start) {
    const System *s = &systems[1];
    for (int i = 0; i < 9; i++) {
        float r = 64 + i * 3.3f;
        if (i == 5)
            continue;
        arc(s->x, s->y, r, r * .25f, -.39f, start, start + TAU * .5f, i == 6 ? 4 : 2,
            alpha(s->c, i == 6 ? 225 : 75 + i * 13));
    }
}
// Scan a sphere in latitude strips, shading the terminator and the limb
// separately so the ocean, cloud belts and eclipse stay distinct at 1x.
static void planet(int id, float time, bool selected) {
    const System *s = &systems[id];
    float x = s->x, y = s->y, r = s->r;
    glow(x, y, r * 2.9f, alpha(s->c, selected ? 144 : 85));
    if (id == 1)
        belt(TAU * .5f);
    if (id == 2) {
        for (int i = 0; i < 72; i++) {
            float a = i * TAU / 72 + time * .05f;
            float t = r + 7 + 9 * sinf(i * 17.4f);
            line(x + r * cosf(a), y + r * sinf(a), x + t * cosf(a), y + t * sinf(a), 2, 0xc288ff47);
        }
        disk(x - 3, y - 2, r + 2, 0xf8cdffff);
        disk(x, y, r, 0x100f2bff);
        glow(x - 32, y - 34, 62, 0xffcef4ef);
    } else {
        disk(x, y, r, 0x122137ff);
        for (int j = 0; j < 64; j++) {
            float y0 = j / 32.f - 1, y1 = y0 + 1 / 32.f, v = (y0 + y1) * .5f;
            float w0 = sqrtf(1 - y0 * y0), w1 = sqrtf(1 - y1 * y1);
            for (int i = 0; i < 28; i++) {
                float x0 = i / 14.f - 1, x1 = x0 + 1 / 14.f, u = (x0 + x1) * (w0 + w1) * .25f;
                float z = sqrtf(sat(1 - v * v - u * u));
                float light = sat(.65f * z - .55f * u - .67f * v);
                float edge = powf(1 - z, 3);
                float band = v + u * (id ? .32f : -.14f) - .16f * z +
                             (id ? .015f : .115f) * sinf(8 * u + v * 4 + time * .15f);
                float cloud = sat(sinf(band * 22 + 2 * sinf(band * 8)) * .65f + .3f);
                float red = id ? 42 + 204 * light + cloud * 36 : 11 + light * cloud * 108;
                float green = id ? 29 + 124 * light + cloud * 40 : 30 + light * (111 + cloud * 77);
                float blue = id ? 40 + 42 * light + cloud * 36 : 60 + light * (153 + cloud * 22);
                Color shade = ((Color)fminf(255, red + edge * 95) << 24) |
                              ((Color)fminf(255, green + edge * 100) << 16) |
                              ((Color)fminf(255, blue + edge * 120) << 8) | 255u;
                float a = x + x0 * w0 * r, b = x + x1 * w0 * r, c = x + x0 * w1 * r, d = x + x1 * w1 * r;
                tri(a, y + y0 * r, b, y + y0 * r, c, y + y1 * r, shade);
                tri(b, y + y0 * r, c, y + y1 * r, d, y + y1 * r, shade);
            }
        }
        if (id == 1)
            belt(0);
    }
    ring(x, y, r, 1.8f, alpha(s->c, 180));
    if (selected) {
        for (int j = 0; j < 4; j++) {
            float a = j * TAU / 4 + time * .23f;
            arc(x, y, r + 18, r + 18, 0, a, a + .56f, 2.5f, PALE);
        }
    }
}

// Quadratic routes follow a fixed outward bend. Gate jumps cut directly
// across the chart. The moving bead always starts at the current port.
static void lane(int src, int dest, bool selected, bool gate, float time) {
    const System *a = &systems[src], *b = &systems[dest];
    float dx = b->x - a->x, dy = b->y - a->y;
    float bend = gate ? 0 : ((src + 1) % 3 == dest ? -.46f : .46f);
    float px = a->x, py = a->y;
    for (int i = 1; i <= 60; i++) {
        float t = i / 60.f, k = t * (1 - t) * bend;
        float x = a->x + dx * t - dy * k, y = a->y + dy * t + dx * k;
        if (selected || i % 3)
            line(px, py, x, y, selected ? 2 : 1.2f, selected ? AQUA : 0x9dd1ff66u);
        px = x;
        py = y;
    }
    if (selected) {
        float t = .18f + .64f * fmodf(time * .35f, 1), k = t * (1 - t) * bend;
        float x = a->x + dx * t - dy * k, y = a->y + dy * t + dx * k;
        glow(x, y, 35, AQUA);
        disk(x, y, 4, PALE);
    }
}

static void chart(const App *a, int dest) {
    const int src = a->p.port;
    box(72, 163, 873, 594, 0x051224db);
    for (int i = 0; i < 22; i++)
        box(89 + 40 * i, 175, 1, 568, 0x73a9d413);
    for (int i = 0; i < 14; i++)
        box(84, 197 + 40 * i, 848, 1, 0x73a9d413);
    unsigned seed = 47;
    for (int i = 0; i < 385; i++) {
        seed = 1664525u * seed + 1013904223u;
        float x = 85 + seed % 846, y = 174 + (seed >> 16) % 570;
        if (i % 19 == 0)
            glow(x, y, 11, 0x94c8f9b0u);
        box(x, y, i % 19 ? 1 : 2, 2, alpha(PALE, 53 + seed % 160));
    }
    for (int i = 0; i < 4; i++)
        arc(491, 457, 132 + 85 * i, 94 + 46 * i, -.21f, 0, TAU, 1, 0x74a6dd36);
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3;
        if ((i == src && j == dest) || (j == src && i == dest))
            continue;
        lane(i, j, false, false, a->time);
    }
    if (src != dest)
        lane(src, dest, true, a->p.route == 1, a->time);
    for (int i = 0; i < 3; i++) {
        const System *s = &systems[i];
        planet(i, a->time, i == dest);
        float y = s->y + s->r + 26;
        box(s->x - 91, y - 3, 182, 56, 0x061326de);
        mid(s->x, y, 24, i == dest ? PALE : s->c, name(i));
        const char *tag = i == src    ? L("現在地", "YOU ARE HERE")
                          : i == dest ? L("目的地", "DESTINATION")
                                      : L("寄港地", "PORT");
        mid(s->x, y + 32, 14, i == src ? AQUA : i == dest ? AMBER : DIM, tag);
    }
    text(103, 190, 15, DIM, "HAVEN    /    07    +    03");
    text(103, 221, 17, AQUA, L("メリディアン   安全航路", "Meridian   /   Quiet"));
    text(103, 247, 17, AMBER, L("リング   宙賊警戒", "Ring   /   Patrols"));
    text(103, 273, 17, 0xff8c76ff, L("アンブラ   宙賊多発", "Umbra   /   High risk"));
    text(103, 705, 17, DIM, L("上下   星系を選択", "UP / DOWN   Select system"));
}

static void select_box(float x, float y, float w, bool on, const char *label) {
    box(x, y, w, 52, on ? 0x174659ff : 0x11263aff);
    if (on)
        box(x, y + 49, w, 3, AQUA);
    mid(x + w * .5f, y + 12, 19, on ? PALE : DIM, label);
}

void navigation_draw(App *a) {
    const Profile *p = &a->p;
    int dest = p->freight ? p->destination : a->cursor;
    float seconds = travel_time(a, dest, p->route);
    bool local = dest == p->port, enabled = seconds > 0;
    char buf[256];
    box(0, 0, 1600, 900, 0x02081192);
    text(77, 56, 44, PALE, L("星間航路図", "Star chart"));
    text(80, 119, 16, AQUA, "NAVIGATION    /    ORBITAL NETWORK");
    snprintf(buf, sizeof buf, L("信用  %d     /     %d CR", "REP  %d     /     %d CR"), p->rep, p->credits);
    right(1514, 88, 21, DIM, buf);
    chart(a, dest);
    box(966, 163, 560, 594, 0x071625f7);
    box(966, 163, 3, 594, systems[dest].c);
    text(998, 189, 17, AQUA, L("星間移動    /    左右で航路変更", "INTERSTELLAR    /    LEFT OR RIGHT"));
    snprintf(buf, sizeof buf, "%s    >    %s", name(p->port), name(dest));
    text(998, 222, 28, PALE, buf);
    select_box(998, 278, 242, !p->route, L("専用ワープ", "Hyperlane"));
    select_box(1252, 278, 242, p->route, L("認可ゲート", "Licensed gate"));
    if (p->rep < 260)
        snprintf(buf, sizeof buf, L("ゲート解禁まで信用 %d", "Gate unlocks in %d REP"), 260 - p->rep);
    else
        snprintf(buf, sizeof buf, "%s", L("ゲート利用認可済み", "Gate license active"));
    text(998, 346, 17, p->rep < 260 ? AMBER : AQUA, buf);
    if (local)
        snprintf(buf, sizeof buf, "%s", L("同一星系", "Local"));
    else if (!enabled)
        snprintf(buf, sizeof buf, "%s", L("未認可", "Locked"));
    else
        snprintf(buf, sizeof buf, "ETA   %.1f s", seconds);
    right(1493, 342, 20, PALE, buf);
    text(998, 369, 16, DIM,
         L("ゲート経由なら到着時の海賊被害を防止", "Gate transit protects cargo from piracy on arrival."));
    box(998, 394, 496, 1, 0x396276ff);
    text(998, 416, 17, AQUA,
         L("星系内超光速    /    H で起動・解除    TAB で変更",
           "LOCAL FTL    /    H   Engage or exit     TAB   Change"));
    const char *drive[] = {L("標準", "Standard"), L("省電力", "Eco"), L("高出力", "Surge")};
    for (int i = 0; i < 3; i++)
        select_box(998 + 169 * i, 455, 158, p->drive == i, drive[i]);
    const int speed[] = {560, 440, 710}, cooldown[] = {6, 4, 9};
    snprintf(buf, sizeof buf,
             L("%d EN     %d m/s     解除後の冷却 %d 秒", "%d EN     %d m/s     Cooldown after exit  %d s"),
             ftl_cost(p->drive), speed[p->drive], cooldown[p->drive]);
    text(998, 523, 20, PALE, buf);
    text(998, 560, 17, DIM,
         L("非同期の機影が 70 m 以内にあると起動不可", "Fails if an unsynced contact is within 70 m."));
    int rate = 5 + 2 * installed_reactor(p);
    snprintf(buf, sizeof buf,
             L("充填 %.1f 秒    /    発電 %d EN毎秒    /    発電所要 %.1f 秒",
               "Spool %.1f s   /   %d EN/s   /   Refill %.1f s"),
             p->estate == 3 ? .4 : .7, rate, (double)ftl_cost(p->drive) / rate);
    text(998, 585, 17, AQUA, buf);
    if (p->freight)
        snprintf(buf, sizeof buf,
                 L("積荷 %d 箱   /   納品先に固定", "%d crates aboard   /   Destination fixed"), p->freight);
    else
        snprintf(buf, sizeof buf, "%s",
                 a->cruising ? L("ENTER   到着後も自由航行を継続", "ENTER   Continue free flight")
                             : L("ENTER   到着後に通常作戦を開始", "ENTER   Begin a standard mission"));
    text(998, 616, 18, p->freight ? AMBER : DIM, buf);
    if (enabled) {
        box(998, 666, 236, 62, AQUA);
        mid(1116, 684, 19, INK, L("ENTER   出航", "ENTER   Depart"));
        box(1246, 666, 248, 62, 0x49331cff);
        box(1246, 725, 248, 3, AMBER);
        mid(1370, 683, 19, AMBER, L("D   目的港に着艦", "D   Fly and dock"));
    } else {
        box(998, 666, 496, 62, 0x294159ff);
        mid(1246, 683, 22, DIM, local ? L("別の星系を選択", "Select another system")
                                      : L("ゲート未認可", "Gate locked"));
    }
    text(79, 810, 19, DIM,
         L("星系をクリックして選択     /     ESC   戻る",
           "Select a system on the chart     /     ESC   Back"));
    right(1515, 810, 19, PALE, L("戻る", "Back"));
}

static void destination(App *a, int i) {
    if (a->p.freight && i != a->p.destination) {
        notify(a, L("積荷の納品先に固定されています", "Cargo fixes the destination"));
        a->cursor = a->p.destination;
        return;
    }
    a->cursor = i;
    audio_event(0);
}

void navigation_key(App *a, SDL_Keycode key) {
    if (a->op != 7)
        return;
    switch (key) {
    case SDLK_UP:
        destination(a, (a->cursor + 2) % 3);
        return;
    case SDLK_DOWN:
        destination(a, (a->cursor + 1) % 3);
        return;
    case SDLK_LEFT:
    case SDLK_RIGHT:
        a->p.route ^= 1;
        break;
    case SDLK_TAB:
        a->p.drive = (a->p.drive + 1) % 3;
        break;
    case SDLK_d:
    case SDLK_RETURN:
    case SDLK_KP_ENTER: {
        int dest = a->p.freight ? a->p.destination : a->cursor;
        if (travel_time(a, dest, a->p.route) < 0)
            notify(a, L("ゲートの利用には信用 260 が必要です", "Gate requires 260 REP"));
        else {
            depart(a, dest);
            if (a->op == 8)
                a->dock_on_arrival = key == SDLK_d;
        }
        return;
    }
    default:
        return;
    }
    audio_event(0);
}

void navigation_tap(App *a, float x, float y) {
    if (a->op != 7)
        return;
    if (x >= 1360 && x <= 1530 && y >= 782 && y <= 861) {
        open_ops(a, 0);
        return;
    }
    for (int i = 0; i < 3; i++) {
        const System *s = &systems[i];
        if (fabsf(x - s->x) <= 95 && y >= s->y - s->r - 18 && y <= s->y + s->r + 82) {
            destination(a, i);
            return;
        }
    }
    if (y >= 278 && y <= 330 && x >= 998 && x <= 1494 && (x <= 1240 || x >= 1252)) {
        a->p.route = x >= 1252;
        audio_event(0);
    }
    for (int i = 0; i < 3; i++)
        if (y >= 455 && y <= 507 && x >= 998 + 169 * i && x <= 1156 + 169 * i) {
            a->p.drive = i;
            audio_event(0);
        }
    if (x >= 998 && x <= 1494 && y >= 666 && y <= 728 && (x <= 1234 || x >= 1246))
        navigation_key(a, x >= 1246 ? SDLK_d : SDLK_RETURN);
}

int navigation_test(void) {
    App a = {.preview = true, .op = 7};
    navigation_key(&a, SDLK_UP);
    if (a.cursor != 2)
        return 1;
    navigation_key(&a, SDLK_DOWN);
    if (a.cursor != 0 || travel_time(&a, 0, 0) != 0)
        return 1;
    navigation_tap(&a, systems[1].x, systems[1].y);
    float lane = travel_time(&a, 1, 0);
    if (a.cursor != 1 || lane <= 0)
        return 1;
    navigation_tap(&a, 1411, 472);
    if (a.p.drive != 2 || lane != travel_time(&a, 1, 0))
        return 1;
    navigation_key(&a, SDLK_TAB);
    navigation_key(&a, SDLK_RIGHT);
    if (a.p.drive != 0 || a.p.route != 1 || travel_time(&a, 1, 1) >= 0)
        return 1;
    navigation_key(&a, SDLK_RETURN);
    if (a.op != 7)
        return 1;
    a.p.rep = 260;
    if (travel_time(&a, 1, 1) <= 0 || travel_time(&a, 1, 1) >= lane)
        return 1;
    a.p.destination = 1;
    a.p.freight = 2;
    navigation_key(&a, SDLK_DOWN);
    if (a.cursor != 1)
        return 1;
    navigation_tap(&a, 1040, 307);
    if (a.p.route != 0)
        return 1;
    return 0;
}
