#include "interior.h"
#include <math.h>
#include <stdio.h>

#define CYAN 0x6dffffff
#define WHITE 0xeeffffff
#define AMBER 0xffcb66ff
static void label(float x, float y, float size, Color color, const char *s) {
    float left = x - measure(size, s) * .5f;
    text(left + 1, y + 2, size, 0x001221ff, s);
    text(left, y, size, color, s);
}
static void edge(float x, float y, float u, float v) {
    line(x, y, u, v, 7, 0x1bcfff25);
    line(x, y, u, v, 1.6f, 0x7ffaffd9);
}
#define L(j, e) (english ? (e) : (j))
// The wrist and its mission leaf share one projection. The leaf stays outside
// the positive-y touch rectangle so the original power buttons never shift.
static void field(float x, float y, float size, float width, Color color, const char *s) {
    float span = measure(size, s);
    if (span > width)
        size *= width / span;
    text(x + 1, y + 2, size, 0x000d19ff, s);
    text(x, y, size, color, s);
}

static const char *const ports[][2] = {
    {"メリディアン", "Meridian"}, {"リング", "Ring"}, {"アンブラ", "Umbra"}};

bool wrist_navigation(const App *a) {
    return preflight(a) || (a->cruising && a->page == FLIGHT && !a->walk.docked &&
                            !a->market.moored && !a->market.outbound);
}

// The first 50 units of the leaf are reserved for moving the glass. Keep
// drawing and picking on the same rects, including the gaps between buttons.
enum { NAV_HEIGHT = 264 };
static const struct {
    int x, y, width, height;
    SDL_Keycode key;
} nav_buttons[] = {{16, -213, 428, 42, SDLK_F13}, {16, -167, 428, 42, SDLK_F14},
                   {16, -121, 428, 42, SDLK_F15}, {16, -73, 132, 56, SDLK_F16},
                   {312, -73, 132, 56, SDLK_SEMICOLON}, {154, -73, 152, 56, SDLK_h}};

static int departure_port(const App *a) {
    return a->page == HOME ? a->p.port : a->mission;
}

static bool hatch_sealed(const App *a) {
    const Walk *w = &a->walk;
    return !w->opening && !w->equalize && !w->hatch;
}

static bool drive_locked(const App *a) {
    return !preflight(a) && (a->market.approach || a->market.clamp_time > 0);
}

SDL_Keycode wrist_nav_hit(const App *a, float u, float v) {
    if (!wrist_navigation(a))
        return 0;
    for (size_t i = 0; i < SDL_arraysize(nav_buttons); ++i)
        if (u >= nav_buttons[i].x && u < nav_buttons[i].x + nav_buttons[i].width &&
            v >= nav_buttons[i].y && v < nav_buttons[i].y + nav_buttons[i].height) {
            SDL_Keycode key = nav_buttons[i].key;
            if (preflight(a)) {
                if (!a->voyage.route || a->voyage.route == departure_port(a) + 1) {
                    if (key == SDLK_F16)
                        return SDLK_b;
                    if (key == SDLK_h)
                        return 0;
                }
                if (key == SDLK_SEMICOLON && !hatch_sealed(a))
                    return 0;
            }
            return key == SDLK_h && drive_locked(a) ? 0 : key;
        }
    return 0;
}

// The drive key remains live during charge and burn for cancellation and
// braking. Other readiness failures go to ftl_key for its full explanation.
static void drive_button(const App *a, float x, float y, float w, bool hover) {
    const Game *g = &a->g;
    bool locked = drive_locked(a);
    int cost = ftl_cost(a->page == HOME ? a->p.drive : g->drive);
    const char *title = L("超光速", "FTL");
    char detail[40];
    Color ink = CYAN;
    float bar = 1;
    if (preflight(a)) {
        if (a->voyage.fast) {
            title = L("超光速", "FTL");
            snprintf(detail, sizeof detail, "%d EN", cost);
            ink = AMBER;
        } else {
            title = L("通常航行", "Cruise");
            snprintf(detail, sizeof detail, "FTL OFF");
        }
    } else if (locked) {
        title = L("着艦中", "Docking");
        snprintf(detail, sizeof detail, "FTL OFF");
        ink = 0x98abbfff;
    } else if (a->voyage.pending == FTL_RESUME) {
        title = L("再開待機", "Resume");
        snprintf(detail, sizeof detail, "%s", L("取消", "Cancel"));
        ink = AMBER;
    } else if (a->voyage.pending || (a->nav && a->spool > 0 && a->spool < .02f)) {
        title = L("針路調整", "Aligning");
        snprintf(detail, sizeof detail, "%s", L("解除", "Cancel"));
        ink = AMBER;
    } else if (g->hyper > 0) {
        title = L("航行中", "In FTL");
        snprintf(detail, sizeof detail, "%s", L("解除", "Exit FTL"));
        ink = AMBER;
    } else if (a->spool > 0) {
        title = L("充填中", "Charging");
        snprintf(detail, sizeof detail, "%s %.1fs", L("解除", "Cancel"), a->spool);
        ink = AMBER;
        bar = 1 - a->spool / (a->p.estate == 3 ? .4f : .7f);
    } else if (g->warp_cd > 7 || g->drive_cd > 0) {
        bool anchor = g->warp_cd > 7;
        title = anchor ? L("帰還待ち", "Anchor") : L("冷却中", "Cooling");
        snprintf(detail, sizeof detail, "%.1f s", anchor ? g->warp_cd - 7 : g->drive_cd);
        ink = 0xa6c8ffff;
    } else if (g->energy < cost) {
        title = L("電力不足", "Low EN");
        snprintf(detail, sizeof detail, "%d / %d EN", (int)g->energy, cost);
        bar = g->energy / cost;
        ink = 0xff9c83ff;
    } else
        snprintf(detail, sizeof detail, "%d EN", cost);

    box(x, y, w, 56, hover && !locked ? 0x246884ff : 0x12324bf2);
    box(x + 7, y + 11, 32, 32, ink);
    text(x + 23 - measure(21, "H") * .5f, y + 13, 21, 0x071626ff, "H");
    label(x + 95, y + 1, 20, ink, title);
    label(x + 95, y + 26, 17, WHITE, detail);
    box(x, y + 53, w, 3, 0x244558ff);
    if (!locked)
        box(x, y + 53, w * SDL_clamp(bar, 0, 1), 3, ink);
}

static void navigation_leaf(const App *a) {
    const Voyage *v = &a->voyage;
    const bool plan = preflight(a);
    const bool inbound = !plan && a->market.approach, running = !plan && (inbound || a->nav == 3);
    const int origin = departure_port(a);
    int selected = inbound ? a->mission : v->route - 1;
    if (plan && selected == origin)
        selected = -1;
    const bool local = plan && selected < 0;
    const bool ready = plan && hatch_sealed(a);
    const Color muted = 0x9cbdd7ff;
    const float top = -NAV_HEIGHT;
    box(0, top, 460, NAV_HEIGHT - 10, 0x031728ed);
    edge(0, top, 460, top);
    edge(0, -10, 460, -10);
    box(0, top, 5, 45, running ? AMBER : CYAN);
    for (int i = 0; i < 2; ++i)
        box(52 + i * 352, -10, 3, 10, 0x84ffffa4);
    field(20, top + 8, 24, 168, WHITE, plan ? L("出港計画", "Departure") : L("目的港", "Dock target"));
    glass_handle(a, 2, 208, top + 23);

    char eta[40] = "ETA   --:--";
    if (plan) {
        const char *status = a->walk.equalize ? L("気圧調整中", "Equalizing")
                             : !hatch_sealed(a) ? L("ハッチを閉鎖", "Seal airlock")
                             : local ? L("港外で停船", "Hold outside")
                                     : L("出港準備完了", "Launch ready");
        snprintf(eta, sizeof eta, "%s", status);
    } else if (inbound)
        snprintf(eta, sizeof eta, "%s", L("着艦誘導中", "Docking"));
    else if (v->holding)
        snprintf(eta, sizeof eta, "%s", L("停船中", "Holding"));
    else if (v->route && v->closing > 1) {
        float remain = fmaxf(0, v->distance - (v->hold_short && running ? 500 : 0));
        int sec = (int)fminf(59999, ceilf(remain / v->closing));
        snprintf(eta, sizeof eta, "ETA   %02d:%02d", sec / 60, sec % 60);
    }
    Color status = plan && !hatch_sealed(a) ? 0xff9c83ff : ready ? CYAN : selected < 0 ? muted : AMBER;
    field(fmaxf(255, 439 - measure(22, eta)), top + 9, 22, 184, status, eta);

    for (int i = 0; i < (int)SDL_arraysize(nav_buttons); ++i) {
        float x = nav_buttons[i].x, y = nav_buttons[i].y, w = nav_buttons[i].width;
        bool hover = a->console.hover == 17 + i;
        if (local && i == 3) {
            box(x, y, w, 56, hover ? 0x326285ee : 0x123450da);
            label(x + w / 2, y + 13, 19, hover ? WHITE : CYAN, L("B  目的港", "B  Route"));
            continue;
        }
        if (nav_buttons[i].key == SDLK_h) {
            if (local)
                label(x + w / 2, y + 13, 18, muted, L("停船 160 m", "Hold 160 m"));
            else
                drive_button(a, x, y, w, hover);
            continue;
        }
        bool accent = i < 3 ? i == selected : i == 4 && running;
        Color ink = accent ? AMBER : hover ? WHITE : CYAN;
        box(x, y, w, nav_buttons[i].height, hover ? 0x326285ee : accent ? 0x90572480 : 0x123450da);
        if (plan && nav_buttons[i].key == SDLK_SEMICOLON) {
            if (ready)
                box(x, y, w, 56, hover ? WHITE : CYAN);
            label(x + w / 2, y + 13, 20, ready ? 0x061a2aff : muted, local ? L(";  出港のみ", ";  Undock") : L(";  自動出港", ";  Launch"));
            continue;
        }
        if (i >= 3) {
            const char *mode = v->hold_short ? L("待機  500 m", "Hold  500 m") : L("自動着艦", "Auto dock");
            const char *action = inbound ? L("着艦を中止", "Cancel dock")
                                 : running ? L("誘導を解除", "Stop nav")
                                 : v->holding ? L("着艦する", "Dock now")
                                 : selected < 0 ? L("目的地を選択", "Select port")
                                                : v->hold_short ? L("航行開始", "Engage")
                                                : L("着艦開始", "Start docking");
            if (i == 4 && selected < 0 && !running)
                ink = muted;
            box(x, y + 53, w, 3, ink);
            label(x + w / 2, y + 13, 20, ink, i == 3 ? mode : action);
            continue;
        }
        float cy = y + 21;
        if (i > 0)
            box(38, cy - 23, 2, 14, 0x80ddffac);
        if (i < 2)
            box(38, cy + 9, 2, 14, 0x80ddffac);
        ring(39, cy, 8, 2, ink);
        if (accent) {
            disk(39, cy, 4, AMBER);
            box(x, y, 4, 42, AMBER);
        }
        field(61, y + 5, 23, 162, accent || hover ? WHITE : muted, ports[i][english]);
        if (a->p.parcel_to == i + 1) {
            box(25, y + 10, 9, 16, AMBER);
        }
        if (plan && i == origin) {
            disk(39, cy, 4, CYAN);
            bool claim = a->p.parcel_to == i + 1;
            field(226, y + 9, 17, 62, claim ? AMBER : CYAN,
                  claim ? L("納品", "Claim") : L("出港地", "Origin"));
            field(326, y + 6, 20, 105, local ? muted : CYAN,
                  local ? L("係留中", "Moored") : L("航路解除", "Clear route"));
            continue;
        }
        if (a->p.parcel_to == i + 1)
            field(226, y + 9, 17, 62, AMBER, L("配送先", "Parcel"));
        else if (i == origin)
            field(226, y + 9, 17, 62, CYAN, L("現在地", "Local"));
        else if (i > 0 && !a->p.freight && !a->market.cargo)
            field(226, y + 9, 17, 62, i == 1 ? AMBER : 0xff917aff,
                  i == 1 ? L("警戒", "Alert") : L("危険", "Danger"));
        float range = voyage_range(a, i);
        char distance[40];
        if (range < 1000)
            snprintf(distance, sizeof distance, "%.0f m", range);
        else
            snprintf(distance, sizeof distance, "%.2f km", range * .001f);
        field(fmaxf(295, 432 - measure(22, distance)), y + 5, 22, 137, ink, distance);
    }
}

float wrist_height(const App *a) {
    if (wrist_navigation(a))
        return NAV_HEIGHT;
    if (!wrist_mission_active(a))
        return 0;
    return 151 + 36 * (a->mode != 1 && a->p.deal) + (a->bounty.price ? 79 : 0);
}
static void mission_leaf(const App *a) {
    const Game *g = &a->g;
    const battleState *b = &a->battle;
    const Unit *carrier = NULL;
    int enemies = 0;
    for (int i = 0; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        enemies += u->kind <= 1 && u->hp > 0;
        if (u->kind == 4)
            carrier = u;
    }
    char title[128], detail[144], stats[96], timer[32];
    if (a->mode == 1) {
        snprintf(title, sizeof title, L("無限戦   /   WAVE %02d", "ENDLESS   /   WAVE %02d"), a->wave);
        snprintf(detail, sizeof detail, "%s",
                 L("全機撃破で精算・船体回復", "Clear wave to bank CR and repair"));
    } else if (a->mode == 2) {
        const char *boss[] = {"IRIS", "MOLOCH", "ZENITH"};
        snprintf(title, sizeof title, L("旗艦連戦   /   %s", "FLAGSHIP   /   %s"), boss[b->type]);
        snprintf(detail, sizeof detail, L("旗艦を撃破    強化 %d", "Defeat flagship    Upgrades %d"),
                 b->perks[0] + b->perks[1] + b->perks[2]);
    } else if (a->mode == 3) {
        const char *sector[] = {"BLUE MERIDIAN", "RING RUNNER", "UMBRA"};
        snprintf(title, sizeof title, "%s", sector[a->mission]);
        if (!a->mission)
            snprintf(detail, sizeof detail, L("救助 %d / 4    %s", "Rescue %d / 4    %s"), b->stage,
                     b->stage < 4 ? L("金の環へ", "Gold ring") : L("ゲートへ", "Exit gate"));
        else if (a->mission == 1)
            snprintf(detail, sizeof detail, L("船体 %.0f%%   護衛残り %.0f m", "Hull %.0f%%   Escort %.0f m"),
                     g->units[0].hp, fmaxf(0, 950 - g->units[0].pos.z));
        else if (!b->stage) {
            int cleared = 0;
            for (int i = 0; i < 3; i++)
                cleared += g->units[i].hp <= 0;
            snprintf(detail, sizeof detail, L("中継器を破壊   %d / 3", "Destroy relays   %d / 3"), cleared);
        } else if (b->stage < 5)
            snprintf(detail, sizeof detail, L("炉心突入    環 %d / 4", "Core run    Ring %d / 4"), b->stage);
        else
            snprintf(detail, sizeof detail, "%s", L("脱出ゲートへ", "Reach exit gate"));
    } else {
        const char *jobs[] = {L("救難艇を回収し敵を一掃", "Rescue and clear"),
                              L("敵部隊の殲滅", "Eliminate hostiles"),
                              L("母船を護衛し敵を一掃", "Escort and clear")};
        snprintf(title, sizeof title, "%s", jobs[g->mission]);
        if (g->mission == 0 && g->rescued < 3)
            snprintf(detail, sizeof detail,
                     L("救助 %d / 3    36 m 以内に接近", "Rescue %d / 3    Within 36 m"), g->rescued);
        else if (g->mission == 2 && carrier)
            snprintf(detail, sizeof detail,
                     L("母船   船体 %.0f%%   防壁 %.0f%%", "Carrier   Hull %.0f%%   Shield %.0f%%"),
                     carrier->hp, carrier->shield);
        else
            snprintf(detail, sizeof detail, "%s", L("全機撃破で任務完了", "Clear all remaining hostiles"));
    }
    snprintf(timer, sizeof timer, "%02d:%02d", (int)g->time / 60, (int)g->time % 60);
    snprintf(stats, sizeof stats, L("残敵   %02d       撃墜   %02d", "HOSTILES   %02d       KILLS   %02d"),
             enemies, g->kills);
    bool contract = a->mode != 1 && a->p.deal;
    float height = wrist_height(a) - 16;
    float top = -16 - height;
    box(0, top, 460, height, 0x031728dc);
    edge(0, top, 460, top);
    edge(0, -16, 460, -16);
    box(0, top, 5, 49, AMBER);
    for (int i = 0; i < 2; i++)
        box(52 + 352 * i, -16, 3, 16, 0x84ffffa4);
    field(21, top + 8, 28, 306, WHITE, title);
    field(349, top + 10, 26, 99, AMBER, timer);
    box(21, top + 50, 418, 1, 0x95f7ff96);
    field(21, top + 55, 25, 418, WHITE, detail);
    field(21, top + 91, 25, 418, CYAN, stats);
    float y = top + 135;
    if (contract) {
        wrist_contract(a, detail, sizeof detail);
        field(21, y - 5, 23, 418, AMBER, detail);
        y += 36;
    }
    if (a->bounty.price) {
        wrist_bounty(a, title, sizeof title, detail, sizeof detail);
        box(21, y, 418, 1, 0x95f7ff96);
        field(21, y + 5, 23, 418, a->bounty.scan >= 1 ? CYAN : AMBER, title);
        field(21, y + 38, 23, 418, WHITE, detail);
    }
}

// HOME has no live flight simulation. In flight a cargo invoice may still
// refer to the origin port, so use the actual dock for the manifest.
static void berth_manifest(const App *a) {
    const Profile *p = &a->p;
    const Walk *w = &a->walk;
    static const char *const hulls[] = {"KITE", "SWIFT", "ATLAS", "MIRAGE", "HELIOS"};
    char buf[64];
    int model = a->page == HOME ? p->model : a->g.model;
    snprintf(buf, sizeof buf, "%s   MK %d", hulls[model], p->refit[model] + 1);
    field(21, 54, 28, 211, WHITE, buf);
    snprintf(buf, sizeof buf, "%d CR", p->credits);
    field(439 - measure(24, buf), 58, 24, 201, AMBER, buf);
    field(21, 100, 23, 231, CYAN, ports[departure_port(a)][english]);
    const char *berth = w->station ? L("係留中   港内", "MOORED   PORT") :
                        w->active ? L("係留中   船内", "MOORED   SHIP") : L("係留中   操縦席", "MOORED   HELM");
    field(439 - measure(20, berth), 103, 20, 174, WHITE, berth);

    bool closed = hatch_sealed(a);
    bool open = w->opening && w->hatch >= 1;
    Color ink = closed ? CYAN : AMBER;
    const char *status = w->equalize ? L("気圧調整中", "Equalizing")
                         : closed    ? L("閉鎖", "Sealed")
                         : open      ? L("開放", "Open")
                         : w->opening ? L("開放中", "Opening")
                                      : L("閉鎖中", "Closing");
    box(16, 144, 428, 98, 0x04182ad6);
    box(16, 144, 4, 98, ink);
    // Opening width mirrors the two sliding hatch leaves.
    float leaf = 19 * (1 - w->hatch);
    box(35, 166, 44, 54, 0x628398ff);
    box(37, 168, 40, 50, 0x03121dff);
    if (leaf > 0) {
        box(37, 169, leaf, 48, ink);
        box(77 - leaf, 169, leaf, 48, ink);
    }
    snprintf(buf, sizeof buf, L("エアロック    /    %s", "Airlock    /    %s"), status);
    field(96, 151, 23, 336, ink, buf);
    const char *hint = !closed && !open ? L("作動完了までお待ちください", "Wait for the cycle to finish")
                       : w->station ? (open ? L("W   乗船", "W   Board ship")
                                            : L("連絡口で E   開放", "E   Open at the airlock"))
                       : open ? L("船尾で E   閉鎖", "E   Seal at the aft hatch")
                       : preflight(a) && !w->active ? L("B  目的港   W  発進   F10  船内", "B  Port   W  Launch   F10  Deck")
                       : preflight(a) ? L("B   目的港      ;   自動出港", "B   Port      ;   Auto launch")
                                     : L("操縦席で E   発進準備", "E   Take seat at helm");
    field(96, 194, 20, 336, WHITE, hint);
}

// Swap just the lower leaf. Navigation, mission details and the glass handle
// keep the same geometry when changing tabs.
bool wrist_ops_available(const App *a) {
    return a->page == FLIGHT && !a->op && !a->crew.open && !a->crew.orders &&
           !a->walk.docked && !a->walk.station && !a->walk.yard && !a->market.moored &&
           !a->market.outbound && !a->market.clamp_time && !preflight(a);
}

typedef struct {
    int x, y, w, h;
    SDL_Keycode key;
} WristControl;
static const WristControl recovery_tab = {140, 4, 80, 40, SDLK_F21};
static const WristControl ops_controls[] = {
    {300, 4, 90, 40, SDLK_F17}, {16, 54, 262, 60, SDLK_INSERT}, {284, 54, 160, 60, SDLK_9},
    {16, 122, 138, 120, SDLK_F18}, {161, 122, 138, 120, SDLK_F19}, {306, 122, 138, 120, SDLK_F20},
};

static const WristControl link_tab = {54, 4, 78, 40, SDLK_APP1};
static const WristControl link_controls[] = {
    {16, 54, 138, 60, SDLK_KP_MEMSTORE}, {161, 54, 138, 60, SDLK_KP_MEMRECALL},
    {306, 54, 138, 60, SDLK_KP_MEMCLEAR}, {16, 120, 428, 44, SDLK_KP_MEMADD},
    {16, 170, 138, 72, SDLK_KP_MEMSUBTRACT}, {161, 170, 138, 72, SDLK_KP_MEMMULTIPLY},
    {306, 170, 138, 72, SDLK_KP_MEMDIVIDE},
};
static const WristControl salvage_controls[] = {
    {16, 132, 138, 56, SDLK_F18}, {161, 132, 138, 56, SDLK_F19}, {306, 132, 138, 56, SDLK_F20},
    {16, 194, 138, 49, SDLK_F22}, {161, 194, 138, 49, SDLK_F23}, {306, 194, 138, 49, SDLK_F24},
};

static bool control_hit(const WristControl *r, float u, float v) {
    return u >= r->x && u < r->x + r->w && v >= r->y && v < r->y + r->h;
}

SDL_Keycode wrist_ops_hit(const App *a, float u, float v) {
    if (!wrist_ops_available(a))
        return 0;
    if (control_hit(&link_tab, u, v))
        return link_tab.key;
    if (control_hit(&recovery_tab, u, v))
        return recovery_tab.key;
    if (control_hit(ops_controls, u, v))
        return SDLK_F17;
    const WristControl *buttons = NULL;
    size_t count = 0;
    if (a->console.link) {
        buttons = link_controls;
        count = SDL_arraysize(link_controls);
    } else if (a->console.recovery) {
        buttons = salvage_controls;
        count = SDL_arraysize(salvage_controls);
    } else if (a->console.operations) {
        buttons = ops_controls + 1;
        count = SDL_arraysize(ops_controls) - 1;
    }
    for (size_t i = 0; i < count; ++i)
        if (control_hit(buttons + i, u, v))
            return buttons[i].key;
    return 0;
}

// Remote resupply includes a delivery premium over the port shop.
static const int link_price[] = {50, 36, 30};
static const char *const supplies[][2] = {{"補修材", "Patch"}, {"冷却剤", "Coolant"}, {"電力セル", "Cell"}};
static const char *const formations[][2] = {{"自動", "Auto"}, {"護衛", "Escort"}, {"挟撃", "Flank"}};

static int wing_size(const Game *g) {
    int n = 0;
    for (int i = 0; i < g->unit_count; ++i)
        n += g->units[i].kind == 2 && g->units[i].hp > 0;
    return n;
}

static void link_scan(App *a) {
    Game *g = &a->g;
    char msg[128];
    int nearest = -1;
    float best = INFINITY;
    for (int i = 0; i < g->unit_count; ++i) {
        const Unit *u = &g->units[i];
        if (u->kind > 1 || u->hp <= 0)
            continue;
        float x = u->pos.x - g->pos.x, y = u->pos.y - g->pos.y, z = u->pos.z - g->pos.z;
        float d = x*x + y*y + z*z;
        if (d < best) {
            best = d;
            nearest = i;
        }
    }
    if (nearest >= 0) {
        g->target = nearest;
        a->crew.hold[1] = a->copilot.retarget = 4;
        snprintf(msg, sizeof msg, L("無線 / 最寄りの敵を捕捉  %.0f m", "Radio / Nearest hostile marked  %.0f m"),
                 sqrtf(best));
    } else if (a->interdict.warning > 0)
        snprintf(msg, sizeof msg, L("無線 / 宙族接近  %.1f 秒", "Radio / Raiders inbound  %.1f s"), a->interdict.warning);
    else if (a->cruising && (unsigned)a->mission < SDL_arraysize(ports))
        snprintf(msg, sizeof msg, L("無線 / 敵影なし  %s  %.1f km", "Radio / Clear  %s  %.1f km"),
                 ports[a->mission][english], voyage_range(a, a->mission) * .001f);
    else
        snprintf(msg, sizeof msg, "%s", L("無線 / 敵影なし", "Radio / No contacts"));
    notify(a, msg);
    audio_event(5);
}

bool link_key(App *a, SDL_Keycode key) {
    if (!(a->console.mask & 4) || !wrist_ops_available(a))
        return false;
    if (key == SDLK_APP1) {
        a->console.link = !a->console.link;
        a->console.operations = a->console.recovery = false;
        audio_event(SOUND_ROCKER);
        return true;
    }
    if (!a->console.link || key < SDLK_KP_MEMSTORE || key > SDLK_KP_MEMDIVIDE)
        return false;
    Game *g = &a->g;
    char msg[128];
    if (key == SDLK_KP_MEMADD) {
        link_scan(a);
        return true;
    }
    if (key >= SDLK_KP_MEMSUBTRACT) {
        int slot = key - SDLK_KP_MEMSUBTRACT;
        if (g->hyper > 0 || a->spool > 0)
            notify(a, L("超光速航行中は配送不可", "No delivery during hyperdrive"));
        else if (a->p.stock[slot] >= 9)
            notify(a, L("在庫上限  9 / 9", "Stock full  9 / 9"));
        else if (a->p.credits < link_price[slot])
            notify(a, L("残高不足", "Insufficient credits"));
        else {
            a->p.credits -= link_price[slot];
            ++a->p.stock[slot];
            save_profile(a);
            snprintf(msg, sizeof msg, L("補給便 / %s +1   -%d CR", "Delivery / %s +1   -%d CR"),
                     supplies[slot][english], link_price[slot]);
            notify(a, msg);
            audio_event(SOUND_PANEL);
        }
        return true;
    }
    if (!wing_size(g)) {
        notify(a, L("応答可能な僚機なし", "No wingmates online"));
        return true;
    }
    if (key == SDLK_KP_MEMSTORE) {
        step_game(g, (Input){.action = 5}, 0);
        snprintf(msg, sizeof msg, L("隊形 / %s", "Formation / %s"), formations[g->formation][english]);
        notify(a, msg);
    } else if (g->order_cd > 0) {
        notify(a, L("指示の再送待ち", "Order cooling down"));
        return true;
    } else {
        // Action 10 toggles the order and owns the six-second cooldown.
        g->order = key == SDLK_KP_MEMCLEAR;
        step_game(g, (Input){.action = 10}, 0);
        notify(a, g->order ? L("僚機 / 集中攻撃", "Wing / Focus fire") : L("僚機 / 防御", "Wing / Guard"));
    }
    a->crew.hold[1] = 4;
    audio_event(SOUND_ROCKER);
    return true;
}

static void link_leaf(const App *a) {
    const Game *g = &a->g;
    int wing = wing_size(g);
    char buf[80];
    for (int i = 0; i < (int)SDL_arraysize(link_controls); ++i) {
        const WristControl *r = link_controls + i;
        int x = r->x + 10;
        bool hover = a->console.hover == 34 + i;
        bool ready = i < 3 ? wing && (!i || g->order_cd <= 0)
                   : i == 3 || (g->hyper <= 0 && a->spool <= 0 && a->p.stock[i-4] < 9 &&
                                a->p.credits >= link_price[i-4]);
        Color ink = ready || hover ? WHITE : 0x97afc5ff;
        box(r->x, r->y, r->w, r->h, hover ? 0x24607aff : ready ? 0x12455bff : 0x0b273eed);
        box(r->x, r->y, 3, r->h, i < 4 ? CYAN : AMBER);
        if (i < 3) {
            const char *title[] = {L("隊形切替", "Formation"), L("集中攻撃", "Focus"), L("防御", "Guard")};
            field(x, 56, 19, 119, ink, title[i]);
            bool active = i && g->order_active > 0 && g->order == 2-i;
            if (!i)
                snprintf(buf, sizeof buf, "%s  > ", formations[g->formation][english]);
            else if (active || g->order_cd > 0)
                snprintf(buf, sizeof buf, "%s %.1fs", active ? L("実行", "Live") : L("待機", "Wait"),
                         active ? g->order_active : g->order_cd);
            else
                snprintf(buf, sizeof buf, L("僚機 %d", "Wing %d"), wing);
            field(x, 82, 18, 119, active ? AMBER : CYAN, buf);
        } else if (i == 3) {
            field(x, 128, 19, 208, CYAN, L("無線 / 索敵照会", "Radio / Scan"));
            snprintf(buf, sizeof buf, "%d CR", a->p.credits);
            field(fmaxf(240, 434 - measure(19, buf)), 128, 19, 194, AMBER, buf);
        } else {
            int slot = i - 4;
            snprintf(buf, sizeof buf, "%s  %d", supplies[slot][english], a->p.stock[slot]);
            field(x, 176, 19, 119, ink, buf);
            snprintf(buf, sizeof buf, L("購入 %d CR", "Buy %d CR"), link_price[slot]);
            field(x, 208, 18, 119, ready ? AMBER : ink, buf);
        }
    }
}

static void ops_leaf(const App *a) {
    const char *ai = a->copilot.mode == 1 ? L("全自動", "Full")
                     : a->copilot.mode == 2 ? L("射撃のみ", "Fire only")
                                            : L("解除", "Off");
    const char *items[] = {L("補修材", "Patch"), L("冷却剤", "Coolant"), L("電力セル", "Cell")};
    const char *systems[] = {L("船体", "Hull"), L("熱量", "Heat"), L("電力", "EN")};
    const float levels[] = {a->g.hp, a->g.heat, a->g.energy};
    const char *effects[] = {L("修復 +35", "Repair +35"), L("冷却 -90", "Cool -90"), L("充電 +50", "Charge +50")};
    const Color muted = 0x98b2c6ff;
    for (int i = 1; i < (int)SDL_arraysize(ops_controls); i++) {
        const WristControl *r = &ops_controls[i];
        bool hover = a->console.hover == 23 + i;
        float x = r->x, y = r->y, w = r->w;
        box(x, y, w, r->h, hover ? 0x24546aff : 0x0c263df5);
        if (i <= 2) {
            Color ink = i == 1 && a->copilot.mode ? AMBER : CYAN;
            float width = i == 1 ? 46 : 32;
            box(x + 8, y + 13, width, 34, hover ? WHITE : ink);
            label(x + 8 + width * .5f, y + 18, 17, 0x061627ff, i == 1 ? "INS" : "9");
            if (i == 1) {
                field(x + 64, y + 16, 20, 70, WHITE, L("戦闘AI", "Pilot AI"));
                field(x + 146, y + 16, 20, 108, ink, ai);
            } else
                field(x + 50, y + 16, 20, 102, WHITE, L("指示一覧", "Orders"));
            continue;
        }
        int slot = i - 3;
        int stock = a->p.stock[slot];
        float level = levels[slot];
        bool urgent = slot == 1 ? level > 75 || a->arsenal.jam : level < 30;
        Color ink = urgent ? AMBER : CYAN;
        char buf[48];
        field(x + 9, y + 6, 20, 81, stock ? WHITE : muted, items[slot]);
        snprintf(buf, sizeof buf, "×%d", stock);
        field(x + 94, y + 6, 20, 39, stock ? CYAN : muted, buf);
        snprintf(buf, sizeof buf, "%s   %.0f", systems[slot], level);
        label(x + w * .5f, y + 36, 20, ink, buf);
        box(x + 10, y + 66, w - 20, 5, 0x41637bff);
        box(x + 10, y + 66, (w - 20) * SDL_clamp(level / 100, 0.f, 1.f), 5, ink);
        box(x, y + 82, w, 38, stock ? (hover ? WHITE : 0x76e6efff) : 0x24364aff);
        label(x + w * .5f, y + 88, 18, stock ? 0x031b2aff : muted, stock ? effects[slot] : L("在庫なし", "Empty"));
    }
}

// Recovery runs independently of the wrist. When several teams are active,
// follow the most advanced wreck so the meter predicts the next delivery.
static void recovery_leaf(const App *a) {
    const char *goods[] = {L("合金", "Alloy"), L("回路", "Circuit"), L("コア", "Core")};
    const Color colors[] = {CYAN, 0xaabaffff, AMBER};
    int targets = 0, working = 0;
    const Wreck *next = NULL;
    for (size_t i = 0; i < SDL_arraysize(a->recovery.wrecks); i++) {
        const Wreck *wreck = &a->recovery.wrecks[i];
        if (wreck->life <= 0)
            continue;
        targets++;
        if (wreck->working) {
            working++;
            if (!next || wreck->progress > next->progress)
                next = wreck;
        }
    }
    char buf[64];
    box(16, 49, 428, 78, 0x071d32f2);
    snprintf(buf, sizeof buf, L("自動回収    %d 班", "Auto salvage    %d teams"), a->recovery.teams);
    field(26, 49, 18, 253, CYAN, buf);
    snprintf(buf, sizeof buf, L("範囲 %.0f m", "Range %.0f m"), a->recovery.range);
    field(fmaxf(284, 434 - measure(19, buf)), 49, 18, 150, WHITE, buf);
    snprintf(buf, sizeof buf, L("回収中  %d / %d", "Active  %d / %d"), working, targets);
    field(26, 71, 18, 193, WHITE, buf);
    float progress = next ? SDL_clamp(next->progress, 0.f, 1.f) : 0;
    Color ink = 0x9ab6ceff;
    if (next) {
        int slot = SDL_clamp(next->grade, 1, 3) - 1;
        ink = colors[slot];
        bool intact = slot == 2 && a->capture_mode && a->p.prizes < 99;
        snprintf(buf, sizeof buf, "%s   %d%%", intact ? L("拿捕", "Capture") : goods[slot], (int)(100 * progress));
    } else
        snprintf(buf, sizeof buf, "%s", targets ? L("待機中", "Standby") : L("残骸を捜索中", "Scanning"));
    field(fmaxf(226, 434 - measure(18, buf)), 71, 18, 208, ink, buf);
    box(26, 95, 408, 4, 0x274962ff);
    box(26, 95, 408 * progress, 4, ink);
    for (int i = 0; i < 3; i++) {
        const WristControl *r = salvage_controls + i;
        float x = r->x;
        bool ready = a->recovery.goods[i] && a->p.stock[i] < 9;
        bool hover = a->console.hover == 26 + i;
        box(x, r->y, r->w, r->h, hover ? 0x24607aff : ready ? 0x12455bff : 0x0b273eed);
        box(x, r->y, 3, r->h, colors[i]);
        field(x + 10, 134, 18, 67, colors[i], goods[i]);
        snprintf(buf, sizeof buf, "%d", a->recovery.goods[i]);
        field(fmaxf(x + 81, x + 128 - measure(24, buf)), 131, 24, 47, WHITE, buf);
        snprintf(buf, sizeof buf, L("%s 製造", "Make %s"), supplies[i][english]);
        field(x + 10, 160, 18, 122, ready || hover ? WHITE : 0x93acc6ff, buf);
    }
    snprintf(buf, sizeof buf, L("拿捕艦 %d   部品 %d", "Hulls %d   Parts %d"), a->p.prizes, a->p.spares);
    field(24, 100, 18, 216, WHITE, buf);
    snprintf(buf, sizeof buf, L("売値 %d CR", "Value %d CR"), a->market.salvage * (10 + grade(a)));
    field(fmaxf(244, 434 - measure(18, buf)), 100, 18, 190, AMBER, buf);
    const char *actions[] = {a->capture_mode ? L("拿捕 ON", "Capture ON") : L("拿捕 OFF", "Capture OFF"),
                             L("解体 +3", "Strip +3"), L("復元 -2", "Restore -2")};
    const char *details[] = {L("等級 3 限定", "Grade 3"), L("1 隻 → 部品", "1 hull > parts"), "1 > ATLAS"};
    bool enabled[] = {a->capture_mode, a->p.prizes && a->p.spares <= 996,
                      a->p.prizes && a->p.spares >= 2 && a->p.count < 120};
    for (int i = 0; i < 3; i++) {
        const WristControl *r = salvage_controls + i + 3;
        bool hover = a->console.hover == 30 + i;
        box(r->x, r->y, r->w, r->h, hover ? 0x24607aff : enabled[i] ? 0x12455bff : 0x0b273eed);
        field(r->x + 10, 194, 18, 118, enabled[i] ? AMBER : WHITE, actions[i]);
        field(r->x + 10, 218, 16, 118, enabled[i] ? CYAN : 0x93acc6ff, details[i]);
    }
}

void wrist_draw(const App *a) {
    const ConsoleState *c = &a->console;
    const Game *g = &a->g;
    bool manifest = (a->page == HOME && a->walk.active) || preflight(a);
    bool tabs = wrist_ops_available(a);
    bool recovery = tabs && c->recovery;
    bool ops = tabs && c->operations && !recovery;
    int start = used;
    if (wrist_navigation(a))
        navigation_leaf(a);
    else if (wrist_mission_active(a))
        mission_leaf(a);
    // Faceted glass and the light cone from the projector below it.
    tri(82, 259, 212, 302, 374, 259, 0x29ffff24);
    tri(126, 259, 212, 302, 254, 259, 0x48faff25);
    glow(212, 300, 45, 0x4eeaffbe);
    box(192, 299, 40, 3, CYAN);
    // Shield the small readout from bright instrument text in the centre stack.
    Color backing = manifest ? 0x00182dc8 : 0x00182d78 + (unsigned)(112 * c->travel[0]);
    box(0, 16, 460, 228, backing);
    box(16, 0, 428, 16, backing);
    box(16, 244, 428, 16, backing);
    for (int i = 0; i < 2; i++) {
        float x = i * 460, y = i * 260, sign = i ? -1 : 1;
        edge(16, y, 444, y);
        edge(x, 16, x, 244);
        for (int j = 0; j < 2; j++) {
            float t = j ? 244 : 16, at = j ? 260 : 0;
            tri(x, t, x + sign * 16, at, x + sign * 16, t, 0x00182d78);
            edge(x, t, x + sign * 16, at);
            line(x + sign * 18, at, x + sign * 65, at, 4, CYAN);
        }
    }
    for (int k = 1; k < 23; k++)
        box(10, k * 11, 440, 1, 0x65e6ff0b);
    float scan = fmodf((manifest ? a->time : g->time) * .35f, 1) * 224 + 18;
    box(8, scan, 444, 1, 0x78faff50);
    glass_handle(a, 2, 255, 22);
    if (tabs) {
        field(18, 11, 18, 32, CYAN, "F1");
        box(link_tab.x, link_tab.y, link_tab.w, link_tab.h, c->hover == 33 ? WHITE : 0x92ffcaff);
        label(link_tab.x + link_tab.w * .5f, 11, 18, 0x032039ff, c->link ? L("電力", "Power") : L("通信", "Link"));
        box(recovery_tab.x, recovery_tab.y, recovery_tab.w, recovery_tab.h, c->hover == 29 ? WHITE : AMBER);
        label(recovery_tab.x + recovery_tab.w * .5f, 11, 18, 0x032039ff,
              recovery ? L("電力", "Power") : L("回収", "Salvage"));
        const WristControl *tab = &ops_controls[0];
        box(tab->x, tab->y, tab->w, tab->h, c->hover == 23 ? WHITE : CYAN);
        label(tab->x + tab->w * .5f, 11, 19, 0x032039ff, ops ? L("電力", "Power") : L("運用", "Ops"));
    } else {
        label(112, 11, 18, CYAN, manifest ? L("F1   /   停泊情報", "F1   /   PORT LOG")
                                          : L("F1   /   電力配分", "F1   /   POWER BUS"));
        if (!manifest)
            for (int i = 0; i < 5; i++)
                box(337 + i * 8, 28 - 3 * i, 5, 5 + 3 * i, 0x8affebdd);
    }
    for (int j = -1; j <= 1; j += 2)
        line(413, 24 - 9 * j, 431, 24 + 9 * j, 2.5f, c->hover == 13 ? AMBER : WHITE);
    box(16, 45, 428, 1, 0x69fffe93);
    if (manifest || ops || recovery || (tabs && c->link)) {
        if (manifest)
            berth_manifest(a);
        else if (c->link)
            link_leaf(a);
        else if (recovery)
            recovery_leaf(a);
        else
            ops_leaf(a);
        glass_project(a, 2, start);
        return;
    }
    for (int n = 0; n < 40; n++) {
        float angle = 2.31f + .123f * n, r = n % 5 ? 52 : 47;
        line(88 + cosf(angle) * r, 115 + sinf(angle) * r, 88 + cosf(angle) * 58, 115 + sinf(angle) * 58, 3,
             n * 2.5f < g->energy ? CYAN : 0x71d5ff52);
    }
    char value[48];
    snprintf(value, sizeof value, "%.0f", g->energy);
    label(88, 83, 36, WHITE, value);
    label(88, 125, 17, CYAN, "EN");
    const char *names[] = {english ? "HULL" : "船体", english ? "SHIELD" : "防壁", english ? "HEAT" : "熱量"};
    float levels[] = {g->hp, g->shield, g->heat};
    for (int i = 0; i < 3; i++) {
        float y = 58 + i * 36;
        Color color = i == 2 ? AMBER : CYAN;
        label(208, y, 18, WHITE, names[i]);
        box(251, y + 10, 118, 7, 0x5390a478);
        box(251, y + 10, 1.18f * SDL_clamp(levels[i], 0, 100), 7, color);
        snprintf(value, sizeof value, "%.0f", levels[i]);
        label(407, y - 2, 22, color, value);
    }
    const char *mode[] = {english ? "BAL" : "均等", english ? "DRV" : "推進", english ? "COOL" : "冷却",
                          english ? "SHLD" : "防壁"};
    for (int i = 0; i < 4; i++) {
        bool on = g->priority == i, hover = c->hover == 9 + i;
        float x = 16 + 108 * i, y = 180;
        Color ink = on ? AMBER : hover ? WHITE : CYAN;
        box(x, y, 103, 62, on ? 0xffb5364f : hover ? 0x84ffff4b : 0x03203685);
        box(x, y, 103, 2, ink);
        box(x, y + 60, 103, on ? 4 : 1, ink);
        snprintf(value, sizeof value, "%d   %s", i + 5, mode[i]);
        label(x + 52, y + 16, 20, ink, value);
        if (on)
            tri(x + 45, 172, x + 59, 172, x + 52, 178, ink);
        if (c->pressed == 9 + i && c->spring > 0)
            ring(x + 51, y + 30, 8 + (.18f - c->spring) * 230, 2, WHITE);
    }
    glass_project(a, 2, start);
}
