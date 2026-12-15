#include "game.h"

// The bone frame is in the plane of the breastplate. +Z is the front of
// the mask. All details share one opaque triangle stream and the world shader.
typedef struct {
  Color iron, shade, steel, rim, gilt, light, fire, white;
  float t, cast, fall, rage;
  int form;
} GodMetal;

static Vector3 gd_v(float x, float y, float z) { return (Vector3){x, y, z}; }
static Vector3 gd_add(Vector3 a, Vector3 b) { return Vector3Add(a, b); }
static Vector3 gd_sub(Vector3 a, Vector3 b) { return Vector3Subtract(a, b); }
static Vector3 gd_mad(Vector3 a, Vector3 b, float k) {
  return gd_add(a, Vector3Scale(b, k));
}
static Vector3 gd_lerp(Vector3 a, Vector3 b, float f) {
  return gd_mad(a, gd_sub(b, a), f);
}
static Color gd_mix(Color a, Color b, float k) {
  return (Color){(unsigned char)(a.r + (b.r - a.r) * k),
                 (unsigned char)(a.g + (b.g - a.g) * k),
                 (unsigned char)(a.b + (b.b - a.b) * k), 255};
}
static void gd_tri(Vector3 a, Vector3 b, Vector3 c, Vector3 inside, Color ink) {
  Vector3 n = Vector3CrossProduct(gd_sub(b, a), gd_sub(c, a));
  // Mirrored blades need mirrored winding, even when a wing folds back.
  if (Vector3DotProduct(n, gd_sub(a, inside)) < 0) {
    Vector3 v = b;
    b = c;
    c = v;
    n = Vector3Scale(n, -1);
  }
  float l = Vector3LengthSqr(n);
  if (l < 1.e-14f)
    return;
  n = Vector3Scale(n, 1.f / sqrtf(l));
  rlColor4ub(ink.r, ink.g, ink.b, 255);
  rlNormal3f(n.x, n.y, n.z);
  rlVertex3f(a.x, a.y, a.z);
  rlVertex3f(b.x, b.y, b.z);
  rlVertex3f(c.x, c.y, c.z);
}

// Closed kite with two asymmetric ridges. Split position determines the
// widest point; keeping it near the root makes a long, lancet-like feather.
static void gd_blade(Vector3 a, Vector3 b, float split, float w, float h,
                     Color left, Color right, Color back) {
  Vector3 m = gd_lerp(a, b, split), d = gd_sub(b, a);
  Vector3 cross = Vector3Normalize(gd_v(-d.y, d.x, 0));
  Vector3 l = gd_mad(m, cross, w), r = gd_mad(m, cross, -w);
  Vector3 f = gd_add(m, gd_v(0, 0, h)), q = gd_add(m, gd_v(0, 0, -h * .66f));
  gd_tri(a, l, f, m, left);
  gd_tri(l, b, f, m, left);
  gd_tri(a, r, f, m, right);
  gd_tri(r, b, f, m, right);
  gd_tri(a, l, q, m, back);
  gd_tri(l, b, q, m, back);
  gd_tri(a, r, q, m, back);
  gd_tri(r, b, q, m, back);
}
static void gd_stone(Vector3 p, float w, float h, float depth, Color a,
                     Color b) {
  gd_blade(gd_add(p, gd_v(0, h, 0)), gd_add(p, gd_v(0, -h, 0)), .5f, w, depth,
           a, b, b);
}

// Low-sided tapered shafts. End caps are hidden in the next joint.
static void gd_rod(Vector3 a, Vector3 b, float r0, float r1, Color c) {
  Vector3 axis = Vector3Normalize(gd_sub(b, a));
  Vector3 u = Vector3Normalize(Vector3CrossProduct(
      axis, fabsf(axis.z) < .95f ? gd_v(0, 0, 1) : gd_v(0, 1, 0)));
  Vector3 v = Vector3CrossProduct(axis, u), p = gd_mad(a, u, r0),
          q = gd_mad(b, u, r1);
  Vector3 mid = gd_lerp(a, b, .5f);
  for (int i = 0; i < 6; i++) {
    u = gd_mad(Vector3Scale(u, .5f), v, .8660254f);
    v = Vector3CrossProduct(axis, u);
    Vector3 x = gd_mad(a, u, r0), y = gd_mad(b, u, r1);
    gd_tri(p, q, x, mid, c);
    gd_tri(x, q, y, mid, c);
    p = x;
    q = y;
  }
}
static Vector3 gd_polar(Vector3 p, float a, float r) {
  return gd_add(p, gd_v(cosf(a) * r, sinf(a) * r, 0));
}
static void gd_ring(Vector3 centre, float r, float width, float offset,
                    int count, int spacing, Color ink, Color side) {
  const float da = 2 * PI / count;
  for (int i = 0; i < count; i++) {
    if (spacing && i % spacing == 0)
      continue;
    float a = offset + i * da, b = a + da;
    Vector3 p = gd_polar(centre, a, r), q = gd_polar(centre, b, r);
    Vector3 t = gd_add(p, gd_v(0, 0, width)), u = gd_add(q, gd_v(0, 0, width));
    Vector3 m = gd_lerp(p, q, .5f);
    for (int sign = -1; sign <= 1; sign += 2) {
      Vector3 l = gd_polar(centre, a, r + sign * width),
              k = gd_polar(centre, b, r + sign * width);
      Color tint = sign > 0 ? ink : side;
      gd_tri(l, k, t, m, tint);
      gd_tri(t, k, u, m, tint);
      // The cross section continues behind the ridge.
      Vector3 v = gd_add(p, gd_v(0, 0, -width)),
              w = gd_add(q, gd_v(0, 0, -width));
      gd_tri(l, k, v, m, side);
      gd_tri(v, k, w, m, side);
    }
  }
}

static void gd_nimbus(const GodMetal *g) {
  Vector3 c = gd_v(0, 1.28f, -1.43f);
  float r = 2.47f + .19f * g->cast + .13f * g->form + 1.6f * g->fall;
  float a = g->t * (.15f + .12f * g->rage);
  gd_ring(c, r, .085f, a, 60, 5, g->gilt, g->rim);
  gd_ring(c, r - .18f, .028f, -a, 48, 0, g->fire, g->light);
  gd_ring(c, r + .19f, .024f, -a * .8f, 72, 6, g->light, g->gilt);
  int rays = 12 + 6 * g->form;
  for (int i = 0; i < rays; i++) {
    float angle = a + 2 * PI * i / rays;
    Vector3 p = gd_polar(c, angle, r - .22f);
    Vector3 q = gd_polar(c, angle, r + (i % 3 ? .38f : .72f) + g->cast * .35f);
    gd_blade(p, q, .34f, i % 3 ? .08f : .15f, .11f, g->gilt, g->light, g->rim);
    gd_stone(gd_add(gd_polar(c, angle, r), gd_v(0, 0, .115f)), .065f, .089f,
             .04f, g->white, g->fire);
  }
}

// The cinder king's crown opens over a furnace. Its chains go taut while
// casting; on death the last links shear off and take their pendants down.
static void gd_furnace(const GodMetal *g) {
  Color hot = gd_mix((Color){255, 83, 18, 255}, g->white, .36f * g->cast);
  for (int i = -3; i <= 3; i++) {
    float x = .36f * i, k = fabsf(x), flicker = sinf(g->t * 7 + i * 1.7f);
    Vector3 root = gd_v(x, 3.08f - .24f * k, .19f);
    Vector3 tip =
        gd_v(1.21f * x + .043f * flicker,
             4.48f - .59f * k + .27f * (i % 2 != 0) + .23f * g->cast, .43f);
    tip.y -= g->fall * (1.8f + .3f * i);
    gd_blade(root, tip, .26f, .29f, .26f, g->shade, g->steel, g->iron);
    Vector3 mouth = gd_add(gd_lerp(root, tip, .26f), gd_v(0, 0, .28f));
    Vector3 flame =
        gd_add(tip, gd_v(.07f * flicker, .17f * flicker + .22f * g->rage, .1f));
    gd_blade(mouth, flame, .31f, .127f, .08f, hot, g->fire, g->rim);
    float drift = fmodf(.7f * g->t + .39f * i + 2, 1.f);
    gd_stone(gd_add(tip, gd_v(.15f * flicker, .48f * drift, .11f)), .047f,
             .115f * (1 - drift), .05f, hot, g->fire);
  }
  for (int s = -1; s <= 1; s += 2) {
    Vector3 p = gd_v(s * 1.93f, 3.13f, .28f);
    float swing = .18f * sinf(g->t * 2.3f + s) * (.6f + g->rage);
    for (int j = 0; j < 10; j++) {
      float f = j / 9.f, angle = .48f + .78f * f + swing + .39f * g->cast;
      Vector3 d = gd_v(s * sinf(angle), -cosf(angle), .1f);
      Vector3 cross = gd_v(s * cosf(angle), sinf(angle), 0);
      if (j == 5)
        p.y -= 2.4f * g->fall;
      Vector3 mid = gd_mad(p, d, .145f), q = gd_mad(p, d, .29f);
      for (int side = -1; side <= 1; side += 2) {
        Vector3 edge = gd_mad(mid, cross, side * (j % 2 ? .048f : .128f));
        edge.z += side * (j % 2 ? .12f : .02f);
        Color c = j % 2 ? g->rim : g->gilt;
        gd_rod(gd_mad(p, d, -.055f), edge, .041f, .036f, c);
        gd_rod(edge, gd_mad(q, d, .055f), .036f, .041f, c);
      }
      p = q;
    }
    Vector3 weight = gd_add(p, gd_v(s * swing, -.48f, 0));
    gd_stone(weight, .28f, .53f, .21f, g->rim, g->gilt);
    gd_stone(gd_add(weight, gd_v(0, 0, .15f)), .18f, .39f, .12f, hot, g->fire);
  }
}

// The lids close in a travelling wave, then all pupils focus inward on
// a cast. Each socket moves with its host feather rather than the camera.
static void gd_watcher(const GodMetal *g, Vector3 p, int i, int s) {
  float phase = g->t * 2.45f + i * .76f + s * .48f;
  float blink = powf(fmaxf(cosf(phase), 0), 28.f);
  float open = (.78f + .22f * g->rage) * (1 - blink) * (1 - g->cast) + g->cast;
  open *= 1 - g->fall;
  float w = i == 2 ? .64f : .49f, h = .405f * w * open;
  p.z += .37f;
  Color abyss = {5, 9, 23, 255};
  gd_stone(p, w * 1.22f, w * .81f, .2f, g->gilt, g->iron);
  p.z += .105f;
  gd_stone(p, w * 1.13f, w * .71f, .18f, abyss, g->shade);
  p.z += .18f;
  for (int sign = -1; sign <= 1; sign += 2) {
    Vector3 ridge = gd_add(p, gd_v(0, sign * (.043f + 1.36f * h), .03f));
    for (int side = -1; side <= 1; side += 2)
      gd_rod(ridge, gd_add(p, gd_v(side * w * 1.13f, 0, -.07f)), .039f, .014f,
             g->light);
  }
  if (open < .04f)
    return;
  gd_stone(p, w, h * 1.27f, .076f, g->fire, g->white);
  float look = .21f * w * ((1 - g->cast) * sinf(phase * .51f) - s * g->cast);
  Vector3 iris = gd_add(p, gd_v(look, 0, .081f));
  gd_stone(iris, w * .246f, h * 1.13f, .05f, g->steel, g->shade);
  gd_stone(gd_add(iris, gd_v(0, 0, .044f)), w * .139f, h, .04f, abyss, abyss);
  gd_stone(gd_add(iris, gd_v(.06f, .5f * h, .074f)), .029f, .041f, .02f,
           g->white, g->white);
}

// The star eater's lower wings unravel into four prehensile coils.
// Integrate the tangent to keep each segment's length constant as it lashes.
static void gd_coils(const GodMetal *g) {
  for (int s = -1; s <= 1; s += 2)
    for (int row = 0; row < 2; row++) {
      Vector3 p = gd_v(s * 1.24f, -.49f - .9f * row, -.05f);
      float pulse = g->t * 2.7f + row * 1.72f + s * .74f;
      for (int i = 0; i < 16; i++) {
        float f = i / 16.f;
        float a = -.58f + .62f * sinf(5 * f + pulse) + 5.65f * f * f * f +
                  .85f * g->cast - 1.12f * g->fall;
        if (row)
          a = -.96f + .48f * sinf(5 * f + pulse) + 4.86f * f * f -
              .75f * g->cast;
        Vector3 d = gd_v(s * cosf(a), sinf(a),
                         .24f * cosf(pulse + 4 * f) + .24f * g->cast);
        Vector3 q = gd_mad(p, d, row ? .247f : .314f);
        float r = .277f - .232f * f;
        gd_rod(gd_mad(p, d, -.04f), q, r, r - .0145f,
               i % 3 ? g->steel : g->iron);
        Vector3 bar = gd_add(p, gd_v(0, 0, r * .95f));
        gd_rod(bar, gd_add(q, gd_v(0, 0, r - .02f)), r * .16f, r * .13f,
               g->fire);
        if (i % 2 == 0) {
          Vector3 barb =
              gd_add(p, gd_v(s * sinf(a) * r * 1.7f, -cosf(a) * r * 1.7f, r));
          gd_blade(p, barb, .38f, r * .49f, r * .55f, g->gilt, g->rim,
                   g->shade);
        }
        p = q;
      }
      float radius = .23f + .08f * g->rage + .12f * g->cast;
      gd_ring(p, radius, .029f, pulse, 20, 5, g->light, g->fire);
      for (int j = 0; j < 4; j++) {
        float a = pulse * .36f + j * PI / 2;
        gd_blade(p, gd_polar(p, a, radius * 1.43f), .22f, .073f, .08f, g->white,
                 g->fire, g->gilt);
      }
    }
}

// The stained glass vanes pivot at the scapulae. Each vane has a separate
// cutting edge, luminous inlay and shorter overlapping cover feather.
static void gd_wing(const GodMetal *g, int sign) {
  float s = (float)sign, t = g->t,
        open = .07f * sinf(t * 1.55f) + g->cast * .21f;
  int n = 6 + g->form;
  Vector3 root = gd_v(s * 1.02f, .56f, -.45f);
  for (int i = 0; i < n; i++) {
    float f = (float)i / (n - 1), lift = 1 - f;
    float roll = open + .05f * sinf(t * 1.84f + .54f * i);
    float reach = 3.5f + 1.72f * sinf(PI * (f * .74f + .21f)) + .34f * (i % 2);
    float y = 3.94f - 5.88f * f + .28f * (i % 2);
    if (g->form == 1) {
      y += .67f * cosf(PI * f);
      reach -= .97f * lift;
    }
    if (g->form == 2) {
      y -= 1.32f * f;
      reach += .24f;
    }
    float x = reach * cosf(roll) - y * sinf(roll);
    float h = reach * sinf(roll) + y * cosf(roll);
    Vector3 drift = gd_v(s * (2.8f + f) * g->fall, (2 - 5 * f) * g->fall,
                         g->fall * (i % 3 - 1));
    Vector3 a = gd_add(root, drift);
    Vector3 b = gd_add(
        gd_v(s * x, h, -.97f - .8f * f + .51f * sinf(t + i * .46f)), drift);
    Vector3 spine = gd_lerp(a, b, .4f);
    float w = .38f + .12f * lift;
    gd_blade(a, b, .40f, w, .205f, g->steel, g->iron, g->shade);
    Vector3 normal =
        Vector3Normalize(gd_v(-s * (b.y - a.y), s * (b.x - a.x), 0));
    Vector3 edge = gd_mad(spine, normal, w);
    gd_rod(a, edge, .062f, .049f, g->rim);
    gd_rod(edge, b, .049f, .004f, g->gilt);
    Vector3 jewel = gd_add(spine, gd_v(0, 0, .22f));
    gd_blade(jewel, gd_add(gd_lerp(a, b, .93f), gd_v(0, 0, .046f)), .16f, .073f,
             .026f, i % 2 ? g->fire : g->light, g->fire, g->rim);
    Vector3 cap = gd_add(gd_lerp(a, b, .60f), gd_v(0, -.25f, .37f));
    gd_blade(gd_add(a, gd_v(0, 0, .31f)), cap, .42f, .32f, .19f, g->iron,
             g->steel, g->shade);
    gd_stone(gd_add(cap, gd_v(0, 0, .03f)), .083f, .20f, .07f, g->gilt,
             g->light);
    if (g->form == 1 && i % 2 == 0)
      gd_watcher(g, gd_lerp(a, b, i == 2 ? .63f : .73f), i, sign);
  }
}

static void gd_joint(const GodMetal *g, Vector3 p, float r) {
  gd_stone(p, r, r * 1.16f, r, g->steel, g->iron);
  Vector3 m = gd_add(p, gd_v(0, 0, r * .84f));
  gd_stone(m, r * .68f, r * .72f, r * .34f, g->gilt, g->rim);
  gd_stone(gd_add(m, gd_v(0, 0, .29f * r)), r * .37f, r * .49f, r * .24f,
           g->white, g->fire);
}

static void gd_arm(const GodMetal *g, int sign, int pair) {
  float s = (float)sign, t = g->t, raise = g->cast, low = (float)pair;
  float sweep = sinf(t * 1.53f + pair * 1.7f + s * .42f);
  float spread = 1 + .37f * g->fall;
  Vector3 shoulder =
      gd_v(s * (1.28f - .39f * low) * spread, .82f - 1.23f * low, .04f);
  Vector3 elbow =
      gd_v(s * (2.37f + .23f * sweep - .31f * low) * spread,
           -.52f - 1.05f * low + .58f * raise + .28f * sweep - g->fall,
           .44f + .25f * low);
  Vector3 wrist =
      gd_v(s * (3.35f - 1.03f * low - .70f * raise + .23f * sweep) * spread,
           -.98f - 1.14f * low + .21f * sweep + raise * (2.04f - low * .54f) -
               1.7f * g->fall,
           1.46f + .44f * low + raise * 1.05f);
  gd_rod(shoulder, elbow, .30f, .18f, g->shade);
  gd_joint(g, shoulder, pair ? .44f : .64f);
  gd_blade(shoulder, gd_add(shoulder, gd_v(s * .99f, .90f, .05f)), .29f, .40f,
           .3f, g->rim, g->gilt, g->iron);
  gd_joint(g, elbow, .32f);
  gd_rod(elbow, wrist, .235f, .16f, g->rim);
  Vector3 plate = gd_add(elbow, gd_v(-s * .25f, .2f, .14f));
  gd_blade(plate, wrist, .47f, .36f, .32f, g->steel, g->iron, g->shade);
  gd_rod(gd_add(gd_lerp(plate, wrist, .32f), gd_v(0, 0, .30f)),
         gd_add(gd_lerp(plate, wrist, .82f), gd_v(0, 0, .14f)), .048f, .025f,
         g->fire);
  gd_joint(g, wrist, .32f);
  // Opposing thumb, three long articulated fingers. The grasp closes
  // as the telegraphed cast reaches its apex.
  for (int i = 0; i < 4; i++) {
    float j = (i - 1.5f) * .22f, curl = .17f + .28f * raise;
    float d = i == 0 ? .45f : i == 2 ? .82f : .67f;
    Vector3 base = gd_add(wrist, gd_v(s * j * .75f, -.07f, .1f));
    Vector3 knuckle =
        gd_add(wrist, gd_v(s * j * 1.44f, -d * .42f, .32f + .12f * raise));
    Vector3 tip = gd_add(wrist, gd_v(s * j * (1.3f - 1.4f * raise),
                                     -d * (1 - .38f * raise), .39f + curl));
    gd_rod(base, knuckle, .087f, .069f, g->steel);
    gd_rod(knuckle, tip, .079f, .01f, g->light);
  }
}

static void gd_horn(const GodMetal *g, int sign) {
  // Crescents, branching antlers, and an inward-curving broken crown.
  static const Vector3 path[3][6] = {{{.61f, 2.1f, .50f},
                                      {1.1f, 2.14f, .35f},
                                      {1.67f, 2.51f, .19f},
                                      {1.93f, 3.13f, .21f},
                                      {1.78f, 3.68f, .48f},
                                      {1.46f, 4.11f, .83f}},
                                     {{.54f, 2.1f, .52f},
                                      {1.18f, 2.53f, .31f},
                                      {1.73f, 2.69f, .39f},
                                      {2.37f, 3.11f, .28f},
                                      {2.76f, 3.69f, .33f},
                                      {3.50f, 3.95f, .42f}},
                                     {{.58f, 2.1f, .52f},
                                      {.97f, 2.52f, .46f},
                                      {1.26f, 3.23f, .18f},
                                      {1.20f, 3.88f, .23f},
                                      {.89f, 4.28f, .51f},
                                      {.23f, 4.54f, .76f}}};
  const float radii[] = {.31f, .38f, .28f, .21f, .12f, 0};
  float s = (float)sign;
  for (int i = 0; i < 5; i++) {
    Vector3 a = path[g->form][i], b = path[g->form][i + 1];
    a.x *= s;
    b.x *= s;
    gd_rod(a, b, radii[i], radii[i + 1], i > 2 ? g->light : g->gilt);
    if (i > 0)
      gd_rod(gd_lerp(a, b, -.1f), gd_lerp(a, b, .18f), radii[i] * 1.14f,
             radii[i] * 1.03f, i % 2 ? g->iron : g->rim);
    if (g->form == 1 && i && i < 5) {
      Vector3 tooth = gd_add(a, gd_v(-s * .17f, .6f + .22f * (i % 3), .13f));
      gd_blade(a, tooth, .3f, .15f, .15f, g->light, g->gilt, g->rim);
    }
  }
}

static void gd_face(const GodMetal *g) {
  gd_stone(gd_v(0, 1.88f, .30f), 1.04f, 1.28f, .94f, g->iron, g->shade);
  for (int sign = -1; sign <= 1; sign += 2) {
    float s = (float)sign;
    gd_horn(g, sign);
    // Deep sockets under a raised triangular brow, with a split jaw.
    gd_blade(gd_v(.015f * s, 1.70f, 1.28f), gd_v(s * 1.09f, 2.88f, .49f), .56f,
             .40f, .26f, g->steel, g->iron, g->shade);
    gd_blade(gd_v(s * .11f, 1.65f, 1.27f), gd_v(s * .91f, 2.03f, .96f), .42f,
             .107f, .08f, g->white, g->fire, g->fire);
    gd_rod(gd_v(s * .04f, 1.83f, 1.34f), gd_v(s * 1.23f, 2.3f, .96f), .05f,
           .014f, g->light);
    gd_blade(gd_v(s * .83f, 1.92f, .85f), gd_v(s * .22f, 1.03f, 1.19f), .30f,
             .25f, .19f, g->rim, g->gilt, g->iron);
    gd_blade(gd_v(s * .78f, 1.74f, .91f),
             gd_v(s * .39f, .78f - g->cast * .12f, 1.03f), .23f, .16f, .14f,
             g->steel, g->iron, g->shade);
    gd_blade(gd_v(s * .6f, 2.5f, .83f), gd_v(s * .80f, 3.56f, .54f), .21f, .16f,
             .13f, g->gilt, g->light, g->rim);
  }
  gd_blade(gd_v(0, 1.13f, 1.26f), gd_v(0, 3.89f, .72f), .54f, .39f, .35f,
           g->light, g->gilt, g->rim);
  gd_stone(gd_v(0, 2.53f, 1.38f), .21f, .43f, .14f, g->shade, g->iron);
  gd_stone(gd_v(0, 2.53f, 1.51f), .104f, .27f, .06f, g->white, g->fire);
}

static void gd_body(const GodMetal *g) {
  gd_stone(gd_v(0, -.30f, -.27f), 1.54f, 2.20f, .86f, g->iron, g->shade);
  for (int i = -3; i <= 3; i++) {
    float j = i / 3.f, h = fabsf(j);
    float wave = sinf(g->t * 1.74f + j * 2.5f);
    Vector3 start = gd_v(.47f * j, -.71f, -.12f);
    Vector3 tip =
        gd_v(j * (1.9f + g->fall) + .21f * wave,
             -3.93f + 1.38f * h + .19f * wave - g->fall, -.41f + .52f * wave);
    gd_blade(start, tip, .42f, .36f, .31f, g->iron, g->steel, g->shade);
    gd_blade(gd_add(gd_lerp(start, tip, .45f), gd_v(0, 0, .37f)), tip, .55f,
             .095f, .115f, g->gilt, g->rim, g->shade);
  }
  for (int sign = -1; sign <= 1; sign += 2) {
    float s = (float)sign;
    for (int i = 0; i < 4; i++) {
      float f = i / 3.f;
      Vector3 start = gd_v(s * (1.37f - .34f * f), .89f - 1.36f * f, -.06f);
      Vector3 arch = gd_v(s * (1.07f - .38f * f), .32f - 1.64f * f, .83f);
      Vector3 end =
          gd_v(s * (.69f - .60f * f + .31f * g->cast + .48f * g->fall),
               .02f - 1.48f * f - .18f * g->cast, 1.10f);
      gd_rod(start, arch, .214f, .162f, g->steel);
      gd_rod(arch, end, .182f, .018f, i % 2 ? g->gilt : g->light);
      gd_stone(arch, .18f, .205f, .16f, g->gilt, g->rim);
    }
  }
  // A suspended faceted orrery, brightening from the inside out.
  float r = .49f + .034f * sinf(g->t * (4 + 4 * g->rage)) + .19f * g->cast;
  Vector3 centre = gd_v(0, -.19f, 1.10f);
  gd_ring(centre, r + .17f, .047f, g->t * .7f, 30, 5, g->gilt, g->light);
  gd_stone(centre, r, 1.31f * r, r, g->fire, g->fire);
  gd_stone(gd_add(centre, gd_v(0, 0, r * .61f)), r * .64f, r * .93f, r * .77f,
           g->white, gd_mix(g->fire, g->white, .38f));
  for (int i = 0; i < 6; i++) {
    float angle = i * PI / 3 - g->t * 1.13f;
    gd_stone(gd_polar(centre, angle, r + .19f), .058f, .105f, .065f, g->white,
             g->fire);
  }
}

void draw_god(Vector3 pos, int stage, float t, float hp, float hit,
              float attack, float death) {
  static const Color primary[] = {
      {255, 27, 87, 255}, {39, 238, 253, 255}, {255, 87, 11, 255}};
  static const Color armor[] = {
      {79, 63, 122, 255}, {31, 109, 132, 255}, {132, 54, 76, 255}};
  GodMetal g = {0};
  g.t = t;
  g.form = stage > 0 ? (stage - 1) % 3 : 0;
  g.cast = Clamp(attack, 0, 1);
  g.fall = Clamp(death, 0, 1);
  g.rage = 1 - Clamp(hp, 0, 1);
  float flash = Clamp(hit * .73f + g.fall * g.fall, 0, 1);
  g.white = (Color){255, 250, 225, 255};
  g.fire = gd_mix(primary[g.form], g.white, .48f * flash);
  g.shade = gd_mix((Color){14, 12, 33, 255}, g.fire, .44f * flash);
  g.iron = gd_mix((Color){38, 31, 66, 255}, g.white, .58f * flash);
  g.steel = gd_mix(armor[g.form], g.white, flash);
  g.rim = gd_mix((Color){130, 68, 45, 255}, g.white, flash);
  g.gilt = gd_mix((Color){234, 151, 61, 255}, g.white, flash);
  g.light = gd_mix((Color){255, 220, 144, 255}, g.white, flash);
  float lift = 4.38f + .18f * sinf(t * 1.88f) + .25f * g.cast;
  rlPushMatrix();
  rlTranslatef(pos.x + hit * .064f * sinf(72 * t),
               pos.y + lift - 4.5f * g.fall * g.fall, pos.z - .20f * hit);
  rlRotatef(-17 + 5 * g.cast - 21 * g.fall, 1, 0, 0);
  rlRotatef(2.0f * sinf(.9f * t) + 15 * g.fall, 0, 0, 1);
  float scale = 1 - g.fall * g.fall * .95f;
  rlScalef(scale, scale, scale);
  rlBegin(RL_TRIANGLES);
  gd_nimbus(&g);
  for (int sign = -1; sign <= 1; sign += 2)
    gd_wing(&g, sign);
  if (g.form == 2)
    gd_coils(&g);
  gd_body(&g);
  for (int sign = -1; sign <= 1; sign += 2) {
    gd_arm(&g, sign, 0);
    gd_arm(&g, sign, 1);
  }
  rlEnd();
  rlPushMatrix();
  rlTranslatef(0, .09f * sinf(t * 2.7f) + .32f * g.fall, .05f * g.cast);
  rlRotatef(4 * sinf(t * 1.19f), 0, 1, 0);
  rlBegin(RL_TRIANGLES);
  if (g.form == 0)
    gd_furnace(&g);
  gd_face(&g);
  rlEnd();
  rlPopMatrix();
  rlPopMatrix();
}
