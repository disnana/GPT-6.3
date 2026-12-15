#include "ops.h"
#include <math.h>

// A bent stream behind the eclipse and a grazing arc in front of the umbra.
// The silhouette follows charge and recovery, while the filaments can keep
// drifting when a full charge is held. Nothing is spawned.
static Color light(Color rgb, float opacity) {
    return (rgb << 8) | (unsigned)(255 * SDL_clamp(opacity, 0.f, 1.f));
}

static void flare(float x, float y, float size, Color rgb, float power) {
    glow(x, y, size * 4, light(rgb, power));
    Color c = light(0xfff6ce, power);
    line(x - size, y, x + size, y, 1.4f, c);
    line(x, y - size * .62f, x, y + size * .62f, 1.4f, c);
}

static void stream(float x, float y, float r, float phase, float power, int segments, bool foreground) {
    float last_x = 0, last_y = 0;
    for (int i = 0; i <= segments; ++i) {
        float u = 2.f * i / segments - 1;
        float edge = 1 - u * u;
        float bend = foreground ? .40f * edge : -.16f * edge - 1.12f * edge / (1 + 7 * u * u);
        float px = x + 3.9f * u * r;
        float py = y + (bend - .72f * u) * r;
        if (i) {
            float shine = .74f + .26f * sinf(phase + (foreground ? 19 : -19) * u);
            float opacity = power * edge;
            Color c = foreground ? 0xffae53 : 0xac72ff;
            line(last_x, last_y, px, py, .34f * r * shine, light(c, .28f * opacity));
            line(last_x, last_y, px, py, 1 + .096f * r * shine, light(c, opacity));
            line(last_x, last_y, px, py, 1.5f, light(0xfff7dd, opacity * shine));
        }
        last_x = px;
        last_y = py;
    }
}

void eclipse_fx(const App *a) {
    bool charging = a->eclipse_charge > 0;
    float age = 4.f - a->eclipse_lock;
    if (!charging && (age < 0 || age >= 1.1f))
        return;
    float x, y, z;
    if (!project(&a->g, a->eclipse_point, &x, &y, &z) || x < -480 || x > 2080 || y < -480 || y > 1380)
        return;

    float motion = a->p.motion * .1f;
    float scale = SDL_clamp(a->g.focal * .34f / z, .6f, 1.5f);
    float f = charging ? a->eclipse_charge * .5f : SDL_clamp(age / .65f, 0.f, 1.f);
    float power = charging ? fminf(1, f * 4) : 1 - f * f;
    float phase = a->g.time * motion;
    float expansion = 1 - (1 - f) * (1 - f);
    float radius = charging ? 14 + 17 * f : (31 + 42 * expansion) * (1 - f * f);
    float r = radius * scale;
    if (!charging) {
        for (int k = 0; k < 2; k++) {
            float wave = (age - k * .13f) / .81f;
            if (wave <= 0 || wave >= 1)
                continue;
            float rem = 1 - wave;
            float d = (32 + (85 + 180 * motion) * (1 - rem * rem)) * scale;
            ring(x, y, d, 1.3f + 3 * rem, light(k ? 0xffca92 : 0x70f7ff, .62f * rem * rem));
        }
    }
    if (r > 2 && power > 0) {
        glow(x, y, r * 5, light(0x7132ff, power * .75f));
        stream(x, y, r, phase * 11, power, 20 + 6 * a->p.quality, false);
        int n = 24 + a->p.quality * 12;
        for (int i = 0; i < n; ++i) {
            float t = 6.2831853f * i / n;
            float crest = .5f + .5f * sinf(7 * t + phase * 4) * cosf(3 * t - phase);
            float dx = cosf(t) * r, dy = sinf(t) * r;
            float length = 1.15f + crest * crest * .8f;
            Color c = i % 3 ? 0xff8751 : 0xbd97ff;
            glow(x + dx, y + dy, r * .87f, light(c, .51f * power));
            tri(x + dx - .08f * dy, y + dy + .08f * dx, x + dx + .08f * dy, y + dy - .08f * dx,
                x + dx * length - dy * .18f, y + dy * length + dx * .18f, light(c, power * crest * .65f));
        }
        // Keep the selected contact visible during the wind-up.
        disk(x, y, r, light(0x0c061d, power * (charging ? .31f : .94f)));
        ring(x, y, r, 2.5f, light(0xfff4d1, power));
        stream(x, y, r, phase * 11, power, 16 + 4 * a->p.quality, true);
        flare(x - 1.27f * r, y + .57f * r, r * .62f, 0xffa334, power);
    }

    // Golden-angle spacing gives a stable constellation at every quality level.
    int count = 12 + 10 * a->p.quality;
    for (int i = 0; i < count; ++i) {
        float seed = (i * 23 % 47) / 47.f;
        float t = charging ? fmodf(seed + phase * .96f, 1.f) : age / 1.1f;
        float angle = i * 2.399963f + phase * (1 + seed);
        float d = charging ? 1.18f * r + scale * (18 + 148 * motion) * (1 - t) * (1 - t)
                           : scale * (37 + (65 + 247 * motion) * (1 + seed) * t * (2 - t));
        float opacity = charging ? power * 4 * t * (1 - t) : (1 - t) * (1 - t);
        float cx = cosf(angle), cy = sinf(angle);
        float px = x + d * cx, py = y + d * cy;
        Color c = i % 2 ? 0x9adfff : 0xffdd90;
        float streak = 2 + motion * (charging ? -14 : 36) * (1 - t);
        line(px, py, px - cx * streak, py - cy * streak, 1.6f, light(c, opacity));
        if (!(i % 3))
            flare(px, py, 4 + 7 * seed, c, opacity);
    }
}
