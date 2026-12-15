#include "interior.h"
#include <math.h>

// Work entirely in metres, including the scan beam, so a cabin post or the
// wreck itself can obscure the drone. The room pass clips the near plane.
static Mount salvage_axis(Vec from, Vec to, float *length) {
    float x = to.x - from.x, y = to.y - from.y, z = to.z - from.z;
    float flat = hypotf(x, z);
    *length = hypotf(y, flat);
    return basis_at(from, atan2f(x, z), atan2f(y, flat), 0);
}

static void salvage_bot(Mount hull, float radius, float age, float progress, float pixels, int side,
                        bool capture) {
    const Color optic = capture ? 0xffce61fe : 0x49dcfffe;
    float phase = 1.45f * age + side * 1.7f;
    float span = 4.6f * radius;
    float height = (6.5f + 1.5f * cosf(phase)) * radius;
    Vec at = mounted(hull, side * height * cosf(phase), side * height * sinf(phase),
                     span * (.5f - progress));
    Vec aim = mounted(hull, 0, 0, span * (.5f - progress) + .9f * sinf(age * 6));
    float length;
    Mount bot = salvage_axis(at, aim, &length);
    // The tracer moves towards the collector. A narrow beam widens only
    // enough to remain legible at low projected sizes.
    float width = SDL_clamp(1.15f / pixels, .04f, .26f);
    mount_box(bot, 0, 0, length * .5f, width, width, length, capture ? 0xe89635fe : 0x1688aafe);
    mount_box(bot, 0, 0, length * (1 - fmodf(age * 2.4f, 1)), 2 * width, 2 * width, .55f, optic);
    mount_box(bot, 0, 0, 0, 1.55f, .96f, 1.45f, 0xeb9a39ff);
    mount_box(bot, 0, 0, .76f, .86f, .51f, .18f, optic);
    for (int s = -1; s <= 1; s += 2) {
        mount_box(bot, s * .96f, 0, 0, .48f, .68f, 1.8f, 0x40576eff);
        mount_box(bot, s * .96f, 0, -.91f, .43f, .42f, .18f, optic);
        if (pixels > 5) {
            mount_box(bot, s * .76f, -.42f, .96f, .17f, .23f, 1.18f, 0xc8d7e2ff);
            mount_box(bot, s * .66f, -.42f, 1.54f, .33f, .2f, .28f, 0xffbe69fe);
        }
    }
}

void recovery_draw(const App *a) {
    const Game *g = &a->g;
    if (g->hyper)
        return;
    bool started = false;
    for (size_t i = 0; i < SDL_arraysize(a->recovery.wrecks); ++i) {
        const Wreck *w = &a->recovery.wrecks[i];
        if (w->life <= 0)
            continue;
        float x, y, depth;
        if (!project(g, w->pos, &x, &y, &depth))
            continue;
        float pixels = (g->focal > 0 ? g->focal : 730) / depth;
        float r = .6f + .45f * w->grade;
        float margin = 11 * r * pixels;
        if (margin < 4 || x < -margin || y < -margin || x > 1600 + margin || y > 900 + margin)
            continue;
        if (!started) {
            room_begin_space(a);
            started = true;
        }
        float age = w->age, seed = (float)i * 2.399963f;
        Mount h = basis_at(w->pos, seed + .21f * age + .63f, -.33f + .14f * age, seed - .19f * age);
        // A split pressure vessel with one intact shoulder and exposed ribs.
        mount_box(h, 0, 0, 0, 3.5f*r, 2.6f*r, 8*r, 0x354354ff);
        mount_box(h, 0, .1f*r, 2.1f*r, 4*r, 3*r, 4.6f*r, 0x8d9aa5ff);
        mount_box(h, 0, 1.56f*r, 1.3f*r, 3.3f*r, .3f*r, 1.2f*r, 0xab472aff);
        for (int s = -1; s <= 1; s += 2) {
            float tip = s > 0 ? 6.8f : 3.4f;
            room_hull_face(mounted(h, s*r, 0, 2*r), mounted(h, s*tip*r, .7f*r, -2*r),
                           mounted(h, s*tip*r, .55f*r, -3.4f*r), mounted(h, s*r, 0, -2.7f*r),
                           0x606f81ff);
            float beam = s > 0 ? 5 : 3;
            mount_box(h, s*1.44f*r, .88f*r, -4*r, .32f*r, .42f*r, beam*r, 0x8d7059ff);
            mount_box(h, s*1.44f*r, .88f*r, -(4 + beam*.5f)*r, .36f*r, .46f*r, .26f*r, 0xff732efe);
            if (margin > 31)
                for (int n = 0; n < 4; ++n)
                    mount_box(h, s*1.8f*r, -.1f*r, (-.5f - n)*r, .35f*r, 2.5f*r, .2f*r, 0x798491ff);
        }
        if (w->working) {
            bool capture = can_capture(a, w);
            salvage_bot(h, r, age, w->progress, pixels, 1, capture);
            if (w->grade > 1)
                salvage_bot(h, r, age, w->progress, pixels, -1, capture);
        }
    }
    if (started)
        room_end();
}
