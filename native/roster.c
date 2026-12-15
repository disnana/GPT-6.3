#include "roster.h"
#include "ops.h"
#include <stdio.h>
#include <string.h>

#define L(j, e) (english ? (e) : (j))
#define DIM 0xa7bed4ff
#define ICE 0x7debf9ff
#define GOLD 0xffbf69ff
#define RED 0xff9585ff
#define PAPER 0xf1f7ffff
#define PANEL 0x122941ff

static const char *const filters[][2] = {
    {"待機機", "Reserves"}, {"全機", "All ships"}, {"出撃機", "Active ships"}, {"KITE", "KITE"},
    {"SWIFT", "SWIFT"},     {"ATLAS", "ATLAS"},    {"MIRAGE", "MIRAGE"},       {"HELIOS", "HELIOS"},
    {"随伴", "Wing"},       {"追撃", "Pursuit"},   {"護衛", "Guard"},          {"修理", "Repair"},
    {"回収", "Recovery"}};
static const char *const sorts[][2] = {
    {"機種順", "Model"}, {"役割順", "Role"}, {"出撃機優先", "Active first"}};

typedef struct {
    int ids[120], count, active, chips, parts;
    bool drop[120];
} Selection;

static bool matches(const Wing *w, int filter) {
    if (filter < 3)
        return filter == 1 || w->active == (filter == 2);
    return filter < 8 ? w->model == filter - 3 : w->chip == filter - 8;
}

static int extras(int mask, int slots) {
    int n = 0;
    for (int i = 1; i < slots; ++i)
        n += (mask >> i) & 1;
    return n;
}

static int rank_of(const Wing *w, int mode) {
    switch (mode) {
    case 0:
        return w->model;
    case 1:
        return w->chip;
    case 2:
        return !w->active;
    // Each wing can unlock four additional chips and three additional parts.
    default:
        return 8 * w->active + extras(w->chips, 5) + extras(w->parts, 4);
    }
}

// Stable index order preserves the original slot number throughout the preview.
static Selection select_wings(const App *a, bool sorting) {
    const Profile *p = &a->p;
    const fleetState *f = &a->fleet;
    Selection s = {0};
    int rank[120];
    for (int i = 0; i < p->count; ++i) {
        if (!sorting && !matches(&p->wing[i], f->filter))
            continue;
        rank[i] = rank_of(&p->wing[i], sorting ? f->sort : -1);
        int j = s.count++;
        while (j > 0 && rank[s.ids[j - 1]] > rank[i]) {
            s.ids[j] = s.ids[j - 1];
            --j;
        }
        s.ids[j] = i;
    }
    if (!sorting)
        for (int i = 0; i < f->amount && i < s.count; ++i) {
            const Wing *w = &p->wing[s.ids[i]];
            s.drop[s.ids[i]] = true;
            s.active += w->active;
            s.chips += extras(w->chips, 5);
            s.parts += extras(w->parts, 4);
        }
    return s;
}

void roster_open(App *a) {
    a->fleet = (fleetState){.first = a->fleet.first, .batch = 3};
    a->notice_until = 0;
    audio_event(SOUND_PANEL);
}

static void apply(App *a, bool sorting) {
    Profile *p = &a->p;
    Selection s = select_wings(a, sorting);
    if (!sorting && (!a->fleet.confirm || a->fleet.amount <= 0 || a->fleet.amount > s.count))
        return;
    Wing kept[120] = {0};
    int count = 0;
    for (int i = 0; i < p->count; ++i) {
        if (s.drop[i])
            continue;
        kept[count++] = p->wing[sorting ? s.ids[i] : i];
    }
    memcpy(p->wing, kept, sizeof kept);
    p->count = count;
    a->cursor = a->column = a->option = 0;
    a->fleet = (fleetState){0};
    save_profile(a);
    notify(a, sorting ? L("僚機を並べ替えました", "Roster sorted")
                      : L("選択した僚機を解雇しました", "Selected wingmates dismissed"));
    audio_event(1);
}

void roster_key(App *a, SDL_Keycode key) {
    fleetState *f = &a->fleet;
    if (f->batch != 3)
        return;
    if (key == SDLK_ESCAPE || key == SDLK_b) {
        if (!f->confirm)
            f->batch = 0;
        f->confirm = false;
        f->amount = 0;
        audio_event(0);
        return;
    }
    if (f->confirm) {
        if (key == SDLK_y)
            apply(a, false);
        return;
    }
    int n = SDL_arraysize(filters);
    switch (key) {
    case SDLK_s:
        f->sort = (f->sort + 1) % SDL_arraysize(sorts);
        break;
    case SDLK_SPACE:
        if (a->p.count > 1)
            apply(a, true);
        return;
    case SDLK_LEFT:
    case SDLK_RIGHT:
        f->filter = (f->filter + (key == SDLK_LEFT ? n - 1 : 1)) % n;
        f->amount = 0;
        break;
    case SDLK_UP:
        ++f->amount;
        break;
    case SDLK_DOWN:
        --f->amount;
        break;
    case SDLK_PAGEUP:
        f->amount += 10;
        break;
    case SDLK_PAGEDOWN:
        f->amount -= 10;
        break;
    case SDLK_HOME:
        f->amount = 0;
        break;
    case SDLK_END:
        f->amount = a->p.count;
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        f->confirm = f->amount > 0 && f->amount <= select_wings(a, false).count;
        break;
    default:
        return;
    }
    int count = select_wings(a, false).count;
    f->amount = SDL_clamp(f->amount, 0, count);
    audio_event(0);
}

// Drawing and tapping share rectangles. The final action never overlaps Review.
typedef struct {
    int x, y, width;
    SDL_Keycode key;
} Button;
static const Button buttons[] = {
    {522, 214, 282, SDLK_s},      {815, 214, 475, SDLK_SPACE},   {310, 303, 60, SDLK_LEFT},
    {633, 303, 60, SDLK_RIGHT},   {710, 303, 68, SDLK_PAGEDOWN}, {783, 303, 60, SDLK_DOWN},
    {1000, 303, 60, SDLK_UP},     {1065, 303, 68, SDLK_PAGEUP},  {1140, 303, 150, SDLK_END},
    {310, 704, 240, SDLK_ESCAPE}, {918, 704, 372, SDLK_RETURN},  {566, 704, 336, SDLK_y}};
static bool visible(const fleetState *f, SDL_Keycode key) {
    return key == SDLK_ESCAPE || (f->confirm ? key == SDLK_y : key != SDLK_y);
}

void roster_tap(App *a, float x, float y) {
    for (size_t i = 0; i < SDL_arraysize(buttons); ++i) {
        Button b = buttons[i];
        if (visible(&a->fleet, b.key) && x >= b.x && x < b.x + b.width && y >= b.y && y < b.y + 54) {
            roster_key(a, b.key);
            return;
        }
    }
}

static void mid(float x, float y, int size, Color color, const char *s) {
    text(x - measure(size, s) * .5f, y, size, color, s);
}

void roster_draw(App *a) {
    const fleetState *f = &a->fleet;
    const Profile *p = &a->p;
    Selection s = select_wings(a, false);
    char buf[180], order[80];
    snprintf(order, sizeof order, "S    %s", sorts[f->sort][english]);
    const char *labels[] = {order,
                            L("SPACE    並べ替えのみ実行", "SPACE    Sort only"),
                            "<",
                            ">",
                            "-10",
                            "-1",
                            "+1",
                            "+10",
                            L("END   全機", "END   All"),
                            L("ESC    戻る", "ESC    Back"),
                            L("ENTER    解雇内容を確認", "ENTER    Review dismissal"),
                            L("Y    解雇を確定", "Y    Dismiss permanently")};
    _Static_assert(SDL_arraysize(labels) == SDL_arraysize(buttons), "button labels");
    if (f->confirm) {
        box(310, 214, 980, 54, 0x492735ff);
        mid(800, 224, 23, RED,
            L("選択した僚機を解雇しますか？   この操作は取り消せません。",
              "Dismiss the selected wingmates? This cannot be undone."));
    } else {
        text(310, 228, 19, DIM, L("全機の並べ替え", "Sort entire roster"));
    }
    box(310, 285, 980, 1, 0x30536bff);
    mid(502, 315, 21, PAPER, filters[f->filter][english]);
    snprintf(buf, sizeof buf, "%d / %d", f->amount, s.count);
    mid(921, 315, 21, f->amount ? RED : PAPER, buf);
    for (size_t i = 0; i < SDL_arraysize(buttons); ++i) {
        Button b = buttons[i];
        if (!visible(f, b.key))
            continue;
        bool off = (b.key == SDLK_RETURN && !f->amount) || (b.key == SDLK_SPACE && p->count < 2);
        bool danger = b.key == SDLK_y || (b.key == SDLK_RETURN && !off);
        box(b.x, b.y, b.width, 54, danger ? 0x612839ff : PANEL);
        mid(b.x + b.width / 2, b.y + 13, 19, danger ? RED : off ? DIM : ICE, labels[i]);
    }
    text(310, 371, 17, DIM,
         L("機番順   /   赤は解雇対象     金線は追加装備あり     青線は出撃機",
           "Ship ID   /   Red dismisses     Gold marks upgrades     Blue marks "
           "active ships"));
    if (!s.count)
        mid(800, 475, 22, DIM, L("該当する僚機がいません", "No matching wingmates"));
    int slot = 0;
    for (int i = 0; i < p->count; ++i) {
        const Wing *w = &p->wing[i];
        if (!matches(w, f->filter))
            continue;
        float x = 310 + 49 * (slot % 20), y = 407 + 31 * (slot / 20);
        box(x, y, 45, 28, s.drop[i] ? 0x612839ff : PANEL);
        if (w->active)
            box(x, y, 2, 28, ICE);
        if (w->chips > 1 || w->parts > 1)
            box(x + 7, y + 26, 31, 2, GOLD);
        snprintf(buf, sizeof buf, "%03d", i + 1);
        mid(x + 23, y + 2, 16, s.drop[i] ? RED : DIM, buf);
        ++slot;
    }
    snprintf(buf, sizeof buf,
             L("解雇   %d 機（出撃中 %d）       残り   %d 機       返金なし",
               "Dismiss   %d   (%d active)       Remaining   %d       No refund"),
             f->amount, s.active, p->count - f->amount);
    text(310, 604, 21, f->amount ? RED : PAPER, buf);
    snprintf(buf, sizeof buf,
             L("失う追加装備     AI チップ %d 個   /   パーツ %d 個",
               "Upgrades lost     %d AI chips   /   %d parts"),
             s.chips, s.parts);
    text(310, 640, 19, s.chips || s.parts ? GOLD : DIM, buf);
    text(310, 671, 16, DIM,
         L("待機機を優先し、追加装備が少ない順に選びます。変更後は機番を振り直し"
           "ます。",
           "Reserves first, then fewest upgrades. Ship IDs are renumbered after "
           "changes."));
    text(310, 778, 16, DIM,
         f->confirm ? L("ESC    解雇を中止し、選択を解除", "ESC    Cancel and clear selection")
                    : L("TAB   切替     左右   絞り込み     上下   解雇数     "
                        "PgUp / PgDn   10機単位     HOME   解除",
                        "Tab   Mode     Left / Right   Filter     Up / Down   "
                        "Dismiss count     PgUp / PgDn   10     Home   Clear"));
}

int roster_test(void) {
    App a = {.preview = true, .op = 2, .page = HUB};
    load_profile(&a);
    a.p.count = 4;
    a.p.credits = 3700;
    a.p.carrier = 1;
    a.p.wing[0] = (Wing){3, 2, 1, 0, 5, 3};
    a.p.wing[1] = (Wing){1, 0, 0, 1, 1, 1};
    a.p.wing[2] = (Wing){1, 0, 0, 0, 1, 1};
    a.p.wing[3] = (Wing){0, 1, 2, 1, 15, 7};
    Profile before = a.p;
    roster_open(&a);
    roster_key(&a, SDLK_RETURN);
    if (a.fleet.confirm || a.fleet.amount)
        return 1;
    roster_key(&a, SDLK_UP);
    Selection s = select_wings(&a, false);
    if (s.count != 2 || !s.drop[2] || s.chips || s.parts || s.active)
        return 1;
    roster_key(&a, SDLK_END);
    roster_tap(&a, 1060, 725);
    roster_tap(&a, 1060, 725);
    roster_key(&a, SDLK_RETURN);
    roster_key(&a, SDLK_SPACE);
    roster_key(&a, SDLK_TAB);
    if (!a.fleet.confirm || memcmp(&a.p, &before, sizeof before))
        return 1;
    roster_key(&a, SDLK_ESCAPE);
    if (a.fleet.confirm || a.fleet.amount || a.fleet.batch != 3)
        return 1;
    for (int i = 0; i < 3; ++i) {
        roster_open(&a);
        for (int j = 0; j < i; ++j)
            roster_key(&a, SDLK_s);
        roster_key(&a, SDLK_END);
        roster_tap(&a, 1010, 232);
        static const int order[][4] = {{3, 1, 2, 0}, {1, 2, 3, 0}, {1, 3, 0, 2}};
        if (a.p.count != 4 || a.fleet.batch || a.p.credits != 3700 || !a.p.carrier)
            return 1;
        for (int j = 0; j < 4; ++j)
            if (memcmp(&a.p.wing[j], &before.wing[order[i][j]], sizeof(Wing)))
                return 1;
        a.p = before;
    }
    roster_open(&a);
    a.fleet.filter = 4;
    roster_key(&a, SDLK_END);
    if (a.fleet.amount != 2)
        return 1;
    a.fleet.filter = 9;
    roster_key(&a, SDLK_END);
    s = select_wings(&a, false);
    if (s.count != 1 || !s.drop[3] || s.chips != 3 || s.parts != 2 || s.active != 1)
        return 1;
    roster_key(&a, SDLK_RETURN);
    roster_tap(&a, 705, 725);
    if (a.fleet.batch || a.fleet.confirm || a.p.count != 3 || a.p.credits != 3700 || !a.p.carrier ||
        memcmp(a.p.wing, before.wing, 3 * sizeof(Wing)))
        return 1;
    roster_open(&a);
    roster_key(&a, SDLK_RIGHT);
    roster_key(&a, SDLK_END);
    roster_key(&a, SDLK_RETURN);
    roster_key(&a, SDLK_y);
    return a.p.count || a.fleet.batch || a.fleet.confirm || !a.p.carrier || a.p.credits != 3700;
}
