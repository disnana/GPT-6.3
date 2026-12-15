#include "ops.h"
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
void fleet_key(App *a, SDL_Keycode key) {
    if (a->page == FLIGHT || a->op != 2)
        return;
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

int fleet_test(void) {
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
