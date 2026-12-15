#include "game.h"

// Draw after the opaque world. Particles are evaluated from an effect's age
// so pausing, variable render rates and simultaneous bursts need no heap state.
static int fx_batch;
static const Vector3 eye = {0, .586f, .81f}, up = {0, .81f, -.586f};
static const Color sun = {255, 153, 33, 255}, frost = {49, 193, 255, 255};
static const Color holy = {255, 237, 155, 255}, pearl = {212, 255, 255, 255};
static const Color red = {255, 29, 23, 255}, rose = {255, 64, 132, 255};
static const Color violet = {163, 89, 255, 255}, aqua = {21, 240, 222, 255};

void effects_begin(void) {
  if (fx_batch++)
    return;
  rlDrawRenderBatchActive();
  BeginBlendMode(BLEND_ADDITIVE);
  rlDisableDepthMask();
  rlDisableBackfaceCulling();
  rlSetTexture(0);
  rlBegin(RL_TRIANGLES);
  rlNormal3f(0, 1, 0);
  rlTexCoord2f(.5f, .5f);
}
void effects_end(void) {
  if (!fx_batch || --fx_batch)
    return;
  rlEnd();
  rlDrawRenderBatchActive();
  rlEnableBackfaceCulling();
  rlEnableDepthMask();
  EndBlendMode();
}

static float sat(float v) { return fminf(1, fmaxf(0, v)); }
static float ease(float u) { return u * (2 - u); }
static Vector3 add(Vector3 a, Vector3 b, float k) {
  return Vector3Add(a, Vector3Scale(b, k));
}
static Vector3 lift(Vector3 p, float h) {
  p.y += h;
  return p;
}
static Vector3 radial(Vector3 p, float a, float r) {
  p.x += sinf(a) * r;
  p.z += cosf(a) * r;
  return p;
}
static void pt(Vector3 p, Color c, float opacity) {
  rlColor4ub(c.r, c.g, c.b, (unsigned char)(255 * sat(opacity)));
  rlVertex3f(p.x, p.y, p.z);
}
static void band(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col, float k,
                 float l) {
  pt(a, col, k);
  pt(b, col, k);
  pt(c, col, l);
  pt(a, col, k);
  pt(c, col, l);
  pt(d, col, l);
}
// Camera-facing filament with a soft halo. Transparent edges taper to zero.
static void ray(Vector3 a, Vector3 b, float w, Color c, float k) {
  Vector3 n = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), eye));
  Vector3 x = add(a, n, w), y = add(b, n, w), u = add(a, n, -w),
          v = add(b, n, -w);
  band(x, y, v, u, c, k, k);
  band(x, y, add(b, n, 4 * w), add(a, n, 4 * w), c, .32f * k, 0);
  band(u, v, add(b, n, -4 * w), add(a, n, -4 * w), c, .32f * k, 0);
}
static void glow(Vector3 p, float r, Color c, float k) {
  Vector3 a = {p.x + r, p.y, p.z};
  for (int i = 1; i <= 12; i++) {
    float theta = i * (PI / 6);
    Vector3 b = add(p, up, r * sinf(theta));
    b.x += r * cosf(theta);
    pt(p, c, k);
    pt(a, c, 0);
    pt(b, c, 0);
    a = b;
  }
}
static void glint(Vector3 p, float r, Color c, float k) {
  glow(p, r, c, k * .58f);
  for (int i = 0; i < 4; i++) {
    float a = i * PI * .5f;
    Vector3 q = add(p, up, r * cosf(a) * .9f);
    q.x += r * sinf(a) * 1.3f;
    Vector3 n = add((Vector3){0}, up, r * sinf(a) * .09f);
    n.x = r * cosf(a) * .09f;
    pt(add(p, n, -1), c, k);
    pt(add(p, n, 1), c, k);
    pt(q, c, 0);
  }
}
// Rings have a fine hard edge and a wider, inward feathered edge.
static void arc(Vector3 p, float r, float w, Color c, float k, float start,
                float span) {
  int count = 8 + (int)(fabsf(span) * 9);
  float inner = fmaxf(0, r - w), tail = fmaxf(0, r - 5 * w);
  Vector3 o = radial(p, start, r), m = radial(p, start, inner),
          i = radial(p, start, tail);
  for (int j = 1; j <= count; j++) {
    float a = start + span * j / count;
    Vector3 no = radial(p, a, r), nm = radial(p, a, inner),
            ni = radial(p, a, tail);
    band(o, no, nm, m, c, k, k);
    band(m, nm, ni, i, c, .53f * k, 0);
    o = no;
    m = nm;
    i = ni;
  }
}
static void crest(Vector3 p, float r, float phase, Color c, float k, int n) {
  for (int i = 0; i < n; i++) {
    float a = i * 2 * PI / n + phase;
    Vector3 q = radial(p, a, r * .84f), b = radial(p, a, r * .67f);
    Vector3 l = radial(p, a - .067f, r * .94f),
            h = radial(p, a + .067f, r * .94f);
    pt(l, c, k);
    pt(q, c, k * .16f);
    pt(b, c, k);
    pt(h, c, k);
    pt(q, c, k * .16f);
    pt(b, c, k);
  }
}
static void sparks(Vector3 p, float r, float u, Color c, int count) {
  // Fibonacci directions with differing launch velocities and lifetimes.
  for (int i = 0; i < count; i++) {
    float seed = (float)((i * 47 + 11) % 61) / 61, a = i * 2.3999632f;
    float v = sat(u * (1 + .7f * seed));
    if (v >= 1)
      continue;
    float h = r * (.33f + 1.54f * seed);
    Vector3 b = radial(p, a, r * ease(v) * (1 - .65f * seed));
    b.y += h * v * (1.5f - v);
    Vector3 l = add(
        b, Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, p), eye)),
        .04f * r * (1 - v));
    Vector3 m = Vector3Lerp(b, p, .025f + .48f * (1 - v));
    pt(l, c, 1 - v);
    pt(Vector3Lerp(l, b, 2), c, 1 - v);
    pt(m, c, 0);
  }
}
static void sweep(Vector3 p, float yaw, float r, float u, Color col) {
  float start = yaw - 1.6f + 1.05f * u, span = 1.45f + 1.15f * ease(u),
        k = 1 - u * u;
  Vector3 prev = {0}, inner = {0}, outer = {0};
  float last = 0;
  for (int i = 0; i <= 32; i++) {
    float f = i / 32.f, a = start + span * f, taper = sinf(PI * f);
    Vector3 base = lift(p, .9f + (f - .5f) * 1.3f + u * .2f);
    Vector3 q = radial(base, a, r), b = radial(base, a, r * (1 - .36f * taper)),
            d = radial(base, a, r + .092f * taper);
    if (i) {
      band(prev, q, b, inner, col, k * .85f, 0);
      band(prev, q, d, outer, pearl, k, k);
      if (i == 28)
        glint(q, .72f, col, k);
    }
    prev = q;
    inner = b;
    outer = d;
    last = a;
  }
  arc(p, r * .83f, .036f, col, .55f * k, start, last - start);
}
static void bolt(Vector3 a, Vector3 b, float u, float t) {
  Vector3 p = a;
  float tick = floorf(t * 28), k = 1 - u * u;
  for (int i = 1; i <= 9; i++) {
    float f = i / 9.f;
    Vector3 v = Vector3Lerp(a, b, f);
    float d = sinf(PI * f);
    v.x += .42f * sinf(33 * i + tick) * d;
    v.y += .45f * cosf(14 * i + tick * 4) * d;
    ray(p, v, .078f, violet, .82f * k);
    ray(p, v, .024f, pearl, k);
    if (i == 3 || i == 6)
      ray(v, radial(lift(v, -.52f), tick + i, 1), .023f, violet, .76f * k);
    p = v;
  }
  glint(b, .88f, violet, k);
}
static void pillar(Vector3 p, float h, float r, float u, Color col, float k) {
  Vector3 top = lift(p, h), side = {r, 0, 0};
  band(add(p, side, -1), add(top, side, -.24f), add(top, side, .24f),
       add(p, side, 1), col, k, k);
  for (int j = -1; j <= 1; j += 2)
    band(p, top, add(top, side, j * 2.6f), add(p, side, j * 5), col, .6f * k,
         0);
  for (int i = 0; i < 12; i++) {
    float f = fmodf(i * .618f + u * 1.7f, 1);
    Vector3 a = radial(p, i * 2.4f + u, r * (2 + i % 4));
    ray(lift(a, h * f), lift(a, h * (f + .12f)), .03f, col, k * sinf(PI * f));
  }
}

// The two edges cross the same point in front of the hero at opposite slopes.
static void scissors(Vector3 origin, float yaw, float r, float u) {
  for (int side = -1; side <= 1; side += 2) {
    float v = sat((u - (side > 0 ? .13f : 0)) / .87f);
    if (v <= 0 && side > 0)
      continue;
    Vector3 edge = {0}, inner = {0}, lip = {0};
    float intensity = 1 - v * v;
    for (int i = 0; i <= 28; i++) {
      float f = i / 28.f, h = sinf(PI * f);
      float a = yaw + side * ((f - .5f) * 2.55f + .7f * (v - .5f));
      Vector3 o = lift(origin, .24f + 1.7f * f);
      Vector3 e = radial(o, a, r * (.81f + .19f * ease(v)));
      Vector3 l = radial(e, a, .082f * h);
      Vector3 b = radial(e, a, -.41f * r * h);
      if (i) {
        band(edge, e, b, inner, side > 0 ? red : rose, intensity, 0);
        band(edge, e, l, lip, holy, intensity, intensity);
      }
      edge = e;
      inner = b;
      lip = l;
    }
  }
  sparks(radial(lift(origin, .86f), yaw, r * .78f), .72f * r, u, sun, 16);
}

static void lance(Vector3 a, Vector3 b, float u) {
  Vector3 dir = Vector3Normalize(Vector3Subtract(b, a));
  Vector3 side = {dir.z, 0, -dir.x};
  Vector3 head = Vector3Lerp(a, b, ease(sat(u * 2.2f)));
  Vector3 tail = Vector3Lerp(a, head, u * u * u);
  float k = 1 - u * u;
  ray(tail, head, .15f, violet, k * .67f);
  ray(tail, head, .042f, pearl, k);
  for (int j = 0; j < 2; j++) {
    Vector3 prev = tail;
    for (int i = 1; i <= 26; i++) {
      float f = i / 26.f, a0 = PI * (4 * f + j) - 8 * u;
      float w = .31f * sinf(f * PI);
      Vector3 q = add(Vector3Lerp(tail, head, f), side, w * cosf(a0));
      q.y += w * sinf(a0);
      ray(prev, q, .024f, j ? rose : violet, k);
      prev = q;
    }
  }
  glint(head, .92f * k, violet, k);
  sparks(b, 1.12f, sat((u - .45f) * 1.82f), violet, 12);
}

// Keep the edge of the ground tint exactly on the simulation's collision ring.
static void pool(Vector3 p, float r, Color c, float center, float edge) {
  Vector3 prev = radial(p, 0, r);
  for (int i = 1; i <= 48; i++) {
    Vector3 q = radial(p, i * PI / 24, r);
    pt(p, c, center);
    pt(prev, c, edge);
    pt(q, c, edge);
    prev = q;
  }
}

static void vortex(Vector3 p, float r, float u) {
  float k = 1 - u * u;
  float reach = r * (.42f + .58f * ease(sat(u * 3)));
  for (int j = 0; j < 5; j++) {
    Vector3 edge = {0}, tail = {0};
    for (int i = 0; i <= 30; i++) {
      float f = i / 30.f, angle = j * 2 * PI / 5 + u * 9 - f * 4.6f;
      float width = sinf(f * PI);
      float radius = reach * (1 - .88f * f);
      Vector3 a = radial(lift(p, f * f * r * .93f), angle, radius);
      Vector3 b = lift(radial(a, angle, -.21f * width * r), width * .18f * r);
      if (i) {
        band(edge, a, b, tail, red, k * width * .86f, 0);
        ray(edge, a, .045f * width, sun, k);
      }
      edge = a;
      tail = b;
    }
  }
  arc(p, reach, .12f, red, k, 0, 2 * PI);
  pillar(p, r * 1.4f, .26f * k, u, sun, k * .76f);
  sparks(p, r, u, sun, 44);
}

static void starfall(Vector3 p, float r, float u) {
  float k = 1 - u * u;
  arc(p, r, .086f, violet, k, 0, 2 * PI);
  crest(p, r, u, pearl, k, 12);
  // Crescent suspended in the camera plane. Both lips converge at the tips.
  Vector3 moon = lift(p, r * .69f), prev = {0}, inner = {0};
  for (int i = 0; i <= 40; i++) {
    float a = (i / 40.f - .5f) * 4.46f;
    Vector3 q = add(moon, up, r * .21f * sinf(a));
    q.x -= r * .21f * cosf(a);
    Vector3 b = q;
    b.x += .12f * r * sinf(PI * i / 40);
    if (i)
      band(prev, q, b, inner, pearl, k, k * .23f);
    prev = q;
    inner = b;
  }
  glow(moon, .54f * r, violet, .33f * k);
  for (int i = 0; i < 15; i++) {
    float v = sat((u - .032f * i) * 2.04f);
    if (v <= 0 || v >= 1)
      continue;
    Vector3 hit = radial(p, i * 2.39996f, r * .91f * sqrtf(i / 15.f));
    Vector3 start = lift(hit, 8);
    start.x -= 3.8f;
    Vector3 head = Vector3Lerp(start, hit, sat(v * 1.72f));
    Vector3 tail = Vector3Lerp(start, hit, sat(v * 1.72f - .52f));
    float alpha = sinf(PI * v);
    ray(tail, head, .08f, violet, alpha);
    ray(tail, head, .021f, pearl, alpha);
    glint(head, .84f, pearl, alpha);
    if (v > .58f)
      arc(hit, r * .17f * (v - .58f) / .42f, .055f, violet, alpha, 0, 2 * PI);
  }
}

static void omen(Vector3 p, float r, float u) {
  Color ink = {99, 6, 25, 255}, iris = {255, 50, 32, 255};
  pool(p, r, ink, .12f, .36f + .28f * u);
  arc(p, r, .095f, iris, 1, 0, 2 * PI);
  float hand = PI - 2 * PI * u;
  arc(p, r * .91f, .064f, holy, 1, PI, hand - PI);
  glint(radial(p, hand, r * .88f), .29f, holy, 1);
  arc(p, r * .91f * u, .064f, sun, .95f, 0, 2 * PI);
  crest(p, r, u * .47f, iris, .75f, 12);
  // The lids open as the delay expires. An unlit slit separates the iris
  // halves.
  for (int j = -1; j <= 1; j += 2) {
    Vector3 prev = p;
    prev.x -= r * .66f;
    for (int i = 1; i <= 20; i++) {
      float f = i / 20.f;
      Vector3 a = p;
      a.x += (2 * f - 1) * .66f * r;
      a.z += j * sinf(f * PI) * r * (.12f + .28f * u);
      ray(prev, a, .033f, iris, 1);
      prev = a;
    }
    arc(p, r * (.095f + .18f * u), .066f, sun, 1, j * PI / 2 - 1.21f, 2.42f);
  }
}

static void hellfire(Vector3 p, float r, float u, float t) {
  pool(p, r, red, .17f, .32f);
  arc(p, r, .09f, red, 1, 0, 2 * PI);
  arc(p, r * .93f, .044f, sun, .91f, 0, 2 * PI * (1 - u));
  for (int i = 0; i < 32; i++) {
    float angle = i * 2.39996f;
    float v = fmodf(t * (1.1f + .21f * sinf(i)) + i * .61f, 1);
    Vector3 root = radial(p, angle, .88f * r * sqrtf(i / 32.f));
    float w = .082f * r * (1 - v), alpha = sinf(v * PI);
    Vector3 tip = lift(root, .25f + 1.12f * v);
    tip.x += .26f * sinf(angle + t * 4);
    pt(radial(root, PI / 2, w), red, alpha);
    pt(radial(root, -PI / 2, w), red, alpha);
    pt(tip, sun, .35f * alpha);
    glow(lift(root, v * .44f), .38f, sun, .4f * alpha);
  }
}

static void sanctuary(Vector3 p, float r, float u, float t) {
  pool(p, r, aqua, .025f, .17f);
  arc(p, r, .085f, aqua, 1, 0, 2 * PI);
  arc(p, r * .93f, .046f, pearl, .85f, 0, 2 * PI * (1 - u));
  // Meridians and a travelling latitude give the canopy a readable volume.
  for (int i = 0; i < 10; i++) {
    float a = i * PI / 5 + .24f * t;
    Vector3 prev = radial(p, a, r);
    for (int j = 1; j <= 14; j++) {
      float v = j * PI / 28;
      Vector3 q = radial(lift(p, r * sinf(v)), a, r * cosf(v));
      ray(prev, q, .022f, aqua, .27f * cosf(v));
      prev = q;
    }
    float f = fmodf(.61f * t + i * .618f, 1);
    Vector3 q = radial(lift(p, r * f * .79f), a, r * .78f * (1 - .58f * f));
    Vector3 x = {.15f, 0, 0};
    ray(add(q, x, -1), add(q, x, 1), .033f, aqua, sinf(PI * f));
    ray(add(q, up, -.15f), add(q, up, .15f), .033f, aqua, sinf(PI * f));
  }
  float angle = fmodf(t * .64f, 1) * PI / 2;
  arc(lift(p, r * sinf(angle)), r * cosf(angle), .04f, aqua, .43f * cosf(angle),
      0, 2 * PI);
}

// The guard is solid obsidian, so temporarily leave the additive pass. Keep
// depth testing enabled and depth writes disabled, as for all other effects.
static void sword_pass(int solid) {
  rlEnd();
  rlDrawRenderBatchActive();
  if (solid)
    EndBlendMode();
  else
    BeginBlendMode(BLEND_ADDITIVE);
  rlBegin(RL_TRIANGLES);
}

typedef struct {
  Vector3 tip, across, axis;
} SwordPose;

static Vector3 blade_pt(SwordPose pose, float x, float y) {
  return add(add(pose.tip, pose.across, x), pose.axis, y);
}

// A split ridge keeps the polished edge distinct from the dark spine.
static void facet(Vector3 a, Vector3 b, Vector3 span, Color bright, Color dark,
                  float k) {
  Vector3 m = Vector3Lerp(a, b, .39f);
  pt(a, bright, k);
  pt(add(m, span, 1), bright, k);
  pt(b, bright, k);
  pt(a, dark, k);
  pt(add(m, span, -1), dark, k);
  pt(b, dark, k);
}

static void celestial_blade(Vector3 base, float size, float angle, float open,
                            float k) {
  if (k <= 0)
    return;
  Color black = {12, 14, 35, 255}, slate = {59, 61, 96, 255};
  Color gold = {248, 162, 37, 255}, bronze = {142, 69, 20, 255};
  Vector3 lateral = {size * cosf(angle), size * sinf(angle), 0};
  Vector3 axis = {-size * sinf(angle), size * cosf(angle), size * .15f};
  SwordPose pose = {base, lateral, axis};
  Vector3 root = blade_pt(pose, 0, 5.45f), pommel = blade_pt(pose, 0, 7.54f);
  sword_pass(1);
  // Tapered fuller, mirrored bevels, and a notched shoulder below each quillon.
  const float levels[] = {0, 1.18f, 4.24f, 4.77f, 4.99f, 5.45f};
  const float widths[] = {0, .43f, .49f, .73f, .54f, .53f};
  for (int s = -1; s <= 1; s += 2) {
    for (int j = 0; j < 5; j++) {
      float h = levels[j], y = levels[j + 1];
      float x = s * widths[j], z = s * widths[j + 1];
      Vector3 outer = blade_pt(pose, x, h), next = blade_pt(pose, z, y);
      Vector3 ridge = blade_pt(pose, x * .65f, h);
      Vector3 top = blade_pt(pose, z * .65f, y);
      band(outer, next, top, ridge, s > 0 ? gold : holy, k, k);
      band(ridge, top, blade_pt(pose, 0, y), blade_pt(pose, 0, h),
           s > 0 ? bronze : gold, k, k);
    }
    // Each wing opens from a pivot and carries a pair of hinged talons.
    Vector3 elbow =
        blade_pt(pose, s * (1.1f + .34f * open), 5.1f + .57f * open);
    Vector3 tip =
        blade_pt(pose, s * (1.68f + .81f * open), 4.2f + 1.67f * open);
    for (int j = 0; j < 2; j++) {
      Vector3 a = j ? elbow : root, b = j ? tip : elbow;
      float w = j ? .33f : .53f;
      facet(a, b, Vector3Scale(axis, w), holy, gold, k);
      facet(a, b, Vector3Scale(axis, w * .73f), slate, black, k);
      Vector3 spur = add(b, axis, .72f + .32f * open);
      facet(a, spur, Vector3Scale(lateral, s * .21f), gold, black, k);
      facet(add(a, axis, -.24f), add(b, axis, -.63f), Vector3Scale(axis, .14f),
            bronze, holy, k);
    }
    facet(add(elbow, axis, -.33f), add(elbow, axis, .33f),
          Vector3Scale(lateral, .19f), gold, holy, k);
  }
  band(add(root, lateral, -.16f), add(pommel, lateral, -.12f),
       add(pommel, lateral, .12f), add(root, lateral, .16f), black, k, k);
  for (int i = 0; i < 6; i++)
    facet(blade_pt(pose, -.2f, 6.18f + i * .17f),
          blade_pt(pose, .2f, 6.11f + i * .17f), Vector3Scale(axis, .062f),
          holy, gold, k);
  facet(blade_pt(pose, 0, 7.06f), blade_pt(pose, 0, 7.96f),
        Vector3Scale(lateral, .36f), holy, gold, k);
  facet(blade_pt(pose, 0, 4.48f), blade_pt(pose, 0, 6.41f),
        Vector3Scale(lateral, .69f), gold, holy, k);
  facet(blade_pt(pose, 0, 4.65f), blade_pt(pose, 0, 6.27f),
        Vector3Scale(lateral, .53f), slate, black, k);
  facet(blade_pt(pose, 0, 4.91f), blade_pt(pose, 0, 6.03f),
        Vector3Scale(lateral, .29f), frost, pearl, k);
  Vector3 start = blade_pt(pose, 0, .34f), end = blade_pt(pose, 0, 4.96f);
  band(blade_pt(pose, -.035f, .34f), blade_pt(pose, -.22f, 4.96f),
       blade_pt(pose, .22f, 4.96f), blade_pt(pose, .035f, .34f), black, k, k);
  sword_pass(0);
  ray(start, end, size * .135f, frost, k);
  ray(start, end, size * .056f, pearl, k);
  glint(root, size * .84f, frost, k);
  glint(pommel, size * .56f, holy, k);
}

static void fracture(Vector3 p, float r, float v) {
  float k = 1 - v * v, reach = r * ease(sat(v * 3.6f));
  // Bosses stand at the rear lip of the platform. Keep each ray on the floor.
  for (int i = 0; i < 13; i++) {
    float a = i * 2 * PI / 13 + .08f * sinf(i * 28.f);
    Vector3 prev = p;
    for (int j = 1; j <= 7; j++) {
      float f = j / 7.f;
      Vector3 q = radial(p, a + .14f * sinf(i * 43 + j * 5),
                         reach * f * (.84f + .16f * cosf(i * 51)));
      if (q.z < -9.96f || q.z > 11.96f || fabsf(q.x) > 13.96f)
        break;
      ray(prev, q, .073f * (1.15f - f), sun, k);
      if (j == 3 || j == 5) {
        Vector3 fork = radial(q, a + (j == 3 ? .7f : -.72f), reach * .19f);
        if (fork.z > -9.96f && fork.z < 11.96f && fabsf(fork.x) < 13.96f)
          ray(q, fork, .021f, holy, k);
      }
      prev = q;
    }
  }
}

static void godslayer_burst(Vector3 p, float r, float v) {
  float fade = 1 - sat((v - .14f) * 5);
  Vector3 point = add(p, eye, 2.9f);
  celestial_blade(point, 1.35f, 0, 1, fade);
  float k = 1 - v;
  fracture(p, Clamp(r, 4.8f, 7.4f), v);
  Vector3 heart = lift(point, 2.8f);
  glint(point, 3.7f * k * k, holy, k);
  sparks(heart, 5.1f, v, sun, 40);
  // Scattering blade fragments and a pair of fan-shaped golden wings.
  for (int s = -1; s <= 1; s += 2) {
    for (int i = 0; i < 10; i++) {
      float f = i / 9.f, unfold = ease(sat(v * 3.7f - f * .44f));
      Vector3 dir = {s * (.88f + .12f * sinf(f * PI)), .69f - f, 0};
      Vector3 root = add(heart, dir, unfold * (.65f + v * 3));
      Vector3 tip = add(heart, dir, unfold * (7.34f - 3.2f * f));
      float opacity = k * unfold;
      facet(root, tip, Vector3Scale(up, .34f * k), holy, sun, opacity);
      if (i % 3 == 0)
        glint(tip, .42f, holy, opacity);
      float a = 2.4f * i + s;
      Vector3 shard = lift(point, i * .74f + 4 * v - 9 * v * v);
      shard.x += s * v * (3 + i % 4);
      shard.z += sinf(a) * v * 2.6f;
      Vector3 d = {cosf(a + 6 * v), sinf(a + 6 * v), 0};
      facet(shard, add(shard, d, k * .98f), Vector3Scale(up, k * .18f),
            i % 3 ? holy : pearl, i % 3 ? sun : frost, k * (1 - fade));
    }
  }
}

static void godslayer_loot(Vector3 p, float u) {
  float k = sat(u * 7) * sat((1 - u) * 5);
  float rise = ease(sat(u * 3));
  Vector3 tip = lift(p, .53f + 1.17f * rise + .13f * sinf(u * 13));
  arc(p, 1.88f * rise, .061f, holy, k, 0, 2 * PI);
  crest(p, 1.88f, u, sun, k, 8);
  glow(lift(tip, 1.6f), 2.14f, sun, .24f * k);
  celestial_blade(tip, .51f * (.66f + .34f * rise), .18f * sinf(6 * u), rise,
                  k);
  for (int i = 0; i < 41; i++) {
    float f = fmodf(u * 1.48f + i * .618f, 1), a = i * 2.39996f;
    Vector3 b = radial(lift(p, 6 * (1 - f)), a + u, .62f + .27f * (i % 7));
    float alpha = k * sinf(PI * f);
    ray(b, lift(b, .16f + .08f * (i % 3)), .027f, sun, alpha);
    if (i % 4 == 0)
      glint(b, .26f, holy, alpha);
  }
}

// Counterlight follows the dodge origin, then cuts across the boss silhouette.
// Lift the impact towards the camera so the blade clears the boss's armour.
static void counterlight(Vector3 from, Vector3 to, float r, float u) {
  Vector3 start = lift(from, 1.12f), impact = add(lift(to, 3.6f), eye, 2.3f);
  float flash = sat(1 - 3 * u);
  glint(start, r * .84f, holy, flash);
  if (u < .5f) {
    float head = sat(u * 4), tail = sat(u * 3 - .5f);
    Vector3 tip = Vector3Lerp(start, impact, head);
    Vector3 base = Vector3Lerp(start, impact, tail);
    ray(base, tip, .092f, aqua, 1 - tail);
    ray(base, tip, .028f, holy, 1 - tail);
    glint(tip, .85f, aqua, 1 - tail);
  }
  if (u < .2f)
    return;
  float v = (u - .2f) * 1.25f;
  for (int i = 0; i < 2; i++) {
    float age = sat((v - .14f * i) / (1 - .14f * i));
    if (age <= 0)
      continue;
    Vector3 dir = Vector3Scale(up, .6f);
    dir.x = i ? -.8f : .8f;
    Color col = i ? sun : aqua;
    float reach = r * (1.18f + .44f * age);
    float k = 1 - age;
    Vector3 base = add(impact, dir, -reach);
    Vector3 tip = add(impact, dir, reach * (2 * ease(sat(age * 4)) - 1));
    ray(base, tip, .14f * k, col, k);
    ray(base, tip, .035f * k, holy, k);
    glint(tip, .83f * k, col, k);
  }
  glint(impact, r * .8f, holy, sat(1 - 2 * v));
  sparks(impact, r * 1.4f, v, aqua, 15);
}
// Suspended behind the caster, leaving the arena floor for strike telegraphs.
static Vector3 dial(Vector3 p, float x, float y) {
  p.x += x;
  return add(p, up, y);
}
static void mirror_crown(Vector3 origin, Vector3 target, int kind, float u) {
  Vector3 c = add(lift(origin, 3.3f), eye, -1.6f);
  float k = sat(u * 9) * sat((1 - u) * 8);
  float bloom = .45f + .55f * ease(sat(u * 4)) + .1f * sat((u - .83f) * 6);
  if (kind == 25) {
    // Counter-rotating dial, hour cuts and floating slivers of mirror.
    float r = 4.25f * bloom;
    for (int i = 0; i < 60; i++) {
      float a = PI * i / 30 + u, x = cosf(a), y = sinf(a);
      Vector3 p = dial(c, r * x, r * y);
      Vector3 q = dial(c, r * cosf(a + PI / 30), r * sinf(a + PI / 30));
      band(p, q, Vector3Lerp(q, c, .27f), Vector3Lerp(p, c, .27f), violet,
           .56f * k, 0);
      ray(p, q, .044f, violet, k);
      ray(Vector3Lerp(p, c, .03f), Vector3Lerp(p, c, i % 5 ? .072f : .18f),
          i % 5 ? .015f : .043f, holy, k);
      if (i % 5)
        continue;
      float angle = a - 2.8f * u, h = r + .68f + .24f * sinf(i + 14 * u);
      Vector3 b = dial(c, h * cosf(angle), h * sinf(angle));
      Vector3 axis = dial((Vector3){0}, cosf(angle + .44f), sinf(angle + .44f));
      Vector3 span =
          Vector3Scale(Vector3CrossProduct(axis, eye), .29f * cosf(i + 8 * u));
      facet(add(b, axis, -.47f), add(b, axis, .92f), span, pearl, violet, k);
      glint(b, .58f, rose, k);
    }
    for (int i = 0; i < 2; i++) {
      float a = u * PI * (i ? 2 : -4);
      ray(c, dial(c, r * sinf(a), r * cosf(a)), .07f, holy, k);
    }
  } else if (kind == 26) {
    // Slit pupils follow the horizontal bearing of the marked position.
    float gaze = Clamp((target.x - origin.x) * .035f, -.21f, .21f);
    Vector3 prev = c;
    for (int i = -4; i <= 4; i++) {
      float a = i * .385f, x = 7.9f * bloom * sinf(a);
      Vector3 b = dial(c, x, 4.3f * bloom * cosf(a) - .45f);
      if (i != -4)
        ray(prev, b, .066f, red, .7f * k);
      prev = b;
      float open = ease(sat(u * 6 - .17f * fabsf((float)i))) * sat((1 - u) * 6);
      glow(b, 1.92f, red, .85f * k);
      for (int s = -1; s <= 1; s += 2) {
        Vector3 last = dial(b, -1.05f, 0);
        for (int j = 1; j <= 8; j++) {
          float f = j * .125f;
          Vector3 edge =
              dial(b, 2.1f * f - 1.05f, s * open * .51f * sinf(PI * f));
          ray(last, edge, .036f, s < 0 ? red : sun, k);
          last = edge;
        }
      }
      Vector3 pupil = dial(b, gaze, 0);
      facet(add(pupil, up, -.46f * open), add(pupil, up, .46f * open),
            (Vector3){.16f, 0, 0}, holy, sun, k);
      glint(pupil, .85f * open, sun, k);
    }
  } else {
    Vector3 prev = c;
    for (int i = -5; i <= 5; i++) {
      float a = i * .298f, x = sinf(a), y = cosf(a);
      Vector3 axis = dial((Vector3){0}, x, y);
      Vector3 side = dial((Vector3){0}, y, -x);
      float h = 3.3f * bloom + .23f * sinf(13 * u + i);
      Vector3 base = dial(c, x * h * 1.28f, y * h - .7f);
      Vector3 tip = add(base, axis, (i % 2 ? 3.25f : 2.3f) * bloom);
      facet(base, tip, Vector3Scale(side, .25f), pearl, frost, k);
      ray(base, tip, .029f, aqua, k);
      ray(add(base, side, -.52f), add(base, side, .52f), .05f, pearl, k);
      ray(base, add(base, axis, -.65f), .06f, frost, k);
      glint(tip, .86f, pearl, k);
      if (i != -5) {
        Vector3 m = Vector3Lerp(prev, base, .5f);
        m = add(m, axis, .38f * sinf(i * 14 + floorf(u * 37)));
        ray(prev, m, .042f, frost, k);
        ray(m, base, .042f, aqua, k);
      }
      prev = base;
    }
  }
}
// The outside edge marks the exact trigger radius. The inner band winds
// clockwise, leaving the centre free for the interaction symbol.
static void mirror_hazard(int kind, Vector3 p, Vector3 end, float r, float u,
                          int armed) {
  const Color mint = {41, 255, 128, 255};
  Color c = kind == 28   ? sun
            : kind == 29 ? violet
            : kind == 30 ? mint
            : kind == 31 ? (armed ? red : holy)
            : kind == 32 ? rose
                         : red;
  float a = PI + 2 * PI * u;
  float w = fminf(.085f, r * .085f);
  pool(p, r, c, .06f, .18f + .16f * u);
  arc(p, r, w, c, 1, 0, 2 * PI);
  arc(p, r * .84f, w * .88f, pearl, 1, PI, 2 * PI * u);
  glint(radial(p, a, r * .8f), .32f, pearl, 1);
  if (kind == 28) {
    // A hollow column with four inward-pointing arrows.
    for (int i = 0; i < 4; i++) {
      float d = i * PI * .5f;
      Vector3 tip = radial(p, d, r * .28f);
      for (int s = -1; s <= 1; s += 2)
        ray(tip, radial(p, d + s * .35f, r * .61f), .055f, holy, 1);
      Vector3 foot = radial(p, d + PI * .25f, r * .76f);
      ray(foot, lift(foot, 2.15f), .034f, sun, .64f);
      glint(lift(foot, 2.15f * u), .51f, holy, 1);
    }
    arc(lift(p, 2.15f), r * .76f, .035f, sun, .76f, 0, 2 * PI);
    return;
  }
  Vector3 b = lift(p, .84f + .13f * sinf(5 * a));
  if (kind == 29) {
    arc(lift(p, 1.6f), r * .8f, .048f, violet, .86f, 0, 2 * PI);
    for (int i = 0; i < 4; i++) {
      Vector3 foot = radial(p, i * PI / 2, r * .8f);
      ray(foot, lift(foot, 1.6f), .036f, violet, .85f);
    }
    // A split diamond traversed by a double dash chevron.
    facet(lift(b, -.66f), lift(b, .84f), (Vector3){.49f, 0, 0}, violet, rose,
          .9f);
    glow(b, 1.22f, violet, .72f);
    for (int i = 0; i < 2; i++) {
      Vector3 tip = dial(b, .18f + i * .45f, 0);
      ray(dial(tip, -.41f, .37f), tip, .054f, pearl, 1);
      ray(dial(tip, -.41f, -.37f), tip, .054f, pearl, 1);
    }
    return;
  }
  if (kind == 30) {
    // Suspended mint target with a bright bullseye.
    glow(b, 1.02f, mint, .63f);
    for (int i = 0; i < 16; i++) {
      float t = i * PI / 8;
      Vector3 n = dial((Vector3){0}, cosf(t), sinf(t));
      ray(add(b, n, .55f),
          dial(b, .55f * cosf(t + PI / 8), .55f * sinf(t + PI / 8)), .033f,
          mint, 1);
      if (!(i % 4))
        ray(add(b, n, .37f), add(b, n, .83f), .042f, pearl, 1);
    }
    glint(b, .39f, pearl, 1);
    return;
  }
  // A short projected trail indicates direction without obscuring distant
  // tells.
  Vector3 dir = Vector3Subtract(end, p);
  dir.y = 0;
  float length = Vector3Length(dir);
  if (length > .1f) {
    dir = Vector3Scale(dir, 1 / length);
    for (int j = 0; j < 4; j++) {
      float d = r + .7f * j;
      if (length > d)
        ray(add(p, dir, d), add(p, dir, fminf(d + .38f, length)), .044f, c,
            .86f - .13f * j);
    }
  }
  glow(b, 1.26f, c, 1);
  if (kind == 31) {
    for (int i = 0; i < 8; i++) {
      float t = i * PI / 4 + a * 2;
      Vector3 axis = dial((Vector3){0}, cosf(t), sinf(t));
      facet(b, add(b, axis, armed ? .85f : .43f),
            Vector3Scale(Vector3CrossProduct(axis, eye), .16f), c, holy, 1);
    }
  } else if (kind == 32) {
    // Tumbling mirrored bomb with a descending fuse.
    facet(lift(b, -.57f), lift(b, .65f), (Vector3){.54f * cosf(a * 3), 0, 0},
          pearl, rose, 1);
    ray(b, lift(b, 2.1f * (1 - u)), .036f, sun, 1);
    glint(lift(b, 2.1f * (1 - u)), .5f, holy, 1);
  } else {
    // The tracking eye closes its jaws as detonation approaches.
    for (int s = -1; s <= 1; s += 2) {
      Vector3 tip = dial(b, s * (1.2f - .38f * u), 0);
      for (int h = -1; h <= 1; h += 2)
        ray(tip, dial(b, 0, h * .43f), .044f, red, 1);
    }
    facet(dial(b, 0, -.41f), dial(b, 0, .41f), (Vector3){.15f, 0, 0}, sun, holy,
          1);
  }
}
// Draw each summoned blade in the additive pass, reserving the solid,
// articulated sword for the execution itself.
static void host_blade(Vector3 tip, Vector3 target, float k) {
  Vector3 axis = Vector3Normalize(Vector3Subtract(tip, target));
  Vector3 side = Vector3Normalize(Vector3CrossProduct(axis, eye));
  Vector3 guard = add(tip, axis, 2.55f);
  facet(guard, tip, Vector3Scale(side, .23f), holy, frost, k);
  ray(tip, guard, .028f, pearl, k);
  ray(add(guard, side, -.58f), add(guard, side, .58f), .045f, sun, k);
  ray(guard, add(guard, axis, .69f), .057f, holy, k);
  for (int s = -1; s <= 1; s += 2)
    facet(guard, add(add(guard, side, .71f * s), axis, .46f),
          Vector3Scale(axis, .13f), sun, holy, k);
  glint(guard, .7f, pearl, k);
}

static void execution_cut(Vector3 p, float angle, float r, float w, float u,
                          Color c) {
  if (u <= 0 || u >= 1)
    return;
  float k = 1 - u * u;
  Vector3 dir = dial((Vector3){0}, cosf(angle), sinf(angle));
  Vector3 cross = dial((Vector3){0}, -sinf(angle), cosf(angle));
  Vector3 a = add(p, dir, -r), b = add(p, dir, r * (2 * ease(sat(u * 4)) - 1));
  facet(a, b, Vector3Scale(cross, w * 4 * (1 - u)), c, c, k * .45f);
  ray(a, b, w * k, c, k);
  ray(a, b, w * k * .31f, pearl, k);
  glint(b, 1.65f * k, holy, k);
}
static void execution(Vector3 hero, Vector3 boss, float u) {
  Vector3 heart = add(lift(boss, 3.2f), eye, 2.4f);
  if (u < .5f) {
    float k = sat(u * 13) * sat((.5f - u) * 5);
    float radius = 3.65f * ease(sat(u * 6));
    for (int j = 0; j < 3; j++) {
      float r = radius * (1 - .22f * j), phase = (j == 1 ? -11 : 9) * u;
      arc(hero, r, .043f, j == 1 ? frost : sun, k, 0, 2 * PI);
      crest(hero, r, phase, j == 1 ? pearl : holy, k, 12);
      for (int i = 0; i < 6; i++) {
        float a = phase + i * PI / 3;
        ray(radial(hero, a, r), radial(hero, a + 2 * PI / 3, r), .018f, holy,
            k * .69f);
      }
    }
    for (int i = 0; i < 32; i++) {
      float v = fmodf(5 * u + i * .618f, 1);
      Vector3 q = radial(hero, 2.4f * i + v, radius * (.92f - .7f * v));
      q.y += 6 * v;
      ray(q, lift(q, -.75f), .023f, i % 2 ? sun : frost, k * sinf(PI * v));
      glint(q, .32f, holy, k * sinf(PI * v));
    }
  }
  if (u > .22f && u < .78f) {
    for (int i = 0; i < 18; i++) {
      float start = .22f + .012f * (i / 2), launch = .50f + .012f * i;
      float v = sat((u - launch) / .047f),
            k = sat((u - start) * 20) * (1 - v * v);
      if (k <= 0)
        continue;
      int s = i % 2 ? 1 : -1;
      float f = (i / 2) / 8.f;
      Vector3 rest = lift(boss, 4.3f + 3.4f * f + .27f * sinf(27 * u + i));
      rest.x += s * (10.5f - 9 * f);
      rest.z += 3.6f + 3 * f;
      Vector3 tip = Vector3Lerp(rest, heart, v * v);
      host_blade(tip, heart, k);
      ray(tip, Vector3Lerp(rest, tip, .28f), .082f, frost, k);
    }
  }
  if (u > .5f && u < .88f) {
    for (int i = 0; i < 18; i++) {
      float v = (u - .533f - i * .012f) / .105f;
      Vector3 p = dial(heart, 1.48f * sinf(7 * i), 1.72f * cosf(11 * i));
      execution_cut(p, 2.4f * i + .49f, 6.2f + i % 4, .07f, v,
                    i % 2 ? frost : sun);
      if (v > 0 && v < 1)
        sparks(p, 2.1f, v, holy, 12);
    }
  }
  if (u > .77f) {
    float v = sat((u - .77f) / .17f);
    Vector3 tip = add(lift(boss, 8.5f * (1 - v * v * v)), eye, 2.9f);
    float scale = ease(sat(v * 3));
    arc(boss, 4.5f - 2.4f * v, .083f, sun, scale, 0, 2 * PI);
    crest(boss, 4.5f - 2.4f * v, 3 * v, holy, scale, 16);
    celestial_blade(tip, 1.35f * scale, 0, ease(v), 1);
    glint(tip, 1.45f, holy, scale);
    for (int s = -1; s <= 1; s += 2)
      execution_cut(heart, s * .52f, 27, .182f,
                    (u - .94f - (s + 1) * .007f) / .125f, s > 0 ? sun : frost);
  }
}
void draw_effect(int kind, Vector3 from, Vector3 to, float radius, float age,
                 float t) {
  float u = sat(age), fade = 1 - u, r = fmaxf(.15f, radius);
  Vector3 p = lift(to, .105f), q = lift(from, .115f);
  Vector3 a = lift(q, 2.08f), b = lift(p, 1.12f);
  effects_begin();
  switch (kind) {
  case 28:
  case 29:
  case 30:
  case 31:
  case 32:
  case 33:
    mirror_hazard(kind, q, p, fmaxf(.15f, fabsf(radius)), u, radius >= 0);
    break;
  case 25:
  case 26:
  case 27:
    mirror_crown(q, p, kind, u);
    break;
  case 24:
    counterlight(q, p, r, u);
    break;
  case 22:
    execution(q, p, u);
    break;
  case 34:
    godslayer_burst(p, r, u);
    arc(p, 13 * ease(u), .12f, holy, 1 - u, 0, 2 * PI);
    sparks(lift(p, 3), 7, u, frost, 45);
    break;
  case 23:
    godslayer_loot(p, u);
    break;
  case 14:
    scissors(q, atan2f(to.x - from.x, to.z - from.z), r, u);
    break;
  case 15:
    lance(lift(q, 1.12f), b, u);
    break;
  case 16:
    vortex(p, r, u);
    break;
  case 17:
    starfall(p, r, u);
    break;
  case 18:
    omen(p, r, u);
    break;
  case 21:
    pool(p, r, red, .14f, .34f + .24f * u);
    arc(p, r, .098f, red, 1, 0, 2 * PI);
    arc(p, r * u, .066f, sun, 1, 0, 2 * PI);
    arc(p, r * .88f, .052f, holy, 1, PI, 2 * PI * u);
    for (int j = 0; j < 9; j++) {
      Vector3 base = radial(p, 2 * PI * j / 9, r * .75f);
      facet(base, lift(base, .52f + .21f * sinf(13 * t + j)),
            (Vector3){.14f, 0, 0}, sun, red, .86f);
    }
    break;
  case 19:
    hellfire(p, r, u, t);
    break;
  case 20:
    sanctuary(p, r, u, t);
    break;
  case 0:
    sweep(q, atan2f(to.x - from.x, to.z - from.z), r * (.82f + .18f * ease(u)),
          u, aqua);
    break;
  case 1:
    glint(b, 1.47f * fade, holy, fade);
    sparks(lift(p, .61f), 1.6f, u, sun, 16);
    break;
  case 2: {
    float k = 1 - u * u;
    arc(p, r * ease(u), .115f, holy, k, 0, 2 * PI);
    arc(p, r * .79f, .04f, aqua, k, 0, 2 * PI);
    crest(p, r * .8f, u, holy, k, 12);
    pillar(p, 13, .76f * fade, u, aqua, k);
    sparks(p, r, u, holy, 46);
    glint(b, r * .82f * fade, pearl, k);
    break;
  }
  case 3:
    ray(a, b, .105f, sun, fade);
    ray(a, b, .042f, holy, fade);
    glint(a, .84f, sun, fade);
    glint(b, .8f, holy, fade);
    break;
  case 4: {
    Vector3 head = Vector3Lerp(a, b, ease(u));
    ray(Vector3Lerp(a, head, .41f), head, .058f, frost, fade);
    glint(head, .79f, frost, 1 - u * u);
    for (int i = 0; i < 3; i++) {
      Vector3 x =
          radial(lift(head, .26f * cosf(u * 8 + i * 2)), u * 7 + i * 2, .26f);
      ray(x, Vector3Lerp(x, b, .34f), .025f, pearl, fade);
    }
    arc(p, r * (.52f + .48f * u), .052f, frost, sinf(PI * u), 0, 2 * PI);
    break;
  }
  case 5:
    bolt(a, b, u, t);
    break;
  case 6:
    sparks(lift(p, .52f), 1.97f, u, rose, 13);
    arc(p, .86f * fade, .064f, violet, fade, 0, 2 * PI);
    break;
  case 7:
    arc(p, r * ease(u), .20f, red, 1 - u * u, 0, 2 * PI);
    arc(p, r * ease(u) * .77f, .065f, sun, fade, 0, 2 * PI);
    glint(b, r * fade, red, fade);
    sparks(p, r, u, sun, 23);
    break;
  case 8: {
    Vector3 head = Vector3Lerp(q, p, ease(u));
    for (int i = 0; i < 6; i++) {
      float theta = i * PI / 3 + u;
      Vector3 l = radial(lift(q, .73f + .55f * cosf(theta)), theta, .49f);
      ray(Vector3Lerp(l, head, u * .54f), lift(head, .8f), .052f,
          i % 2 ? frost : aqua, fade);
    }
    glint(lift(head, .96f), 1.27f, pearl, fade);
    break;
  }
  case 9: {
    float v = sat((u - .28f) / .72f);
    Vector3 heart = lift(p, 4.2f);
    if (u < .32f) {
      arc(p, r * (1 - u * 3), .15f, rose, 1, 0, 2 * PI);
      glint(heart, 1 + u * 13, rose, 1);
      for (int i = 0; i < 10; i++)
        ray(heart, radial(lift(p, (float)i), i * 2.4f + t * .24f, r), .061f,
            holy, u * 3);
    }
    if (v > 0) {
      pillar(p, 18, 1.13f * (1 - v), v, holy, 1 - v);
      glint(heart, r * 1.73f * (1 - v), pearl, 1 - v);
      arc(p, r * 1.6f * ease(v), .19f, sun, 1 - v * v, 0, 2 * PI);
      sparks(heart, r, v, holy, 80);
      sparks(p, r * 1.33f, v, rose, 52);
    }
    break;
  }
  case 12: {
    // The hand makes one clockwise revolution before the delayed mirror hit.
    float angle = 2 * PI * u - PI / 2;
    arc(q, r, .11f, frost, 1, 0, 2 * PI);
    arc(q, r * .92f, .065f, pearl, 1, -PI / 2, 2 * PI * u);
    for (int i = 0; i < 12; i++) {
      float h = i * PI / 6;
      ray(radial(q, h, r * (i % 3 ? .77f : .67f)), radial(q, h, r * .86f),
          .052f, aqua, 1);
    }
    ray(q, radial(q, angle, r * .76f), .062f, holy, 1);
    ray(q, radial(q, angle * .25f, r * .48f), .082f, frost, 1);
    glint(q, .48f, pearl, 1);
    if (u > .75f)
      arc(q, r * .6f, .055f, rose, 1, 0, 2 * PI);
    break;
  }
  case 13:
    bolt(lift(q, 8), q, u, t);
    arc(q, r, .12f, frost, fade, 0, 2 * PI);
    sparks(q, r * 1.4f, u, aqua, 24);
    break;
  case 10: {
    float pulse = .7f + .2f * sinf(11 * t + 7 * u);
    for (int i = 0; i < 48; i++) {
      pt(p, red, .10f + .23f * u);
      pt(radial(p, i * PI / 24, r), red, .26f + .29f * u);
      pt(radial(p, (i + 1) * PI / 24, r), red, .26f + .29f * u);
    }
    arc(p, r, .098f, red, 1, 0, 2 * PI);
    arc(p, r * u, .069f, sun, pulse, 0, 2 * PI);
    arc(p, r + .08f, .048f, holy, .96f, 0, u * 2 * PI);
    crest(p, r, t * .27f, red, pulse, 8);
    break;
  }
  case 11:
    arc(p, r, .085f, aqua, fade, 0, 2 * PI);
    arc(lift(p, u * 3), r * .77f, .042f, holy, 1 - u * u, 0, 2 * PI);
    crest(p, r, t * .64f, holy, fade, 6);
    sparks(p, r * 1.44f, u, aqua, 18);
    break;
  }
  effects_end();
}
