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

static void hull_foil(Hull *h, float side) {
    // tip station, local height, trailing and leading z
    static const float tips[][4] = {{50, 1, -36, -26}, {40, 1, -48, -38}, {54, 1, -36, -11}, {50, 7, 2, 12},
                                    {50, 1, -36, -26}, {44, 10, 7, 24},   {55, -5, -51, -24}};
    const float *q = tips[h->model];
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
    float x = side * (h->model == 2 || h->model == 6 ? 24 : h->model == 5 ? 15 : 19);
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

static void hull_detail(Hull *h) {
    for (int i = -1; i <= 1; i += 2) {
        hull_foil(h, (float)i);
        hull_nacelle(h, (float)i);
    }
    // Canopy compression bands follow the glass ribs, including the sloping
    // forward section. Slight offsets keep them above the cockpit reflections.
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
        float x = side * 1.69f;
        panel(h, x, 10.1f, -24.6f, .53f, 15.6f, dark);
        for (int i = 0; i < 8; i++)
            panel(h, x, 10.18f, -24.31f + 1.92f * i, .4f, 1.38f, i == 0 ? h->paint : iron);
        panel(h, side * 3.6f, 8.14f, -12.75f, .85f, 3.5f, black);
        panel(h, side * 3.6f, 8.21f, -12.34f, .64f, 2.72f, iron);
        panel(h, side * 3.6f, 8.28f, -11.93f, .34f, 1.9f, ice);
    }
    // Armoured nose ridge tapers with the shorter Atlas bow.
    float n = h->model == 1 ? 68 : h->model == 2 ? 45 : 61;
    face(h, v(-1.85f, 6.09f, 25), v(1.85f, 6.09f, 25), v(.9f, 4.08f, n - 14), v(-.9f, 4.08f, n - 14), dark,
         0);
    face(h, v(-1.36f, 6.17f, 25), v(1.36f, 6.17f, 25), v(.59f, 4.19f, n - 14), v(-.59f, 4.19f, n - 14), iron,
         0);
    face(h, v(-.3f, 6.22f, 25), v(.3f, 6.22f, 25), v(.23f, 4.25f, n - 14), v(-.23f, 4.25f, n - 14), h->paint,
         0);
    flush(h);
}
