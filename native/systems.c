#include "app.h"
#include <math.h>
#include <stdio.h>

#define AQUA 0x6effedff
#define ICE 0x71bdffff
#define GOLD 0xffc273ff
#define WHITE 0xeffbffff
#define DIM 0x9bbdd5ff
#define WARN 0xff7862ff
#define TAU 6.283185307f

static void align_right(float x, float y, float size, Color color, const char *s) {
    text(x - measure(size, s), y, size, color, s);
}

static void core(float x, float y, const Game *g) {
    Color c = g->energy < 25 ? WARN : AQUA;
    float phase = g->time * (g->cold ? .16f : .75f);
    glow(x, y, 90, (c & 0xffffff00u) | 79);
    ring(x, y, 81, 1, 0x56bedc75);
    ring(x, y, 59, 1, 0x56bedc85);
    for (int i = 0; i < 60; i++) {
        float angle = TAU * i / 60.f - TAU * .25f;
        float u = cosf(angle), v = sinf(angle);
        if (!(i % 5))
            line(x + 81 * u, y + 81 * v, x + 86 * u, y + 86 * v, 2, DIM);
        float r = i % 5 ? 66 : 63;
        line(x + r * u, y + r * v, x + 76 * u, y + 76 * v, 5, i * 100 < g->energy * 60 ? c : 0x29526cff);
    }
    // The three moving arcs mark the reactor cycle, the outer gauge is charge.
    for (int j = 0; j < 3; j++) {
        float a = phase + TAU * j / 3;
        for (int k = 0; k < 10; k++) {
            float b = a + .135f;
            line(x + 53 * cosf(a), y + 53 * sinf(a), x + 53 * cosf(b), y + 53 * sinf(b), 2,
                 (c & 0xffffff00u) | (45 + k * 22));
            a = b;
        }
        disk(x + 53 * cosf(a), y + 53 * sinf(a), 2.6f, WHITE);
    }
    char value[16];
    snprintf(value, sizeof value, "%.0f", g->energy);
    text(x - measure(39, value) * .5f, y - 36, 39, WHITE, value);
    text(x - measure(16, "EN") * .5f, y + 14, 16, c, "EN");
}

// Keep fixed time spacing while the ring buffer fills. Empty history stays empty.
static void trace(const Telemetry *t, const float *samples, float x, float y, const char *name, float current,
                  Color color) {
    char value[16];
    snprintf(value, sizeof value, "%.0f%%", current);
    box(x, y + 4, 3, 37, color);
    text(x + 11, y - 3, 15, DIM, name);
    text(x + 11, y + 14, 22, WHITE, value);
    x += 94;
    box(x, y, 308, 46, 0x14375070);
    for (int i = 0; i <= 10; i++)
        box(x + i * 30, y, 1, 46, i % 5 ? 0x618fb636 : 0x618fb669);
    box(x, y + 23, 308, 1, 0x618fb64c);
    float px = x + 300, py = y + 42 - .38f * SDL_clamp(current, 0.f, 100.f);
    for (int i = 1; i <= t->count && i <= 100; i++) {
        int at = (t->next + 100 - i) % 100;
        float sx = x + 300 - i * 3, sy = y + 42 - .38f * SDL_clamp(samples[at], 0.f, 100.f);
        line(px, py, sx, sy, 2, color);
        px = sx;
        py = sy;
    }
    float end = y + 42 - .38f * SDL_clamp(current, 0.f, 100.f);
    disk(x + 300, end, 3.5f, color);
}

void systems_draw(const App *a, float x, float y) {
    static const char *const priorities[][2] = {
        {"均等", "Balanced"}, {"推進", "Thrust"}, {"冷却", "Cooling"}, {"防壁", "Shields"}};
    const Game *g = &a->g;
    const Telemetry *t = &a->tele;
    core(x + 98, y + 96, g);
    bool stopped = a->eclipse_charge > 0 || a->eclipse_lock > 0;
    text(x + 206, y + 9, 16, stopped ? WARN : DIM,
         stopped ? (english ? "Offline" : "発電停止") : (english ? "Rated output" : "定格出力"));
    char output[32];
    snprintf(output, sizeof output, "%d EN/s", stopped ? 0 : 5 + 2 * g->reactor);
    text(x + 206, y + 29, 31, WHITE, output);
    box(x + 206, y + 78, 199, 1, 0x618fb66c);
    text(x + 206, y + 87, 16, DIM, english ? "Power priority" : "電力配分");
    text(x + 206, y + 108, 24, GOLD, priorities[SDL_clamp(g->priority, 0, 3)][english]);
    for (int i = 0; i < 4; i++)
        box(x + 206 + 50 * i, y + 153, 45, 5, g->priority == i ? GOLD : 0x365574ff);
    box(x + 8, y + 190, 403, 1, 0x618fb680);
    text(x + 8, y + 198, 16, WHITE, english ? "Telemetry" : "稼働履歴");
    align_right(x + 401, y + 198, 15, DIM, english ? "10 s    /    LIVE" : "10 秒    /    LIVE");
    trace(t, t->energy, x + 8, y + 229, english ? "Energy" : "電力", g->energy, AQUA);
    trace(t, t->heat, x + 8, y + 287, english ? "Heat" : "熱量", g->heat, g->heat > 70 ? WARN : GOLD);
    trace(t, t->shield, x + 8, y + 345, english ? "Shield" : "防壁", g->shield, ICE);
}
