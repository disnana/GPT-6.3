#include "interior.h"
#include <math.h>

#define DARK 0x101b2bffu
#define CERAMIC 0xcad6dbffu
#define IRON 0x42566affu
#define AMBER 0xffb950feu
#define AQUA 0x5cf6fffeu

// A parcel shuttles along a roller bed between the dispatch lockers.
static void dispatch(Mount m, float t, bool near_view) {
    for (int s = -1; s <= 1; s += 2) {
        mount_box(m, s * 1.23f, 1.49f, -.15f, .57f, 1.22f, .51f, CERAMIC);
        for (int j = 0; j < 3; ++j) {
            float y = 1.1f + .39f * j;
            mount_box(m, s * 1.23f, y, .13f, .52f, .34f, .07f, IRON);
            if (near_view)
                mount_box(m, s * 1.23f, y, .175f, .22f, .029f, .03f, j == 1 ? AMBER : AQUA);
        }
    }
    mount_box(m, 0, .965f, .23f, 1.82f, .11f, .5f, IRON);
    if (near_view)
        for (int i = -7; i <= 7; ++i)
            mount_box(m, .119f * i, 1.024f, .23f, .072f, .039f, .47f, CERAMIC);
    float x = .61f * sinf(1.45f * t);
    mount_box(m, x, 1.23f, .23f, .5f, .38f, .39f, 0xe48640ffu);
    mount_box(m, x, 1.23f, .23f, .08f, .39f, .4f, DARK);
    if (!near_view)
        return;
    mount_box(m, x - .14f, 1.27f, .429f, .135f, .098f, .014f, CERAMIC);
    mount_box(m, 0, 1.87f, .1f, .51f, .15f, .45f, IRON);
    mount_box(m, 0, 1.765f, .18f, .21f, .06f, .18f, AQUA);
    if (fabsf(x) < .235f)
        mount_box(m, 0, 1.23f, .45f, .015f, .37f, .011f, AQUA);
}

// Display a rotating turbine on a cradle with bins of salvaged parts.
static void foundry(Mount m, float t, bool near_view) {
    mount_box(m, 0, 1.08f, -.09f, .42f, .37f, .22f, IRON);
    mount_box(m, 0, 1.53f, -.13f, .34f, .34f, .41f, AMBER);
    mount_box(m, 0, 1.53f, .09f, .24f, .24f, .05f, IRON);
    for (int i = 0; i < 8; ++i) {
        float a = t * .74f + i * .78539816f;
        mount_box(m, .37f * sinf(a), 1.53f + .37f * cosf(a), -.03f, .19f, .19f, .19f, CERAMIC);
    }
    for (int s = -1; s <= 1; s += 2)
        for (int j = 0; j < 2; ++j) {
            float y = 1.09f + .52f * j;
            mount_box(m, s * 1.08f, y, -.02f, .71f, .32f, .58f, IRON);
            mount_box(m, s * 1.08f, y, .28f, .65f, .08f, .026f, j ? AMBER : AQUA);
            if (near_view)
                for (int k = -1; k <= 1; ++k)
                    mount_box(m, s * 1.08f + .17f * k, y + .19f, 0, .13f,
                              k ? .23f : .35f, .24f, j ? 0xaa6339ffu : CERAMIC);
        }
}

// The cabinet loops a perspective track with a banking miniature racer.
static void simulator(Mount m, float t, bool near_view) {
    mount_box(m, 0, 1.54f, -.24f, 2.73f, 1.17f, .22f, IRON);
    mount_box(m, 0, 1.54f, -.11f, 2.63f, 1.07f, .06f, DARK);
    for (int i = 0; i < 9; ++i) {
        float k = fmodf(i + t * 5, 9) / 9;
        for (int s = -1; s <= 1; s += 2)
            mount_box(m, s * (.14f + k) + .1f * sinf(t + k), 1.88f - .81f * k,
                      -.06f, .04f + .13f * k, .018f + .03f * k, .024f, s < 0 ? AQUA : 0xff68bcfeu);
    }
    float x = .36f * sinf(t * 1.75f);
    mount_box(m, x, 1.32f, 0, .13f, .14f, .09f, CERAMIC);
    for (int s = -1; s <= 1; s += 2) {
        mount_box(m, x + s * .12f, 1.3f + s * x * .1f, .01f, .15f, .053f, .08f, AMBER);
        mount_box(m, s * .51f, 1.04f, .32f, .089f, .29f, .1f, IRON);
        mount_box(m, s * .51f, 1.2f, .32f, .122f, .093f, .122f, 0xff68bcfeu);
        if (near_view)
            for (int j = 0; j < 4; ++j)
                mount_box(m, s * (.74f + .122f * j), .926f, .33f, .089f, .045f, .088f, j ? AQUA : AMBER);
    }
}

void port_art(const App *a) {
    static const char *const signs[][2] = {
        {"港運局", "DISPATCH"}, {"部品市場", "PARTS MARKET"}, {"軌道レース", "ORBIT RACE"}};
    int port = port_id(a);
    Color light = (Color[]){AQUA, AMBER, 0xc296fffeu}[port];
    for (int i = 0; i < 3; ++i) {
        int side = i ? 1 : -1;
        Vec pos = {13.13f * side, 0, i == 2 ? 37 : 26};
        float dx = a->walk.x - pos.x, dz = a->walk.z - pos.z;
        float d2 = dx * dx + dz * dz;
        // Keep the counter inside the rail, clear of the walkable floor.
        Mount m = basis_at(pos, -side * 1.57079633f, 0, 0);
        Color paint = (Color[]){0x277f92ffu, 0xc66c32ffu, 0x793e99ffu}[i];
        mount_box(m, 0, 1.31f, -.43f, 3.28f, 2.62f, .17f, DARK);
        mount_box(m, 0, .42f, .01f, 3.19f, .84f, .86f, paint);
        mount_box(m, 0, .85f, .05f, 3.32f, .1f, 1, IRON);
        mount_box(m, 0, .75f, .46f, 3.04f, .035f, .053f, light);
        mount_box(m, 0, 2.39f, .01f, 3.4f, .48f, .95f, paint);
        mount_box(m, 0, 2.39f, .5f, 2.77f, .36f, .055f, DARK);
        Vec label = mounted(m, 0, 2.39f, .54f);
        room_sign(label.x, label.y, label.z, signs[i][english], light);
        if (d2 > 625)
            continue;
        for (int s = -1; s <= 1; s += 2) {
            mount_box(m, s * 1.57f, 1.52f, -.08f, .12f, 1.29f, .59f, IRON);
            mount_box(m, s * 1.57f, 1.52f, .23f, .037f, 1.18f, .041f, light);
        }
        bool close = d2 < 100;
        if (!i)
            dispatch(m, a->time, close);
        else if (i == 1)
            foundry(m, a->time, close);
        else
            simulator(m, a->time, close);
    }
}
