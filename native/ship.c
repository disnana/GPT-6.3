#include "interior.h"
#include <math.h>
#include <stdlib.h>

int detailed;
int mesh_count;
MeshRun meshes[MAX_MESHES];
// Model axes: starboard, dorsal, bow. Orthographic dock and chase cameras.
typedef struct {
    Vec p[4];
    float d;
    Color color;
    int seam;
} Plate;
typedef struct {
    float x, y, k, cy, sy, cp, sp, cr, sr;
    int n, detail, model;
    Color paint;
    bool yard, cinematic;
    float unit, beam, roof, engine_x;
    enum { OUTER, PRESSURE, GLASS, SPINE } part;
    Plate faces[320];
} Hull;
static const Color white = 0xd5e1eaff, dark = 0x354860ff, iron = 0x647c94ff, black = 0x132035ff;
static const Color ice = 0x90ffffff;
static Vec v(float x, float y, float z) { return (Vec){x, y, z}; }
static Vec sub(Vec a, Vec b) { return v(a.x - b.x, a.y - b.y, a.z - b.z); }
static Vec cross(Vec a, Vec b) {
    return v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static Vec project_ship(Hull *h, Vec a) {
    float x = a.x * h->cr - a.y * h->sr, y = a.x * h->sr + a.y * h->cr;
    float z = a.z * h->cy - x * h->sy;
    float depth = z * h->cp - y * h->sp;
    float scale = detailed && h->sp < .99999f ? h->k * 260.f / (260.f + depth) : h->k;
    return v(h->x + scale * (x * h->cy + a.z * h->sy), h->y - scale * (y * h->cp + z * h->sp), depth);
}
static unsigned channel(unsigned c, float f) { return (unsigned)fminf(255, (c & 255) * f); }
static Color lit(Color c, float t) {
    return channel(c >> 24, t) << 24 | channel(c >> 16, t * .95f + .05f) << 16 |
           channel(c >> 8, t * .83f + .19f) << 8 | 255;
}
// Convert the separate cockpit, hull and fairing into the same local frame
// before lighting. The canopy is 2.64 m wide on every flyable model.
static Vec fit_deck(const Hull *h, Vec p) {
    if (h->part == GLASS) {
        float scale = .22f / h->unit;
        p.x *= scale;
        p.y = h->roof + (p.y - 7) * scale;
        p.z = 13 + (p.z - 12) * .15f / h->unit;
    } else if (h->part == PRESSURE) {
        p.x *= h->beam;
        p.y *= h->roof / 8;
    } else if (h->part == SPINE) {
        p.y += h->roof - 8;
    }
    return p;
}
// Depth ordering within each assembly. Draw detached mirrored assemblies far to near.
static Vec berth_point(const Hull *h, Vec p) {
    return v(p.x * h->unit, h->y + p.y * h->unit, h->x + p.z * h->unit);
}
static void face(Hull *h, Vec a, Vec b, Vec c, Vec d, Color color, int seam) {
    if (h->n >= (int)SDL_arraysize(h->faces))
        return;
    if (h->part != OUTER) {
        a = fit_deck(h, a);
        b = fit_deck(h, b);
        c = fit_deck(h, c);
        d = fit_deck(h, d);
    }
    if (h->yard) {
        room_hull_face(berth_point(h, a), berth_point(h, b), berth_point(h, c), berth_point(h, d),
                       color == ice ? 0x84fafffe : color);
        return;
    }
    Vec n = cross(sub(b, a), sub(d, a));
    float m = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
    if (m < .0001f)
        return;
    Vec p = project_ship(h, a), q = project_ship(h, b), r = project_ship(h, c), s = project_ship(h, d);
    if (detailed) {
        if (used > MAX_VERTS - 6)
            return;
        if (!mesh_count || meshes[mesh_count - 1].monitor ||
            meshes[mesh_count - 1].first + meshes[mesh_count - 1].count != used) {
            if (mesh_count >= MAX_MESHES)
                return;
            meshes[mesh_count++] = (MeshRun){used, 0, false};
        }
        Vec points[] = {p, q, r, s};
        float rx = n.x * h->cr - n.y * h->sr, ry = n.x * h->sr + n.y * h->cr;
        float rz = n.z * h->cy - rx * h->sy;
        float scale = (rz * h->cp - ry * h->sp) > 0 ? -1 / m : 1 / m;
        float nx = (rx * h->cy + n.z * h->sy) * scale;
        float ny = (ry * h->cp + rz * h->sp) * scale;
        int packed = (int)roundf((nx + 1) * 511.5f) + 1024 * (int)roundf((ny + 1) * 511.5f);
        if (color == ice)
            color = 0x84fafffe;
        for (int i = 0; i < 6; i++) {
            int j = (int[]){0, 1, 2, 0, 2, 3}[i];
            Vec t = points[j];
            batch[used++] = (Vertex){t.x, t.y, -2.f - (260.f + t.z) / h->k, packed + (seam ? j : 4) * 1048576,
                                     SDL_SwapBE32(color)};
        }
        meshes[mesh_count - 1].count += 6;
        return;
    }
    float sign = ((q.x - p.x) * (s.y - p.y) - (q.y - p.y) * (s.x - p.x)) > 0 ? 1 : -1;
    float key = sign * (.33f * n.x + .78f * n.y + .48f * n.z) / m;
    float brightness = .55f + .61f * key;
    if (brightness < .29f)
        brightness = .29f;
    // Cool bounce from the planet and a hard white key from above.
    if (color != ice && color != 0xff534aff && (color & 255) == 255)
        color = lit(color, brightness);
    color |= 255;
    h->faces[h->n++] = (Plate){{p, q, r, s}, (p.z + q.z + r.z + s.z) * .25f, color, seam};
}
static int compare(const void *a, const void *b) {
    float d = ((const Plate *)b)->d - ((const Plate *)a)->d;
    return (d > 0) - (d < 0);
}
static void flush(Hull *h) {
    if (detailed || h->yard)
        return;
    qsort(h->faces, h->n, sizeof(Plate), compare);
    for (int i = 0; i < h->n; i++) {
        Plate *f = h->faces + i;
        Vec *a = f->p;
        tri(a[0].x, a[0].y, a[1].x, a[1].y, a[2].x, a[2].y, f->color);
        tri(a[0].x, a[0].y, a[2].x, a[2].y, a[3].x, a[3].y, f->color);
        if (h->detail && f->seam) {
            for (int j = 0; j < 4; j++) {
                Vec b = a[(j + 1) % 4];
                line(a[j].x, a[j].y, b.x, b.y, .88f, 0x08163085);
            }
            line(a[0].x, a[0].y, a[1].x, a[1].y, .8f, 0xe4faff65);
        }
    }
    h->n = 0;
}
typedef struct {
    float z, w, r, y;
    Color c;
} Rib;
static Vec point(float x, Rib a, int j) {
    static const float xx[] = {-.58, .58, 1, 1, .58, -.58, -1, -1};
    static const float yy[] = {1, 1, .41, -.41, -1, -1, -.41, .41};
    return v(x + a.w * xx[j], a.y + a.r * yy[j], a.z);
}
static void tube(Hull *h, float x, Rib a, Rib b) {
    for (int i = 0; i < 8; i++) {
        int j = (i + 1) % 8;
        Color c = a.c;
        if ((i == 2 || i == 6) && c == white)
            c = iron;
        face(h, point(x, a, i), point(x, a, j), point(x, b, j), point(x, b, i), c, 1);
    }
}
static void shell(Hull *h, float x, Rib *r, int count) {
    for (int i = 0; i < count - 1; i++)
        tube(h, x, r[i], r[i + 1]);
    for (int i = 0; i < count; i += count - 1) {
        Rib a = r[i], b = a;
        b.w = b.r = .02f;
        b.c = a.c = black;
        tube(h, x, a, b);
    }
}
#define SHELL(h, x, arr) shell(h, x, arr, sizeof(arr) / sizeof(Rib))
static void panel(Hull *h, float x, float y, float z, float w, float length, Color c) {
    face(h, v(x - w, y, z), v(x + w, y, z), v(x + w, y, z + length), v(x - w, y, z + length), c, 0);
}
static void wing(Hull *h, float side) {
    float x = side * (h->model == 1 ? 40 : h->model == 2 ? 54 : 50);
    float back = h->model == 1 ? -48 : h->model == 3 ? 2 : -36;
    float front = back + (h->model == 2 ? 25 : 10);
    float w = side * 5, y = h->model == 3 ? 7 : 1;
    if (h->model == 5) { // Mirage: high-mounted, forward-swept split fins.
        back = 7;
        front = 24;
        y = 10;
        x = side * 44;
    } else if (h->model == 6) { // Helios: broad, cranked solar wings.
        back = -51;
        front = -24;
        y = -5;
        x = side * 55;
    }
    float stations[] = {0, .31f, .56f, .78f, .81f, .9f, 1};
    Color paints[] = {dark, iron, white, dark, h->paint, white};
    for (int j = 0; j < 6; j++) {
        float l = stations[j], r = stations[j + 1];
        Vec a = v(w + (x - w) * l, y * l, -32 + (back + 32) * l),
            b = v(w + (x - w) * r, y * r, -32 + (back + 32) * r);
        Vec c = v(b.x, b.y, 23 + (front - 23) * r), d = v(a.x, a.y, 23 + (front - 23) * l);
        Vec aa = sub(a, v(0, 3, 0)), bb = sub(b, v(0, 3, 0)), cc = sub(c, v(0, 3, 0)),
            dd = sub(d, v(0, 3, 0));
        face(h, aa, bb, cc, dd, dark, 0);
        face(h, a, b, bb, aa, iron, 1);
        face(h, c, d, dd, cc, white, 1);
        face(h, a, b, c, d, paints[j], 1);
    }
    flush(h);
    if (h->detail && h->sp > 0.25f) {
        // Squadron chevrons follow the swept trailing edge.
        for (int i = 0; i < 3; i++) {
            float a = .61f + i * .051f, b = a + .032f;
            Vec l = v(w + (x - w) * a, y * a, -28 + (back + 32) * a);
            Vec r = v(w + (x - w) * b, y * b, -28 + (back + 32) * b);
            face(h, l, r, sub(r, v(0, 0, -4)), sub(l, v(0, 0, -6)), dark, 0);
        }
        flush(h);
    }
    if (h->model == 5 || h->model == 6) {
        // Separate control surfaces leave a lit channel between the wings.
        float z = h->model == 5 ? -50 : 32;
        float extent = h->model == 5 ? 32 : 43;
        Vec root = v(side * 9, 2, 0), tip = v(side * extent, -4, z);
        Vec trailing = v(side * (extent + 2), -4, z - 6), base = v(side * 8, 0, -22);
        face(h, root, tip, trailing, base, h->paint, 1);
        face(h, root, tip, tip, v(side * (extent - 3), 6, z - 9), iron, 0);
        flush(h);
        if (!h->yard) {
            Vec a = project_ship(h, tip), b = project_ship(h, trailing);
            line(a.x, a.y, b.x, b.y, 1.8f * h->k, ice);
            glow(a.x, a.y, 4 * h->k, 0x7beaffed);
        }
    }
    // Swept vertical stabilizer and position light.
    float lean = x + side * 4;
    face(h, v(x, y, back), v(lean, y + 8, back - 7), v(lean, y + 8, back - 1), v(x, y, front), h->paint, 1);
    face(h, v(x, y, back), v(x - side * 2, y, back), v(lean - side, y + 8, back - 7),
         v(lean, y + 8, back - 7), white, 1);
    flush(h);
    if (h->yard)
        return;
    Vec lamp = project_ship(h, v(lean, y + 8, back - 4));
    glow(lamp.x, lamp.y, 1.8f * h->k, 0x56ffffff);
}
static void turbine(Hull *h, float x, float z, float power, float t) {
    if (h->yard || h->cy < 0 || h->cinematic)
        return;
    Vec p = project_ship(h, v(x, 0, z)), q = project_ship(h, v(x, 0, z - 6 - 23 * power));
    Color c = h->model == 3 ? 0xff573abb : 0x28dcffb9;
    float k = h->k;
    glow(p.x, p.y, k * 10, c);
    for (int i = 0; i < 9; i++) {
        float f = i * .11f;
        float r = (1 - f) * k * (4.5f + .35f * sinf(t * 31 + x + i));
        float a = p.x + (q.x - p.x) * f, b = p.y + (q.y - p.y) * f;
        glow(a, b, r * 1.8f, c);
        if (i < 7)
            disk(a, b, r * .54f, 0xe2ffffff);
    }
}
static void engine(Hull *h, float side, float power, float t) {
    float x = side * h->engine_x;
    float n = h->model == 1 ? 41 : h->model == 2 ? 22 : 16;
    if (h->model == 5) {
        n = 30;
    }
    if (h->model == 6) {
        n = 38;
    }
    Rib ribs[] = {{-43, 5, 4, 0, dark},     {-40, 6, 5, 0, iron},    {-37, 6, 5, 0, black},
                  {-35, 7, 6, 0, h->paint}, {-32, 7, 6, 0, white},   {-21, 7, 6, 0, dark},
                  {-19, 7, 6, 0, white},    {-6, 6, 5, 0, h->paint}, {-3, 6, 5, 0, white},
                  {n - 4, 3, 3, 0, dark},   {n, 2, 2, 0, black}};
    SHELL(h, x, ribs);
    flush(h);
    if (h->sp >= 0) {
        panel(h, x, 6.1, -31, 2.7, 9, black);
        for (int i = 0; i < 4; i++)
            panel(h, x, 6.2, -30 + 2 * i, 2.2, .9, iron);
        panel(h, x, 6.3, -22, 2.1, .55, ice);
        flush(h);
    }
    turbine(h, x, -43, power, t);
}
static void cabin_detail(Hull *h, const Rib *ribs);
static void center_body(Hull *h, float thrust, float t) {
    float n = h->model == 1 ? 68 : h->model == 2 ? 45 : 61;
    Rib ribs[] = {{-36, 6, 4, 0, iron},      {-32, 7, 5, 0, dark},  {-28, 9, 7, 0, white},
                  {-13, 11, 8, 0, h->paint}, {-9, 11, 8, 0, white}, {9, 10, 7, 0, white},
                  {24, 8, 6, 0, dark},       {25, 8, 6, 0, white},  {n - 14, 5, 4, 0, h->paint},
                  {n - 10, 4, 3, 0, white},  {n, 1, 1, 0, black}};
    if (h->unit) {
        // Full-pressure cross section through the walkable aft compartment.
        for (int i = 2; i <= 7; ++i) {
            ribs[i].w = 11;
            ribs[i].r = 8;
        }
        ribs[2].z = -31;
        ribs[7].z = 26;
        h->part = PRESSURE;
    }
    SHELL(h, 0, ribs);
    flush(h);
    if (h->sp >= 0 || (detailed && h->unit)) {
        if (h->unit)
            h->part = GLASS;
        Rib glass[] = {{-5, 6, 2, 6, dark}, {0, 6, 4, 7, 0x255978ff},  {9, 6, 5, 7, 0x4cbcd6ff},
                       {10, 6, 5, 7, dark}, {11, 6, 5, 7, 0x246383ff}, {23, 4, 3, 6, 0x17334fff},
                       {29, 2, 1, 5, dark}};
        SHELL(h, 0, glass);
        flush(h);
        if (h->detail && h->sp > .25f) {
            // Sky reflection across the forward canopy.
            face(h, v(-3, 12, 11), v(-.9, 12, 11), v(2, 9.45, 21.2), v(1.2, 9.45, 21.2), 0x5acfe4ff, 0);
            face(h, v(-3, 12, 11), v(-2.5, 12, 11), v(.2, 10.25, 18), v(-.2, 10.25, 18), ice, 0);
            flush(h);
        }
        if (h->unit)
            h->part = SPINE;
        Rib spine[] = {{-30, 3, 1, 7, dark}, {-25, 4, 2, 8, iron}, {-8, 4, 2, 8, dark}, {-5, 3, 1, 7, black}};
        SHELL(h, 0, spine);
        flush(h);
        panel(h, 0, 10.1, -24, 1, 13, black);
        panel(h, 0, 10.2, -23, .48, 11, ice);
        flush(h);
    }
    if ((detailed || h->yard) && h->detail && h->unit) {
        h->part = PRESSURE;
        cabin_detail(h, ribs);
    }
    h->part = OUTER;
    turbine(h, 0, -36, thrust, t);
}
static Vec hull_lerp(Vec, Vec, float);
#include "capital.inc"
#include "hull_detail.inc"

// Distant pressure hull. Reuse the bevels of the full hull but join whole
// sections and skip hidden faces before projection. The rib winding points
// inward, so a positive dot product faces away from the eye.
static void escort_body(Hull *h, Vec eye, float w, float roof, float nose) {
    const Rib sections[] = {{-36, 6, 4, 0, dark},
                            {-27, w, roof, 0, white},
                            {23, w, roof, 0, iron},
                            {nose - 11, .38f * w, .4f * roof, 0, h->paint},
                            {nose, 1, 1, 0, black}};
    for (int k = 0; k < 4; k++) {
        Rib a = sections[k], b = sections[k + 1];
        for (int i = 0; i < 8; i++) {
            int j = (i + 1) % 8;
            Vec l = point(0, a, i), r = point(0, a, j), t = point(0, b, i);
            Vec n = cross(sub(r, l), sub(t, l)), ray = sub(eye, l);
            if (n.x * ray.x + n.y * ray.y + n.z * ray.z > 0)
                continue;
            Color color = a.c;
            if (k == 1) {
                color = i == 0 || i == 4 ? white : i == 2 || i == 6 ? dark : iron;
                if (i == 2 || i == 6) {
                    float wall = (i == 2 ? 1 : -1) * (w + .25f);
                    face(h, v(wall, .2f, -18), v(wall, .2f, 4), v(wall, 2.1f, 4), v(wall, 2.1f, -18),
                         h->model == 3 ? 0xff4c22fe : 0x67c6e5fe, 0);
                }
            }
            face(h, l, r, point(0, b, j), t, color, k == 1 && h->k > .55f);
        }
    }
    // Close each visible end of the octagon with three strips.
    if (eye.z < -36 || eye.z > nose) {
        Rib end = sections[eye.z < -36 ? 0 : 4];
        for (int j = 0; j < 3; j++)
            face(h, point(0, end, (8 - j) % 8), point(0, end, 1 + j), point(0, end, 2 + j),
                 point(0, end, 7 - j), dark, 0);
        if (eye.z < -36)
            endcap(h, 0, 0, -36.1f, 3.5f, 2.8f, h->model == 3 ? 0xff6634fe : ice);
    }
}

// The nacelle has two joined tapers. Only emit the outside skin and
// the visible end, leaving the internal joint open.
static void escort_engine(Hull *h, Vec eye, float x, float bow) {
    float z[] = {-44, -16, bow}, width[] = {5, 6.7f, 2}, height[] = {4, 5.8f, 2};
    for (int k = 0; k < 2; k++) {
        float length = z[k + 1] - z[k];
        float t = (eye.z - z[k]) / length;
        float w = width[k], r = height[k], w1 = width[k + 1], r1 = height[k + 1];
        for (int side = -1; side <= 1; side += 2) {
            if (side * (eye.x - x) > w + t * (w1 - w))
                face(h, v(x + side * w, -r, z[k]), v(x + side * w, r, z[k]), v(x + side * w1, r1, z[k + 1]),
                     v(x + side * w1, -r1, z[k + 1]), k ? iron : dark, 0);
            if (side * eye.y > r + t * (r1 - r))
                face(h, v(x - w, side * r, z[k]), v(x + w, side * r, z[k]), v(x + w1, side * r1, z[k + 1]),
                     v(x - w1, side * r1, z[k + 1]), k ? white : dark, 0);
        }
    }
    if (eye.z < -44)
        endcap(h, x, 0, -44, 5, 4, black);
    else if (eye.z > bow)
        endcap(h, x, 0, bow, 2, 2, black);
}

// Mid and far tiers retain the same tips, engine spacing and pressure section.
static void formation_mesh(Hull *h, bool medium, float power) {
    int m = h->model;
    float w = h->unit ? 11 * h->beam : 11, roof = h->unit ? h->roof : 8;
    float nose = m == 1 ? 68 : m == 2 ? 45 : 61;
    float engine_bow = (float[]){16, 41, 22, 16, 16, 30, 38}[m];
    // Inverse of project_ship. At plan view the camera is orthographic.
    float distance = h->sp >= .99999f ? 1e6f : 260.f;
    float lateral = h->sy * h->cp;
    Vec eye = v(distance * (lateral * h->cr + h->sp * h->sr), distance * (h->sp * h->cr - lateral * h->sr),
                -distance * h->cy * h->cp);
    float far = h->sy >= 0 ? -1 : 1;
    for (int i = 0; i < 2; i++) {
        float s = i ? -far : far;
        const float *q = foil_tips[m];
        Vec a = v(5 * s, 0, -32), b = v(q[0] * s, q[1], q[2]), c = v(q[0] * s, q[1], q[3]),
            d = v(5 * s, 0, 23);
        Vec up = v(0, 3, 0);
        if (detailed) {
            // Paint both skins, including the underside seen from the cabin.
            // The normal points toward the top of the aerofoil on both sides.
            float slope = s * q[1] / (q[0] - 5);
            bool top = eye.y >= slope * (eye.x - a.x);
            Vec lift = top ? v(0, 0, 0) : up;
            FoilPatch f = {sub(a, lift), sub(b, lift), sub(d, lift), sub(c, lift)};
            foil_plate(h, &f, 0, .53f, 0, 1, 0, top ? iron : dark);
            foil_plate(h, &f, .53f, .79f, 0, 1, 0, top ? white : iron);
            foil_plate(h, &f, .79f, .91f, 0, 1, 0, h->paint);
            foil_plate(h, &f, .91f, 1, 0, 1, 0, white);
            if (medium)
                foil_plate(h, &f, .58f, .76f, .31f, .74f, top ? .27f : -.27f, dark);
        } else {
            face(h, a, b, c, d, iron, 0);
            face(h, sub(a, up), sub(b, up), sub(c, up), sub(d, up), dark, 0);
        }
        face(h, a, b, sub(b, up), sub(a, up), dark, 0);
        face(h, c, d, sub(d, up), sub(c, up), white, 0);
        face(h, b, c, sub(c, up), sub(b, up), black, 0);
        face(h, b, v(b.x + 4 * s, b.y + 8, b.z - 7), v(b.x + 4 * s, b.y + 8, b.z - 1), c, h->paint, 0);
        if (m == 5 || m == 6) {
            float z = m == 5 ? -50 : 32, x = s * (m == 5 ? 32 : 43);
            face(h, v(9 * s, 2, 0), v(x, -4, z), v(x + 2 * s, -4, z - 6), v(8 * s, 0, -22), h->paint, 0);
            face(h, v(9 * s, 2, 0), v(x, -4, z), v(x, -4, z), v(x - 3 * s, 6, z - 9), iron, 0);
        }
        if (detailed) {
            Vec top = v(b.x + 4 * s, b.y + 8, b.z - 7);
            face(h, b, v(b.x - 2 * s, b.y, b.z), v(top.x - 1.5f * s, top.y, top.z), top, white, 0);
            Vec led = v(top.x, top.y, top.z + 1);
            face(h, led, sub(led, v(0, 0, -5)), sub(led, v(s, 2, -5)), sub(led, v(s, 2, 0)),
                 m == 3 ? 0xff4628fe : ice, 0);
        } else if (medium) {
            FoilPatch foil = {a, b, d, c};
            foil_plate(h, &foil, .38f, .79f, .1f, .96f, .12f, white);
            foil_plate(h, &foil, .82f, .9f, .08f, .98f, .15f, h->paint);
            foil_plate(h, &foil, .58f, .76f, .44f, .78f, .26f, dark);
            foil_plate(h, &foil, .95f, .98f, .32f, .64f, .19f, s < 0 ? 0xf43326fe : ice);
        }
        float x = h->engine_x * s;
        if (detailed)
            escort_engine(h, eye, x, engine_bow);
        else {
            strut(h, v(x, 0, -44), v(x, 0, -16), 5, 4, 6.7f, 5.8f, dark);
            strut(h, v(x, 0, -16), v(x, 0, engine_bow), 6.7f, 5.8f, 2, 2, white);
        }
        if (medium) {
            block(h, x, 0, -34, 6.2f, 5.1f, 2, h->paint);
            panel(h, x, 5.98f, -25, 2.8f, 8, black);
        }
        Vec jet = v(x, 0, -45 - 16 * power);
        Vec rim[] = {v(x - 3.7f, 0, -44.1f), v(x, 3, -44.1f), v(x + 3.7f, 0, -44.1f), v(x, -3, -44.1f)};
        for (int k = 0; k < 4; k++)
            face(h, rim[k], rim[(k + 1) % 4], jet, jet, m == 3 ? 0xff7048fe : 0x54c5fffe, 0);
    }
    if (detailed)
        escort_body(h, eye, w, roof, nose);
    else {
        strut(h, v(0, 0, -36), v(0, 0, -23), 6, 4, w, roof, dark);
        strut(h, v(0, 0, -23), v(0, 0, 24), w, roof, w, roof, iron);
        strut(h, v(0, 0, 24), v(0, 0, nose), w, roof, 1, 1, white);
    }
    float cab = h->unit ? .22f / h->unit : 1;
    strut(h, v(0, roof + 1, 13 - 8 * cab), v(0, roof, 13 + 10 * cab), 6 * cab, 3.5f * cab, 3 * cab,
          1.6f * cab, 0x32648aff);
    if (medium) {
        block(h, 0, roof, -17, 4, 1.9f, 10, dark);
        panel(h, 0, roof + 2, -23, .75f, 12, ice);
        if (!detailed)
            endcap(h, 0, 0, -36.1f, 3.5f, 2.8f, ice);
    }
    flush(h);
}
static void build_ship(bool yard, float x, float y, float span, float yaw, float pitch, float roll, int model,
                       float thrust, float time) {
    // IDs 7..11 are allied variants of the five flyable hulls.
    // Bit 4 forces the projected silhouette for crowded battle scenes.
    bool compact = (model & 16) != 0;
    bool full = model & 32, medium = model & 64;
    model &= 15;
    bool ally = model >= 7;
    if (ally)
        model = model >= 10 ? model - 5 : model - 7;
    Hull h;
    h.yard = yard;
    h.x = x;
    h.y = y;
    h.k = span / 112.f;
    h.cy = cosf(yaw);
    h.sy = sinf(yaw);
    h.cp = cosf(pitch);
    h.sp = sinf(pitch);
    h.cr = cosf(roll);
    h.sr = sinf(roll);
    h.n = 0;
    h.model = model;
    h.part = OUTER;
    h.unit = model == 3 || model == 4 ? 0 : hull_scale(model >= 5 ? model - 2 : model);
    h.engine_x = model == 2 || model == 6 ? 24 : model == 5 ? 15 : 19;
    if (h.unit) {
        // Allow a 6.6 x 3.31 m clear rectangle inside the bevelled section.
        h.beam = fmaxf(1, 4.05f / (11 * h.unit));
        h.roof = fmaxf(8, 2.8f / h.unit);
        h.engine_x = fmaxf(h.engine_x, 11 * h.beam + 7.4f);
    }
    h.detail = span > 350;
    h.cinematic = detailed == 2 && h.unit && span >= 220 && !ally;
    h.paint = model == 3 ? 0xff534aff : model == 4 ? 0x36cedfff : model == 2 ? 0xc75c33ff : 0xdf892fff;
    if (model == 5)
        h.paint = 0x9a80c2ff;
    if (model == 6)
        h.paint = 0xdbb352ff;
    if (ally)
        h.paint = (Color[]){0x6295acff, 0x5a9f99ff, 0x506f96ff, 0, 0, 0x7f799eff, 0x759a8aff}[model];
    if (compact || medium || (!full && span < 110)) {
        formation_mesh(&h, !compact && (medium || span >= 48), thrust);
        return;
    }
    float far = h.sy >= 0 ? -1 : 1;
    wing(&h, far);
    wing(&h, -far);
    engine(&h, far, thrust, time);
    center_body(&h, thrust, time);
    engine(&h, -far, thrust, time);
    if ((detailed || yard) && span >= 220)
        hull_detail(&h);
    if (h.cinematic)
        airframe(&h, SDL_clamp(thrust, 0.f, 1.f));
}

void ship(float x, float y, float span, float yaw, float pitch, float roll, int model, float thrust,
          float time) {
    build_ship(false, x, y, span, yaw, pitch, roll, model, thrust, time);
}
void yard_ship(const App *a, int model, float height, float z) {
    build_ship(true, z, height, 448, 0, .2f, 0, model >= 3 ? model + 2 : model, 0, a->time);
}
