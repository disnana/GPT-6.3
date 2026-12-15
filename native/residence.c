#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(ja, en) (english ? (en) : (ja))
#define OAK 0xbc8458ffu
#define WALNUT 0x654335ffu
#define ASH 0xf5dfc0ffu
#define IRON 0x212934ffu
#define BRASS 0xd49b52ffu
#define AMBER 0xffb765feu
#define LAMP 0x8edee4feu
#define INK 0x07172ae2u
#define GOLD 0xffcb86ffu
#define TEXT 0xe8f1faffu

// The old station pose and page are suspended for the duration of a visit.
// No unrelated ship, save or campaign state is advanced while at home.
enum { NIGHT = 1, SHOW_RECORD = 2, BENCH = 4, DIMMED = 8 };
enum { EXIT, BED, AWARDS, WORKSHOP, LIGHTS };
typedef struct {
    float x, z;
    const char *ja, *en;
} Fixture;
static const Fixture fixtures[] = {{0, -4.36f, "外に出る", "Leave house"},
                                   {-3.3f, -2.58f, "夜まで休む", "Rest until night"},
                                   {4.55f, 1.65f, "勲章と航行記録", "Medals and log"},
                                   {4.2f, -2.35f, "ドライブ工房を試運転", "Test drive bench"},
                                   {-4.36f, 1.8f, "照明を切り替える", "Toggle lights"}};

static int focus(const App *a) {
    const Walk *w = &a->walk;
    float best = 2.15f;
    int selected = -1;
    for (int i = 0; i < (int)SDL_arraysize(fixtures); i++) {
        if (i == WORKSHOP && a->p.estate < 3)
            continue;
        float x = fixtures[i].x - w->x, z = fixtures[i].z - w->z;
        float d = hypotf(x, z);
        if (d < best && x * sinf(w->yaw) + z * cosf(w->yaw) > .52f * d) {
            best = d;
            selected = i;
        }
    }
    return selected;
}

void residence_enter(App *a) {
    if (a->residence || a->op != 6 || a->option || a->p.estate < 2)
        return;
    a->before_inspection = a->walk;
    a->walk = (Walk){.z = -2.65f, .pitch = -.125f};
    a->column = a->page;
    a->page = HOME;
    a->op = 0;
    a->residence = true;
    a->notice_until = 0;
    a->entered = a->time;
    audio_event(SOUND_HATCH);
}

void residence_key(App *a, SDL_Keycode key) {
    if (!a->residence)
        return;
    int id = focus(a);
    if (key == SDLK_ESCAPE || key == SDLK_h || (key == SDLK_e && id == EXIT)) {
        a->residence = false;
        a->walk = a->before_inspection;
        a->page = a->column;
        open_ops(a, 6);
        a->cursor = 1;
        audio_event(SOUND_SEAL);
    } else if (key == SDLK_e && id >= 0) {
        if (id == BED) {
            a->option ^= NIGHT;
            a->entered = a->time;
            a->walk.yaw = 0;
            a->walk.pitch = -.08f;
            audio_event(SOUND_PANEL);
        } else if (id == AWARDS) {
            a->option ^= SHOW_RECORD;
            audio_event(SOUND_PANEL);
        } else if (id == WORKSHOP) {
            a->option ^= BENCH;
            audio_event(a->option & BENCH ? SOUND_DEPLOY : SOUND_RETRACT);
        } else {
            a->option ^= DIMMED;
            audio_event(SOUND_ROCKER);
        }
    }
}

// Furniture footprints include shoulder clearance. Test the axes separately
// to slide along the bed and shelves without snapping to a fixed path.
static bool clear(float x, float z) {
    return fabsf(x) < 4.6f && fabsf(z) < 4.08f && !(x < -1.78f && z < -1.06f) &&
           !(x < -3.29f && z > -.3f && z < 3.74f) && !(x > -2.65f && x < -1.02f && z > .33f && z < 3.02f) &&
           !(x > 3.85f && z > -.26f && z < 3.51f) && !(x > 3.26f && z < -.9f) &&
           !(x > 2.69f && x < 3.94f && z > 2.88f);
}

void residence_step(App *a, float dx, float dy, float forward, float strafe, float dt) {
    Walk *w = &a->walk;
    float gain = .0013f + .0003f * SDL_clamp(a->p.sensitivity, 1, 10);
    w->yaw = remainderf(w->yaw + dx * gain, 6.2831853f);
    w->pitch = SDL_clamp(w->pitch - dy * gain, -1.28f, 1.28f);
    float s = sinf(w->yaw), c = cosf(w->yaw);
    float speed = (w->sprint ? 4.45f : 2.5f) / fmaxf(1, hypotf(forward, strafe));
    while (dt > 0) {
        float step = fminf(dt, 1.f / 60);
        float x = w->x + (s * forward + c * strafe) * speed * step;
        float z = w->z + (c * forward - s * strafe) * speed * step;
        if (!clear(x, w->z))
            x = w->x;
        if (!clear(x, z))
            z = w->z;
        w->stride += hypotf(x - w->x, z - w->z);
        if (w->stride >= .83f) {
            audio_event(w->left_foot ? SOUND_PORT_L : SOUND_PORT_R);
            w->left_foot = !w->left_foot;
            w->stride -= .83f;
        }
        w->x = x;
        w->z = z;
        dt -= step;
    }
    if (focus(a) != AWARDS)
        a->option &= ~SHOW_RECORD;
}

static Color mix_rgb(Color from, Color to, float t) {
    Color result = 255;
    for (int k = 8; k <= 24; k += 8) {
        float a = (from >> k) & 255, b = (to >> k) & 255;
        result |= (Color)(a + (b - a) * SDL_clamp(t, 0, 1)) << k;
    }
    return result;
}

// Project distant celestial bodies at infinity. The shoreline, ferry and
// closer water highlights use world positions for walking parallax.
static void sky(const App *a, bool night) {
    float pitch = a->walk.pitch, f = a->g.focal > 0 ? a->g.focal : 730;
    float horizon = 450 + f * tanf(pitch);
    for (int y = 0; y < 900; y += 3) {
        float alt = (horizon - y) / f;
        Color tone = alt > 0 ? mix_rgb(night ? 0x506396ff : 0xffad86ff, night ? 0x090e30ff : 0x214477ff,
                                       sqrtf(alt * 2.6f))
                             : mix_rgb(night ? 0x354a70ff : 0x7c9aadff, 0x112d41ff, -alt * 2.2f);
        box(0, y, 1600, 3, tone);
    }
    float c = cosf(pitch), s = sinf(pitch);
    for (int i = 0; i < (night ? 165 : 1); ++i) {
        float yaw = (i ? i * 2.4f : night ? .16f : -.155f) - a->walk.yaw;
        float h = i ? .02f + (i * 53 % 87) * .009f : .081f;
        float z = cosf(yaw) * c + h * s;
        if (z < .28f)
            continue;
        float x = 800 + f * sinf(yaw) / z, y = 450 - f * (h * c - cosf(yaw) * s) / z;
        if (i) {
            disk(x, y, 1 + (i % 4) * .28f, 0xdaf2ffc4);
        } else {
            glow(x, y, f * .28f, night ? 0x96caffaf : 0xff8d42eb);
            disk(x, y, f * .047f / z, night ? 0xecfcffff : 0xffebaeff);
        }
    }
}

static void coast(float t, bool night) {
    for (int layer = 0; layer < 3; ++layer) {
        float z = 240 - layer * 62;
        Color c = (Color[]){0x605470ff, 0x334567ff, 0x1d344fff}[layer];
        float last = 0;
        for (int i = -80; i <= 80; ++i) {
            float x = i * .06f;
            float h = (sinf(x * 5 + layer) * .024f + sinf(x * 17) * .009f + .047f) *
                      fminf(1, fabsf(x + .2f) * 2.5f);
            float top = h * z - 2 - layer;
            room_hull_face((Vec){(x - .06f) * z, last, z}, (Vec){x * z, top, z}, (Vec){x * z, -7, z},
                           (Vec){(x - .06f) * z, -7, z}, night ? mix_rgb(c, IRON, .64f) : c);
            last = top;
        }
    }
    for (int i = 0; i < 140; ++i) {
        float z = 11 + (i * 23 % 91), x = ((i * 71 % 143) - 71) * .021f * z;
        float shift = sinf(.78f * t + i) * .37f;
        room_box(x + shift, -6, z, z * .055f, .055f, .19f, night ? 0x36506cff : 0x90becdff);
        if (i % 2)
            room_box((night ? .16f : -.155f) * z + 2 * shift, -5.94f, z, .045f * z, .09f, .2f,
                     night ? 0xacdcfffe : AMBER);
    }
    for (int i = 0; i < 14; ++i) {
        float h = 3 + (i * 17 % 7);
        room_box(24 + i * 3, -6 + h / 2, 82, 2.8f, h, 5, 0x283955ff);
        room_box(24 + i * 3, h - 7, 79.4f, 2, .24f, .3f, i % 3 ? AMBER : LAMP);
    }
    float x = fmodf(t * 1.53f, 96) - 48;
    room_box(x, -5.8f, 45, 6, .7f, 1.7f, IRON);
    room_box(x, -5.25f, 45, 4.2f, .7f, 1.3f, ASH);
    room_box(x, -5.18f, 44.3f, 3.8f, .23f, .18f, AMBER);
    room_box(x - .6f, -4.4f, 45, .12f, 1.3f, .16f, IRON);
}

static void loft(Color light) {
    room_box(0, -.11f, 0, 10, .16f, 9, WALNUT);
    room_box(0, 3.8f, 0, 10, .18f, 9, ASH);
    room_box(0, 1.85f, -4.52f, 10, 3.8f, .14f, 0xe6cdaeFF);
    for (int i = -12; i <= 12; i++) {
        room_box(i * .4f, -.03f, 0, .394f, .06f, 9, i % 3 ? OAK : 0xb78052ff);
        room_box(i * .4f, 3.68f, 0, .37f, .1f, 9, 0x8e6045ff);
    }
    for (int j = -2; j <= 2; j++) {
        room_box(0, 3.53f, j * 2, 10, .23f, .21f, WALNUT);
        room_box(0, 3.402f, j * 2, 6.8f, .036f, .055f, light);
    }
    for (int s = -1; s <= 1; s += 2) {
        room_box(s * 5, 1.84f, 0, .18f, 3.8f, 9, 0xf3dab9ff);
        room_box(s * 4.88f, .18f, 0, .16f, .36f, 9, WALNUT);
        room_box(s * 4.88f, 3.39f, 0, .22f, .35f, 9, WALNUT);
        for (int i = 0; i < 8; i++)
            room_box(s * (4.87f - i * .105f), 1.8f, 4.32f, .074f, 3.6f, .15f + i * .025f,
                     i % 2 ? OAK : WALNUT);
        room_box(s * 1.78f, 1.86f, 4.45f, .075f, 3.74f, .11f, IRON);
        room_box(s * .8f, 1.3f, -4.36f, .13f, 2.6f, .22f, WALNUT);
    }
    room_box(0, .21f, 4.45f, 10, .42f, .2f, WALNUT);
    room_box(0, .425f, 4.37f, 10, .075f, .41f, OAK);
    room_box(0, 3.19f, 4.45f, 10, .08f, .15f, IRON);
    room_box(0, 1.31f, -4.39f, 1.49f, 2.62f, .18f, IRON);
    for (int j = 0; j < 9; j++)
        room_box(0, .15f + j * .28f, -4.29f, 1.42f, .262f, .045f, OAK);
    room_box(.55f, 1.27f, -4.20f, .05f, .56f, .12f, BRASS);
    room_box(-.82f, 1.56f, -4.22f, .055f, .4f, .04f, LAMP);
    // Linen sleeping alcove and a slatted privacy screen.
    room_box(-3.4f, .26f, -2.78f, 2.37f, .47f, 2.48f, WALNUT);
    room_box(-3.4f, .55f, -2.78f, 2.29f, .22f, 2.42f, ASH);
    room_box(-3.4f, .7f, -2.48f, 2.31f, .17f, 1.79f, 0x456978ff);
    room_box(-3.4f, .81f, -1.96f, 2.33f, .06f, .57f, 0xbd6745ff);
    room_box(-3.4f, .86f, -4.16f, 2.8f, 1.72f, .19f, WALNUT);
    for (int i = 0; i < 2; i++)
        room_box(-3.92f + i * 1.04f, .76f, -3.67f, .96f, .21f, .56f, ASH);
    for (int i = 0; i < 10; i++)
        room_box(-4.78f + i * .14f, 1.8f, -1.34f, .069f, 3.6f, .16f, OAK);
    room_box(-3.4f, 1.64f, -4.03f, 2.59f, .035f, .041f, light);
    // A window planter with staggered, two-tone fronds.
    room_box(3.32f, .37f, 3.56f, .58f, .74f, .58f, 0xe1c9a7ff);
    room_box(3.32f, .69f, 3.56f, .6f, .055f, .6f, BRASS);
    room_box(3.32f, .74f, 3.56f, .49f, .03f, .49f, WALNUT);
    for (int i = 0; i < 18; i++) {
        float u = cosf(i * 2.4f), v = sinf(i * 2.4f);
        float r = .74f - .034f * i;
        Vec base = {3.32f, .74f, 3.56f};
        Vec tip = {base.x + r * u, 1.12f + .056f * i, base.z + r * v};
        Vec spine = {base.x + r * u * .49f, tip.y - .08f, base.z + r * v * .49f};
        for (int side = -1; side <= 1; side += 2) {
            Vec edge = {spine.x + v * side * .132f, spine.y - .09f, spine.z - u * side * .132f};
            room_hull_face(base, edge, tip, spine, side > 0 ? 0x448c61ff : 0x255846ff);
        }
    }
    room_box(.8f, .012f, -.4f, 1.8f, .022f, 4.58f, 0x944a38ff);
    for (int i = -1; i <= 1; i += 2) {
        room_box(.8f + i * .78f, .026f, -.4f, .038f, .005f, 4.44f, ASH);
        for (int j = 0; j < 4; j++)
            room_box(.8f, .027f, -.4f + i * (2.13f - .066f * j), 1.62f, .006f, .029f, j == 1 ? ASH : BRASS);
    }
    // Lounge, woven rug, cushions and reading lamp.
    room_box(-2.6f, .015f, 1.71f, 4.2f, .03f, 3.6f, 0x325166ff);
    for (int i = 0; i < 3; i++)
        for (int sign = -1; sign <= 1; sign += 2)
            room_box(-2.6f, .035f, 1.71f + sign * (1.7f - i * .071f), 4.12f, .009f, .02f, ASH);
    room_box(-4.22f, .29f, 1.71f, 1.12f, .42f, 3.13f, WALNUT);
    room_box(-4.64f, .75f, 1.71f, .3f, 1.07f, 3.17f, 0x2a5a65ff);
    for (int j = 0; j < 3; j++) {
        room_box(-4.07f, .52f, .73f + j * .98f, .93f, .24f, .95f, 0x508192ff);
        room_box(-4.34f, .86f, .73f + j * .98f, .27f, .52f, .78f, j == 1 ? ASH : 0xd07647ff);
    }
    room_box(-4.79f, 1.64f, 1.8f, .12f, .25f, .26f, IRON);
    room_box(-4.71f, 1.64f, 1.8f, .06f, .12f, .15f, light);
    room_box(-1.85f, .26f, 1.68f, .7f, .44f, 1.44f, IRON);
    room_box(-1.85f, .505f, 1.68f, 1.01f, .086f, 1.94f, OAK);
    for (int i = 0; i < 3; i++)
        room_box(-1.76f, .58f + i * .055f, 1.26f, .36f, .051f, .49f, i == 1 ? ASH : 0x436074ff);
    room_box(-1.85f, .64f, 2.21f, .22f, .22f, .22f, 0x627d76ff);
    for (int i = -3; i <= 3; i++)
        angled_box((Vec){-1.85f + i * .036f, .85f, 2.21f}, (Vec){.047f, .29f, .059f}, 0, 0, -i * .37f,
                   0x398964ff);
    for (int i = 0; i < 3; i++) {
        float y = 2.53f + .27f * (i % 2);
        room_box(-1.85f, (3.65f + y) * .5f, 1 + i * .67f, .022f, 3.65f - y, .022f, IRON);
        room_box(-1.85f, y, 1 + i * .67f, .32f, .17f, .32f, BRASS);
        room_box(-1.85f, y - .11f, 1 + i * .67f, .26f, .08f, .26f, light);
    }
}

static void exhibits(const App *a) {
    room_box(4.74f, 1.45f, 1.67f, .38f, 2.9f, 3.12f, WALNUT);
    room_box(4.52f, 1.65f, 1.67f, .1f, 2.18f, 2.98f, IRON);
    for (int row = 0; row < 3; row++) {
        float y = .65f + row * .69f;
        room_box(4.48f, y, 1.67f, .55f, .098f, 3.12f, OAK);
        room_box(4.3f, y + .58f, 1.67f, .049f, .033f, 2.97f, AMBER);
        for (int j = 0; j < 5; j++) {
            float z = .52f + j * .57f;
            bool won = a->p.medals[j] & (1 << row), trophy = a->p.trophies[j] & (1 << row);
            room_box(4.35f, y + .09f, z, .26f, .11f, .36f, 0x344359ff);
            room_box(4.21f, y + .09f, z, .036f, .044f, .22f, trophy ? AMBER : won ? LAMP : WALNUT);
            if (won || trophy) {
                Color metal = trophy ? BRASS : ASH;
                room_box(4.35f, y + .21f, z, .094f, .19f, .09f, metal);
                angled_box((Vec){4.35f, y + .34f, z}, (Vec){.14f, .21f, .21f}, 0, .7854f, 0, metal);
            }
        }
    }
    room_box(4.35f, .42f, -2.39f, .93f, .84f, 2.63f, WALNUT);
    room_box(4.28f, .87f, -2.39f, 1.16f, .1f, 2.78f, OAK);
    if (a->p.estate < 3) {
        for (int i = 0; i < 12; i++)
            room_box(4.31f, 1.13f, -2.83f + i * .105f, .45f, .41f + .04f * (i % 3), .096f,
                     i % 3 ? ASH : IRON);
        return;
    }
    room_box(4.79f, 1.67f, -2.36f, .18f, 1.46f, 2.46f, IRON);
    room_box(4.49f, 1.67f, -2.36f, .43f, .95f, .95f, 0x46596eff);
    bool running = a->option & BENCH;
    for (int i = 0; i < 24; i++) {
        float t = i * .2617994f + (running ? a->time : 0);
        angled_box((Vec){4.18f, 1.67f + .53f * cosf(t), -2.36f + .53f * sinf(t)}, (Vec){.28f, .22f, .117f}, 0,
                   -t, 0,
                   running ? (i % 4 ? LAMP : AMBER)
                   : i % 4 ? BRASS
                           : ASH);
    }
    room_box(4.18f, 1.67f, -2.36f, .28f, .39f, .39f, running ? LAMP : IRON);
    room_box(3.92f, .98f, -2.36f, .23f, .1f, 1.43f, IRON);
    for (int i = 0; i < 8; i++)
        room_box(3.9f, 1.05f, -2.91f + .16f * i, .14f, .053f, .12f, running ? LAMP : AMBER);
}

static void label(float y, int size, Color c, const char *s) {
    text(800 - measure(size, s) * .5f, y, size, c, s);
}

void residence_draw(App *a) {
    bool night = a->option & NIGHT;
    sky(a, night);
    room_begin(a, false);
    coast(a->time, night);
    loft(a->option & DIMMED ? IRON : AMBER);
    exhibits(a);
    room_end();
    box(46, 42, 322, 75, INK);
    box(46, 42, 3, 75, GOLD);
    text(68, 51, 23, TEXT, L("岬の我が家", "Cape Nera"));
    text(68, 84, 16, GOLD, night ? "N - 07    /    NIGHT" : "N - 07    /    SUNSET");
    ring(800, 450, 5, 1.5f, TEXT);
    int id = focus(a);
    if (id >= 0) {
        const char *hint = L(fixtures[id].ja, fixtures[id].en);
        if (id == BED && night)
            hint = L("夕方まで休む", "Rest until evening");
        if (id == WORKSHOP && (a->option & BENCH))
            hint = L("試運転を終了", "Stop drive test");
        if (id == AWARDS && (a->option & SHOW_RECORD)) {
            hint = L("記録を閉じる", "Close log");
            box(500, 230, 600, 181, INK);
            label(249, 24, GOLD, L("航行記録", "Pilot log"));
            char s[128];
            snprintf(s, sizeof s,
                     L("信用 %d    賞金受取 %d 件    納品 %d 件", "REP %d    Bounties %d    Deliveries %d"),
                     a->p.rep, a->p.claims, a->p.trips);
            label(303, 21, TEXT, s);
            label(354, 18, GOLD,
                  L("銀  作戦制覇      金  ボス撃破", "Silver  Missions     Gold  Boss victories"));
        }
        if (id == WORKSHOP && (a->option & BENCH)) {
            box(553, 594, 494, 47, INK);
            label(606, 19, TEXT, L("超光速充填    0.7 秒   →   0.4 秒", "Drive spool    0.7 s   >   0.4 s"));
        }
        char msg[128];
        snprintf(msg, sizeof msg, "E    /    %s", hint);
        box(540, 675, 520, 54, INK);
        label(687, 22, GOLD, msg);
    }
    box(370, 821, 860, 47, INK);
    label(832, 19, TEXT,
          L("WASD  移動      E / 左クリック  使用      H / ESC  外に出る",
            "WASD  Move      E / Click  Use      H / ESC  Leave house"));
}

int residence_test(void) {
    App a = {.preview = true,
             .op = 6,
             .page = FLIGHT,
             .walk = {.active = true, .station = true, .x = 6, .yaw = 1}};
    homestead_key(&a, SDLK_h);
    if (a.residence)
        return 1;
    a.p.estate = 2;
    if (!homestead_tap(&a, 998, 799) || !a.residence || a.walk.active || a.page != HOME || a.op)
        return 1;
    residence_step(&a, 0, 0, 0, -1, 2);
    a.walk.yaw = -1.57f;
    residence_key(&a, SDLK_e);
    if (!(a.option & NIGHT) || a.walk.x < -1.79f)
        return 1;
    a.walk = (Walk){.x = 3, .z = -2.4f, .yaw = 1.57f};
    residence_key(&a, SDLK_e);
    if (a.option & BENCH)
        return 1;
    a.p.estate = 3;
    residence_key(&a, SDLK_e);
    if (!(a.option & BENCH))
        return 1;
    a.walk.z = 1.6f;
    residence_key(&a, SDLK_e);
    if (!(a.option & SHOW_RECORD))
        return 1;
    a.walk = (Walk){.z = -3, .yaw = 3.14f};
    residence_key(&a, SDLK_e);
    return a.residence || a.op != 6 || a.page != FLIGHT || a.option || !a.walk.active || !a.walk.station ||
           a.walk.x != 6 || a.walk.yaw != 1;
}
