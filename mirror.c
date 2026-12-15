#include "game.h"

// All pieces use the same triangle stream in both the shadow and colour passes.
typedef Vector3 Pt;
#define P(x, y, z) ((Pt){x, y, z})
#define C(r, g, b) ((Color){r, g, b, 255})
static const Color gold = {243, 177, 61, 255}, black = {13, 14, 23, 255},
                   skin = {209, 151, 112, 255}, silver = {178, 184, 187, 255},
                   sky = {44, 239, 255, 255}, sun = {255, 130, 32, 255};
static Pt offset(Pt a, float x, float y, float z) {
  return Vector3Add(a, P(x, y, z));
}

static void face(Pt a, Pt b, Pt c, Pt in, Color col) {
  Pt n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
  if (Vector3DotProduct(n, Vector3Subtract(a, in)) < 0) {
    Pt tmp = b;
    b = c;
    c = tmp;
    n = Vector3Negate(n);
  }
  if (Vector3LengthSqr(n) < 1e-13f)
    return;
  n = Vector3Normalize(n);
  rlNormal3f(n.x, n.y, n.z);
  rlColor4ub(col.r, col.g, col.b, 255);
  rlVertex3f(a.x, a.y, a.z);
  rlVertex3f(b.x, b.y, b.z);
  rlVertex3f(c.x, c.y, c.z);
}
static void panel(Pt a, Pt b, Pt c, Pt d, Color col) {
  Pt behind = offset(a, 0, 0, -1);
  face(a, b, c, behind, col);
  face(a, c, d, behind, col);
}
static void shaft(Pt a, Pt b, float r, float end, Color col) {
  Pt axis = Vector3Normalize(Vector3Subtract(b, a));
  Pt u = Vector3Normalize(Vector3CrossProduct(
      axis, fabsf(axis.z) < .95f ? P(0, 0, 1) : P(0, 1, 0)));
  Pt v = Vector3CrossProduct(axis, u), m = Vector3Lerp(a, b, .5f);
  Pt p = Vector3Add(a, Vector3Scale(u, r)),
     q = Vector3Add(b, Vector3Scale(u, end));
  for (int i = 0; i < 8; i++) {
    u = Vector3Scale(Vector3Add(u, v), .70710678f);
    v = Vector3CrossProduct(axis, u);
    Pt f = Vector3Add(a, Vector3Scale(u, r)),
       g = Vector3Add(b, Vector3Scale(u, end));
    face(p, q, f, m, col);
    face(f, q, g, m, col);
    p = f;
    q = g;
  }
}
static Pt ellipse(Pt p, float w, float d, float angle) {
  return offset(p, w * sinf(angle), 0, d * cosf(angle));
}
static void band(Pt a, float x, float z, Pt b, float w, float d, Color c) {
  Pt m = Vector3Lerp(a, b, .5f), p = offset(a, 0, 0, z), q = offset(b, 0, 0, d);
  for (int i = 1; i <= 16; i++) {
    Pt f = ellipse(a, x, z, i * PI / 8), g = ellipse(b, w, d, i * PI / 8);
    face(p, q, f, m, c);
    face(f, q, g, m, c);
    p = f;
    q = g;
  }
}
static void oval(Pt p, float w, float h, float d, Color c) {
  Pt a = offset(p, 0, -h, 0);
  float r = 0;
  for (int i = 1; i <= 6; i++) {
    float s = sinf(i * PI / 6);
    Pt b = offset(p, 0, -h * cosf(i * PI / 6), 0);
    band(a, w * r, d * r, b, w * s, d * s, c);
    r = s;
    a = b;
  }
}

static void portrait(float t, float attack, float rage) {
  Color hair = C(125, 128, 139), fold = C(158, 178, 198),
        cloth = C(226, 229, 226);
  oval(P(0, 0, 0), 1.04f, 1.16f, .9f, skin);
  oval(P(0, .53f, -.13f), 1.13f, .91f, 1, hair);
  // Asymmetric swept fringe and layered silver locks.
  for (int i = 0; i < 23; i++) {
    float a = i * 2 * PI / 23, wig = .06f * sinf(t * 2 + i);
    Pt root = ellipse(P(0, .86f, -.1f), .76f, .65f, a);
    Pt arch = ellipse(P(0, 1 + .21f * sin(i * 4.f), -.03f), .92f, .72f, a);
    Pt tip =
        ellipse(P(.23f, .34f + .22f * cosf(a) + .17f * sinf(i * 5) + wig, 0),
                1.22f, 1.015f, a);
    Color tint = i % 3 == 0 ? hair : i % 3 == 1 ? silver : C(147, 151, 163);
    shaft(root, arch, .34f, .27f, tint);
    shaft(arch, tip, .28f, 0, tint);
    shaft(offset(arch, -.06f, .23f, 0), offset(tip, 0, .07f, 0), .066f, 0,
          silver);
  }
  for (int i = 0; i < 7; i++) {
    float x = -.7f + .2f * i;
    shaft(P(x, 1.13f, -.3f), P(x + .34f, 1.52f + .18f * sinf(i * 2.f), .28f),
          .29f, 0, i % 2 ? silver : hair);
  }
  for (int s = -1; s <= 1; s += 2) {
    oval(P(s * .99f, -.1f, 0), .16f, .29f, .2f, skin);
    Color iris = s < 0 ? sky : sun;
    float blink = 1 - .94f * powf(fmaxf(0, cosf(t * 1.9f)), 160);
    // Arched smiling eyelids under the wire rims.
    for (int k = 0; k < 6; k++) {
      float a = k / 3.f - 1, b = (k + 1) / 3.f - 1;
      Pt p =
          P(s * (.45f + .233f * a), .149f - .096f * a * a, .934f - .095f * a);
      Pt q =
          P(s * (.45f + .233f * b), .149f - .096f * b * b, .934f - .095f * b);
      shaft(p, q, .036f, .036f, black);
    }
    oval(P(s * .44f, .095f, .926f), .061f, .032f * blink, .035f, iris);
    shaft(P(s * .15f, .29f, .91f), P(s * .79f, .4f + .1f * attack, .62f), .084f,
          .027f, hair);
    // Thin wire frames with bevelled corners, open lenses.
    const float frame[][2] = {{.09f, .276f},  {.8f, .31f},   {.89f, .24f},
                              {.84f, -.034f}, {.75f, -.09f}, {.23f, -.09f},
                              {.12f, -.035f}, {.09f, .276f}};
    for (int j = 0; j < 7; j++) {
      float a = frame[j][0], b = frame[j + 1][0];
      shaft(P(s * a, frame[j][1], 1.057f - a * .19f),
            P(s * b, frame[j + 1][1], 1.057f - b * .19f), .029f, .029f, black);
    }
    shaft(P(s * .88f, .24f, .887f), P(s * 1.064f, .15f, .05f), .032f, .026f,
          black);
    shaft(P(s * .56f, .22f, .959f), P(s * .68f, .19f, .942f), .018f, 0,
          ColorLerp(silver, iris, rage));
    shaft(P(s * .76f, -.25f, .61f), P(s * 1.06f, .11f, .1f), .032f, .032f,
          cloth);
    shaft(P(s * .61f, -.79f, .51f), P(s * 1.06f, -.29f, .1f), .032f, .032f,
          cloth);
    // Accordion pleats built as overlapping fabric strips.
    Pt a = P(0, -.025f, 1.075f), b = P(s * .815f, -.18f, .61f);
    for (int j = 1; j <= 5; j++) {
      float f = j * .2f;
      Pt c = P(0, -.025f - f * 1.01f, 1.075f - .47f * f * f);
      Pt d = P(s * (.815f - .25f * f * f), -.18f - .66f * f, .61f - .19f * f);
      Pt e = offset(c, 0, .037f, .047f), h = offset(d, 0, .025f, .022f);
      panel(a, b, h, e, cloth);
      panel(e, h, d, c, fold);
      a = c;
      b = d;
    }
    shaft(P(s * .815f, -.18f, .61f), b, .036f, .035f, cloth);
    face(a, b, P(0, -1.15f, 0), P(0, 0, 0), fold);
  }
  shaft(P(-.107f, .16f, 1.03f), P(.107f, .16f, 1.03f), .035f, .035f, black);
}

static void discharge(Pt a, Pt b, Color c, float seed, float width) {
  Pt p = a;
  for (int j = 1; j <= 9; j++) {
    float f = j / 9.f, k = j == 9 ? 0 : .19f;
    Pt q = offset(Vector3Lerp(a, b, f), k * sinf(seed + j * 19.4f),
                  k * cosf(seed + j * 5), k * sinf(j * 8));
    shaft(p, q, width, width * .88f, c);
    if (j == 4)
      shaft(q, offset(q, .36f * cosf(seed), -.43f, .11f), width * .7f, 0, c);
    p = q;
  }
}

static void mirrors(float t, float attack, float rage, float death) {
  Pt c = P(0, 4.66f, -1.82f);
  float phase = t * .17f, r = 3.23f + .28f * attack + 3 * death;
  for (int i = 0; i < 32; i++) {
    float a = phase + i * PI / 16;
    Pt u = P(cosf(a), sinf(a), 0), v = P(-u.y, u.x, 0);
    Color light = u.x < 0 ? sky : sun;
    Pt p = Vector3Add(c, Vector3Scale(u, r));
    Pt q = offset(c, r * cosf(a + PI / 16), r * sinf(a + PI / 16), 0);
    shaft(p, q, .046f, .046f, gold);
    shaft(offset(p, -u.x * .18f, -u.y * .18f, 0),
          offset(q, -u.x * .18f, -u.y * .18f, 0), .014f, .014f, light);
    if (i % 2)
      continue;
    float wave = sinf(t * 1.7f + i),
          len = (1.08f + .78f * fabsf(u.x) + .22f * wave) * (1 - death);
    Pt base = Vector3Add(p, Vector3Scale(u, -.34f)),
       tip = Vector3Add(p, Vector3Scale(u, len));
    tip.z += .56f * wave + attack;
    Pt l = Vector3Add(p, Vector3Scale(v, .46f)),
       h = Vector3Add(p, Vector3Scale(v, -.31f));
    Pt ridge = offset(p, .16f * u.x, .16f * u.y, .32f);
    Pt m = offset(p, 0, 0, -.06f);
    face(base, l, ridge, m, light);
    face(base, h, ridge, m, C(35, 54, 87));
    face(l, tip, ridge, m,
         ColorLerp(C(60, 94, 138), light, .34f + .33f * wave));
    face(h, tip, ridge, m, C(156, 201, 222));
    shaft(tip, l, .012f, .035f, light);
    shaft(h, tip, .037f, .012f, gold);
    if ((attack > .18f || rage > .56f) && i % 6 == 0)
      discharge(tip, offset(c, u.x * 1.8f, u.y * 1.7f, .8f), light,
                i + floorf(t * 13), .03f);
  }
}

static void uniform(float t, float attack, float flash, float rage) {
  Color navy = ColorLerp(C(28, 39, 67), silver, flash),
        trim = ColorLerp(C(55, 68, 91), silver, flash);
  Color wood = C(134, 67, 32), leather = C(126, 65, 40);
  for (int s = -1; s <= 1; s += 2) {
    Pt hip = P(s * .39f, 3, 0), knee = P(s * .55f, 1.62f, s * .19f),
       ankle = P(s * .59f, .36f, s * .22f);
    shaft(hip, knee, .44f, .36f, navy);
    shaft(knee, ankle, .37f, .305f, navy);
    oval(knee, .356f, .36f, .36f, navy);
    oval(offset(ankle, 0, -.09f, .175f), .36f, .28f, .62f, black);
    oval(offset(ankle, 0, -.18f, .18f), .365f, .104f, .63f, C(58, 44, 45));
  }
  band(P(0, 2.53f, 0), .96f, .64f, P(0, 3.14f, 0), .82f, .57f, navy);
  band(P(0, 3.14f, 0), .82f, .57f, P(0, 4.81f, 0), 1.12f, .67f, navy);
  band(P(0, 4.81f, 0), 1.12f, .67f, P(0, 5.12f, 0), .52f, .43f, trim);
  band(P(0, 5, 0), .56f, .47f, P(0, 5.52f, 0), .51f, .45f, navy);
  band(P(0, 5.47f, 0), .52f, .46f, P(0, 5.52f, 0), .52f, .46f, silver);
  for (int j = 0; j < 5; j++) {
    Pt button = P(0, 2.82f + .49f * j, .61f + .02f * j);
    oval(button, .093f, .093f, .061f, gold);
  }
  // Curve the satchel strap around the jacket.
  Pt last = {0};
  for (int i = 0; i <= 12; i++) {
    float f = i / 12.f;
    Pt p = P(.92f - 1.87f * f, 5.02f - 2.2f * f, .37f + .397f * sinf(f * PI));
    if (i) {
      panel(offset(last, -.096f, .068f, 0), offset(last, .096f, -.068f, 0),
            offset(p, .096f, -.068f, 0), offset(p, -.096f, .068f, 0), leather);
      shaft(offset(last, -.087f, .065f, .01f), offset(p, -.087f, .065f, .01f),
            .016f, .016f, C(196, 129, 68));
      if (i == 4 || i == 5)
        shaft(offset(p, -.116f, .083f, .02f), offset(p, .116f, -.083f, .02f),
              .031f, .031f, gold);
    }
    last = p;
  }
  oval(P(-.97f, 2.8f, .09f), .37f, .56f, .49f, leather);
  oval(P(-.97f, 2.83f, .58f), .084f, .095f, .044f, gold);
  for (int s = -1; s <= 1; s += 2) {
    Pt shoulder = P(s * .98f, 4.66f, 0),
       elbow = P(s * (1.44f + .45f * attack), 3.61f + .4f * attack, .18f);
    Pt hand = s > 0 ? P(1.64f, 3.54f + .81f * attack, 1.16f)
                    : P(-1.96f - .47f * attack,
                        3.86f + attack + .14f * sinf(t * 2), 1.09f);
    oval(shoulder, .45f, .38f, .42f, navy);
    shaft(shoulder, elbow, .42f, .31f, navy);
    oval(elbow, .32f, .31f, .31f, navy);
    Pt wrist = Vector3Lerp(elbow, hand, .82f);
    shaft(elbow, wrist, .33f, .27f, navy);
    shaft(Vector3Lerp(elbow, hand, .72f), wrist, .285f, .284f, trim);
    shaft(wrist, hand, .224f, .178f, skin);
    oval(hand, .245f, .22f, .216f, skin);
    for (int j = 0; j < 4; j++) {
      Pt p = offset(hand, (j - 1.5f) * .102f, .036f, .114f);
      Pt q = offset(p, s < 0 ? (j - 1.5f) * .068f : 0, s < 0 ? .23f : -.135f,
                    s < 0 ? .24f : .064f);
      shaft(p, q, .071f, .054f, skin);
      shaft(q, offset(q, 0, s < 0 ? .127f : -.088f, -.09f), .054f, .032f, skin);
    }
    if (s > 0) {
      Pt top = offset(hand, .135f, 0, 0),
         foot = P(1.93f, .11f + attack * .93f, 1.35f);
      shaft(top, foot, .094f, .071f, wood);
      shaft(offset(hand, -.35f, 0, 0), offset(hand, .31f, 0, 0), .109f, .124f,
            wood);
      oval(offset(hand, .3f, 0, 0), .134f, .124f, .123f, wood);
      shaft(foot, offset(foot, 0, -.1f, 0), .099f, .094f, black);
      shaft(Vector3Lerp(top, foot, .09f), Vector3Lerp(top, foot, .13f), .112f,
            .11f, gold);
    }
    if (attack > .05f || rage > .7f)
      discharge(offset(hand, 0, .05f, 0), P(s * 3.33f, 5.4f, -1),
                s > 0 ? sun : sky, floorf(t * 18) + s, .025f + attack * .023f);
  }
}

void draw_mirror(Vector3 pos, float t, float hp, float hit, float attack,
                 float death) {
  float rage = 1 - Clamp(hp, 0, 1), scale = 1 - .995f * death * death;
  rlPushMatrix();
  rlTranslatef(pos.x + .067f * hit * sinf(t * 79),
               pos.y + .065f + .054f * sinf(t * 2), pos.z - .12f * hit);
  rlRotatef(2 * sinf(t * .86f) + 55 * death, 0, 1, 0);
  rlScalef(scale, scale, scale);
  rlBegin(RL_TRIANGLES);
  mirrors(t, attack, rage, death);
  uniform(t, attack, Clamp(.72f * hit + death, 0, 1), rage);
  rlEnd();
  rlTranslatef(0, 6.29f + .052f * sinf(t * 2), .22f);
  rlRotatef(-17 + 6 * attack - 8 * hit, 1, 0, 0);
  rlRotatef(6 * sinf(t * 1.12f), 0, 1, 0);
  rlBegin(RL_TRIANGLES);
  portrait(t, attack, rage);
  rlEnd();
  rlPopMatrix();
}
