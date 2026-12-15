#include "crew_ai.h"
#include "interior.h"
#include "watch.inc"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define L(j, e) (english ? (e) : (j))
#define SKY 0x7bf1faff
#define LIGHT 0xe1f3ffff
#define METAL 0x536579ff
#define SEAL 0x102035ff
#define SUIT 0x27374aff
#define CERAMIC 0xc2cdd8ff

// Indexed by employment bit, not seat number. The engineer occupies station 2.
static const struct {
    int seat;
    float x, z;
    Color color;
    const char *name[2], *trait[2], *lesson[2];
} crew[] = {
    {0,
     1.62f,
     -2.45f,
     0x75eafffe,
     {"イロ  /  航法士", "Iro  /  Navigator"},
     {"追いつくまでの距離を短くできる。次の便も舵を任せて。",
      "Put me at the helm. I can close the gap sooner now."},
     {"港の灯りが海みたいだ。いつか本物の海も見てみたいな。",
      "The lights look like an ocean. I'd love to see a real one someday."}},
    {2,
     -2.60f,
     -3.65f,
     0xffb868fe,
     {"ノア  /  整備士", "Noa  /  Mechanic"},
     {"配電の見直しを早めたよ。機関は私に預けて。",
      "I can check the power balance faster now. Give me the engine room."},
     {"ここの床、少し鳴るね。明日の朝、留め具を替えておくよ。",
      "Hear that creak in the deck? I'll change the fasteners tomorrow."}},
    {1,
     2.60f,
     -3.65f,
     0xd1a2fffe,
     {"エナ  /  通信士", "Ena  /  Operator"},
     {"通信の雑音を消すコツを覚えた。索敵の更新が早くなったよ。",
      "I've learned to filter the noise. I can refresh contacts faster now."},
     {"港のラジオ、今夜は生演奏だって。食堂にも流そうか？",
      "The port radio has live music tonight. Want it on in the mess?"}},
};
// The room model, intercom and activity label all use the same assignment.
typedef enum { READING, BERTH, WATCH } Post;
typedef struct {
    Post post;
    float x, z, yaw;
} Position;
static Position position(const App *a, int i) {
    bool assigned = a->p.seat[crew[i].seat] == 2;
    if (assigned && (i || a->walk.active))
        return (Position){WATCH, i == 1 ? -1.91f : i == 2 ? 1.91f : 0, i ? 3.56f : 3.10f, 0};
    float yaw = crew[i].x > 0 ? -1.5707963f : 1.5707963f;
    if (a->walk.active && i && deck_extension(a->p.model) >= 3)
        return (Position){BERTH, i == 1 ? -2.32f : 2.32f, -6.55f, yaw};
    return (Position){READING, crew[i].x, crew[i].z, yaw};
}

static const char *duty(const App *a, int i) {
    Post post = position(a, i).post;
    if (post == BERTH)
        return L("休憩中   /   居室", "Resting   /   Quarters");
    if (post == READING)
        return L("非番   /   資料確認", "Off duty   /   Reading");
    if (a->walk.docked)
        return L("出航点検", "Preflight checks");
    return crew_activity(a, crew[i].seat);
}

static bool available(const App *a) {
    return a->walk.active && (!a->walk.station || (a->walk.x > 5 && fabsf(a->walk.z - 5) < 2.0f));
}

void social_reward(App *a) {
    for (int i = 0; i < 3; i++) {
        if (!(a->p.staff & (1 << i)))
            continue;
        int gain = 1 + (a->p.seat[crew[i].seat] == 2);
        a->p.experience[i] = SDL_min(999, a->p.experience[i] + gain);
    }
}

void social_key(App *a, SDL_Keycode key) {
    if ((key != SDLK_t && key != SDLK_y && key != SDLK_u) || !available(a))
        return;
    if (!(a->p.staff & 7)) {
        notify(a, L("港の居住区で乗員を雇えます", "Hire crew at the station crew desk"));
        return;
    }
    // Start with the person in view. Rapid presses cycle the crew on the intercom.
    bool talking = a->chat_until > a->time && (unsigned)a->speaker < 3 &&
                   (a->p.staff & (1 << a->speaker));
    if (!talking) {
        float best = -INFINITY;
        for (int j = 0; j < 3; j++) {
            if (!(a->p.staff & (1 << j)))
                continue;
            Position loc = position(a, j);
            float x = loc.x - a->walk.x, z = loc.z - a->walk.z;
            float dot = (x * sinf(a->walk.yaw) + z * cosf(a->walk.yaw)) / fmaxf(.01f, hypotf(x, z));
            // Favour a nearby person over one at the far end of the ship.
            dot -= .027f * hypotf(x, z);
            if (dot > best) {
                best = dot;
                a->speaker = j;
            }
        }
        a->dialogue = (a->dialogue + 1) % 3;
    } else if (key == SDLK_t) {
        if (a->dialogue >= 3)
            a->dialogue = 0;
        int prev = a->speaker;
        do
            a->speaker = (a->speaker + 1) % 3;
        while (!(a->p.staff & (1 << a->speaker)));
        if (a->speaker <= prev)
            a->dialogue = (a->dialogue + 1) % 3;
    }
    if (key == SDLK_y)
        a->dialogue = a->dialogue >= 3 && a->dialogue < 5 ? a->dialogue + 1 : 3;
    if (key == SDLK_u) {
        a->watch = !on_watch(a);
        a->shift = a->speaker;
        a->watch_time = a->watch ? WATCH_SECONDS : 0;
    }
    a->chat_until = a->time + 8;
    audio_event(SOUND_ROCKER);
}

static const char *line_for(const App *a, int i) {
    // Y stays with this speaker. T returns to the live situation report.
    static const char *const personal[3][3][2] = {
        {{"最初の航海では、港を一周しただけで酔ったよ。笑わないでよ？",
          "On my first trip I got sick just circling the port. Don't laugh."},
         {"教官に、遠くの動かない光を一つ選べって言われたんだ。",
          "My instructor told me to pick one distant light that didn't move."},
         {"今も帰りはあの青い灯りを探すよ。うちに着いたってわかるから。",
          "I still look for that blue light on the way back. It means we're home."}},
        {{"工具箱の底に、歯が一つ欠けた小さな歯車を入れてるんだ。",
          "There's a tiny gear with a missing tooth at the bottom of my toolbox."},
         {"子どもの頃に分解した時計の部品。組み直したら一つ余ったの。",
          "It's from a clock I took apart as a kid. One piece left over."},
         {"あれ以来、作業前に必ず写真を撮るよ。この船の分だけで千枚はあるね。",
          "Now I photograph every job before I start. A thousand shots of this ship alone."}},
        {{"眠れない夜は、昔の貨物船が残した放送を聴くんだ。",
          "When I can't sleep, I listen to recordings from old freighters."},
         {"港の名前を歌にしてるの。寄港するたびに一節ずつ増えていく。",
          "They sing the names of their ports. Each stop adds a verse."},
         {"私たちの歌も作ろうよ。最初の一節は船長に任せたからね。",
          "Let's write one for us. Captain, you're on the hook for the first verse."}}};
    if (a->dialogue >= 3 && a->dialogue <= 5)
        return personal[i][a->dialogue - 3][english];
    const Game *g = &a->g;
    Post post = position(a, i).post;
    if (a->dialogue == 1 && (a->walk.docked || (g->hp >= 60 && g->heat < 70 && g->energy >= 35))) {
        if (post == BERTH)
            return i == 1 ? L("休憩中でも機関の音は聞こえてる。異常があればすぐに戻るよ。",
                              "I can hear the generator from my bunk. I'll be there if it falters.")
                          : L("ここの照明を落とすと、端末の星図が天井まで広がるみたい。",
                              "Dim these lights and my star chart almost fills the ceiling.");
        if (post == WATCH && a->walk.docked) {
            if (!i)
                return L("針路確認、操縦桿も正常。船長、いつでも出せるよ。",
                         "Course checked, controls responsive. Ready when you are, Captain.");
            if (i == 1)
                return L("配電盤の点検は終わったよ。発電機、起動できる。",
                         "Power buses checked. The generator is clear to start.");
            return L("港の管制と通信確認。出航の合図を待ってる。",
                     "Port control is on the line. Standing by for departure.");
        }
    }
    if (a->walk.docked) {
        if (a->dialogue == 2 && a->p.experience[i] >= 3)
            return crew[i].trait[english];
        if (a->dialogue == 1)
            return crew[i].lesson[english];
        switch (i) {
        case 0:
            return L("休憩なら窓際がいい。次の列車、ここから見えるよ。",
                     "I like the window seats. We can see the next train from here.");
        case 1:
            return L("出発前に予備のセルを確認して。帰りの分もね。",
                     "Check the spare cells before we leave. Save one for the trip home.");
        default:
            return L("仕事を探してる？　ギルドから新しい通信が入ってるよ。",
                     "Looking for work? I've got a transmission from the guild.");
        }
    }
    if (i == 0) {
        if (a->nav == 1)
            return L("港への進路を確認。揺れるから手すりを持って。",
                     "Course to port confirmed. Grab the rail for approach.");
        if (g->hyper > 0 || a->spool > 0)
            return L("星が伸びる瞬間、何度見ても飽きないな。",
                     "I never get tired of watching the stars stretch.");
        if (g->boost < 25)
            return L("推力に余裕がない。今は急加速を控えよう。",
                     "Thrust reserves are low. Let's hold off on boosting.");
        if (g->mission == 2)
            return L("護衛対象は見えてる？　あの船の帰り道も守ろう。",
                     "See our convoy? Let's get them all the way home.");
        return L("操縦席から離れても、窓越しに機体の傾きがわかるだろ？",
                 "See the bank through the window? You can feel it away from the helm.");
    }
    if (i == 1) {
        if (g->hp < 60)
            return L("船体に損傷。補修材の残りを確認して！", "Hull damage. Check the patch supply!");
        if (g->heat > 70)
            return L("放熱が追いつかない。冷却剤を使って！", "We're heating up. Use coolant!");
        if (g->energy < 35)
            return L("電力が少ないね。予備セル、まだある？", "Running low on energy. Any spare cells?");
        return L("この音、聞こえる？　発電機が安定してる証拠だよ。",
                 "Hear that steady hum? The generator is running smoothly.");
    }
    if (g->target >= 0 && g->target < g->unit_count && g->units[g->target].kind == 3)
        return L("救難信号を受信。もう少しだよ、待っててね。",
                 "Distress call received. Hang on, we're almost there.");
    if (a->bounty.price && !a->bounty.down && !a->bounty.settled)
        return L("賞金首の識別信号を拾ったよ。ギルドの記録と一致。",
                 "I've picked up the bounty signal. It's a match for the guild record.");
    return L("艦内回線は良好。ここからでも全員の声が聞こえるよ。",
             "Intercom clear. I can hear everyone from here.");
}

static const char *support(int i) {
    static const char *const perks[][2] = {
        {"ダッシュ再使用の回復速度 +25%", "Dash cooldown recovery +25%"},
        {"追加放熱  4 / 秒", "Extra cooling  4 / s"},
        {"僚機指示の回復速度 +25%", "Wing order recovery +25%"}};
    return perks[i][english];
}

void social_hud(App *a) {
    if (!available(a) || !(a->p.staff & 7))
        return;
    bool talking = a->chat_until > a->time && (unsigned)a->speaker < 3 &&
                   (a->p.staff & (1 << a->speaker));
    bool active = on_watch(a);
    char info[200];
    if (!talking && !active) {
        box(685, 669, 230, 35, 0x031325d9);
        text(706, 675, 17, SKY, L("T    乗員と話す", "T    Talk to crew"));
        return;
    }
    int i = talking ? a->speaker : a->shift;
    int lead = active ? a->shift : i;
    Color c = crew[i].color;
    // Leave the lower right free for the wearable F1 glass.
    float left = a->console.travel[2] > 0 ? 46 : 350;
    int y = talking ? 586 : 666;
    box(left, y, 900, 42, 0x031325ed);
    box(left, y, 4, 42, crew[lead].color);
    if (active) {
        bool paused = a->walk.docked || a->market.moored || a->spool > 0 || a->g.hyper > 0;
        snprintf(info, sizeof info, "%s   %s    %02d s    /    %s",
                 paused ? L("当直待機", "Standby") : L("当直", "Watch"), crew[lead].name[english],
                 (int)ceilf(a->watch_time), support(lead));
        box(left, y + 40, 900 * a->watch_time / WATCH_SECONDS, 2, crew[lead].color);
    } else {
        snprintf(info, sizeof info, L("当直交代   %d 秒ごと    /    %s", "Rotate every %d s    /    %s"),
                 WATCH_SECONDS, support(i));
    }
    text(left + 25, y + 8, fminf(17, 17 * 602 / fmaxf(1, measure(17, info))), crew[lead].color, info);
    text(left + 650, y + 8, 17, LIGHT, !talking ? L("T  通信    U  当直解除", "T  Talk    U  End watch")
                                          : active ? L("U  当直解除", "U  End watch")
                                                   : L("U  この人から開始", "U  Start with me"));
    if (!talking)
        return;
    int xp = a->p.experience[i];
    snprintf(info, sizeof info, "%s     LV %d     XP %d     /     %s", crew[i].name[english],
             1 + SDL_min(4, xp / 3), xp, duty(a, i));
    box(left, 630, 900, 80, 0x031325f0);
    box(left, 630, 4, 80, c);
    text(left + 25, 636, fminf(17, 17 * 530 / fmaxf(1, measure(17, info))), c, info);
    snprintf(info, sizeof info, L("T  次の乗員     Y  雑談  %d/3", "T  Next     Y  Story  %d/3"),
             SDL_max(0, a->dialogue - 2));
    text(left + 585, 636, 17, LIGHT, info);
    const char *s = line_for(a, i);
    text(left + 25, 666, fminf(21, 21 * 844 / fmaxf(1, measure(21, s))), LIGHT, s);
    box(left, 709, 900 * SDL_clamp((a->chat_until - a->time) / 8, 0, 1), 2, c);
}

// A segment follows its two endpoints, so rolls, pedal travel and key
// presses never disconnect a glove from its arm.
static void segment(Vec from, Vec to, float width, float height, Color color) {
    float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    float h = hypotf(dx, dz);
    angled_box((Vec){(from.x + to.x) * .5f, (from.y + to.y) * .5f, (from.z + to.z) * .5f},
               (Vec){width, height, hypotf(h, dy) + .022f}, atan2f(dx, dz), atan2f(dy, h), 0, color);
}

static Vec control(const App *a, int i, int k, float t) {
    if (!i) {
        // Mirror the two gimbal transforms in grips.c at the palm contact.
        Vec axis = a->walk.docked ? (Vec){0} : a->stick;
        if (k > 0)
            return mounted(basis_at((Vec){.245f, .968f, 3.35f}, 0, .225f * axis.y - .035f, -.155f * axis.x),
                           0, .135f, 0);
        return mounted(basis_at((Vec){-.250f, .940f, 3.36f}, 0, -axis.z * .448f, 0), 0, .239f, 0);
    }
    float phase = t * (i == 1 ? 4.25f : 5.2f) + k * 1.25f;
    float key = .035f * sinf(phase);
    return (Vec){(i == 1 ? -1.91f : 1.91f) + k * .153f + key, 1.047f + .013f * cosf(phase * 3),
                 4.036f + .023f * cosf(phase)};
}

// Pressure suits share a neutral shell, with the role stripe repeated on the
// shoulder plates, visor, gloves and slate. +Z in this basis faces the aisle.
static void watch(const App *a, int i) {
    float t = a->time * (a->p.motion * .1f);
    Position loc = position(a, i);
    bool working = loc.post == WATCH, seated = loc.post != READING;
    float yaw = loc.yaw;
    if (hypotf(a->walk.x - loc.x, a->walk.z - loc.z) < .46f)
        return;
    float breath = .008f * sinf(t * 2 + i * 1.9f);
    bool talking = a->speaker == i && a->chat_until > a->time;
    float nod = talking ? .054f * sinf(7 * t) : -.10f + .038f * sinf(t * 1.1f + i);
    Color trim = crew[i].color;
    Mount body = basis_at((Vec){loc.x, seated ? -.30f : 0, loc.z}, yaw, 0, 0);
    mount_box(body, 0, .92f, 0, .349f, .20f, .234f, SUIT);
    mount_box(body, 0, .991f, 0, .375f, .077f, .264f, SEAL);
    mount_box(body, 0, 1, .14f, .12f, .052f, .025f, METAL);
    mount_box(body, 0, 1.151f + breath, 0, .33f, .27f, .221f, SUIT);
    mount_box(body, 0, 1.316f + breath, 0, .396f, .247f, .255f, CERAMIC);
    mount_box(body, 0, 1.315f + breath, .136f, .27f, .135f, .021f, SEAL);
    for (int j = 0; j <= i; j++)
        mount_box(body, -.086f + .032f * j, 1.294f + breath, .149f, .018f, .034f, .008f, trim);
    for (int j = 0; j < 3; j++)
        mount_box(body, 0, 1.06f + j * .056f, .114f, .295f, .026f, .021f, METAL);
    mount_box(body, 0, 1.35f + breath, .149f, .226f, .021f, .006f, trim);
    if (!working)
        mount_box(body, 0, 1.25f, -.168f, .282f, .391f, .104f, METAL);
    else {
        mount_box(body, 0, 1.38f, -.131f, .27f, .052f, .014f, trim);
        mount_box(body, 0, 1.35f, .151f, .132f, .042f, .014f, trim);
    }
    mount_box(body, 0, 1.474f + breath, 0, .278f, .079f, .246f, SEAL);
    for (int k = -1; k <= 1; k += 2) {
        float x = k * .116f, z = .032f * k;
        if (seated) {
            Vec hip = mounted(body, x, .913f, 0);
            Vec knee = mounted(body, x, .837f, .375f);
            Vec foot = mounted(body, x, .414f, .413f);
            if (working && !i) {
                float press = a->walk.docked ? 0 : -k * a->pedals;
                knee = mounted(body, x, 1.033f, .24f);
                foot = (Vec){.087f * k, .474f, 3.433f + .044f * press};
            }
            segment(hip, knee, .177f, .176f, SUIT);
            segment(knee, foot, .146f, .156f, METAL);
            Mount cap = basis_at(knee, yaw, 0, 0);
            mount_box(cap, 0, 0, 0, .166f, .161f, .162f, SEAL);
            mount_box(cap, 0, .008f, .076f, .135f, .125f, .033f, CERAMIC);
            mount_box(cap, 0, -.078f, 0, .158f, .032f, .164f, trim);
            Mount boot = basis_at(foot, yaw, working && !i ? .37f : 0, 0);
            mount_box(boot, 0, 0, .021f, .17f, .167f, .219f, SEAL);
            mount_box(boot, 0, -.063f, .03f, .17f, .051f, .224f, SUIT);
        } else {
            mount_box(body, x, .145f, z, .176f, .196f, .174f, SEAL);
            mount_box(body, x, .077f, z + .052f, .185f, .121f, .298f, SUIT);
            mount_box(body, x, .038f, z + .052f, .193f, .045f, .305f, SEAL);
            mount_box(body, x, .318f, z, .153f, .315f, .153f, METAL);
            mount_box(body, x, .361f, z + .072f, .121f, .164f, .043f, CERAMIC);
            mount_box(body, x, .505f, z, .145f, .127f, .16f, SEAL);
            mount_box(body, x, .5f, z + .082f, .139f, .127f, .063f, METAL);
            mount_box(body, x, .70f, z, .165f, .309f, .195f, SUIT);
            mount_box(body, x, .613f, z, .17f, .037f, .199f, trim);
        }
        mount_box(body, k * .19f, .889f, 0, .085f, .19f, .176f, METAL);
        // Shoulders and elbows support a hand-held maintenance slate.
        if (working) {
            Vec hand = control(a, i, k, t);
            Vec joint = mounted(body, k * .272f, i ? 1.187f : 1.122f, i ? .18f : .027f);
            Vec shoulder = mounted(body, k * .239f, 1.339f + breath, 0);
            segment(shoulder, joint, .143f, .153f, SUIT);
            segment(joint, hand, .111f, .113f, METAL);
            mount_box(body, k * .239f, 1.36f + breath, 0, .156f, .118f, .194f, CERAMIC);
            mount_box(body, k * .239f, 1.309f + breath, 0, .164f, .029f, .198f, trim);
            room_box(joint.x, joint.y, joint.z, .141f, .12f, .132f, SEAL);
            room_box(hand.x, hand.y, hand.z, .113f, .089f, .118f, SEAL);
            room_box(hand.x, hand.y + .045f, hand.z, .075f, .008f, .063f, trim);
            for (int n = -1; n <= 1; n++)
                room_box(hand.x + n * .029f, hand.y - .021f, hand.z + .063f, .023f, .044f, .057f, SUIT);
            continue;
        }
        float elbow = 1.084f + breath;
        mount_box(body, k * .242f, elbow + .153f, .021f, .136f, .289f, .151f, SUIT);
        angled_box(mounted(body, k * .232f, 1.389f + breath, 0), (Vec){.169f, .096f, .20f}, yaw, 0,
                   -k * .376f, CERAMIC);
        angled_box(mounted(body, k * .251f, 1.324f + breath, 0), (Vec){.136f, .031f, .21f}, yaw, 0,
                   -k * .376f, trim);
        mount_box(body, k * .24f, elbow, .05f, .144f, .139f, .148f, SEAL);
        Mount arm = basis_at(mounted(body, k * .224f, elbow + .037f, .16f), yaw - k * .28f, .295f, 0);
        mount_box(arm, 0, 0, 0, .12f, .127f, .239f, METAL);
        mount_box(arm, 0, 0, .09f, .128f, .132f, .023f, trim);
        mount_box(arm, 0, 0, .162f, .114f, .123f, .107f, SEAL);
    }
    if (!working) {
        Mount slate = basis_at(mounted(body, 0, 1.174f + breath, .321f), yaw, .35f, 0);
        mount_box(slate, 0, 0, 0, .349f, .032f, .214f, SEAL);
        mount_box(slate, 0, 0, .108f, .289f, .014f, .005f, trim);
        mount_box(slate, 0, .019f, 0, .307f, .009f, .185f, SEAL);
        for (int row = 0; row < 4; row++) {
            float w = .11f + .09f * sinf(t + row);
            mount_box(slate, w * .5f - .134f, .025f, .054f - .039f * row, w, .005f, .008f, trim);
        }
    }
    float look = .134f * sinf(.9f * t + i);
    if (talking) {
        float dx = a->walk.x - loc.x, dz = a->walk.z - loc.z;
        look = SDL_clamp(remainderf(atan2f(dx, dz) - yaw, 6.2831853f), -.68f, .68f);
    }
    Mount head = basis_at(mounted(body, 0, 1.666f + breath, 0), yaw + look, nod, 0);
    mount_box(head, 0, -.009f, 0, .266f, .264f, .264f, CERAMIC);
    for (int k = -1; k <= 1; k += 2) {
        angled_box(mounted(head, k * .105f, .129f, -.012f), (Vec){.083f, .045f, .225f}, yaw + look, nod,
                   -k * .76f, CERAMIC);
        // Wrap the visor back to the ear seals.
        angled_box(mounted(head, k * .121f, .02f, .153f), (Vec){.079f, .141f, .034f}, yaw + look + k * .68f,
                   nod, 0, SEAL);
        angled_box(mounted(head, k * .128f, .052f, .17f), (Vec){.062f, .014f, .008f}, yaw + look + k * .68f,
                   nod, 0, trim);
    }
    mount_box(head, 0, .153f, -.014f, .219f, .042f, .215f, CERAMIC);
    mount_box(head, 0, .018f, .108f, .284f, .174f, .115f, SEAL);
    mount_box(head, 0, .015f, .168f, .227f, .129f, .023f, 0x152f49ff);
    mount_box(head, 0, .053f, .183f, .213f, .016f, .008f, trim);
    mount_box(head, .063f, .013f, .183f, .072f, .012f, .008f, 0x608497ff);
    mount_box(head, 0, -.107f, .115f, .205f, .064f, .065f, METAL);
    for (int k = -1; k <= 1; k += 2) {
        mount_box(head, k * .144f, .008f, -.02f, .044f, .144f, .14f, SUIT);
        mount_box(head, k * .169f, .008f, -.02f, .014f, .105f, .088f, trim);
    }
    mount_box(head, -.146f, -.088f, .085f, .022f, .022f, .175f, SUIT);
    mount_box(head, -.108f, -.088f, .17f, .087f, .03f, .032f, talking ? trim : METAL);
}
void social_room(const App *a) {
    if (a->walk.station || (!a->walk.active && a->page != FLIGHT))
        return;
    for (int i = 0; i < 3; i++)
        if (a->p.staff & (1 << i))
            watch(a, i);
}

static int watch_test(void) {
    App a = {.walk = {.active = true, .docked = true}, .time = 1, .preview = true};
    a.p.staff = 7;
    a.walk.yaw = atan2f(crew[0].x, crew[0].z);
    social_key(&a, SDLK_t);
    for (int i = 0; i < 3; ++i) {
        const char *last = "";
        for (int j = 0; j < 3; ++j) {
            social_key(&a, SDLK_y);
            bool lang = english;
            english = false;
            const char *ja = line_for(&a, i);
            english = true;
            const char *en = line_for(&a, i);
            english = lang;
            if (a.speaker != i || a.dialogue != j + 3 || !*ja || !*en || !strcmp(ja, en) ||
                !strcmp(last, en))
                return 1;
            last = en;
        }
        social_key(&a, SDLK_t);
    }
    social_key(&a, SDLK_u);
    Input in = {0};
    crew_ai(&a, &in, 1);
    if (!on_watch(&a) || a.shift || a.watch_time != WATCH_SECONDS)
        return 1;
    a.walk.active = a.walk.docked = false;
    a.g.hyper = 1;
    crew_ai(&a, &in, 1);
    if (a.watch_time != WATCH_SECONDS)
        return 1;
    a.g.hyper = 0;
    a.watch_time = .5f;
    a.g.dash_cd = 1;
    a.g.heat = 30;
    crew_ai(&a, &in, 1);
    if (a.shift != 1 || a.watch_time != WATCH_SECONDS - .5f || a.g.dash_cd != .875f || a.g.heat != 28)
        return 1;
    a.p.staff = 5;
    a.g.order_cd = 1;
    crew_ai(&a, &in, 1);
    if (a.shift != 2 || a.g.order_cd != .75f || a.g.heat != 28)
        return 1;
    a.watch_time = 1;
    crew_ai(&a, &in, 1);
    if (a.shift != 0 || a.watch_time != WATCH_SECONDS)
        return 1;
    a.walk.active = true;
    social_key(&a, SDLK_u);
    crew_ai(&a, &in, 1);
    return a.watch || a.g.dash_cd != .875f || a.p.seat[0] || a.p.seat[1] || a.p.seat[2];
}

int social_test(void) {
    if (watch_test())
        return 1;
    App a = {.preview = true, .time = 2, .walk = {.active = true, .docked = true}};
    a.p.staff = 5;
    a.p.seat[1] = 2;
    social_reward(&a);
    if (a.p.experience[0] != 1 || a.p.experience[1] || a.p.experience[2] != 2)
        return 1;
    a.p.experience[2] = 998;
    social_reward(&a);
    if (a.p.experience[2] != 999)
        return 1;
    if (position(&a, 2).post != WATCH || position(&a, 1).post != BERTH || position(&a, 0).post != READING)
        return 1;
    a.walk.yaw = atan2f(crew[0].x, crew[0].z);
    social_key(&a, SDLK_t);
    if (a.speaker != 0 || a.chat_until <= a.time)
        return 1;
    social_key(&a, SDLK_t);
    if (a.speaker != 2)
        return 1;
    a.walk.station = true;
    social_key(&a, SDLK_t);
    if (a.speaker != 2)
        return 1;
    a.walk.x = 6;
    a.walk.z = 5;
    social_key(&a, SDLK_t);
    if (a.speaker != 0)
        return 1;
    a.walk.active = false;
    a.p.staff = 7;
    a.p.seat[0] = a.p.seat[2] = 2;
    if (position(&a, 0).z >= 0 || position(&a, 1).post != WATCH || position(&a, 2).post != WATCH)
        return 1;
    a.p.experience[1] = a.p.experience[0] = 12;
    start_game(&a.g, 0, 1);
    a.g.unit_count = 1;
    a.g.target = 0;
    a.g.units[0] = (Unit){.pos = {0, 0, 410}, .hp = 100};
    Input in = {0};
    crew_ai(&a, &in, .01f);
    return !in.boost || a.crew.timer[1] >= .25f || a.crew.timer[2] >= .25f;
}
