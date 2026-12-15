// Close hull pass. Coordinates refer to the same dorsal, starboard and bow
// axes as the shells in ship.c. All appliqués use geometry in model space.
static Vec hull_lerp(Vec a, Vec b, float t) {
    return v(a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z));
}

typedef struct {
    Vec root_aft, tip_aft, root_lead, tip_lead;
} FoilPatch;

// Span u and local chord t follow sweep, taper and dihedral. This also keeps
// the Helios collector cells parallel to their cranked leading edge.
static Vec foil_point(const FoilPatch *f, float u, float t, float rise) {
    Vec p = hull_lerp(hull_lerp(f->root_aft, f->tip_aft, u), hull_lerp(f->root_lead, f->tip_lead, u), t);
    p.y += rise;
    return p;
}

static void foil_plate(Hull *h, const FoilPatch *f, float u, float end_u, float t, float end_t, float rise,
                       Color coat) {
    face(h, foil_point(f, u, t, rise), foil_point(f, end_u, t, rise), foil_point(f, end_u, end_t, rise),
         foil_point(f, u, end_t, rise), coat, 0);
}

// Keep the windows on the bevel of the pressure hull. Each patch spans a
// single rib interval so that even the tapered aft strake follows the skin.
static FoilPatch shoulder(const Rib *r, int side) {
    int high = side > 0 ? 1 : 0, low = side > 0 ? 2 : 7;
    return (FoilPatch){point(0, r[0], high), point(0, r[0], low), point(0, r[1], high), point(0, r[1], low)};
}

static void cabin_detail(Hull *h, const Rib *ribs) {
    // Dark bridge panels and amber cabin lights. Alpha 254 selects emission
    // in the mesh shader, keeping the lit panes visible on the night side.
    static const int panes[] = {4, 2, 7, 0, 0, 3, 5};
    int count = panes[h->model];
    for (int side = -1; side <= 1; side += 2) {
        FoilPatch deck = shoulder(ribs + 2, side);
        foil_plate(h, &deck, .045f, .61f, .034f, .97f, .15f, iron);
        foil_plate(h, &deck, .08f, .55f, .061f, .94f, .24f, 0x081323ff);
        for (int j = 0; j < count; j++) {
            float t = .075f + .85f * j / count, end = t + .68f / count;
            Color light = (j + h->model) % 4 == 1 ? 0x255479ff : j % 3 ? 0xf0b468fe : 0x72c4fffe;
            foil_plate(h, &deck, .16f, .43f, t, end, .33f, light);
        }
        foil_plate(h, &deck, .68f, .73f, .065f, .89f, .12f, black);
        foil_plate(h, &deck, .79f, .9f, .065f, .32f, .12f, h->paint);

        // Split access cover with an inset latch and paired grab rails.
        FoilPatch bay = shoulder(ribs + 4, side);
        float length = h->model == 2 || h->model == 6 ? .29f : .45f;
        float end = .08f + length;
        foil_plate(h, &bay, .06f, .90f, .08f, end, .12f, black);
        foil_plate(h, &bay, .11f, .84f, .108f, end - .028f, .20f, iron);
        foil_plate(h, &bay, .45f, .5f, .108f, end - .028f, .28f, dark);
        foil_plate(h, &bay, .33f, .62f, .12f, .17f, .33f, h->paint);
        for (int i = 0; i < 2; i++) {
            float u = .18f + .50f * i;
            foil_plate(h, &bay, u, u + .08f, end + .04f, end + .18f, .29f, dark);
            foil_plate(h, &bay, u, u + .08f, end + .18f, end + .22f, .30f, ice);
        }
        // A second row of work lights distinguishes the two larger hulls.
        if (count >= 5) {
            FoilPatch forward = shoulder(ribs + 5, side);
            foil_plate(h, &forward, .19f, .66f, .055f, .83f, .12f, black);
            for (int j = 0; j < 4; j++) {
                float t = .091f + .18f * j;
                foil_plate(h, &forward, .29f, .56f, t, t + .125f, .22f, j == 2 ? iron : ice);
            }
        }
    }
}

static const float foil_tips[][4] = {{50, 1, -36, -26}, {40, 1, -48, -38}, {54, 1, -36, -11}, {50, 7, 2, 12},
                                     {50, 1, -36, -26}, {44, 10, 7, 24},   {55, -5, -51, -24}};
static void hull_foil(Hull *h, float side) {
    // tip station, local height, trailing and leading z
    const float *q = foil_tips[h->model];
    float x = q[0] * side;
    FoilPatch f = {v(5 * side, 0, -32), v(x, q[1], q[2]), v(5 * side, 0, 23), v(x, q[1], q[3])};
    // Reinforced leading edge: exposed spar, separately painted wear plates.
    foil_plate(h, &f, .355f, .989f, .852f, .981f, .10f, black);
    for (int i = 0; i < 7; i++) {
        float u = .36f + .09f * i;
        foil_plate(h, &f, u, u + .083f, .872f, .954f, .18f, i == 5 ? h->paint : (i % 3 ? iron : white));
    }
    foil_plate(h, &f, .465f, .988f, .036f, .098f, .10f, dark);
    foil_plate(h, &f, .472f, .977f, .053f, .068f, .16f, iron);
    // Outboard casings and an inset array of independent radiator blades.
    foil_plate(h, &f, .567f, .769f, .444f, .791f, .11f, black);
    int cells = h->model == 6 ? 9 : 5;
    for (int i = 0; i < cells; i++) {
        float gap = .186f / cells, u = .575f + gap * i;
        Color coating = h->model == 6 ? (i % 2 ? 0x344a85ff : 0x435c9aff) : (i % 2 ? dark : iron);
        face(h, foil_point(&f, u, .466f, .18f), foil_point(&f, u + .78f * gap, .466f, .45f),
             foil_point(&f, u + .78f * gap, .764f, .45f), foil_point(&f, u, .764f, .18f), coating, 0);
    }
    foil_plate(h, &f, .572f, .763f, .59f, .607f, .49f, h->model == 6 ? h->paint : black);
    foil_plate(h, &f, .919f, .982f, .22f, .76f, .12f, dark);
    foil_plate(h, &f, .931f, .972f, .25f, .74f, .19f, iron);
    foil_plate(h, &f, .943f, .965f, .36f, .65f, .24f, side < 0 ? 0xff534aff : ice);

    // Cap the hollow end of the original wing, including the nav-light slit.
    Vec back = f.tip_aft, front = f.tip_lead;
    face(h, back, front, sub(front, v(0, 3, 0)), sub(back, v(0, 3, 0)), dark, 1);
    Vec p = hull_lerp(back, front, .63f), r = hull_lerp(back, front, .89f);
    p.x += side * .08f;
    r.x = p.x;
    face(h, sub(p, v(0, .8f, 0)), sub(r, v(0, .8f, 0)), sub(r, v(0, 1.5f, 0)), sub(p, v(0, 1.5f, 0)),
         side < 0 ? 0xff534aff : ice, 0);
    // Servo housings straddle the trailing edge instead of floating above it.
    for (int i = 0; i < 2; i++) {
        float u = .635f + i * .191f, w = .018f;
        Vec a = foil_point(&f, u - w, 0, -1), b = foil_point(&f, u + w, 0, -1);
        Vec c = sub(a, v(0, -1.55f, 1.55f)), d = sub(b, v(0, -1.55f, 1.55f));
        Vec e = foil_point(&f, u - w, .13f, .05f), j = foil_point(&f, u + w, .13f, .05f);
        face(h, a, b, d, c, dark, 0);
        face(h, c, d, j, e, iron, 1);
        face(h, a, c, e, foil_point(&f, u - w, .13f, -1), black, 0);
        face(h, b, d, j, foil_point(&f, u + w, .13f, -1), black, 0);
    }
    flush(h);
}

static void hull_nacelle(Hull *h, float side) {
    float x = side * h->engine_x;
    // The ceramic skirt surrounds an open bore, leaving the original hot core visible.
    Rib collars[] = {
        {-37.2f, 6.09f, 5.09f, 0, black}, {-37.8f, 6.49f, 5.49f, 0, iron}, {-38.4f, 6.49f, 5.49f, 0, dark},
        {-38.8f, 6.07f, 5.07f, 0, black}, {-43.7f, 5.08f, 4.12f, 0, iron}, {-44.1f, 4.72f, 3.81f, 0, dark},
        {-44.1f, 4.21f, 3.4f, 0, black},  {-43.6f, 3.94f, 3.13f, 0, ice},  {-43.56f, 3.47f, 2.72f, 0, black}};
    for (int i = 0; i < 8; i++)
        tube(h, x, collars[i], collars[i + 1]);
    // Individually tapered nozzle petals with bright titanium edges.
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) % 8;
        Rib a = {-38.72f, 6.36f, 5.35f, 0, 0}, b = {-43.74f, 5.29f, 4.29f, 0, 0};
        Vec l = point(x, a, i), r = point(x, a, j), p = point(x, b, i), q = point(x, b, j);
        face(h, hull_lerp(l, r, .06f), hull_lerp(l, r, .94f), hull_lerp(p, q, .87f), hull_lerp(p, q, .13f),
             i % 2 ? iron : 0x8699aaff, 0);
        // A raised strip avoids coplanar geometry at grazing view angles.
        a.r += .065f;
        a.w += .065f;
        b.r += .065f;
        b.w += .065f;
        l = point(x, a, i);
        r = point(x, a, j);
        p = point(x, b, i);
        q = point(x, b, j);
        face(h, hull_lerp(l, r, .09f), hull_lerp(l, r, .16f), hull_lerp(p, q, .23f), hull_lerp(p, q, .16f),
             white, 0);
    }
    // Canted louvers above the nacelle's existing black recess.
    for (int i = 0; i < 4; i++) {
        float z = -30.55f + i * 2;
        face(h, v(x - 2.22f, 6.22f, z), v(x + 2.22f, 6.22f, z), v(x + 2.22f, 6.89f, z + 1.13f),
             v(x - 2.22f, 6.89f, z + 1.13f), iron, 0);
        face(h, v(x - 2.22f, 6.89f, z + 1.13f), v(x + 2.22f, 6.89f, z + 1.13f),
             v(x + 2.22f, 6.25f, z + 1.13f), v(x - 2.22f, 6.25f, z + 1.13f), black, 0);
    }
    // Access hatch on the outboard vertical wall, bounded by the straight ribs.
    for (int i = 0; i < 3; i++) {
        float u = x + side * (7.06f + .08f * i), z = -30.8f + .32f * i, w = 2.1f - .25f * i;
        face(h, v(u, -w, z), v(u, w, z), v(u, w, -52.8f - z), v(u, -w, -52.8f - z),
             i == 0   ? black
             : i == 1 ? iron
                      : dark,
             0);
    }
    for (int i = 0; i < 4; i++) {
        float u = x + side * 7.3f, z = i < 2 ? -29.8f : -23.5f, y = i % 2 ? 1.4f : -1.4f;
        face(h, v(u, y, z), v(u, y + .34f, z), v(u, y + .34f, z + .38f), v(u, y, z + .38f), white, 0);
    }
    // Recessed inspection windows, following the taper from -19 to -6.
    for (int i = 0; i < 4; i++) {
        float z = -18.45f + i * 3.1f;
        float y = 6 - (z + 19) / 13;
        float y2 = y - 2.8f / 13;
        face(h, v(x - 2.6f, y + .14f, z), v(x + 2.6f, y + .14f, z), v(x + 2.6f, y2 + .14f, z + 2.8f),
             v(x - 2.6f, y2 + .14f, z + 2.8f), i == 1 ? h->paint : iron, 0);
        panel(h, x, y + .24f, z + .44f, 1.89f, .52f, i == 1 ? ice : black);
    }
    flush(h);
}

// Recessed circular transfer hatch with a 1.30 m clear opening and a
// striped raised coaming. The human-scale landmark stays fixed in metres.
static void dorsal_hatch(Hull *h) {
    float r = .65f / h->unit;
    float z = -19, y = h->roof + 2.28f;
    for (int i = 0; i < 12; i++) {
        float a = i * .52359878f, b = (i + 1) * .52359878f;
        float u = r * cosf(a), v1 = r * sinf(a), w = r * cosf(b), t = r * sinf(b);
        Vec p = v(u, y, z + v1), q = v(w, y, z + t);
        Vec l = v(u * 1.27f, y + .53f, z + v1 * 1.27f), j = v(w * 1.27f, y + .53f, z + t * 1.27f);
        face(h, p, q, j, l, i % 3 == 0 ? 0xffaf42fe : iron, 0);
        face(h, l, j, v(j.x, y - 2.4f, j.z), v(l.x, y - 2.4f, l.z), dark, 0);
        face(h, p, q, v(0, y, z), v(0, y, z), black, 0);
    }
    panel(h, 0, y + .05f, z - .68f * r, .66f * r, 1.36f * r, iron);
    panel(h, 0, y + .1f, z - .68f * r, .06f * r, 1.36f * r, black);
    panel(h, 0, y + .15f, z - .08f * r, .45f * r, .16f * r, ice);
}
static void hull_detail(Hull *h) {
    for (int i = -1; i <= 1; i += 2) {
        hull_foil(h, (float)i);
        hull_nacelle(h, (float)i);
    }
    // Canopy compression bands follow the glass ribs, including the sloping
    // forward section. Slight offsets keep them above the cockpit reflections.
    if (h->unit)
        h->part = GLASS;
    Rib seal[] = {{-.2f, 6.12f, 4.13f, 7, black},  {.34f, 6.13f, 4.19f, 7, iron},
                  {9.02f, 6.13f, 5.12f, 7, black}, {9.3f, 6.21f, 5.2f, 7, iron},
                  {9.87f, 6.21f, 5.2f, 7, dark},   {10.2f, 6.09f, 5.09f, 7, black},
                  {22.7f, 4.2f, 3.22f, 6, iron},   {23.24f, 4.08f, 3.09f, 6, black}};
    for (int i = 0; i < 7; i++)
        if (i != 1 && i != 5)
            tube(h, 0, seal[i], seal[i + 1]);
    // Twin spine rails and recessed transverse vents around the existing light strip.
    for (int side = -1; side <= 1; side += 2) {
        // Side seals and the rail where the sliding canopy meets the forward cowl.
        for (int i = 0; i < 2; i++) {
            float x = side * (6.06f + i * .07f);
            float tip = side * (4.09f + i * .07f);
            float lower = 6.1f + i * .38f, upper = 6.84f - i * .13f;
            face(h, v(x, lower, -.08f), v(x, lower, 11), v(x, upper, 11), v(x, upper, -.08f),
                 i ? iron : black, 0);
            face(h, v(x, lower, 11), v(tip, lower - .68f, 23), v(tip, upper - .68f, 23), v(x, upper, 11),
                 i ? iron : black, 0);
        }
    }
    if (h->unit)
        h->part = SPINE;
    for (int side = -1; side <= 1; side += 2) {
        float x = side * 1.69f;
        panel(h, x, 10.1f, -24.6f, .53f, 15.6f, dark);
        for (int i = 0; i < 8; i++)
            panel(h, x, 10.18f, -24.31f + 1.92f * i, .4f, 1.38f, i == 0 ? h->paint : iron);
        panel(h, side * 3.6f, 8.14f, -12.75f, .85f, 3.5f, black);
        panel(h, side * 3.6f, 8.21f, -12.34f, .64f, 2.72f, iron);
        panel(h, side * 3.6f, 8.28f, -11.93f, .34f, 1.9f, ice);
    }
    if (h->unit) {
        h->part = OUTER;
        dorsal_hatch(h);
        h->part = PRESSURE;
    }
    // Armoured nose ridge tapers with the shorter Atlas bow.
    float root = h->unit ? 8 : 6, z = h->unit ? 26 : 25;
    float n = h->model == 1 ? 68 : h->model == 2 ? 45 : 61;
    face(h, v(-1.85f, root + .09f, z), v(1.85f, root + .09f, z), v(.9f, 4.08f, n - 14),
         v(-.9f, 4.08f, n - 14), dark, 0);
    face(h, v(-1.36f, root + .17f, z), v(1.36f, root + .17f, z), v(.59f, 4.19f, n - 14),
         v(-.59f, 4.19f, n - 14), iron, 0);
    face(h, v(-.3f, root + .22f, z), v(.3f, root + .22f, z), v(.23f, 4.25f, n - 14), v(-.23f, 4.25f, n - 14),
         h->paint, 0);
    flush(h);
}

// Cinematic close mesh. Each blast tube has an actual bore, dark in the
// inspection bay, and an emissive annular throat and narrow plume in flight.
// Keep the lip inside the existing wing engine skirt (-44.1 model units).
static void exhaust_mesh(Hull *h, float x, float power) {
    float z = x == 0 ? -36.f : -43.f;
    float flare = x == 0 ? 3.38f : 2.68f;
    float choke = 1.78f + .44f * power;
    bool live = !h->yard && power > .01f;
    Color hot = live ? 0x52d6fffe : 0x342f2eff;
    Color arc = live ? 0xd8fbfffe : black;
    float lip = x == 0 ? 3.9f : 1.08f;
    float r[] = {flare + .51f, flare + .22f, flare, choke, choke * .81f, choke * .56f, 0};
    float d[] = {.04f, lip, lip, .46f, .44f, .37f, .34f};
    int segments = h->detail ? 24 : 12;
    Vec last[7] = {0};
    for (int i = 0; i <= segments; ++i) {
        float angle = i * 6.2831853f / segments;
        float u = cosf(angle), v1 = sinf(angle);
        Vec ring[7];
        for (int j = 0; j < 7; ++j)
            ring[j] = v(x + u * r[j], v1 * r[j], z - d[j]);
        if (i) {
            Color coat[] = {i % 3 ? dark : iron, i % 4 ? 0xb6a388ff : iron,
                            i % 3 ? 0x3e3633ff : black, hot, black, arc};
            for (int j = 0; j < 6; ++j)
                face(h, last[j], ring[j], ring[j + 1], last[j + 1], coat[j], 0);
            if (live) {
                Vec tip = v(x, 0, z - lip - 12 * power);
                face(h, last[5], ring[5], tip, tip, i % 3 ? 0x459bd4fe : 0x61defafe, 0);
            }
        }
        for (int j = 0; j < 7; ++j)
            last[j] = ring[j];
    }
}

static void airframe(Hull *h, float power) {
    // Dimensions here already include the pressure hull fit. Do not apply it twice.
    h->part = OUTER;
    exhaust_mesh(h, 0, power);
    for (int s = -1; s <= 1; s += 2) {
        float x = s * h->engine_x;
        exhaust_mesh(h, x, power);
        // The canted shoulders follow the individual ship's pressure hull.
        // Split the fairing into a lower shoe, a saddle and swept dorsal fin.
        float y = h->roof;
        float base = 5.1f * h->beam * s;
        float incline = h->model == 5 ? 5 : -8;
        float fin = h->model == 1 ? 7 : h->model == 6 ? 3 : 5;
        strut(h, v(base, y, -29), v(base, y, -7), .86f, .94f, 1.1f, .58f, dark);
        strut(h, v(base, y + 1, -27), v(base, y + .65f, -11), .65f, .42f, .52f, .32f, iron);
        Vec aft = v(base, y + 1, -26), fore = v(base, y + .81f, -12);
        Vec tip = v(base + s * 2.3f, y + fin, -24 + incline);
        Vec nose = v(tip.x, tip.y, tip.z + 5);
        Vec w = v(s * .55f, 0, 0);
        face(h, aft, fore, nose, tip, iron, 1);
        face(h, sub(aft, w), sub(fore, w), sub(nose, w), sub(tip, w), dark, 1);
        face(h, aft, sub(aft, w), sub(tip, w), tip, h->paint, 1);
        face(h, fore, sub(fore, w), sub(nose, w), nose, white, 1);
        face(h, tip, nose, sub(nose, w), sub(tip, w), ice, 0);
        // Forward split chine, with exposed structural rib under the cowl.
        float bow = h->model == 1 ? 68 : h->model == 2 ? 45 : 61;
        float shoulder = 9.6f * h->beam * s, end = 4.1f * h->beam * s;
        strut(h, v(shoulder, y * .54f, 21), v(end, y * .27f, bow - 10), 1.75f, 1.3f, .5f, .42f, dark);
        strut(h, v(shoulder, y * .54f + 1.26f, 23), v(end, y * .27f + .4f, bow - 10.5f),
              1.56f, .39f, .46f, .18f, iron);
        strut(h, v(shoulder, y * .54f, 20), v(shoulder, y * .54f, 23), 1.6f, 1.22f, 1.92f, 1.62f, h->paint);
        if (!h->detail)
            continue;
        // Cantilevered wing ribs bridge the engine cowling and radiator.
        const float *q = foil_tips[h->model];
        FoilPatch foil = {v(5 * s, 0, -32), v(q[0] * s, q[1], q[2]), v(5 * s, 0, 23), v(q[0] * s, q[1], q[3])};
        for (int k = 0; k < 3; ++k) {
            float u = .565f + k * .109f;
            Vec root = foil_point(&foil, u, .03f, .17f), peak = foil_point(&foil, u, .19f, 1.08f);
            Vec edge = foil_point(&foil, u, .41f, .14f);
            strut(h, root, peak, .37f, .23f, .61f, .38f, k == 1 ? h->paint : iron);
            strut(h, peak, edge, .61f, .38f, .33f, .2f, dark);
        }
        // Two rails carry a vented service cover on each engine.
        for (int k = -1; k <= 1; k += 2) {
            float rail = x + k * 3.48f;
            strut(h, v(rail, 5.85f, -33), v(rail, 6.1f, -19), .37f, .54f, .35f, .42f, dark);
            strut(h, v(rail, 6.1f, -19), v(x + k * 2.87f, 5, -5), .35f, .42f, .22f, .24f, 0xb7a38aff);
            for (int j = 0; j < 3; ++j)
                block(h, rail, 6.31f, -31 + 5 * j, .52f, .33f, .54f, iron);
        }
    }
}
