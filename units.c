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

void draw_unit(Vector3 pos, int type, float yaw, float t, float move,
               float attack, float hit, int tier) {
  rlPushMatrix();
  rlTranslatef(pos.x, pos.y, pos.z);
  rlRotatef(yaw * RAD2DEG, 0, 1, 0);
  if (type < 4) {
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
  else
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
