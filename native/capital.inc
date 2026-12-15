// Capital ships share the fighter shader and depth buffer. The bow points
// down +Z. One model unit is one 120th of each ship's design length.
static void strut(Hull *h, Vec a, Vec b, float w, float r, float w1, float r1, Color c) {
    Vec p[4], q[4];
    for (int i = 0; i < 4; i++) {
        float sx = (i == 0 || i == 3) ? -1 : 1, sy = i < 2 ? -1 : 1;
        p[i] = v(a.x + sx * w, a.y + sy * r, a.z);
        q[i] = v(b.x + sx * w1, b.y + sy * r1, b.z);
    }
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        face(h, p[i], p[j], q[j], q[i], c, h->detail && (c & 255) == 255);
    }
    face(h, p[0], p[1], p[2], p[3], c, 0);
    face(h, q[0], q[1], q[2], q[3], c, 0);
}

static void block(Hull *h, float x, float y, float z, float w, float r, float d, Color c) {
    strut(h, v(x, y, z - d), v(x, y, z + d), w, r, w, r, c);
}

// Recessed apertures and illuminated glazing in a plane normal to the keel.
static void endcap(Hull *h, float x, float y, float z, float w, float r, Color c) {
    face(h, v(x - w, y - r, z), v(x + w, y - r, z), v(x + w, y + r, z), v(x - w, y + r, z), c, 0);
}

static void bridge_stack(Hull *h, float x, float z, Color light) {
    strut(h, v(x, 13, z - 6), v(x, 12, z + 7), 3, 7, 5, 6, iron);
    block(h, x, 19, z, 5, 1.2f, 5, black);
    strut(h, v(x, 21, z - 4), v(x, 21, z + 4), 4, 1.5f, 8, 1.5f, white);
    if (!h->detail)
        return;
    endcap(h, x, 21, z + 4.1f, 7, .86f, black);
    for (int i = -3; i <= 3; i++)
        endcap(h, x + i * 1.85f, 21, z + 4.2f, .72f, .4f, light);
    block(h, x, 22.9f, z, 2, .45f, 2.7f, dark);
    for (int s = -1; s <= 1; s += 2) {
        block(h, x + s * 2, 25, z, .26f, s == 1 ? 3 : 2, .4f, iron);
        block(h, x + s * 2, s == 1 ? 28 : 27, z, .3f, .28f, .4f, 0xff4030fe);
        for (int i = 0; i < 4; i++)
            block(h, x + s * 5.08f, 18.9f, z - 3 + 2 * i, .1f, .24f, .71f, light);
    }
}

// Continuous annular wall, including the bore. The highlighted inner
// face stays visible as the ship turns through a profile view.
static void collar(Hull *h, float z, float rx, float ry, float depth, int n, Color light) {
    for (int i = 0; i < n; i++) {
        float a = 6.2831853f * i / n, b = 6.2831853f * (i + 1) / n;
        float x = rx * cosf(a), y = ry * sinf(a), u = rx * cosf(b), w = ry * sinf(b);
        Color c = (i % 3 == 1) ? h->paint : iron;
        for (int s = -1; s <= 1; s += 2) {
            float f = z + s * depth;
            face(h, v(x, y, f), v(u, w, f), v(.79f * u, .79f * w, f), v(.79f * x, .79f * y, f), c, 1);
            if (h->detail) {
                float d = f + s * .08f;
                face(h, v(.88f * x, .88f * y, d), v(.88f * u, .88f * w, d), v(.84f * u, .84f * w, d),
                     v(.84f * x, .84f * y, d), i % 4 ? light : black, 0);
            }
        }
        face(h, v(x, y, z - depth), v(u, w, z - depth), v(u, w, z + depth), v(x, y, z + depth), dark, 1);
        if (h->detail) {
            int pieces = n == 8 ? 4 : 1;
            for (int j = 0; j < pieces; j++) {
                float t = (j + .06f) / pieces, t1 = (j + .94f) / pieces;
                float ax = x + t * (u - x), ay = y + t * (w - y), bx = x + t1 * (u - x),
                      by = y + t1 * (w - y);
                float f = z - depth * .79f, g = z + depth * .79f;
                face(h, v(ax * 1.025f, ay * 1.025f, f), v(bx * 1.025f, by * 1.025f, f),
                     v(bx * 1.025f, by * 1.025f, g), v(ax * 1.025f, ay * 1.025f, g), j % 2 ? iron : h->paint,
                     1);
                face(h, v(ax, ay, z - depth), v(bx, by, z - depth), v(bx * 1.025f, by * 1.025f, f),
                     v(ax * 1.025f, ay * 1.025f, f), iron, 0);
                face(h, v(ax, ay, z + depth), v(bx, by, z + depth), v(bx * 1.025f, by * 1.025f, g),
                     v(ax * 1.025f, ay * 1.025f, g), iron, 0);
                face(h, v(ax * 1.029f, ay * 1.029f, z - .3f), v(bx * 1.029f, by * 1.029f, z - .3f),
                     v(bx * 1.029f, by * 1.029f, z + .3f), v(ax * 1.029f, ay * 1.029f, z + .3f), light, 0);
            }
        }
        face(h, v(x * .79f, y * .79f, z - depth), v(u * .79f, w * .79f, z - depth),
             v(u * .79f, w * .79f, z + depth), v(x * .79f, y * .79f, z + depth), iron, 0);
    }
}

static void capital_drive(Hull *h, float x, float y, Color light, float thrust, float time) {
    strut(h, v(x, y, -59.8f), v(x, y, -46), 4.9f, 4, 6.5f, 6, iron);
    endcap(h, x, y, -59.93f, 4.3f, 3.35f, black);
    endcap(h, x, y, -60.f, 3.7f, 2.7f, light);
    if (!h->detail)
        return;
    for (int i = -1; i <= 1; i++) {
        endcap(h, x + 2.4f * i, y, -60.03f, .93f, 2.2f, 0x112143ff);
        float pulse = .13f * sinf(time * 15 + x + i);
        endcap(h, x + 2.4f * i, y, -60.06f, .72f, 1 + thrust * .85f + pulse, light);
    }
    block(h, x, y + 4.5f, -56, 4.8f, .44f, .83f, black);
}

// Parallel deck lights, hangar threshold, launch apron and deep side radiators.
static void flight_bay(Hull *h, int s, float x, float y, float end, Color light) {
    float mid = (end - 37) * .5f, half = (end + 37) * .5f;
    strut(h, v(x, y, -42), v(x, y, end), 8, 7, 7, 7, dark);
    block(h, x, y + 7.2f, mid, 6.8f, .3f, half, iron);
    block(h, x, y + 7.62f, mid, 4.3f, .18f, half, black);
    endcap(h, x, y, end + .07f, 5.8f, 4.2f, iron);
    endcap(h, x, y, end + .13f, 5, 3.4f, black);
    endcap(h, x, y + 2.9f, end + .24f, 4.8f, .24f, light);
    if (!h->detail)
        return;
    for (int t = -1; t <= 1; t += 2) {
        panel(h, x + t * 4.6f, y + 7.97f, -37, .21f, 2 * half, light);
        endcap(h, x + t * 4.6f, y, end + .24f, .17f, 2.7f, light);
    }
    for (int i = 0; i < 12; i++) {
        float z = -35 + i * half / 6;
        panel(h, x, y + 7.94f, z, .25f, 1.85f, white);
        float side = x + s * (8 - (z + 42) / (end + 42));
        block(h, side, y, z, .48f, 4, half * .062f, i % 4 ? iron : h->paint);
        block(h, side + s * .52f, y + 2, z, .12f, .35f, half * .041f, light);
    }
    for (int i = -2; i <= 2; i++)
        panel(h, x + i * 1.35f, y + 7.95f, end - 4, .33f, 2.6f, white);
}

// Raised plating on the tapered flank between two transverse stations.
// Coordinates u and t follow the hull rather than the view direction.
typedef struct {
    Vec a, b; // centres of the two exposed edges
    float ra, rb;
    int s;
} Belt;
static Vec belt_point(Belt f, float u, float t, float lift) {
    Vec p = hull_lerp(f.a, f.b, u);
    p.x += f.s * lift;
    p.y += t * (f.ra + u * (f.rb - f.ra));
    return p;
}
static void plate_strip(Hull *h, Belt f, float u, float v1, float t, float t1, float lift, Color c) {
    face(h, belt_point(f, u, t, lift), belt_point(f, v1, t, lift), belt_point(f, v1, t1, lift),
         belt_point(f, u, t1, lift), c, 0);
}

static void armour_belt(Hull *h, Belt f, int n, Color light) {
    if (!h->detail)
        return;
    plate_strip(h, f, .02f, .98f, -.73f, .81f, .09f, black);
    for (int i = 0; i < n; i++) {
        float u = (i + .06f) / n, v1 = (i + .94f) / n;
        float lift = i % 3 == 0 ? .8f : .48f;
        // Canted sill and cap plates with a recessed window strip between.
        for (int s = -1; s <= 1; s += 2) {
            float a = s < 0 ? -.68f : .37f, b = s < 0 ? -.04f : .78f;
            plate_strip(h, f, u, v1, a, b, lift, s < 0 ? dark : (i % 3 ? iron : h->paint));
            face(h, belt_point(f, u, b, lift), belt_point(f, v1, b, lift), belt_point(f, v1, b + .12f, .08f),
                 belt_point(f, u, b + .12f, .08f), s < 0 ? iron : 0x97a9baff, 0);
            face(h, belt_point(f, u, a, lift), belt_point(f, u, b, lift), belt_point(f, u, b, .08f),
                 belt_point(f, u, a, .08f), black, 0);
            face(h, belt_point(f, v1, a, lift), belt_point(f, v1, b, lift), belt_point(f, v1, b, .08f),
                 belt_point(f, v1, a, .08f), dark, 0);
        }
        for (int j = 0; j < 3; j++) {
            float p = u + (.08f + .31f * j) * (v1 - u);
            plate_strip(h, f, p, p + .17f * (v1 - u), .16f, .26f, .18f, j == 1 ? 0x96c8f4fe : light);
        }
        plate_strip(h, f, u + .09f / n, v1 - .09f / n, -.47f, -.29f, lift + .12f, black);
    }
}

static void bow_bay(Hull *h, float x, float y, float z, float w, float r, Color light) {
    if (!h->detail)
        return;
    endcap(h, x, y, z + .08f, w, r, 0x192333ff);
    endcap(h, x, y, z + .19f, w * .86f, r * .76f, 0x070f1aff);
    block(h, x, y + r * .83f, z + .37f, w, .13f * r, .61f, iron);
    block(h, x, y - r * .78f, z + .52f, w, .17f * r, .85f, dark);
    for (int j = -1; j <= 1; j += 2) {
        block(h, x + j * w * .92f, y, z + .34f, w * .07f, r * .78f, .5f, iron);
        endcap(h, x + j * w * .76f, y, z + .25f, w * .033f, r * .57f, light);
    }
    for (int i = -2; i <= 2; i++)
        endcap(h, x + i * w * .265f, y + .47f * r, z + .23f, w * .09f, r * .066f, ice);
    for (int i = 0; i < 3; i++)
        endcap(h, x, y + (-.41f + .22f * i) * r, z + .23f, .6f * w, r * .046f, dark);
}

static void flagship_parts(Hull *h, int s, Color light) {
    switch (h->model) {
    case 0: // IRIS: swept outriggers carrying two long prongs.
        strut(h, v(36 * s, -2, -42), v(14 * s, 2, -4), 10, 3, 12, 7, h->paint);
        strut(h, v(23 * s, 0, -27), v(16 * s, 0, 60), 7, 7, 2, 3, white);
        strut(h, v(23 * s, 7, -26), v(16 * s, 3, 59), 3, .6f, .8f, .4f, light);
        strut(h, v(39 * s, 0, -40), v(25 * s, 2, 10), 3, 9, 2, 2, dark);
        armour_belt(h, (Belt){v(42 * s, 0, -40), v(27 * s, 2, 10), 9, 2, s}, 5, light);
        armour_belt(h, (Belt){v(30 * s, 0, -27), v(18 * s, 0, 60), 7, 3, s}, 8, light);
        if (h->detail) {
            for (int i = 0; i < 6; i++) {
                float t = i / 6.f;
                float x = (23 - 7 * t) * s, y = 7 - 4 * t, z = -27 + 87 * t;
                strut(h, v(x, y, z), v(x - 1 * s, y - .56f, z + 12), 5 - 3 * t, .66f, 4.5f - 3 * t, .7f,
                      i % 3 ? iron : h->paint);
            }
            strut(h, v(23 * s, 7.84f, -26), v(16 * s, 3.85f, 59), .38f, .14f, .19f, .1f, light);
        }
        break;
    case 1: // MOLOCH: stepped side citadels, twin bridges and blunt ram.
        strut(h, v(18 * s, 0, -49), v(21 * s, 0, 31), 13, 11, 14, 10, dark);
        strut(h, v(20 * s, 1, 30), v(11 * s, -1, 55), 15, 10, 8, 7, dark);
        armour_belt(h, (Belt){v(35 * s, 1, 30), v(19 * s, -1, 55), 10, 7, s}, 4, light);
        bow_bay(h, 11 * s, -1, 55, 7, 5, light);
        if (h->detail) {
            for (int i = 0; i < 4; i++) {
                float z = 30 + i * 6, x = (20 - i * 2.16f) * s, y = 11 - 1.2f * i;
                strut(h, v(x, y, z), v(x - 1.9f * s, y - 1, z + 5.2f), 12 - i * 1.6f, .65f, 10.5f - i * 1.6f,
                      .56f, i == 1 ? h->paint : iron);
            }
        }
        for (int i = 0; i < 5; i++) {
            float z = -39 + 15 * i;
            strut(h, v(23 * s, 1, z - 6), v(23 * s, 0, z + 7), 16, 12, 14, 14, i == 2 ? h->paint : iron);
            armour_belt(h, (Belt){v(39 * s, 1, z - 6), v(37 * s, 0, z + 7), 12, 14, s}, 1, light);
            if (h->detail) {
                strut(h, v(37 * s, 12, z - 6), v(35 * s, 13, z + 7), 2.4f, 1.6f, 2, 1.7f,
                      i % 2 ? h->paint : iron);
                strut(h, v(38 * s, -10, z - 6), v(36 * s, -13, z + 7), 1.8f, 2, 1.8f, 2, dark);
                for (int j = 0; j < 5; j++) {
                    float u = (j + 1) / 6.f;
                    block(h, s * (39.6f - 2 * u), -5, z - 6 + 13 * u, .32f, 2.5f, .41f, iron);
                }
            }
            panel(h, 23 * s, 14.1f, z - 4, 8, 7, black);
            if (h->detail)
                for (int j = 0; j < 4; j++)
                    panel(h, 23 * s, 14.3f, z - 3.6f + j * 1.6f, 6, .74f, j == 0 ? light : iron);
        }
        bridge_stack(h, 17 * s, -22, light);
        break;
    case 2: // ZENITH: vertical open frame suspended on swept spars.
        strut(h, v(29 * s, 0, -46), v(7 * s, 0, 23), 5, 4, 7, 5, h->paint);
        armour_belt(h, (Belt){v(34 * s, 0, -46), v(14 * s, 0, 23), 4, 5, s}, 7, light);
        for (int k = -1; k <= 1; k += 2) {
            strut(h, v(6 * s, 7 * k, -34), v(3 * s, 44 * k, 0), 5, 5, 3, 4, iron);
            strut(h, v(3 * s, 44 * k, 0), v(6 * s, 5 * k, 36), 3, 4, 4, 3, iron);
            armour_belt(h, (Belt){v(6 * s, 44 * k, 0), v(10 * s, 5 * k, 36), 4, 3, s}, 4, light);
            armour_belt(h, (Belt){v(11 * s, 7 * k, -34), v(6 * s, 44 * k, 0), 5, 4, s}, 4, light);
        }
        break;
    default: // AEGIS: twin open flight decks linked by an armoured keel.
        strut(h, v(14 * s, 0, -49), v(15 * s, 0, 35), 14, 5, 14, 4, h->paint);
        flight_bay(h, s, 25 * s, 1, 60, light);
        break;
    }
    if (h->detail) {
        for (int i = 0; i < 8; i++) {
            float z = -38 + 4 * i;
            block(h, 8.5f * s, 10.7f, z, 2.3f, 1, 1.73f, i % 3 ? iron : h->paint);
            panel(h, 8.5f * s, 11.78f, z - .78f, 1.55f, .71f, light);
        }
        strut(h, v(7 * s, -10, -33), v(5 * s, -10, 11), 2, 2, 2, 2, iron);
        for (int i = 0; i < 6; i++)
            panel(h, 7 * s, -12.07f, -31 + i * 2.8f, 1, .8f, light);
    }
}

void capital_ship(float x, float y, float span, float yaw, float pitch, float roll, int type, float thrust,
                  float time) {
    if (span <= 0 || (unsigned)type >= 4)
        return;
    Hull h;
    h.yard = false;
    h.part = OUTER;
    h.n = 0;
    h.x = x;
    h.y = y;
    h.k = span / 120;
    h.cy = cosf(yaw);
    h.sy = sinf(yaw);
    h.cp = cosf(pitch);
    h.sp = sinf(pitch);
    h.cr = cosf(roll);
    h.sr = sinf(roll);
    h.model = type;
    h.paint = (Color[]){0x936cc4ff, 0xb23e29ff, 0xd69a32ff, 0x3876a3ff}[type];
    Color light = (Color[]){0xb77dfffe, 0xff6a26fe, 0xffcd56fe, ice}[type];
    h.detail = detailed && span >= 170;
    float nose = type == 0 ? 28 : type == 3 ? 49 : 60;
    Rib keel[] = {{-53, 14, 9, 0, dark},   {-44, 17, 11, 0, iron}, {-41, 17, 11, 0, h.paint},
                  {-7, 15, 10, 0, iron},   {-4, 15, 10, 0, black}, {14, 13, 9, 0, white},
                  {nose, 6, 5, 0, h.paint}};
    SHELL((&h), 0, keel);
    for (int s = -1; s <= 1; s += 2) {
        flagship_parts(&h, s, light);
        armour_belt(&h, (Belt){v(13 * s, 0, 14), v(6 * s, 0, nose), 3.69f, 2.05f, s}, type == 0 ? 2 : 6,
                    light);
        capital_drive(&h, 8 * s, 0, light, thrust, time);
        if (type == 1 || type == 3)
            capital_drive(&h, (type == 1 ? 20 : 24) * s, 0, light, thrust, time);
    }
    bow_bay(&h, 0, 0, nose, 5, 2.8f, light);
    if (type != 1)
        bridge_stack(&h, 0, -17, light);
    if (type == 0)
        collar(&h, 20, 27, 23, 3, h.detail ? 24 : 12, light);
    if (type == 2)
        collar(&h, 0, 39, 51, 4, 8, light);
    flush(&h);
}
