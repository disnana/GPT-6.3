#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(ja, en) (english ? (en) : (ja))
#define STEEL 0x445765ffu
#define SHADOW 0x101b28ffu
#define BONE 0xdeddd0ffu
#define MELON 0xff9361feu
#define HONEY 0xffda87feu
#define CORAL 0xb64139ffu
#define CYAN 0x79f4fcfeu
#define TAU 6.283185307f

// The stall fits the wall bay between the guild and the observation glass.
// Local u runs along the counter, d is the inset from the station wall.
static const float stall_z = 9.12f;
static void fixture(float u, float y, float d, float width, float height, float depth, Color c) {
    room_box(-8 + d, y, stall_z + u, depth, height, width, c);
}
static void canteen(float t) {
    fixture(0, 1.72f, .1f, 2.68f, 3.44f, .20f, SHADOW);
    fixture(0, .47f, .36f, 2.68f, .94f, .72f, CORAL);
    fixture(0, .54f, .73f, 2.57f, .54f, .03f, SHADOW);
    fixture(0, .95f, .44f, 2.82f, .12f, .88f, STEEL);
    fixture(0, .87f, .76f, 2.60f, .04f, .035f, HONEY);
    fixture(0, 2.87f, .45f, 2.8f, .50f, .90f, CORAL);
    fixture(0, 2.85f, .919f, 2.10f, .39f, .045f, SHADOW);
    fixture(0, 3.15f, .48f, 2.87f, .13f, .96f, STEEL);
    fixture(0, 2.60f, .53f, 2.65f, .042f, .60f, HONEY);
    room_sign(-7.03f, 2.865f, stall_z, L("夜明け食堂  /  補給所", "DAWN  /  FOOD & SUPPLY"), HONEY);
    for (int i = -5; i <= 5; i++)
        fixture(i * .227f, .54f, .76f, .093f, .37f, .012f, i % 3 ? STEEL : MELON);
    // Slatted lanterns and stacked, color-coded supply lockers.
    for (int s = -1; s <= 1; s += 2) {
        fixture(s * 1.29f, 1.8f, .43f, .10f, 1.66f, .42f, CORAL);
        fixture(s * 1.15f, 2.49f, .74f, .025f, .28f, .025f, STEEL);
        for (int j = 0; j < 7; ++j)
            fixture(s * 1.15f, 2.09f + j * .055f, .74f, .24f - .01f * (j - 3) * (j - 3), .046f, .21f,
                    j == 0 || j == 6 ? CORAL : HONEY);
        for (int j = 0; j < 3; ++j) {
            Color c = (Color[]){MELON, CYAN, HONEY}[j];
            float y = 1.15f + .3f * j;
            fixture(s * .863f, y, .357f, .56f, .27f, .30f, STEEL);
            fixture(s * .863f, y, .516f, .42f, .19f, .025f, SHADOW);
            fixture(s * .863f, y, .535f, .25f, .045f, .012f, c);
        }
        // Bento trays on the counter.
        fixture(s * .57f, 1.034f, .689f, .32f, .045f, .24f, BONE);
        for (int j = -1; j <= 1; ++j)
            fixture(s * .57f + j * .09f, 1.076f, .70f, .076f, .055f, .153f, j ? CORAL : HONEY);
    }
    // The galley attendant swivels within the serving hatch.
    float y = 1.69f + .036f * sinf(t * 2.2f), u = .111f * sinf(t);
    fixture(u, 1.38f, .46f, .28f, .43f, .29f, BONE);
    fixture(u, 1.37f, .628f, .24f, .32f, .05f, CORAL);
    fixture(u, y, .48f, .48f, .37f, .35f, BONE);
    fixture(u, y, .672f, .428f, .22f, .046f, SHADOW);
    fixture(u, y + .23f, .47f, .38f, .12f, .33f, BONE);
    fixture(u, y + .307f, .47f, .50f, .088f, .36f, BONE);
    for (int s = -1; s <= 1; s += 2) {
        fixture(u + s * .092f, y, .70f, .048f, cosf(1.38f * t) > .99f ? .014f : .095f, .012f, CYAN);
        fixture(u + s * .22f, 1.37f + .052f * sinf(3 * t + s), .57f, .124f, .185f, .197f, STEEL);
    }
}

// A pair of offset loops keeps the center aisle and all six counters clear.
// Swing and heel lift scale with local walking speed, including at each bend.
static void commuter(const App *a, int id) {
    float side = (id & 1) ? 1 : -1;
    float phase = a->time * (side > 0 ? .162f : .175f) + (id >= 2 ? .5f * TAU : 0) + side * .66f;
    float q = cosf(phase), r = sinf(phase);
    float x = side * 3.36f + 1.03f * q, z = 7.32f * r - .32f;
    float dx = x - a->walk.x, dz = z - a->walk.z;
    float d2 = dx * dx + dz * dz;
    // Pass beside the observer instead of intersecting their camera.
    if (d2 < 1.21f)
        x += side * .78f * (1 - d2 / 1.21f);
    float yaw = atan2f(-1.03f * r, 7.32f * q);
    const Color coats[] = {0xdd7337ffu, 0x4e938dffu, 0x946db8ffu, 0xabb4baffu};
    Color coat = coats[id], lamp = (id & 1) ? CYAN : HONEY;
    float gait = phase * 24, stride = .115f + .885f * fabsf(q);
    float bob = .041f * stride * fabsf(cosf(gait));
    Mount body = basis_at((Vec){x, bob, z}, yaw, 0, .024f * stride * sinf(gait));
    mount_box(body, 0, 1.13f, 0, .412f, .554f, .267f, coat);
    mount_box(body, 0, .91f, 0, .397f, .133f, .29f, SHADOW);
    mount_box(body, 0, 1.41f, 0, .31f, .12f, .277f, STEEL);
    mount_box(body, 0, 1.608f, 0, .293f, .317f, .312f, BONE);
    mount_box(body, 0, 1.627f, .142f, .268f, .145f, .085f, SHADOW);
    mount_box(body, 0, 1.629f, .188f, .182f, .024f, .014f, lamp);
    mount_box(body, 0, 1.219f, -.195f, .32f, .38f, .182f, STEEL);
    mount_box(body, 0, 1.307f, -.29f, .211f, .038f, .02f, lamp);
    for (int s = -1; s <= 1; s += 2) {
        float lift = fmaxf(0, s * cosf(gait)) * stride;
        float swing = s * sinf(gait) * stride;
        Mount thigh = basis_at(mounted(body, s * .111f, .88f, 0), yaw, .315f * swing + .26f * lift, 0);
        mount_box(thigh, 0, -.2f, 0, .164f, .412f, .182f, STEEL);
        Mount shin = basis_at(mounted(thigh, 0, -.39f, 0), yaw, .315f * swing - .495f * lift, 0);
        mount_box(shin, 0, -.204f, 0, .156f, .416f, .159f, SHADOW);
        mount_box(shin, 0, -.016f, .09f, .124f, .159f, .069f, coat);
        mount_box(shin, 0, -.39f, .044f, .163f, .148f, .273f, SHADOW);
        Mount arm = basis_at(mounted(body, s * .265f, 1.322f, 0), yaw, -.29f * swing, -s * .065f);
        mount_box(arm, 0, -.107f, 0, .138f, .293f, .187f, coat);
        mount_box(arm, 0, -.245f, 0, .134f, .042f, .176f, lamp);
        Mount sleeve = basis_at(mounted(arm, 0, -.278f, 0), yaw, .25f - .31f * swing, 0);
        mount_box(sleeve, 0, -.122f, 0, .127f, .263f, .142f, STEEL);
        mount_box(sleeve, 0, -.29f, 0, .114f, .111f, .116f, SHADOW);
    }
}

void bazaar_room(const App *a) {
    canteen(a->time);
    for (int i = 0; i < (a->p.structures ? 4 : 2); ++i)
        commuter(a, i);
}

static bool nearby(const App *a) {
    const Walk *w = &a->walk;
    return w->active && w->docked && w->station && w->z > 7.21f && !a->op &&
           hypotf(w->x + 7.15f, w->z - stall_z) < 2.87f;
}

static const int prices[] = {35, 24, 20, 90};
static const char *const items[][2] = {
    {"補修材", "Hull patch"}, {"冷却剤", "Coolant"}, {"電力セル", "Power cell"}, {"乗員の定食", "Crew meal"}};
static int diners(const Profile *p) {
    int count = 0;
    for (int i = 0; i < 3; ++i)
        if ((p->staff & (1 << i)) && p->experience[i] < 999)
            count++;
    return count;
}

void bazaar_key(App *a, SDL_Keycode key) {
    if (!nearby(a) || key < SDLK_1 || key > SDLK_4)
        return;
    int i = key - SDLK_1;
    Profile *p = &a->p;
    if (i < 3 && p->stock[i] >= 9) {
        notify(a, L("収納上限です", "Locker full"));
        return;
    }
    if (i == 3 && !diners(p)) {
        notify(a, p->staff ? L("全乗員が経験上限です", "Crew at maximum experience")
                           : L("居住区で乗員を雇ってください", "Hire crew in the residential district"));
        return;
    }
    if (p->credits < prices[i]) {
        notify(a, L("所持金が不足しています", "Insufficient funds"));
        return;
    }
    p->credits -= prices[i];
    char receipt[128];
    if (i < 3) {
        ++p->stock[i];
        snprintf(receipt, sizeof receipt, L("%s を購入    /    所持 %d", "%s purchased    /    Stock %d"),
                 items[i][english], p->stock[i]);
    } else {
        snprintf(receipt, sizeof receipt,
                 L("定食を囲んだ乗員 %d名    /    各 +1 EXP", "Meals for %d crew    /    +1 EXP each"),
                 diners(p));
        for (int j = 0; j < 3; ++j)
            if ((p->staff & (1 << j)) && p->experience[j] < 999)
                ++p->experience[j];
    }
    save_profile(a);
    audio_event(SOUND_PANEL);
    notify(a, receipt);
}

void bazaar_hud(App *a) {
    const Profile *p = &a->p;
    if (!nearby(a)) {
        // Add one marker in the free upper-left area of the station map.
        if (a->walk.station && a->walk.active && !a->op) {
            disk(1381, 75, 3.5f, HONEY);
            text(1331, 63, 14, HONEY, L("食堂", "Diner"));
        }
        return;
    }
    char buf[64];
    box(46, 134, 368, 254, 0x071423ed);
    box(46, 134, 3, 254, HONEY);
    text(64, 148, 20, HONEY, L("夜明け食堂", "DAWN"));
    snprintf(buf, sizeof buf, "%d CR", p->credits);
    text(394 - measure(18, buf), 150, 18, BONE, buf);
    for (int i = 0; i < 4; ++i) {
        bool available = i == 3 ? diners(p) > 0 : p->stock[i] < 9;
        Color ink = available && p->credits >= prices[i] ? CYAN : 0x98a6b8ff;
        float y = 190 + 39 * i;
        box(63, y, 28, 28, 0x1e4159ff);
        snprintf(buf, sizeof buf, "%d", i + 1);
        text(72, y + 3, 16, ink, buf);
        text(104, y + 2, 17, BONE, items[i][english]);
        if (i == 3)
            snprintf(buf, sizeof buf, "+1 EXP");
        else
            snprintf(buf, sizeof buf, "%d / 9", p->stock[i]);
        text(239, y + 3, 16, ink, buf);
        snprintf(buf, sizeof buf, "%d CR", prices[i]);
        text(394 - measure(17, buf), y + 2, 17, ink, buf);
    }
    text(64, 350, 16, HONEY,
         L("1～4   購入    /    定食は雇用乗員用", "1–4   Buy    /    Meals for hired crew"));
}

int bazaar_test(void) {
    App a = {.preview = true,
             .page = HOME,
             .walk = {.active = true, .docked = true, .station = true, .x = -5, .z = 9.12f}};
    a.p.credits = 500;
    for (int i = 0; i < 3; ++i) {
        bazaar_key(&a, SDLK_1 + i);
        if (a.p.stock[i] != 1)
            return 1;
    }
    int balance = 500 - prices[0] - prices[1] - prices[2];
    a.p.stock[0] = 9;
    bazaar_key(&a, SDLK_1);
    bazaar_key(&a, SDLK_4);
    if (a.p.credits != balance || a.p.stock[0] != 9)
        return 1;
    a.p.staff = 5;
    a.p.experience[2] = 999;
    bazaar_key(&a, SDLK_4);
    if (a.p.credits != balance - prices[3] || a.p.experience[0] != 1 || a.p.experience[1] ||
        a.p.experience[2] != 999)
        return 1;
    a.walk.station = false;
    bazaar_key(&a, SDLK_2);
    a.walk.station = true;
    a.walk.x = 0;
    bazaar_key(&a, SDLK_2);
    if (a.p.credits != balance - prices[3])
        return 1;
    a.walk.x = -5;
    a.p.credits = 0;
    bazaar_key(&a, SDLK_2);
    return a.p.credits || a.p.stock[1] != 1;
}
