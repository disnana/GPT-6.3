#include "ops.h"
#include <math.h>
#include <stdio.h>

#define SAY(en, ja) (english ? (en) : (ja))
#define ICE 0x83f3edff
#define GOLD 0xffc576ff
#define SNOW 0xf4faffff
#define DUST 0xaec6d9ff
#define INK 0x071428ef

// Only the two open assignments can pay. The caller writes the chapter and
// wallet in the same save as the freight or bounty transaction.
static void resolve(App *a, bool guild) {
    Profile *p = &a->p;
    int credits = SDL_min(9999999 - p->credits, guild ? 700 : 420);
    int rep = SDL_min(9999999 - p->rep, guild ? 60 : 120);
    p->chapter = guild ? 5 : 4;
    p->credits += credits;
    p->rep += rep;
    a->career.renown += rep;
    if (guild)
        a->reward += credits;
}
void journal_delivered(App *a) {
    if (a->p.chapter == 2)
        resolve(a, false);
}
void journal_finish(App *a) {
    if (a->g.status != 1)
        return;
    if (a->p.chapter == 0 && a->mode == 0 && a->mission == 0 && a->g.rescued >= 3)
        a->p.chapter = 1;
    else if (a->p.chapter == 3 && a->bounty.price > 0 && a->bounty.settled && a->bounty.down &&
             a->bounty.scan >= 1)
        resolve(a, true);
}
void journal_key(App *a, SDL_Keycode key) {
    if (a->op != 9 || a->p.chapter != 1)
        return;
    switch (key) {
    case SDLK_LEFT:
    case SDLK_RIGHT:
    case SDLK_UP:
    case SDLK_DOWN:
    case SDLK_TAB:
        a->cursor = !a->cursor;
        if (!a->preview)
            audio_event(0);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
        a->p.chapter = a->cursor ? 3 : 2;
        save_profile(a);
        if (!a->preview)
            audio_event(1);
        break;
    }
}
void journal_tap(App *a, float x, float y) {
    if (a->op != 9)
        return;
    if (x >= 1310 && x < 1504 && y >= 69 && y < 126) {
        open_ops(a, 0);
        return;
    }
    if (a->p.chapter != 1 || y < 590 || y >= 735)
        return;
    for (int i = 0; i < 2; i++) {
        float left = 96 + i * 716;
        if (x >= left && x < left + 692) {
            a->cursor = i;
            journal_key(a, SDLK_RETURN);
            return;
        }
    }
}
static const char *task(const Profile *p) {
    switch (p->chapter) {
    case 0:
        return SAY("Rescue all three in Mission 01", "通常作戦 01 で3人を救助");
    case 1:
        return SAY("Choose who gets the log", "灯台の記録を誰に渡すか選択");
    case 2:
        return SAY("Deliver freight at HAVEN", "HAVEN に交易品を納品");
    case 3:
        return SAY("Claim a verified bounty", "識別を終えた懸賞首を討伐");
    default:
        return p->estate < 2 ? SAY("Build a house for the epilogue", "家を建てて後日談を読む")
                             : SAY("Epilogue at your house", "自宅に届いた手紙を読む");
    }
}
void journal_banner(App *a) {
    if (a->page != HOME && a->page != REPORT)
        return;
    box(580, 690, 420, 100, INK);
    box(580, 690, 4, 100, GOLD);
    text(603, 706, 19, GOLD, SAY("J    /    The Cape Light", "J    /    岬の灯"));
    text(603, 745, 20, SNOW, task(&a->p));
}
static void lighthouse(float t, bool lit, bool home) {
    box(1035, 196, 469, 340, 0x082339ff);
    disk(1341, 299, 65, 0xffc779ff);
    disk(1358, 291, 62, 0x082339ff);
    for (int i = 0; i < 31; i++)
        disk(1045 + i * 113 % 442, 204 + i * 37 % 174, .7f + (i % 3) * .3f, 0xd0eafebd);
    box(1035, 427, 469, 109, 0x194258ff);
    for (int i = 0; i < 88; i++) {
        float x = 1048 + ((i * 73) % 408) + 8 * sinf(t + i);
        box(x, 429 + i * 61 % 101, 13 + i % 26, 1, i % 7 ? 0x79ced867 : 0xffcb7867);
    }
    tri(1035, 414, 1115, 395, 1422, 536, 0x102037ff);
    tri(1035, 414, 1422, 536, 1035, 536, 0x102037ff);
    tri(1136, 440, 1161, 307, 1189, 439, 0xffdeb1ff);
    box(1150, 309, 24, 123, 0xd1ced1ff);
    box(1146, 358, 31, 19, 0xa85c58ff);
    box(1142, 307, 40, 8, 0x253353ff);
    box(1151, 284, 22, 23, lit ? GOLD : DUST);
    tri(1144, 284, 1162, 265, 1180, 284, INK);
    if (lit) {
        float y = 302 + 63 * sinf(.85f * t);
        tri(1162, 295, 1504, y - 38, 1504, y + 38, 0xffd98846);
        glow(1162, 295, 91, 0xffba67ff);
        disk(1162, 295, 5, SNOW);
    }
    if (home) {
        box(1220, 422, 66, 36, 0x22374dff);
        tri(1213, 422, 1252, 396, 1294, 422, INK);
        for (int i = 0; i < 3; i++)
            box(1228 + i * 19, 430, 11, 16, GOLD);
        glow(1250, 437, 64, 0xffb7468f);
    }
}
void journal_draw(App *a) {
    Profile *p = &a->p;
    int c = p->chapter;
    bool home = p->estate >= 2, guild = c == 3 || c == 5;
    const char *title, *one, *two;
    if (!c) {
        title = SAY("A fourth signal", "四つ目の信号");
        one = SAY("Three rescue pods. Four signals on the same frequency.",
                  "救命ポッドは三つ。同じ周波数で四つの信号が鳴る。");
        two = SAY("The last one belongs to a lighthouse that went dark years ago.",
                  "最後の一つは、何年も前に消えたネラ岬の灯台からだ。");
    } else if (c == 1) {
        title = SAY("A name in the static", "雑音の中の名前");
        one = SAY("A survivor hands you a log. It maps a safe passage through the reef.",
                  "救助した一人が手渡した灯台日誌。暗礁を抜ける道が記されていた。");
        two = SAY("The last entry names the pilot selling false bearings to raiders.",
                  "最後の頁には、海賊に偽の誘導信号を売った水先人の名がある。");
    } else if (c == 2) {
        title = SAY("An open channel", "みんなの航路");
        one = SAY("The port broadcasts the route. A ferry asks for one last favor.",
                  "港は航路を公開した。連絡船から、もう一つ頼みがあるという。");
        two = SAY("Carry a replacement lamp with your next shipment to HAVEN.",
                  "次の交易便で HAVEN まで灯台の替え電球を運んでほしい。");
    } else if (c == 3) {
        title = SAY("A borrowed voice", "借り物の声");
        one = SAY("The guild recognizes the false signal in a wanted ship's callsign.",
                  "組合が懸賞首の通信から、偽の誘導信号を見つけた。");
        two = SAY("Identify the ship before the fight. The guild needs a clean recording.",
                  "組合が欲しいのは声の証拠だ。交戦前に相手を識別しよう。");
    } else if (home) {
        title = SAY("A letter on the kitchen table", "台所のテーブルに手紙が一通");
        one = guild ? SAY("The keeper sent the old brass key. Your name is on the next watch.",
                          "灯台守から真鍮の鍵が届いた。次の当番には君の名がある。")
                    : SAY("Three ferry tickets came with the letter. One for each life you saved.",
                          "同封の連絡船の切符は三枚。あの日助けた人数と同じだ。");
        two = guild ? SAY("You turn the lamp toward the sea. Someone at home waves back.",
                          "海に向けて灯を回す。岬の我が家で、誰かが手を振った。")
                    : SAY("The three are coming for supper. You put another leaf in the table.",
                          "三人が夕食に来る。君は食卓を窓際まで広げた。");
    } else {
        title = SAY("The keeper writes", "灯台守からの便り");
        one = guild ? SAY("The false beacon is silent. Tonight the keeper lights the real one.",
                          "偽の信号は止んだ。今夜、灯台守は本物の灯をともす。")
                    : SAY("The ferry sails again. Its passengers wave as the lamp comes alive.",
                          "連絡船が戻ってきた。灯台が光り、乗客が一斉に手を振る。");
        two = SAY("A letter awaits a permanent address on Cape Nera.",
                  "宛先の決まらない手紙が一通、ネラ岬の郵便局で待っている。");
    }
    box(0, 0, 1600, 900, 0x020d1beb);
    text(96, 65, 42, GOLD, SAY("The Cape Light", "岬の灯"));
    box(1310, 69, 194, 57, 0x15344aff);
    text(1340, 82, 21, ICE, SAY("ESC    Back", "ESC    戻る"));
    lighthouse(a->time, c >= 4, home);
    text(97, 214, 20, ICE, "NERA    /    07");
    text(96, 265, 37, SNOW, title);
    text(96, 351, 22, SNOW, one);
    text(96, 401, 22, SNOW, two);
    text(96, 488, 22, GOLD, task(p));
    if (c == 1) {
        for (int i = 0; i < 2; i++) {
            float x = 96 + i * 716;
            box(x, 590, 692, 145, a->cursor == i ? 0x15556eff : 0x102638ff);
            if (i == a->cursor)
                box(x, 590, 5, 145, ICE);
            text(x + 24, 611, 25, SNOW,
                 i ? SAY("Hand it to the guild", "組合に日誌を預ける")
                   : SAY("Publish the route", "港で航路を公開する"));
            text(x + 24, 664, 21, GOLD,
                 i ? SAY("Claim a bounty     +700 CR    +60 REP", "賞金を受け取る    +700 CR    信用 +60")
                   : SAY("Deliver freight     +420 CR    +120 REP", "交易品を納品    +420 CR    信用 +120"));
        }
        text(96, 787, 20, DUST,
             SAY("Arrows to choose. Enter or click to commit. This decision is final.",
                 "左右で選択。ENTER またはクリックで確定。選択後は変更できません。"));
    } else {
        const char *guide =
            c == 0   ? SAY("Select normal Mission 01. Press L to approach the pods and defeat all enemies.",
                           "通常作戦 01 で L を使い救命ポッドに接近。全員を救い、敵を全滅させよう。")
            : c == 2 ? SAY("M at port to buy freight. Launch, then press P and dock at HAVEN.",
                           "母港で M を押し、交易品を仕入れて出撃。P で HAVEN に向かい納品しよう。")
            : c == 3 ? SAY("Select the marked bounty. Hold SPACE for one second within 450 m, then defeat it "
                           "and win.",
                           "懸賞首を選び、450 m 以内で SPACE を1秒長押し。撃破後に作戦を達成しよう。")
            : home   ? SAY("End of the log", "日誌の最後の頁")
                     : SAY("Press D at home to buy the plot and build a house, then reopen this log.",
                           "母港で D を押して土地と家を購入し、この日誌を開き直そう。");
        box(96, 590, 1408, 145, 0x102638ff);
        text(120, 616, 21, SNOW, guide);
        if (c >= 2)
            text(120, 670, 20, ICE, guild ? "700 CR    /    60 REP" : "420 CR    /    120 REP");
    }
}
int journal_test(void) {
    for (int guild = 0; guild < 2; guild++) {
        App a = {.preview = true, .op = 9, .mode = 3};
        a.g.status = 1;
        a.g.rescued = 3;
        journal_finish(&a);
        a.mode = 0;
        a.g.status = 2;
        journal_finish(&a);
        a.g.status = 1;
        a.g.rescued = 2;
        journal_finish(&a);
        if (a.p.chapter != 0)
            return 1;
        a.g.rescued = 3;
        journal_finish(&a);
        if (a.p.chapter != 1)
            return 1;
        if (guild) {
            journal_key(&a, SDLK_RIGHT);
            journal_key(&a, SDLK_RETURN);
        } else
            journal_tap(&a, 250, 675);
        journal_tap(&a, guild ? 250 : 910, 661);
        if (a.p.chapter != 2 + guild)
            return 1;
        journal_finish(&a);
        if (a.p.credits || a.p.rep)
            return 1;
        a.bounty = (bountyState){.price = 135, .down = true, .scan = 1, .settled = true};
        for (int i = 0; i < 2; i++) {
            journal_finish(&a);
            journal_delivered(&a);
        }
        if (a.p.chapter != 4 + guild || a.p.credits != (guild ? 700 : 420) || a.p.rep != (guild ? 60 : 120))
            return 1;
    }
    return 0;
}
