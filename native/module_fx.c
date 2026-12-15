#include "ops.h"
#include <math.h>

// Tint and geometry identify each active bank independently, even during linked fire.
static const Color palette[4][4] = {
    {0x44edffff, 0xff82edff, 0x4affbfff, 0xff684aff},
    {0xffad46ff, 0xffde85ff, 0x78ffedff, 0xf66acaff},
    {0xad82ffff, 0x77dbffff, 0xff7552ff, 0xffde91ff},
    {0x64a2ffff, 0xb989ffff, 0xffce5bff, 0x45ffcbff},
};
static const float tau = 6.2831853f;
static const Color ice = 0xf1fcffff;
typedef struct {
    float x, y;
} Point;
static float unit(float f) { return fmaxf(0, fminf(1, f)); }
static Color fade(Color c, float strength) { return (c & 0xffffff00u) | (unsigned)(255 * unit(strength)); }
static Point along(Point a, Point b, float t) {
    return (Point){a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}
static Point polar(Point p, float angle, float r, float aspect) {
    return (Point){p.x + cosf(angle) * r, p.y + sinf(angle) * r * aspect};
}
static void stroke(Point a, Point b, float w, Color c) { line(a.x, a.y, b.x, b.y, w, c); }
static void ribbon(Point a, Point b, float w, Color c, float strength) {
    stroke(a, b, w * 4, fade(c, strength * .14f));
    stroke(a, b, w * 1.8f, fade(c, strength * .76f));
    stroke(a, b, w * .55f, fade(ice, strength));
}
static void arc(Point p, float angle, float span, float r, float aspect, int steps, float w, Color c) {
    Point prev = polar(p, angle, r, aspect);
    for (int i = 1; i <= steps; i++) {
        Point next = polar(p, angle + span * i / steps, r, aspect);
        stroke(prev, next, w, c);
        prev = next;
    }
}
static bool visible(const Game *g, Vec v, Point *p, float *depth) {
    return project(g, v, &p->x, &p->y, depth) && p->x > -220 && p->x < 1820 && p->y > -220 && p->y < 1120;
}

// Match the roll and screen scale of the player hull in field.c. For a cockpit
// the emitters sit outside the canopy and only the upper trails are visible.
static Point emitter(const App *a, int sign, int slot) {
    if (a->p.view == 1 || a->p.view == 3)
        return (Point){800 + sign * (465 + slot * 38), 677 + slot * 16};
    int model = a->g.model;
    float beam = hull_beam(model);
    float scale = (a->p.view == 2 ? 1.30f : 1.f) * (213 + beam * 5.2f) * 112 * hull_scale(model) / beam;
    float dx = sign * scale * (.32f - .051f * slot);
    return (Point){800 + dx, (a->p.view == 2 ? 593 : 613) - sinf(a->g.roll) * dx};
}

static void pulse(const App *a, Point p, int type, float t, float motion, Color c) {
    float f = unit((1 - t) * 3);
    for (int sign = -1; sign <= 1; sign += 2) {
        Point start = emitter(a, sign, 0);
        Point dest = p;
        float depth;
        if (type == 1 && sign == 1 && a->arsenal.split) {
            Point echo;
            if (visible(&a->g, a->arsenal.echo, &echo, &depth))
                dest = echo;
        }
        glow(start.x, start.y, 52, fade(c, 1 - t));
        float lead = unit(.28f + t * 1.25f);
        Point tip = along(start, dest, lead);
        if (type == 3) {
            // Comet: a white nucleus and two tapered streamers shed from each wing.
            Point tail = along(start, dest, unit(lead - .52f));
            float angle = atan2f(tip.y - start.y, tip.x - start.x) + tau * .25f;
            for (int k = -1; k <= 1; k += 2) {
                Point edge = polar(tip, angle, k * 7, 1);
                Point split = polar(tail, angle, k * (6 + 18 * motion), 1);
                tri(tip.x, tip.y, edge.x, edge.y, split.x, split.y, fade(c, f * .82f));
                stroke(split, edge, 1.3f, fade(0xffc35aff, f));
            }
            ribbon(tail, tip, 4, c, f);
            disk(tip.x, tip.y, 4.7f, fade(ice, f));
            glow(tip.x, tip.y, 53, fade(c, f));
            continue;
        }
        ribbon(along(start, dest, unit(lead - .42f)), tip, 3.2f, c, f);
        glow(tip.x, tip.y, 24, fade(c, f));
        if (type == 2) {
            // Siphon draws energy back along a second bowed filament.
            Point prev = dest;
            for (int j = 1; j <= 12; j++) {
                float k = j / 12.f;
                Point next = along(dest, start, k);
                next.x += sign * 28 * sinf(k * tau * .5f);
                float wave = unit(1 - fabsf(k - t) * 5);
                stroke(prev, next, 1 + wave * 4, fade(c, f * (.37f + .63f * wave)));
                if (wave > .65f)
                    glow(next.x, next.y, 24, fade(c, f * wave * motion));
                prev = next;
            }
        }
        if (type == 1)
            ring(dest.x, dest.y, 10 + 15 * t, 1.6f, fade(c, f * .88f));
    }
}

static void lance(const App *a, Point p, int type, float t, float motion, float scale, Color c) {
    float f = 1 - t;
    for (int sign = -1; sign <= 1; sign += 2) {
        Point start = emitter(a, sign, 1);
        if (type == 2) {
            // Aurora's two rails merge into one luminous spine.
            Point joint = along((Point){800, start.y}, p, .22f);
            ribbon(start, joint, 4, c, f);
            if (sign < 0)
                ribbon(joint, p, 9, c, f);
            Point prev = joint;
            for (int i = 1; i <= 28; i++) {
                float k = i / 28.f;
                Point next = along(joint, p, k);
                next.x += sign * 17 * sinf(k * tau * .5f) * sinf(k * tau * 2 + t * motion * 6);
                stroke(prev, next, 2.8f, fade(sign < 0 ? 0x8592ffff : 0x70ffbaff, f));
                prev = next;
            }
        } else {
            ribbon(start, p, type == 1 ? 3 : 5, c, f);
            glow(start.x, start.y, 58, fade(c, f));
        }
    }
    if (type == 3) {
        // Brand: four barbs close into a seal around the marked contact.
        float r = 16 + fminf(32, 10 * scale) + 36 * f * f * motion;
        float angle = t * motion * .56f;
        arc(p, angle, tau, r, 1, 4, 2.8f, fade(c, unit(f * 2)));
        for (int i = 0; i < 4; i++) {
            float u = angle + i * tau * .25f;
            Point tip = polar(p, u, r * .42f, 1), left = polar(p, u - .19f, r * .81f, 1);
            Point right = polar(p, u + .19f, r * .81f, 1);
            tri(tip.x, tip.y, left.x, left.y, right.x, right.y, fade(ice, f));
            arc(p, u - .38f, .76f, r * 1.21f, 1, 6, 2, fade(c, f));
        }
    } else if (type == 1) {
        float r = 12 + fminf(144, scale * 92) * (1 - f * f);
        ring(p.x, p.y, r, 3, fade(c, f));
        ring(p.x, p.y, r * .85f, 1.2f, fade(ice, f * .78f));
        for (int i = 0; i < 12; i++) {
            float u = i * tau / 12;
            stroke(polar(p, u, r, 1), polar(p, u, r + 16 * f, 1), 2, fade(c, f));
        }
    } else {
        float x = (type == 2 ? 134 : 80) * f;
        stroke((Point){p.x - x, p.y}, (Point){p.x + x, p.y}, 2, fade(ice, f));
    }
    glow(p.x, p.y, 95, fade(c, f));
}

static void field(Point p, int type, float life, float radius, float motion, Color c) {
    float f = unit(life * 5);
    float spin = (1.8f - life) * motion * 2.6f;
    if (type == 3) {
        // Dawn: the boundary stays at the gameplay radius; sunlight sweeps outward.
        arc(p, 0, tau, radius, 1, 48, 1.7f, fade(c, f * .8f));
        glow(p.x, p.y, radius, fade(c, f * .37f));
        for (int i = 0; i < 16; i++) {
            float u = i * tau / 16 + spin * .09f;
            float phase = fmodf((1.8f - life) * motion * 1.6f + i * .375f, 1);
            float r = radius * (.24f + .76f * phase);
            Point left = polar(p, u - .11f, r * .64f, 1), right = polar(p, u + .11f, r * .64f, 1);
            Point tip = polar(p, u, r, 1);
            float strength = f * 4 * phase * (1 - phase);
            tri(left.x, left.y, right.x, right.y, tip.x, tip.y, fade(c, strength * .53f));
            stroke(left, tip, 1.6f, fade(ice, strength));
            glow(tip.x, tip.y, 18, fade(c, strength));
        }
        ribbon(polar(p, 0, radius * .62f, 1), polar(p, tau * .5f, radius * .62f, 1), 2, c, f);
        return;
    }
    if (type == 2 && life <= .35f) {
        float t = 1 - life / .35f;
        float r = radius * (.12f + .88f * sqrtf(t));
        ring(p.x, p.y, r, 2 + 6 * f, fade(c, f * .85f));
        arc(p, .13f, tau, 1.18f * r, .38f, 52, 2.4f, fade(ice, f * .86f));
        glow(p.x, p.y, radius, fade(c, f * .68f));
        for (int i = 0; i < 18; i++) {
            float u = i * 2.39996f;
            stroke(polar(p, u, r * .74f, 1), polar(p, u, r * (.84f + .06f * (i % 6)), 1), 2,
                   fade(c, f * motion));
        }
        return;
    }
    float r = radius * (type == 2 ? .12f + .88f * unit((life - .35f) / 1.45f) : 1);
    glow(p.x, p.y, r, fade(c, .28f * f));
    if (type == 1) {
        // Six ice facets retain their silhouettes even with glow disabled.
        arc(p, 0, tau, r, 1, 6, 1.4f, fade(c, .58f * f));
        for (int i = 0; i < 6; i++) {
            float u = i * tau / 6;
            Point tip = polar(p, u, r * .32f, 1), base = polar(p, u, r * .88f, 1);
            Point edge = polar(p, u - .13f, r * .67f, 1), other = polar(p, u + .13f, r * .67f, 1);
            tri(base.x, base.y, edge.x, edge.y, tip.x, tip.y, fade(c, .49f * f));
            tri(base.x, base.y, other.x, other.y, tip.x, tip.y, fade(ice, .15f * f));
            stroke(base, edge, 1.7f, fade(ice, .8f * f));
            stroke(edge, tip, 1.4f, fade(c, .73f * f));
        }
    } else {
        // Alternating spiral tails wind towards an accretion disc.
        for (int i = 0; i < 3; i++) {
            float u = spin + i * tau / 3;
            Point prev = polar(p, u, r, .69f);
            for (int j = 1; j <= 28; j++) {
                float k = j / 28.f;
                Point next = polar(p, u + 3.5f * k, r * (1 - .86f * k), .69f);
                stroke(prev, next, 1 + 2 * k, fade(c, k * f));
                prev = next;
            }
        }
        arc(p, 0, tau, r * .28f, .45f, 36, 2, fade(ice, f));
        glow(p.x, p.y, 42, fade(c, f * .85f));
        if (type == 0)
            disk(p.x, p.y, .07f * r, fade(0x170d31ff, f));
    }
}

static void wave(const App *a, Point p, int type, float t, Color c) {
    float f = 1 - t;
    bool eclipse = type == 1;
    Point ship = {800, (a->p.view == 0 || a->p.view == 2) ? 610 : 450};
    if (type == 3) {
        // Echo: successive crests radiate from the ship, even with the target off screen.
        for (int j = 0; j < 3; j++) {
            float r = (118 + 254 * t) * (1 - .23f * j);
            for (int i = 0; i < 6; i++) {
                float u = tau * i / 6;
                arc(ship, u - .46f, .92f, r, .57f, 7, 3 - .6f * j, fade(j == 1 ? ice : c, f));
                if (j == 0) {
                    Point node = polar(ship, u, r, .57f);
                    glow(node.x, node.y, 44, fade(c, f));
                }
            }
        }
        return;
    }
    Point center = eclipse ? ship : p;
    float radius = (eclipse ? 330 : 210) * (.28f + .72f * t);
    float aspect = eclipse ? .48f : .82f;
    int n = eclipse ? 16 : 10;
    for (int i = 0; i < n; i++) {
        float u = i * tau / n;
        arc(center, u, tau * .83f / n, radius, aspect, 5, 2.5f, fade(c, f));
        if (type == 0) {
            stroke(polar(center, u, radius * .82f, aspect), polar(center, u, radius, aspect), 2,
                   fade(c, f * .69f));
        } else if (type == 2) {
            Point start = polar(center, u, radius, aspect);
            stroke(start, polar(center, u, radius * 1.16f, aspect), 3, fade(c, f));
            glow(start.x, start.y, 39, fade(c, f * .85f));
        }
    }
    arc(center, 0, tau, radius * .87f, aspect, 60, 1.4f, fade(c, .77f * f));
}

void module_fx(const App *a) {
    const arsenalState *s = &a->arsenal;
    const Game *g = &a->g;
    float depth, motion = unit(a->p.motion * .2f);
    float focal = g->focal > 0 ? g->focal : 730;
    Point p = {0};
    if (s->well_life > 0 && visible(g, s->well, &p, &depth)) {
        int type = a->p.module[2];
        float r = fminf(178, focal * (float[]){85, 113, 125, 145}[type] / depth);
        field(p, type, s->well_life, r, motion, palette[2][type]);
    }
    for (int slot = 0; slot < 4; slot++) {
        if (s->flash[slot] <= 0)
            continue;
        int type = a->p.module[slot];
        if (!(slot == 3 && (type == 1 || type == 3)) && !visible(g, s->beam[slot], &p, &depth))
            continue;
        Color c = palette[slot][type];
        float t = 1 - unit(s->flash[slot] / (slot == 0 ? .09f : .25f));
        if (slot == 0)
            pulse(a, p, type, t, motion, c);
        else if (slot == 1)
            lance(a, p, type, t, motion, focal / depth, c);
        else if (slot == 2) {
            for (int sign = -1; sign <= 1; sign += 2)
                ribbon(emitter(a, sign, slot), p, 2.5f, c, (1 - t) * .75f);
        } else
            wave(a, p, type, t, c);
    }
}
