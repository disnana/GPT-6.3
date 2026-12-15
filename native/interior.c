#include "interior.h"
#include <math.h>

// Brushed gunmetal, ceramic skins, rubber seals and edge lighting.
#define VOID 0x08111affu
#define SEAL 0x142331ffu
#define STEEL 0x334958ffu
#define PLATE 0x536975ffu
#define LIGHT 0xb9cbd0ffu
#define IVORY 0xe1dfcfffU
#define SAFETY 0xec8737ffu
#define ICE 0x67effffeu
#define WHITE 0xe2f9fffeu
#define BLUE 0x82aefffeu
#define GOLD 0xffb151feu
#define LIME 0x86ffc3feu
#define LILAC 0xc9a1fffeu
#define RED 0xff674dfeu

// Face-local coordinates. u runs along the wall, v extends into the room.
typedef struct {
    float x, z;
    int side;
} Wall;
static void panel(Wall wall, float u, float y, float v, float w, float h, float d, Color color) {
    if (wall.side)
        room_box(wall.x - wall.side * v, y, wall.z + u, d, h, w, color);
    else
        room_box(wall.x + u, y, wall.z + (wall.z < 0 ? v : -v), w, h, d, color);
}
static void screen(Wall wall, float u, float y, float v, float w, float h, Color tint, float t) {
    panel(wall, u, y, v, w, h, .065f, STEEL);
    panel(wall, u, y, v + .036f, w - .045f, h - .045f, .015f, VOID);
    (void)t;
    // Chamfered monitor housing, status LED and captive fasteners.
    panel(wall, u, y + h * .5f, v + .036f, w, .026f, .065f, LIGHT);
    panel(wall, u + w * .29f, y - h * .48f, v + .05f, .086f, .009f, .018f, tint);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2)
            panel(wall, u + i * (w * .5f - .016f), y + j * (h * .5f - .017f), v + .04f, .015f, .015f, .013f,
                  SEAL);
}
static void hatch(float z, float time, float width, float height, bool docked) {
    float side = (width - 2.30f) * .5f;
    if (docked) {
        for (int s = -1; s <= 1; s += 2) {
            room_box(s * (1.15f + side * .5f), height * .5f, z - .05f, side, height, .10f, PLATE);
            room_box(s * 1.31f, 1.38f, z + .08f, .32f, 2.76f, .22f, STEEL);
            room_box(s * 1.21f, 1.30f, z + .20f, .044f, 2.60f, .04f, ICE);
        }
        room_box(0, (height + 2.60f) * .5f, z - .05f, 2.30f, height - 2.60f, .10f, PLATE);
        room_box(0, 2.69f, z + .08f, 2.30f, .18f, .23f, STEEL);
        room_box(0, 2.68f, z + .21f, 2.48f, .044f, .04f, WHITE);
        room_box(0, -.015f, z, 2.30f, .031f, .20f, PLATE);
        return;
    }
    room_box(0, height * .5f, z - .10f, width, height, .20f, PLATE);
    Wall w = {0, z, 0};
    panel(w, 0, 1.4f, .07f, 2.8f, 2.8f, .16f, STEEL);
    panel(w, 0, 1.32f, .16f, 2.38f, 2.64f, .10f, VOID);
    for (int s = -1; s <= 1; s += 2) {
        panel(w, .559f * s, 1.27f, .22f, 1.09f, 2.54f, .08f, PLATE);
        panel(w, .55f * s, 1.66f, .27f, .94f, 1.47f, .036f, LIGHT);
        panel(w, .55f * s, 1.77f, .30f, .68f, .42f, .04f, SEAL);
        panel(w, .55f * s, 1.77f, .33f, .59f, .32f, .025f, VOID);
        panel(w, .11f * s, 1.2f, .31f, .066f, .41f, .035f, STEEL);
        panel(w, 1.29f * s, 1.32f, .20f, .075f, 2.46f, .13f, GOLD);
        for (int i = 0; i < 5; i++)
            panel(w, (.20f + .17f * i) * s, .47f, .27f, .083f, .13f, .026f, SAFETY);
    }
    panel(w, 0, 2.70f, .235f, 1.6f, .05f, .04f, WHITE);
    panel(w, .94f, 1.24f, .33f, .115f, .12f, .04f, sinf(3 * time) > 0 ? LIME : ICE);
}
static void console(Wall w, Color c, float t) {
    panel(w, 0, 1.08f, .17f, 1.95f, 2.16f, .35f, SEAL);
    panel(w, 0, .51f, .29f, 1.82f, .96f, .49f, PLATE);
    panel(w, 0, .51f, .54f, 1.51f, .61f, .035f, VOID);
    for (int j = 0; j < 4; j++)
        panel(w, 0, .305f + j * .13f, .576f, 1.45f, .066f, .07f, STEEL);
    panel(w, 0, 1.04f, .41f, 2, .11f, .75f, LIGHT);
    panel(w, 0, 1.11f, .59f, 1.87f, .05f, .27f, VOID);
    for (int j = 0; j < 7; j++)
        panel(w, (j - 3) * .245f, 1.15f, .59f, .165f, .042f, .145f, j % 3 ? PLATE : c);
    screen(w, -.23f, 1.6f, .368f, 1.23f, .70f, c, t);
    for (int j = 0; j < 2; j++) {
        panel(w, .65f, 1.425f + j * .32f, .38f, .36f, .24f, .07f, STEEL);
        panel(w, .65f, 1.425f + j * .32f, .428f, .22f, .045f, .032f, j ? c : WHITE);
    }
    panel(w, 0, 2.16f, .27f, 2.18f, .13f, .56f, PLATE);
    panel(w, 0, 2.12f, .56f, 1.79f, .04f, .034f, c);
}
// Each moving cap seats inside a fixed, metal-rimmed rubber boot. Keep the
// cap centre and uncovered footprint in sync with the seated picking ray.
static void rocker(const App *a, int index, float x, bool hover) {
    const Color channels[] = {BLUE, LIME, ICE, GOLD, LILAC};
    bool live = !a->walk.docked;
    bool on = live && helm_lit(a, index);
    float travel = live ? SDL_clamp(helm_press(a, index), 0.f, 1.f) : 0;
    float top = .655f - .018f * travel;
    Color stripe = travel > .5f ? WHITE : hover ? GOLD : on ? channels[index / 4] : STEEL;
    Color cap = hover ? PLATE : on ? STEEL : SEAL;
    const float z = 4.49f;
    room_box(x, .599f, z, .186f, .008f, .210f, hover ? GOLD : LIGHT);
    room_box(x, .607f, z, .174f, .008f, .198f, VOID);
    // Telescoping stem remains seated as the switch bottoms out.
    float stem = top - .016f - .611f;
    room_box(x, .611f + stem * .5f, z, .134f, stem, .152f, STEEL);
    room_box(x, top - .008f, z, .146f, .016f, .164f, cap);
    room_box(x, top + .0015f, z + .048f, .106f, .003f, .022f, stripe);
    room_box(x, top + .0015f, z - .028f, .106f, .003f, .009f, hover ? WHITE : LIGHT);
    if (a->p.structures) {
        room_box(x, top + .0015f, z - .050f, .106f, .003f, .009f, PLATE);
        // A second witness light on the front lip stays visible at shallow angles.
        room_box(x, top - .008f, z - .083f, .059f, .008f, .002f, on ? channels[index / 4] : VOID);
    }
}

static void cabin(const App *a) {
    float t = a->time;
    bool docked = a->walk.docked;
    int focus = docked ? -1 : helm_focus(a);
    room_box(0, -.105f, 0, 6.62f, .19f, 10.2f, VOID);
    room_box(0, 3.41f, 0, 6.62f, .20f, 10.2f, SEAL);
    hatch(-5, t, 6.62f, 3.30f, docked);
    room_box(0, .49f, 5.10f, 6.62f, .98f, .20f, STEEL);
    room_box(0, 3.12f, 5.10f, 6.62f, .36f, .20f, STEEL);
    for (int j = 0; j < 10; j++) {
        float z = j - 4.5f;
        room_box(0, -.014f, z, 2.14f, .028f, .975f, STEEL);
        room_box(0, 3.285f, z, 1.94f, .055f, .96f, PLATE);
        for (int s = -1; s <= 1; s += 2) {
            room_box(s * .995f, .004f, z, .055f, .008f, .85f, j % 3 ? LIGHT : ICE);
            room_box(s * 1.16f, 3.25f, z, .21f, .13f, .91f, j % 3 ? WHITE : STEEL);
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        room_box(s * 2.145f, -.015f, 0, 2.10f, .03f, 10, PLATE);
        room_box(s * 2.84f, 1.95f, 5.07f, .88f, 2.08f, .19f, STEEL);
        room_box(s * 2.51f, 1.95f, 4.87f, .18f, 2.06f, .23f, LIGHT);
        room_box(s * 3.31f, 1.65f, 0, .21f, 3.31f, 10.2f, SEAL);
        for (int j = 0; j < 5; j++) {
            float z = j * 2 - 4;
            room_box(s * 3.18f, 1.56f, z, .09f, 3.07f, 1.96f, PLATE);
            room_box(s * 3.02f, 2.92f, z, .42f, .6f, 1.95f, LIGHT);
            room_box(s * 2.8f, 2.82f, z, .03f, .09f, 1.49f, STEEL);
            room_box(s * 3.07f, .15f, z, .28f, .30f, 1.98f, STEEL);
            room_box(s * 2.92f, .19f, z, .04f, .041f, 1.81f, ICE);
            if (j == 2)
                continue;
            // Cargo cabinets and recessed auxiliary power channels.
            Wall side = {s * 3.2f, z, s};
            for (int k = -1; k <= 1; k += 2) {
                float u = .4f * k;
                panel(side, u, 1.42f, .14f, .77f, 1.98f, .19f, SEAL);
                panel(side, u, 1.42f, .23f, .68f, 1.88f, .07f, LIGHT);
                panel(side, u, 1.46f, .31f, .25f, .061f, .07f, VOID);
                panel(side, u, 2.19f, .27f, .44f, .05f, .022f, j % 2 ? SAFETY : PLATE);
                panel(side, u + .22f, 1.8f, .274f, .04f, .086f, .03f, j % 2 ? LIME : GOLD);
            }
        }
        for (int i = 0; i < 4; i++) {
            float z = i * 2 - 3;
            room_box(s * 2.99f, 1.55f, z, .45f, 3.1f, .15f, VOID);
            room_box(s * 2.75f, 1.55f, z, .065f, 2.49f, .15f, STEEL);
            room_box(s * 2.45f, 2.98f, z, .88f, .48f, .20f, STEEL);
            room_box(s * 1.09f, 3.17f, z, 2.25f, .22f, .19f, VOID);
        }
        console((Wall){s * 3.2f, 0, s}, s < 0 ? GOLD : ICE, t);
    }
    Wall bridge = {0, 5, 0};
    panel(bridge, 0, .27f, .33f, 6.20f, .54f, .66f, VOID);
    panel(bridge, 0, .56f, .35f, 6.28f, .07f, .78f, PLATE);
    panel(bridge, 0, 2.95f, .18f, 5.20f, .10f, .42f, VOID);
    panel(bridge, 0, 3.06f, .24f, 4.92f, .033f, .05f, WHITE);
    for (int i = -2; i <= 2; i++) {
        float x = i * 1.07f;
        panel(bridge, x, .78f, .085f, 1.05f, .43f, .16f, SEAL);
        screen(bridge, x, .79f, .189f, .96f, .36f, i == 0 ? ICE : i % 2 ? GOLD : BLUE, t + i);
        for (int k = 0; k < 4; k++) {
            int index = (i + 2) * 4 + k;
            rocker(a, index, x + (k - 1.5f) * .22f, index == focus);
        }
    }
    room_sign(-2.60f, 2.40f, 0, english ? "REACTOR" : "動力炉", GOLD);
    room_sign(2.60f, 2.40f, 0, english ? "NAVIGATION" : "航路図", ICE);
    room_sign(0, 2.88f, -4.63f, english ? "AIRLOCK" : "エアロック", WHITE);
}

static void counter(int side, float z, int id, float t) {
    Wall w = {8 * side, z, side};
    const Color tint[] = {GOLD, LILAC, ICE, LIME};
    const char *jp[] = {"交易所", "傭兵ギルド", "格納庫", "居住区"};
    const char *en[] = {"TRADE", "MERCENARIES", "HANGAR", "CREW"};
    Color c = tint[id];
    panel(w, 0, 1.87f, .11f, 5.83f, 3.74f, .24f, VOID);
    panel(w, 0, 3.50f, .45f, 6.04f, .32f, 1.04f, STEEL);
    panel(w, 0, 3.32f, .94f, 5.88f, .064f, .14f, c);
    panel(w, 0, 2.89f, .27f, 5.49f, .75f, .13f, SEAL);
    for (int k = -1; k <= 1; k += 2) {
        panel(w, k * 2.69f, 1.57f, .36f, .26f, 3.15f, .66f, LIGHT);
        panel(w, k * 2.69f, 1.84f, .71f, .08f, 2.48f, .08f, c);
        panel(w, k * 1.86f, 1.17f, .22f, 1.16f, 2.34f, .36f, STEEL);
        for (int j = 0; j < 4; j++) {
            float u = k * 1.86f, y = .40f + j * .53f;
            if (id == 0) {
                panel(w, u, y, .48f, 1.07f, .49f, .37f, j % 2 ? SAFETY : PLATE);
                panel(w, u, y, .68f, .49f, .16f, .04f, SEAL);
            } else if (id == 1) {
                panel(w, u, y, .43f, 1.04f, .47f, .10f, VOID);
                panel(w, u, y, .50f, .22f + j * .21f, .04f, .07f, LILAC);
            } else if (id == 2) {
                panel(w, u, y, .42f, 1.11f, .38f, .14f, LIGHT);
                panel(w, u, y, .52f, .82f, .20f, .08f, SEAL);
            } else {
                panel(w, u, y, .47f, .95f, .47f, .22f, PLATE);
                panel(w, u - .23f, y, .60f, .32f, .12f, .04f, LIME);
            }
        }
    }
    console(w, c, t);
    room_sign(side * 7.57f, 2.91f, z, english ? en[id] : jp[id], c);
}

static void concourse(float t, bool docked) {
    room_box(0, -.085f, 0, 16.2f, .15f, 22.2f, VOID);
    room_box(0, 6.10f, 0, 16.2f, .2f, 22.2f, SEAL);
    hatch(-10.90f, t, 16.20f, 6, docked);
    for (int i = 0; i < 11; i++) {
        float z = i * 2 - 10;
        for (int j = -1; j <= 1; j++)
            room_box(j * 5.33f, -.011f, z, 5.31f, .022f, 1.982f, (i + j) % 2 ? STEEL : 0x3c5261ffu);
        room_box(0, 5.98f, z, 4.50f, .11f, 1.91f, PLATE);
        for (int s = -1; s <= 1; s += 2) {
            room_box(1.39f * s, .004f, z, .048f, .008f, 1.89f, i % 2 ? ICE : LIGHT);
            room_box(7.77f * s, 4.84f, z, .55f, 1.69f, 1.94f, PLATE);
            room_box(7.48f * s, 4.77f, z, .09f, .63f, 1.68f, VOID);
            room_box(7.42f * s, 4.77f, z, .05f, .055f, 1.45f, ICE);
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        room_box(4.96f * s, .005f, 0, .092f, .010f, 21.75f, SAFETY);
        room_box(8.1f * s, 3, 0, .22f, 6, 22.03f, STEEL);
        room_box(2.48f * s, 5.94f, 0, .39f, .15f, 21.83f, WHITE);
        counter(s, -3, s < 0 ? 0 : 2, t);
        counter(s, 5, s < 0 ? 1 : 3, t);
        for (int j = 0; j < 3; j++) {
            float z = j * 8 - 7;
            room_box(s * 7.69f, 2.84f, z, .63f, 5.68f, .69f, SEAL);
            room_box(s * 7.35f, 2.74f, z, .10f, 5.46f, .42f, LIGHT);
            room_box(s * 6.59f, 5.07f, z, 1.57f, 1.13f, .64f, LIGHT);
            room_box(s * 5.41f, 5.46f, z, 1.14f, .77f, .58f, PLATE);
            room_box(s * 2.44f, 5.72f, z, 4.93f, .44f, .52f, SEAL);
            room_box(s * 2.64f, 5.47f, z, 3.70f, .06f, .12f, ICE);
        }
        // Rear service banks face the public concourse.
        for (int j = 0; j < 4; j++) {
            float x = s * (2.7f + 1.34f * j);
            room_box(x, 1.94f, -10.68f, 1.28f, 3.88f, .44f, SEAL);
            room_box(x, 1.87f, -10.40f, 1.16f, 3.35f, .15f, LIGHT);
            room_box(x, 1.58f, -10.29f, .81f, .68f, .13f, VOID);
            room_box(x, 1.58f, -10.21f, .58f, .12f, .06f, PLATE);
            room_box(x, 3.71f, -10.34f, 1.11f, .08f, .07f, GOLD);
        }
        for (int i = 0; i < 2; i++) {
            float z = i * 8 - 3;
            for (int j = 0; j < 5; j++)
                room_box(s * (2.05f + j * 1.02f), .008f, z, .76f, .009f, .12f,
                         i ? (s < 0 ? LILAC : LIME) : (s < 0 ? GOLD : ICE));
        }
    }
    // Observation gallery. The center stays open to the sky.
    room_box(0, .40f, 11, 16, .8f, .24f, SEAL);
    room_box(0, .86f, 10.94f, 16, .12f, .41f, PLATE);
    room_box(0, .94f, 10.90f, 16, .035f, .29f, ICE);
    room_box(0, 5.77f, 11, 16, .46f, .45f, PLATE);
    for (int s = -1; s <= 1; s += 2) {
        for (int i = 0; i < 2; i++) {
            float x = s * (3.7f + 4.04f * i);
            room_box(x, 3, 10.84f, .34f, 6, .45f, STEEL);
            room_box(x, 3, 10.59f, .09f, 5.46f, .08f, LIGHT);
            room_box(x, 5.4f, 10.86f, 1.1f, .56f, .50f, STEEL);
        }
    }
    room_sign(0, 3.30f, -10.48f, english ? "DOCK  07" : "第七ドック", GOLD);
}
void interior_draw(App *a) {
    if (a->walk.station)
        concourse(a->time, a->walk.docked);
    else
        cabin(a);
    if (a->p.structures)
        architectural_detail(a);
}
