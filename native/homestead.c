#include "ops.h"
#include <math.h>
#include <stdio.h>

#define J(en, ja) (english ? (en) : (ja))
#define PAPER 0xf2f6ffff
#define CYAN 0x79f2efff
#define GOLD 0xffc06eff
#define DIM 0xa9c6d8ff
#define INK 0x08172af0
typedef struct {
    int cost, land, rep, claims;
    const char *en, *ja, *effect, *perk, *story, *voice;
} Offer;
static const Offer offers[] = {
    {900, 0, 100, 0, "Clifftop plot", "岬の土地", "Opens the local hiring board", "港の仲間を雇用可能",
     "The ferry brings the deed. At last, an address on solid ground.",
     "朝の連絡船で権利書が届く。ようやく、地上に住所ができる。"},
    {2400, 1, 260, 0, "Detached house", "海辺の一戸建て", "A permanent home on the cape",
     "岬に自分だけの家を建てる", "A spare key under the blue stone. The whole crew knows where.",
     "青い石の下に合鍵を置く。あの場所なら、仲間はみんな知っている。"},
    {1600, 2, 0, 2, "Drive workshop", "ドライブ工房", "Hyperdrive spool  0.7 s  >  0.4 s",
     "高速航行の準備を0.7秒から0.4秒に短縮",
     "The port guild sends a drive cradle in thanks for keeping the lanes safe.",
     "航路を守った礼に、港の組合が整備台を運んできてくれる。"},
    {550, 1, 0, 0, "Iro   /   Navigator", "航法士　イロ", "Delivery proceeds  +10%", "交易の納品額 +10%",
     "I used to pilot the night ferry. I know which docks pay extra.",
     "「夜の連絡船を操縦してたんだ。高く買ってくれる桟橋を知ってるよ」"},
    {800, 1, 0, 0, "Noa   /   Mechanic", "整備士　ノア", "Extra hull armor  +20 per sortie",
     "出撃時に追加装甲 +20", "The shipyard throws away good plate. Give me an hour and a torch.",
     "「造船所の端材はまだ使える。バーナーと一時間だけ貸してくれ」"},
    {950, 1, 0, 0, "Ena   /   Operator", "通信士　エナ", "Bounty payout  +20%", "賞金の受取額 +20%",
     "I kept the port books for years. I'll get you every bonus you earned.",
     "「港の帳簿を何年もつけてきたの。手当は一つ残らず請求するわ」"}};
static bool owned(const Profile *p, int i) {
    return i < 3 ? p->estate > i : (p->staff & (1 << (i - 3))) != 0;
}
static const char *blocked(const Profile *p, int i) {
    const Offer *o = &offers[i];
    if (owned(p, i))
        return J("Already yours", "取得済み");
    if (p->estate < o->land)
        return o->land == 1 ? J("Buy the plot first", "先に土地を購入してください")
                            : J("Build the house first", "先に家を建ててください");
    if (p->rep < o->rep)
        return J("More reputation required", "信用が不足しています");
    if (p->claims < o->claims)
        return J("Claim two bounties first", "賞金を2件受け取ってください");
    if (p->credits < o->cost)
        return J("Insufficient credit", "所持金が不足しています");
    return NULL;
}
static int hiring_total(const Profile *p) {
    int total = 0;
    for (int i = 3; i < 6; i++)
        if (!owned(p, i))
            total += offers[i].cost;
    return total;
}

static const char *hiring_block(const Profile *p, bool assign) {
    if (!hiring_total(p))
        return assign ? NULL : J("All crew hired", "全員雇用済み");
    for (int i = 3; i < 6; i++)
        if (!owned(p, i) && blocked(p, i))
            return blocked(p, i);
    return hiring_total(p) > p->credits ? J("Insufficient credit", "所持金が不足しています") : NULL;
}

static void hiring_key(App *a, SDL_Keycode key) {
    if (key == SDLK_ESCAPE || key == SDLK_b) {
        a->option = 0;
        audio_event(SOUND_RETRACT);
    } else if (key == SDLK_TAB || key == SDLK_LEFT || key == SDLK_RIGHT) {
        a->option = 3 - a->option;
        audio_event(SOUND_ROCKER);
    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        Profile *p = &a->p;
        bool assign = a->option == 2;
        if (hiring_block(p, assign))
            return;
        p->credits -= hiring_total(p);
        p->staff |= 7;
        if (assign)
            for (int i = 0; i < 3; i++)
                if (p->seat[i] != 3)
                    p->seat[i] = 2;
        a->option = 0;
        save_profile(a);
        audio_event(1);
        notify(a, assign ? J("Crew assigned", "仲間を各担当に配置しました")
                         : J("Crew hired", "仲間を一括雇用しました"));
    }
}

bool homestead_tap(App *a, float x, float y) {
    if (!a->option) {
        if (a->p.estate >= 2 && x >= 890 && x < 1160 && y >= 774 && y < 837) {
            homestead_key(a, SDLK_h);
            return true;
        }
        if (x < 1180 || x >= 1520 || y < 774 || y >= 837)
            return false;
        homestead_key(a, SDLK_b);
    } else if (x >= 408 && x < 1192 && y >= 436 && y < 512)
        hiring_key(a, SDLK_TAB);
    else if (y >= 646 && y < 710) {
        if (x >= 408 && x < 680)
            hiring_key(a, SDLK_ESCAPE);
        else if (x >= 706 && x < 1192)
            hiring_key(a, SDLK_RETURN);
    }
    return true;
}

void homestead_key(App *a, SDL_Keycode k) {
    if (a->op != 6)
        return;
    if (a->option) {
        hiring_key(a, k);
        return;
    }
    if (k == SDLK_h) {
        residence_enter(a);
        return;
    }
    if (k == SDLK_b) {
        a->option = 1;
        a->notice_until = 0;
        audio_event(SOUND_DEPLOY);
        return;
    }
    int i = a->cursor;
    if (k == SDLK_UP || k == SDLK_DOWN)
        a->cursor = (i + (k == SDLK_UP ? 5 : 1)) % 6;
    if (k == SDLK_TAB || k == SDLK_LEFT || k == SDLK_RIGHT)
        a->cursor = (i + 3) % 6;
    if (a->cursor != i) {
        audio_event(0);
        return;
    }
    if (i < 0 || i > 5 || (k != SDLK_RETURN && k != SDLK_KP_ENTER && k != SDLK_SPACE))
        return;
    const char *reason = blocked(&a->p, i);
    if (reason) {
        notify(a, reason);
        return;
    }
    a->p.credits -= offers[i].cost;
    if (i < 3)
        a->p.estate = i + 1;
    else
        a->p.staff |= 1 << (i - 3);
    save_profile(a);
    audio_event(1);
    notify(a, i < 3 ? J("Registered at the port", "港での登記が完了しました")
                    : J("Crew member hired", "仲間が加わりました"));
}

// Silhouette layers of Cape Nera at blue hour.
static void quad(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, Color c) {
    tri(ax, ay, bx, by, cx, cy, c);
    tri(ax, ay, cx, cy, dx, dy, c);
}
static void house(float x, float y, float k, bool shed) {
    Color wall = 0x3c515fff, roof = 0x162c46ff;
    quad(x - 135 * k, y - 31 * k, x, y, x, y - 85 * k, x - 135 * k, y - 103 * k, wall);
    quad(x, y, x + 109 * k, y - 25 * k, x + 109 * k, y - 99 * k, x, y - 85 * k, 0x263350ff);
    tri(x - 135 * k, y - 100 * k, x - 68 * k, y - 153 * k, x, y - 83 * k, wall);
    for (int i = 0; i < 5; i++) {
        float xx = x - (126 - 21 * i) * k, yy = y - (82 - 3 * i) * k;
        quad(xx, yy, xx + 18 * k, yy + 3 * k, xx + 18 * k, yy + 47 * k, xx, yy + 44 * k,
             i == 2 ? 0xffbe67ff : 0xf09057ff);
        line(xx, yy + 12 * k, xx + 18 * k, yy + 15 * k, 2 * k, roof);
        glow(xx + 8 * k, yy + 28 * k, 40 * k, 0xffad4285);
    }
    if (shed) {
        for (int i = 0; i < 8; i++)
            line(x + 12 * k, y - (13 + 7 * i) * k, x + 96 * k, y - (30 + 7 * i) * k, 5 * k, 0x7586a3ff);
    } else {
        quad(x + 72, y - 73, x + 99, y - 78, x + 99, y - 22, x + 72, y - 16, 0x132437ff);
        box(x + 78, y - 68, 15, 23, GOLD);
        disk(x + 92, y - 39, 2, GOLD);
        disk(x - 80, y - 122, 12, roof);
        disk(x - 80, y - 122, 8, 0xffd88eff);
        box(x - 81, y - 132, 2, 20, roof);
        for (int i = 0; i < 6; i++) {
            float a = x - 164 + 21 * i, b = y - 25 + i * 5;
            line(a, b, a, b - 22, 3, roof);
        }
        line(x - 165, y - 47, x - 59, y - 22, 3, roof);
        line(x - 165, y - 49, x - 59, y - 24, 1, GOLD);
        for (int i = 0; i < 2; i++) {
            float xx = x + (23 + i * 24) * k, yy = y - (43 + i * 4) * k;
            line(xx, yy, xx, yy - 28 * k, 12 * k, 0xffdf98ff);
        }
    }
    quad(x - 73 * k, y - 158 * k, x + 45 * k, y - 166 * k, x + 122 * k, y - 101 * k, x - 1 * k, y - 80 * k,
         roof);
    for (int i = 1; i < 8; i++)
        line(x + (-73 + 15 * i) * k, y + (-158 - i) * k, x + (-1 + 15 * i) * k, y + (-80 - 2.6f * i) * k, 1,
             0x537094ff);
    line(x - 147 * k, y - 95 * k, x - 72 * k, y - 158 * k, 8 * k, roof);
    line(x - 73 * k, y - 158 * k, x, y - 80 * k, 6 * k, 0xacc4ccff);
    line(x, y - 80 * k, x + 122 * k, y - 101 * k, 5 * k, 0x5d83a3ff);
    line(x - 145 * k, y - 95 * k, x - 73 * k, y - 158 * k, 2, 0xffdc86ff);
}
static void coast(const App *a) {
    float t = a->time;
    for (int i = 0; i < 120; i++) {
        float u = i / 119.f;
        Color c = ((Color)(23 + 209 * u * u) << 24) | ((Color)(49 + 94 * u) << 16) |
                  ((Color)(91 + 32 * u) << 8) | 255;
        box(677, 169 + 2 * i, 843, 2, c);
    }
    for (int i = 0; i < 67; i++)
        disk(690 + (i * 457) % 817, 176 + (i * 253) % 130, (i % 5) * .27f + .45f, 0xf8faffae);
    glow(895, 314, 135, 0xffaf5aba);
    disk(895, 314, 48, 0xffdfa0ff);
    disk(1374, 234, 41, 0xbacde3a8);
    disk(1383, 228, 37, 0x425886ff);
    for (int i = 0; i < 5; i++) {
        float x = 1110 + i * 22 + sin(t * .25f) * 92, y = 263 - 4 * i + sinf(i * 1.2f) * 12;
        float h = 3 * sinf(t * 4 + i);
        line(x - 6, y - h, x, y, 1.3f, INK);
        line(x, y, x + 6, y - h, 1.3f, INK);
    }
    for (int j = 0; j < 2; j++) {
        float prev = 381;
        for (int i = 0; i < 33; i++) {
            float x = 677 + i * 25.54f,
                  y = 408 - (36 - j * 15) * (1.2f + .6f * sinf(i * .48f + j) + .28f * cosf(i * 2.4f));
            quad(x, prev, x + 25.54f, y, x + 25.54f, 409, x, 409, j ? 0x394972ff : 0x746083ff);
            prev = y;
        }
    }
    box(677, 405, 843, 165, 0x265073ff);
    for (int i = 0; i < 105; i++) {
        float x = 679 + ((i * 191) % 755), y = 408 + (i * 71) % 151;
        box(x, y, 20 + (i * 37) % 59, 1, 0x96c8da77);
        if (i % 3 == 0)
            box(860 + 17 * sinf(t * .8f + i) + i % 28, 410 + i * 1.32f, 19 + i % 36, 2, 0xffc587be);
    }
    // Harbour cranes, beacons and returning ferry.
    for (int i = 0; i < 18; i++) {
        float x = 704 + i * 8, y = 402 - (i * 17) % 39;
        box(x, y, 7, 409 - y, 0x203756ff);
        box(x + 2, y + 2, 3, 2, GOLD);
    }
    line(769, 389, 769, 345, 3, INK);
    line(752, 354, 798, 354, 3, INK);
    line(769, 345, 798, 354, 1, INK);
    box(797, 354, 1, 16, INK);
    disk(769, 344, 2, GOLD);
    float f = 714 + fmodf(t * 17, 680);
    line(f - 35, 443, f, 438, 1, 0xa5e8ffff);
    tri(f - 12, 431, f, 440, f + 20, 430, 0x13223cff);
    box(f - 6, 424, 16, 7, 0xf0b079ff);
    quad(677, 570, 1160, 427, 1520, 406, 1520, 570, 0x233649ff);
    quad(677, 570, 1050, 482, 1520, 427, 1520, 570, 0x132434ff);
    if (a->p.estate > 0) {
        quad(946, 502, 1334, 443, 1464, 467, 1104, 547, 0x526273ff);
        for (int j = 0; j < 5; j++) {
            float x = 1024 - j * 10, y = 522 + j * 9;
            line(x, y, x + 47, y + 11, 7, 0x647388ff);
        }
        if (a->p.estate > 2)
            house(1340, 469, .76f, true);
        if (a->p.estate > 1)
            house(1119, 515, 1.12f, false);
        else {
            box(1100, 395, 6, 110, 0x513747ff);
            box(1061, 402, 85, 37, 0x102a48ff);
            text(1079, 408, 18, CYAN, "N - 07");
        }
    }
    if (a->p.estate > 1) {
        for (int i = 0; i < 3; i++) {
            if (!(a->p.staff & (1 << i)))
                continue;
            float x = 1120 + 20 * i, y = 530 - 4 * i;
            disk(x, y - 24, 4, INK);
            line(x, y - 19, x, y - 10, 8, i == 0 ? GOLD : i == 1 ? CYAN : PAPER);
            line(x - 1, y - 11, x - 3, y, 3, INK);
            line(x + 1, y - 11, x + 3, y, 3, INK);
        }
    }
    for (int i = 0; i < 7; i++) {
        float x = 1430 + i * 13, h = 55 + (i * 57) % 96;
        for (int j = 0; j < 3; j++)
            tri(x - 11, 485 + j * 14, x, 510 - h + j * 14, x + 12, 485 + j * 14, 0x0b1d2eff);
    }
    for (int i = 0; i < 45; i++) {
        float x = 681 + (i * 101) % 830;
        line(x, 570, x + 6, 567 - i % 12, 2, 0x386274ff);
    }
}

static void right(float x, float y, int size, Color color, const char *s) {
    text(x - measure(size, s), y, size, color, s);
}
static void hiring_draw(const App *a) {
    const Profile *p = &a->p;
    bool assign = a->option == 2;
    int total = hiring_total(p);
    const char *reason = hiring_block(p, assign);
    char buf[128];
    box(0, 0, 1600, 900, 0x010713d4);
    box(370, 143, 860, 606, 0x061529ff);
    box(370, 143, 860, 4, CYAN);
    text(408, 173, 32, PAPER, J("Hire crew", "乗員の一括雇用"));
    right(1192, 185, 17, CYAN, "CREW    /    03");
    for (int i = 0; i < 3; i++) {
        int y = 246 + i * 59;
        const Offer *o = offers + 3 + i;
        bool hired = owned(p, i + 3);
        box(408, y, 784, 52, 0x112940ff);
        box(408, y, 4, 52, hired ? CYAN : GOLD);
        text(431, y + 11, 21, PAPER, J(o->en, o->ja));
        snprintf(buf, sizeof buf, "LV %d", 1 + SDL_min(4, p->experience[i] / 3));
        text(799, y + 13, 18, DIM, buf);
        snprintf(buf, sizeof buf, "%d CR", o->cost);
        right(1166, y + 12, 20, hired ? CYAN : GOLD, hired ? J("Hired", "雇用済み") : buf);
    }
    box(408, 436, 784, 76, assign ? 0x144454ff : 0x0b2036ff);
    text(430, 444, 20, CYAN, J("TAB    Assign crew to bridge", "TAB    乗員を自動配置"));
    right(1166, 444, 20, assign ? CYAN : DIM, assign ? "ON" : "OFF");
    text(430, 477, 17, DIM,
         assign ? J("Iro pilots, Ena handles tactics, Noa runs power. P2/P3 keep their seats.",
                    "イロが操縦、エナが戦術、ノアが機関を担当。P2・P3の席は維持。")
                : J("Keep current bridge assignments.", "現在のブリッジ配置を維持します。"));
    snprintf(buf, sizeof buf, J("Total   %d CR", "雇用費合計   %d CR"), total);
    text(410, 538, 24, GOLD, buf);
    snprintf(buf, sizeof buf, J("Balance   %d   →   %d CR", "所持金   %d   →   %d CR"), p->credits,
             p->credits - total);
    right(1190, 539, 21, p->credits < total ? GOLD : PAPER, buf);
    text(410, 595, 19, reason ? GOLD : DIM,
         reason ? reason : J("Only new hires are billed.", "新たに雇う仲間の費用のみ支払います。"));
    box(408, 646, 272, 64, 0x152e46ff);
    text(440, 664, 21, PAPER, J("ESC   Cancel", "ESC   取消"));
    box(706, 646, 486, 64, reason ? 0x192c3bff : 0x166173ff);
    text(748, 664, 21, reason ? DIM : PAPER,
         assign ? (total ? J("ENTER   Hire and assign", "ENTER   雇用して配置")
                         : J("ENTER   Assign", "ENTER   配置する"))
                : J("ENTER   Confirm hire", "ENTER   一括雇用を確定"));
}

void homestead_draw(App *a) {
    const Profile *p = &a->p;
    char tmp[160];
    box(0, 0, 1600, 900, 0x030b18b4);
    text(80, 56, 17, CYAN, "BLUE MERIDIAN    /    CAPE NERA    /    N - 07");
    text(80, 88, 44, PAPER, J("A home by the sea", "海辺の我が家"));
    snprintf(tmp, sizeof tmp,
             J("%d REP       %d CLAIMS       %d CR", "信用 %d       賞金受取 %d 件       %d CR"), p->rep,
             p->claims, p->credits);
    right(1520, 97, 23, GOLD, tmp);
    text(80, 158, 17, DIM, J("PROPERTY AND CREW", "不動産と仲間"));
    for (int i = 0; i < 6; i++) {
        const Offer *o = &offers[i];
        int y = 195 + 88 * i;
        bool selected = a->cursor == i, done = owned(p, i);
        box(80, y, 550, 78, selected ? 0x114761f9 : INK);
        if (selected)
            box(80, y, 5, 78, CYAN);
        text(103, y + 10, 23, selected ? CYAN : PAPER, J(o->en, o->ja));
        const char *hint = J(o->effect, o->perk);
        if (!done && o->rep > p->rep) {
            snprintf(tmp, sizeof tmp, J("Requires %d REP", "必要な信用  %d"), o->rep);
            hint = tmp;
        } else if (!done && o->claims > p->claims)
            hint = J("Claim 2 bounties", "賞金を2件受け取る");
        text(103, y + 46, 16, DIM, hint);
        snprintf(tmp, sizeof tmp, "%d CR", o->cost);
        const char *status = done ? (i < 3 ? J("Owned", "所有済み") : J("Hired", "雇用済み")) : tmp;
        right(607, y + 12, 19, done ? CYAN : blocked(p, i) ? DIM : GOLD, status);
    }
    coast(a);
    box(677, 570, 843, 143, INK);
    const Offer *o = &offers[a->cursor];
    text(704, 588, 16, GOLD, J("PORT JOURNAL", "港の日誌"));
    const char *msg = J(o->story, o->voice);
    text(704, 622, measure(21, msg) > 785 ? 18 : 21, PAPER, msg);
    const char *reason = blocked(p, a->cursor);
    text(704, 669, 18, CYAN, reason && !owned(p, a->cursor) ? reason : J(o->effect, o->perk));
    box(80, 755, 1440, 1, 0x81c1e746);
    if (p->estate >= 2) {
        box(890, 774, 270, 63, 0x503725ff);
        box(890, 834, 270, 3, GOLD);
        text(922, 790, 21, GOLD, J("H    Enter house", "H    家に入る"));
    }
    text(80, 791, p->estate >= 2 ? 17 : 20, CYAN,
         J("UP / DOWN   Select       TAB   Property / crew       ENTER   Buy or hire       ESC   Back",
           "上下    選択        TAB    不動産・仲間を切替        ENTER    購入・雇用        ESC    戻る"));
    box(1180, 774, 340, 63, 0x12485aff);
    text(1211, 790, 21, CYAN, J("B    Hire crew", "B    一括雇用・自動配置"));
    if (a->option)
        hiring_draw(a);
}
int homestead_test(void) {
    App a = {.preview = true, .op = 6};
    a.p.credits = 3000;
    if (!homestead_tap(&a, 1240, 790) || !a.option)
        return 1;
    homestead_key(&a, SDLK_RETURN);
    if (a.p.staff || a.p.credits != 3000)
        return 1;
    homestead_key(&a, SDLK_ESCAPE);
    a.p.estate = 1;
    a.p.staff = 1;
    a.p.credits = 1749;
    a.p.seat[1] = 3;
    homestead_key(&a, SDLK_b);
    homestead_key(&a, SDLK_RETURN);
    if (a.p.credits != 1749 || a.p.staff != 1)
        return 1;
    a.p.credits = 1750;
    homestead_tap(&a, 600, 449);
    homestead_tap(&a, 900, 665);
    if (a.option || a.p.credits || a.p.staff != 7 || a.p.seat[0] != 2 || a.p.seat[1] != 3 || a.p.seat[2] != 2)
        return 1;
    a = (App){.preview = true, .op = 6};
    a.p.credits = 7300;
    homestead_key(&a, SDLK_RETURN);
    if (a.p.estate || a.p.credits != 7300)
        return 1;
    a.p.rep = 260;
    for (int i = 0; i < 6; i++) {
        if (i == 2) {
            homestead_key(&a, SDLK_RETURN);
            if (a.p.estate != 2 || a.p.credits != 4000)
                return 1;
            a.p.claims = 2;
        }
        homestead_key(&a, SDLK_RETURN);
        homestead_key(&a, SDLK_RETURN);
        homestead_key(&a, SDLK_DOWN);
    }
    return a.cursor || a.p.staff != 7 || a.p.estate != 3 || a.p.credits != 100;
}
