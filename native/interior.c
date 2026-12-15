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
// Both rooms share one sill. The adjacent pass turns the ship through
// 180 degrees, so only the ship builds the leaves, with trim on both faces.
static void pressure_doors(float z, float travel, Color status) {
    if (travel >= 1)
        return;
    for (int side = -1; side <= 1; side += 2) {
        float x = side * (.575f + 1.17f * travel);
        // Leave a real vision slit at eye level. Nothing painted on the
        // viewport: the next room is visible through the paired apertures.
        room_box(x, .74f, z, 1.15f, 1.48f, .068f, STEEL);
        room_box(x, 2.20f, z, 1.15f, .8f, .068f, STEEL);
        for (int j = -1; j <= 1; j += 2)
            room_box(x + j * .463f, 1.64f, z, .224f, .32f, .068f, STEEL);
        for (int face = -1; face <= 1; face += 2) {
            float rail = x - side * .519f;
            room_box(rail, 1.3f, z + face * .042f, .106f, 2.6f, .022f, VOID);
            room_box(rail, 1.3f, z + face * .057f, .026f, 2.26f, .011f, status);
            room_box(x, .825f, z + face * .04f, .88f, 1.12f, .028f, PLATE);
            room_box(x, 2.152f, z + face * .04f, .88f, .54f, .028f, PLATE);
            for (int j = -1; j <= 1; j += 2) {
                room_box(x, 1.64f + j * .184f, z + face * .051f, .794f, .06f, .048f, VOID);
                room_box(x + j * .375f, 1.64f, z + face * .051f, .048f, .31f, .048f, VOID);
                room_box(x, 1.64f + j * .197f, z + face * .079f, .614f, .014f, .009f, LIGHT);
                room_box(x + j * .406f, .838f, z + face * .06f, .021f, .975f, .016f, STEEL);
                // Direction arrows, physically recessed into both skins.
                angled_box((Vec){x, 1.025f + j * .066f, z + face * .067f}, (Vec){.202f, .038f, .012f}, 0, 0,
                           -side * j * .76f, status);
            }
            room_box(x, 2.15f, z + face * .058f, .673f, .207f, .016f, SEAL);
            for (int k = -2; k <= 2; k++) {
                room_box(x + .112f * k, 2.15f, z + face * .07f, .066f, .124f, .013f, STEEL);
                angled_box((Vec){x + .151f * k, .199f, z + face * .053f}, (Vec){.077f, .106f, .02f}, 0, 0,
                           side * .52f, SAFETY);
            }
            for (int k = 0; k < 3; k++)
                room_box(x, .49f + k * .09f, z + face * .058f, .56f, .031f, .019f, SEAL);
        }
    }
}

static void airlock(const App *a, float z, float width, float height) {
    const Walk *w = &a->walk;
    float f = SDL_clamp(w->hatch, 0.f, 1.f);
    bool cycle = w->equalize > 0, moving = f > 0 && f < 1;
    Color status = cycle || moving ? GOLD : f >= 1 ? LIME : RED;
    float pressure = SDL_clamp(w->equalize / .85f, 0.f, 1.f);
    float progress = cycle ? (w->opening ? 1 - pressure : pressure) : f;
    float wing = (width - 2.30f) * .5f;
    int pulse = (int)fmodf(a->time * 11, 10);
    if (!w->station) {
        pressure_doors(z, f, status);
        room_box(0, .006f, z, 2.30f, .012f, .39f, SEAL);
        for (int k = -5; k <= 5; ++k)
            room_box(k * .2f, .014f, z, .16f, .006f, .035f, status);
    }
    for (int s = -1; s <= 1; s += 2) {
        // The skins leave a 196mm pocket between rooms for the door tracks.
        room_box(s * (1.15f + wing * .5f), height * .5f, z + .128f, wing, height, .06f, PLATE);
        room_box(s * 1.318f, 1.38f, z + .194f, .336f, 2.76f, .111f, SEAL);
        room_box(s * 1.316f, 1.33f, z + .25f, .202f, 2.6f, .032f, STEEL);
        room_box(s * 1.206f, 1.321f, z + .259f, .029f, 2.53f, .031f, status);
        for (int k = 0; k < 10; k++) {
            bool lamp = (cycle || moving) ? (w->opening ? k : 9 - k) == pulse : k % 3 == 0;
            room_box(s * 1.33f, .151f + .249f * k, z + .279f, .115f, .124f, .035f, VOID);
            room_box(s * 1.33f, .151f + .249f * k, z + .299f, .081f, .028f, .011f, lamp ? status : PLATE);
        }
        // Guarded request plate, physical illuminated key and equalizer gauge.
        room_box(s * 1.347f, 1.399f, z + .31f, .276f, .51f, .087f, LIGHT);
        room_box(s * 1.347f, 1.399f, z + .356f, .246f, .481f, .022f, VOID);
        room_box(s * 1.347f, 1.584f, z + .373f, .19f, .052f, .018f, status);
        room_box(s * 1.347f, 1.33f, z + .38f, .178f, .172f, .044f, PLATE);
        room_box(s * 1.347f, 1.33f, z + .413f, .125f, .12f, .031f, status);
        room_box(s * 1.347f, 1.33f, z + .431f, .081f, .077f, .01f, SEAL);
        room_box(s * 1.347f, 1.33f, z + .439f, .048f, .043f, .009f, status);
        for (int k = 0; k < 6; k++)
            room_box(s * (1.267f + .032f * k), 1.48f, z + .375f, .021f, .062f, .014f,
                     k + .5f < progress * 6 ? ICE : STEEL);
    }
    room_box(0, (height + 2.6f) * .5f, z + .128f, 2.30f, height - 2.60f, .06f, PLATE);
    room_box(0, 2.788f, z + .208f, 2.93f, .376f, .146f, STEEL);
    room_box(0, 2.799f, z + .292f, 2.67f, .251f, .046f, VOID);
    for (int k = -8; k <= 8; k++) {
        float value = (cycle ? 1 - pressure : w->opening ? f : 1 - f);
        room_box(k * .148f, 2.646f, z + .297f, .134f, .037f, .025f,
                 (!cycle && !moving) || fabsf((float)k) <= value * 8 ? status : SEAL);
    }
    const char *label =
        cycle    ? (english ? "EQUALIZING" : "気圧調整中")
        : moving ? (w->opening ? (english ? "OPENING" : "開放中") : (english ? "CLOSING" : "閉鎖中"))
        : f >= 1 ? (english ? "AIRLOCK   /   OPEN" : "連絡口   /   開放")
                 : (english ? "AIRLOCK   /   SEALED" : "連絡口   /   密閉");
    room_sign(0, 2.799f, z + .32f, label, status);
}

static void hatch(const App *a, float z, float width, float height) {
    if (a->walk.docked) {
        airlock(a, z, width, height);
        return;
    }
    float time = a->time;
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
// Recessed bunks and sealed stores use a shared pressure frame. Keep the
// centre clear for the walkable aisle through every section.
static void quarters(Wall w, Color accent) {
    panel(w, 0, 1.46f, .58f, 2.46f, 2.54f, 1.14f, SEAL);
    for (int i = 0; i < 2; i++) {
        float base = .23f + i * 1.22f;
        panel(w, 0, base + .6f, 1.16f, 2.25f, 1.07f, .05f, VOID);
        panel(w, 0, base, 1.22f, 2.44f, .125f, .51f, PLATE);
        panel(w, 0, base + .134f, 1.24f, 2.15f, .18f, .36f, IVORY);
        panel(w, -.84f, base + .26f, 1.25f, .40f, .12f, .32f, LIGHT);
        panel(w, .39f, base + .229f, 1.26f, 1.38f, .098f, .405f, 0x266085ff);
        panel(w, -.3f, base + .23f, 1.27f, .12f, .11f, .415f, LIGHT);
        panel(w, -.66f, base + 1.045f, 1.21f, .72f, .032f, .12f, WHITE);
        for (int j = 0; j < 6; j++)
            panel(w, .48f + .11f * j, base + .63f, 1.38f, .1f, 1.02f, .096f, j % 2 ? STEEL : PLATE);
        panel(w, 0, base + .032f, 1.49f, 2.36f, .026f, .026f, accent);
    }
}
static void stores(Wall w, Color accent) {
    panel(w, 0, 1.46f, .54f, 2.44f, 2.68f, 1.07f, SEAL);
    for (int i = -1; i <= 1; i++) {
        float u = .785f * i;
        for (int j = 0; j < 3; j++) {
            float y = .59f + j * .825f;
            panel(w, u, y, 1.15f, .74f, .76f, .47f, j == 1 && i == 0 ? SAFETY : LIGHT);
            panel(w, u, y, 1.394f, .55f, .48f, .042f, STEEL);
            panel(w, u, y + .14f, 1.429f, .27f, .09f, .034f, VOID);
            panel(w, u, y - .14f, 1.424f, .17f, .035f, .02f, accent);
        }
        for (int j = -1; j <= 1; j += 2)
            panel(w, u + j * .307f, 1.41f, 1.44f, .05f, 2.48f, .04f, SEAL);
    }
}
static void aft_deck(const App *a, int length) {
    float mid = -5 - .5f * length;
    Color accent = (Color[]){ICE, WHITE, GOLD, LILAC, LIME}[a->p.model];
    int bays = length / 4;
    if (!bays)
        bays = 1;
    float pitch = (float)length / bays;
    room_box(0, 2.99f, -5, 6.6f, .63f, .22f, STEEL);
    for (int s = -1; s <= 1; s += 2) {
        room_box(s * 2.42f, 1.34f, -5, 1.78f, 2.68f, .12f, SEAL);
        room_box(s * 3.31f, 1.65f, mid, .21f, 3.31f, length, SEAL);
        room_box(s * 2.37f, 2.992f, mid, 1.78f, .62f, length, STEEL);
        room_box(s * 1.45f, 2.78f, mid, .19f, .158f, length, LIGHT);
        room_box(s * 1.38f, 2.74f, mid, .065f, .08f, length, accent);
        for (int j = 0; j < bays; j++) {
            float z = -5 - pitch * j;
            room_box(1.52f * s, 1.4f, z, .16f, 2.8f, .24f, PLATE);
            room_box(1.42f * s, 1.44f, z, .05f, 2.29f, .05f, accent);
            room_box(.7f * s, 2.89f, z, 1.41f, .43f, .26f, STEEL);
            room_box(.7f * s, 2.66f, z, 1.21f, .031f, .14f, WHITE);
            // The first bay belongs to the walkable crew quarters.
            if (j == 0)
                continue;
            Wall w = {s * 2.99f, z - .5f * pitch, s};
            // Build the bays into the walls, facing the clear aisle.

            if (a->p.model == 2 && j == 1)
                quarters(w, accent);
            else
                stores(w, accent);
        }
    }
}
// The pressure hull is split into bays. The window aperture really is empty:
// the depth-tested hull occludes the exterior except through these openings.
static void viewport(Wall w, Color light, bool detailed) {
    panel(w, 0, .405f, -.11f, 2, .81f, .225f, SEAL);
    panel(w, 0, 2.84f, -.11f, 2, .94f, .225f, SEAL);
    panel(w, 0, .525f, .09f, 1.95f, .58f, .19f, PLATE);
    for (int i = -1; i <= 1; i += 2) {
        panel(w, i * .957f, 1.59f, -.01f, .101f, 1.58f, .44f, STEEL);
        panel(w, i * .9f, 1.59f, .19f, .059f, 1.57f, .12f, VOID);
        panel(w, 0, 1.59f + i * .819f, .09f, 1.94f, .144f, .52f, STEEL);
        panel(w, 0, 1.59f + i * .745f, .18f, 1.89f, .064f, .21f, VOID);
        panel(w, 0, 1.59f + i * .796f, .358f, 1.39f, .016f, .020f, light);
        if (!detailed)
            continue;
        panel(w, i * .49f, .54f, .2f, .77f, .29f, .05f, SEAL);
        for (int j = 0; j < 4; j++)
            panel(w, i * .49f, .45f + j * .06f, .238f, .70f, .023f, .047f, STEEL);
        for (int k = -1; k <= 1; k += 2) {
            // Diagonal retainers close the corners of the pressure seal.
            angled_box((Vec){w.x - w.side * .135f, 1.59f + k * .641f, w.z + i * .788f},
                       (Vec){.43f, .13f, .41f}, 0, -i * k * .78539816f, 0, STEEL);
            angled_box((Vec){w.x - w.side * .354f, 1.59f + k * .641f, w.z + i * .788f},
                       (Vec){.028f, .063f, .29f}, 0, -i * k * .78539816f, 0, LIGHT);
            panel(w, i * .855f, 1.59f + k * .815f, .36f, .15f, .14f, .044f, SEAL);
            panel(w, i * .855f, 1.59f + k * .815f, .387f, .059f, .055f, .024f, SAFETY);
        }
    }
}

// Maintenance side of the generator. The outer segments show charge and
// the inner ring follows the generator's operating state.
static void generator(const App *a, Wall w, Color signal) {
    // Skip the rotating assembly entirely in the fixed forward cockpit view.
    if (!a->walk.active && !a->walk.yaw && !a->walk.pitch && a->walk.z > 0)
        return;
    bool live = a->page == FLIGHT;
    float energy = live ? a->g.energy : 100;
    float rate = live && !a->walk.docked ? 1.25f + .28f * a->g.reactor : .18f;
    bool boost = live && a->generator > 0;
    // An integral number of extra turns over the boost keeps the rotor aligned
    // with its baseline position when the regulator disengages.
    float phase = a->time * rate - (boost ? a->generator * 3.14159265f : 0);
    Color coil = live && a->g.heat >= 85 ? RED : boost ? LIME : live && a->overload > 0 ? GOLD : ICE;
    panel(w, 0, 1.45f, .10f, 1.85f, 2.31f, .17f, SEAL);
    panel(w, 0, 1.55f, .204f, 1.57f, 1.54f, .07f, VOID);
    panel(w, 0, .567f, .23f, 1.40f, .44f, .18f, STEEL);
    for (int s = -1; s <= 1; s += 2) {
        panel(w, s * .826f, 1.407f, .237f, .097f, 2.11f, .119f, 0xad5831ff);
        for (int i = 0; i < 5; i++) {
            panel(w, s * .826f, .435f + .48f * i, .255f, .149f, .083f, .158f, PLATE);
            panel(w, s * .826f, .435f + .48f * i, .34f, .086f, .021f, .025f, LIGHT);
        }
        panel(w, s * .438f, .587f, .329f, .40f, .199f, .048f, SEAL);
        for (int i = 0; i < 5; i++)
            panel(w, s * (.29f + .073f * i), .585f, .37f, .044f, .132f, .038f,
                  boost    ? coil
                  : i == 0 ? signal
                           : LIGHT);
    }
    panel(w, 0, 2.425f, .27f, 1.16f, .159f, .22f, PLATE);
    panel(w, 0, 2.425f, .384f, .946f, .043f, .024f, signal);

    Vec hub = {w.x, 1.556f, w.z};
    int n = a->p.structures ? 24 : 12;
    for (int i = 0; i < n; i++) {
        float angle = 6.2831853f * i / n;
        Mount rim = basis_at(hub, 0, angle, 0);
        float width = 6.2831853f / n;
        mount_box(rim, .321f, .649f, 0, .192f, .147f, .665f * width, i % 3 ? PLATE : LIGHT);
        mount_box(rim, .429f, .649f, 0, .033f, .076f, .53f * width, i * 100 < energy * n ? coil : SEAL);
        mount_box(rim, .32f, .501f, 0, .123f, .113f, .545f * width, i % 2 ? SAFETY : 0xaf5325ff);
        if (a->p.structures) {
            mount_box(rim, .395f, .498f, 0, .035f, .115f, .11f * width, STEEL);
            if (i % 3 == 0)
                mount_box(rim, .465f, .69f, 0, .095f, .128f, .087f, SEAL);
        }
        Mount rotor = basis_at(hub, 0, angle + phase, 0);
        mount_box(rotor, .302f, .333f, 0, .069f, .204f, .237f * width,
                  i % (boost ? 2 : 4) == 0 ? coil : STEEL);
        mount_box(rotor, .36f, .186f, 0, .105f, .054f, .195f * width, LIGHT);
        mount_box(rotor, .35f, .086f, 0, .084f, .155f, .156f * width, coil);
    }
    panel(w, 0, 1.556f, .404f, .092f, .092f, .053f, WHITE);
}

static void cabin(const App *a) {
    float t = a->time;
    bool docked = a->walk.docked;
    bool alert = a->page == FLIGHT && !docked && (a->g.hp <= 35 || a->g.heat >= 90 || a->g.hurt > .1f);
    Color lamps = alert ? (sinf(t * 6) > .0f ? RED : 0xab3224feu) : ICE;

    int extra = (int)deck_extension(a->p.model);
    if (extra)
        aft_deck(a, extra);
    room_box(0, -.105f, -extra * .5f, 6.62f, .19f, 10.2f + extra, VOID);
    room_box(0, 3.41f, -extra * .5f, 6.62f, .20f, 10.2f + extra, SEAL);
    hatch(a, -5 - extra, 6.62f, 3.30f);
    room_box(0, .49f, 5.10f, 6.62f, .98f, .20f, STEEL);
    room_box(0, 3.12f, 5.10f, 6.62f, .36f, .20f, STEEL);
    for (int j = -extra; j < 10; j++) {
        float z = j - 4.5f;
        room_box(0, -.014f, z, 2.14f, .028f, .975f, STEEL);
        room_box(0, 3.285f, z, 1.94f, .055f, .96f, PLATE);
        for (int s = -1; s <= 1; s += 2) {
            room_box(s * .995f, .004f, z, .055f, .008f, .85f, alert ? lamps : j % 3 ? LIGHT : ICE);
            room_box(s * 1.16f, 3.25f, z, .21f, .13f, .91f, j % 3 ? (alert ? lamps : WHITE) : STEEL);
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        room_box(s * 2.145f, -.015f, -.5f * extra, 2.10f, .03f, 10 + extra, PLATE);
        room_box(s * 2.84f, 1.95f, 5.07f, .88f, 2.08f, .19f, STEEL);
        room_box(s * 2.51f, 1.95f, 4.87f, .18f, 2.06f, .23f, LIGHT);
        room_box(s * 3.31f, .55f, 4, .21f, 1.1f, 2.2f, SEAL);
        room_box(s * 3.29f, 2.96f, 4, .25f, .72f, 2.2f, SEAL);
        room_box(s * 3.17f, 1.1f, 4, .12f, .08f, 2.05f, STEEL);
        room_box(s * 3.1f, 1.13f, 4, .02f, .03f, 1.93f, lamps);
        for (int j = 0; j < 4; j++) {
            float z = j * 2 - 4;
            Wall side = {s * 3.2f, z, s};
            bool window = j == 3 || (j == 1 && s > 0);
            if (window)
                viewport(side, lamps, a->p.structures);
            else {
                room_box(s * 3.31f, 1.65f, z, .21f, 3.31f, 2, SEAL);
                room_box(s * 3.18f, 1.56f, z, .09f, 3.07f, 1.96f, PLATE);
            }
            room_box(s * 3.02f, 2.92f, z, .42f, .6f, 1.95f, LIGHT);
            room_box(s * 2.8f, 2.82f, z, .03f, .09f, 1.49f, STEEL);
            room_box(s * 3.07f, .15f, z, .28f, .30f, 1.98f, STEEL);
            room_box(s * 2.92f, .19f, z, .04f, .041f, 1.81f, lamps);
            if (j == 2 || window)
                continue;
            if (j == 1) {
                generator(a, side, alert ? lamps : GOLD);
                continue;
            }
            // Emergency storage lockers.
            for (int k = -1; k <= 1; k += 2) {
                float u = .4f * k;
                panel(side, u, 1.42f, .14f, .77f, 1.98f, .19f, SEAL);
                panel(side, u, 1.42f, .23f, .68f, 1.88f, .07f, LIGHT);
                panel(side, u, 1.46f, .31f, .25f, .061f, .07f, VOID);
                panel(side, u, 2.19f, .27f, .44f, .05f, .022f, SAFETY);
                // Three presence indicators mirror patch, coolant and cell stocks.
                panel(side, u, 1.85f, .275f, .45f, .22f, .046f, SEAL);
                for (int slot = 0; slot < 3; slot++) {
                    Color indicator = (Color[]){LIME, ICE, GOLD}[slot];
                    panel(side, u + (slot - 1) * .13f, 1.85f, .302f, .082f, .115f, .026f,
                          a->p.stock[slot] > 0 ? indicator : VOID);
                }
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
    rack_draw(a);
    grips_draw(a);
    canopy_draw(a);
    room_sign(-2.60f, 2.40f, 0, english ? "REACTOR" : "動力炉", GOLD);
    room_sign(2.60f, 2.40f, 0, english ? "NAVIGATION" : "航路図", ICE);
    if (!docked)
        room_sign(0, 2.88f, -4.63f - extra, english ? "AIRLOCK" : "エアロック", WHITE);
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

// The transparent shell is carried by pressure ribs, clear of the 6.8 m
// walking lane. The floor guides continue the two lines from the concourse.
static void skybridge(const App *a, Color light) {
    room_box(0, -.17f, 17, 7.68f, .28f, 12, SEAL);
    for (int i = 0; i < 6; ++i) {
        float z = 12 + 2 * i;
        room_box(0, -.026f, z, 2.75f, .052f, 1.962f, STEEL);
        for (int s = -1; s <= 1; s += 2) {
            room_box(s * 2.58f, -.025f, z, 2.23f, .05f, 1.96f, PLATE);
            room_box(s * 1.405f, -.008f, z, .078f, .022f, 1.91f, light);
            room_box(s * 3.15f, .003f, z, .046f, .01f, 1.93f, WHITE);
            angled_box((Vec){s * .21f, .004f, z}, (Vec){.52f, .009f, .052f}, s * .51f, 0, 0,
                       sinf(a->time * 3 - i) > .55f ? WHITE : light);
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        room_box(s * 3.75f, .21f, 17, .39f, .59f, 12, STEEL);
        room_box(s * 3.53f, .31f, 17, .08f, .08f, 12, light);
        room_box(s * 3.62f, .98f, 17, .16f, .103f, 12, IVORY);
        room_box(s * 3.65f, 3.52f, 17, .22f, .29f, 12, SEAL);
        room_box(s * 1.94f, 5.33f, 17, .32f, .24f, 12, LIGHT);
        room_box(s * 1.94f, 5.17f, 17, .094f, .078f, 12, light);
    }
    for (int i = 0; i <= 4; ++i) {
        float z = 11 + 3 * i;
        room_box(0, 5.45f, z, 4.44f, .29f, .29f, STEEL);
        for (int s = -1; s <= 1; s += 2) {
            room_box(s * 3.73f, 1.8f, z, .4f, 3.6f, .36f, SEAL);
            room_box(s * 3.49f, 2.12f, z, .087f, 2.54f, .245f, LIGHT);
            room_box(s * 3.54f, 2.38f, z, .16f, 1.43f, .39f, light);
            angled_box((Vec){s * 2.89f, 4.43f, z}, (Vec){.36f, 2.86f, .37f}, 0, 0, s * .74f, STEEL);
            angled_box((Vec){s * 2.72f, 4.28f, z}, (Vec){.07f, 1.96f, .18f}, 0, 0, s * .74f, WHITE);
        }
    }
    for (int end = 0; end < 2; ++end) {
        float z = 11 + 12 * end;
        room_box(0, 4.37f, z, 4.48f, .84f, .29f, VOID);
        room_box(0, 3.97f, z, 4.48f, .055f, .32f, light);
        for (int s = -1; s <= 1; s += 2) {
            room_box(s * 1.64f, 5.04f, z, .12f, .72f, .11f, LIGHT);
            room_box(s * 2.10f, 4.4f, z, .091f, .48f, .32f, light);
        }
        if (end ? a->walk.z > 11 : a->walk.z < 23)
            room_sign(0, 4.38f, z, a->walk.z < z ? (english ? "OBSERVATION DECK" : "展望デッキ")
                                                : (english ? "CONCOURSE" : "中央ホール"), WHITE);
    }
}

// Suspended kinetic orrery. A compass rose in the deck mirrors its outer
// circle. The lowest orbit stays well above standing head height.
static void orrery(const App *a, Color light) {
    Vec hub = {0, 5.78f, 32};
    const float tau = 6.2831853f;
    int steps = a->p.structures ? 56 : 32;
    for (int band = 0; band < 3; band++) {
        float r = 1.84f + band * 1.05f;
        Color lamp = (Color[]){GOLD, WHITE, light}[band];
        Mount tilt = basis_at(hub, band * 1.93f, 0, .92f - band * .19f);
        float phase = a->time * (.30f - .068f * band) + 2 * band;
        for (int i = 0; i < steps; i++) {
            float u = tau * i / steps, v = tau * (i + 1) / steps;
            Vec lo = mounted(tilt, r * cosf(u), -.034f, r * sinf(u));
            Vec hi = mounted(tilt, r * cosf(v), -.034f, r * sinf(v));
            Vec b = lo, c = hi;
            b.y += .068f;
            c.y += .068f;
            room_hull_face(lo, hi, c, b, i % 8 ? lamp : STEEL);
            if (band == 2) {
                Mount m = basis_at((Vec){0, .007f, 32}, u, 0, 0);
                mount_box(m, 0, 0, r, .97f * tau * r / steps, .01f, .059f, light);
                mount_box(m, 0, 0, r + .22f, .083f, .01f, i % 4 ? .16f : .34f, i % 4 ? IVORY : GOLD);
            }
        }
        Vec planet = mounted(tilt, r * cosf(phase), 0, r * sinf(phase));
        for (int j = 0; j < 4; j++)
            angled_box(planet, (Vec){.39f, .395f, .39f}, j * .51f, j * .67f, phase, lamp);
    }
    room_box(0, 8.05f, 32, .075f, 4.51f, .075f, GOLD);
    for (int j = 0; j < 6; j++)
        angled_box(hub, (Vec){1.13f, 1.13f, 1.13f}, a->time * .14f + j * .57f, j * .46f, j, j % 2 ? WHITE : GOLD);
}

static void observatory(const App *a) {
    int port = a->page == FLIGHT ? a->mission : a->p.port;
    Color light = (Color[]){ICE, GOLD, LILAC}[port];
    skybridge(a, light);
    room_box(0, -.19f, 33.5f, 28.3f, .32f, 21, VOID);
    for (int j = 0; j < 7; j++) {
        float z = 24.5f + 3 * j;
        for (int i = -3; i <= 3; i++)
            room_box(i * 4, -.026f, z, 3.968f, .052f, 2.966f, (i + j) % 2 ? STEEL : 0x3a5263ff);
    }
    for (int s = -1; s <= 1; s += 2) {
        room_box(s * 13.94f, .23f, 33.5f, .32f, .62f, 21, SEAL);
        room_box(s * 13.73f, .45f, 33.5f, .13f, .065f, 21, light);
        room_box(s * 13.77f, .99f, 33.5f, .12f, .10f, 21, LIGHT);
        room_box(s * 8.9f, .23f, 23, 10.28f, .62f, .33f, SEAL);
        room_box(s * 8.9f, 1, 23, 10.28f, .10f, .13f, LIGHT);
        room_box(s * 8.9f, 5.4f, 23, 10.28f, .28f, .45f, STEEL);
        room_box(s * 8.9f, 5.23f, 23, 10.28f, .065f, .13f, light);
        for (int j = 0; j < 4; j++) {
            float z = 23 + j * 7;
            room_box(s * 14, 3.69f, z, .55f, 7.44f, .63f, STEEL);
            room_box(s * 13.65f, 4.61f, z, .26f, 5.13f, .34f, IVORY);
            room_box(s * 13.51f, 4.85f, z, .08f, 3.66f, .13f, light);
            angled_box((Vec){s * 11, 8.48f, z}, (Vec){6.74f, .48f, .64f}, 0, 0, -s * .45f, LIGHT);
            angled_box((Vec){s * 10.95f, 8.16f, z}, (Vec){5.51f, .077f, .32f}, 0, 0, -s * .45f, light);
            room_box(s * 4, 9.94f, z, 8.5f, .35f, .56f, STEEL);
        }
        room_box(s * 8, 9.88f, 33.5f, .45f, .48f, 21.5f, STEEL);
        room_box(s * 8, 9.6f, 33.5f, .18f, .12f, 21.5f, light);
        room_box(s * 1.39f, .004f, 25, .061f, .009f, 4, light);
        room_box(s * 1.39f, .004f, 39, .061f, .009f, 5, light);
        for (int i = 0; i < 8; ++i)
            room_box(s * (4.84f + i * .91f), .006f, 31, .59f, .01f, .097f, i % 2 ? WHITE : light);
        for (int j = 0; j < 2; ++j) {
            float x = s * (3.78f + j * 5.16f);
            room_box(x, 4.92f, 44, .21f, 9.96f, .35f, STEEL);
            room_box(x, 6.91f, 43.8f, .076f, 3.41f, .12f, light);
        }
    }
    room_box(0, .22f, 44, 28, .63f, .36f, SEAL);
    room_box(0, .47f, 43.76f, 28, .055f, .15f, light);
    room_box(0, 1.01f, 43.82f, 28, .095f, .16f, LIGHT);
    room_box(0, 9.94f, 33.5f, .5f, .46f, 21.5f, STEEL);
    room_box(0, 9.68f, 32, 2.2f, .38f, 2.2f, SEAL);
    orrery(a, light);
}

static void concourse(const App *a) {
    float t = a->time;
    room_box(0, -.085f, 0, 16.2f, .15f, 22.2f, VOID);
    room_box(0, 6.10f, 0, 16.2f, .2f, 22.2f, SEAL);
    hatch(a, -10.90f, 16.20f, 6);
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
            // The left observation bay houses the diner instead of a pillar.
            if (s > 0 || j != 2) {
                room_box(s * 7.69f, 2.84f, z, .63f, 5.68f, .69f, SEAL);
                room_box(s * 7.35f, 2.74f, z, .10f, 5.46f, .42f, LIGHT);
            }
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
    observatory(a);
    room_box(0, 5.77f, 11, 16, .46f, .45f, PLATE);
    for (int s = -1; s <= 1; s += 2) {
        room_box(s * 5.87f, .40f, 11, 4.26f, .8f, .24f, SEAL);
        room_box(s * 5.87f, .86f, 10.94f, 4.26f, .12f, .41f, PLATE);
        room_box(s * 5.87f, .94f, 10.90f, 4.26f, .035f, .29f, ICE);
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
        concourse(a);
    else
        cabin(a);
    if (a->p.structures || a->walk.station)
        architectural_detail(a);
}
