#include "interior.h"
#include <stdio.h>

#define L(ja, en) (english ? (en) : (ja))
#define INK 0x041325fbu
#define ICE 0xe6f6ffffu
#define DIM 0x98b6c9ffu
#define GOLD 0xffc16bffu

enum { STRIP, SELL, BUY, PATCH, COOLANT, CELL, REFIT, ROWS };
typedef struct {
    int credits, spares, units;
    const char *blocked;
} Quote;

static const char *const upgrades[][2] = {
    {"防壁再生", "Shield recharge"}, {"加速回復", "Boost recovery"}, {"発電効率", "Power regen"}};
static const char *const names[][2] = {
    {"拿捕艦の解体", "Strip hull"}, {"部品を売却", "Sell spare"}, {"部品を購入", "Buy spare"},
    {"補修材", "Hull patch"}, {"冷却剤", "Coolant"}, {"電力セル", "Power cell"}, {"恒久改修", "Permanent refit"}};

// Both UI and settlement consume the same signed changes. Even Umbra's
// highest bid stays below the lowest ask. Supplies cannot be sold back.
static Quote quote(const Profile *p, int port, int row) {
    Quote q = {0};
    if (row == STRIP) {
        q.spares = 3;
        if (!p->prizes)
            q.blocked = L("船体なし", "No hull");
    } else if (row == SELL) {
        q.spares = -1;
        q.credits = 38 + 6 * port;
    } else if (row == BUY) {
        q.spares = 1;
        q.credits = -(300 + 75 * port);
    } else if (row == REFIT) {
        int tier = p->port_tier[port];
        if (tier >= 3)
            q.blocked = L("改修完了", "Max tier");
        else {
            q.spares = -(6 << tier);
            q.credits = -(int[]){12000, 36000, 90000}[tier];
        }
    } else {
        q.spares = -1;
        int slot = row - PATCH;
        q.units = slot == port ? 4 : 2;
        if (p->stock[slot] + q.units > 9)
            q.blocked = L("空き不足", "No room");
    }
    if (!q.blocked) {
        if (p->spares + q.spares > 999)
            q.blocked = L("部品上限", "Parts full");
        else if (p->spares + q.spares < 0)
            q.blocked = L("部品不足", "Need parts");
        else if (p->credits + q.credits < 0)
            q.blocked = L("資金不足", "Need CR");
        else if (p->credits + q.credits > 9999999)
            q.blocked = L("所持金上限", "CR limit");
    }
    return q;
}

void port_parts_key(App *a, SDL_Keycode key) {
    int row = a->port_row;
    if (key == SDLK_UP || key == SDLK_DOWN)
        a->port_row = (row + ROWS + (key == SDLK_UP ? -1 : 1)) % ROWS;
    else if (key >= SDLK_1 && key <= SDLK_7)
        a->port_row = key - SDLK_1;
    else if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) && (unsigned)row < ROWS) {
        Profile *p = &a->p;
        int port = port_id(a);
        Quote q = quote(p, port, row);
        if (q.blocked) {
            audio_event(SOUND_ROCKER);
            return;
        }
        p->credits += q.credits;
        p->spares += q.spares;
        if (row == STRIP)
            p->prizes--;
        if (row >= PATCH && row <= CELL && q.units)
            p->stock[row - PATCH] += q.units;
        if (row == REFIT)
            p->port_tier[port]++;
        port_save(a);
        audio_event(row == REFIT ? SOUND_SEAL : SOUND_COUNTER);
    }
}

static void right_text(int x, int y, int size, Color color, const char *s) {
    text(x - measure(size, s), y, size, color, s);
}

void port_parts_draw(const App *a) {
    const Profile *p = &a->p;
    int port = port_id(a), tier = p->port_tier[port];
    const char *ports[][2] = {{"メリディアン", "Meridian"}, {"リング", "Ring"}, {"アンブラ", "Umbra"}};
    Color accent = (Color[]){0x72f4ffff, 0xffc16bff, 0xcfadffff}[port];
    char s[160];
    box(0, 0, 1600, 900, 0x000713ac);
    box(242, 82, 1116, 736, INK);
    box(242, 82, 1116, 3, accent);
    box(242, 85, 1116, 69, 0x102c44ff);
    text(274, 100, 28, ICE, L("部品市場", "Parts exchange"));
    snprintf(s, sizeof s, " /   %s", ports[port][english]);
    text(515, 105, 21, accent, s);
    snprintf(s, sizeof s, "%d CR", p->credits);
    right_text(1326, 100, 28, GOLD, s);
    snprintf(s, sizeof s, L("拿捕艦   %d      部品   %d / 999", "Hulls   %d      Spares   %d / 999"), p->prizes,
             p->spares);
    text(274, 178, 21, ICE, s);
    snprintf(s, sizeof s, L("特産   %s  × 4", "Local recipe   %s  x4"), names[PATCH + port][english]);
    right_text(1326, 178, 21, accent, s);

    for (int i = 0; i < ROWS; ++i) {
        int y = 235 + i * 64;
        Quote q = quote(p, port, i);
        bool selected = a->port_row == i;
        box(274, y, 1052, 60, selected ? 0x154357ff : 0x0e253aff);
        if (selected)
            box(274, y, 4, 60, accent);
        snprintf(s, sizeof s, "%02d", i + 1);
        text(295, y + 18, 18, selected ? accent : DIM, s);
        text(350, y + 15, 22, ICE, names[i][english]);
        if (i == STRIP)
            snprintf(s, sizeof s, L("船体  -1", "Hull  -1"));
        else if (q.units)
            snprintf(s, sizeof s, L("在庫  %d / 9     +%d", "Stock  %d / 9     +%d"), p->stock[i - PATCH], q.units);
        else if (i == REFIT && tier == 3)
            snprintf(s, sizeof s, "%s   +30%%", upgrades[port][english]);
        else
            snprintf(s, sizeof s, "%+d CR", q.credits);
        text(612, y + 17, 20, q.units == 4 || q.credits > 0 ? accent : ICE, s);
        if (q.spares) {
            snprintf(s, sizeof s, L("部品   %+d", "Spares   %+d"), q.spares);
            right_text(1078, y + 17, 20, q.spares > 0 ? accent : DIM, s);
        }
        box(1110, y + 4, 212, 52, q.blocked ? 0x091a2bff : 0x145161ff);
        const char *button = q.blocked ? q.blocked : q.units ? L("製造", "Fabricate")
                                    : i == REFIT ? L("改修", "Upgrade") : L("取引", "Trade");
        text(1216 - measure(20, button) * .5f, y + 17, 20, q.blocked ? DIM : ICE, button);
    }
    snprintf(s, sizeof s, L("恒久改修    /    %s    +%d%%", "Permanent refit    /    %s    +%d%%"),
             upgrades[port][english], tier * 10);
    text(274, 704, 22, accent, s);
    for (int i = 0; i < 3; ++i)
        box(835 + i * 54, 710, 48, 14, i < tier ? accent : 0x29455bff);
    if (tier < 3) {
        snprintf(s, sizeof s, L("次の段階    +%d%%", "Next tier    +%d%%"), (tier + 1) * 10);
        right_text(1326, 704, 22, GOLD, s);
    }
    text(274, 765, 18, DIM, L("上下 / 1-7   選択       ENTER   実行       ESC   戻る",
                              "Up / Down / 1-7   Select       ENTER   Confirm       ESC   Leave"));
}

int port_parts_test(void) {
    App a = {.preview = true, .page = HOME};
    Profile *p = &a.p;
    p->prizes = 1;
    p->spares = 997;
    port_parts_key(&a, SDLK_RETURN);
    if (p->prizes != 1 || p->spares != 997)
        return 1;
    p->spares--;
    port_parts_key(&a, SDLK_RETURN);
    if (p->prizes || p->spares != 999)
        return 1;
    p->credits = 9999999;
    port_parts_key(&a, SDLK_DOWN);
    port_parts_key(&a, SDLK_RETURN);
    if (p->spares != 999 || p->credits != 9999999)
        return 1;
    for (int i = 0; i < 3; ++i) {
        p->port = i;
        p->credits = 450;
        p->spares = 0;
        port_parts_key(&a, SDLK_3);
        port_parts_key(&a, SDLK_RETURN);
        if (p->credits != 150 - 75 * i || p->spares != 1)
            return 1;
        port_parts_key(&a, SDLK_UP);
        port_parts_key(&a, SDLK_RETURN);
        if (p->credits != 188 - 69 * i || p->spares)
            return 1;
        p->credits = 0;
        p->spares = 43;
        port_parts_key(&a, SDLK_4 + i);
        p->stock[i] = 6;
        port_parts_key(&a, SDLK_RETURN);
        if (p->stock[i] != 6 || p->spares != 43)
            return 1;
        p->stock[i]--;
        port_parts_key(&a, SDLK_RETURN);
        if (p->stock[i] != 9 || p->spares != 42)
            return 1;
        port_parts_key(&a, SDLK_7);
        port_parts_key(&a, SDLK_RETURN);
        if (p->port_tier[i] || p->spares != 42)
            return 1;
        p->credits = 138000;
        for (int j = 0; j < 3; ++j)
            port_parts_key(&a, SDLK_RETURN);
        if (p->port_tier[i] != 3 || p->spares || p->credits)
            return 1;
        p->credits = 90000;
        p->spares = 24;
        port_parts_key(&a, SDLK_RETURN);
        if (p->port_tier[i] != 3 || p->spares != 24 || p->credits != 90000)
            return 1;
    }
    return 0;
}
