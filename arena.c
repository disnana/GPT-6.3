// The suspended nave. All vertices are emitted in world space so that the
// stone, the inlaid floor and the moving shrine share the same light pass.
#include "game.h"

typedef Vector3 Point;

static const Color basalt = {29, 29, 47, 255}, corestone = {41, 44, 67, 255},
                   edge = {76, 82, 106, 255}, marble = {106, 113, 137, 255},
                   gold = {197, 139, 59, 255}, bronze = {105, 76, 50, 255},
                   brass = {155, 111, 64, 255}, amber = {255, 193, 91, 255};
static const float turn = 6.28318530718f;

static Point pt(float x, float y, float z) { return (Point){x, y, z}; }
static Point at(Point o, float r, float a, float h) {
  return pt(o.x + r * cosf(a), o.y + h, o.z + r * sinf(a));
}
static Color tint(Color c, float k) {
  return (Color){(unsigned char)fminf(255, c.r * k),
                 (unsigned char)fminf(255, c.g * k),
                 (unsigned char)fminf(255, c.b * k), 255};
}
static void point3(Point p) { rlVertex3f(p.x, p.y, p.z); }
static void surface(Point a, Point b, Point c, Color paint) {
  Point normal = Vector3Normalize(
      Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
  rlColor4ub(paint.r, paint.g, paint.b, 255);
  rlNormal3f(normal.x, normal.y, normal.z);
  point3(a);
  point3(b);
  point3(c);
}
static void face(Point a, Point b, Point c, Point d, Color paint) {
  surface(a, b, c, paint);
  point3(a);
  point3(c);
  point3(d);
}
static void slab(float x, float y, float z, float w, float h, float depth,
                 Color c) {
  w *= .5f;
  depth *= .5f;
  Point a = pt(x - w, y, z - depth), b = pt(x - w, y, z + depth),
        d = pt(x + w, y, z - depth), e = pt(x + w, y, z + depth);
  Point rise = pt(0, h, 0);
  Point f = Vector3Add(a, rise), g = Vector3Add(b, rise),
        i = Vector3Add(d, rise), j = Vector3Add(e, rise);
  face(f, g, j, i, c);
  face(b, e, j, g, tint(c, .83f));
  face(a, b, g, f, c);
  face(e, d, i, j, c);
  face(d, a, f, i, tint(c, .72f));
  face(d, e, b, a, basalt);
}
// A turned stone course, optionally truncated. The hidden bottom is left open.
static void course(Point base, float bottom, float top, float h, int n,
                   float phase, Color c) {
  Point apex = pt(base.x, base.y + h, base.z);
  for (int k = 0; k < n; k++) {
    float a = phase + turn * k / n, b = phase + turn * (k + 1) / n;
    Point q = at(base, bottom, a, 0), r = at(base, bottom, b, 0);
    Color side = tint(c, k % 2 ? .81f : 1.f);
    if (top == 0) {
      surface(q, apex, r, side);
    } else {
      Point u = at(apex, top, a, 0), v = at(apex, top, b, 0);
      face(q, u, v, r, side);
      surface(apex, v, u, c);
    }
  }
}
// Thin strips are laid into the paving rather than drawn with GL lines.
static void fillet(Point a, Point b, float width, Color c) {
  Point p =
      Vector3Scale(Vector3Normalize(pt(b.z - a.z, 0, a.x - b.x)), width * .5f);
  face(Vector3Subtract(a, p), Vector3Subtract(b, p), Vector3Add(b, p),
       Vector3Add(a, p), c);
}
static void band(Point o, float r, float w, int n, float sweep, float start,
                 Color c) {
  for (int k = 0; k < n; k++) {
    float a = start + sweep * k / n, b = start + sweep * (k + 1) / n;
    face(at(o, r, a, 0), at(o, r, b, 0), at(o, r + w, b, 0), at(o, r + w, a, 0),
         c);
  }
}
static void jewel(Point o, float angle, float length, float width, Color c) {
  Point a = at(o, length, angle, 0), b = at(o, width, angle + turn / 4, 0);
  Point d = at(o, length, angle + turn / 2, 0),
        e = at(o, width, angle - turn / 4, 0);
  face(a, e, d, b, c);
}
static void paving(void) {
  slab(0, -1.12f, 1, 28, 1, 22, basalt);
  const Color tiles[] = {{49, 54, 73, 255},
                         {52, 57, 77, 255},
                         {46, 52, 73, 255},
                         {52, 56, 74, 255}};
  for (int i = 0; i < 14; i++)
    for (int j = 0; j < 11; j++) {
      float x = -13 + 2 * i, z = -9 + 2 * j;
      int seed = (i * 7 + j * 41 + i * j * 3) % 31;
      Color c = tiles[seed % 4];
      if (j == 0 || j == 10 || i == 0 || i == 13)
        c = tint(c, .74f);
      // Separate cut bevels give the tile seams a highlight under grazing
      // light.
      Point a = pt(x - .979f, -.096f, z - .979f),
            b = pt(x - .979f, -.096f, z + .979f);
      Point d = pt(x + .979f, -.096f, z + .979f),
            e = pt(x + .979f, -.096f, z - .979f);
      Point f = pt(x - .939f, -.047f, z - .939f),
            g = pt(x - .939f, -.047f, z + .939f);
      Point h = pt(x + .939f, -.047f, z + .939f),
            k = pt(x + .939f, -.047f, z - .939f);
      face(f, g, h, k, c);
      face(a, b, g, f, tint(c, 1.19f));
      face(b, d, h, g, tint(c, 1.14f));
      face(d, e, k, h, c);
      face(e, a, f, k, c);
      if (seed % 6 == 1) {
        Point tip = pt(x + .31f, -.027f, z - .38f);
        fillet(pt(x - .93f, -.027f, z + .24f), tip, .024f, corestone);
        fillet(tip, pt(x + .47f, -.027f, z - .93f), .025f, corestone);
      }
    }
  for (int s = -1; s <= 1; s += 2) {
    for (int k = 0; k < 2; k++) {
      float u = (12.84f + .32f * k) * s, v = 1 + (9.81f + .32f * k) * s;
      fillet(pt(u, -.012f, -9.15f), pt(u, -.012f, 11.15f), .074f, brass);
      fillet(pt(-13.18f, -.012f, v), pt(13.18f, -.012f, v), .074f, brass);
    }
    for (int j = -4; j <= 4; j++) {
      jewel(pt(s * 13, -.012f, j * 2 + 1), 0, .123f, .29f, gold);
      jewel(pt(j * 2, -.012f, 1 + s * 10), 0, .29f, .123f, gold);
    }
    for (int i = -1; i <= 1; i += 2) {
      Point u = pt(11.2f * s, -.01f, 1 + 8.2f * i);
      jewel(u, 0, 1.53f, .19f, bronze);
      jewel(u, turn / 4, 1.53f, .19f, bronze);
      band(u, .67f, .08f, 16, turn, 0, brass);
    }
    // Parallel ribs of the processional path through the nave.
    for (int side = -1; side <= 1; side += 2) {
      float end = side == 1 ? 10 : -8;
      fillet(pt(s * 1.66f, -.014f, side * 5.28f), pt(s * 1.66f, -.014f, end),
             .051f, bronze);
    }
  }
  Point rose = pt(0, -.008f, 0);
  band(rose, 5.42f, .106f, 80, turn, 0, bronze);
  band(rose, 4.94f, .052f, 80, turn, 0, brass);
  band(rose, 1.45f, .068f, 40, turn, 0, bronze);
  for (int j = 0; j < 16; j++) {
    float a = j * turn / 16;
    Point tip = at(rose, j % 2 ? 3.51f : 4.74f, a, 0);
    for (int s = -1; s <= 1; s += 2)
      fillet(tip, at(rose, 1.53f, a + s * .193f, 0), .047f,
             (Color){86, 76, 73, 255});
    jewel(at(rose, 5.17f, a, 0), a, .18f, .23f, brass);
    for (int k = 1; k <= 3; k++) {
      float theta = a + .09817477f * k;
      fillet(at(rose, 5.06f, theta, 0),
             at(rose, k == 2 ? 5.36f : 5.24f, theta, 0), .045f, bronze);
    }
  }
}
// Lancet arch in the vertical plane of a ruined wall. Each half is a
// circular sweep with a separate intrados, crown and gilded moulding.
static void arch(float x, float y, float z, float half, float height, float w,
                 Color c) {
  float r = (half * half + height * height) / (2 * half),
        end = acosf(1 - half / r);
  int n = half > 4 ? 14 : 8;
  for (int s = -1; s <= 1; s += 2)
    for (int j = 0; j < n; j++) {
      float a = end * (s > 0 ? j : j + 1) / n,
            b = end * (s > 0 ? j + 1 : j) / n;
      Point o = pt(x + s * (half - r), y, z);
      Point a0 = pt(o.x + s * r * cosf(a), y + r * sinf(a), z),
            b0 = pt(o.x + s * r * cosf(b), y + r * sinf(b), z);
      Point a1 = pt(o.x + s * (r + w) * cosf(a), y + (r + w) * sinf(a), z);
      Point b1 = pt(o.x + s * (r + w) * cosf(b), y + (r + w) * sinf(b), z);
      face(a0, a1, b1, b0, j % 3 == 0 ? tint(c, .87f) : c);
      Point back = pt(0, 0, -w * 1.33f);
      face(a1, Vector3Add(a1, back), Vector3Add(b1, back), b1, marble);
      face(a0, b0, Vector3Add(b0, back), Vector3Add(a0, back), corestone);
    }
}
static void spire(float x, float z, float h, float r) {
  course(pt(x, -5, z), r * 1.07f, r * .81f, h + 5, 8, turn / 16, corestone);
  course(pt(x, h - .47f, z), r * .88f, r * 1.2f, .48f, 8, turn / 16, edge);
  course(pt(x, h, z), r * 1.18f, r * 1.16f, .13f, 8, turn / 16, brass);
  course(pt(x, h + .13f, z), r * .92f, 0, r * 4.6f, 8, turn / 16, basalt);
  for (int s = -1; s <= 1; s += 2) {
    float u = x + s * r * .71f;
    slab(u, h - 5.8f, z + .48f * r, .26f * r, 6, .57f * r, edge);
    course(pt(u, h + .19f, z + .48f * r), r * .25f, 0, r * 2, 5, 0, marble);
  }
  slab(x, h - 4.4f, z + r * .83f, r * .133f, 3.17f, .11f, bronze);
}
static void cathedral(void) {
  for (int s = -1; s <= 1; s += 2) {
    for (int j = 0; j < 5; j++) {
      float x = s * (8 + j * 7.8f), h = 7.3f + (j % 3) * 2.1f;
      spire(x, -19.3f, h, 1.28f);
      if (j == 4)
        continue;
      float mid = x + s * 3.9f;
      arch(mid, 4, -18.6f, 3.54f, 5.98f, .64f, edge);
      arch(mid, 4, -18.48f, 3.44f, 5.84f, .105f, brass);
      for (int v = -1; v <= 1; v += 2)
        arch(mid + v * 1.65f, 3.1f, -18.86f, 1.51f, 3.05f, .24f, edge);
      slab(mid, -6, -19.19f, .37f, 9.23f, .47f, edge);
      slab(mid, -1, -19.19f, 7.8f, .58f, 1, corestone);
    }
    for (int j = 0; j < 6; j++) {
      float x = s * (21 + 3.23f * j), z = 6 - 4.97f * j;
      spire(x, z, 1.9f + (j * 7 % 5) * 2.35f, .9f + (j % 2) * .44f);
    }
    for (int j = 0; j < 4; j++) {
      float z = -8.5f + j * 5.75f, h = 1.18f + (3 - j) * .34f;
      float x = s * 14.34f;
      slab(x, -3, z, 1.55f, 3.43f, 1.55f, corestone);
      course(pt(x, .43f, z), 1, .65f, .38f, 8, turn / 16, edge);
      course(pt(x, .81f, z), .62f, .49f, h * .5f, 8, turn / 16, basalt);
      course(pt(x, .81f + h * .5f, z), .51f, .92f, .35f, 8, turn / 16, gold);
      course(pt(x, 1.16f + h * .5f, z), .95f, .86f, .23f, 8, turn / 16,
             corestone);
    }
    for (int j = 0; j < 6; j++) {
      float x = s * (1.3f + 2.41f * j);
      course(pt(x, -3.1f, 11.74f), .32f, .83f, 2.64f, 6, 0, corestone);
      course(pt(x, -.46f, 11.74f), .84f, .89f, .11f, 6, 0, brass);
      course(pt(x, -5.4f, 11.74f), .012f, .31f, 2.31f, 6, 0, edge);
    }
  }
  arch(0, 5, -18.73f, 7.35f, 10.7f, .93f, edge);
  arch(0, 5, -18.51f, 7.12f, 10.42f, .17f, gold);
  slab(0, -.55f, 11.98f, 28, .12f, .15f, gold);
}
static void brazier(float x, float y, float z, float t, Color glow) {
  for (int i = 0; i < 5; i++) {
    float a = turn * i / 5 + .6f * sinf(t);
    float r = i == 0 ? 0 : .34f;
    Point base = pt(x + r * cosf(a), y, z + r * sinf(a));
    float h = (i == 0 ? 1.36f : .68f) + .18f * sinf(t * 6 + i * 3) +
              .12f * cosf(t * 11 - i);
    Point apex = pt(base.x + .17f * sinf(t * 5 + i), y + h,
                    base.z + .1f * cosf(t * 3 + i));
    for (int j = 0; j < 5; j++) {
      Point b = at(base, .29f, j * turn / 5, 0),
            c = at(base, .29f, (j + 1) * turn / 5, 0);
      surface(b, apex, c, j % 2 ? glow : tint(glow, .76f));
    }
  }
  for (int i = 0; i < 7; i++) {
    float p = fmodf(t * .59f + i * .414f, 1);
    Point a = pt(x + .44f * cosf(t + i), y + .4f + p * 1.8f,
                 z + .32f * sinf(t * 2 + i));
    float w = .045f * (1 - p);
    surface(pt(a.x - w, a.y, a.z), pt(a.x + w, a.y, a.z),
            pt(a.x, a.y + .15f, a.z), amber);
  }
}
// Brass armillary. The rectangular section is aligned with the orbit plane,
// so each independent moving hoop has both an edge highlight and real depth.
static Point orbit_pt(Point c, float theta, float tilt, float spin, float r,
                      float h) {
  float x = cosf(theta) * r, z = sinf(theta) * r;
  float depth = z * cosf(tilt) - h * sinf(tilt);
  return pt(c.x + x * cosf(spin) - depth * sinf(spin),
            c.y + z * sinf(tilt) + h * cosf(tilt),
            c.z + x * sinf(spin) + depth * cosf(spin));
}
static void hoop(Point c, float tilt, float spin, float radius) {
  Point last[4];
  for (int i = 0; i <= 48; i++) {
    Point section[4];
    for (int j = 0; j < 4; j++) {
      section[j] = orbit_pt(c, i * turn / 48, tilt, spin,
                            radius + (j < 2 ? .037f : -.037f),
                            j == 0 || j == 3 ? -.028f : .028f);
    }
    if (i)
      for (int j = 0; j < 4; j++)
        face(last[j], last[(j + 1) % 4], section[(j + 1) % 4], section[j],
             j == 1 ? amber : gold);
    for (int j = 0; j < 4; j++)
      last[j] = section[j];
  }
}
static void shrine(float t, float hp, float hit) {
  const Color bright =
      hp < .3f ? (Color){255, 82, 57, 255} : (Color){75, 253, 255, 255};
  const Color dark =
      hp < .3f ? (Color){174, 26, 48, 255} : (Color){24, 112, 181, 255};
  Point base = pt(0, -.003f, 8);
  band(base, 2.12f, .074f, 56, turn, 0, brass);
  for (int j = 0; j < 8; j++) {
    float a = j * turn / 8;
    jewel(at(base, 2.12f, a, .016f), a, .26f, .104f, gold);
    band(base, 1.73f, .061f, 6, turn * .103f, a + .07f,
         j + .5f <= hp * 8 ? bright : bronze);
  }
  course(base, 1.46f, 1.32f, .18f, 8, turn / 16, edge);
  course(pt(0, .18f, 8), 1.29f, 1.27f, .067f, 8, turn / 16, gold);
  course(pt(0, .247f, 8), 1.18f, .87f, .32f, 8, turn / 16, corestone);
  course(pt(0, .567f, 8), .86f, .93f, .08f, 8, turn / 16, gold);
  course(pt(0, .647f, 8), .75f, .74f, .045f, 8, turn / 16, bright);
  for (int j = 0; j < 4; j++) {
    Point sp = at(base, 1.22f, j * turn / 4 + turn / 8, .11f);
    course(sp, .24f, .13f, .69f, 5, 0, basalt);
    sp.y += .69f;
    course(sp, .162f, 0, .48f, 5, 0, gold);
  }
  Point c = pt(0, 2.04f + .105f * sinf(2 * t) - hit * .21f, 8);
  hoop(c, .62f, .74f * t, 1.09f);
  hoop(c, -.81f, -.41f * t, 1.21f);
  Point top = pt(0, c.y + 1.34f, 8), foot = pt(0, c.y - 1.06f, 8);
  for (int i = 0; i < 7; i++) {
    float a = .54f * t + i * turn / 7, b = a + turn / 7;
    Point q = at(c, .64f, a, .28f), r = at(c, .64f, b, .28f);
    Point v = at(c, .42f, a + .31f, -.48f), w = at(c, .42f, b + .31f, -.48f);
    Color light = hit > .5f ? (Color){255, 255, 255, 255} : bright;
    surface(q, top, r, i % 3 ? light : tint(light, .81f));
    surface(v, q, r, i % 2 ? light : dark);
    surface(v, r, w, i % 2 ? dark : tint(light, .78f));
    surface(v, w, foot, i % 3 ? dark : bright);
  }
}
void draw_arena(float t, int stage, float core_hp, float core_hit) {
  rlSetTexture(0);
  rlBegin(RL_TRIANGLES);
  paving();
  cathedral();
  Color flame[] = {
      {255, 119, 37, 255}, {255, 59, 109, 255}, {154, 109, 255, 255}};
  for (int s = -1; s <= 1; s += 2)
    for (int j = 0; j < 4; j++)
      brazier(s * 14.34f, 1.39f + (.59f + (3 - j) * .17f), -8.5f + j * 5.75f,
              t + j * .65f + s * .5f + 2,
              flame[(stage > 0 ? stage - 1 : 0) % 3]);
  shrine(t, core_hp, core_hit);
  rlEnd();
}
