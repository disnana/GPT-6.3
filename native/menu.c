#define _POSIX_C_SOURCE 200809L
#include "platform.h"
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define PAPER 0xf1f7ffff
#define DIM 0xa7bed4ff
#define ICE 0x7debf9ff
#define GOLD 0xffb454ff
#define INK 0x0a1624ff
static const char *models[] = {"KITE", "SWIFT", "ATLAS"};
static const char *roles[] = {"汎用戦闘機", "高速迎撃機", "重装戦闘機"};
static const int price[] = {0, 500, 900};
static const char *contracts[] = {"蒼海の救難信号", "残光の迎撃戦", "母船防衛線"};
static const char *codes[] = {"BLUE MERIDIAN", "AFTERGLOW", "AEGIS"};
static const char *brief[] = {"救命ポッドを3基回収し、敵を全滅させる。",
                              "僚機と連携して敵の編隊を全滅させる。", "母船が撃沈される前に敵を全滅させる。"};
static const int fees[] = {400, 560, 750};
static const int rows[] = {5, 4, 5, 6, 1, 0, 3, 2};
static const char *head[] = {"", "作戦契約", "格納庫", "環境設定", "操縦ガイド", "", "一時停止", "作戦報告"};
static const char *tag[] = {"", "CONTRACTS", "HANGAR", "PREFERENCES", "FLIGHT MANUAL",
                            "", "PAUSED",    "DEBRIEF"};
static const char *home[] = {"出撃する", "格納庫", "環境設定", "操縦ガイド", "終了"};
static const char *sub[] = {"SORTIE", "HANGAR", "SETTINGS", "FLIGHT MANUAL", "QUIT"};
static const char *settings[] = {"音量", "視点", "レーダー", "旋回感度", "フレーム上限", "戻る"};
static const char *pause_rows[] = {"飛行を再開", "再出撃", "作戦を離脱"};
static const int upgrades[] = {260, 540, 900, 0};
static const int ranges[] = {300, 600, 1200};
static void page(App *a, enum Page p) {
    a->page = p;
    a->row = p == HANGAR ? a->p.model : p == CONTRACT ? a->mission : 0;
    a->entered = a->time;
}
static bool valid(Profile p) {
    return p.credits >= 0 && p.credits <= 9999999 && p.owned > 0 && p.owned < 8 && (p.owned & 1) &&
           p.model >= 0 && p.model < 3 && (p.owned & (1 << p.model)) && p.missions >= 0 &&
           p.missions <= 999999 && p.volume >= 0 && p.volume <= 10 && p.view >= 0 && p.view <= 1 &&
           p.range >= 0 && p.range <= 2 && p.sensitivity >= 1 && p.sensitivity <= 10 && p.limit >= 0 &&
           p.limit < 3 && p.reactor >= 0 && p.reactor <= 3;
}
void load_profile(App *a) {
    a->p = (Profile){0, 1, 0, 0, 6, 0, 1, 5, 1, 0};
    if (a->preview && !a->dir)
        return;
    if (!a->preview)
        a->dir = SDL_GetPrefPath("Starfall", "Native");
    if (!a->dir) {
        a->save_error = true;
        return;
    }
    char path[4096];
    snprintf(path, sizeof path, "%spilot.dat", a->dir);
    FILE *f = profile_file(path, 0);
    if (!f)
        return;
    Profile p;
    if (fscanf(f, "SF1 %9d %9d %9d %9d %9d %9d %9d %9d %9d %9d", &p.credits, &p.owned, &p.model, &p.missions,
               &p.volume, &p.view, &p.range, &p.sensitivity, &p.limit, &p.reactor) == 10 &&
        valid(p))
        a->p = p;
    else {
        a->save_error = true;
        if (!a->preview) {
            SDL_free(a->dir);
            a->dir = NULL;
        }
    }
    fclose(f);
}
void save_profile(App *a) {
    if (!a->dir)
        return;
    Profile p = a->p;
    char path[4096], temp[4096];
    snprintf(path, sizeof path, "%spilot.dat", a->dir);
    snprintf(temp, sizeof temp, "%spilot.tmp", a->dir);
    FILE *f = profile_file(temp, 1);
    a->save_error = true;
    if (!f)
        return;
    int ok = fprintf(f, "SF1 %d %d %d %d %d %d %d %d %d %d\n", p.credits, p.owned, p.model, p.missions,
                     p.volume, p.view, p.range, p.sensitivity, p.limit, p.reactor);
    if (fclose(f) == 0 && ok > 0 && replace_file(temp, path) == 0)
        a->save_error = false;
}
static void launch(App *a) {
    start_game(&a->g, a->p.model, a->mission);
    a->g.reactor = a->p.reactor;
    page(a, FLIGHT);
    audio_event(2);
}
void finish(App *a) {
    if (a->page != FLIGHT || !a->g.status)
        return;
    bool win = a->g.status == 1;
    a->reward = win ? fees[a->mission] + 25 * a->g.kills : 0;
    if (win) {
        a->p.credits = SDL_min(9999999, a->p.credits + a->reward);
        a->p.missions = SDL_min(999999, a->p.missions + 1);
        save_profile(a);
    }
    page(a, REPORT);
    audio_event(win ? 3 : 4);
}
void back(App *a) {
    if (a->page == FLIGHT)
        page(a, PAUSE);
    else if (a->page == PAUSE)
        page(a, FLIGHT);
    else if (a->page == HOME)
        a->row = 4;
    else {
        int old = a->page;
        page(a, HOME);
        if (old >= CONTRACT && old <= GUIDE)
            a->row = old - 1;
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
        if (i == 4)
            a->end = true;
        else
            page(a, i + 1);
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
        if (i == 3) {
            if (p->reactor < 3 && p->credits >= upgrades[p->reactor]) {
                p->credits -= upgrades[p->reactor++];
                save_profile(a);
            }
            break;
        }
        if (i == 4) {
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
            p->view ^= 1;
        if (i == 2)
            p->range = (p->range + delta + 3) % 3;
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
    return p == GUIDE ? 700 : p == REPORT ? 537 : p == HOME ? 362 : (p == OPTIONS || p == HANGAR) ? 290 : 340;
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
                          "L     I",         "T     J", "G     H",       "Y     ESC"};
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
    int i = a->row, model = p == HANGAR && i < 3 ? i : a->p.model;
    float t = a->time;
    ship(1090, 418 + 9 * sinf(t * .74f), 780, 1.01f + .12f * sinf(t * .38f), .57f,
         .04f + .05f * sinf(t * .59f), model, .36f, t);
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
    if (p == REPORT) {
        text(99, 295, 36, a->reward ? ICE : GOLD, a->reward ? "任務達成" : "作戦失敗");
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
        if (p == CONTRACT && j < 3) {
            name = contracts[j];
            snprintf(buf, sizeof buf, "%d CR", fees[j]);
        }
        if (p == HANGAR && j < 3) {
            name = models[j];
            if (a->p.model == j)
                strcpy(buf, "搭乗中");
            else if (a->p.owned & (1 << j))
                strcpy(buf, "搭乗する");
            else
                snprintf(buf, sizeof buf, "購入   %d CR", price[j]);
        }
        if (p == HANGAR && j == 3) {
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
                strcpy(buf, a->p.view ? "操縦席" : "追尾視点");
            if (j == 2)
                snprintf(buf, sizeof buf, "%d m", ranges[a->p.range]);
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
    if (p == CONTRACT && i < 3) {
        text(100, 672, 18, ICE, codes[i]);
        text(100, 709, 23, PAPER, brief[i]);
        text(100, 751, 18, DIM, "撃破ごとに追加報酬  +25 CR");
    }
    if (p == HANGAR && i == 3) {
        snprintf(buf, sizeof buf, "発電量  %d EN / s    ・    全機共通", 5 + 2 * a->p.reactor);
        text(100, 677, 24, ICE, buf);
        if (a->p.reactor < 3)
            text(100, 723, 20, PAPER,
                 a->p.credits < upgrades[a->p.reactor] ? "クレジット不足"
                                                       : "強化すると毎秒の発電量が2増える。");
    }
    if (p == HANGAR && i < 3) {
        bool poor = !(a->p.owned & (1 << i)) && a->p.credits < price[i];
        text(100, 677, 24, poor ? GOLD : ICE, poor ? "クレジット不足" : roles[i]);
        text(100, 723, 20, PAPER,
             (const char *[]){"扱いやすく、あらゆる作戦に対応。", "速度を生かして救助や追撃を行う。",
                              "高い耐久力で母船の防衛を担う。"}[i]);
    }
    box(1024, 690, 477, 100, 0x06121fce);
    box(1024, 690, 4, 100, ICE);
    snprintf(buf, sizeof buf, "SF  /  0%d     %s", model + 1, roles[model]);
    text(1050, 705, 17, DIM, buf);
    spaced(1049, 734, 35, 5, PAPER, models[model]);
    for (int k = 0; k < 3; k++)
        box(1380 + k * 32, 750, 25, 4, k == model ? GOLD : 0x91a9bf70);
    box(96, 817, 1408, 1, 0xc0def257);
    text(96, 838, 18, DIM,
         a->save_error ? "保存できません"
         : a->touch    ? "項目をタップして選択"
                       : "↑ ↓   選択        ENTER   決定        ESC   戻る");
    snprintf(buf, sizeof buf, "任務達成    %03d      /      ORBIT   07", a->p.missions);
    right(1501, 839, 17, DIM, buf);
}
