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
void wrist_draw(const App *a) {
    const ConsoleState *c = &a->console;
    const Game *g = &a->g;
    int start = used;
    // Faceted glass and the light cone from the projector below it.
    tri(82, 259, 212, 302, 374, 259, 0x29ffff24);
    tri(126, 259, 212, 302, 254, 259, 0x48faff25);
    glow(212, 300, 45, 0x4eeaffbe);
    box(192, 299, 40, 3, CYAN);
    box(0, 16, 460, 228, 0x00182d78);
    box(16, 0, 428, 16, 0x00182d78);
    box(16, 244, 428, 16, 0x00182d78);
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
