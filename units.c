#include "game.h"

// All pieces use the same flat-shaded triangle stream. In local coordinates
// +Y is up, +Z faces the target, the soles sit on the XZ plane.
typedef Vector3 Pt;
#define P(x, y, z) ((Pt){(x), (y), (z)})
#define C(r, g, b) ((Color){(r), (g), (b), 255})
#define TAU_U 6.28318530718f
static const Color iron = {33, 36, 56, 255}, steel = {72, 85, 105, 255},
                   gold = {231, 164, 65, 255}, sun = {255, 226, 139, 255},
                   white = {228, 235, 217, 255}, blue = {50, 142, 176, 255},
                   glow = {100, 255, 255, 255}, basalt = {45, 26, 48, 255},
                   scale = {103, 40, 62, 255}, scarlet = {222, 39, 46, 255},
                   wrath = {255, 92, 61, 255}, bone = {217, 177, 138, 255};

static inline Pt plus(Pt a, Pt b) { return Vector3Add(a, b); }
static inline Pt minus_pt(Pt a, Pt b) { return Vector3Subtract(a, b); }
static inline Pt mulpt(Pt a, float n) { return Vector3Scale(a, n); }
static inline Pt lerppt(Pt a, Pt b, float t) { return Vector3Lerp(a, b, t); }
static inline Pt polar(float r, float y, float a) {
  return P(sinf(a) * r, y, cosf(a) * r);
}

static void facet(Pt a, Pt b, Pt c, Color color) {
  Pt n = Vector3Normalize(Vector3CrossProduct(minus_pt(b, a), minus_pt(c, a)));
  rlNormal3f(n.x, n.y, n.z);
  rlColor4ub(color.r, color.g, color.b, color.a);
  rlVertex3f(a.x, a.y, a.z);
  rlVertex3f(b.x, b.y, b.z);
  rlVertex3f(c.x, c.y, c.z);
}
static void panel(Pt a, Pt b, Pt c, Pt d, Color color) {
  facet(a, b, c, color);
  facet(a, c, d, color);
}
static void sheet(Pt a, Pt b, Pt c, Pt d, Color color) {
  panel(a, b, c, d, color);
  panel(d, c, b, a, color);
}

// Right-handed cross section (u cross v points from a to b). Width
// and thickness can vary independently for armour, blades and crystals.
static void loft(Pt a, Pt b, Pt u, Pt v, float topU, float topV, int sides,
                 int caps, Color color) {
  float angle = TAU_U / sides, cs = cosf(angle), sn = sinf(angle);
  float x = 1, y = 0;
  Pt lo = plus(a, u), hi = plus(b, mulpt(u, topU));
  for (int j = 0; j < sides; j++) {
    float xx = x * cs - y * sn;
    y = x * sn + y * cs;
    x = xx;
    Pt p = plus(a, plus(mulpt(u, x), mulpt(v, y)));
    Pt q = plus(b, plus(mulpt(u, x * topU), mulpt(v, y * topV)));
    facet(lo, p, hi, color);
    if (topU || topV)
      facet(p, q, hi, color);
    if (caps & 1)
      facet(a, p, lo, color);
    if ((caps & 2) && (topU || topV))
      facet(b, hi, q, color);
    lo = p;
    hi = q;
  }
}
static void band(Pt a, float h, float rx, float rz, float taper, int sides,
                 Color c) {
  loft(a, plus(a, P(0, h, 0)), P(0, 0, rz), P(rx, 0, 0), taper, taper, sides, 3,
       c);
}
static void shaft(Pt a, Pt b, float r, float r2, int sides, Color c) {
  Pt axis = Vector3Normalize(minus_pt(b, a));
  Pt u =
      Vector3CrossProduct(fabsf(axis.y) > .9f ? P(0, 0, 1) : P(0, 1, 0), axis);
  u = mulpt(Vector3Normalize(u), r);
  loft(a, b, u, Vector3CrossProduct(axis, u), r2 / r, r2 / r, sides, 3, c);
}
static void spike(Pt a, Pt tip, float r, Color c) { shaft(a, tip, r, 0, 5, c); }
static void joint(Pt a, Pt b, float r, Color c) {
  shaft(a, b, r, r * .79f, 6, c);
}
static void jewel(Pt h, float r, float height, Color color) {
  band(plus(h, P(0, -height * .5f, 0)), height * .5f, r * .16f, r * .16f, 6.25f,
       5, color);
  band(h, height * .5f, r, r, 0, 5, color);
}
// Vertical wheel with a square-section rim, normal to local Z.
static void wheel(Pt p, float r, float w, int n, Color c) {
  Pt prev = plus(p, P(r, 0, 0));
  for (int i = 1; i <= n; i++) {
    float a = TAU_U * i / n;
    Pt curr = plus(p, P(r * cosf(a), r * sinf(a), 0));
    shaft(prev, curr, w, w, 4, c);
    prev = curr;
  }
}

// The mantle is pinned under both pauldrons. Its length, pleats and
// trailing edge react independently to the stride and to the sword swing.
static Pt mantle_point(float x, float f, float time, float run, float slash) {
  float width = .36f + .34f * f;
  float wave = sinf(time * 5 - 6 * f + x * 2);
  float pleat = cosf(11 * x) * (.02f + .036f * f);
  return P(x * width + f * f * (.105f * wave + .43f * slash),
           1.59f - f * (1.31f - .40f * run) +
               f * f * (.085f * wave + .17f * fabsf(x)),
           -.20f - pleat -
               f * (.36f + .82f * run + .13f * wave + .28f * slash));
}
static void mantle(float t, float move, float cut) {
  const float edge[] = {0, .20f, .43f, .68f, .91f, .95f, 1};
  for (int i = 0; i < 12; i++) {
    float a = (i - 6) / 6.f, b = (i - 5) / 6.f;
    for (int j = 0; j < 6; j++) {
      Color c = j == 4               ? gold
                : i == 0 || i == 11  ? blue
                : (i == 5 || i == 6) ? C(31, 120, 149)
                                     : C(15, 75, 110);
      sheet(mantle_point(a, edge[j], t, move, cut),
            mantle_point(b, edge[j], t, move, cut),
            mantle_point(b, edge[j + 1], t, move, cut),
            mantle_point(a, edge[j + 1], t, move, cut), c);
    }
  }
}
static void oathblade(Pt fist, float cut, float t) {
  rlPushMatrix();
  rlTranslatef(fist.x, fist.y, fist.z);
  rlRotatef(40 - 112 * cut, 0, 1, 0);
  rlRotatef(34 + 58 * cut + 4 * cosf(2 * t), 1, 0, 0);
  shaft(P(0, -.29f, 0), P(0, .21f, 0), .046f, .046f, 7, iron);
  jewel(P(0, -.31f, 0), .08f, .17f, gold);
  for (int s = -1; s <= 1; s += 2) {
    joint(P(0, .18f, 0), P(.24f * s, .19f, 0), .069f, gold);
    spike(P(.20f * s, .19f, 0), P(.37f * s, .37f, 0), .063f, sun);
  }
  loft(P(0, .21f, 0), P(0, 1.49f, 0), P(0, 0, .06f), P(.157f, 0, 0), .7f, .69f,
       4, 0, white);
  loft(P(0, 1.49f, 0), P(0, 1.83f, 0), P(0, 0, .042f), P(.108f, 0, 0), 0, 0, 4,
       0, glow);
  for (int s = -1; s <= 1; s += 2)
    shaft(P(0, .27f, s * .06f), P(0, 1.56f, s * .038f), .039f, .012f, 4, glow);
  jewel(P(0, .27f, 0), .123f, .36f, gold);
  jewel(P(0, .27f, .112f), .063f, .16f, glow);
  rlPopMatrix();
}

static void paladin(float t, float run, float cut, float hit, int tier) {
  float phase = t * 11, step = sinf(phase) * run;
  for (int s = -1; s <= 1; s += 2) {
    Pt hip = P(s * .145f, .91f, 0);
    Pt knee = P(s * .205f, .51f, s * .19f * step + .058f);
    Pt foot = P(s * .22f, .129f + fmaxf(0, s * cosf(phase)) * run * .20f,
                s * .31f * step);
    joint(hip, knee, .142f, iron);
    shaft(knee, foot, .137f, .097f, 6, white);
    band(foot, .047f, .12f, .14f, 1, 6, gold);
    band(plus(foot, P(0, -.117f, .067f)), .13f, .149f, .229f, .78f, 6, steel);
    jewel(plus(knee, P(0, 0, .09f)), .112f, .255f, gold);
  }
  float bob = .022f * sinf(t * 3) + .056f * fabsf(step);
  rlPushMatrix();
  rlTranslatef(0, bob, -hit * .095f);
  rlRotatef(5 * run - 6 * hit, 1, 0, 0);
  rlRotatef(step * 8 - 22 * cut, 0, 1, 0);
  mantle(t, run, cut);
  band(P(0, .68f, 0), .41f, .421f, .295f, .62f, 8, iron);
  band(P(0, .69f, 0), .058f, .431f, .309f, .94f, 8, gold);
  band(P(0, .99f, 0), .11f, .312f, .222f, 1, 8, gold);
  band(P(0, 1.1f, 0), .395f, .248f, .20f, 1.55f, 8, white);
  band(P(0, 1.48f, 0), .136f, .398f, .307f, .65f, 8, white);
  band(P(0, 1.59f, 0), .09f, .273f, .255f, .93f, 8, gold);
  for (int s = -1; s <= 1; s += 2) {
    joint(P(s * .32f, 1.53f, .16f), P(0, 1.285f, .28f), .048f, gold);
    Pt shoulder = P(.415f * s, 1.48f, 0);
    Pt elbow = P(s * .516f, 1.22f, .056f + s * .11f * step + .21f * cut);
    Pt fist = P(s * (.596f - .34f * cut), 1.09f + .21f * cut,
                .286f + s * .19f * step + .34f * cut);
    joint(shoulder, elbow, .137f, iron);
    joint(elbow, fist, .145f, white);
    jewel(fist, .135f, .256f, steel);
    band(plus(shoulder, P(0, -.095f, 0)), .062f, .252f, .253f, 1, 6, gold);
    band(plus(shoulder, P(0, -.033f, 0)), .18f, .256f, .251f, .6f, 6, white);
    spike(plus(shoulder, P(0, .071f, 0)), P(s * .71f, 1.813f, -.197f), .115f,
          gold);
    if (s == 1)
      oathblade(fist, cut, t);
    else {
      Pt h = plus(fist, P(-.06f, .023f, .136f));
      band(plus(h, P(0, -.485f, 0)), .57f, .025f, .009f, 14, 4, gold);
      band(plus(h, P(0, .078f, 0)), .292f, .35f, .126f, .58f, 4, white);
      jewel(plus(h, P(0, .079f, .134f)), .101f, .42f, glow);
    }
  }
  jewel(P(0, 1.442f, .307f), .091f, .253f, glow);
  band(P(0, 1.66f, 0), .43f, .203f, .214f, 1.1f, 8, iron);
  band(P(0, 1.95f, 0), .166f, .252f, .262f, .69f, 8, white);
  band(P(0, 2.11f, 0), .087f, .18f, .188f, .24f, 8, gold);
  for (int s = -1; s <= 1; s += 2) {
    spike(P(s * .168f, 1.952f, .104f), P(s * .109f, 1.66f, .19f), .117f, white);
    joint(P(s * .156f, 1.95f, .191f), P(0, 1.89f, .244f), .034f, glow);
    spike(P(s * .203f, 1.969f, -.049f), P(s * .393f, 2.283f, -.195f), .102f,
          sun);
  }
  spike(P(0, 2.046f, .227f), P(0, 1.743f, .251f), .062f, gold);
  if (tier >= 2)
    wheel(P(0, 1.95f, -.35f), .44f, .021f, 16, sun);
  rlPopMatrix();
}

// Three readable silhouettes: a four-legged flayer, a floating censer
// with split wings, and a heavy ossuary guardian.
static void visage(Pt c, float r, Color face) {
  band(plus(c, P(0, -r * .79f, 0)), 1.48f * r, r * .81f, r, 1, 6, face);
  spike(plus(c, P(0, r * .64f, 0)), plus(c, P(0, 1.08f * r, 0)), r, face);
  for (int s = -1; s <= 1; s += 2) {
    Pt brow = plus(c, P(.56f * s * r, .39f * r, .58f * r));
    spike(brow, plus(c, P(s * r * 1.35f, r * 1.87f, -r * .6f)), r * .38f,
          scale);
    joint(plus(c, P(s * r * .61f, .14f * r, .67f * r)),
          plus(c, P(0, -.05f * r, r * 1.08f)), r * .152f, wrath);
    spike(plus(c, P(s * .36f * r, -.49f * r, .81f * r)),
          plus(c, P(s * .28f * r, -r * 1.13f, .96f * r)), r * .23f, bone);
  }
}
static void flayer(float t, float run, float cut) {
  float gait = 13 * t, y = .623f + .094f * fabsf(sinf(gait)) * run + .15f * cut;
  shaft(P(0, y, -.518f), P(0, y + .085f, .41f), .195f, .33f, 6, basalt);
  for (int s = -1; s <= 1; s += 2)
    for (int f = -1; f <= 1; f += 2) {
      float ph = gait + s * f * 1.5708f;
      Pt knee = P(.35f * s, .37f + .13f * run * cosf(ph), f * .24f);
      Pt foot = P(.339f * s, .06f + .13f * run * fmaxf(0, cosf(ph)),
                  f * .46f + .23f * run * sinf(ph));
      joint(P(.14f * s, y, .319f * f), knee, .148f, scale);
      joint(knee, foot, .089f, basalt);
      spike(foot, plus(foot, P(0, -.053f, .19f)), .073f, bone);
    }
  for (int i = 0; i < 4; i++)
    spike(P(0, y + .148f, -.35f + .194f * i),
          P(0, y + .357f + .087f * i, -.67f + .19f * i), .12f,
          i % 2 ? scarlet : scale);
  Pt tail = P(.24f * sinf(gait * .46f), y + .165f, -.937f);
  joint(P(0, y, -.42f), tail, .082f, basalt);
  spike(tail, plus(tail, P(0, .285f, -.2f)), .096f, scarlet);
  visage(P(0, y + .173f - .18f * cut, .55f + .24f * cut), .279f, basalt);
}
static void censer(float t, float run, float cut) {
  float y = 1.099f + .125f * sinf(4 * t);
  band(P(0, y - .555f, 0), .68f, .08f, .081f, 3.67f, 7, scale);
  band(P(0, y - .084f, 0), .102f, .294f, .292f, 1, 7, scarlet);
  visage(P(0, y + .273f, .10f), .26f, basalt);
  for (int s = -1; s <= 1; s += 2) {
    float orbit = cosf(5 * t) * (.122f + run * .098f);
    Pt wing = P(.59f * s, y + .548f + orbit, -.12f);
    joint(P(0, y, 0), wing, .114f, basalt);
    for (int j = 0; j < 3; j++) {
      float q = j * .25f;
      Pt apex = plus(wing, P(s * (.542f - q * .7f), .255f - q, -.31f));
      spike(lerppt(wing, P(.138f * s, y, 0), q), apex, .129f,
            j == 0 ? scarlet : scale);
      spike(plus(wing, P(-q * s, -q, 0)),
            P((.875f - q * .53f) * s, y - .18f - q, -.38f), .147f, basalt);
    }
    Pt wand =
        P(s * (.53f - .32f * cut), y - .226f + .32f * cut, .34f + .39f * cut);
    joint(P(.175f * s, y, .036f), wand, .085f, basalt);
    jewel(wand, .12f, .35f, wrath);
    spike(P(s * .113f, y - .32f, 0), P(.28f * s, y - 1 + .15f * s, -.32f),
          .096f, scarlet);
  }
  jewel(P(0, y, .292f), .107f, .267f, wrath);
}
static void guardian(float t, float run, float cut) {
  float stride = run * sinf(6 * t), bob = .092f * fabsf(stride);
  band(P(0, .64f + bob, 0), 1.054f, .32f, .227f, 1.97f, 7, basalt);
  band(P(0, .848f + bob, 0), .114f, .414f, .36f, 1, 7, scale);
  band(P(0, 1.687f + bob, 0), .19f, .623f, .458f, .635f, 7, scale);
  for (int s = -1; s <= 1; s += 2) {
    Pt foot = P(.279f * s, .14f + .165f * fmaxf(0, run * s * cosf(6 * t)),
                s * stride * .295f);
    joint(P(s * .218f, .858f + bob, 0), foot, .23f, basalt);
    band(plus(foot, P(0, -.13f, 0)), .29f, .236f, .30f, .8f, 6, scale);
    Pt shoulder = P(s * .63f, 1.64f + bob, 0);
    Pt wrist = P(s * (.727f - .46f * cut), .884f + bob + .58f * cut,
                 .347f + .217f * s * stride + .61f * cut);
    shaft(shoulder, wrist, .18f, .253f, 7, basalt);
    band(plus(wrist, P(0, -.185f, 0)), .345f, .325f, .312f, 1, 6, scale);
    band(plus(wrist, P(0, -.066f, 0)), .094f, .341f, .335f, 1, 6, scarlet);
    band(plus(shoulder, P(0, -.082f, 0)), .302f, .379f, .443f, .663f, 6, scale);
    for (int i = -1; i <= 1; ++i) {
      spike(
          plus(shoulder, P(0, .13f, i * .207f)),
          plus(shoulder, P(.35f * s, .69f - fabsf((float)i) * .219f, i * .31f)),
          .132f, bone);
      joint(P(.46f * s, 1.392f + bob + .156f * i, .197f),
            P(.095f * s, 1.25f + bob + .165f * i, .442f), .067f, bone);
    }
  }
  visage(P(0, 1.897f + bob, .236f), .342f, basalt);
  jewel(P(0, 1.33f + bob, .443f), .18f, .546f, wrath);
}

static void tower(int kind, float t, float fire, int tier) {
  Color energy = kind == 4   ? C(255, 194, 58)
                 : kind == 5 ? glow
                             : C(214, 110, 255);
  Color body = kind == 4 ? gold : kind == 5 ? blue : C(107, 75, 157);
  // Alternating layers and radial buttresses keep the footing legible
  // through the changing view over the battlefield.
  band(P(0, 0, 0), .177f, .889f, .889f, .96f, 8, iron);
  band(P(0, .172f, 0), .067f, .851f, .851f, .9f, 8, gold);
  band(P(0, .236f, 0), .253f, .766f, .766f, .75f, 8, steel);
  band(P(0, .472f, 0), 1.226f, .49f, .49f, .62f, 8, iron);
  for (int i = 0; i < 6; i++) {
    float a = TAU_U * i / 6;
    joint(polar(.587f, .27f, a), polar(.368f, 1.22f, a), .117f, body);
    spike(polar(.374f, 1.11f, a), polar(.395f, 1.81f, a), .092f, gold);
    jewel(polar(.567f, .606f, a), .068f, .245f, energy);
  }
  for (int i = 0; i < tier && i < 5; i++)
    band(P(0, .671f + .151f * i, 0), .044f, .56f - .023f * i, .56f - .023f * i,
         .969f, 8, energy);
  band(P(0, 1.39f, 0), .231f, .375f, .375f, 1.49f, 8, body);
  band(P(0, 1.614f, 0), .098f, .603f, .603f, 1, 8, gold);
  band(P(0, 1.711f, 0), .074f, .531f, .531f, .89f, 8, energy);
  float y = 2.343f + .06f * sinf(3 * t) + fire * .14f;
  if (kind == 4) {
    Pt c = P(0, y, 0);
    wheel(c, .54f, .057f, 16, gold);
    wheel(c, .44f, .029f, 16, sun);
    jewel(c, .305f + .12f * fire, .724f, energy);
    for (int i = 0; i < 12; i++) {
      float a = i * TAU_U / 12 + t * .49f;
      Pt d = P(cosf(a), sinf(a), 0);
      spike(plus(c, mulpt(d, .529f)), plus(c, mulpt(d, i % 2 ? .714f : .9f)),
            .078f, i % 2 ? gold : sun);
    }
    for (int s = -1; s <= 1; s += 2) {
      Pt rim = P(s * .699f, y, .018f);
      joint(P(s * .27f, 1.66f, 0), rim, .119f, gold);
      jewel(rim, .086f, .24f, sun);
    }
  } else if (kind == 5) {
    jewel(P(0, y, 0), .314f, 1.613f, glow);
    for (int i = 0; i < 6; i++) {
      float a = i * TAU_U / 6 + t * .28f;
      Pt root = polar(.386f, 1.75f, a);
      Pt center = polar(.535f, 2.118f, a);
      Pt tip =
          polar(.675f + .247f * fire, y + .363f + .161f * cosf(2 * t + i), a);
      shaft(root, center, .071f, .171f, 5, blue);
      spike(center, tip, .174f, i % 2 ? C(126, 188, 255) : white);
    }
  } else {
    Pt core = P(0, y + .15f, 0);
    jewel(core, .256f + .093f * fire, .681f, energy);
    for (int i = 0; i < 3; i++) {
      float a = TAU_U * i / 3 - t * .857f;
      Pt knee = polar(.651f, 2.11f, a),
         knuckle = polar(.588f, 2.821f, a + .56f);
      Pt fang = polar(.298f, 3.24f, a + .762f);
      joint(polar(.411f, 1.766f, a - .293f), knee, .133f, body);
      joint(knee, knuckle, .121f, steel);
      spike(knuckle, fang, .134f, gold);
      jewel(knuckle, .111f, .29f, energy);
      Pt bolt = lerppt(core, knuckle, .47f);
      bolt.y += .124f * sinf(39 * t + i);
      joint(core, bolt, .023f + .032f * fire, energy);
      joint(bolt, knuckle, .026f + .036f * fire, energy);
    }
  }
}

// Ember dancer. Two separate scarf tails trail the turn of the shoulders.
static Pt ribbon(float f, float edge, int side, float t, float run, float cut) {
  float a = 4 * t - 6 * f + side;
  float w = .083f * (1 - .63f * f) * edge;
  return P(side * (.12f + f * .37f) + (.22f * sinf(a) - cut * .58f) * f + w,
           1.59f + (.21f * cosf(a) + .18f * run - .21f) * f + w * cosf(a),
           -.13f - f * (1.17f + .23f * side + .57f * run));
}

static void fireblade(Pt hand, int s, float t, float cut) {
  rlPushMatrix();
  rlTranslatef(hand.x, hand.y, hand.z);
  rlRotatef(s * (59 - 99 * cut), 0, 1, 0);
  rlRotatef(55 + 41 * cut + 4 * s * sinf(3 * t), 1, 0, 0);
  shaft(P(0, -.26f, 0), P(0, .18f, 0), .036f, .036f, 6, iron);
  jewel(P(0, -.23f, 0), .064f, .14f, gold);
  band(P(0, .13f, 0), .06f, .169f, .112f, .91f, 8, gold);
  jewel(P(0, .21f, .053f), .068f, .21f, sun);
  // The molten fuller follows the curved blade. Flames taper to a sharp tip.
  for (int i = 0; i < 7; i++) {
    float f = i / 7.f, n = (i + 1) / 7.f;
    Pt a = P(s * .244f * f * f, .18f + 1.19f * f, 0),
       b = P(s * .244f * n * n, .18f + 1.19f * n, 0);
    float w = .095f * (1 - f * f);
    loft(a, b, P(0, 0, .04f), P(w, 0, 0), i == 6 ? 0 : 1,
         (1 - n * n) / (1 - f * f), 4, 0, wrath);
    shaft(a, b, .043f, .043f * (1 - n * n), 5, sun);
    float fire = .17f + .079f * sinf(15 * t + i * 2 + s) + cut * .12f;
    spike(a, plus(a, P(s * fire, .225f, .042f * sinf(i + t * 5))), w * .82f,
          i % 2 ? C(255, 135, 35) : scarlet);
  }
  rlPopMatrix();
}

static void dancer(float t, float run, float cut) {
  float step = run * sinf(13 * t);
  for (int s = -1; s <= 1; s += 2) {
    Pt foot = P(s * (.24f + .09f * cut),
                .12f + run * fmaxf(0, s * cosf(13 * t)) * .21f,
                s * (.13f + .32f * step));
    Pt knee = P(s * .25f, .495f, .148f + s * .186f * step);
    joint(P(s * .148f, .88f, 0), knee, .148f, iron);
    shaft(knee, foot, .115f, .073f, 6, basalt);
    jewel(plus(knee, P(0, 0, .085f)), .106f, .25f, scarlet);
    band(foot, .07f, .11f, .105f, .92f, 7, gold);
    band(plus(foot, P(0, -.11f, .056f)), .117f, .117f, .19f, .78f, 6, iron);
  }
  rlPushMatrix();
  rlTranslatef(0, .02f * sinf(3 * t) + .055f * fabsf(step) - .067f * cut, 0);
  rlRotatef(5 * run + 4 * cut, 1, 0, 0);
  rlRotatef(9 * step + 17 * cut, 0, 1, 0);
  band(P(0, .85f, 0), .67f, .214f, .173f, 1.48f, 8, iron);
  for (int i = 0; i < 3; i++) {
    float y = 1.13f + .126f * i, r = .248f + .035f * i;
    band(P(0, y, 0), .117f, r, r * .78f, 1.13f, 8, i == 2 ? scarlet : basalt);
    band(P(0, y, 0), .024f, r + .01f, r * .81f, 1, 8, gold);
  }
  band(P(0, .95f, 0), .133f, .291f, .207f, 1, 8, scarlet);
  jewel(P(0, 1.016f, .205f), .082f, .18f, gold);
  band(P(0, 1.51f, 0), .159f, .321f, .281f, .82f, 8, scarlet);
  band(P(0, 1.636f, 0), .322f, .181f, .175f, 1.33f, 8, iron);
  band(P(0, 1.949f, 0), .159f, .247f, .24f, .26f, 8, iron);
  jewel(P(0, 1.791f, .193f), .108f, .26f, scarlet);
  jewel(P(0, 1.988f, .243f), .057f, .143f, sun);
  for (int s = -1; s <= 1; s += 2) {
    Pt temple = P(s * .19f, 1.95f, .104f), horn = P(s * .32f, 2.041f, .128f);
    joint(temple, horn, .096f, scarlet);
    spike(horn, P(s * .376f, 2.33f, .039f), .08f, gold);
    joint(P(0, 1.909f, .234f), temple, .05f, scarlet);
    spike(P(s * .048f, 1.862f, .248f), P(s * .189f, 1.91f, .164f), .031f, sun);
    spike(P(s * .105f, 1.748f, .177f), P(s * .097f, 1.817f, .248f), .031f,
          white);
    joint(P(s * .165f, 1.821f, .136f), P(s * .067f, 1.696f, .183f), .044f,
          gold);
    Pt elbow = P(s * .474f, 1.17f, -.097f + .25f * cut);
    Pt hand = P(s * (.56f - .24f * cut),
                1.095f + .098f * s * step + .198f * cut, .269f + .31f * cut);
    joint(P(s * .34f, 1.477f, 0), elbow, .12f, iron);
    joint(elbow, hand, .104f, scarlet);
    jewel(hand, .108f, .23f, iron);
    shaft(lerppt(elbow, hand, .64f), lerppt(elbow, hand, .81f), .11f, .105f, 6,
          gold);
    for (int i = 0; i < 3; i++) {
      Pt p = P(s * (.377f + .031f * i), 1.49f - .082f * i, 0);
      band(p, .104f, .181f, .18f, .69f, 7, i ? basalt : scarlet);
      band(p, .026f, .189f, .184f, .97f, 7, gold);
      joint(P(s * .239f, .988f - .074f * i, 0),
            P(s * (.397f + .043f * i), .81f - .094f * i, -.13f), .122f,
            i == 1 ? gold : basalt);
    }
    for (int i = 0; i < 10; i++) {
      float f = i * .1f, n = f + .1f;
      sheet(ribbon(f, -1, s, t, run, cut), ribbon(f, 1, s, t, run, cut),
            ribbon(n, 1, s, t, run, cut), ribbon(n, -1, s, t, run, cut),
            i == 8 ? gold : wrath);
    }
    fireblade(hand, s, t, cut);
  }
  rlPopMatrix();
}

static const Color amethyst = {120, 60, 199, 255}, moon = {219, 237, 255, 255},
                   iris = {216, 155, 255, 255}, night = {41, 28, 80, 255};

// A crescent of variable thickness opening to the upper right.
static void moon_staff(Pt hand, float t, float cast) {
  rlPushMatrix();
  rlTranslatef(hand.x, hand.y, hand.z);
  rlRotatef(13 + 4 * sinf(t * 2), 0, 0, 1);
  rlRotatef(48 * cast, 1, 0, 0);
  shaft(P(0, -1, 0), P(0, .68f, 0), .032f, .048f, 7, night);
  for (int i = -1; i <= 1; i++) {
    band(P(0, .62f * i - .074f, 0), .154f, .057f, .057f, 1, 7, moon);
    band(P(0, .62f * i - .031f, 0), .07f, .067f, .067f, .86f, 7, amethyst);
  }
  jewel(P(0, -1, 0), .079f, .225f, iris);
  Pt centre = P(0, .959f, 0);
  for (int i = 0; i < 16; i++) {
    float f = i / 16.f, n = (i + 1) / 16.f, a = 1.553f + 4.86f * f,
          b = 1.553f + 4.86f * n;
    Pt start = plus(centre, P(.302f * cosf(a), .302f * sinf(a), 0));
    Pt end = plus(centre, P(.302f * cosf(b), .302f * sinf(b), 0));
    shaft(start, end, .008f + .069f * sinf(PI * f),
          .008f + .069f * sinf(PI * n), 6, moon);
  }
  jewel(plus(centre, P(.037f, .034f * sinf(4 * t), 0)), .108f + .057f * cast,
        .297f, iris);
  for (int i = 0; i < 3; i++) {
    float a = t * 3 + i * TAU_U / 3;
    jewel(plus(centre, polar(.178f, .12f * cosf(a), a)), .028f, .082f, glow);
  }
  rlPopMatrix();
}

static Pt hem(int i, float f, int layer, float t, float run, float cast) {
  float a = i * TAU_U / 24, r = .197f + (.31f + .044f * layer) * f;
  float ripple = sinf(a * 3 - 4 * t);
  r += f * (.049f * ripple + .106f * cast + .048f * (i % 2));
  float y = 1.19f - f * (.87f - .213f * layer + .094f * (i % 2) +
                         .053f * ripple - .092f * cosf(a));
  return plus(polar(r, y, a), P(0, 0, -run * f * f * .54f));
}

static void witch(float t, float run, float cast) {
  rlPushMatrix();
  rlTranslatef(0, .058f * sinf(t * 3) + .063f * cast, 0);
  rlRotatef(6 * run, 1, 0, 0);
  for (int s = -1; s <= 1; s += 2) {
    Pt foot =
        P(s * .119f, .184f + .044f * s * cosf(t * 3), s * .132f - .21f * run);
    joint(P(s * .13f, .713f, 0), foot, .095f, night);
    spike(foot, plus(foot, P(0, -.105f, .177f)), .093f, amethyst);
    band(foot, .045f, .095f, .096f, 1, 6, moon);
  }
  // Scalloped skirts with alternating star points and embroidered borders.
  for (int k = 0; k < 3; k++) {
    for (int i = 0; i < 24; i++) {
      Pt a = hem(i, 0, k, t, run, cast), b = hem(i + 1, 0, k, t, run, cast);
      Pt c = hem(i + 1, .925f, k, t, run, cast),
         d = hem(i, .925f, k, t, run, cast);
      Pt e = hem(i + 1, 1, k, t, run, cast), f = hem(i, 1, k, t, run, cast);
      sheet(a, b, c, d, k == 1 ? amethyst : night);
      sheet(d, c, e, f, k == 1 ? iris : moon);
      if (i % 4 == 1)
        jewel(f, .03f, .102f, k == 2 ? glow : iris);
    }
  }
  band(P(0, 1.09f, 0), .347f, .177f, .154f, 1.61f, 8, night);
  band(P(0, 1.096f, 0), .069f, .22f, .18f, 1, 8, moon);
  band(P(0, 1.346f, 0), .162f, .392f, .294f, .52f, 10, amethyst);
  band(P(0, 1.33f, 0), .03f, .411f, .317f, .95f, 10, moon);
  jewel(P(0, 1.379f, .29f), .098f, .237f, moon);
  jewel(P(0, 1.381f, .355f), .057f, .144f, glow);
  band(P(0, 1.476f, 0), .31f, .145f, .163f, 1.49f, 9, iron);
  for (int i = -3; i <= 3; i++) {
    float a = i * .44f + PI;
    Pt strand = polar(.22f, 1.688f, a);
    Pt point = polar(.39f, .943f + .121f * cosf(i * 4 + t), a);
    point.z -= .17f + .28f * run;
    spike(strand, point, .122f, i % 2 ? moon : C(173, 152, 223));
  }
  for (int s = -1; s <= 1; s += 2) {
    jewel(P(s * .084f, 1.614f, .167f), .034f, .084f, glow);
    spike(P(s * .18f, 1.727f, .124f), P(s * .215f, 1.372f, .197f), .075f, moon);
    Pt elbow = P(s * .394f, 1.122f, .021f);
    Pt hand =
        P(s * (.571f + .105f * cast),
          1.158f + .074f * s * sinf(3 * t) + cast * .16f, .261f + .272f * cast);
    joint(P(s * .312f, 1.411f, 0), elbow, .118f, night);
    shaft(elbow, hand, .106f, .157f, 8, amethyst);
    shaft(lerppt(elbow, hand, .84f), hand, .158f, .167f, 8, moon);
    jewel(hand, .102f, .21f, iron);
    if (s < 0)
      moon_staff(hand, t, cast);
    else {
      Pt orb = plus(hand, P(0, .242f + .047f * cosf(5 * t), .045f));
      jewel(orb, .104f + cast * .085f, .297f, glow);
      wheel(orb, .18f + .056f * cast, .014f, 12, iris);
    }
  }
  // Tilted curled hat with a luminous constellation on the brim.
  rlPushMatrix();
  rlTranslatef(0, 1.726f, 0);
  rlRotatef(-6 + 3 * sinf(2 * t), 0, 0, 1);
  rlRotatef(-9, 1, 0, 0);
  band(P(0, 0, 0), .032f, .71f, .64f, 1, 20, moon);
  band(P(0, .03f, 0), .083f, .709f, .64f, .42f, 20, night);
  band(P(0, .11f, 0), .104f, .328f, .3f, .87f, 12, amethyst);
  band(P(0, .203f, 0), .025f, .295f, .27f, .97f, 12, moon);
  loft(P(0, .223f, 0), P(.067f, .498f, -.035f), P(0, 0, .26f), P(.288f, 0, 0),
       .52f, .52f, 12, 0, night);
  joint(P(.067f, .489f, -.031f), P(.23f, .613f, -.1f), .144f, night);
  spike(P(.224f, .611f, -.1f), P(.508f, .489f, -.143f), .117f, amethyst);
  jewel(P(.507f, .466f, -.144f), .047f, .134f, glow);
  for (int i = 0; i < 8; i++)
    jewel(polar(.491f, .081f, i * TAU_U / 8), .037f, .081f, iris);
  jewel(P(0, .184f, .302f), .092f, .224f, moon);
  jewel(P(0, .184f, .368f), .044f, .13f, iris);
  rlPopMatrix();
  rlPopMatrix();
}

void draw_unit(Vector3 pos, int type, float yaw, float t, float move,
               float attack, float hit, int tier) {
  rlPushMatrix();
  rlTranslatef(pos.x, pos.y, pos.z);
  rlRotatef(yaw * RAD2DEG, 0, 1, 0);
  if (type < 4 || type == 7 || type == 8) {
    rlRotatef(-hit * 10, 1, 0, 0);
    rlTranslatef(0, 0, attack * .113f);
  }
  rlBegin(RL_TRIANGLES);
  if (type == 0)
    paladin(t, move, attack, hit, tier);
  else if (type == 1)
    flayer(t, move, attack);
  else if (type == 2)
    censer(t, move, attack);
  else if (type == 3)
    guardian(t, move, attack);
  else if (type == 7)
    dancer(t, move, attack);
  else if (type == 8)
    witch(t, move, attack);
  else if (type >= 4 && type <= 6)
    tower(type, t, attack, tier);
  if (hit > .01f) {
    float h = type == 1 ? .65f : type == 2 ? 1.1f : type == 3 ? 1.41f : 1.28f;
    for (int i = 0; i < 6; i++) {
      float a = i * TAU_U / 6;
      spike(polar(.38f, h, a),
            polar(.45f + hit * .54f, h + .38f * sinf(i * 2.f), a), hit * .067f,
            sun);
    }
  }
  rlEnd();
  rlPopMatrix();
}
#undef TAU_U
#undef P
#undef C
