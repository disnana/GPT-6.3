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

void draw_effect(int kind, Vector3 from, Vector3 to, float radius, float age,
                 float t) {
  float u = sat(age), fade = 1 - u, r = fmaxf(.15f, radius);
  Vector3 p = lift(to, .105f), q = lift(from, .115f);
  Vector3 a = lift(q, 2.08f), b = lift(p, 1.12f);
  effects_begin();
  switch (kind) {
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
