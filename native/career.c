#include "ops.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>

#define CYAN 0x7debf9ff
#define GOLD 0xffba60ff
#define WHITE 0xf1f7ffff
#define MUTED 0xa7bed4ff
#define INK 0x081625ee
#define ALERT 0xff8c7aff

static const int threshold[] = {0, 100, 260, 520, 950, 1550, 2400};
static const int percent[] = {100, 130, 170, 225, 300};
static const int first[] = {150, 230, 330, 470, 700};
static const int extra[] = {0, 40, 60, 30, 85, 100};
static const int license_needed[] = {0, 0, 0, 0, 2, 4};
static const int price[] = {180, 150, 170, 140, 130, 1800};
static const int targets[] = {0, 3, 7, 12};
static const char grades[] = "FEDCBAS";
static const char *const ranks[] = {"CADET", "PILOT", "VETERAN", "ACE", "ECLIPSE"};
static const char *const titles[] = {"軌道の騎士", "先鋒", "守護者", "天を裂く者", "蝕の覇者"};
static const char *const trust[] = {"新規", "常連", "信頼", "提携"};
static const char *const deals[] = {"自由飛行",     "少数編成", "無傷の帰還",
                                    "ワープの達人", "単独任務", "特急便"};
static const char *const clients[] = {"HAVEN DISPATCH",  "LANTERN RELIEF",  "ORBITAL MUTUAL",
                                      "PARALLAX SURVEY", "NIGHTJAR BUREAU", "SUNDIAL COURIERS"};
static const char *const conditions[] = {
    "追加条件なし。現在の継続契約を解除します。", "僚機は最大2機。支援母船は同行可能です。",
    "船体への被弾ゼロ。修理しても無効です。",     "往路のワープを2回。帰還は数えません。",
    "僚機と支援母船を全て待機させてください。",   "45秒未満で任務を達成してください。"};
static const char *const quotes[] = {"好きなように飛んでくれ。報酬はいつも通りだ。",
                                     "救急艇が通れるように避難航路を空けてくれ。",
                                     "保険を引き受ける条件は、船体に傷ひとつないことだ。",
                                     "連続ジャンプで生じる位置のずれを測ってくれ。",
                                     "推進反応が一つなら監視網を抜けられる。",
                                     "次の通信機会を逃すな。時間がない。"};
static const char *const familiar[] = {"",
                                       "第六病棟の子供たちが君の船を描いたよ。",
                                       "組合が君の飛行記録を教材に使いたいそうだ。",
                                       "新しい航路には君の船の名を付けたよ。",
                                       "航路の全容を知るのは君と局長だけだ。",
                                       "中継班は君の到着で時計を合わせているよ。"};
static const char *const modules[] = {"FLUX ARRAY",   "HEAT SINK", "AEGIS",
                                      "VECTOR DRIVE", "WING LINK", "SERAPH CORE"};
static const char *const effects[] = {"攻撃力 +12%",       "冷却速度 +20%",     "シールド +15",
                                      "ブースト回復 +25%", "僚機の攻撃力 +35%", "攻撃力 +25% と覚醒能力"};
static int tier(const Profile *p, int i) {
    for (int t = 3; t > 0; t--)
        if (p->fulfilled[i] >= targets[t])
            return t;
    return 0;
}
static int rate(const Profile *p, int i) { return i ? extra[i] + 5 * tier(p, i) : 0; }
int grade(const App *a) {
    for (int i = 6; i > 0; i--)
        if (a->p.rep >= threshold[i])
            return i;
    return 0;
}
static int sectors(const Profile *p) {
    int mask = 0;
    for (int i = 0; i < 5; i++)
        mask |= p->medals[i];
    return !!(mask & 1) + !!(mask & 2) + !!(mask & 4);
}
static const char *title(const Profile *p) {
    for (int i = 4; i >= 0; i--)
        if (p->medals[i] == 7)
            return titles[i];
    return "新人";
}
static int scaled(int pay, int pct) { return (pay * pct + 50) / 100; }
static int base(int mode, int mission) {
    static const int fees[][3] = {{400, 560, 750}, {0, 0, 0}, {350, 490, 650}, {220, 300, 380}};
    return fees[mode][mission];
}
static int bonus(const Profile *p, int mode, int m) {
    int medals = mode == 2 ? p->trophies[p->level] : p->medals[p->level];
    return (medals & (1 << m)) ? 0 : first[p->level] + (mode == 2 ? 100 : 0);
}
static bool eligible(const App *a, int id) {
    if (grade(a) < license_needed[id])
        return false;
    switch (id) {
    case 1:
        return fleet_active(a) <= 2;
    case 2:
        return !a->g.hull_hits;
    case 3:
        return a->career.jumps >= 2;
    case 4:
        return !fleet_active(a) && !a->p.carrier;
    case 5:
        return a->g.time < 45;
    default:
        return false;
    }
}
void career_start(App *a) {
    a->career = (careerState){.grade_start = grade(a)};
    a->reward = 0;
}
// A completed endless wave is banked immediately. A terminal settlement can only
// claim the kill delta since the last wave, and never repeats its fixed fee.
static void settle(App *a, int wave, bool won) {
    careerState *c = &a->career;
    Profile *p = &a->p;
    int m = a->mission, d = p->level, id = p->deal;
    int kills = SDL_clamp(a->g.kills - c->kills_paid, 0, 20);
    int fee = wave ? 70 + 10 * SDL_min(20, wave) : base(a->mode, m);
    int pay = scaled((won ? fee : 0) + kills * (won ? 12 : 4), percent[d]);
    int rep = won ? scaled(wave ? 20 : a->mode == 2 ? 120 : 70, percent[d]) : 0;
    if (won && !wave) {
        c->first = bonus(p, a->mode, m);
        (a->mode == 2 ? p->trophies : p->medals)[d] |= 1 << m;
        if (eligible(a, id)) {
            c->premium = scaled(pay, rate(p, id));
            p->fulfilled[id] = SDL_min(999999, p->fulfilled[id] + 1);
            rep += 25;
        }
        pay += c->premium + c->first;
        p->missions = SDL_min(999999, p->missions + 1);
    }
    c->kills_paid = a->g.kills;
    c->renown += rep;
    p->rep = SDL_min(9999999, p->rep + rep);
    int credit = SDL_min(9999999 - p->credits, pay);
    c->payout += credit;
    p->credits += credit;
    int points = 100 * SDL_min(a->g.kills, 90000) + 400 * a->g.rescued;
    if (won && !wave)
        points += SDL_max(500, 3000 - (int)(24 * a->g.time)) + (int)(4 * a->g.hp);
    p->records[d] = SDL_max(points, p->records[d]);
}
void career_pay(App *a) {
    if (a->career.paid || !a->g.status)
        return;
    a->career.paid = true;
    settle(a, a->mode == 1 ? SDL_max(1, a->wave) : 0, a->g.status == 1);
    a->reward = a->career.payout;
}
void career_tick(App *a, Input in, float dt) {
    (void)in;
    (void)dt;
    careerState *c = &a->career;
    if (c->paid)
        return;
    if (a->g.warp_cd > 7 && c->last_cd <= 7)
        c->jumps++;
    c->last_cd = a->g.warp_cd;
    if (a->mode == 1 && a->wave > 1 && a->wave - 1 > c->wave_paid) {
        c->wave_paid = a->wave - 1;
        settle(a, c->wave_paid, true);
        save_profile(a);
    }
}

static int limit(int i) { return i == 5 ? 1 : 3; }
static int cost(const Profile *p, int i) { return price[i] * (p->gear[i] + 1); }
static void buy(App *a, int i) {
    Profile *p = &a->p;
    if (p->gear[i] >= limit(i)) {
        notify(a, "最大まで強化済みです");
        return;
    }
    if (i == 5 && sectors(p) < 3) {
        notify(a, "全3宙域をクリアしてください");
        return;
    }
    if (p->credits < cost(p, i)) {
        notify(a, "所持金が不足しています");
        return;
    }
    p->credits -= cost(p, i);
    p->gear[i]++;
    notify(a, "強化完了。次の出撃から有効です");
}
void career_key(App *a, SDL_Keycode key) {
    if (a->page == FLIGHT || !(a->op == 1 || a->op == 4))
        return;
    if (key == SDLK_UP || key == SDLK_DOWN)
        a->cursor = (a->cursor + (key == SDLK_UP ? 5 : 1)) % 6;
    if ((key == SDLK_LEFT || key == SDLK_RIGHT) && a->op == 1)
        a->p.level = (a->p.level + (key == SDLK_LEFT ? 4 : 1)) % 5;
    if (key != SDLK_RETURN && key != SDLK_KP_ENTER && key != SDLK_SPACE)
        return;
    int i = a->cursor;
    if (a->op == 4) {
        buy(a, i);
        return;
    }
    if (grade(a) < license_needed[i]) {
        notify(a, "免許ランクが不足しています");
        return;
    }
    a->p.deal = i;
    notify(a, i ? "継続契約を受注しました" : "継続契約を解除しました");
}

static void label(float x, float y, int size, Color c, const char *fmt, ...) {
    char buf[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof buf, fmt, args);
    va_end(args);
    text(x, y, size, c, buf);
}
static void gear_panel(const App *a, int i) {
    const Profile *p = &a->p;
    ship(1120, 366, 390, 1.05f + .09f * sinf(a->time), .62f, .02f, p->model >= 3 ? p->model + 2 : p->model,
         .14f, a->time);
    text(775, 520, 32, WHITE, modules[i]);
    label(775, 572, 23, CYAN, "%s%s", i == 5 ? "" : "各段階で ", effects[i]);
    if (i == 5) {
        text(775, 647, 20, WHITE, "B で覚醒。6秒間、発熱無効・火力1.55倍。");
        label(775, 688, 19, GOLD, "全宙域の制覇で解禁    %d / 3", sectors(p));
    } else {
        label(775, 647, 20, WHITE, "装着済み    %d / 3    次の段階は基本価格の%d倍", p->gear[i],
              SDL_min(3, p->gear[i] + 1));
        text(775, 688, 19, MUTED, "購入後に自動装着。機体を替えても効果は継続します。");
    }
}
static void board(const App *a, int i) {
    const Profile *p = &a->p;
    int d = p->level, t = tier(p, i);
    text(775, 230, 18, GOLD, clients[i]);
    text(775, 274, 34, WHITE, deals[i]);
    text(775, 332, 21, WHITE, t ? familiar[i] : quotes[i]);
    text(775, 377, 21, CYAN, conditions[i]);
    if (i) {
        label(775, 429, 18, MUTED, "%s   /   達成 %d 件     基本 +%d%%   信頼 +%d%%   信用 +25", trust[t],
              p->fulfilled[i], extra[i], t * 5);
        if (grade(a) < license_needed[i])
            label(775, 466, 19, ALERT, "免許 %c で解禁    あと %d 信用", grades[license_needed[i]],
                  threshold[license_needed[i]] - p->rep);
        else if ((i == 1 || i == 4) && !eligible(a, i))
            text(775, 466, 19, ALERT, "現在の編成では割増なし。出撃前に編成を変更してください。");
        else if (t < 3)
            label(775, 466, 19, GOLD, "あと %d 件で%s    次回から合計 +%d%%",
                  targets[t + 1] - p->fulfilled[i], trust[t + 1], rate(p, i) + 5);
        else
            text(775, 466, 19, GOLD, "信頼度最大");
    }
    box(775, 516, 675, 1, 0x9ebdd46a);
    text(775, 541, 17, MUTED, "通常作戦の見込額    /    初回・契約込み、撃破・回収品を除く");
    static const char *const jobs[] = {"救難", "迎撃", "防衛"};
    for (int m = 0; m < 3; m++) {
        int pay = scaled(base(0, m), percent[d]);
        int amount = pay + bonus(p, 0, m) + scaled(pay, rate(p, i));
        label(775 + 226 * m, 582, 20, WHITE, "%s   %d CR", jobs[m], amount);
        label(775 + 226 * m, 645, 17, (p->medals[d] & (1 << m)) ? CYAN : GOLD, "%s   /   %s",
              (p->medals[d] & (1 << m)) ? "制覇" : "初回",
              (p->trophies[d] & (1 << m)) ? "ボス撃破" : "ボス未撃破");
    }
    label(775, 691, 18, MUTED, "最高得点  %07d     初回加算  +%d CR     無限戦は契約対象外", p->records[d],
          first[d]);
}
void career_draw(App *a) {
    Profile *p = &a->p;
    int d = p->level, g = grade(a);
    bool gear = a->op == 4;
    box(0, 0, 1600, 900, 0x030b1896);
    text(105, 52, 18, CYAN, gear ? "PERMANENT MODULES" : "HAVEN   /   CONTRACTS");
    text(105, 90, 45, WHITE, gear ? "装備強化" : "傭兵契約");
    label(760, 62, 23, GOLD, "免許 %c    /    %s      信用 %d      %d CR", grades[g], title(p), p->rep,
          p->credits);
    float progress = g == 6 ? 1 : (float)(p->rep - threshold[g]) / (threshold[g + 1] - threshold[g]);
    box(760, 112, 670, 5, 0x354860ff);
    box(760, 112, 670 * progress, 5, CYAN);
    if (g < 6)
        label(760, 130, 16, MUTED, "次の免許 %c まで %d 信用", grades[g + 1], threshold[g + 1] - p->rep);
    label(105, 166, 22, gear ? MUTED : GOLD,
          gear ? "難易度    %s       報酬 %d%%" : "難易度    <    %s    >     報酬 %d%%", ranks[d],
          percent[d]);
    for (int i = 0; i < 6; i++) {
        float y = 220 + 86 * i;
        bool selected = i == a->cursor;
        box(105, y, 570, 77, selected ? 0x124056f7 : INK);
        if (selected)
            box(105, y, 5, 77, CYAN);
        text(131, y + 11, 23, selected ? CYAN : WHITE, gear ? modules[i] : deals[i]);
        text(131, y + 45, 16, MUTED, gear ? effects[i] : clients[i]);
        if (gear) {
            if (p->gear[i] == limit(i))
                text(542, y + 23, 20, CYAN, "最大");
            else if (i == 5 && sectors(p) < 3)
                text(542, y + 23, 20, MUTED, "未解禁");
            else
                label(520, y + 23, 20, p->credits >= cost(p, i) ? GOLD : ALERT, "%d CR", cost(p, i));
            for (int j = 0; j < limit(i); j++)
                box(383 + j * 32, y + 35, 27, 6, j < p->gear[i] ? CYAN : 0x48617cff);
        } else {
            if (i == p->deal)
                text(374, y + 25, 17, CYAN, i ? "契約中" : "選択中");
            if (grade(a) < license_needed[i])
                label(542, y + 23, 20, MUTED, "免許 %c", grades[license_needed[i]]);
            else if (i)
                label(542, y + 23, 20, GOLD, "+%d%%", rate(p, i));
        }
    }
    box(730, 195, 765, 548, INK);
    if (gear)
        gear_panel(a, a->cursor);
    else
        board(a, a->cursor);
    if (gear) {
        box(1080, 772, 420, 80, 0x18415aff);
        text(1108, 795, 22, GOLD, english ? "TAB    Equip modules" : "TAB    攻撃モジュール");
    }
    text(106, 798, 21, CYAN,
         gear ? "上下    選択         ENTER    購入して装着         ESC    戻る"
              : "上下    依頼を選択         左右    難易度を変更         ENTER    契約を確定         ESC    "
                "戻る");
}

void wrist_contract(const App *a, char *out, size_t size) {
    int i = a->p.deal;
    const char *names[] = {"Free", "Small crew", "Unscathed", "Warp", "Solo", "Express"};
    char state[64];
    if (i == 3)
        snprintf(state, sizeof state, "%d / 2", SDL_min(a->career.jumps, 2));
    else if (i == 5)
        snprintf(state, sizeof state, "%.1f s", fmaxf(0, 45 - a->g.time));
    else
        snprintf(state, sizeof state, "%s",
                 eligible(a, i) ? (english ? "Met" : "条件達成中") : (english ? "Unmet" : "条件未達"));
    snprintf(out, size, "%s  +%d%%    %s", english ? names[i] : deals[i], rate(&a->p, i), state);
}
void career_hud(App *a) {
    const careerState *c = &a->career;
    int i = a->p.deal;
    if (a->page == REPORT) {
        label(96, 420, 19, CYAN, "免許 %c   %s    信用 +%d    記録 %07d", grades[grade(a)],
              grade(a) > c->grade_start ? "昇格" : "", c->renown, a->p.records[a->p.level]);
        if (a->mode == 1)
            label(96, 463, 19, GOLD, "精算済み    %d 波    /    合計 %d CR", c->wave_paid, c->payout);
        else
            label(96, 463, 19, GOLD, "%s   +%d CR      初回 +%d CR", deals[i], c->premium, c->first);
    } else if (a->page == FLIGHT && !wrist_mission_active(a) && a->mode != 1 && i) {
        char state[64];
        if (i == 3)
            snprintf(state, sizeof state, "%d / 2 回", SDL_min(c->jumps, 2));
        else if (i == 5)
            snprintf(state, sizeof state, "残り %.1f 秒", fmaxf(0, 45 - a->g.time));
        else
            snprintf(state, sizeof state, "%s", eligible(a, i) ? "条件達成中" : "条件未達");
        box(55, 197, 378, 32, INK);
        label(76, 201, 17, eligible(a, i) ? CYAN : GOLD, "%s  +%d%%     %s", deals[i], rate(&a->p, i), state);
    }
}

int career_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.level = 0;
    a.op = 1;
    a.cursor = 4;
    career_key(&a, SDLK_RETURN);
    if (a.p.deal)
        return 1;
    a.cursor = 1;
    career_key(&a, SDLK_RETURN);
    for (int i = 0; i < 4; i++) {
        career_start(&a);
        a.g.status = 1;
        career_pay(&a);
        career_pay(&a);
        if (a.reward != 560 + (i == 0 ? 150 : i == 3 ? 20 : 0) || a.p.fulfilled[1] != i + 1)
            return 1;
    }
    if (a.p.credits != 2410 || a.p.rep != 380 || grade(&a) != 2)
        return 1;
    a.op = 4;
    a.cursor = 5;
    career_key(&a, SDLK_RETURN);
    if (a.p.gear[5] || a.p.credits != 2410)
        return 1;
    a.p.medals[1] = 6;
    career_key(&a, SDLK_RETURN);
    career_key(&a, SDLK_RETURN);
    if (a.p.gear[5] != 1 || a.p.credits != 610)
        return 1;
    a.mode = 1;
    career_start(&a);
    a.g.status = 0;
    a.wave = 2;
    a.g.kills = 5;
    for (int i = 0; i < 2; i++)
        career_tick(&a, (Input){0}, .01f);
    a.g.status = 2;
    a.g.kills = 7;
    career_pay(&a);
    if (a.p.credits != 758 || a.reward != 148 || a.p.rep != 400)
        return 1;
    a.mode = 2;
    a.p.deal = 2;
    a.g.hull_hits = 1;
    a.g.kills = 0;
    a.g.status = 1;
    career_start(&a);
    career_pay(&a);
    return a.reward != 600 || a.p.trophies[0] != 1 || a.career.premium != 0;
}
