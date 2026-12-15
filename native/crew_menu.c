#include "app.h"
#include <math.h>
#include <stdio.h>

#define L(ja, en) (english ? (en) : (ja))
#define WHITE 0xeaf7ffff
#define CYAN 0x78f9eaff
#define GOLD 0xffc56fff
#define DIM 0xa2bfd4ff
#define INK 0x051221ff
#define TAU 6.283185307f

static void center(float x, float y, float size, Color c, const char *s) {
    text(x - measure(size, s) * .5f, y, size, c, s);
}

static void insignia(float x, float y, int station, float phase, Color c) {
    glow(x, y, 72, (c & 0xffffff00u) | 80);
    ring(x, y, 44, 1.4f, (c & 0xffffff00u) | 115);
    for (int i = 0; i < 24; i++) {
        float angle = i * TAU / 24;
        float u = cosf(angle), v = sinf(angle);
        line(x + 39 * u, y + 39 * v, x + 42 * u, y + 42 * v, i % 6 ? 1 : 4, c);
    }
    if (station == 0) {
        tri(x, y - 30, x - 23, y + 21, x, y + 9, c);
        tri(x, y - 30, x + 23, y + 21, x, y + 9, 0x3787b3ff);
        tri(x, y + 14, x - 5, y + 20, x + 5, y + 20, WHITE);
    } else if (station == 1) {
        ring(x, y, 28, 1.4f, c);
        ring(x, y, 15, 1, 0x88b9efaa);
        line(x, y, x + 28 * cosf(phase), y + 28 * sinf(phase), 2, c);
        disk(x + 16, y - 12, 3.5f, GOLD);
        disk(x - 7, y + 8, 3.5f, WHITE);
        disk(x - 15, y - 15, 2.5f, c);
    } else {
        for (int j = 0; j < 6; j++) {
            float a = j * TAU / 6 + phase * .28f, b = a + .8f;
            line(x + 26 * cosf(a), y + 26 * sinf(a), x + 26 * cosf(b), y + 26 * sinf(b), 6, c);
        }
        tri(x + 8, y - 19, x - 12, y + 3, x + 2, y + 3, WHITE);
        tri(x - 8, y + 19, x + 12, y - 3, x - 2, y - 3, c);
    }
}

static void card(const App *a, int i, int pads) {
    static const char *const role[][2] = {
        {"操縦席", "Helm"}, {"戦術席", "Tactics"}, {"機関席", "Engineering"}};
    static const char *const crew[][2] = {{"イロ", "Iro"}, {"エナ", "Ena"}, {"ノア", "Noa"}};
    static const int flag[] = {1, 4, 2}, cost[] = {550, 950, 800};
    static const char *const task[][2] = {
        {"操縦   /   回避   /   射撃", "Flight   /   Evasion   /   Fire"},
        {"索敵   /   目標選択   /   艦隊指揮", "Radar   /   Targeting   /   Fleet orders"},
        {"電力配分   /   緊急給電", "Power routing   /   Emergency supply"}};
    bool selected = a->crew.row == i;
    int mode = a->p.seat[i];
    int pad = 1 + (i == 2 && a->p.seat[1] == 3);
    bool hired = (a->p.staff & flag[i]) != 0;
    float x = 90 + 480 * i, y = 245;
    Color accent = (Color[]){CYAN, 0x88bfffff, GOLD}[i];
    Color muted = (accent & 0xffffff00u) | 88;
    char buf[128];
    box(x, y, 460, 390, selected ? 0x102c43f7 : 0x071729f2);
    box(x, y, 460, selected ? 4 : 2, selected ? accent : muted);
    box(x, y + 388, 460, 2, selected ? accent : muted);
    if (selected) {
        box(x, y, 2, 390, accent);
        box(x + 458, y, 2, 390, accent);
    }
    snprintf(buf, sizeof buf, "0%d    /    %s", i + 1, (const char *[]){"FLT", "TAC", "ENG"}[i]);
    text(x + 27, y + 24, 17, accent, buf);
    text(x + 25, y + 50, 34, WHITE, role[i][english]);
    insignia(x + 381, y + 74, i, a->time * a->p.motion * .24f, accent);
    text(x + 27, y + 106, 18, DIM, task[i][english]);
    box(x + 22, y + 156, 416, 76, selected ? accent : 0x14324cff);
    Color fg = selected ? INK : WHITE;
    if (selected) {
        for (int n = -1; n <= 1; n += 2) {
            float tx = x + 230 + n * 181;
            line(tx, y + 194, tx - 9 * n, y + 184, 3, fg);
            line(tx, y + 194, tx - 9 * n, y + 204, 3, fg);
        }
    }
    snprintf(buf, sizeof buf, L("プレイヤー %d", "Player %d"), pad + 1);
    const char *who = mode == 0   ? L("船長", "Captain")
                      : mode == 1 ? L("艦載 AI", "Ship AI")
                      : mode == 2 ? crew[i][english]
                                  : buf;
    center(x + 230, y + 173, 29, fg, who);
    int modes = i ? 4 : 3;
    for (int k = 0; k < modes; k++)
        box(x + 230 - 19 * modes + k * 38 + 3, y + 244, 32, 3, mode == k ? accent : 0x355169ff);
    if (mode == 3) {
        if (pad <= pads)
            snprintf(buf, sizeof buf, L("パッド %d   /   テンキー", "Gamepad %d   /   Numpad"), pad);
        else
            snprintf(buf, sizeof buf, L("テンキー   /   パッド %d 未接続", "Numpad   /   Pad %d offline"),
                     pad);
    } else {
        snprintf(buf, sizeof buf, "%s",
                 mode == 0   ? L("船長が操作", "Captain controls")
                 : mode == 1 ? L("自動制御", "Autonomous control")
                             : L("乗員に委任", "Assigned to crew"));
    }
    text(x + 27, y + 264, 20, accent, buf);
    box(x + 27, y + 309, 406, 1, 0x55779188);
    if (hired)
        snprintf(buf, sizeof buf, L("%s    /    乗艦中", "%s    /    On board"), crew[i][english]);
    else
        snprintf(buf, sizeof buf, L("%s    /    雇用費  %d CR", "%s    /    Hire for %d CR"),
                 crew[i][english], cost[i]);
    text(x + 27, y + 333, 19, hired ? CYAN : DIM, buf);
}

void crew_menu(const App *a) {
    int pads = crew_pads();
    int players = 1 + (a->p.seat[1] == 3) + (a->p.seat[2] == 3);
    char buf[96];
    box(0, 0, 1600, 900, 0x010a17be);
    text(90, 51, 18, CYAN, "STARFALL     /     BRIDGE   03");
    text(86, 80, 49, WHITE, L("ブリッジ配置", "Bridge assignments"));
    snprintf(buf, sizeof buf,
             L("参加人数    %d / 3        接続パッド    %d", "Players    %d / 3        Gamepads    %d"),
             players, pads);
    text(1510 - measure(23, buf), 99, 23, CYAN, buf);
    box(90, 162, 1420, 1, 0x71cce06c);
    text(90, 185, 21, WHITE,
         L("0    全席を船長が操作       1 / 2 / 3    人数で自動配置",
           "0    Captain only       1 / 2 / 3    Set player count"));
    const char *hint = L("母港の D で土地を購入して乗員を雇用", "Buy a plot and hire crew at home with D");
    text(1510 - measure(19, hint), 187, 19, DIM, hint);
    for (int i = 0; i < 3; i++)
        card(a, i, pads);
    box(90, 661, 1420, 112, 0x081b30ee);
    text(114, 676, 19, 0x88bfffff, L("戦術席", "Tactics"));
    text(114, 724, 19, GOLD, L("機関席", "Engineering"));
    text(288, 676, 19, WHITE,
         L("7 / X   目標        8 / Y   陣形        9 / B   指示        4 / A   レーダー",
           "7 / X   Target        8 / Y   Formation        9 / B   Order        4 / A   Radar"));
    text(
        288, 724, 19, WHITE,
        L("1 / X   均等        2 / Y   推進        3 / B   冷却        0 / A   防壁        . / RB   緊急給電",
          "1 / X   Balanced        2 / Y   Thrust        3 / B   Cooling        0 / A   Shields        . / "
          "RB   Transfer"));
    const char *source = L("テンキー / パッド", "Numpad / Pad");
    text(1482 - measure(16, source), 677, 16, DIM, source);
    text(
        90, 813, 21, CYAN,
        L("上下   席を選択      左右   担当を変更", "Up / Down   Select station      Left / Right   Assign"));
    const char *exit = L("ENTER  /  BACKSPACE    戻る", "ENTER  /  BACKSPACE    Return");
    text(1510 - measure(21, exit), 813, 21, WHITE, exit);
}
