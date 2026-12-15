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
static const int rows[] = {6, 4, 8, 6, 1, 0, 3, 2, 7};
static const char *head[] = {"", "作戦契約", "格納庫",   "環境設定", "操縦ガイド",
                             "", "一時停止", "作戦報告", "母港施設"};
static const char *tag[] = {"", "CONTRACTS", "HANGAR",  "PREFERENCES",     "FLIGHT MANUAL",
                            "", "PAUSED",    "DEBRIEF", "ORBITAL SERVICES"};
static const char *home[] = {"出撃する", "格納庫", "母港施設", "環境設定", "操縦ガイド", "終了"};
static const char *sub[] = {"SORTIE", "HANGAR", "OPERATIONS", "SETTINGS", "FLIGHT MANUAL", "QUIT"};
static const char *pause_rows[] = {"飛行を再開", "再出撃", "作戦を離脱"};
static const int upgrades[] = {260, 540, 900, 0};
// Refits belong to the hull. Build the effective stats afresh every launch
// so shared equipment, switching ships and restarting a mission cannot stack them.
static const int refit_price[] = {900, 1800, 3200};
static const struct {
    int gear, gain;
    const char *ja, *en, *unit;
} specialty[] = {
    {-1, 2, "発電量", "Reactor", " EN/s"},
    {3, 25, "ブースト回復", "Boost recovery", "%"},
    {2, 15, "防壁強度", "Shield strength", ""},
    {4, 35, "僚機攻撃力", "Wing damage", "%"},
    {1, 20, "冷却速度", "Cooling", "%"},
};

void refit_apply(App *a) {
    int i = a->p.model, tier = a->p.refit[i], slot = specialty[i].gear;
    a->g.reactor = installed_reactor(&a->p);
    for (int k = 0; k < 6; k++)
        a->g.gear[k] = a->p.gear[k] + (k == 0 || k == slot ? tier : 0) + component_bonus(&a->p, k);
}

static void refit_buy(App *a) {
    Profile *p = &a->p;
    int i = p->model, tier = p->refit[i];
    if (!(p->owned & (1 << i)) || (unsigned)tier >= SDL_arraysize(refit_price))
        return;
    int cost = refit_price[tier];
    if (p->credits < cost) {
        notify(a, english ? "Insufficient credits" : "所持金が不足しています");
        return;
    }
    if (!a->refit_offer) {
        a->refit_offer = true;
        return;
    }
    a->refit_offer = false;
    p->credits -= cost;
    p->refit[i]++;
    save_profile(a);
    notify(a, english ? "Hull refit installed" : "機体改修が完了しました");
}

static void page(App *a, enum Page p) {
    a->refit_offer = false;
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
    a->walk.active = false;
    if (a->cruising) {
        page(a, HOME);
        a->cruising = false;
        notify(a, english ? "Ship recovered at home port" : "機体を母港に回収しました");
        return;
    }
    if (a->g.status == 1)
        social_reward(a);
    career_pay(a);
    bounty_pay(a);
    journal_finish(a);
    save_profile(a);
    page(a, REPORT);
    audio_event(a->g.status == 1 ? 3 : 4);
}
void back(App *a) {
    if (a->page == HANGAR && a->refit_offer) {
        a->refit_offer = false;
        return;
    }
    if (a->page == OPTIONS && a->flight_settings) {
        a->flight_settings = false;
        if (a->g.realistic != a->p.realistic)
            a->g.inertia = 0;
        a->g.realistic = a->p.realistic;
        page(a, PAUSE);
    } else if (a->page == FLIGHT) {
        a->resume_walk = a->walk.active;
        a->walk.active = false;
        page(a, PAUSE);
    } else if (a->page == PAUSE) {
        page(a, FLIGHT);
        a->walk.active = a->resume_walk;
        a->resume_walk = false;
    } else if (a->page == HOME)
        a->row = 5;
    else {
        int old = a->page;
        page(a, HOME);
        a->row = old == HUB ? 2 : old == HANGAR ? 1 : old == GUIDE ? 4 : old == OPTIONS ? 3 : 0;
    }
}
void move_row(App *a, int delta) {
    a->refit_offer = false;
    int n = rows[a->page];
    if (!n)
        return;
    a->row = (a->row + n + delta) % n;
    audio_event(0);
}
void choose(App *a, int delta) {
    (void)delta;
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
            open_ops(a, 6);
        else if (i == 5)
            open_ops(a, 7);
        else if (i == 6)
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
        if (i == 6) {
            refit_buy(a);
            break;
        }
        a->refit_offer = false;
        if (i == 5) {
            if (p->reactor < 3 && p->credits >= upgrades[p->reactor]) {
                p->credits -= upgrades[p->reactor++];
                save_profile(a);
            }
            break;
        }
        if (i == 7) {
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
    case GUIDE:
        back(a);
        break;
    case PAUSE:
        if (i == 0)
            back(a);
        else if (i == 1) {
            if (a->cruising)
                free_flight(a);
            else
                launch(a);
        } else {
            a->cruising = a->resume_walk = false;
            page(a, HOME);
        }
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
           : p == HUB     ? 280
           : p == HANGAR  ? 259
           : p == OPTIONS ? 290
                          : 340;
}
static int row_step(enum Page page) { return page == HANGAR ? 68 : 74; }
int pick(const App *a, float x, float y) {
    int step = row_step(a->page);
    float d = y - top(a->page);
    if (x < 94 || x > 552 || d < 0 || d >= rows[a->page] * step || fmodf(d, step) > 64)
        return -1;
    return (int)d / step;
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
    float x = 96, y = top(a->page) + i * row_step(a->page);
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
void reel_titles(const App *a) {
    int n = a->reel_frame - 1;
    char line[90];
    snprintf(line, sizeof line, "SF   /   0%d      %s      %.0f m", a->p.model + 1, models[a->p.model],
             hull_length(a->p.model));
    spaced(86, 30, 18, 2, ICE, n >= 1140 && n < 1260 ? "FLAGSHIP   /   MOLOCH      142 m" : line);
    right(1510, 843, 19, DIM,
          n < 240    ? "01     /     AEGIS"
          : n < 1260 ? "02     /     AFTERGLOW"
                     : "03     /     ARMADA");
    if (n >= 1644) {
        box(0, 0, 1600, 900, 0x02091700u + (unsigned)SDL_min(228, 4 * (n - 1644)));
        if (n >= 1698) {
            logo(500, 381);
            spaced(624, 508, 23, 11, ICE, "A R M A D A");
        }
    }
}
static void compare_fleet(const App *a) {
    box(0, 0, 1600, 900, 0x020915db);
    spaced(96, 65, 17, 5, ICE, "ARMADA    /    HANGAR");
    text(93, 110, 42, PAPER, english ? "Hull comparison" : "機体サイズ比較");
    right(1499, 130, 19, DIM, english ? "Top view   /   Same scale" : "上面図   /   全機同一縮尺");
    const float step = 7;
    for (int j = 0; j <= 40; j++) {
        float y = 548 - j * step;
        bool major = j % 5 == 0;
        box(115, y, major ? 1382 : 8, 1, major ? 0x80dae733 : 0x80dae768);
        if (major) {
            char m[16];
            snprintf(m, sizeof m, "%d m", j);
            right(106, y - 10, 15, DIM, m);
        }
    }
    float centers[] = {275, 504, 814, 1140, 1358};
    float aft[] = {44.1f, 55, 44.1f, 59, 58};
    for (int i = 0; i < 5; i++) {
        float x = centers[i], unit = step * hull_scale(i);
        bool current = a->row == i;
        Color accent = current ? GOLD : ICE;
        box(x, 216, 1, 345, 0x80dae72f);
        ship(x, 548 - aft[i] * unit, 112 * unit, 0, 1.5707963f, 0, (i >= 3 ? i + 2 : i) | 32, 0, a->time);
        box(x - 90, 577, 180, 2, current ? GOLD : 0x80dae745);
        const char *name = models[i];
        text(x - measure(26, name) * .5f, 592, 26, accent, name);
        char line[72];
        snprintf(line, sizeof line, english ? "Length  %.0f m" : "全長  %.0f m", hull_length(i));
        text(x - measure(21, line) * .5f, 640, 21, PAPER, line);
        snprintf(line, sizeof line, english ? "Span  %.1f m" : "全幅  %.1f m", hull_beam(i));
        text(x - measure(18, line) * .5f, 677, 18, DIM, line);
        snprintf(line, sizeof line, english ? "Passage  %.0f m" : "船内通路  %.0f m", 8 + deck_extension(i));
        text(x - measure(18, line) * .5f, 710, 18, DIM, line);
    }
    box(96, 792, 1408, 1, 0x88eaff60);
    text(96, 817, 19, ICE, english ? "TAB / ESC   Return to hangar" : "TAB / ESC   格納庫に戻る");
    right(1504, 817, 18, DIM,
          english ? "Passage measured from pilot seat to airlock" : "船内通路は操縦席から連絡口までの距離");
}
static void refit_panel(const App *a) {
    const Profile *p = &a->p;
    int i = p->model, tier = p->refit[i], next = SDL_min(tier + 1, 3);
    int balance = p->credits - (tier == 3 ? 0 : refit_price[tier]);
    char buf[144];
    box(578, 573, 438, 217, 0x05111ff5);
    box(578, 573, 4, 217, ICE);
    snprintf(buf, sizeof buf, "%s   /   MK %d", models[i], next + 1);
    text(600, 587, 23, ICE, buf);
    for (int k = 0; k < 3; k++)
        box(872 + 40 * k, 602, 32, 6, k < tier ? ICE : k == tier ? GOLD : 0x284959ff);
    int old = p->gear[0] + tier + component_bonus(p, 0);
    if (tier == 3)
        snprintf(buf, sizeof buf, english ? "Damage    %+d%%" : "攻撃力    %+d%%", 12 * old);
    else
        snprintf(buf, sizeof buf, english ? "Damage    %+d%%  →  %+d%%" : "攻撃力    %+d%%  →  %+d%%",
                 12 * old, 12 * (old + 1));
    text(600, 632, 20, PAPER, buf);
    int k = specialty[i].gear, base = k < 0 ? p->reactor : p->gear[k];
    base += component_bonus(p, k);
    int start = k < 0 ? 5 : 0, gain = specialty[i].gain;
    const char *unit = specialty[i].unit;
    const char *label = english ? specialty[i].en : specialty[i].ja;
    const char *sign = k < 0 || base + tier < 0 ? "" : "+";
    if (tier == 3)
        snprintf(buf, sizeof buf, "%s    %s%d%s", label, sign, start + gain * (base + tier), unit);
    else
        snprintf(buf, sizeof buf, "%s    %s%d%s  →  %s%d%s", label, sign, start + gain * (base + tier),
                 unit, k < 0 ? "" : "+", start + gain * (base + next), unit);
    text(600, 665, 20, PAPER, buf);
    box(600, 704, 388, 1, 0x355572ff);
    if (tier == 3)
        text(600, 730, 21, ICE, english ? "MK 4   /   Fully upgraded" : "MK 4   /   改修完了");
    else {
        snprintf(buf, sizeof buf, english ? "Balance after refit     %d CR" : "改修後の残高     %d CR", balance);
        text(600, 713, 18, balance < 0 ? GOLD : DIM, buf);
        text(600, 748, 19, GOLD,
             balance < 0 ? (english ? "Insufficient credits" : "所持金が不足しています")
             : a->refit_offer ? (english ? "ENTER   Install      ESC   Cancel" : "ENTER   改修を確定      ESC   取消")
                              : (english ? "ENTER   Review refit" : "ENTER   改修内容を確認"));
    }
}

void menu(App *a) {
    if (a->row != 6 || a->compare_hulls)
        a->refit_offer = false;
    if (a->page == HANGAR && a->compare_hulls) {
        compare_fleet(a);
        return;
    }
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
        box(639, 36, 271, 51, 0x133147ed);
        text(661, 48, 21, ICE, english ? "F1   Departure plan" : "F1   出港計画");
        box(930, 36, 290, 51, 0x104452ea);
        text(953, 48, 21, ICE, english ? "F8   Free flight" : "F8   自由航行");
        logo(112, 173);
        spaced(102, 277, 18, 7, ICE, "ORBITAL MERCENARIES");
    } else {
        spaced(99, 146, 17, 5, GOLD, tag[p]);
        text(93, 184, 53, PAPER, head[p]);
    }

    if (p == HOME || p == PAUSE) {
        box(1024, 514, 477, 49, 0x06121fea);
        text(1046, 525, 19, GOLD,
             english ? "BACKSPACE    Bridge assignments" : "BACKSPACE    ブリッジ配置・担当変更");
        box(1024, 573, 477, 49, 0x06121fea);
        box(1024, 573, 226, 49, 0x164653e8);
        text(1046, 585, 19, ICE,
             p == HOME ? (english ? "P   Enter station" : "P   港に降りる")
                       : (english ? "F2   Settings" : "F2   操縦設定"));
        text(1272, 585, 19, PAPER, english ? "F10   Board ship" : "F10   船内を歩く");
    }
    if (p == CONTRACT) {
        const char *modes[] = {"通常作戦", "無限迎撃", "ボス連戦", "軌道戦役"};
        snprintf(buf, sizeof buf, "◀    %s    ▶      %d / 4      左右で変更", modes[a->mode], a->mode + 1);
        text(100, 276, 22, ICE, buf);
    }
    if (p == HOME) {
        // Keep the roster below the header, inside the width of the menu column.
        box(96, 103, 435, 39, 0x071827df);
        box(96, 103, 3, 39, ICE);
        box(207, 113, 1, 19, 0x95b3c266);
        box(340, 113, 1, 19, 0x95b3c266);
        text(111, 112, 16, DIM, english ? "Rank" : "傭兵");
        snprintf(buf, sizeof buf, "%c", "FEDCBAS"[grade(a)]);
        right(191, 110, 19, GOLD, buf);
        text(223, 112, 16, DIM, english ? "Wing" : "僚機");
        snprintf(buf, sizeof buf, "%d", fleet_active(a));
        right(324, 110, 19, ICE, buf);
        text(356, 112, 16, DIM, english ? "Rep" : "信用");
        snprintf(buf, sizeof buf, "%d", a->p.rep);
        right(516, 110, 19, ICE, buf);
        box(1024, 633, 477, 47, 0x06121fea);
        text(1047, 643, 19, ICE,
             english ? "N   Star chart        D   Home & crew"
                     : "N   星図・航法設定         D   住まいと乗員");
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
        if (p == HUB && j == 5) {
            name = english ? "Star chart" : "星図・航法設定";
            strcpy(buf, "N    NAVIGATION");
        }
        if (p == HUB && j == 4) {
            name = english ? "Home & crew" : "住まいと乗員";
            strcpy(buf, "D    HOMESTEAD");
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
        if (p == HANGAR && j == 6) {
            int tier = a->p.refit[a->p.model];
            name = a->refit_offer ? (english ? "Confirm refit" : "改修を確定")
                                  : (english ? "Hull refit" : "搭乗機改修");
            if (tier == 3)
                strcpy(buf, "MK 4   /   MAX");
            else
                snprintf(buf, sizeof buf, "%s   /   %d CR", models[a->p.model], refit_price[tier]);
        }
        if (p == PAUSE)
            name = a->cruising && j ? (j == 1 ? (english ? "Restart free flight" : "自由航行をやり直す")
                                              : (english ? "Return home" : "母港へ戻る"))
                                    : pause_rows[j];
        if (p == REPORT)
            name = j ? "再出撃" : "母港へ戻る";
        item(a, j, name, buf);
    }
    if (p == REPORT) {
        career_hud(a);
        bounty_hud(a);
    }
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
    if (p == HOME || p == REPORT)
        journal_banner(a);
    if (p == HANGAR && i < 6)
        box(578, 680, 438, 110, 0x06121fea);
    if (p == HANGAR && i == 6)
        refit_panel(a);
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
        snprintf(buf, sizeof buf, "MK %d", a->p.refit[i] + 1);
        right(991, 699, 20, GOLD, buf);
        text(600, 742, 20, PAPER,
             (const char *[]){"扱いやすく、あらゆる作戦に対応。", "速度を生かして救助や追撃を行う。",
                              "母船を守る防御ドームを展開。", "分身で敵の攻撃を引きつける。",
                              "太陽嵐で周囲の敵に損害を与える。"}[i]);
    }
    if (p == HANGAR) {
        box(1024, 565, 208, 52, 0x123342ed);
        box(1240, 565, 261, 52, 0x593e1af5);
        box(1240, 565, 4, 52, GOLD);
        text(1257, 577, 20, GOLD, english ? "H   Inspect in 3D" : "H   整備ドックで見る");
        text(1048, 577, 20, ICE, english ? "C    Components" : "C    パーツ交換");
        box(1024, 627, 477, 52, INK);
        snprintf(buf, sizeof buf,
                 english ? "TAB   Compare      /      Length  %.0f m"
                         : "TAB   機体サイズ比較      /      全長  %.0f m",
                 hull_length(model));
        text(1048, 639, 20, ICE, buf);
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
         : p == PAUSE  ? (english ? "↑ ↓   Select        ENTER   Confirm        ESC   Resume        F3   JP / EN"
                                  : "↑ ↓   選択        ENTER   決定        ESC   再開        F3   EN / 日本語")
                       : "↑ ↓   選択        ENTER   決定        ESC   戻る        F3   EN / 日本語");
    snprintf(buf, sizeof buf, "任務達成    %03d      /      ORBIT   07", a->p.missions);
    right(1501, 839, 17, DIM, buf);
}

int refit_test(void) {
    for (int i = 0; i < 5; i++) {
        App a = {.preview = true, .page = HANGAR, .row = 6};
        load_profile(&a);
        a.p.owned = 31;
        a.p.model = i;
        a.p.credits = 899;
        choose(&a, 1);
        if (a.refit_offer || a.p.refit[i] || a.p.credits != 899)
            return 1;
        a.p.credits = 10000;
        choose(&a, 1);
        back(&a);
        if (a.page != HANGAR || a.refit_offer || a.p.refit[i] || a.p.credits != 10000)
            return 1;
        for (int k = 0; k < 3; k++) {
            choose(&a, 1);
            if (!a.refit_offer || a.p.refit[i] != k)
                return 1;
            choose(&a, 1);
        }
        choose(&a, 1);
        if (a.p.refit[i] != 3 || a.p.credits != 4100 || a.refit_offer)
            return 1;
        a.p.gear[0] = 2;
        refit_apply(&a);
        refit_apply(&a);
        int slot = specialty[i].gear;
        if (a.g.gear[0] != 5 || a.p.gear[0] != 2 || (slot < 0 ? a.g.reactor : a.g.gear[slot]) != 3)
            return 1;
        a.p.model = (i + 1) % 5;
        refit_apply(&a);
        if (a.g.gear[0] != 2 || a.g.reactor || a.g.gear[5])
            return 1;
    }
    return 0;
}
