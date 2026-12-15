#include "interior.h"
#include <math.h>

// The low byte distinguishes luminous strips (fe) from painted metal (ff).
#define GAP 0x09121bffu
#define CASE 0x203240ffu
#define RAIL 0x49606dffu
#define EDGE 0x97acb4ffu
#define SKIN 0xcad1ccffu
#define COPPER 0xbc6339ffu
#define OCHRE 0xff993fffU
#define AMBER 0xffbe6bfeu
#define AZURE 0x68dbfffeu
#define LAMP 0xe2fafffeu

// Supply, return and cable tray run through each frame. Collars are offset
// from the ribs, leaving the existing center light channel unobstructed.
static void trunk(int s, bool hall, Color signal) {
    float x = hall ? 3.92f : 2.04f;
    float top = hall ? 6 : 3.31f;
    float depth = hall ? 21.38f : 9.82f;
    float scale = hall ? 1.84f : 1;
    room_box(s * x, top - .06f * scale, 0, 1.26f * scale, .16f * scale, depth + .10f, GAP);
    room_box(s * x, top - .17f * scale, 0, .58f * scale, .26f * scale, depth, RAIL);
    room_box(s * (x - .465f * scale), top - .21f * scale, 0, .18f * scale, .21f * scale, depth, COPPER);
    room_box(s * (x + .465f * scale), top - .20f * scale, 0, .21f * scale, .18f * scale, depth, EDGE);
    for (int j = 0; j < (hall ? 11 : 5); j++) {
        float z = 2 * j - (hall ? 10 : 4);
        room_box(s * x, top - .31f * scale, z, .48f * scale, .05f * scale, 1.53f, EDGE);
        room_box(s * x, top - .34f * scale, z - .40f, .325f * scale, .035f * scale, .38f, CASE);
        room_box(s * x, top - .37f * scale, z - .48f, .21f * scale, .032f, .043f, signal);
        float clamp = z + .59f;
        room_box(s * x, top - .34f * scale, clamp, 1.33f * scale, .09f * scale, .12f, CASE);
        for (int k = -1; k <= 1; k += 2)
            room_box(s * (x + k * .62f * scale), top - .19f * scale, clamp, .069f * scale, .40f * scale, .14f,
                     RAIL);
    }
}

static void cabin_power(int s, Color signal) {
    float x = s * 2.18f;
    room_box(x, 1.56f, -4.95f, 1.24f, 3.08f, .15f, CASE);
    room_box(x, 1.53f, -4.87f, 1.10f, 2.85f, .065f, GAP);
    for (int k = -1; k <= 1; k += 2) {
        float u = x + .465f * k;
        room_box(u, 1.66f, -4.81f, .084f, 2.86f, .10f, COPPER);
        for (int j = 0; j < 4; j++)
            room_box(u, .40f + j * .78f, -4.8f, .14f, .105f, .16f, EDGE);
    }
    room_box(x, .62f, -4.78f, .74f, .79f, .15f, RAIL);
    room_box(x, .64f, -4.70f, .62f, .54f, .035f, GAP);
    for (int j = 0; j < 5; j++)
        room_box(x, .45f + j * .094f, -4.67f, .60f, .04f, .052f, RAIL);
    for (int j = -1; j <= 1; j++) {
        float u = x + j * .24f;
        room_box(u, 1.57f, -4.796f, .195f, .91f, .146f, SKIN);
        room_box(u, 1.57f, -4.72f, .09f, .56f, .045f, CASE);
        room_box(u, 1.49f, -4.688f, .035f, .32f, .037f, signal);
        room_box(u, 1.92f, -4.69f, .14f, .09f, .08f, OCHRE);
    }
    room_box(x, 2.50f, -4.805f, .77f, .73f, .20f, RAIL);
    room_box(x, 2.51f, -4.70f, .66f, .48f, .06f, CASE);
    for (int i = 0; i < 5; i++) {
        float u = x + (i - 2) * .12f;
        room_box(u, 2.44f, -4.665f, .08f, .17f, .067f, i == 4 ? COPPER : EDGE);
        room_box(u, 2.65f, -4.664f, .074f, .035f, .04f, i == 4 ? AMBER : signal);
    }
}

static void cabin_wall(int s, Color signal) {
    for (int i = 0; i < 4; i++) {
        float z = i * 2 - 3;
        room_box(s * 2.704f, 1.65f, z, .065f, 1.96f, .09f, RAIL);
        for (int j = 0; j < 3; j++)
            room_box(s * 2.71f, .66f + j * .945f, z, .13f, .114f, .215f, EDGE);
        room_box(s * 2.71f, 2.8f, z, .28f, .26f, .28f, CASE);
        room_box(s * 2.56f, 2.8f, z, .04f, .05f, .16f, signal);
    }
    // Retain the locker hardware only on the aft-most bay.
    for (int k = -1; k <= 1; k += 2) {
        float z = -4 + .4f * k;
        room_box(s * 2.925f, .795f, z, .055f, .37f, .492f, RAIL);
        for (int i = 0; i < 3; i++)
            room_box(s * 2.889f, .70f + .09f * i, z, .034f, .043f, .40f, GAP);
        for (int i = 0; i < 2; i++)
            room_box(s * 2.91f, .57f + i * 1.47f, z + k * .31f, .089f, .15f, .071f, CASE);
        room_box(s * 2.912f, 1.285f, z, .052f, .068f, .118f, RAIL);
        room_box(s * 2.877f, 1.285f, z, .035f, .03f, .058f, signal);
    }

    // Window post annunciators, outboard of the bridge instrument bank.
    float x = s * 2.73f;
    room_box(x, 1.99f, 4.824f, .25f, 2.12f, .35f, CASE);
    room_box(x, 1.95f, 4.645f, .208f, 1.86f, .052f, RAIL);
    room_box(x, 2.31f, 4.61f, .15f, .79f, .045f, GAP);
    for (int i = 0; i < 7; i++)
        room_box(x, 2.02f + i * .095f, 4.58f, .102f, .046f, .036f, i == 6 ? LAMP : i < 4 ? signal : RAIL);
    for (int i = 0; i < 3; i++) {
        room_box(x, 1.22f + i * .21f, 4.59f, .137f, .17f, .088f, CASE);
        room_box(x, 1.22f + i * .21f, 4.537f, .075f, .108f, .041f, i == 0 ? OCHRE : SKIN);
    }
    room_box(s * 1.296f, 3.183f, 4.80f, 2.57f, .125f, .39f, RAIL);
}

// Local coordinate system of the recessed maintenance lifts at the dock.
static void lift_box(int s, float u, float y, float inset, float w, float h, float d, Color color) {
    room_box(s * (8 - inset), y, -8.82f + u, d, h, w, color);
}
static void service_lift(int s, Color signal) {
    lift_box(s, 0, 1.84f, .084f, 2.76f, 3.76f, .20f, CASE);
    lift_box(s, 0, 1.48f, .19f, 2.36f, 3.00f, .072f, GAP);
    for (int k = -1; k <= 1; k += 2) {
        float u = k * .569f;
        lift_box(s, u, 1.43f, .24f, 1.09f, 2.88f, .073f, RAIL);
        lift_box(s, u, 1.72f, .30f, .92f, 1.84f, .09f, SKIN);
        lift_box(s, u, 1.90f, .355f, .706f, .57f, .075f, CASE);
        lift_box(s, u, 1.90f, .404f, .602f, .473f, .056f, GAP);
        lift_box(s, u, 2.09f, .436f, .52f, .026f, .027f, signal);
        lift_box(s, k * .24f, 1.20f, .37f, .14f, .42f, .11f, CASE);
        lift_box(s, k * .24f, 1.20f, .44f, .074f, .26f, .055f, EDGE);
        lift_box(s, u, .39f, .308f, .914f, .595f, .086f, CASE);
        for (int i = 0; i < 4; i++)
            lift_box(s, u, .23f + i * .099f, .36f, .76f, .048f, .052f, RAIL);
        lift_box(s, k * 1.275f, 1.54f, .304f, .203f, 3.08f, .39f, EDGE);
        lift_box(s, k * 1.275f, 2.31f, .514f, .078f, 1.15f, .062f, AMBER);
        lift_box(s, k * 1.275f, .436f, .51f, .105f, .53f, .04f, COPPER);
    }
    lift_box(s, 0, 3.17f, .31f, 2.78f, .32f, .49f, RAIL);
    lift_box(s, 0, 3.14f, .564f, 1.51f, .18f, .069f, GAP);
    lift_box(s, 0, 3.14f, .61f, .93f, .052f, .041f, AMBER);
    lift_box(s, 0, 3.54f, .212f, 2.46f, .28f, .16f, EDGE);
    lift_box(s, 1.275f, 1.32f, .51f, .244f, .48f, .19f, CASE);
    lift_box(s, 1.275f, 1.4f, .61f, .165f, .115f, .054f, AMBER);
    lift_box(s, 1.275f, 1.22f, .63f, .111f, .11f, .09f, COPPER);
}

static void station_frame(int s, Color signal) {
    room_box(s * 7.76f, 3.846f, 0, .55f, .18f, 21.62f, GAP);
    room_box(s * 7.483f, 3.845f, 0, .14f, .113f, 21.6f, COPPER);
    for (int j = 0; j < 3; j++) {
        float z = j * 8 - 7;
        // The left observation bay houses the diner instead of a pillar.
        if (s > 0 || j != 2) {
            room_box(s * 7.266f, 2.04f, z, .10f, 4.08f, .25f, CASE);
            room_box(s * 7.20f, 2.77f, z, .063f, 1.958f, .066f, signal);
            for (int i = 0; i < 3; i++) {
                float y = .39f + i * 1.815f;
                room_box(s * 7.544f, y, z, .74f, .214f, .80f, RAIL);
                room_box(s * 7.168f, y, z, .074f, .115f, .54f, i == 0 ? OCHRE : EDGE);
            }
        }
        room_box(s * 6.53f, 5.02f, z, 1.47f, 1.17f, .39f, CASE);
        room_box(s * 6.48f, 4.42f, z, 1.69f, .16f, .58f, RAIL);
        room_box(s * 6.48f, 4.325f, z, 1.13f, .05f, .19f, LAMP);
        for (int i = 0; i < 5; i++)
            room_box(s * (5.98f + .247f * i), 5.08f, z, .128f, .60f, .738f, RAIL);
        for (int k = -1; k <= 1; k += 2)
            room_box(s * 5.41f, 5.48f, z + k * .302f, .67f, .106f, .088f, signal);
    }
}
static void station_power(int s, Color signal) {
    float x = s * 4.69f;
    room_box(x, 4.92f, -10.74f, 5.36f, 2.03f, .42f, CASE);
    for (int k = 0; k < 2; k++)
        room_box(x, 4.12f + .222f * k, -10.51f, 5.22f, .116f, .17f, k ? EDGE : COPPER);
    for (int j = 0; j < 4; j++) {
        float u = s * (2.70f + 1.34f * j);
        room_box(u, 4.234f, -10.42f, .20f, .53f, .20f, RAIL);
        room_box(u, 5.137f, -10.56f, 1.23f, 1.07f, .427f, RAIL);
        room_box(u, 5.137f, -10.34f, 1.07f, .84f, .062f, GAP);
        for (int i = 0; i < 4; i++)
            room_box(u, 4.88f + i * .17f, -10.28f, .925f, .079f, .107f, EDGE);
        room_box(u, 2.85f, -10.301f, .87f, .83f, .092f, RAIL);
        room_box(u, 2.9f, -10.24f, .71f, .43f, .089f, CASE);
        room_box(u, 2.91f, -10.18f, .48f, .059f, .052f, signal);
        room_box(u, .65f, -10.30f, .93f, .54f, .084f, CASE);
        room_box(u, .65f, -10.241f, .76f, .069f, .09f, EDGE);
    }
    for (int i = 0; i < 2; i++) {
        float u = s * (3.7f + 4.04f * i);
        room_box(u, .467f, 10.795f, .56f, .576f, .25f, RAIL);
        room_box(u, .467f, 10.636f, .49f, .26f, .081f, GAP);
        room_box(u, .467f, 10.606f, .32f, .041f, .076f, signal);
    }
}

// The far skyline and guideway are geometry, so the view shifts continuously
// as the pilot crosses the gallery. The clear central sightline frames traffic.
static void skyline(int port, Color accent, bool detailed) {
    for (int side = -1; side <= 1; side += 2) {
        for (int j = 0; j < (detailed ? 11 : 5); ++j) {
            unsigned seed = 51u * port + 13u * j + (side > 0 ? 8u : 0u);
            float x = side * (6.f + j * 5.7f);
            float z = 65 + (seed % 4) * 7;
            float top = (seed % 11) - 2.f + (j == 2 ? 5 : 0);
            room_box(x, top - 17, z, 5.4f, 34, 7, CASE);
            room_box(x, top - .36f, z, 5.8f, .68f, 7.4f, RAIL);
            room_box(x, top + .41f, z, 3.35f, .89f, 5, GAP);
            if (seed % 3 == 1) {
                room_box(x + 1, top + 1.36f, z, 1.1f, 2.6f, 2.6f, RAIL);
                room_box(x + 1, top + 2.49f, z, 1.15f, .16f, 2.7f, accent);
                room_box(x + 1, top + 3.8f, z, .17f, 2.48f, .19f, EDGE);
            }
            room_box(x - 1, top + 2, z, .16f, 3, .16f, EDGE);
            room_box(x - 1, top + 3.5f, z, .19f, .22f, .18f, 0xf83120fe);
            room_box(x, top - .25f, z - 3.73f, 4.85f, .105f, .11f, accent);
            room_box(x + side * 1.97f, top - 6, z - 3.53f, .34f, 10, .12f, RAIL);
            for (int row = 0; row < (detailed ? 12 : 4); row++) {
                if ((row + seed) % 5 == 0)
                    continue;
                float y = top - 1.45f - row * .78f;
                room_box(x - side * .84f, y, z - 3.54f, (row + seed) % 4 ? 2.59f : 1.46f, .135f, .10f,
                         (row + seed) % 3 ? 0x567c9afe : AMBER);
                room_box(x + side * 1.15f, y, z - 3.54f, .56f, .135f, .10f, row % 4 ? 0x7796acfe : accent);
            }
        }
    }
    room_box(0, .12f, 51, 240, .60f, 1.06f, RAIL);
    room_box(0, .34f, 50.4f, 240, .07f, .17f, accent);
    for (int j = -10; j <= 10; j++)
        room_box(j * 11, -13, 51, 1.85f, 26, 1.14f, CASE);
}

// Symmetric cabs and a cosine turnaround keep the tram continuous even
// when viewed from an extreme angle against the gallery window.
static void skytrain(float t, Color accent) {
    float mid = 54 * sinf((t - 2) * .145f);
    for (int i = -2; i <= 2; ++i) {
        float x = mid + i * 5.8f;
        room_box(x, 1.55f, 51, 5.67f, 1.95f, 2.43f, SKIN);
        room_box(x, 1.8f, 51, 5.70f, .96f, 2.55f, GAP);
        room_box(x, 1.14f, 51, 5.72f, .19f, 2.5f, accent);
        room_box(x, 2.57f, 51, 4.15f, .32f, 1.77f, RAIL);
        room_box(x, .66f, 51, 5.56f, .37f, 2.06f, CASE);
        for (int k = -2; k <= 2; k++) {
            room_box(x + k * 1.03f, 1.82f, 49.71f, .80f, .69f, .067f, 0x476683fe);
            room_box(x + k * 1.03f, 2.09f, 49.67f, .78f, .068f, .052f, LAMP);
        }
        if (i == -2 || i == 2) {
            int dir = i / 2;
            angled_box((Vec){x + dir * 3.02f, 1.47f, 51}, (Vec){.88f, 1.68f, 2.31f}, 0, 0, dir * .42f, EDGE);
            room_box(x + dir * 3.03f, 1.04f, 51, 1.1f, .61f, 2.42f, CASE);
            room_box(x + dir * 3.11f, 1.21f, 49.77f, .73f, .11f, .13f, LAMP);
        }
        if (i)
            room_box(x + (i > 0 ? -2.9f : 2.9f), 1.55f, 51, .23f, 1.7f, 2.14f, CASE);
    }
}

// Couriers use the two overhead lanes, above walking and service-counter
// height. Gentle pitch and roll follow the turnarounds at each end.
static void courier(float t, int side, Color accent) {
    float phase = .43f * t + side * 1.7f;
    float x = side * 4.84f + .55f * sinf(phase), z = 8.65f * cosf(phase);
    float y = 3.04f + .09f * sinf(t * 2 + side);
    Mount pod = basis_at((Vec){x, y, z}, atan2f(.55f * cosf(phase), -8.65f * sinf(phase)), .05f * sinf(phase),
                         .10f * cosf(phase));
    mount_box(pod, 0, 0, 0, .59f, .37f, .72f, SKIN);
    mount_box(pod, 0, .048f, .28f, .61f, .22f, .25f, GAP);
    mount_box(pod, 0, 0, -.38f, .44f, .14f, .08f, CASE);
    mount_box(pod, 0, .03f, -.43f, .28f, .04f, .04f, AMBER);
    mount_box(pod, 0, -.33f, 0, .54f, .31f, .57f, OCHRE);
    for (int s = -1; s <= 1; s += 2) {
        mount_box(pod, s * .14f, .065f, .417f, .085f, .095f, .038f, accent);
        mount_box(pod, s * .17f, -.33f, 0, .07f, .34f, .60f, CASE);
        mount_box(pod, s * .38f, .04f, 0, .27f, .21f, .63f, RAIL);
        mount_box(pod, s * .42f, -.077f, 0, .19f, .054f, .49f, accent);
        mount_box(pod, s * .42f, .16f, 0, .16f, .04f, .47f, EDGE);
    }
}

// Two travellers stand at the far rail, sharing the view. A small passenger
// leans forward to follow the passing rail cars.
static void visitor(float x, float t, float scale, Color coat) {
    float sway = .055f * sinf(t);
    Mount body = basis_at((Vec){x, 0, 43.41f}, .18f * sinf(t * .48f), 0, 0);
    mount_box(body, 0, 1.08f * scale, 0, .42f * scale, .65f * scale, .29f * scale, coat);
    mount_box(body, 0, 1.37f * scale, 0, .47f * scale, .105f * scale, .33f * scale, SKIN);
    mount_box(body, 0, 1.10f * scale, -.17f, .34f * scale, .41f * scale, .15f, CASE);
    mount_box(body, 0, 1.17f * scale, -.25f, .23f * scale, .044f, .032f, AZURE);
    mount_box(body, 0, 1.60f * scale, sway, .28f * scale, .35f * scale, .28f * scale, 0xba8261ff);
    mount_box(body, 0, 1.68f * scale, sway - .05f, .31f * scale, .26f * scale, .29f * scale, GAP);
    for (int s = -1; s <= 1; s += 2) {
        mount_box(body, s * .11f * scale, .43f * scale, 0, .173f * scale, .86f * scale, .18f, CASE);
        mount_box(body, s * .11f * scale, .09f, .034f, .183f * scale, .18f, .26f, GAP);
        mount_box(body, s * .266f * scale, 1.22f * scale, .04f, .13f * scale, .36f * scale, .17f, coat);
        mount_box(body, s * .266f * scale, 1.09f * scale, .17f, .125f * scale, .138f * scale, .31f, EDGE);
    }
}

// Orbital launches on an elevated racetrack outside the glass.
static void launch(float phase, Color light) {
    float c = cosf(phase), s = sinf(phase);
    Mount m = basis_at((Vec){33 * s, 7.93f + 2 * s, 32 + 25 * c}, atan2f(33 * c, -25 * s), .07f * c, -.18f);
    mount_box(m, 0, 0, 0, 2.06f, 1.37f, 5.84f, SKIN);
    mount_box(m, 0, .13f, 2.45f, 1.91f, .86f, 1.86f, GAP);
    mount_box(m, 0, -.29f, 2.98f, 2.01f, .42f, 1.32f, RAIL);
    for (int side = -1; side <= 1; side += 2) {
        mount_box(m, side * 1.49f, -.18f, -.65f, 1.85f, .25f, 3.35f, RAIL);
        mount_box(m, side * 2.4f, 0, -1, .62f, .86f, 3.61f, SKIN);
        mount_box(m, side * 2.4f, 0, -2.91f, .49f, .66f, .33f, light);
        mount_box(m, side * 2.4f, .47f, -2, .42f, .93f, .9f, OCHRE);
        mount_box(m, side * 2.4f, 1, -2, .44f, .16f, .55f, LAMP);
        for (int i = 0; i < 5; ++i)
            mount_box(m, side * 1.04f, .28f, 1.61f - .78f * i, .036f, .31f, .54f, light);
    }
}

static void transit_hall(const App *a, Color accent) {
    // Departure gantry suspended from the transverse rib at z=1.
    room_box(0, 4.46f, 1, 5.57f, 1.58f, .24f, GAP);
    room_box(0, 3.67f, 1, 5.48f, .045f, .25f, accent);
    for (int s = -1; s <= 1; s += 2) {
        room_box(s * 2.42f, 5.32f, 1, .14f, .49f, .17f, EDGE);
        room_box(s * 2.83f, 4.46f, 1, .17f, 1.64f, .36f, RAIL);
        room_box(s * 2.83f, 4.46f, .81f, .07f, 1.10f, .04f, accent);
        for (int i = 0; i < 3; i++) {
            float z = -7 + i * 8;
            angled_box((Vec){s * 6.35f, 4.63f, z}, (Vec){2.72f, .34f, .35f}, 0, 0, -s * .61f, EDGE);
            angled_box((Vec){s * 6.35f, 4.57f, z - .19f}, (Vec){2.46f, .063f, .063f}, 0, 0, -s * .61f,
                       accent);
        }
        courier(a->time, s, accent);
    }
}

void architectural_detail(const App *a) {
    int port = a->page == FLIGHT ? a->mission : a->p.port;
    Color accent = (Color[]){0x39cdf5fe, 0xff8832fe, 0x9658ecfe}[port];
    if (a->walk.station) {
        skyline(port, accent, a->p.structures);
        skytrain(a->time, accent);
        launch(a->time * .21f, accent);
        visitor(6.3f, a->time, 1, COPPER);
        visitor(7.1f, a->time + 1, .79f, 0x597dadff);
        if (!a->p.structures)
            return;
        launch(a->time * .21f + 3.14159f, AMBER);
        transit_hall(a, accent);
    }
    for (int s = -1; s <= 1; s += 2) {
        Color signal = a->walk.station ? accent : s < 0 ? AMBER : AZURE;
        trunk(s, a->walk.station, signal);
        if (a->walk.station) {
            station_frame(s, signal);
            service_lift(s, signal);
            station_power(s, signal);
        } else {
            cabin_wall(s, signal);
            cabin_power(s, signal);
        }
    }
}
