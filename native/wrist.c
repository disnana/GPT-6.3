#include "interior.h"
#include <math.h>
#include <stdio.h>

#define CYAN 0x6dffffff
#define WHITE 0xeeffffff
#define AMBER 0xffcb66ff
static void label(float x, float y, float size, Color color, const char *s) {
    float left = x - measure(size, s) * .5f;
    text(left + 1, y + 2, size, 0x001221ff, s);
    text(left, y, size, color, s);
}
static void edge(float x, float y, float u, float v) {
    line(x, y, u, v, 7, 0x1bcfff25);
    line(x, y, u, v, 1.6f, 0x7ffaffd9);
}
#define L(j, e) (english ? (e) : (j))
// The wrist and its mission leaf share one projection. The leaf stays outside
// the positive-y touch rectangle so the original power buttons never shift.
static void field(float x, float y, float size, float width, Color color, const char *s) {
    float span = measure(size, s);
    if (span > width)
        size *= width / span;
    text(x + 1, y + 2, size, 0x000d19ff, s);
    text(x, y, size, color, s);
}

float wrist_height(const App *a) {
    if (!wrist_mission_active(a))
        return 0;
    return 151 + 36 * (a->mode != 1 && a->p.deal) + (a->bounty.price ? 79 : 0);
}
static void mission_leaf(const App *a) {
    const Game *g = &a->g;
    const battleState *b = &a->battle;
    const Unit *carrier = NULL;
    int enemies = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        enemies += u->kind <= 1 && u->hp > 0;
        if (u->kind == 4)
            carrier = u;
    }
    char title[128], detail[144], stats[96], timer[32];
    if (a->mode == 1) {
        snprintf(title, sizeof title, L("無限戦   /   WAVE %02d", "ENDLESS   /   WAVE %02d"), a->wave);
        snprintf(detail, sizeof detail, "%s",
                 L("全機撃破で精算・船体回復", "Clear wave to bank CR and repair"));
    } else if (a->mode == 2) {
        const char *boss[] = {"IRIS", "MOLOCH", "ZENITH"};
        snprintf(title, sizeof title, L("旗艦連戦   /   %s", "FLAGSHIP   /   %s"), boss[b->type]);
        snprintf(detail, sizeof detail, L("旗艦を撃破    強化 %d", "Defeat flagship    Upgrades %d"),
                 b->perks[0] + b->perks[1] + b->perks[2]);
    } else if (a->mode == 3) {
        const char *sector[] = {"BLUE MERIDIAN", "RING RUNNER", "UMBRA"};
        snprintf(title, sizeof title, "%s", sector[a->mission]);
        if (!a->mission)
            snprintf(detail, sizeof detail, L("救助 %d / 4    %s", "Rescue %d / 4    %s"), b->stage,
                     b->stage < 4 ? L("金の環へ", "Gold ring") : L("ゲートへ", "Exit gate"));
        else if (a->mission == 1)
            snprintf(detail, sizeof detail, L("船体 %.0f%%   護衛残り %.0f m", "Hull %.0f%%   Escort %.0f m"),
                     g->units[0].hp, fmaxf(0, 950 - g->units[0].pos.z));
        else if (!b->stage) {
            int cleared = 0;
            for (int i = 0; i < 3; i++)
                cleared += g->units[i].hp <= 0;
            snprintf(detail, sizeof detail, L("中継器を破壊   %d / 3", "Destroy relays   %d / 3"), cleared);
        } else if (b->stage < 5)
            snprintf(detail, sizeof detail, L("炉心突入    環 %d / 4", "Core run    Ring %d / 4"), b->stage);
        else
            snprintf(detail, sizeof detail, "%s", L("脱出ゲートへ", "Reach exit gate"));
    } else {
        const char *jobs[] = {L("救難艇を回収し敵を一掃", "Rescue and clear"),
                              L("敵部隊の殲滅", "Eliminate hostiles"),
                              L("母船を護衛し敵を一掃", "Escort and clear")};
        snprintf(title, sizeof title, "%s", jobs[g->mission]);
        if (g->mission == 0 && g->rescued < 3)
            snprintf(detail, sizeof detail,
                     L("救助 %d / 3    36 m 以内に接近", "Rescue %d / 3    Within 36 m"), g->rescued);
        else if (g->mission == 2 && carrier)
            snprintf(detail, sizeof detail,
                     L("母船   船体 %.0f%%   防壁 %.0f%%", "Carrier   Hull %.0f%%   Shield %.0f%%"),
                     carrier->hp, carrier->shield);
        else
            snprintf(detail, sizeof detail, "%s", L("全機撃破で任務完了", "Clear all remaining hostiles"));
    }
    snprintf(timer, sizeof timer, "%02d:%02d", (int)g->time / 60, (int)g->time % 60);
    snprintf(stats, sizeof stats, L("残敵   %02d       撃墜   %02d", "HOSTILES   %02d       KILLS   %02d"),
             enemies, g->kills);
    bool contract = a->mode != 1 && a->p.deal;
    float height = wrist_height(a) - 16;
    float top = -16 - height;
    box(0, top, 460, height, 0x031728dc);
    edge(0, top, 460, top);
    edge(0, -16, 460, -16);
    box(0, top, 5, 49, AMBER);
    for (int i = 0; i < 2; i++)
        box(52 + 352 * i, -16, 3, 16, 0x84ffffa4);
    field(21, top + 8, 28, 306, WHITE, title);
    field(349, top + 10, 26, 99, AMBER, timer);
    box(21, top + 50, 418, 1, 0x95f7ff96);
    field(21, top + 55, 25, 418, WHITE, detail);
    field(21, top + 91, 25, 418, CYAN, stats);
    float y = top + 135;
    if (contract) {
        wrist_contract(a, detail, sizeof detail);
        field(21, y - 5, 23, 418, AMBER, detail);
        y += 36;
    }
    if (a->bounty.price) {
        wrist_bounty(a, title, sizeof title, detail, sizeof detail);
        box(21, y, 418, 1, 0x95f7ff96);
        field(21, y + 5, 23, 418, a->bounty.scan >= 1 ? CYAN : AMBER, title);
        field(21, y + 38, 23, 418, WHITE, detail);
    }
}

void wrist_draw(const App *a) {
    const ConsoleState *c = &a->console;
    const Game *g = &a->g;
    int start = used;
    if (wrist_mission_active(a))
        mission_leaf(a);
    // Faceted glass and the light cone from the projector below it.
    tri(82, 259, 212, 302, 374, 259, 0x29ffff24);
    tri(126, 259, 212, 302, 254, 259, 0x48faff25);
    glow(212, 300, 45, 0x4eeaffbe);
    box(192, 299, 40, 3, CYAN);
    // Shield the small readout from bright instrument text in the centre stack.
    Color backing = 0x00182d78 + (unsigned)(112*c->travel[0]);
    box(0, 16, 460, 228, backing);
    box(16, 0, 428, 16, backing);
    box(16, 244, 428, 16, backing);
    for (int i = 0; i < 2; i++) {
        float x = i * 460, y = i * 260, sign = i ? -1 : 1;
        edge(16, y, 444, y);
        edge(x, 16, x, 244);
        for (int j = 0; j < 2; j++) {
            float t = j ? 244 : 16, at = j ? 260 : 0;
            tri(x, t, x + sign * 16, at, x + sign * 16, t, 0x00182d78);
            edge(x, t, x + sign * 16, at);
            line(x + sign * 18, at, x + sign * 65, at, 4, CYAN);
        }
    }
    for (int k = 1; k < 23; k++)
        box(10, k * 11, 440, 1, 0x65e6ff0b);
    float scan = fmodf(g->time * .35f, 1) * 224 + 18;
    box(8, scan, 444, 1, 0x78faff50);
    glass_handle(a, 2, 255, 22);
    label(112, 11, 18, CYAN, english ? "F1   /   POWER BUS" : "F1   /   電力配分");
    for (int i = 0; i < 5; i++)
        box(337 + i * 8, 28 - 3 * i, 5, 5 + 3 * i, 0x8affebdd);
    for (int j = -1; j <= 1; j += 2)
        line(413, 24 - 9 * j, 431, 24 + 9 * j, 2.5f, c->hover == 13 ? AMBER : WHITE);
    box(16, 45, 428, 1, 0x69fffe93);
    for (int n = 0; n < 40; n++) {
        float angle = 2.31f + .123f * n, r = n % 5 ? 52 : 47;
        line(88 + cosf(angle) * r, 115 + sinf(angle) * r, 88 + cosf(angle) * 58, 115 + sinf(angle) * 58, 3,
             n * 2.5f < g->energy ? CYAN : 0x71d5ff52);
    }
    char value[48];
    snprintf(value, sizeof value, "%.0f", g->energy);
    label(88, 83, 36, WHITE, value);
    label(88, 125, 17, CYAN, "EN");
    const char *names[] = {english ? "HULL" : "船体", english ? "SHIELD" : "防壁", english ? "HEAT" : "熱量"};
    float levels[] = {g->hp, g->shield, g->heat};
    for (int i = 0; i < 3; i++) {
        float y = 58 + i * 36;
        Color color = i == 2 ? AMBER : CYAN;
        label(208, y, 18, WHITE, names[i]);
        box(251, y + 10, 118, 7, 0x5390a478);
        box(251, y + 10, 1.18f * SDL_clamp(levels[i], 0, 100), 7, color);
        snprintf(value, sizeof value, "%.0f", levels[i]);
        label(407, y - 2, 22, color, value);
    }
    const char *mode[] = {english ? "BAL" : "均等", english ? "DRV" : "推進", english ? "COOL" : "冷却",
                          english ? "SHLD" : "防壁"};
    for (int i = 0; i < 4; i++) {
        bool on = g->priority == i, hover = c->hover == 9 + i;
        float x = 16 + 108 * i, y = 180;
        Color ink = on ? AMBER : hover ? WHITE : CYAN;
        box(x, y, 103, 62, on ? 0xffb5364f : hover ? 0x84ffff4b : 0x03203685);
        box(x, y, 103, 2, ink);
        box(x, y + 60, 103, on ? 4 : 1, ink);
        snprintf(value, sizeof value, "%d   %s", i + 5, mode[i]);
        label(x + 52, y + 16, 20, ink, value);
        if (on)
            tri(x + 45, 172, x + 59, 172, x + 52, 178, ink);
        if (c->pressed == 9 + i && c->spring > 0)
            ring(x + 51, y + 30, 8 + (.18f - c->spring) * 230, 2, WHITE);
    }
    glass_project(a, 2, start);
}
