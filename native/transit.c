#include "app.h"
#include <math.h>
#include <stdio.h>

static float smooth(float t) {
    t = fminf(1, fmaxf(0, t));
    return t * t * (3 - 2 * t);
}
static float fract(float t) { return t - floorf(t); }
static Color fade(Color c, float alpha) {
    return (c & 0xffffff00u) | (unsigned)(255 * fminf(1, fmaxf(0, alpha)));
}
static void center(float x, float y, float size, Color c, const char *s) {
    text(x - measure(size, s) * .5f, y, size, c, s);
}

// Alternating opaque ribs and illuminated guide rails form the gate iris.
static void iris(float x, float y, float r, float phase, Color tint) {
    ring(x, y, r * 1.035f, r * .097f, 0x081223ff);
    ring(x, y, r * 1.078f, 2, 0x87a8c8cc);
    ring(x, y, r * .989f, 2, tint);
    for (int i = 0; i < 48; i++) {
        float a = i * .13089969f + phase, b = a + .117f;
        float u = cosf(a), v = sinf(a), w = cosf(b), z = sinf(b);
        line(x + r * u, y + r * v, x + r * w, y + r * z, r * .018f, tint);
        line(x + 1.045f * r * u, y + 1.045f * r * v, x + 1.045f * r * w, y + 1.045f * r * z, r * .044f,
             i % 4 ? 0x435979ff : 0xcbd7deff);
        if (i % 4 == 0) {
            line(x + r * u, y + r * v, x + r * u * 1.126f, y + r * v * 1.126f, r * .04f, 0x1f3049ff);
            glow(x + r * u, y + r * v, r * .145f, tint);
            disk(x + r * u, y + r * v, 3, 0xfff2d9ff);
        }
    }
}

void transit_draw(App *a) {
    static const char *jp[] = {"メリディアン", "リング", "アンブラ"};
    static const char *en[] = {"MERIDIAN", "RING", "UMBRA"};
    static const Color port[] = {0x7ceafaff, 0xffc177ff, 0xd0a2ffff};
    bool gate = a->p.route == 1;
    int from = a->p.port, to = a->arrival;
    if (from < 0 || from > 2 || to < 0 || to > 2)
        return;
    const char *const *names = english ? en : jp;
    float p = fmaxf(0, fminf(1, 1 - a->passage / fmaxf(.01f, a->travel)));
    float motion = fminf(1, fmaxf(0, a->p.motion * .1f));
    float ramp = smooth(p * 5) * smooth((1 - p) * 5);
    float fly = smooth((p - .54f) / .44f);
    float path = p * (.25f + motion * 1.5f);
    float x = 938 - 138 * fly, y = 375 + 22 * motion * sinf(6 * p);
    Color key = gate ? 0xffbd68ff : 0x6df6ffff;
    box(0, 0, 1600, 900, fade(0x020718ff, .62f + .19f * ramp));
    glow(x, y, 1080, fade(gate ? 0x9d4921ff : 0x2356bfff, .76f));
    glow(x, y, 530, fade(port[to], .54f));

    // Fixed polar seeds, inverse depth projection. No dependence on render FPS.
    for (int i = 1; i <= 620; i++) {
        float theta = 2.399963f * i + path * .065f;
        float z = fract(i * .618034f - path * (gate ? 1.6f : 1.1f));
        float scale = 48 + 78 * fract(i * .236068f);
        float r = scale / (z + .036f);
        if (r > 1350)
            continue;
        float u = cosf(theta), v = sinf(theta);
        float tail = scale / (z + .038f + ramp * (.025f + .07f * motion));
        float power = (1 - z) * (.28f + .72f * fract(i * .4142f));
        Color c = i % 4 ? key : port[to];
        line(x + u * tail, y + v * tail, x + u * r, y + v * r, 1 + power * 2, fade(c, power));
        if (i % 7 == 0)
            glow(x + r * u, y + r * v, 12 + power * 28, fade(c, power));
    }
    if (gate) {
        iris(x, y, 112 + 86 * fly, -path * .4f, port[to]);
        iris(x, y, 242 / fmaxf(.18f, 1 - smooth((p - .25f) / .7f)), path * .24f, key);
    } else {
        for (int i = 0; i < 10; i++) {
            float z = fract(.1f * i - path * .48f), r = 106 / (z + .05f);
            if (r > 1260)
                continue;
            ring(x, y, r, 1.5f, fade(key, .38f * (1 - z)));
            for (int k = 0; k < 6; k++) {
                float angle = k * 1.04719755f + .33f * z + path * .3f;
                float u = cosf(angle), v = sinf(angle);
                line(x + u * r, y + v * r, x + u * r * 1.15f, y + v * r * 1.15f, 2, fade(key, 1 - z));
                glow(x + u * r, y + v * r, r * .13f, fade(key, 1 - z));
            }
        }
    }
    glow(x, y, 155 + 260 * fly, 0xcfefffff);
    glow(x, y, 58 + 104 * fly, 0xffffffff);

    float sx = x - (315 + 70 * motion * sinf(5 * p)) * (1 - fly);
    float sy = y + (139 + 37 * motion * sinf(8 * p)) * (1 - fly);
    float span = (550 + 75 * motion * sinf(4 * p)) * (1 - .95f * fly);
    int model = a->p.model;
    ship(sx, sy, span, .89f - .65f * fly, .43f, .12f + motion * .33f * sinf(6 * p),
         model >= 3 ? model + 2 : model, .42f + .58f * ramp, a->time);

    // Printable labels remain stationary even during the final acceleration.
    box(0, 0, 1600, 95, 0x030919ef);
    box(0, 758, 1600, 142, 0x030919f7);
    text(66, 29, 25, key,
         gate ? (english ? "QUICK GATEWAY" : "ゲート転移") : (english ? "LINKED HYPERLANE" : "ハイパーレーン"));
    char label[96];
    snprintf(label, sizeof label, "%s    /    %s", names[from], names[to]);
    center(800, 26, 29, 0xf1f7ffff, label);
    snprintf(label, sizeof label, "T    %.1f s", fmaxf(0, a->passage));
    text(1534 - measure(22, label), 32, 22, 0xd1e4faff, label);
    text(66, 778, 19, port[from], names[from]);
    text(1534 - measure(19, names[to]), 778, 19, port[to], names[to]);
    float end = 250 + 1100 * p;
    line(250, 791, 1350, 791, 2, 0x40608fff);
    line(250, 791, end, 791, 3, key);
    for (int i = 0; i <= 10; i++) {
        float node = 250 + i * 110;
        disk(node, 791, i % 5 ? 2 : 5, node <= end ? key : 0x8aaecbff);
    }
    glow(end, 791, 52, key);
    disk(end, 791, 6, 0xffffffff);
    if (a->dock_on_arrival)
        center(800, 721, 21, key, english ? "ARRIVAL   /   AUTO DOCK" : "到着後   /   ステーションへ自動着艦");
    center(800, 837, 19, 0xb8ccddff,
           english ? "ENTER    Skip         /         ESC    Abort transit"
                   : "ENTER　スキップ　　 / 　　ESC　航行中止");
}
