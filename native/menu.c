#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "ops.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define PAPER 0xf1f7ffff
#define DIM 0xa7bed4ff
#define ICE 0x7debf9ff
#define GOLD 0xffb454ff
#define INK 0x0a1624ff
static const char *models[] = {"KITE", "SWIFT", "ATLAS", "MIRAGE", "HELIOS"};
static const char *roles[] = {"汎用戦闘機", "高速迎撃機", "重装戦闘機", "電子戦機", "高出力戦闘機"};
static const int price[] = {0, 520, 780, 1050, 1600};
static const char *contracts[] = {"蒼海の救難信号", "残光の迎撃戦", "母船防衛線"};
static const char *codes[] = {"BLUE MERIDIAN", "AFTERGLOW", "AEGIS"};
static const char *brief[] = {"救命ポッドを3基回収し、敵を全滅させる。",
                              "僚機と連携して敵の編隊を全滅させる。", "母船が撃沈される前に敵を全滅させる。"};
static const int fees[] = {400, 560, 750};
static const int rows[] = {6, 4, 7, 6, 1, 0, 3, 2, 5};
static const char *head[] = {"", "作戦契約", "格納庫",   "環境設定", "操縦ガイド",
                             "", "一時停止", "作戦報告", "母港施設"};
static const char *tag[] = {"", "CONTRACTS", "HANGAR",  "PREFERENCES",     "FLIGHT MANUAL",
                            "", "PAUSED",    "DEBRIEF", "ORBITAL SERVICES"};
static const char *home[] = {"出撃する", "格納庫", "母港施設", "環境設定", "操縦ガイド", "終了"};
static const char *sub[] = {"SORTIE", "HANGAR", "OPERATIONS", "SETTINGS", "FLIGHT MANUAL", "QUIT"};
static const char *settings[] = {"音量", "視点", "レーダー", "旋回感度", "フレーム上限", "戻る"};
static const char *pause_rows[] = {"飛行を再開", "再出撃", "作戦を離脱"};
static const int upgrades[] = {260, 540, 900, 0};
static const int ranges[] = {300, 600, 1200, 0};
static void page(App *a, enum Page p) {
    a->page = p;
    a->row = p == HANGAR ? a->p.model : p == CONTRACT ? a->mission : 0;
    a->entered = a->time;
}
static void launch(App *a) {
    a->wave = 1;
    if (a->p.freight)
        a->mission = a->p.destination;
    start_sortie(a, a->mission);
}
void finish(App *a) {
    if (a->page != FLIGHT || !a->g.status || a->op)
        return;
    career_pay(a);
    save_profile(a);
    page(a, REPORT);
    audio_event(a->g.status == 1 ? 3 : 4);
}
void back(App *a) {
    if (a->page == FLIGHT)
        page(a, PAUSE);
    else if (a->page == PAUSE)
        page(a, FLIGHT);
    else if (a->page == HOME)
        a->row = 5;
    else {
        int old = a->page;
        page(a, HOME);
        a->row = old == HUB ? 2 : old == HANGAR ? 1 : old == GUIDE ? 4 : old == OPTIONS ? 3 : 0;
    }
}
void move_row(App *a, int delta) {
    int n = rows[a->page];
    if (!n)
        return;
    a->row = (a->row + n + delta) % n;
    audio_event(0);
}
void choose(App *a, int delta) {
    int i = a->row;
    Profile *p = &a->p;
    audio_event(1);
    switch (a->page) {
    case HOME:
        if (i == 5)
            a->end = true;
        else
            page(a, (enum Page[]){CONTRACT, HANGAR, HUB, OPTIONS, GUIDE}[i]);
        break;
    case HUB:
        if (i == 4)
            back(a);
        else
            open_ops(a, i + 1);
        break;
    case CONTRACT:
        if (i == 3)
            back(a);
        else {
            a->mission = i;
            launch(a);
        }
        break;
    case HANGAR:
        if (i == 5) {
            if (p->reactor < 3 && p->credits >= upgrades[p->reactor]) {
                p->credits -= upgrades[p->reactor++];
                save_profile(a);
            }
            break;
        }
        if (i == 6) {
            back(a);
            break;
        }
        if (!(p->owned & (1 << i))) {
            if (p->credits < price[i])
                break;
            p->credits -= price[i];
            p->owned |= 1 << i;
        }
        p->model = i;
        save_profile(a);
        break;
    case OPTIONS:
        if (i == 0)
            p->volume = (p->volume + delta + 11) % 11;
        if (i == 1)
            p->view = (p->view + delta + 3) % 3;
        if (i == 2)
            p->range = (p->range + delta + 4) % 4;
        if (i == 3)
            p->sensitivity = (p->sensitivity - 1 + delta + 10) % 10 + 1;
        if (i == 4)
            p->limit = (p->limit + delta + 3) % 3;
        if (i == 5)
            back(a);
        save_profile(a);
        break;
    case GUIDE:
        back(a);
        break;
    case PAUSE:
        if (i == 0)
            back(a);
        else if (i == 1)
            launch(a);
        else
            page(a, HOME);
        break;
    case REPORT:
        if (i == 0)
            page(a, HOME);
        else
            launch(a);
        break;
    default:
        break;
    }
}
static float top(enum Page p) {
    return p == GUIDE     ? 700
           : p == REPORT  ? 537
           : p == HOME    ? 337
           : p == HANGAR  ? 270
           : p == OPTIONS ? 290
                          : 340;
}
int pick(const App *a, float x, float y) {
    float d = y - top(a->page);
    if (x < 94 || x > 552 || d < 0 || d >= rows[a->page] * 74 || fmodf(d, 74) > 64)
        return -1;
    return (int)d / 74;
}
static void right(float x, float y, float size, Color c, const char *s) {
    text(x - measure(size, s), y, size, c, s);
}
static void spaced(float x, float y, float sz, float gap, Color c, const char *s) {
    char b[2] = {0};
    while (*s) {
        b[0] = *s++;
        text(x, y, sz, c, b);
        x += measure(sz, b) + gap;
    }
}
// Hand-drawn flight insignia and slanted geometric wordmark.
static void logo(float x, float y) {
    const char *word[] = {"600003636606",
                          "0060 3036",
                          "060120405156 0353",
                          "06005061635303 3366",
                          "060060 0333",
                          "060120405156 0353",
                          "000666",
                          "000666"};
    for (int n = 0; n < 8; n++) {
        const char *p = word[n];
        while (*p) {
            if (*p == ' ') {
                p++;
                continue;
            }
            float u = (*p++ - '0'), v = (*p++ - '0');
            while (*p && *p != ' ') {
                float a = (*p++ - '0'), b = (*p++ - '0');
                line(x + u * 9.6f - v * 2, y + v * 12, x + a * 9.6f - b * 2, y + b * 12, 10, PAPER);
                disk(x + u * 9.6f - v * 2, y + v * 12, 5, PAPER);
                disk(x + a * 9.6f - b * 2, y + b * 12, 5, PAPER);
                u = a;
                v = b;
            }
        }
        x += 76;
    }
}
static void item(const App *a, int i, const char *name, const char *info) {
    float x = 96, y = top(a->page) + i * 74;
    bool active = a->row == i;
    Color fg = active ? INK : PAPER;
    if (active) {
        box(x, y, 435, 64, GOLD);
        tri(x + 435, y, x + 457, y, x + 435, y + 64, GOLD);
        box(x - 9, y, 4, 64, GOLD);
    } else {
        box(x, y, 435, 64, 0x0b1a2aa8);
        box(x, y + 63, 435, 1, 0x84b9dc45);
    }
    char num[16];
    snprintf(num, sizeof num, "%02d", i + 1);
    text(x + 18, y + 22, 16, active ? INK : DIM, num);
    text(x + 65, y + 17, 26, fg, name);
    right(x + 410, y + 22, 16, active ? INK : DIM, info);
}
static void guide(void) {
    const char *keys[] = {"W / S     A / D", "MOUSE",   "SPACE     TAB", "LMB     SHIFT", "V     M",
                          "L     C",         "T     J", "G     H",       "Y     ESC"};
    const char *names[] = {"加減速  ・  横移動",     "旋回  ・  上下操作",       "追尾  ・  目標切替",
                           "射撃  ・  ブースト",     "視点  ・  レーダー距離",   "自動操縦  ・  慣性飛行",
                           "電力配分  ・  緊急給電", "編隊ワープ  ・  高速航行", "陣形変更  ・  一時停止"};
    for (int i = 0; i < 9; i++) {
        text(102, 274 + 44 * i, 19, ICE, keys[i]);
        text(319, 271 + 44 * i, 23, PAPER, names[i]);
    }
}
void menu(App *a) {
    enum Page p = a->page;
    char buf[128];
    int i = a->row, model = p == HANGAR && i < 5 ? i : a->p.model;
    float t = a->time;
    ship(1090, 418 + 9 * sinf(t * .74f), 780, 1.01f + .12f * sinf(t * .38f), .57f,
         .04f + .05f * sinf(t * .59f), model >= 3 ? model + 2 : model, .36f, t);
    for (int k = 0; k < 96; k++) {
        float u = 1 - k / 96.f;
        box(k * 9, 0, 9, 900, 0x040b1600u + (unsigned)(203 * u * u));
    }
    tri(97, 81, 117, 39, 114, 69, GOLD);
    tri(120, 49, 136, 80, 119, 69, PAPER);
    spaced(155, 51, 18, 4, PAPER, "ARMADA");
    box(310, 54, 1, 20, 0x95b3c28f);
    text(334, 52, 17, DIM, "第七軌道艦隊");
    snprintf(buf, sizeof buf, "%06d    CR", a->p.credits);
    box(1245, 36, 259, 51, 0x06121fc8);
    disk(1271, 62, 5, ICE);
    right(1480, 48, 22, PAPER, buf);
    if (p == HOME) {
        logo(112, 173);
        spaced(102, 277, 18, 7, ICE, "ORBITAL MERCENARIES");
    } else {
        spaced(99, 146, 17, 5, GOLD, tag[p]);
        text(93, 184, 53, PAPER, head[p]);
    }
    if (p == GUIDE)
        guide();
    if (p == CONTRACT) {
        const char *modes[] = {"通常作戦", "無限迎撃", "ボス連戦", "軌道戦役"};
        snprintf(buf, sizeof buf, "◀    %s    ▶      %d / 4      左右で変更", modes[a->mode], a->mode + 1);
        text(100, 276, 22, ICE, buf);
    }
    if (p == HOME) {
        snprintf(buf, sizeof buf, "傭兵 %c    /    僚機  %d    /    信用  %d", "FEDCBAS"[grade(a)],
                 fleet_active(a), a -> p.rep);
        text(525, 52, 18, ICE, buf);
    }
    if (p == REPORT) {
        text(99, 295, 36, a->g.status == 1 ? ICE : GOLD, a->g.status == 1 ? "任務達成" : "作戦失敗");
        snprintf(buf, sizeof buf, "撃破  %02d      救助  %02d      +%d CR", a->g.kills, a->g.rescued,
                 a->reward);
        text(99, 371, 24, PAPER, buf);
    }
    for (int j = 0; j < rows[p]; j++) {
        buf[0] = 0;
        const char *name = "戻る";
        if (p == HOME) {
            name = home[j];
            strcpy(buf, sub[j]);
        }
        if (p == HUB && j < 4) {
            name = (const char *[]){"傭兵ギルド", "艦隊編成", "交易所", "装備強化"}[j];
            strcpy(buf, (const char *[]){"K    GUILD", "L    FLEET", "M    TRADE", "E    SYSTEMS"}[j]);
        }
        if (p == CONTRACT && j < 3) {
            const char *list[][3] = {{"", "", ""},
                                     {"蒼海の防衛", "環状戦線", "暗黒宙域"},
                                     {"第１艦隊", "第２艦隊", "最終決戦"},
                                     {"救難信号", "輸送船護衛", "要塞突入"}};
            name = a->mode ? list[a->mode][j] : contracts[j];
            int base = a->mode == 0   ? fees[j]
                       : a->mode == 2 ? 350 + j * 150
                       : a->mode == 3 ? 220 + j * 80
                                      : 0;
            if (a->mode == 2 && j == 1)
                base = 490;
            if (base)
                snprintf(buf, sizeof buf, "基本  %d CR", base);
            else
                strcpy(buf, "SURVIVAL");
        }
        if (p == HANGAR && j < 5) {
            name = models[j];
            if (a->p.model == j)
                strcpy(buf, "搭乗中");
            else if (a->p.owned & (1 << j))
                strcpy(buf, "搭乗する");
            else
                snprintf(buf, sizeof buf, "購入   %d CR", price[j]);
        }
        if (p == HANGAR && j == 5) {
            name = "発電機強化";
            if (a->p.reactor == 3)
                strcpy(buf, "最大出力");
            else
                snprintf(buf, sizeof buf, "%d CR", upgrades[a->p.reactor]);
        }
        if (p == OPTIONS) {
            name = settings[j];
            if (j == 0)
                snprintf(buf, sizeof buf, "%d %%", a->p.volume * 10);
            if (j == 1)
                strcpy(buf, (const char *[]){"追尾視点", "操縦席", "近接視点"}[a->p.view]);
            if (j == 2)
                snprintf(buf, sizeof buf, "%d m", ranges[a->p.range]);
            if (j == 2 && a->p.range == 3)
                strcpy(buf, "非表示");
            if (j == 3)
                snprintf(buf, sizeof buf, "%d / 10", a->p.sensitivity);
            if (j == 4)
                snprintf(buf, sizeof buf, "%d FPS", (int[]){60, 120, 240}[a->p.limit]);
        }
        if (p == PAUSE)
            name = pause_rows[j];
        if (p == REPORT)
            name = j ? "再出撃" : "母港へ戻る";
        item(a, j, name, buf);
    }
    if (p == REPORT)
        career_hud(a);
    if (p == CONTRACT && i < 3) {
        text(100, 672, 18, ICE, codes[i]);
        text(100, 709, 21, PAPER,
             a->mode == 0   ? brief[i]
             : a->mode == 1 ? "増援を迎撃。３波ごとに大型艦が出現。"
             : a->mode == 2
                 ? "大型艦を撃破し、次の作戦への強化を選ぶ。"
                 : (const char *[]){"救命ポッドを順に回収して帰還する。", "航路の終点まで輸送船を護衛する。",
                                    "中継点を無力化し要塞の中枢へ進入。"}[i]);
        text(100, 751, 18, DIM,
             a->p.freight ? "積荷あり　納品先の宙域に出撃します"
                          : "難易度と継続契約は母港の傭兵ギルドで変更");
    }
    if (p == HANGAR)
        box(578, 680, 438, 110, 0x06121fea);
    if (p == HANGAR && i == 5) {
        snprintf(buf, sizeof buf, "発電量  %d EN / s    ・    全機共通", 5 + 2 * a->p.reactor);
        text(600, 695, 24, ICE, buf);
        if (a->p.reactor < 3)
            text(600, 742, 20, PAPER,
                 a->p.credits < upgrades[a->p.reactor] ? "クレジット不足"
                                                       : "強化すると毎秒の発電量が2増える。");
    }
    if (p == HANGAR && i < 5) {
        bool poor = !(a->p.owned & (1 << i)) && a->p.credits < price[i];
        text(600, 695, 24, poor ? GOLD : ICE, poor ? "クレジット不足" : roles[i]);
        text(600, 742, 20, PAPER,
             (const char *[]){"扱いやすく、あらゆる作戦に対応。", "速度を生かして救助や追撃を行う。",
                              "母船を守る防御ドームを展開。", "分身で敵の攻撃を引きつける。",
                              "太陽嵐で周囲の敵に損害を与える。"}[i]);
    }
    box(1024, 690, 477, 100, 0x06121fce);
    box(1024, 690, 4, 100, ICE);
    snprintf(buf, sizeof buf, "SF  /  0%d     %s", model + 1, roles[model]);
    text(1050, 705, 17, DIM, buf);
    spaced(1049, 734, 35, 5, PAPER, models[model]);
    for (int k = 0; k < 5; k++)
        box(1360 + k * 26, 750, 19, 4, k == model ? GOLD : 0x91a9bf70);
    box(96, 817, 1408, 1, 0xc0def257);
    text(96, 838, 18, DIM,
         a->save_error ? "保存できません"
         : a->touch    ? "項目をタップして選択"
                       : "↑ ↓   選択        ENTER   決定        ESC   戻る");
    snprintf(buf, sizeof buf, "任務達成    %03d      /      ORBIT   07", a->p.missions);
    right(1501, 839, 17, DIM, buf);
}
