#include "app.h"
#include <math.h>
#include <stdio.h>

#define CYAN 0x6DF5EBFFu
#define PAPER 0xFFF7E3FFu
#define GOLD 0xFFCC71FFu
#define MUTED 0xABC5D8FFu
#define RED 0xFF7867FFu
#define BLUE 0x89BCFFFFu
#define NAVY 0x051223D9u
#define GRID 0xA0C9DE58u
#define PI_F 3.14159265f

static float clip(float v, float lo, float hi) { return fminf(hi, fmaxf(lo, v)); }
static float length3(Vec v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
static void middle(float x, float y, float n, Color c, const char *s) {
    text(x - measure(n, s) * .5f, y, n, c, s);
}
static void right(float x, float y, float n, Color c, const char *s) { text(x - measure(n, s), y, n, c, s); }
static void panel(float x, float y, float w, float h, Color c) {
    box(x, y, w - 14, h, NAVY);
    box(x + w - 14, y, 14, h - 14, NAVY);
    tri(x + w - 14, y + h - 14, x + w, y + h - 14, x + w - 14, y + h, NAVY);
    box(x, y, 3, h, c);
    box(x + 3, y, w - 3, 1, GRID);
    line(x + w - 14, y + h, x + w, y + h - 14, 2, c);
}
static void bar(float x, float y, float w, float val, Color c) {
    box(x, y, w, 6, 0x39536CBBu);
    box(x, y, w * clip(val * .01f, 0, 1), 6, c);
    for (int i = 1; i < 5; i++)
        box(x + w * i / 5.f - 1, y, 2, 6, 0x071726E0u);
}
static void diamond(float x, float y, float r, Color tint) {
    line(x - r, y, x, y - r, 2, tint);
    line(x, y - r, x + r, y, 2, tint);
    line(x + r, y, x, y + r, 2, tint);
    line(x, y + r, x - r, y, 2, tint);
}
static Color color_of(int kind) { return kind <= 1 ? RED : kind == 3 ? GOLD : kind == 4 ? BLUE : CYAN; }
// Match the flight camera's yaw and pitch. Roll is a cosmetic bank.
static Vec relative(const Game *g, Vec p) {
    float x = p.x - g->pos.x, y = p.y - g->pos.y, z = p.z - g->pos.z;
    float s = sinf(g->yaw), c = cosf(g->yaw), a = sinf(g->pitch), b = cosf(g->pitch);
    float forward = x * s + z * c;
    float right = x * c - z * s, up = y * b - forward * a, cs = cosf(g->bank), sn = sinf(g->bank);
    return (Vec){right * cs + up * sn, up * cs - right * sn, forward * b + y * a};
}

// Bearing is the direction of translation in the rolled cockpit, independent
// of the pilot's aim. The small scope uses equal angular spacing out to 180
// degrees, so it can distinguish a sideslip from a complete reversal.
static void flight_path(const Game *g) {
    Vec ahead = {g->pos.x + g->vel.x, g->pos.y + g->vel.y, g->pos.z + g->vel.z};
    Vec v = relative(g, ahead);
    float speed = length3(v), side = hypotf(v.x, v.y);
    bool moving = speed >= .5f;
    float angle = moving ? atan2f(side, v.z) : 0;
    bool aft = moving && v.z < 0;
    Color tint = !moving ? MUTED : aft ? GOLD : CYAN;
    const float x = 1354, y = 278;
    panel(1294, 210, 251, 147, tint);
    ring(x, y, 43, 1.5f, GRID);
    ring(x, y, 21.5f, 1.2f, GRID);
    for (int i = 0; i < 8; i++) {
        float dx = cosf(i * PI_F / 4), dy = sinf(i * PI_F / 4);
        line(x + dx * 38, y + dy * 38, x + dx * 43, y + dy * 43, 1.5f, MUTED);
    }
    line(x - 11, y, x + 11, y, 1.4f, PAPER);
    line(x, y - 6, x, y + 5, 1.4f, PAPER);
    char buf[48];
    text(1413, 226, 15, MUTED, english ? "FLIGHT PATH" : "速度ベクトル");
    if (moving)
        snprintf(buf, sizeof buf, english ? "%03d DEG" : "%03d 度", (int)roundf(angle * 180 / PI_F));
    else
        snprintf(buf, sizeof buf, "%s", english ? "REST" : "静止");
    text(1413, 250, 22, tint, buf);
    snprintf(buf, sizeof buf, "%+d m/s", (int)roundf(v.z));
    text(1413, 284, 17, PAPER, buf);
    middle(1419, 323, 15, MUTED,
           english ? "C   Dampers    /    CTRL   Brake" : "C   制動切替    /    CTRL   減速");
    if (!moving)
        return;

    // At exactly six o'clock no azimuth exists. Show the full aft rim
    // instead of letting a floating-point residual choose a random bearing.
    if (aft && side < speed * .002f) {
        ring(x, y, 43, 2.5f, GOLD);
        return;
    }
    float dx = side > .0001f ? v.x / side : 0, dy = side > .0001f ? -v.y / side : 0;
    float radial = 43 * angle / PI_F;
    float sx = x + dx * radial, sy = y + dy * radial;
    line(x, y, sx, sy, 2, tint);
    disk(sx, sy, 4.5f, tint);
    ring(sx, sy, 7, 1.4f, tint);

    // Use the same perspective as the world. Beyond the clear area a
    // directional tick on the flight-path marker points off the display.
    float focal = g->focal > 0 ? g->focal : 730.f;
    float distance = v.z > 0 ? side * focal / v.z : 10000.f;
    float limit = 1.f / fmaxf(.0001f, fmaxf(fabsf(dx) / 367, fabsf(dy) / 190));
    float r = fminf(distance, limit);
    float px = 800 + dx * r, py = 450 + dy * r;
    bool clipped = distance > limit;
    for (int pass = 0; pass < 2; pass++) {
        Color color = pass ? tint : NAVY;
        float w = pass ? 2 : 4;
        ring(px, py, 8, w, color);
        if (r > 35) {
            line(px - 19, py, px - 8, py, w, color);
            line(px + 8, py, px + 19, py, w, color);
            line(px, py - 16, px, py - 8, w, color);
        }
        if (clipped) {
            for (int sign = -1; sign <= 1; sign += 2)
                line(px + 25 * dx, py + 25 * dy, px + 17 * dx + sign * 6 * dy, py + 17 * dy - sign * 6 * dx,
                     w, color);
        }
    }
}

static void cockpit(void) {
    for (int s = -1; s <= 1; s += 2) {
        const float px[] = {800 + s * 354, 800 + s * 610, 800 + s * 781,
                            800 + s * 764, 800 + s * 612, 800 + s * 335};
        const float py[] = {-16, 54, 246, 581, 737, 754};
        for (int i = 0; i < 5; i++) {
            float x = px[i], y = py[i], u = px[i + 1], v = py[i + 1];
            line(x, y, u, v, 32, 0x030B15FFu);
            line(x, y, u, v, 21, 0x243449FFu);
            line(x - s * 5, y, u - s * 5, v, 2, 0x76869CFFu);
            line(x, y, u, v, 5, 0x081525FFu);
            disk(x, y, 13, 0x0C1929FFu);
            disk(x, y, 6, 0x42516AFFu);
            disk(x, y, 3, 0x0C1520FFu);
        }
        for (int j = 0; j < 7; j++) {
            float t = .22f + j * .039f;
            float x = px[2] - s * 17 * t, y = py[2] + 335 * t;
            line(x, y, x - s * .45f, y + 8, 3, j < 2 ? GOLD : CYAN);
        }
    }
}

static void plot(const Game *g, int range) {
    if (range <= 0)
        return;
    const float x = 1434, y = 599, r = 101;
    disk(x, y, r + 7, NAVY);
    ring(x, y, r, 1.6f, 0x80DEECACu);
    ring(x, y, r * .5f, 1, GRID);
    tri(x, y, x - 66, y - 73, x + 66, y - 73, 0x79F5F20Fu);
    line(x - 66, y - 73, x, y, 1, GRID);
    line(x + 66, y - 73, x, y, 1, GRID);
    line(x - r, y, x + r, y, 1, GRID);
    line(x, y - r, x, y + r, 1, GRID);
    for (int i = 0; i < 32; i++) {
        float a = i * PI_F / 16, c = cosf(a), s = sinf(a), inner = r - (i % 8 ? 4 : 9);
        line(x + c * inner, y + s * inner, x + c * r, y + s * r, i % 8 ? 1 : 2, i % 8 ? GRID : CYAN);
    }
    // Collapse nearby allied contacts in a dense squadron. Keep objectives and hostiles distinct.
    bool marked[16][16] = {0};
    for (int i = 0; i <= g->unit_count; i++) {
        // Render selection last so the brackets survive dense groups.
        int id = i == g->unit_count ? g->target : i;
        if (id < 0 || id >= g->unit_count || (i < g->unit_count && id == g->target))
            continue;
        const Unit *u = &g->units[id];
        if (u->hp <= 0)
            continue;
        Vec v = relative(g, u->pos);
        float flat = hypotf(v.x, v.z), d = length3(v);
        float reach = clip(flat * (r - 10) / range, 10, r - 10);
        if (d > range)
            reach = r - 1;
        float dx = flat > .01f ? v.x / flat : 0, dy = flat > .01f ? -v.z / flat : (v.y > 0 ? -1.f : 1.f);
        float a = x + dx * reach, b = y + dy * reach;
        if (u->kind == 2 && g->unit_count > 32) {
            int col = SDL_clamp((int)((a - x + r) / 13), 0, 15),
                row = SDL_clamp((int)((b - y + r) / 13), 0, 15);
            if (marked[row][col])
                continue;
            marked[row][col] = true;
        }
        Color c = color_of(u->kind);
        float stem = d > range ? 0 : clip(v.y * r / range, -12, 12);
        if (fabsf(stem) > 3) {
            line(a, b, a, b - stem, 1.5f, c);
            b -= stem;
        }
        if (u->kind == 3)
            diamond(a, b, 5, c);
        else if (u->kind == 4)
            box(a - 4, b - 4, 8, 8, c);
        else
            disk(a, b, u->kind == 1 ? 4 : 3, c);
        if (id == g->target)
            ring(a, b, 8, 2, PAPER);
    }
    tri(x, y - 8, x - 6, y + 5, x + 6, y + 5, PAPER);
    char buf[64];
    snprintf(buf, sizeof buf, "RADAR   /   %d m", range);
    middle(x, y + r + 14, 17, CYAN, buf);
}

static void contact(const Game *g, const Unit *u, bool selected, float hull) {
    Vec v = relative(g, u->pos);
    float x, y, z, d = length3(v);
    Color col = color_of(u->kind);
    bool inside = project(g, u->pos, &x, &y, &z) && x >= 85 && x <= 1515 && y >= 85 && y <= 714;
    if (!inside) {
        if (!selected && u->kind != 3)
            return;
        float a = atan2f(-v.y, v.x);
        if (fabsf(v.x) + fabsf(v.y) < .01f)
            a = PI_F * .5f;
        float c = cosf(a), s = sinf(a);
        float scale = 1 / fmaxf(fabsf(c) / 473.f, fabsf(s) / 235.f);
        x = 800 + c * scale;
        y = 450 + s * scale;
        float r = selected ? 15 : 8;
        line(x, y, x - c * r + s * r * .63f, y - s * r - c * r * .63f, 3, col);
        line(x, y, x - c * r - s * r * .63f, y - s * r + c * r * .63f, 3, col);
        x -= c * 41;
        y -= s * 41;
    } else {
        float r = clip(19 + 2300 / fmaxf(1, d), 22, fminf(62, 758 - y));
        if (u->kind == 3)
            diamond(x, y, 15, GOLD);
        if (!selected) {
            if (u->kind != 3) {
                line(x - 6, y - r, x, y - r + 4, 2, col);
                line(x + 6, y - r, x, y - r + 4, 2, col);
            }
            return;
        }
        for (int i = -1; i <= 1; i += 2)
            for (int j = -1; j <= 1; j += 2) {
                float a = x + i * r, b = y + j * r;
                line(a, b, a - i * 11, b, 2.5f, col);
                line(a, b, a, b - j * 11, 2.5f, col);
            }
        if (u->kind <= 1)
            bar(x - 35, y - r - 12, 70, hull, col);
        y = y + r + 34 < 765 ? y + r + 9 : y - r - 42;
    }
    if (selected) {
        char buf[48];
        snprintf(buf, sizeof buf, "%d m", (int)d);
        box(x - 47, y - 1, 94, 25, NAVY);
        middle(x, y, 17, col, buf);
    }
}

static void stick_indicator(const MouseStick *s) {
    if (!s->active)
        return;
    // Keep the centre pixel clear for the sight, even at neutral.
    const float r = 49;
    ring(800, 450, r, 1, 0x8ae7ff5a);
    float x = r * s->turn, y = -r * s->lift;
    float d = hypotf(x, y);
    if (d > 15)
        line(800 + 7 * x / d, 450 + 7 * y / d, 800 + x, 450 + y, 1.8f, 0xffd687be);
    ring(800 + x, 450 + y, 6, 4, NAVY);
    ring(800 + x, 450 + y, 6, 2, GOLD);
}

static void sight(const Game *g) {
    float spread = 12 + g->shot * 8;
    bool jam = g->fire_cd > .12f;
    Color col = jam ? RED : PAPER;
    for (int i = -1; i <= 1; i += 2) {
        line(800 + i * spread, 450, 800 + i * (spread + 12), 450, 2, col);
        line(800 + i * 44, 450, 800 + i * 75, 450, 1.6f, GRID);
        line(800 + i * 75, 450, 800 + i * 75, 456, 1.6f, GRID);
        for (int j = -8; j < 8; j++) {
            float a = j * .07f, b = a + .07f;
            line(800 + i * 33 * cosf(a), 450 + 33 * sinf(a), 800 + i * 33 * cosf(b), 450 + 33 * sinf(b), 2,
                 CYAN);
        }
    }
    disk(800, 450, 2.5f, col);
    if (jam)
        middle(800, 509, 20, RED, "過熱  /  冷却中");
    else if (g->cold)
        middle(800, 509, 20, CYAN, "低温潜航中");
}

static void systems(const Game *g) {
    const char *labels[] = {"船体", "シールド", "推進", "熱量", "電力"};
    float value[] = {g->hp, g->shield, g->boost, g->heat, g->energy};
    Color tint[] = {g->hp < 30 ? RED : PAPER, CYAN, BLUE, g->heat > 80 ? RED : GOLD, CYAN};
    char buf[96];
    panel(55, 543, 337, 206, CYAN);
    snprintf(buf, sizeof buf, "%03d m/s", (int)length3(g->vel));
    text(76, 556, 25, PAPER, buf);
    if (g->armor > 0) {
        snprintf(buf, sizeof buf, "+%d", (int)ceilf(g->armor));
        text(215, 560, 17, GOLD, buf);
        bar(165, 596, 150, g->armor * 5, GOLD);
    }
    if (g->realistic == 1) {
        const char *mode = g->assist    ? (english ? "AUTO" : "自動操縦")
                           : g->inertia ? (english ? "DAMPERS" : "制動中")
                                        : (english ? "DRIFT" : "慣性飛行");
        right(369, 560, 17, g->inertia || g->assist ? CYAN : GOLD, mode);
    } else
        right(369, 560, 18, CYAN, g->inertia ? "慣性飛行" : "巡航速度");
    for (int i = 0; i < 5; i++) {
        float y = 597 + 28 * i;
        text(76, y, 17, tint[i], labels[i]);
        bar(165, y + 10, 150, value[i], tint[i]);
        snprintf(buf, sizeof buf, "%d", (int)ceilf(value[i]));
        right(368, y, 17, tint[i], buf);
    }
    const char *priority[] = {"均等", "推進", "冷却", "防壁"};
    const char *formation[] = {"自動", "護衛", "挟撃"};
    snprintf(buf, sizeof buf, "T   電力  %s     /     Y   編隊  %s", priority[g->priority],
             formation[g->formation]);
    text(56, 509, 18, PAPER, buf);
    panel(423, 689, 325, 60, BLUE);
    panel(852, 689, 325, 60, GOLD);
    text(441, 705, 19, PAPER, "G   ワープ");
    if (g->warp_cd > 7)
        snprintf(buf, sizeof buf, "帰還   %.1f s", g->warp_cd - 7);
    else if (g->warp_cd > 0)
        snprintf(buf, sizeof buf, "%.1f s", g->warp_cd);
    else
        snprintf(buf, sizeof buf, "準備完了");
    right(725, 705, 19, BLUE, buf);
    text(870, 705, 19, PAPER, english ? "H   FTL" : "H   超光速");
    if (g->hyper > 0)
        snprintf(buf, sizeof buf, "%s", english ? "Active   /   Exit" : "航行中  /  解除");
    else if (g->drive_cd > 0)
        snprintf(buf, sizeof buf, "%.1f s", g->drive_cd);
    else
        snprintf(buf, sizeof buf, "%d EN", ftl_cost(g->drive));
    right(1154, 705, 19, g->hyper > 0 || g->energy >= ftl_cost(g->drive) ? GOLD : MUTED, buf);
    const char *transfer[] = {"船体 +22", "推進 +65", "熱量 0", "シールド +54"};
    snprintf(buf, sizeof buf, "J   電力転送   /   40 EN    %s", transfer[g->priority]);
    text(56, 471, 17, g->energy >= 40 ? CYAN : MUTED, buf);
}

static void heading(const Game *g) {
    float deg = g->yaw * (180.f / PI_F);
    int base = (int)floorf(deg / 5);
    for (int i = base - 7; i <= base + 8; i++) {
        float x = 800 + (i * 5 - deg) * 6;
        bool major = i % 3 == 0;
        box(x, 38, major ? 2 : 1, major ? 13 : 7, major ? CYAN : GRID);
        if (major && fabsf(x - 800) > 36) {
            char buf[16];
            snprintf(buf, sizeof buf, "%03d", (i * 5 % 360 + 360) % 360);
            middle(x, 56, 15, MUTED, buf);
        }
    }
    tri(793, 31, 807, 31, 800, 39, GOLD);
    char readout[32];
    snprintf(readout, sizeof readout, "%03d", ((int)roundf(deg) % 360 + 360) % 360);
    middle(800, 50, 21, PAPER, readout);
    middle(800, 83, 17, g->assist ? GOLD : MUTED, g->assist ? "L   自動操縦中" : "L   自動操縦");
}

void hud(const App *a, int view, int range) {
    const Game *g = &a->g;
    if (a->cruising) {
        box(55, 40, 372, 86, 0x031323e0);
        text(74, 51, 22, 0x79fff1ff, english ? "FREE FLIGHT" : "自由航行");
        text(74, 89, 16, 0xf3f8ffff,
             english ? "F1 Route   B Port   ; Auto   F10 Walk" : "F1 航路   B 目的港   ; 自動   F10 離席");
    }
    bool show_mission = !a->cruising && !a->mode && !wrist_mission_active(a);
    bool boss = (a->mode == 1 || a->mode == 2) && g->target >= 0 && g->target == a->battle.boss &&
                a->battle.maximum > 0;
    if (view == 1)
        cockpit();
    if (g->hurt > 0) {
        Color hit = 0xFF542C00u | (unsigned)(clip(g->hurt, 0, 1) * 168);
        box(0, 0, 1600, 7, hit);
        for (int i = 0; i < 2; i++)
            box(i * 1593, 7, 7, 755, hit);
    }
    const Unit *target = NULL, *carrier = NULL;
    int enemies = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->kind == 4)
            carrier = u;
        if (u->hp <= 0)
            continue;
        if (u->kind <= 1)
            enemies++;
        if (i == g->target)
            target = u;
        else
            contact(g, u, false, u->hp);
    }
    if (g->realistic == 1 && view != 4)
        flight_path(g);
    float health = target ? target->hp : 0;
    if (boss)
        health = health * 100 / a->battle.maximum;
    if (target)
        contact(g, target, true, health);
    sight(g);
    stick_indicator(&a->mouse_stick);
    heading(g);
    if (view == 4)
        return;
    if (view != 5) {
        systems(g);
        plot(g, range);
    }
    char buf[96];
    if (show_mission) {
        const char *jobs[] = {"救難艇を回収し敵を一掃", "敵部隊の殲滅", "母船を護衛し敵を一掃"};
        panel(55, 43, 378, 149, GOLD);
        snprintf(buf, sizeof buf, "MISSION   /   0%d       %02d:%02d", g->mission + 1, (int)g->time / 60,
                 (int)g->time % 60);
        text(76, 56, 17, GOLD, buf);
        text(76, 84, 24, PAPER, jobs[g->mission]);
        snprintf(buf, sizeof buf, "残敵  %02d      撃墜  %02d", enemies, g->kills);
        text(76, 125, 18, CYAN, buf);
        if (g->mission == 0) {
            snprintf(buf, sizeof buf, "救助  %d / 3    接近 36 m", g->rescued);
            text(76, 153, 17, MUTED, buf);
        } else if (g->mission == 2 && carrier) {
            text(76, 153, 17, MUTED, "母船");
            bar(133, 162, 262, carrier->hp, carrier->hp < 30 ? RED : BLUE);
        } else
            text(76, 153, 17, MUTED, "全機撃破で任務完了");
    }
    Color c = target ? color_of(target->kind) : CYAN;
    panel(1205, 43, 340, 149, c);
    text(1226, 56, 17, c, "TARGET    /    TAB  切替");
    if (target) {
        const char *names[] = {"敵戦闘機", "重戦闘機", "僚機", "救難艇", "母船"};
        const char *label =
            boss ? (const char *[]){"IRIS", "MOLOCH", "ZENITH"}[a->battle.type] : names[target->kind];
        text(1226, 84, 24, PAPER, label);
        Vec d = relative(g, target->pos);
        snprintf(buf, sizeof buf, "%d m", (int)length3(d));
        right(1517, 87, 21, PAPER, buf);
        if (target->kind != 3) {
            bar(1226, 124, 292, health, c);
            bar(1226, 135, 292, target->shield, BLUE);
        } else
            text(1226, 121, 17, GOLD, "接近して回収");
        text(1226, 154, 17, MUTED, "SPACE   追尾");
        right(1517, 154, 17, MUTED, d.z < 0 ? "後方" : "前方");
    } else
        text(1226, 96, 22, MUTED, "選択なし");
}
