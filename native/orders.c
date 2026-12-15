#include "crew_ai.h"
#include "ops.h"
#include <stdio.h>
#include <string.h>

#define L(j, e) (english ? (e) : (j))
#define WHITE 0xe7f5ffff
#define AQUA 0x6ff5edff
#define GOLD 0xffc571ff
#define DIM 0x9bb6d1ff
typedef struct {
    int id;
    const char *ja, *en, *hint, *desc;
} Order;
#define AUTO {0, "状況判断", "Adaptive", "担当者の判断に戻す", "Return control to the assigned operator"}
#define WAIT {4, "待機", "Stand by", "自動操作を停止", "Suspend automatic actions"}
static const Order list[4][8] = {
    {AUTO,
     {1, "追撃態勢", "Pursuit", "接近・集中指示・推進優先", "Close in, focus wings, prioritize drive"},
     {2, "防御態勢", "Defensive", "推力を温存し、僚機に護衛を指示",
      "Conserve boost, guard and restore shields"},
     WAIT},
    {AUTO,
     {1, "追撃", "Close in", "遠方の目標に向けて加速", "Allow boost on aligned approaches"},
     {2, "推力温存", "Conserve boost", "ブーストを使わず追尾", "Track without boost"},
     WAIT,
     {5, "針路維持", "Hold heading", "自動追尾を解除", "Disengage automatic pursuit"},
     {6, "制動", "Brake", "リアル操縦の制動を維持", "Apply braking in real flight"}},
    {AUTO,
     {1, "集中指示", "Focus", "僚機に集中指示を出す", "Focus wings on the selected contact"},
     {2, "護衛指示", "Guard", "僚機を護衛に回す", "Assign wings to screen the ship"},
     WAIT,
     {5, "目標を固定", "Hold target", "現在の目標が有効な間は維持", "Keep the current valid contact"},
     {6, "最寄りの敵", "Nearest hostile", "距離の近い敵を優先", "Prioritize close contacts"},
     {7, "重型を優先", "Heavy first", "重戦闘機を先に追う", "Prefer heavy contacts"},
     {8, "救助優先", "Rescue first", "救難艇を先に捜索", "Search for rescue pods first"}},
    {AUTO,
     {1, "推進優先", "Propulsion", "推進系に優先配電", "Route power to the drive"},
     {2, "防壁維持", "Shield support", "防壁46%以下で緊急給電", "Transfer at or below 46% shield"},
     {3, "冷却優先", "Cooling", "熱量75%以上で緊急給電", "Transfer at or above 75% heat"},
     WAIT,
     {5, "電力温存", "Reserve power", "均等配電、緊急給電なし", "Balance power without transfers"},
     {6, "船体修復", "Hull repair", "船体78%以下で緊急給電", "Transfer at or below 78% hull"},
     {7, "推力回復", "Restore boost", "推力35%以下で緊急給電", "Transfer at or below 35% boost"}}};
static const char *categories[][2] = {
    {"全担当", "All stations"}, {"操縦", "Helm"}, {"戦術", "Tactics"}, {"機関", "Engineering"}};
static int count(const App *a, int cat) { return (int[]){4, a->g.realistic ? 6 : 5, 8, 8}[cat]; }
static const char *name(const Order *o) { return L(o->ja, o->en); }
const char *order_name(int role, int id) {
    for (int i = 0; i < 8; i++)
        if (list[role + 1][i].id == id)
            return name(&list[role + 1][i]);
    return "-";
}
static int recipients(const App *a, int category) {
    int mask = 0;
    for (int i = 0; i < 3; i++)
        if ((!category || i + 1 == category) && (a->p.seat[i] == 1 || a->p.seat[i] == 2))
            mask |= 1 << i;
    return mask;
}
static void transmit(App *a) {
    int cat = a->crew.category, slot = a->crew.choice, mask = recipients(a, cat);
    if (!mask) {
        crew_key(a, SDLK_BACKSPACE);
        if (cat)
            a->crew.row = cat - 1;
        return;
    }
    const Order *o = &list[cat][slot];
    bool held = false;
    for (int i = 0; i < 3; i++)
        if (mask & (1 << i)) {
            a->crew.directive[i] = o->id;
            a->crew.timer[i] = 0;
            held |= a->crew.hold[i] > 0;
        }
    int code = cat * 10 + slot + 1;
    for (int i = 0; i < 3; i++) {
        int prev = a->crew.recent[i];
        a->crew.recent[i] = code;
        if (prev == code)
            break;
        code = prev;
    }
    char s[144];
    snprintf(s, sizeof s, "%s    /    %s    %s", cat ? crew_owner(a, cat - 1) : categories[0][english],
             name(o), held ? L("手動操作後に実行", "After override") : L("受信", "Received"));
    notify(a, s);
    a->crew.orders = false;
    audio_event(SOUND_PANEL);
}
void orders_key(App *a, SDL_Keycode k) {
    if (!a->crew.orders) {
        a->crew.orders = true;
        a->crew.step = a->crew.category = a->crew.choice = 0;
        a->notice_until = 0;
        audio_event(SOUND_DEPLOY);
        return;
    }
    if (k == SDLK_INSERT) {
        auto_key(a);
        return;
    }
    int step = a->crew.step;
    if (k == SDLK_9 || k == SDLK_ESCAPE) {
        if (k == SDLK_ESCAPE && step)
            a->crew.step--;
        else
            a->crew.orders = false;
        audio_event(SOUND_RETRACT);
        return;
    }
    if (!step && (k == SDLK_r || (k >= SDLK_5 && k <= SDLK_7))) {
        int code = a->crew.recent[k == SDLK_r ? 0 : k - SDLK_5] - 1;
        if (code < 0)
            return;
        a->crew.category = code / 10;
        a->crew.choice = code % 10;
        if (a->crew.choice < count(a, a->crew.category))
            a->crew.step = 2;
        else
            a->crew.choice = 0;
        return;
    }
    if (step == 2) {
        if (k == SDLK_RETURN || k == SDLK_KP_ENTER)
            transmit(a);
        return;
    }
    int n = step ? count(a, a->crew.category) : 4;
    int *cursor = step ? &a->crew.choice : &a->crew.category;
    if (k >= SDLK_1 && k < SDLK_1 + n) {
        *cursor = k - SDLK_1;
        k = SDLK_RETURN;
    }
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
        if (!step)
            a->crew.choice = 0;
        a->crew.step++;
        audio_event(SOUND_ROCKER);
        return;
    }
    if (k == SDLK_UP || k == SDLK_DOWN) {
        int rows = (n + 1) / 2;
        int row = (*cursor / 2 + rows + (k == SDLK_UP ? -1 : 1)) % rows;
        int next = row * 2 + *cursor % 2;
        *cursor = next < n ? next : n - 1;
        return;
    }
    int dir = k == SDLK_LEFT ? -1 : k == SDLK_RIGHT ? 1 : 0;
    if (dir)
        *cursor = (*cursor + n + dir) % n;
}
void orders_mouse(App *a, float x, float y, bool click) {
    if (click && x >= 1210 && y >= 93 && y < 167) {
        orders_key(a, SDLK_9);
        return;
    }
    if (click && x > 322 && x < 531 && y >= 736 && y <= 807) {
        orders_key(a, SDLK_ESCAPE);
        return;
    }
    if (!a->crew.step && click && y >= 462 && y < 518) {
        if (x >= 330 && x < 790)
            auto_key(a);
        else if (x >= 810 && x < 1270) {
            a->crew.orders = false;
            berth_request(a);
        }
        return;
    }
    if (a->crew.step == 2) {
        if (click && x >= 823 && x < 1270 && y >= 562 && y <= 645)
            transmit(a);
        return;
    }
    if (a->crew.step == 0 && y >= 588 && y < 689) {
        for (int j = 0; j < 3; j++) {
            int code = a->crew.recent[j] - 1;
            if (code < 0)
                break;
            if (click && x >= 330 + j * 319 && x < 637 + j * 319) {
                orders_key(a, SDLK_5 + j);
                return;
            }
        }
    }
    int n = a->crew.step ? count(a, a->crew.category) : 4;
    for (int i = 0; i < n; i++) {
        float l = 330 + 480 * (i % 2), top = 246 + 110 * (i / 2);
        if (x >= l && x < l + 460 && y >= top && y < top + 98) {
            if (a->crew.step)
                a->crew.choice = i;
            else
                a->crew.category = i;
            if (click)
                orders_key(a, SDLK_RETURN);
            return;
        }
    }
}
void orders_draw(const App *a) {
    int step = a->crew.step, cat = a->crew.category, sel = a->crew.choice;
    bool slow = a->p.seat[1] != 3 && a->p.seat[2] != 3;
    box(0, 0, 1600, 900, 0x0208146b);
    box(300, 85, 1000, 732, 0x03101ff0);
    box(300, 85, 1000, 3, AQUA);
    text(330, 108, 30, WHITE, L("ブリッジ指示", "Bridge orders"));
    text(918, 119, 18, AQUA, slow ? "FLIGHT    /    x0.25" : "FLIGHT    /    LIVE");
    text(1226, 104, 30, WHITE, "×");
    const char *path[] = {L("担当カテゴリ", "Station"), L("指示内容", "Directive"), L("送信確認", "Confirm")};
    for (int i = 0; i < 3; i++) {
        float x = 330 + i * 319;
        box(x, 174, 304, 48, i == step ? 0x19465fff : 0x0b2033ff);
        text(x + 16, 185, 19, i == step ? AQUA : DIM,
             i == 0 && step        ? categories[cat][english]
             : i == 1 && step == 2 ? name(&list[cat][sel])
                                   : path[i]);
    }
    if (step < 2) {
        int n = step ? count(a, cat) : 4;
        for (int i = 0; i < n; i++) {
            bool active = i == (step ? sel : cat);
            float x = 330 + 480 * (i % 2), y = 246 + 110 * (i / 2);
            box(x, y, 460, 98, active ? 0x193d55ff : 0x0b2134ea);
            box(x, y, 3, 98, active ? GOLD : 0x305068ff);
            char key[8];
            snprintf(key, sizeof key, "%d", i + 1);
            text(x + 19, y + 15, 21, GOLD, key);
            text(x + 64, y + 12, 23, WHITE, step ? name(&list[cat][i]) : categories[i][english]);
            const char *sub = step ? L(list[cat][i].hint, list[cat][i].desc)
                              : i  ? crew_owner(a, i - 1)
                                   : L("艦載 AI と雇用乗員", "AI and hired crew");
            text(x + 64, y + 55, 16, DIM, sub);
            if (!step && i) {
                const char *state =
                    recipients(a, i) ? order_name(i - 1, a->crew.directive[i - 1]) : L("手動", "Manual");
                text(x + 432 - measure(16, state), y + 55, 16, AQUA, state);
            }
        }
        if (!step) {
            box(330, 462, 460, 56, 0x12404bff);
            box(810, 462, 460, 56, 0x15354aff);
            const char *modes[] = {L("解除", "Off"), L("全自動", "Full"), L("射撃のみ", "Fire only")};
            text(349, 476, 19, AQUA, L("INS   戦闘AI 切替", "INS   Combat AI"));
            text(621, 476, 19, GOLD, modes[a->copilot.mode]);
            text(830, 476, 19, AQUA,
                 a->market.approach ? L("入港申請を取り消す", "Cancel docking")
                                    : L("ステーションに着艦して降りる", "Dock and disembark"));
            text(330, 529, 18, AQUA,
                 L("最近の指示    /    R で直前の指示を確認", "Recent orders    /    R to review last"));
            for (int i = 0; i < 3; i++) {
                int code = a->crew.recent[i] - 1;
                if (code < 0) {
                    if (!i)
                        text(330, 607, 18, DIM,
                             L("この出撃で送った指示を3件まで表示", "Up to three orders from this sortie"));
                    break;
                }
                float x = 330 + 319 * i;
                box(x, 588, 307, 91, 0x15354aff);
                text(x + 17, 600, 17, GOLD, (const char *[]){"5", "6", "7"}[i]);
                text(x + 48, 600, 17, AQUA, categories[code / 10][english]);
                text(x + 17, 630, 21, WHITE, name(&list[code / 10][code % 10]));
            }
        }
    } else {
        const Order *o = &list[cat][sel];
        int mask = recipients(a, cat);
        text(332, 258, 34, WHITE, name(o));
        text(334, 319, 20, AQUA, L(o->hint, o->desc));
        for (int i = 0; i < 3; i++) {
            float x = 332 + i * 319;
            bool dest = mask & (1 << i);
            box(x, 395, 301, 114, dest ? 0x123e50ff : 0x112131ff);
            text(x + 16, 412, 19, dest ? AQUA : DIM, categories[i + 1][english]);
            text(x + 16, 455, 22, dest ? WHITE : DIM, crew_owner(a, i));
            text(x + 168, 458, 16, dest ? GOLD : DIM, dest ? L("送信先", "SEND") : L("対象外", "SKIP"));
        }
        text(333, 581, 18, DIM,
             mask ? L("手動操作と航行制御を優先", "Manual and transit controls take priority")
                  : L("担当する AI・乗員を設定してください", "Assign AI or hired crew first"));
        box(823, 562, 447, 83, GOLD);
        text(865, 586, 22, 0x061324ff,
             mask ? L("ENTER    指示を送信", "ENTER    Send order")
                  : L("ENTER    ブリッジ配置へ", "ENTER    Assign stations"));
    }
    text(331, 754, 19, AQUA, L("ESC    戻る", "ESC    Back"));
    text(626, 754, 17, DIM,
         L("数字・クリックで選択      BACKSPACE   配置      9   閉じる",
           "Number / Click    Select     Backspace    Crew     9    Close"));
}
int orders_test(void) {
    App a = {.preview = true};
    a.p.seat[1] = 1;
    a.p.seat[2] = 3;
    orders_key(&a, SDLK_9);
    orders_key(&a, SDLK_1);
    orders_key(&a, SDLK_2);
    if (a.crew.directive[1] || a.crew.step != 2)
        return 1;
    orders_key(&a, SDLK_ESCAPE);
    orders_key(&a, SDLK_3);
    orders_key(&a, SDLK_RETURN);
    if (a.crew.orders || a.crew.directive[1] != 2 || a.crew.directive[2])
        return 1;
    orders_key(&a, SDLK_9);
    orders_key(&a, SDLK_r);
    if (a.crew.step != 2 || a.crew.choice != 2)
        return 1;
    orders_key(&a, SDLK_9);
    orders_key(&a, SDLK_9);
    orders_mouse(&a, 908, 404, true);
    orders_mouse(&a, 944, 417, true);
    orders_mouse(&a, 1010, 598, true);
    if (!a.crew.open || a.crew.directive[2])
        return 1;
    crew_key(&a, SDLK_1);
    crew_key(&a, SDLK_RETURN);
    if (!a.crew.orders || a.crew.step != 2 || a.crew.directive[2])
        return 1;
    orders_key(&a, SDLK_RETURN);
    if (a.crew.orders || a.crew.directive[2] != AI_COOL)
        return 1;
    orders_key(&a, SDLK_9);
    orders_key(&a, SDLK_DOWN);
    if (a.crew.category != 2)
        return 1;
    orders_key(&a, SDLK_6);
    return a.crew.step != 2 || a.crew.category != 0 || a.crew.choice != 2 || a.crew.directive[2] != AI_COOL;
}
