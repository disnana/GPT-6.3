#include "ops.h"
#include "roster.h"
#include <math.h>
#include <stdio.h>

#define PAPER 0xf1f7ffff
#define DIM 0xa7bed4ff
#define ICE 0x7debf9ff
#define GOLD 0xffb454ff
#define INK 0x0a1624ef
#define MAX_WINGS 120
#define ROWS 8
static const char *const models[] = {"KITE", "SWIFT", "ATLAS", "MIRAGE", "HELIOS"};
static const char *const hulls[] = {"汎用戦闘機", "高速迎撃機", "重装戦闘機", "電子戦機", "高出力戦闘機"};
static const char *const chips[] = {"随伴", "追撃", "護衛", "修理", "回収"};
static const char *const parts[] = {"標準", "ターボ", "増幅器", "リレー"};
static const char *const orders[] = {"隊形を保ち、友軍を援護する。", "標的に接近し、側面から攻撃する。",
                                     "友軍を守り、敵の攻撃を軽減する。", "損傷した友軍の修理を支援する。",
                                     "余剰エネルギーを回収し、自機を支援する。"};
static const char *const benefits[] = {"標準仕様の機体。", "飛行速度が上がる。", "役割ごとの効果を高める。",
                                       "行動間隔を短縮する。"};
static const int hire[] = {320, 580, 710, 845, 1120};
static const int chip_price[] = {0, 200, 220, 280, 240};
static const int part_price[] = {0, 140, 220, 180};

int fleet_active(const App *a) {
    int active = 0;
    for (int i = 0; i < a->p.count; i++)
        active += a->p.wing[i].active != 0;
    return active;
}
static int entries(const App *a) { return a->p.count + (a->p.count < MAX_WINGS); }
static void select_row(App *a, int index) {
    int n = entries(a);
    a->cursor = (index + n) % n;
    a->column = 0;
    a->option = 0;
}
static int choices(const App *a) {
    return a->cursor == a->p.count || a->column == 0 ? 5 : a->column == 1 ? 4 : 2;
}
// Offset from the actual saved value: opening a new menu always previews the current loadout.
static int candidate(const App *a) {
    if (a->cursor == a->p.count)
        return a->option;
    const Wing *w = &a->p.wing[a->cursor];
    int base = a->column == 0 ? w->chip : a->column == 1 ? w->part : !w->active;
    return (base + a->option) % choices(a);
}
static int price(const App *a, int id) {
    if (a->cursor == a->p.count)
        return hire[id];
    const Wing *w = &a->p.wing[a->cursor];
    if (!a->column)
        return w->chips & (1 << id) ? 0 : chip_price[id];
    if (a->column == 1)
        return w->parts & (1 << id) ? 0 : part_price[id];
    return 0;
}
static void commit(App *a) {
    Profile *p = &a->p;
    int id = candidate(a), cost = price(a, id);
    if (cost > p->credits) {
        notify(a, "所持金が足りません");
        return;
    }
    if (a->cursor == p->count) {
        if (p->count >= MAX_WINGS)
            return;
        p->wing[p->count++] = (Wing){.model = id, .active = 1, .chips = 1, .parts = 1};
        notify(a, "僚機が編隊に加わりました");
    } else {
        Wing *w = p->wing + a->cursor;
        if (!a->column) {
            w->chip = id;
            w->chips |= 1 << id;
        } else if (a->column == 1) {
            w->part = id;
            w->parts |= 1 << id;
        } else
            w->active = id;
        notify(a, a->column == 2 ? (id ? "出撃に設定" : "待機に設定") : "装備を変更しました");
    }
    p->credits -= cost;
    a->option = 0;
    audio_event(1);
}
// Preview and commit are built from the same live roster. No purchases or
// loadout changes are applied while switching tabs or editing the quantity.
#define L(ja, en) (english ? (en) : (ja))
typedef struct {
    int counts[5], total, carrier, unlocks;
    Wing wing[MAX_WINGS];
} Plan;
static int deploy_cap(const Profile *p) { return p->deal == 4 ? 0 : p->deal == 1 ? 2 : MAX_WINGS; }
static int limit(const App *a) {
    return a->fleet.batch == 1 ? MAX_WINGS - a->p.count : SDL_min(a->p.count, deploy_cap(&a->p));
}
static int recruit_model(int preset, int i) {
    // Mixed squads alternate between all five frames; the patrol package
    // favors inexpensive escorts and reserves one heavy slot per four.
    static const int patrol[] = {0, 1, 0, 2};
    return preset == 0 ? i % 5 : preset == 1 ? patrol[i % 4] : preset - 2;
}
static int best_part(const Wing *w, int role) {
    static const int order[][4] = {{2, 3, 1, 0}, {1, 2, 3, 0}, {3, 2, 1, 0}, {2, 3, 1, 0}, {2, 3, 1, 0}};
    for (int i = 0; i < 4; i++) {
        int part = order[role][i];
        if (w->parts & (1 << part))
            return part;
    }
    return w->part;
}
static int fit(const Wing *w, int role) {
    static const int affinity[5][5] = {
        {4, 3, 3, 3, 3}, {2, 6, 2, 1, 2}, {2, 1, 6, 3, 3}, {2, 4, 3, 3, 5}, {5, 4, 3, 6, 6}};
    int options = 0;
    for (int i = 0; i < 5; ++i)
        options += (w->chips >> i) & 1;
    return affinity[w->model][role] * 5 + (w->parts > 1 ? 7 : 0) + w->active + (w->chip == role) - options * 9;
}

// Find a free slot for this role, reassigning a flexible pilot if needed.
// Each recursive edge visits a new role, limiting the search to five levels.
static bool match_owned(const Profile *p, Plan *plan, int role, unsigned *seen) {
    if (*seen & (1u << role))
        return false;
    *seen |= 1u << role;
    int best = -1, score = -1000;
    for (int i = 0; i < p->count; ++i) {
        const Wing *w = &p->wing[i];
        if (plan->wing[i].active || !(w->chips & (1 << role)))
            continue;
        int value = fit(w, role) * 5 - (i + 5 - role) % 5;
        if (value > score) {
            best = i;
            score = value;
        }
    }
    if (best < 0) {
        for (int i = 0; i < p->count; ++i) {
            Wing *w = &plan->wing[i];
            if (w->active && (w->chips & (1 << role)) && match_owned(p, plan, w->chip, seen)) {
                best = i;
                break;
            }
        }
    }
    if (best < 0)
        return false;
    plan->wing[best].active = 1;
    plan->wing[best].chip = role;
    return true;
}

static int next_role(int preset, const int *counts, unsigned blocked) {
    static const int weights[3][5] = {{2, 4, 5, 3, 2}, {2, 8, 4, 2, 1}, {2, 2, 7, 5, 3}};
    int best = -1;
    for (int r = 0; r < 5; ++r) {
        if (blocked & (1u << r))
            continue;
        if (best < 0 || (!counts[r] && counts[best]) ||
            (!!counts[r] == !!counts[best] &&
             weights[preset][r] * (1 + counts[best]) > weights[preset][best] * (1 + counts[r])))
            best = r;
    }
    return best;
}

static void allocate(const Profile *p, const fleetState *f, Plan *plan) {
    unsigned blocked = 0;
    for (int n = 0; n < f->quantity;) {
        int role = next_role(f->preset, plan->counts, blocked);
        if (role < 0)
            break;
        unsigned seen = 0;
        if (f->owned_only && !match_owned(p, plan, role, &seen)) {
            blocked |= 1u << role;
            continue;
        }
        plan->counts[role]++;
        n++;
    }
    if (!f->owned_only) {
        // Reserve the most expensive unlocks first. Augmenting paths preserve
        // every previous match, so shared chips never generate a needless bill.
        static const int by_price[] = {3, 4, 2, 1, 0};
        int missing[5] = {0};
        for (int k = 0; k < 5; k++) {
            int role = by_price[k];
            for (int n = 0; n < plan->counts[role]; n++) {
                unsigned seen = 0;
                if (!match_owned(p, plan, role, &seen)) {
                    missing[role] = plan->counts[role] - n;
                    break;
                }
            }
        }
        for (int role = 0; role < 5; role++) {
            for (int n = 0; n < missing[role]; n++) {
                int best = -1, score = -1000;
                for (int i = 0; i < p->count; i++) {
                    if (plan->wing[i].active)
                        continue;
                    int value = fit(&p->wing[i], role) * 5 - (i + 5 - role) % 5;
                    if (value > score) {
                        best = i;
                        score = value;
                    }
                }
                if (best < 0)
                    break;
                Wing *w = &plan->wing[best];
                w->active = 1;
                w->chip = role;
                w->chips |= 1 << role;
                plan->total += chip_price[role];
                plan->unlocks++;
            }
        }
    }
    for (int i = 0; i < p->count; ++i) {
        Wing *w = &plan->wing[i];
        if (w->active)
            w->part = best_part(w, w->chip);
    }
}
static void plan_fleet(const App *a, Plan *plan) {
    const Profile *p = &a->p;
    const fleetState *f = &a->fleet;
    *plan = (Plan){.carrier = p->carrier};
    for (int i = 0; i < p->count; i++)
        plan->wing[i] = p->wing[i];
    if (f->batch == 1) {
        int room = deploy_cap(p) - fleet_active(a);
        for (int i = 0; i < f->quantity; i++) {
            int id = recruit_model(f->preset, i);
            plan->total += hire[id];
            plan->counts[id]++;
            plan->wing[p->count + i] = (Wing){.model = id, .active = i < room, .chips = 1, .parts = 1};
        }
        return;
    }
    if (p->deal == 4)
        plan->carrier = 0;
    for (int i = 0; i < p->count; i++)
        plan->wing[i].active = 0;
    allocate(p, f, plan);
}
static void batch_open(App *a, int tab) {
    fleetState *f = &a->fleet;
    f->confirm = f->owned_only = false;
    f->batch = tab;
    if (tab == 3) {
        roster_open(a);
        return;
    }
    f->preset = 0;
    f->quantity = tab == 1 ? SDL_min(5, limit(a)) : limit(a);
    a->notice_until = 0;
    audio_event(SOUND_PANEL);
}
static void batch_key(App *a, SDL_Keycode key) {
    fleetState *f = &a->fleet;
    Profile *p = &a->p;
    if (key == SDLK_TAB && !f->confirm) {
        batch_open(a, f->batch % 3 + 1);
        return;
    }
    if (f->batch == 3) {
        roster_key(a, key);
        return;
    }
    if (f->confirm) {
        if (key == SDLK_ESCAPE || key == SDLK_b) {
            f->confirm = false;
            return;
        }
        if (key != SDLK_y)
            return;
        key = SDLK_RETURN;
    }
    int cap = limit(a), min = f->batch == 1 && cap > 0, choices = f->batch == 1 ? 7 : 3;
    switch (key) {
    case SDLK_f:
        if (f->batch == 2)
            f->owned_only = !f->owned_only;
        break;
    case SDLK_ESCAPE:
    case SDLK_b:
        f->batch = 0;
        break;
    case SDLK_LEFT:
    case SDLK_RIGHT:
        f->preset = (f->preset + choices + (key == SDLK_LEFT ? -1 : 1)) % choices;
        break;
    case SDLK_UP:
    case SDLK_DOWN:
        f->quantity += key == SDLK_UP ? 1 : -1;
        break;
    case SDLK_PAGEUP:
    case SDLK_PAGEDOWN:
        f->quantity += key == SDLK_PAGEUP ? 10 : -10;
        break;
    case SDLK_HOME:
        f->quantity = min;
        break;
    case SDLK_END: {
        f->quantity = cap;
        if (f->batch == 1) {
            int remaining = p->credits;
            for (int i = 0; i < cap; i++) {
                remaining -= hire[recruit_model(f->preset, i)];
                if (remaining < 0) {
                    f->quantity = i;
                    break;
                }
            }
        }
        break;
    }
    case SDLK_RETURN:
    case SDLK_KP_ENTER: {
        if (f->quantity > cap || (f->batch == 1 && !f->quantity))
            return;
        Plan plan;
        plan_fleet(a, &plan);
        if (plan.total > p->credits)
            return;
        if (f->batch == 2 && plan.total && !f->confirm) {
            f->confirm = true;
            audio_event(SOUND_PANEL);
            return;
        }
        f->confirm = false;
        int start = p->count;
        if (f->batch == 1)
            p->count += f->quantity;
        for (int i = 0; i < p->count; i++)
            p->wing[i] = plan.wing[i];
        p->credits -= plan.total;
        p->carrier = plan.carrier;
        if (f->batch == 1)
            select_row(a, start);
        else {
            a->column = 0;
            a->option = 0;
        }
        notify(a, f->batch == 1 ? L("一括雇用が完了しました", "Squad recruited")
                                : L("編成を更新しました", "Deployment updated"));
        save_profile(a);
        f->batch = 0;
        audio_event(1);
        return;
    }
    default:
        return;
    }
    f->quantity = SDL_clamp(f->quantity, min, cap);
    audio_event(0);
}
void fleet_tap(App *a, float x, float y) {
    if (a->op != 2 || a->page == FLIGHT)
        return;
    if (!a->fleet.batch) {
        if (x >= 410 && x < 718 && y >= 83 && y < 139)
            batch_open(a, 1);
        return;
    }
    if (x < 280 || x >= 1320)
        return;
    if (a->fleet.batch == 2 && a->fleet.confirm) {
        if (y >= 694 && y < 762 && x >= 310 && x < 585)
            batch_key(a, SDLK_ESCAPE);
        if (y >= 694 && y < 762 && x >= 610 && x < 884)
            batch_key(a, SDLK_y);
        return;
    }
    if (y >= 128 && y < 199 && !a->fleet.confirm) {
        int tab = 1 + (int)((x-280)*3/1040);
        if (a->fleet.batch != tab)
            batch_open(a, tab);
    } else if (a->fleet.batch == 3) {
        roster_tap(a, x, y);
    } else if (a->fleet.batch == 2 && y >= 208 && y < 253 && x >= 900 && x < 1290) {
        batch_key(a, SDLK_f);
    } else if (y >= 261 && y < 337) {
        if (x < 390 || x >= 1210)
            batch_key(a, x < 390 ? SDLK_LEFT : SDLK_RIGHT);
    } else if (y >= 364 && y < 430) {
        if (x >= 310 && x < 500)
            batch_key(a, x < 405 ? SDLK_PAGEDOWN : SDLK_DOWN);
        if (x >= 1100 && x < 1290)
            batch_key(a, x < 1195 ? SDLK_UP : SDLK_PAGEUP);
        if (x >= 850 && x < 1020)
            batch_key(a, SDLK_END);
    } else if (y >= 694 && y < 762) {
        if (x >= 310 && x < 585)
            batch_key(a, SDLK_ESCAPE);
        if (x >= 898 && x < 1290)
            batch_key(a, SDLK_RETURN);
    }
}
static void label_mid(float x, float y, int size, Color color, const char *s) {
    text(x - measure(size, s) * .5f, y, size, color, s);
}
static void batch_draw(App *a) {
    const fleetState *f = &a->fleet;
    const Profile *p = &a->p;
    Plan plan;
    bool buying = f->batch == 1;
    char buf[160];
    const Color red = 0xff907aff, muted = 0x122941ff;
    box(0, 0, 1600, 900, 0x010813c9);
    box(280, 91, 1040, 725, 0x051524ff);
    text(310, 99, 15, ICE, "WING COMMAND    /    02");
    snprintf(buf, sizeof buf, "%d CR", p->credits);
    text(1290 - measure(18, buf), 96, 18, GOLD, buf);
    const char *tabs[] = {L("一括雇用", "Recruit squad"), L("自動編成", "Auto balance"),
                          L("整理・一括解雇", "Sort / Dismiss")};
    float width = 1040.f / 3;
    for (int i = 0; i < 3; i++) {
        float x = 280 + width * i;
        bool sel = i + 1 == f->batch;
        box(x, 128, width, 71, sel ? 0x12465aff : muted);
        if (sel)
            box(x, 196, width, 3, ICE);
        label_mid(x + width/2, 146, 24, sel ? ICE : DIM, tabs[i]);
    }
    if (f->batch == 3) {
        roster_draw(a);
        return;
    }
    plan_fleet(a, &plan);
    if (!buying) {
        box(900, 208, 390, 45, f->confirm ? muted : 0x163749ff);
        label_mid(1095, 218, 18, f->confirm ? DIM : ICE,
                  f->owned_only ? L("F    解放済みのみ", "F    Owned AI only")
                                : L("F    不足 AI の購入を見積もる", "F    Include missing AI"));
    }
    static const char *const tactics[][2] = {
        {"均衡", "Balanced"}, {"追撃重視", "Pursuit"}, {"護衛重視", "Guard"}};
    const char *name = buying ? (f->preset == 0   ? L("混成部隊", "Mixed squad")
                                 : f->preset == 1 ? L("哨戒部隊", "Patrol")
                                                  : models[f->preset - 2])
                              : tactics[f->preset][english];
    text(310, 220, 18, DIM, buying ? L("雇用する機種", "Squad type") : L("配備方針", "Doctrine"));
    box(310, 261, 980, 76, muted);
    label_mid(800, 280, 27, PAPER, name);
    label_mid(350, 277, 30, ICE, "<");
    label_mid(1250, 277, 30, ICE, ">");
    const char *steps[] = {"-10", "-1", "+1", "+10"};
    for (int i = 0; i < 4; i++) {
        float x = 310 + (i % 2) * 95 + (i >= 2 ? 790 : 0);
        box(x, 364, 90, 66, muted);
        label_mid(x + 45, 380, 23, ICE, steps[i]);
    }
    snprintf(buf, sizeof buf, "%s     %d   /   %d", buying ? L("雇用数", "Recruits") : L("出撃数", "Deploy"),
             f->quantity, limit(a));
    label_mid(684, 380, 24, PAPER, buf);
    box(850, 364, 170, 66, 0x163749ff);
    label_mid(935, 383, 19, ICE, buying ? L("予算上限", "Affordable") : L("最大", "Max"));
    static const char *const roles[] = {"Wing", "Pursuit", "Guard", "Repair", "Recovery"};
    for (int i = 0; i < 5; i++) {
        float x = 310 + i * 198;
        int n = plan.counts[i];
        box(x, 455, 188, 90, muted);
        label_mid(x + 94, 466, 17, n ? ICE : DIM, buying ? models[i] : L(chips[i], roles[i]));
        snprintf(buf, sizeof buf, "%d", n);
        label_mid(x + 94, 492, 26, n ? PAPER : DIM, buf);
        if (n)
            box(x, 541, 188.f * n / f->quantity, 4, ICE);
    }
    int balance = p->credits - plan.total;
    bool ok = balance >= 0 && (!buying || f->quantity);
    if (buying)
        snprintf(buf, sizeof buf,
                 L("合計   %d CR        残金   %d CR        保有   %d / 120",
                   "Cost   %d CR        Balance   %d CR        Owned   %d / 120"),
                 plan.total, balance, p->count + f->quantity);
    else if (plan.total)
        snprintf(buf, sizeof buf,
                 L("AI 解放  %d 機     合計  %d CR     残金  %d CR     待機  %d",
                   "AI unlocks  %d     Cost  %d CR     Balance  %d CR     Reserve  %d"),
                 plan.unlocks, plan.total, balance, p->count - f->quantity);
    else
        snprintf(buf, sizeof buf,
                 L("無料     /     出撃   %d       待機   %d       母船   %s",
                   "Free     /     Active   %d      Reserve   %d      Carrier   %s"),
                 f->quantity, p->count - f->quantity, plan.carrier ? "ON" : "OFF");
    text(310, 577, 22, ok ? PAPER : red, buf);
    const char *hint = buying ? L("契約の出撃上限を超える新規僚機は待機します。",
                                  "New recruits beyond the contract limit join the reserve.")
                              : L("解放済みの僚機 AI とパーツのみ使用。待機機の装備は保持します。",
                                  "Only unlocked AI and parts are used. Reserves keep their equipment.");
    if (!ok)
        hint = f->quantity
                   ? L("資金不足です。雇用数を減らしてください。", "Insufficient funds. Reduce squad size.")
                   : L("保有枠が満員です。", "Roster full.");
    else if (!buying && p->deal == 4)
        hint = L("単独契約のため全機と母船が待機します。",
                 "Solo contract. All ships and carrier will stand down.");
    else if (!buying && p->deal == 1)
        hint = L("少数契約のため最大2機。解放済みの装備のみ使用します。",
                 "Two-ship contract. Uses only unlocked equipment.");
    if (!buying && plan.total)
        hint = !ok ? L("資金不足です。F で無料編成に切替、または出撃数を減らしてください。",
                       "Not enough credits. Press F for owned AI only or deploy fewer ships.")
             : f->confirm ? L("表示額で不足 AI を購入して編成しますか？  ESC で見積もりに戻ります。",
                              "Buy the missing AI and deploy? Esc returns to the estimate.")
                          : L("不足分のみ機体ごとに解放します。F で無料編成。パーツの購入はありません。",
                              "Unlock missing AI per ship. F for owned AI only. No parts will be bought.");
    if (!buying && f->owned_only && f->quantity && plan.counts[0] == f->quantity)
        hint = L("出撃機は随伴のみです。F で他の役割に必要な AI の購入額を確認できます。",
                 "Only wing duty available. Press F to preview the cost of other roles.");
    text(310, 634, 19, ok ? DIM : red, hint);
    box(310, 694, 275, 68, muted);
    label_mid(447, 714, 20, DIM, L("ESC    戻る", "ESC    Cancel"));
    if (f->confirm) {
        box(610, 694, 274, 68, 0x694322ff);
        label_mid(747, 714, 19, GOLD, L("Y    購入して適用", "Y    Buy and apply"));
        return;
    }
    box(898, 694, 392, 68, ok ? 0x14555eff : muted);
    label_mid(1094, 712, 22, ok ? ICE : DIM,
              buying ? L("ENTER    一括雇用", "ENTER    Recruit squad")
                     : plan.total ? L("ENTER    購入内容を確認", "ENTER    Review cost")
                                  : L("ENTER    編成を適用", "ENTER    Apply"));
    text(310, 779, 16, DIM,
         L("TAB   切替     左右   方針     上下   機数     PgUp / PgDn   10機単位     END   上限",
           "Tab   Mode     Left / Right   Preset     Up / Down   Count     PgUp / PgDn   10 ships     End   "
           "Max"));
}

void fleet_key(App *a, SDL_Keycode key) {
    if (a->page == FLIGHT || a->op != 2)
        return;
    if (a->fleet.batch) {
        batch_key(a, key);
        return;
    }
    if (key == SDLK_b) {
        batch_open(a, 1);
        return;
    }
    switch (key) {
    case SDLK_UP:
        select_row(a, a->cursor - 1);
        break;
    case SDLK_DOWN:
        select_row(a, a->cursor + 1);
        break;
    case SDLK_PAGEUP:
        select_row(a, SDL_max(0, a->cursor - ROWS));
        break;
    case SDLK_PAGEDOWN:
        select_row(a, SDL_min(entries(a) - 1, a->cursor + ROWS));
        break;
    case SDLK_HOME:
        select_row(a, 0);
        break;
    case SDLK_n:
    case SDLK_END:
        if (a->p.count == MAX_WINGS)
            notify(a, "僚機は最大120機です");
        select_row(a, entries(a) - 1);
        break;
    case SDLK_TAB:
        if (a->cursor < a->p.count) {
            a->column = (a->column + 1) % 3;
            a->option = 0;
        }
        break;
    case SDLK_LEFT:
    case SDLK_RIGHT:
        a->option = (a->option + (key == SDLK_LEFT ? -1 : 1) + choices(a)) % choices(a);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        commit(a);
        return;
    case SDLK_SPACE:
        if (a->cursor < a->p.count) {
            Wing *w = &a->p.wing[a->cursor];
            w->active = !w->active;
            notify(a, w->active ? "出撃に設定" : "待機に設定");
        }
        break;
    case SDLK_o:
        a->p.carrier = !a->p.carrier;
        notify(a, a->p.carrier ? "母船支援を要請しました" : "母船支援を解除しました");
        break;
    case SDLK_a:
    case SDLK_s:
    case SDLK_d:
        for (int i = 0; i < a->p.count; i++)
            a->p.wing[i].active = key == SDLK_a || (key == SDLK_d && i < 2);
        notify(a, key == SDLK_a ? "全機出撃" : key == SDLK_s ? "全機待機" : "先頭2機のみ出撃");
        break;
    default:
        return;
    }
    audio_event(0);
}

void fleet_draw(App *a) {
    char buf[160];
    int n = entries(a), active = fleet_active(a), id = candidate(a), cost = price(a, id);
    bool recruiting = a->cursor == a->p.count;
    const Wing *w = recruiting ? NULL : &a->p.wing[a->cursor];
    int model = recruiting ? id : w->model;
    box(0, 0, 1600, 900, 0x031022a6);
    box(92, 79, 5, 60, ICE);
    text(116, 70, 43, PAPER, "艦隊編成");
    text(119, 126, 16, ICE, "FLIGHT DECK   /   WING COMMAND");
    snprintf(buf, sizeof buf, "出撃   %03d    /    保有   %03d    /    上限   120", active, a->p.count);
    text(748, 100, 21, DIM, buf);
    box(410, 83, 308, 56, 0x12465aff);
    label_mid(564, 97, 19, ICE, L("B   雇用・編成・整理", "B   Manage squad"));
    snprintf(buf, sizeof buf, "%d CR", a->p.credits);
    text(1500 - measure(29, buf), 92, 29, GOLD, buf);
    box(92, 166, 720, 545, INK);
    box(833, 166, 675, 545, 0x091727d5);
    text(124, 190, 17, DIM, "機番");
    text(210, 190, 17, DIM, "機種");
    text(408, 190, 17, DIM, "僚機 AI");
    text(535, 190, 17, DIM, "パーツ");
    text(697, 190, 17, DIM, "配備");
    a->fleet.first =
        SDL_clamp(a->fleet.first, SDL_max(0, a->cursor - ROWS + 1), SDL_min(a->cursor, SDL_max(0, n - ROWS)));
    for (int i = a->fleet.first; i < SDL_min(n, a->fleet.first + ROWS); i++) {
        float top = 227 + 59 * (i - a->fleet.first);
        bool selected = i == a->cursor;
        box(107, top, 675, 54, selected ? 0x19425eff : 0x14284097);
        if (selected)
            box(107, top, 4, 54, ICE);
        if (i == a->p.count) {
            text(126, top + 12, 22, GOLD, "＋    新しい僚機を雇う");
            continue;
        }
        const Wing *slot = &a->p.wing[i];
        Color color = selected ? PAPER : DIM;
        snprintf(buf, sizeof buf, "%03d", i + 1);
        text(124, top + 13, 20, selected ? ICE : DIM, buf);
        text(210, top + 11, 23, color, models[slot->model]);
        text(408, top + 13, 20, color, chips[slot->chip]);
        text(535, top + 13, 20, color, parts[slot->part]);
        disk(686, top + 27, 4, slot->active ? ICE : 0x627283ff);
        text(698, top + 13, 20, slot->active ? ICE : DIM, slot->active ? "出撃" : "待機");
    }
    if (n > ROWS) {
        box(793, 227, 4, 467, 0x243957ff);
        box(793, 227 + 467.f * a->fleet.first / n, 4, 467.f * ROWS / n, ICE);
    }
    text(868, 186, 31, PAPER, models[model]);
    text(870, 232, 18, ICE, hulls[model]);
    text(1350, 197, 19, recruiting ? GOLD : ICE, recruiting ? "新規雇用" : "機体整備");
    glow(1180, 331, 290, 0x237ada69);
    ship(1180, 329, 263, .95f + .35f * sinf(a->time * .52f), .6f, -.12f, model >= 3 ? model + 2 : model, .35f,
         a->time);
    const char *labels[] = {"僚機 AI", "パーツ", "配備"};
    for (int c = 0; c < 3; c++) {
        int current = recruiting ? 0 : (c == 0 ? w->chip : c == 1 ? w->part : w->active);
        bool focus = a->column == c;
        if (focus)
            current = id;
        float left = 858 + 210 * c;
        if (recruiting && c > 0)
            continue;
        float width = recruiting ? 625 : 205;
        box(left, 457, width, 78, focus ? 0x21506dff : 0x142840ff);
        text(left + 12, 462, 16, DIM, recruiting ? "雇用する機種" : labels[c]);
        const char *value = recruiting ? models[id]
                            : c == 0   ? chips[current]
                            : c == 1   ? parts[current]
                            : current  ? "出撃"
                                       : "待機";
        text(left + (width - measure(22, value)) / 2, 492, 22, focus ? ICE : PAPER, value);
        if (focus && (recruiting || c != 2)) {
            text(left + 10, 492, 20, ICE, "<");
            text(left + width - 23, 492, 20, ICE, ">");
        }
    }
    const char *desc = recruiting       ? "専属機を含む雇用費です。自機の所有状況は変わりません。"
                       : !a->column     ? orders[id]
                       : a->column == 1 ? benefits[id]
                       : id             ? "次の出撃に参加します。"
                                        : "次の出撃には参加しません。";
    text(864, 552, 19, PAPER, desc);
    box(860, 598, 620, 1, 0x385774ff);
    if (cost)
        snprintf(buf, sizeof buf, "%s   %d CR", recruiting ? "雇用費" : "装備費", cost);
    else
        snprintf(buf, sizeof buf, "%s", a->column == 2 ? "配備変更" : "所有済み");
    text(865, 628, 25, cost > a->p.credits ? 0xff846dff : GOLD, buf);
    text(1200, 629, 21, ICE, recruiting ? "ENTER   雇用する" : cost ? "ENTER   購入・装着" : "ENTER   決定");
    text(98, 733, 21, a->p.carrier ? ICE : DIM,
         a->p.carrier ? "O   母船 AEGIS   支援中" : "O   母船 AEGIS   待機中");
    bool conflict = (a->p.deal == 1 && active > 2) || (a->p.deal == 4 && (active || a->p.carrier));
    text(485, 733, 20, conflict ? GOLD : DIM,
         conflict ? (a->p.deal == 1 ? "少数編成の条件未達    D で2機に編成"
                                    : "単独契約の条件未達    S で全機待機・O で母船解除")
                  : "A   全機出撃        S   全機待機        D   先頭2機出撃");
    text(98, 800, 19, PAPER,
         "上下   機体選択       PgUp / PgDn   ページ       N   新規雇用       Tab   項目切替       左右   "
         "候補       Space   出撃 / 待機       Esc   戻る");
    if (a->fleet.batch)
        batch_draw(a);
}

void fleet_start(App *a) {
    Game *g = &a->g;
    // Rust's standalone campaign provides two trailing escorts; replacing
    // them here preserves all mission, boss and relay indices.
    while (g->unit_count > 0 && g->units[g->unit_count - 1].kind == 2)
        g->unit_count--;
    a->deployed = 0;
    for (int i = 0; i < a->p.count && g->unit_count < (int)SDL_arraysize(g->units); i++) {
        const Wing *w = &a->p.wing[i];
        if (!w->active)
            continue;
        int j = g->unit_count++, rank = a->deployed++, row = rank / 2;
        Vec pos = {g->pos.x + (rank % 2 ? 1 : -1) * (42 + (row % 8) * 24),
                   g->pos.y + 9 + sinf(row * 2.4f) * 55, g->pos.z + 19 - (row / 8) * 34};
        g->units[j] = (Unit){.kind = 2, .hp = 100, .pos = pos, .vel = g->vel, .victim = -1};
        g->chip[j] = w->chip;
        g->part[j] = w->part;
        g->frame[j] = w->model;
    }
    for (int i = 0; i < g->unit_count; i++)
        a->attitude[i] = (struct Attitude){.yaw = g->units[i].kind <= 1 ? 3.14159265f : 0, .power = .4f};
}

// Local berth frame: the centreline points out of the launch aperture.
// Resolve all offsets once at mooring. Ordinary flight always belongs to
// the simulation, including the first frame after the catapult releases.
static Vec holding_point(Vec origin, Vec right, Vec up, Vec forward, float x, float y, float z) {
    return (Vec){origin.x + x * right.x + y * up.x + z * forward.x,
                 origin.y + x * right.y + y * up.y + z * forward.y,
                 origin.z + x * right.z + y * up.z + z * forward.z};
}

void fleet_hold(App *a) {
    if (!a->market.moored)
        return;
    Vec port = berth_center(a);
    float yaw = atan2f(-port.x, -port.z), pitch = atan2f(-port.y, hypotf(port.x, port.z));
    float c = cosf(yaw), s = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    Vec right = {c, 0, -s}, up = {-s * sp, cp, -c * sp}, forward = {s * cp, sp, c * cp};
    if (a->p.carrier)
        a->market.carrier = holding_point(port, right, up, forward, -210, 15, 130);

    // Five staggered rings hold 16 + 20 + 24 + 28 + 32 escorts. Alternate
    // port/starboard in the same order as Rust's wing ranks, then above
    // and below the horizon. Even the first two wingmen flank the exit.
    int tier = 0, capacity = 16, slot = 0;
    for (int i = 0; i < a->g.unit_count; i++) {
        Unit *u = &a->g.units[i];
        if (u->kind != 2 || u->hp <= 0)
            continue;
        float angle = (slot / 4 + .5f) * 6.2831853f / capacity;
        float radius = 178 + 61 * tier;
        float x = (slot & 1 ? 1 : -1) * radius * cosf(angle);
        float y = (slot & 2 ? -1 : 1) * radius * sinf(angle);
        float z = 540 - 35 * tier + 10 * sinf(angle * 4);
        u->pos = holding_point(port, right, up, forward, x, y, z);
        u->vel = (Vec){0};
        u->flash = 0;
        a->attitude[i] = (struct Attitude){.yaw = yaw, .pitch = pitch, .power = .12f};
        if (++slot == capacity) {
            slot = 0;
            tier++;
            capacity += 4;
        }
    }
}

void fleet_tick(App *a, Input input, float dt) {
    (void)input;
    const Game *g = &a->g;
    if (dt <= 0)
        return;
    float turn = 1 - expf(-dt * 5), heavy = 1 - expf(-dt * 1.4f);
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->hp <= 0 || u->kind == 3)
            continue;
        bool capital = u->kind == 4 || ((a->mode == 1 || a->mode == 2) && a->battle.boss == i);
        struct Attitude *r = &a->attitude[i];
        float flat = hypotf(u->vel.x, u->vel.z), speed = hypotf(flat, u->vel.y);
        float delta = flat > 1 ? remainderf(atan2f(u->vel.x, u->vel.z) - r->yaw, 6.2831853f) : 0;
        float response = capital ? heavy : turn;
        r->yaw = remainderf(r->yaw + delta * response, 6.2831853f);
        if (speed > 1)
            r->pitch += (atan2f(u->vel.y, flat) - r->pitch) * response;
        float limit = capital ? .11f : .69f;
        r->bank += (SDL_clamp(-delta, -limit, limit) - r->bank) * response;
        r->power += (SDL_clamp(speed / (capital ? 42 : 155), .12f, 1.f) - r->power) * turn;
    }
}
void fleet_hud(App *a) { (void)a; }

// A full roster recruited without any upgrades must still give three distinct proposals.
static int doctrine_test(void) {
    App a = {.preview = true, .page = HUB, .op = 2};
    load_profile(&a);
    a.p.count = MAX_WINGS;
    a.p.credits = 233753;
    for (int i = 0; i < MAX_WINGS; ++i)
        a.p.wing[i] = (Wing){.active = 1, .chips = 1, .parts = 1};
    const int counts[][5] = {{15, 30, 38, 22, 15}, {14, 57, 28, 14, 7}, {12, 12, 45, 32, 19}};
    const int totals[] = {24120, 23160, 25820};
    Plan plan;
    fleet_key(&a, SDLK_b);
    fleet_key(&a, SDLK_TAB);
    for (int k = 0; k < 3; ++k) {
        plan_fleet(&a, &plan);
        if (plan.total != totals[k])
            return 1;
        for (int role = 0; role < 5; ++role)
            if (plan.counts[role] != counts[k][role])
                return 1;
        fleet_key(&a, SDLK_RIGHT);
    }
    fleet_tap(&a, 1090, 725);
    fleet_tap(&a, 1090, 725);
    fleet_key(&a, SDLK_RETURN);
    if (!a.fleet.confirm || a.p.credits != 233753 || a.p.wing[0].chips != 1)
        return 1;
    fleet_key(&a, SDLK_ESCAPE);
    fleet_key(&a, SDLK_f);
    plan_fleet(&a, &plan);
    if (plan.total || plan.counts[0] != MAX_WINGS)
        return 1;
    fleet_key(&a, SDLK_f);
    a.p.credits = 24119;
    fleet_key(&a, SDLK_RETURN);
    if (a.fleet.confirm || !a.fleet.batch || a.p.credits != 24119)
        return 1;
    a.p.credits = 233753;
    fleet_key(&a, SDLK_RETURN);
    fleet_key(&a, SDLK_y);
    if (a.fleet.batch || a.p.credits != 233753 - totals[0])
        return 1;
    start_game(&a.g, 0, 0);
    fleet_start(&a);
    if (a.deployed != MAX_WINGS)
        return 1;
    int deployed[5] = {0};
    for (int i = 0; i < MAX_WINGS; ++i) {
        int role = a.g.chip[a.g.unit_count - MAX_WINGS + i];
        if (role != a.p.wing[i].chip || !(a.p.wing[i].chips & (1 << role)))
            return 1;
        deployed[role]++;
    }
    for (int i = 0; i < 5; ++i)
        if (deployed[i] != counts[0][i])
            return 1;
    fleet_key(&a, SDLK_b);
    fleet_key(&a, SDLK_TAB);
    plan_fleet(&a, &plan);
    if (plan.total || plan.unlocks)
        return 1;
    // Only the first ship can pursue. Move it off guard instead of billing
    // for pursuit on the second ship, even though it is a better guard.
    a.p.count = a.fleet.quantity = 2;
    a.p.wing[0] = (Wing){.active=1, .chips=7, .parts=15, .model=2};
    a.p.wing[1] = (Wing){.active=1, .chips=5, .parts=1, .model=1};
    plan_fleet(&a, &plan);
    return plan.total || plan.wing[0].chip != 1 || plan.wing[1].chip != 2;
}

static int batch_test(void) {
    App a = {.preview = true, .op = 2, .page = HUB};
    load_profile(&a);
    fleet_tap(&a, 512, 108);
    fleet_key(&a, SDLK_RETURN);
    if (a.fleet.batch != 1 || a.p.credits || a.p.count != 2)
        return 1;
    a.p.credits = 3575;
    fleet_key(&a, SDLK_END);
    if (a.fleet.quantity != 5)
        return 1;
    fleet_tap(&a, 1050, 732);
    if (a.fleet.batch || a.p.credits || a.p.count != 7)
        return 1;
    for (int i = 0; i < 5; i++) {
        Wing *w = &a.p.wing[i + 2];
        if (w->model != i || !w->active || w->chips != 1 || w->parts != 1)
            return 1;
        w->chips |= 1 << i;
        w->parts |= 1 << 3;
    }
    fleet_key(&a, SDLK_b);
    fleet_tap(&a, 840, 163);
    if (a.fleet.batch != 2)
        return 1;
    fleet_key(&a, SDLK_ESCAPE);
    if (a.fleet.batch || a.p.wing[5].chip)
        return 1;
    fleet_key(&a, SDLK_b);
    fleet_key(&a, SDLK_TAB);
    fleet_key(&a, SDLK_f);
    fleet_key(&a, SDLK_RETURN);
    int coverage = 0;
    for (int i = 0; i < a.p.count; i++) {
        const Wing *w = &a.p.wing[i];
        if (!(w->chips & (1 << w->chip)) || !(w->parts & (1 << w->part)))
            return 1;
        coverage |= 1 << w->chip;
    }
    if (coverage != 31 || a.p.credits || fleet_active(&a) != 7)
        return 1;
    a.p.deal = 1;
    fleet_key(&a, SDLK_b);
    fleet_key(&a, SDLK_TAB);
    fleet_key(&a, SDLK_RETURN);
    if (fleet_active(&a) != 2)
        return 1;
    a.p.deal = 4;
    a.p.carrier = 1;
    fleet_key(&a, SDLK_b);
    fleet_key(&a, SDLK_TAB);
    fleet_key(&a, SDLK_RETURN);
    if (fleet_active(&a) || a.p.carrier)
        return 1;
    a.p.credits = 999999;
    fleet_key(&a, SDLK_b);
    fleet_key(&a, SDLK_END);
    fleet_key(&a, SDLK_RETURN);
    if (a.p.count != MAX_WINGS || fleet_active(&a))
        return 1;
    int saved = a.p.credits;
    fleet_key(&a, SDLK_b);
    fleet_key(&a, SDLK_RETURN);
    return a.p.count != MAX_WINGS || a.p.credits != saved;
}

static float separation(Vec p, Vec q) {
    return hypotf(hypotf(p.x - q.x, p.y - q.y), p.z - q.z);
}

static int holding_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.carrier = 1;
    a.p.count = MAX_WINGS;
    for (int i = 0; i < MAX_WINGS; i++)
        a.p.wing[i] = (Wing){.active = 1, .model = i % 5, .chips = 1, .parts = 1};
    for (int port = 0; port < 3; port++) {
        a.p.port = port;
        prepare_berth(&a);
        Vec center = berth_center(&a);
        float x[MAX_WINGS], y[MAX_WINGS];
        a.g.focal = 730;
        if (a.g.unit_count != MAX_WINGS || separation(a.market.carrier, center) > 260)
            return 1;
        for (int i = 0; i < a.g.unit_count; i++) {
            Unit *u = &a.g.units[i];
            Vec p = u->pos;
            float z;
            if (!project(&a.g, p, &x[i], &y[i], &z))
                return 1;
            float lateral = hypotf(x[i] - 800, y[i] - 450) * z / a.g.focal;
            if (!(z > 380 && z < 560 && lateral >= 175) || market_blocked(p, p) ||
                separation(a.market.carrier, p) < 180 || separation(u->vel, (Vec){0}) > 0)
                return 1;
            for (int j = 0; j < i; j++)
                if (separation(a.g.units[j].pos, p) < 64 || hypotf(x[i] - x[j], y[i] - y[j]) < 90)
                    return 1;
        }
        // Slots on board AEGIS remain reserved. Other scene actors are untouched.
        a.g.units[0].hp = 0;
        a.g.units[1].kind = 1;
        a.g.units[0].pos = a.g.units[1].pos = center;
        fleet_hold(&a);
        if (separation(a.g.units[0].pos, center) || separation(a.g.units[1].pos, center))
            return 1;
        a.market.moored = false;
        a.g.units[2].pos = center;
        fleet_hold(&a);
        if (separation(a.g.units[2].pos, center))
            return 1;
    }
    return 0;
}

int fleet_test(void) {
    if (roster_test() || doctrine_test() || batch_test() || holding_test())
        return 1;
    App a = {.preview = true, .op = 2, .page = HUB};
    load_profile(&a);
    if (a.p.count != 2 || fleet_active(&a) != 2)
        return 1;
    fleet_key(&a, SDLK_n);
    fleet_key(&a, SDLK_LEFT);
    fleet_key(&a, SDLK_RETURN);
    if (a.p.count != 2 || a.p.credits != 0)
        return 1;
    a.p.credits = 80000;
    fleet_key(&a, SDLK_RETURN);
    fleet_key(&a, SDLK_RIGHT);
    fleet_key(&a, SDLK_RETURN);
    fleet_key(&a, SDLK_TAB);
    fleet_key(&a, SDLK_LEFT);
    fleet_key(&a, SDLK_RETURN);
    if (a.p.count != 3 || a.p.credits != 80000 - 1120 - 200 - 180 || a.p.wing[2].parts != 9)
        return 1;
    int saved = a.p.credits;
    fleet_key(&a, SDLK_RETURN);
    if (a.p.credits != saved)
        return 1;
    fleet_key(&a, SDLK_SPACE);
    if (fleet_active(&a) != 2)
        return 1;
    for (int i = 3; i < MAX_WINGS; i++) {
        fleet_key(&a, SDLK_n);
        fleet_key(&a, SDLK_RETURN);
    }
    fleet_key(&a, SDLK_n);
    fleet_key(&a, SDLK_RETURN);
    fleet_key(&a, SDLK_a);
    start_game(&a.g, 0, 0);
    fleet_start(&a);
    if (a.deployed != MAX_WINGS || a.g.unit_count < MAX_WINGS || a.g.unit_count > 256)
        return 1;
    int slot = a.g.unit_count - MAX_WINGS + 2;
    if (a.g.chip[slot] != 1 || a.g.part[slot] != 3 || a.g.frame[slot] != 4)
        return 1;
    for (int i = 0; i < 24; i++)
        step_game(&a.g, (Input){0}, 1.f / 120);
    for (int i = a.g.unit_count - MAX_WINGS; i < a.g.unit_count; i++)
        if (a.g.units[i].kind != 2 || !isfinite(a.g.units[i].pos.x))
            return 1;
    fleet_key(&a, SDLK_s);
    fleet_key(&a, SDLK_o);
    fleet_start(&a);
    if (a.deployed != 0 || !a.p.carrier)
        return 1;
    fleet_key(&a, SDLK_d);
    return fleet_active(&a) != 2;
}
