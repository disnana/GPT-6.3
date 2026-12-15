#include "interior.h"
#include <math.h>

// The post runs up its local Y axis. The exterior glazing seat is at +Z;
// every trim piece and fastener is positioned in that same frame.
typedef struct {
    float pitch, roll, length;
    Vec foot, across, up, back;
} Post;

#define RUBBER 0x081018ffu
#define FRAME 0x172533ffu
#define BAND 0x30414fffu
#define METAL 0x506471ffu
#define INLAY 0x91a0a4ffu
#define AMBER 0xff9d32feu

static Post pillar(float side) {
    const float dx = -.28f * side, dy = 1.02f, dz = .25f;
    float length = sqrtf(dx * dx + dy * dy + dz * dz);
    float pitch = -atan2f(dz, dy), roll = -asinf(dx / length);
    float s = sinf(roll), c = cosf(roll), p = sinf(pitch), q = cosf(pitch);
    return (Post){pitch,
                  roll,
                  length,
                  {.84f * side, 1.22f, 3.69f},
                  {side * c, side * s * q, -side * s * p},
                  {dx / length, dy / length, dz / length},
                  {0, -p, -q}};
}

static void trim(const Post *r, float u, float v, float z, float w, float h, float d, Color c) {
    Vec center = {r->foot.x + r->across.x * u + r->up.x * v,
                  r->foot.y + r->across.y * u + r->up.y * v + r->back.y * z,
                  r->foot.z + r->across.z * u + r->up.z * v + r->back.z * z};
    angled_box(center, (Vec){w, h, d}, 0, r->pitch, r->roll, c);
}

static void rail(const Post *r) {
    float h = r->length;
    trim(r, 0, h * .5f, -.013f, .068f, h, .056f, RUBBER);
    trim(r, 0, h * .5f, .011f, .054f, h, .036f, FRAME);
    trim(r, -.024f, h * .5f, .030f, .004f, h, .004f, METAL);
    trim(r, .021f, h * .5f, .030f, .008f, h, .005f, BAND);
    // Overlapping shoulder plates narrow towards the crown.
    for (int i = 0; i < 4; ++i) {
        float width = .034f - i * .003f;
        float mid = (i + .5f) * h * .25f;
        trim(r, -.002f, mid, .032f, width, h * .25f - .006f, .009f, BAND);
        trim(r, -.002f, mid, .037f, width - .007f, h * .25f - .019f, .004f, RUBBER);
        trim(r, -.002f, mid, .039f, .004f, h * .25f - .057f, .002f, AMBER);
    }
    // Lower hinge, locking saddle, and crown splice.
    for (int i = 0; i < 3; ++i) {
        float v = i == 0 ? .118f : i == 1 ? .54f : .946f;
        float width = .108f - .016f * i, height = .151f - .032f * i;
        trim(r, 0, v, 0, width, height, .088f, FRAME);
        trim(r, 0, v, .045f, width - .009f, height - .014f, .006f, BAND);
        trim(r, 0, v, .049f, width - .02f, .022f, .006f, RUBBER);
        trim(r, 0, v, .053f, width * .38f, .009f, .006f, METAL);
        for (int j = -1; j <= 1; j += 2) {
            float y = v + j * (height * .5f - .019f);
            trim(r, 0, y, .050f, .016f, .016f, .004f, RUBBER);
            trim(r, 0, y, .053f, .010f, .010f, .004f, INLAY);
            trim(r, 0, y, .056f, .007f, .002f, .002f, FRAME);
        }
    }
}

void canopy_draw(const App *a) {
    (void)a;
    room_box(0, 2.24f, 3.94f, 1.17f, .101f, .092f, FRAME);
    room_box(0, 2.191f, 3.944f, 1.11f, .014f, .080f, RUBBER);
    room_box(0, 2.183f, 3.924f, 1.09f, .004f, .012f, METAL);
    for (int s = -1; s <= 1; s += 2) {
        Post r = pillar((float)s);
        rail(&r);
        // Side glazing rails run aft from the arch.
        angled_box((Vec){.575f * s, 2.23f, 3.27f}, (Vec){.08f, .086f, 1.35f}, -.023f * s, 0, 0, FRAME);
        angled_box((Vec){.575f * s, 2.184f, 3.27f}, (Vec){.037f, .008f, 1.32f}, -.023f * s, 0, 0, BAND);
        room_box(.833f * s, 1.23f, 3.31f, .078f, .105f, .80f, FRAME);
        room_box(.833f * s, 1.286f, 3.31f, .05f, .01f, .79f, METAL);
        room_box(.553f * s, 2.226f, 3.94f, .103f, .113f, .109f, BAND);
        room_box(.553f * s, 2.168f, 3.94f, .084f, .006f, .064f, FRAME);
        room_box(.553f * s, 2.164f, 3.94f, .014f, .004f, .014f, INLAY);
        room_box(.425f * s, 2.183f, 3.963f, .122f, .004f, .006f, AMBER);
    }
}
