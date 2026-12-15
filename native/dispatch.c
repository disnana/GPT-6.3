#include "interior.h"
#include <stdio.h>

#define L(ja, en) (english ? (en) : (ja))
#define AQUA 0x71f4ecff
#define WHITE 0xeaf6ffff
#define DIM 0xa5c2d6ff
#define GOLD 0xffc669ff
#define RED 0xff937fff
#define INK 0x081928ff

enum { CANCEL_PENDING = 2, CREDIT_LIMIT = 9999999 };
static const char *const ports[][2] = {
    {"メリディアン", "Meridian"}, {"リング", "Ring"}, {"アンブラ", "Umbra"}};
static const struct Consignment {
    const char *goods[2];
    int base;
} orders[3][3] = {
    {[1] = {{"造船所の冷却材", "Shipyard coolant"}, 850},
     [2] = {{"観測所の特注レンズ", "Custom telescope optics"}, 1480}},
    {[0] = {{"深海艇の耐圧殻", "Submersible pressure hull"}, 960},
     [2] = {{"通信衛星の交換基板", "Satellite control boards"}, 1250}},
    {[0] = {{"深海探査の地形データ", "Ocean survey charts"}, 1420},
     [1] = {{"結晶炉の試作コア", "Prototype crystal core"}, 1170}}
};

static int bonus(int n) { return n >= 10 ? 50 : n >= 5 ? 25 : n >= 2 ? 10 : 0; }
static int fee(const Profile *p, int from, int to) {
    return orders[from][to].base * (100 + bonus(p->deliveries)) / 100;
}

// One sealed parcel per pilot, independent of trade freight. Completion is the
// only way to raise the rate, so a parcel's quoted fee cannot drift in transit.
static bool transact(Profile *p, int here, int row) {
    if (!p->parcel_from && !p->parcel_to) {
        if ((unsigned)row > 1)
            return false;
        p->parcel_from = here + 1;
        p->parcel_to = (here + 1 + row) % 3 + 1;
        return true;
    }
    if (row != CANCEL_PENDING) {
        if (p->parcel_to != here + 1 || (unsigned)(p->parcel_from - 1) >= 3 || p->parcel_from == p->parcel_to)
            return false;
        int reward = fee(p, p->parcel_from - 1, here);
        if (p->credits > CREDIT_LIMIT - reward)
            return false;
        p->credits += reward;
        if (p->deliveries < 9999)
            p->deliveries++;
    }
    p->parcel_from = p->parcel_to = 0;
    return true;
}

void dispatch_key(App *a, SDL_Keycode key) {
    Profile *p = &a->p;
    bool active = p->parcel_to != 0;
    if (active && key == SDLK_x) {
        if (a->port_row != CANCEL_PENDING) {
            a->port_row = CANCEL_PENDING;
            audio_event(SOUND_ROCKER);
            return;
        }
    } else if (a->port_row == CANCEL_PENDING) {
        a->port_row = 0;
        audio_event(SOUND_ROCKER);
        return;
    } else if (key != SDLK_RETURN && key != SDLK_KP_ENTER) {
        if (active)
            return;
        if (key == SDLK_1 || key == SDLK_2)
            a->port_row = key - SDLK_1;
        else if (key == SDLK_UP || key == SDLK_DOWN || key == SDLK_TAB)
            a->port_row ^= 1;
        else
            return;
        audio_event(SOUND_ROCKER);
        return;
    }
    if (transact(p, port_id(a), a->port_row)) {
        audio_event(a->port_row == CANCEL_PENDING ? SOUND_RETRACT : active ? 3 : SOUND_SEAL);
        a->port_row = 0;
        port_save(a);
    }
}

static void right(int x, int y, int size, Color ink, const char *s) {
    text(x - measure(size, s), y, size, ink, s);
}

static void ticket(const Profile *p, int from, int to, int row, bool selected) {
    int y = 294 + row * 138;
    Color ink = selected ? AQUA : DIM;
    char buf[100];
    box(272, y, 1056, 124, selected ? 0x123d50ff : 0x10283cff);
    box(272, y, 5, 124, ink);
    box(300, y + 35, 54, 54, selected ? AQUA : DIM);
    text(318, y + 43, 28, INK, p->parcel_to ? "S" : row ? "2" : "1");
    snprintf(buf, sizeof buf, "%s   >   %s", ports[from][english], ports[to][english]);
    text(390, y + 19, 29, WHITE, buf);
    text(390, y + 69, 22, ink, orders[from][to].goods[english]);
    for (int i = 0; i < 8; i++)
        box(1030, y + 7 + 14*i, 2, 7, 0x487080ff);
    snprintf(buf, sizeof buf, "%d CR", fee(p, from, to));
    right(1290, y + 19, 30, GOLD, buf);
    right(1290, y + 70, 19, DIM, L("納品報酬", "On delivery"));
}

void dispatch_draw(const App *a) {
    const Profile *p = &a->p;
    int here = port_id(a), n = p->deliveries;
    bool active = p->parcel_to != 0, cancel = a->port_row == CANCEL_PENDING;
    bool arrived = p->parcel_to == here + 1;
    bool full = arrived && p->credits > CREDIT_LIMIT - fee(p, p->parcel_from - 1, here);
    char buf[140];
    box(0, 0, 1600, 900, 0x000914a8);
    box(230, 100, 1140, 700, 0x061524fa);
    box(230, 100, 1140, 4, AQUA);
    text(272, 129, 19, AQUA, "PORT AUTHORITY     /     EXPRESS");
    snprintf(buf, sizeof buf, "%d CR", p->credits);
    right(1328, 122, 27, GOLD, buf);
    text(272, 173, 35, WHITE, L("港運局   /   封印貨物", "Dispatch   /   Sealed freight"));
    right(1328, 181, 26, AQUA, ports[here][english]);
    snprintf(buf, sizeof buf, L("配達完了  %d 件     報酬  +%d%%", "Delivered  %d     Pay  +%d%%"), n, bonus(n));
    text(272, 241, 21, DIM, buf);
    if (n < 10) {
        int next = n < 2 ? 2 : n < 5 ? 5 : 10;
        snprintf(buf, sizeof buf, L("あと %d 件で +%d%%", "%d more for +%d%%"), next - n, bonus(next));
        right(1328, 241, 21, GOLD, buf);
    } else
        right(1328, 241, 21, GOLD, L("最高等級", "Top courier"));
    if (!active) {
        for (int i = 0; i < 2; ++i)
            ticket(p, here, (here + 1 + i) % 3, i, i == a->port_row);
    } else {
        ticket(p, p->parcel_from - 1, p->parcel_to - 1, 0, true);
        box(272, 432, 1056, 124, 0x10283cff);
        text(301, 449, 27, arrived ? AQUA : GOLD,
             arrived ? L("到着済み   /   封印を確認", "Arrived   /   Seal verified")
                     : L("輸送中   /   封印済み", "In transit   /   Sealed"));
        text(301, 498, 21, full ? RED : WHITE,
             full ? L("所持金の上限を超えます。買い物後に再訪してください。", "Wallet full. Spend credits before claiming.")
             : arrived ? L("荷物を渡して報酬を受け取れます。", "Hand over the parcel to collect your fee.")
                       : L("目的港で下船し、展望デッキの港運局へ。", "Disembark at the destination and visit Dispatch on the skywalk."));
    }
    text(272, 591, 21, cancel ? RED : DIM,
         cancel ? L("報酬なしで返却します。もう一度 X で確定。", "Return without pay? Press X again to confirm.")
                : L("専用枠は 1 件。交易品と同時に運べます。", "One parcel slot, separate from trade cargo."));
    bool enabled = !active || cancel || (arrived && !full);
    box(272, 650, 460, 70, 0x142e43ff);
    text(304, 669, 22, active ? RED : WHITE,
         active ? (cancel ? L("X   返却を確定", "X   Confirm return") : L("X   依頼を取り消す", "X   Cancel job"))
                : L("1 / 2    行き先を選択", "1 / 2    Select route"));
    box(764, 650, 564, 70, enabled ? AQUA : 0x152b3cff);
    text(798, 669, 22, enabled ? INK : DIM,
         cancel ? L("ENTER   依頼を続ける", "ENTER   Keep job")
         : !active ? L("ENTER   封印して受注", "ENTER   Accept parcel")
         : arrived ? L("ENTER   納品して精算", "ENTER   Deliver and collect")
                   : L("目的港で納品", "Deliver at destination"));
    text(272, 749, 19, DIM, L("ESC    港に戻る", "ESC    Return to station"));
}

int dispatch_test(void) {
    for (int from = 0; from < 3; from++)
        for (int row = 0; row < 2; row++) {
            Profile p = {.freight = 2, .credits = 300};
            int to = (from + 1 + row) % 3, other = 3 - from - to;
            if (!transact(&p, from, row) || p.parcel_to != to + 1 || transact(&p, from, 0) ||
                transact(&p, other, 1) || !transact(&p, to, 0) || p.deliveries != 1 || p.freight != 2 ||
                p.credits != 300 + orders[from][to].base || !transact(&p, to, row) ||
                !transact(&p, other, CANCEL_PENDING) || p.deliveries != 1 || p.parcel_to || p.parcel_from ||
                p.credits != 300 + orders[from][to].base)
                return 1;
            p.credits = CREDIT_LIMIT;
            p.deliveries = 9999;
            if (!transact(&p, from, row) || transact(&p, to, 0) || !p.parcel_to)
                return 1;
            p.credits = 0;
            if (!transact(&p, to, 0) || p.credits != orders[from][to].base * 3 / 2 || p.deliveries != 9999)
                return 1;
        }
    return bonus(1) != 0 || bonus(2) != 10 || bonus(5) != 25 || bonus(10) != 50;
}
