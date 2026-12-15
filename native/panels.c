#include "ops.h"
#include <math.h>
#include <stdio.h>

// Native monitor coordinates, before the instrument panel's world transform.
#define L(en, ja) (english ? (en) : (ja))
#define AQUA 0x73fff0ff
#define PALE 0xf1faffff
#define AMBER 0xffc773ff
#define COOL 0x9bc5eaff
#define ALERT 0xff806fff
#define OFF 0x264055ff
#define INK 0x03101cff

static void right(float x, float y, int n, Color c, const char *s) { text(x - measure(n, s), y, n, c, s); }
static void middle(float x, float y, int n, Color c, const char *s) {
    text(x - measure(n, s) * .5f, y, n, c, s);
}
static void frame(const char *name, const char *tag, Color c) {
    box(0, 0, 599, 329, INK);
    box(9, 8, 581, 54, 0x122b40ff);
    box(9, 8, 6, 54, c);
    text(30, 14, 31, PALE, name);
    right(569, 18, 26, c, tag);
    box(18, 313, 562, 3, OFF);
    box(18, 313, 75, 3, c);
}
static void strip(float x, float y, float width, float level, Color color) {
    for (int i = 0; i < 16; i++) {
        float w = width / 16;
        box(x + i * w, y, w - 3, 13, level > i / 16.f ? color : OFF);
    }
}
static void row(int y, const char *k, const char *v, Color color) {
    text(29, y, 26, COOL, k);
    right(568, y - 2, 29, color, v);
}
static const char *port(int id) {
    static const char *const ports[][2] = {
        {"メリディアン", "Meridian"}, {"リング", "Ring"}, {"アンブラ", "Umbra"}};
    return ports[id][english];
}

static void power(const App *a) {
    const Game *g = &a->g;
    bool dock = a->walk.docked && a->page != FLIGHT;
    int en = dock ? 100 : (int)g->energy;
    Color tint = en < 25 ? ALERT : AQUA;
    char b[40];
    frame(L("REACTOR", "動力炉"),
          dock      ? L("STANDBY", "待機中")
          : g->cold ? L("COLD", "潜航中")
                    : L("ONLINE", "稼働中"),
          tint);
    for (int i = 0; i <= 30; i++) {
        float theta = 2.32f + i * .1595f, x = cosf(theta), y = sinf(theta);
        float r = i % 5 ? 96 : 86;
        line(145 + r * x, 190 + r * y, 145 + 111 * x, 190 + 111 * y, i % 5 ? 5 : 8,
             en >= i * 100 / 30 ? tint : OFF);
    }
    snprintf(b, sizeof b, "%d", en);
    middle(145, 140, 67, PALE, b);
    middle(145, 223, 27, tint, "EN");
    bool stopped = !dock && (a->eclipse_charge > 0 || a->eclipse_lock > 0);
    text(286, 79, 25, COOL, stopped ? L("Offline", "発電停止") : L("Rated output", "定格出力"));
    snprintf(b, sizeof b, "%d EN/s", stopped ? 0 : 5 + 2 * (dock ? installed_reactor(&a->p) : g->reactor));
    text(286, 110, 43, PALE, b);
    text(286, 179, 25, COOL, L("Heat", "熱量"));
    snprintf(b, sizeof b, "%d%%", dock ? 0 : (int)g->heat);
    right(564, 177, 27, PALE, b);
    strip(286, 221, 282, dock ? 0 : g->heat * .01f, !dock && g->heat > 80 ? ALERT : AMBER);
    static const char *const modes[][2] = {
        {"均等", "Balanced"}, {"推進", "Thrust"}, {"冷却", "Cooling"}, {"防壁", "Shields"}};
    text(286, 253, 27, tint, dock ? L("Full charge", "充電完了") : modes[g->priority][english]);
}
static void navigation(const App *a) {
    const Game *g = &a->g;
    bool dock = a->walk.docked;
    char b[48];
    const char *state = dock                  ? L("DOCKED", "停泊中")
                        : g->hyper > 0         ? L("FTL   H  Exit", "超光速   H  解除")
                        : a->nav || g->assist ? L("AUTO", "自動")
                                              : L("MANUAL", "手動");
    frame(L("NAVIGATION", "航法"), state, COOL);
    float speed = dock ? 0 : hypotf(hypotf(g->vel.x, g->vel.z), g->vel.y);
    snprintf(b, sizeof b, "%.0f m/s", speed);
    text(26, 78, 53, PALE, b);
    right(565, 95, 32, AQUA, port(a->page == FLIGHT ? a->mission : a->p.port));
    // Heading tape. Do not show the previous flight's heading while docked.
    float deg = dock ? 0 : fmodf(g->yaw * 57.29578f, 360.f) + 360;
    for (int i = -10; i <= 10; i++) {
        int d = ((int)floorf(deg / 5) + i) * 5;
        float x = 300 + 5 * (d - deg);
        box(x, 165, 3, d % 30 ? 12 : 21, COOL);
        if (!dock && d % 30 == 0 && x > 53 && x < 547) {
            snprintf(b, sizeof b, "%03d", d % 360);
            middle(x, 187, 24, COOL, b);
        }
    }
    tri(288, 144, 312, 144, 300, 162, AMBER);
    if (dock)
        middle(300, 187, 25, AMBER, L("STANDBY", "待機中"));
    else {
        snprintf(b, sizeof b, "%03d°", (int)roundf(deg) % 360);
        middle(300, 220, 25, AMBER, b);
    }
    if (a->cruising && !dock && (a->voyage.route || a->market.approach)) {
        int zone = a->market.approach ? a->mission : a->voyage.route - 1;
        snprintf(b, sizeof b, "%s   %.2f km", port(zone), voyage_range(a, zone) * .001f);
        row(260, a->voyage.holding ? L("Holding", "停船中") :
                 a->market.approach ? L("Docking", "着艦誘導") : L("Destination", "目的港"), b, AQUA);
        return;
    }
    const char *drive[][2] = {{"標準", "Standard"}, {"省電力", "Eco"}, {"高出力", "Surge"}};
    if (!dock && g->hyper > 0)
        snprintf(b, sizeof b, "%s  /  %s", drive[g->drive][english], L("Active", "航行中"));
    else if (!dock && g->drive_cd > 0)
        snprintf(b, sizeof b, L("Cooling  %.1f s", "冷却中  %.1f 秒"), g->drive_cd);
    else
        snprintf(b, sizeof b, "%s  /  %d EN", drive[a->p.drive][english], ftl_cost(a->p.drive));
    row(260, L("Hyperdrive", "超光速航行"), b, AQUA);
}
static void trade(const App *a) {
    const Profile *p = &a->p;
    frame(L("EXCHANGE", "交易所"), port(p->port), AMBER);
    char b[64];
    snprintf(b, sizeof b, "%d CR", p->credits);
    text(25, 74, 54, AMBER, b);
    int count = a->walk.docked ? p->freight : a->market.cargo;
    int capacity = 2 + grade(a) + (p->carrier ? 2 : 0);
    snprintf(b, sizeof b, "%d / %d", count, capacity);
    row(153, L("Freight", "積荷"), b, PALE);
    strip(29, 196, 543, (float)count / capacity, AMBER);
    if (count)
        row(249, L("Destination", "納品先"), port(p->destination), AQUA);
    else {
        snprintf(b, sizeof b, "%d", p->trips);
        row(249, L("Deliveries", "納品回数"), b, AQUA);
    }
}
static void guild(const App *a) {
    const Profile *p = &a->p;
    frame(L("GUILD", "傭兵組合"), L("LICENSE", "免許"), AMBER);
    int rank = grade(a);
    char b[40], letter[] = {"FEDCBAS"[rank], 0};
    box(28, 85, 105, 104, 0x183248ff);
    middle(80, 87, 77, AMBER, letter);
    snprintf(b, sizeof b, "%d REP", p->rep);
    text(158, 91, 42, PALE, b);
    static const int limits[] = {0, 100, 260, 520, 950, 1550, 2400};
    float fill = rank == 6 ? 1 : (float)(p->rep - limits[rank]) / (limits[rank + 1] - limits[rank]);
    strip(160, 161, 414, fill, AMBER);
    snprintf(b, sizeof b, "%d", p->missions);
    row(207, L("Missions won", "任務達成"), b, PALE);
    snprintf(b, sizeof b, "%d", p->claims);
    row(259, L("Bounties", "賞金受取"), b, AQUA);
}
static void fleet(const App *a) {
    const Profile *p = &a->p;
    static const char *const hulls[] = {"KITE", "SWIFT", "ATLAS", "MIRAGE", "HELIOS"};
    frame(L("FLEET", "艦隊編成"), hulls[p->model], AQUA);
    int n = fleet_active(a);
    char b[40];
    snprintf(b, sizeof b, "%d / %d", n, p->count);
    text(27, 77, 48, PALE, b);
    right(568, 95, 26, AQUA, L("Deployed", "出撃配備"));
    strip(29, 154, 543, p->count ? (float)n / p->count : 0, AQUA);
    snprintf(b, sizeof b, "%d", p->count - n);
    row(195, L("Reserve", "待機機数"), b, PALE);
    row(254, L("Carrier", "支援母船"), p->carrier ? "AEGIS" : L("Standby", "待機"), p->carrier ? AQUA : COOL);
}
static void crew(const App *a) {
    const Profile *p = &a->p;
    static const char *const posts[][2] = {
        {"航法士", "Navigator"}, {"整備士", "Mechanic"}, {"通信士", "Operator"}};
    static const char *const names[][2] = {{"イロ", "Iro"}, {"ノア", "Noa"}, {"エナ", "Ena"}};
    static const char *const sites[][2] = {
        {"土地未取得", "No plot"}, {"土地", "Plot"}, {"一戸建て", "House"}, {"工房", "Workshop"}};
    frame(L("CREW", "乗員名簿"), sites[p->estate][english], AQUA);
    for (int i = 0; i < 3; i++) {
        bool hired = (p->staff & (1 << i)) != 0;
        int y = 91 + i * 76;
        box(27, y + 1, 10, 40, hired ? AQUA : OFF);
        text(55, y, 31, hired ? PALE : COOL, posts[i][english]);
        right(564, y, 31, hired ? AQUA : AMBER, hired ? names[i][english] : L("Vacant", "募集中"));
    }
}
void display_panel(const App *a, int id) {
    if (a->page == FLIGHT && a->walk.docked && id >= 2 && id <= 5) {
        const Game *g = &a->g;
        const char *names[] = {L("Recharge", "電力補給"), L("Guild", "ギルド"), L("Repairs", "船体修理"),
                               L("Armor", "追加装甲")};
        frame(names[id - 2], port(a->mission), AQUA);
        char buf[64];
        if (id == 3) {
            snprintf(buf, sizeof buf, "%d", g->kills);
            row(98, L("Kills", "撃破"), buf, AQUA);
            snprintf(buf, sizeof buf, "%d", g->rescued);
            row(170, L("Rescued", "救助"), buf, PALE);
        } else {
            float v = id == 2 ? g->energy : id == 4 ? g->hp : g->armor;
            float limit = id == 5 ? 20 : 100;
            snprintf(buf, sizeof buf, "%.0f / %.0f", v, limit);
            row(87, L("Current", "現在値"), buf, PALE);
            strip(29, 146, 540, v / limit, AQUA);
            snprintf(buf, sizeof buf, "%d CR", service_price(a, id == 2 ? 3 : id == 4 ? 2 : 6));
            row(180, L("Cost", "費用"), buf, AMBER);
        }
        snprintf(buf, sizeof buf, "%d CR", a->p.credits);
        row(247, L("Balance", "所持金"), buf, AQUA);
        return;
    }
    switch (id) {
    case 0:
        power(a);
        break;
    case 1:
        navigation(a);
        break;
    case 2:
        trade(a);
        break;
    case 3:
        guild(a);
        break;
    case 4:
        fleet(a);
        break;
    case 5:
        crew(a);
        break;
    }
}
