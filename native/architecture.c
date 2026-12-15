#include "interior.h"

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
    for (int j = -2; j <= 2; j++) {
        if (!j)
            continue;
        for (int k = -1; k <= 1; k += 2) {
            float z = j * 2 + .4f * k;
            room_box(s * 2.925f, .795f, z, .055f, .37f, .492f, RAIL);
            for (int i = 0; i < 3; i++)
                room_box(s * 2.889f, .70f + .09f * i, z, .034f, .043f, .40f, GAP);
            for (int i = 0; i < 2; i++)
                room_box(s * 2.91f, .57f + i * 1.47f, z + k * .31f, .089f, .15f, .071f, CASE);
            room_box(s * 2.912f, 1.285f, z, .052f, .068f, .118f, RAIL);
            room_box(s * 2.877f, 1.285f, z, .035f, .03f, .058f, signal);
        }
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
        room_box(s * 7.266f, 2.04f, z, .10f, 4.08f, .25f, CASE);
        room_box(s * 7.20f, 2.77f, z, .063f, 1.958f, .066f, signal);
        for (int i = 0; i < 3; i++) {
            float y = .39f + i * 1.815f;
            room_box(s * 7.544f, y, z, .74f, .214f, .80f, RAIL);
            room_box(s * 7.168f, y, z, .074f, .115f, .54f, i == 0 ? OCHRE : EDGE);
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
        room_box(u, .467f, 10.795f, .71f, .576f, .25f, RAIL);
        room_box(u, .467f, 10.636f, .49f, .26f, .081f, GAP);
        room_box(u, .467f, 10.606f, .32f, .041f, .076f, signal);
    }
}

void architectural_detail(const App *a) {
    for (int s = -1; s <= 1; s += 2) {
        Color signal = s < 0 ? AMBER : AZURE;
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
