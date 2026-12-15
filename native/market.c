#include "interior.h"
#include <math.h>
#include <stdio.h>

#define ICE 0x76effaff
#define DIM 0xa7bed4ff
#define SUN 0xffbe6bff
#define WHITE 0xeef7ffff
#define PANEL 0x071422ed
static const char *port[] = {"メリディアン", "リング", "アンブラ"};
static const char *goods[] = {"珊瑚の培養株", "チタン合金", "光学結晶"};
static const char *client[] = {"深海研究所", "環状造船所", "観測基地"};
static const char *bonus[] = {"冷却強化", "推進回復", "蓄電強化"};
static const Color tint[] = {ICE, SUN, 0xcb9bffff};
static const int cost[] = {35, 50, 65}, demand[] = {28, 42, 55};
static const Vec haven[] = {{-325, -219, 552}, {408, 119, 536}, {-320, 170, 591}};
Vec berth_center(const App *a) { return haven[a->mission]; }
Vec berth_position(int zone) { return haven[zone]; }
static const struct Rock {
    Vec p;
    float r;
} rocks[] = {
    {{-397, 102, 465}, 32},  {{540, -102, 571}, 26},  {{342, 192, 774}, 17},   {{-462, -86, 655}, 19},
    {{122, 214, 522}, 25},   {{-174, -96, 823}, 16},  {{274, -192, 531}, 32},  {{-551, 12, 993}, 41},
    {{88, -266, 884}, 29},   {{711, 83, 155}, 41},    {{180, -192, -483}, 46}, {{-279, 58, -522}, 31},
    {{-540, 117, -244}, 23}, {{437, 96, -680}, 51},   {{-142, 158, -355}, 18}, {{278, 72, -406}, 27},
    {{665, -156, -399}, 41}, {{-668, 200, -201}, 22}, {{-796, 94, 120}, 38},   {{404, -322, 307}, 18}};
#define EACH_ROCK(i) for (int i = 0; i < (int)(sizeof rocks / sizeof *rocks); i++)
static Vec add(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y, a.z + b.z}; }
static Vec mul(Vec a, float t) { return (Vec){a.x * t, a.y * t, a.z * t}; }
static Vec sub(Vec a, Vec b) { return add(a, mul(b, -1)); }
static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float len(Vec a) { return sqrtf(dot(a, a)); }
static float dist(Vec a, Vec b) { return len(sub(a, b)); }
static int capacity(App *a) { return 2 + grade(a) + (a->p.carrier ? 2 : 0); }
static int price(App *a, int dest) {
    int extra = a->p.prices[dest];
    int rate = cost[a->p.port] + (extra > 0 && extra <= 55 ? extra : demand[(dest + a->p.trips % 3) % 3]);
    return a->p.staff & 1 ? (rate * 11 + 5) / 10 : rate;
}
static int route(App *a) { return a->p.freight ? a->p.destination : (a->p.port + 1 + (a->cursor & 1)) % 3; }
static int amount(App *a) { return a->p.freight ? a->p.freight : a->column + 1; }
static void pay(App *a, int cr) { a->p.credits = (int)fmin(9999999., a->p.credits + (double)cr); }
static void navigate(App *a, int nav) {
    a->nav = a->nav == nav ? 0 : nav;
    a->waypoint = nav == 1 ? haven[a->mission] : a->market.carrier;
    if (a->nav) {
        a->g.assist = 0;
        a->g.inertia = 0;
    }
}
// P is a fly-by resupply. Enter explicitly reserves a berth and hands off
// to the station tug when the ordinary delivery radius is reached.
void berth_request(App *a) {
    marketState *m = &a->market;
    if (m->approach) {
        m->approach = false;
        a->nav = 0;
        notify(a, english ? "Docking cancelled" : "入港申請を取り消しました");
        return;
    }
    if (a->g.hyper > 0 || a->spool > 0 || a->g.status || a->interdict.left > 0) {
        notify(a, english ? "Docking unavailable during transit" : "航行制限中は入港できません");
        return;
    }
    a->cinematic = a->front_view = a->aft_view = false;
    if (a->nav != 1)
        navigate(a, 1);
    m->final_leg = false;
    m->approach = true;
    audio_event(SOUND_DEPLOY);
}

// The tug controls translation while the normal flight computer points the
// nose at the port. Approach the mouth from the sector-entry side only.
void berth_guide(App *a, Vec start, Vec drift, float dt) {
    Game *g = &a->g;
    Vec center = haven[a->mission], rel = sub(start, center);
    if (len(rel) > 800)
        return;
    Vec axis = mul(center, 1 / len(center));
    float gap = -dot(rel, axis);
    Vec side = add(rel, mul(axis, gap));
    float offset = len(side);
    Vec nose = {sinf(g->yaw)*cosf(g->pitch), sinf(g->pitch), cosf(g->yaw)*cosf(g->pitch)};
    if (gap > 110 && offset < 5 && dot(axis, nose) > .995f)
        a->market.final_leg = true;
    Vec desired;
    if (a->market.final_leg) {
        desired = sub(mul(axis, fminf(126, gap + 20)), mul(side, 2));
    } else {
        // Clear the rear of the station before crossing the ring plane.
        float staging = 265;
        Vec radial = {0};
        if (gap < 150 && (gap <= 0 || offset > 25)) {
            Vec out = offset > 1 ? mul(side, 1 / offset) : (Vec){axis.z, 0, -axis.x};
            radial = mul(out, 245);
            if (gap <= 0 && offset < 185)
                staging = fminf(-170, gap);
        }
        Vec delta = sub(sub(radial, mul(axis, staging)), rel);
        desired = mul(delta, fminf(1.6f, 138 / fmaxf(1, len(delta))));
    }
    drift = mul(drift, fminf(1, 138 / fmaxf(1, len(drift))));
    g->vel = add(desired, mul(sub(drift, desired), expf(-dt * 10)));
    g->pos = add(start, mul(g->vel, dt));
}

// The craft faces the exit while the pilot is ashore. Stay clamped until
// the pilot deliberately advances the throttle after returning to the helm.
static void align_bay(App *a, float sign) {
    Vec p = haven[a->mission];
    a->g.yaw = atan2f(sign*p.x, sign*p.z);
    a->g.pitch = atan2f(sign*p.y, hypotf(p.x,p.z));
    a->g.bank = a->g.roll = 0;
}
void berth_pose(App *a) {
    a->g.pos = berth_center(a);
    a->market.previous = a->g.pos;
    a->market.moored = true;
    align_bay(a, -1);
    fleet_hold(a);
}
void launch_tick(App *a, Input in, float dt) {
    marketState *m = &a->market;
    Game *g = &a->g;
    if (m->moored) {
        if (in.throttle <= .1f || a->walk.active)
            return;
        m->moored = false;
        a->walk = (Walk){0};
        a->notice_until = 0;
        audio_event(SOUND_RELEASE);
    }
    const float unlatch = .65f, duration = 3;
    align_bay(a, -1);
    if (m->outbound < unlatch && m->outbound + dt >= unlatch)
        audio_event(SOUND_LAUNCH);
    m->outbound = fminf(duration, m->outbound + dt);
    float t = fmaxf(0, (m->outbound-unlatch)/(duration-unlatch));
    Vec dock = haven[a->mission], axis = mul(dock,-1/len(dock));
    bool local = a->voyage.departing && !a->voyage.route;
    // Cubic ease in/out for local departure, with its exact velocity.
    float distance = local ? 160*t*t*(3-2*t) : 160*t*t;
    float speed = (local ? 960*t*(1-t) : 320*t)/(duration-unlatch);
    g->pos = add(dock,mul(axis,distance));
    g->vel = mul(axis,speed);
    m->previous = g->pos;
    a->stick.z = local ? 3*t*(1-t) : t*.75f;
    if (m->outbound >= duration) {
        m->outbound = 0;
        if (a->voyage.departing) {
            clear_berth(a);
            return;
        }
        notify(a, english ? "Clear of station   /   You have control" : "出港完了   /   操縦を移管");
    }
}
#define BERTH_TIME 1.65f
void berth_tick(App *a, float dt) {
    if (a->aboard)
        carrier_key(a, SDLK_m);
    marketState *m = &a->market;
    Game *g = &a->g;
    Vec axis = haven[a->mission];
    float turn = atan2f(axis.x,axis.z) - g->yaw;
    float k = 1-expf(-5*dt);
    g->yaw += atan2f(sinf(turn),cosf(turn))*k;
    g->pitch += (atan2f(axis.y,hypotf(axis.x,axis.z))-g->pitch)*k;
    m->clamp_time = fminf(BERTH_TIME, m->clamp_time + dt);
    float t = m->clamp_time / BERTH_TIME;
    Vec offset = sub(m->capture_pos, haven[a->mission]);
    float remaining = (1 - t) * (1 - t);
    g->pos = add(haven[a->mission], mul(offset, remaining));
    g->vel = mul(offset, -2.f * (1 - t) / BERTH_TIME);
    g->bank *= expf(-dt * 4);
    g->roll *= expf(-dt * 4);
    m->previous = g->pos;
    if (t < 1)
        return;
    m->clamp_time = 0;
    berth_pose(a);
    a->stick = (Vec){0};
    a->pedals = 0;
    a->nav = 0;
    a->g.assist = 0;
    m->approach = false;
    g->vel = (Vec){0};
    a->arsenal.held = a->arsenal.tapped = 0;
    a->crew.orders = false;
    a->suppress_click = true;
    if (a->walk.active) {
        // Keep the pilot's position, view and cabin switches. Docking only
        // unlocks the sealed hatch; the pilot decides when to open it.
        a->copilot = (AutoState){.mode = a->seated_ai};
        a->walk.docked = true;
        notify(a, english ? "Docked   /   E at the aft airlock" : "着艦完了   /   船尾の連絡口で E");
    } else {
        walk_enter(a, true);
        a->walk.z = -3.15f - deck_extension(a->p.model);
        a->walk.yaw = 3.14159265f;
    }
    audio_event(SOUND_SEAL);
}

void berth_hud(const App *a) {
    const marketState *m = &a->market;
    float d = dist(a->g.pos, haven[a->mission]);
    if (m->moored || m->outbound > 0) {
        if (m->moored && (a->console.mask & 4))
            return;
        const char *status = preflight(a)
            ? (english ? "F1   Plan   /   W   Launch   /   F10   Deck" : "F1   出港計画     W   手動発進     F10   船内")
            : m->moored
            ? (english ? "W   Launch     F10   Return to deck" : "W   係留解除・発進     F10   船内に戻る")
            : m->outbound < .65f ? (english ? "Releasing clamps" : "係留アーム解除中")
            : a->voyage.departing && !a->voyage.route && m->outbound > 1.825f
            ? (english ? "Braking   /   Hold outside port" : "減速中   /   港外で停船")
            : (english ? "Outbound   /   Clearing the bay" : "発進   /   誘導灯に沿って出港中");
        box(540, 270, 520, 53, PANEL);
        text(800 - measure(20,status)/2,283,20,ICE,status);
        box(540,321,520*m->outbound/3,2,ICE);
        return;
    }
    if (!m->approach && ((!m->trim && d >= 104) || a->free_look))
        return;
    bool dock = m->clamp_time > 0;
    int s = a->mission;
    char buf[160];
    const char *name = english ? (const char *[]){"MERIDIAN", "RING", "UMBRA"}[s] : port[s];
    snprintf(buf, sizeof buf, "%s    /    %.0f m", name, d);
    Color c = tint[s];
    box(580, 236, 440, 77, 0x041222ea);
    text(800 - measure(20, buf) / 2, 243, 20, c, buf);
    const char *action =
        dock ? (english ? "Clamps engaged   /   Pressurizing" : "係留完了   /   連絡口を加圧中")
        : m->trim && !m->approach
            ? (english ? "Drift assist   /   Release W to disengage" : "入港補助   /   横滑り補正中    W を離すと解除")
        : m->approach && !m->final_leg
            ? (english ? "Aligning with dock    ENTER   Cancel" : "ドック正面へ誘導中     ENTER   解除")
        : m->approach
            ? (english ? "Inbound    ENTER   Cancel" : "ドック進入中     ENTER   解除")
            : (english ? "W   Enter ring     ENTER   Auto dock" : "W   正面から進入     ENTER   自動着艦");
    text(800 - measure(17, action) / 2, 278, 17, WHITE, action);
    float f = dock ? m->clamp_time / BERTH_TIME : SDL_clamp(1 - (d - 104) / 600, 0, 1);
    box(580, 311, 440 * f, 3, c);
}

void market_key(App *a, SDL_Keycode key) {
    if (a->page == FLIGHT) {
        if (key == SDLK_p || (key == SDLK_o && a->p.carrier))
            a->market.approach = false;
        if (key == SDLK_p)
            navigate(a, 1);
        if (key == SDLK_o) {
            if (a->p.carrier)
                navigate(a, 2);
            else
                notify(a, "編成で支援母船を配備してください");
        }
        return;
    }
    if (a->op != 3)
        return;
    int bill = amount(a) * cost[a->p.port];
    if (a->p.freight) {
        if (key == SDLK_BACKSPACE) {
            pay(a, bill);
            if (a->cruising)
                a->market.cargo = 0;
            a->p.freight = 0;
            a->column = 0;
            save_profile(a);
            notify(a, "積荷を返品しました");
        } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
            open_ops(a, 0);
        return;
    }
    switch (key) {
    case SDLK_UP:
    case SDLK_DOWN:
        a->cursor ^= 1;
        break;
    case SDLK_LEFT:
        if (a->column > 0)
            a->column--;
        break;
    case SDLK_RIGHT:
        if (a->column + 1 < capacity(a))
            a->column++;
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        if (a->p.credits < bill) {
            notify(a, "所持金が不足しています");
            return;
        }
        a->p.destination = route(a);
        a->p.freight = amount(a);
        a->p.credits -= bill;
        if (!a->cruising)
            a->mission = a->p.destination;
        save_profile(a);
        open_ops(a, 0);
        notify(a, "積載完了　出撃後に P で納品");
        break;
    }
}

static void centered(float x, float y, int size, Color c, const char *s) {
    text(x - measure(size, s) / 2, y, size, c, s);
}
void market_draw(App *a) {
    int home = a->p.port, to = route(a), units = amount(a);
    int bill = units * cost[home], sale = units * price(a, to);
    char linebuf[180];
    box(0, 0, 1600, 900, 0x020916cf);
    box(117, 85, 1366, 725, PANEL);
    text(163, 124, 37, WHITE, "軌道交易所");
    text(415, 138, 19, ICE, "HAVEN    /    FREIGHT EXCHANGE");
    snprintf(linebuf, sizeof linebuf, "納品 %d 回      %d CR", a->p.trips, a->p.credits);
    text(1435 - measure(23, linebuf), 132, 23, ICE, linebuf);
    box(165, 195, 1270, 1, 0x315169ff);
    box(165, 230, 602, 438, 0x0a1b30ff);
    const float x[] = {295, 591, 580}, y[] = {432, 319, 533};
    for (int i = 0; i < 5; i++)
        ring(466, 449, 35 + 43 * i, 1, 0x94bdff28);
    for (int i = 0; i < 3; i++)
        line(x[i], y[i], x[(i + 1) % 3], y[(i + 1) % 3], 1, 0x9cddff62);
    line(x[home], y[home], x[to], y[to], 2, ICE);
    float t = fmodf(a->time * .36f, 1);
    disk(x[home] * (1 - t) + x[to] * t, y[home] * (1 - t) + y[to] * t, 5, WHITE);
    for (int i = 0; i < 3; i++) {
        glow(x[i], y[i], 54, (tint[i] & 0xffffff00) | 86);
        disk(x[i], y[i], 23, tint[i]);
        disk(x[i] + 5, y[i] + 3, 19, 0x10243aff);
        if (i == to)
            ring(x[i], y[i], 33, 2, ICE);
        centered(x[i], y[i] + 40, 21, tint[i], port[i]);
        snprintf(linebuf, sizeof linebuf, "%d CR / 箱", price(a, i));
        centered(x[i], y[i] + 70, 18, DIM, i == home ? "現在地" : linebuf);
    }
    snprintf(linebuf, sizeof linebuf, "%s  発    /    %s", port[home], goods[home]);
    text(825, 237, 22, tint[home], linebuf);
    text(825, 283, 38, WHITE, port[to]);
    text(1120, 299, 21, DIM, client[to]);
    snprintf(linebuf, sizeof linebuf, "積荷    %d / %d 箱       仕入単価    %d CR", units, capacity(a),
             cost[home]);
    text(825, 365, 22, WHITE, linebuf);
    for (int i = 0; i < capacity(a); i++) {
        float w = 588.f / capacity(a);
        box(825 + w * i, 407, w - 4, 8, i < units ? ICE : 0x264366ff);
    }
    const char *labels[] = {"仕入費用", "納品額", "純利益"};
    int values[] = {-bill, sale, sale - bill};
    for (int i = 0; i < 3; i++) {
        text(825, 450 + i * 43, 22, DIM, labels[i]);
        snprintf(linebuf, sizeof linebuf, "%+d CR", values[i]);
        text(1415 - measure(23, linebuf), 450 + i * 43, 23, i ? ICE : SUN, linebuf);
    }
    text(825, 598, 19, WHITE, "出撃後 P で港へ誘導。104 m 以内で自動納品。");
    text(825, 633, 19, SUN, "未納品の積荷は撤退・撃墜・再出撃で失われます。");
    text(165, 698, 20, units >= 2 ? SUN : DIM,
         units >= 2 ? "２箱以上は海賊の標的。加速か護衛で妨害し、盗まれたら納品前"
                      "に撃破して奪還。"
                    : "昇格で積載量が増加。支援母船の配備でさらに２箱追加。");
    text(165, 757, 22, ICE,
         a->p.freight ? "積載済み     BACKSPACE  返品     ENTER  戻る"
                      : "上下  行先     左右  数量     ENTER  仕入れて出撃準備   "
                        "  ESC  戻る");
}

bool market_blocked(Vec from, Vec to) {
    Vec ray = sub(to, from);
    float d = fmaxf(.01f, dot(ray, ray));
    EACH_ROCK(i) {
        Vec delta = sub(rocks[i].p, from);
        float t = fminf(1, fmaxf(0, dot(delta, ray) / d));
        if (len(sub(delta, mul(ray, t))) < rocks[i].r * .91f)
            return true;
    }
    return false;
}

void market_start(App *a) {
    a->nav = 0;
    a->waypoint = haven[a->mission];
    a->market = (marketState){.carrier = {184, -79, 162}, .raider = -1, .previous = a->g.pos, .salvo = 2};
    if (a->p.freight > 0 && a->mission == a->p.destination) {
        a->market.cargo = a->p.freight;
        // Free flight has no cargo raids. Keep the invoice in the save until
        // delivery, so restarting a trip cannot discard paid goods.
        if (!a->cruising) {
            a->p.freight = 0;
            save_profile(a);
        }
        notify(a, "貨物積載中   P で港へ誘導");
    }
}
static void raid(App *a, float dt) {
    marketState *m = &a->market;
    Game *g = &a->g;
    if (!m->cargo)
        return;
    if (!m->raided && m->cargo >= 2 && g->time >= 1.65f) {
        float nearest = 385;
        for (int i = 0; i < g->unit_count; i++) {
            Unit *u = &g->units[i];
            if (u->kind || u->hp <= 0)
                continue;
            float d = dist(g->pos, u->pos);
            if (d < nearest) {
                nearest = d;
                m->raider = i;
            }
        }
        if (m->raider < 0)
            return;
        m->raided = true;
        m->lock = 2.4f;
        m->track = g->pos;
        m->drift = g->vel;
        notify(a, "海賊が積荷を捕捉   急加速で回避");
        return;
    }
    if (m->raider < 0)
        return;
    if (m->raider >= g->unit_count || g->units[m->raider].hp <= 0) {
        if (m->stolen)
            m->cargo++;
        notify(a, m->stolen ? "貨物を奪還しました" : "貨物を守り切りました");
        m->raider = -1;
        m->stolen = false;
        return;
    }
    if (m->stolen)
        return;
    Vec thief = g->units[m->raider].pos;
    m->track = add(m->track, mul(m->drift, dt));
    m->lock -= dt;
    bool guard = g->order_active > 0 ? g->order == 0 : g->formation == 1;
    bool wing = false;
    if (guard)
        for (int i = 0; i < g->unit_count; i++)
            if (g->units[i].kind == 2 && g->units[i].hp > 0) {
                wing = true;
                break;
            }
    m->cover = wing ? m->cover + dt : 0;
    if (m->cover >= .5f || dist(m->track, g->pos) > 54 || dist(thief, g->pos) > 485 ||
        market_blocked(thief, g->pos) || g->cold || g->stasis[m->raider] > 0) {
        m->raider = -1;
        notify(a, "捕捉解除   積荷は無事です");
    } else if (m->lock <= 0) {
        m->stolen = true;
        m->cargo--;
        g->target = m->raider;
        notify(a, "貨物１箱を奪われました   標的を撃破して奪還");
    }
}

static void carrier(App *a, float dt) {
    marketState *m = &a->market;
    Game *g = &a->g;
    if (!a->p.carrier)
        return;
    if (a->nav != 2) {
        Vec desired = add(g->pos, (Vec){165, -68, -94});
        if (!a->cruising && len(desired) > 1280)
            desired = mul(desired, 1280 / len(desired));
        Vec travel = sub(desired, m->carrier);
        m->carrier = add(m->carrier, mul(travel, fminf(1, 74 * dt / fmaxf(.1f, len(travel)))));
    } else if (dist(m->carrier, g->pos) < 52) {
        a->nav = 0;
        if (m->refit <= 0) {
            m->refit = 24;
            g->energy = g->boost = 100;
            g->drive_cd = g->fire_cd = 0;
            if (g->warp_cd <= 7)
                g->warp_cd = 0;
            notify(a, "支援母船  補給完了");
        } else
            notify(a, "支援母船  再補給の準備中");
    }
    m->salvo -= dt;
    if (m->salvo <= 0) {
        int victim = -1;
        float nearest = 530;
        for (int i = 0; i < g->unit_count; i++) {
            Unit *u = &g->units[i];
            if (u->kind > 1 || u->hp <= 0)
                continue;
            float d = dist(m->carrier, u->pos);
            if (d < nearest && !market_blocked(m->carrier, u->pos)) {
                nearest = d;
                victim = i;
            }
        }
        m->salvo = victim < 0 ? .24f : 2.4f;
        if (victim >= 0)
            damage_unit(g, victim, 17);
    }
}

static void impact(App *a) {
    marketState *m = &a->market;
    Game *g = &a->g;
    EACH_ROCK(i) {
        Vec outward = sub(g->pos, rocks[i].p);
        float d = len(outward), r = rocks[i].r + 4;
        if (d >= r)
            continue;
        Vec n = d > .001f ? mul(outward, 1 / d) : (Vec){0, 1, 0};
        float v = dot(n, g->vel);
        g->pos = add(rocks[i].p, mul(n, r));
        if (v < 0)
            g->vel = sub(g->vel, mul(n, 1.42f * v));
        if (g->hyper > 0) {
            step_game(g, (Input){.action = 4}, 0);
            warp_exit(a, WAKE_FORCED);
        }
        if (m->bump > 0)
            continue;
        float harm = fminf(32, 5 + fabsf(v) * .1f);
        hull_damage(g, fmaxf(0, harm - g->shield));
        g->shield = fmaxf(0, g->shield - harm);
        g->quiet = 3.7f;
        g->hurt = 1;
        m->bump = 1;
        if (g->hp <= 0)
            g->status = 2;
        notify(a, "小惑星に衝突");
    }
}

// Blend out cross-track drift only inside the lit inbound funnel. Keep the
// pilot's attitude and never accelerate a slow approach to the speed limit.
static void trim_inbound(Game *g, Vec axis, Vec lateral, float gap, float dt) {
    const float offset = len(lateral);
    float proximity = SDL_clamp((285 - gap) / 135, 0, 1);
    float center = SDL_clamp((42 + .12f * gap - offset) / 18, 0, 1);
    float blend = 1 - expf(-10 * dt * proximity * proximity * (3 - 2 * proximity) * center);
    float along = dot(g->vel, axis);
    float cap = 84 + .48f * fmaxf(0, gap - 100);
    Vec goal = mul(axis, fminf(along, cap));
    goal = sub(goal, mul(lateral, fminf(1.8f, 42 / fmaxf(1, offset))));
    g->vel = add(g->vel, mul(sub(goal, g->vel), blend));
}

void market_tick(App *a, Input in, float dt) {
    bool piloted = in.throttle > .1f && a->nav == 0;
    marketState *m = &a->market;
    Game *g = &a->g;
    if (g->hp <= 0 || g->status == 2)
        return;
    int s = a->mission;
    m->bump -= dt;
    m->repair -= dt;
    m->refit -= dt;
    m->passage -= dt;
    bool completed = g->status == 1 || (a->mode == 2 && a->battle.waiting);
    if (!completed) {
        if (!a->cruising || !g->hyper)
            impact(a);
        if (g->hp <= 0)
            return;
        carrier(a, dt);
    }
    // Contracts retain their kill allowance. In free flight only recovered
    // material is saleable; the patrol bounty is paid independently.
    if (!a->cruising)
        m->salvage += g->kills > m->kills ? g->kills - m->kills : 0;
    m->kills = g->kills;
    Vec rel = sub(g->pos, haven[s]);
    bool docked = !g->hyper && len(rel) < 104 && (!m->approach || m->final_leg);
    if (m->approach && (a->nav != 1 || g->hyper > 0 || a->spool > 0 || completed || a->interdict.left > 0))
        m->approach = false;
    // Capture the inbound corridor, not transverse fly-bys or a departure.
    Vec axis = mul(haven[s], 1 / len(haven[s]));
    float gap = -dot(rel, axis);
    Vec lateral = add(rel, mul(axis, gap));
    Vec fwd = {sinf(g->yaw) * cosf(g->pitch), sinf(g->pitch), cosf(g->yaw) * cosf(g->pitch)};
    float along = dot(g->vel, axis);
    bool manual = !m->approach && piloted && !completed && !g->hyper && !a->spool &&
                  a->interdict.left <= 0 && !a->walk.active && !in.brake && !in.boost && !in.track &&
                  !g->assist && !g->pivot && fabsf(in.strafe) < .1f && fabsf(in.climb) < .1f &&
                  gap > 25 && gap < 285 && dot(fwd, axis) > .9f && along > 1 &&
                  along > .75f * len(g->vel) && dist(g->pos, m->previous) < 35;
    m->trim = manual && len(lateral) < 42 + .12f * gap;
    if (m->trim) {
        trim_inbound(g, axis, lateral, gap, dt);
        if (docked && gap < 101 && len(lateral) < 23)
            m->approach = true;
    }
    if (docked && m->approach) {
        m->capture_pos = g->pos;
        m->clamp_time = .001f;
        a->cinematic = a->free_look = a->front_view = a->aft_view = a->crew.orders = false;
        audio_event(SOUND_RETRACT);
    }
    if (!docked && !a->cruising)
        raid(a, dt);
    if (docked) {
        if (a->nav == 1)
            a->nav = 0;
        if (m->repair <= 0 && (g->hp < 100 || g->shield < 100 || g->boost < 93 || g->heat > 15)) {
            g->hp = fminf(100, g->hp + 32);
            g->shield = g->boost = 100;
            g->heat = 0;
            m->repair = 18;
            notify(a, "港で修理・充填完了");
        }
        // The ring plane faces the sector entry. Reject teleport crossings.
        Vec last = sub(m->previous, haven[s]);
        if (m->passage <= 0 && dot(last, haven[s]) != 0 && dot(last, haven[s]) * dot(rel, haven[s]) <= 0 &&
            len(rel) < 30 && dist(m->previous, g->pos) < 80) {
            m->passage = 30;
            m->boost = 12;
            notify(a, bonus[s]);
        }
    }
    if (m->boost > 0) {
        float t = fminf(dt, m->boost);
        m->boost -= t;
        if (s == 0)
            g->heat = fmaxf(0, g->heat - 32 * t);
        if (s == 1)
            g->boost = fminf(100, g->boost + 30 * t);
        if (s == 2)
            g->energy = fminf(100, g->energy + 14 * t);
    }
    m->previous = g->pos;
    if (docked || completed) {
        int revenue = m->salvage * (10 + grade(a));
        if (!docked)
            revenue = (revenue * 5 + 2) / 4;
        m->salvage = 0;
        for (int i = 0; i < 3; ++i)
            a->recovery.goods[i] = 0;
        if (docked && m->cargo && (!a->cruising || s == a->p.destination)) {
            revenue += price(a, s) * m->cargo;
            if (a->cruising)
                a->p.freight = 0;
            m->cargo = 0;
            m->raider = -1;
            a->p.port = s;
            journal_delivered(a);
            if (a->p.trips < 9999999)
                a->p.trips++;
            for (int i = 0; i < 3; i++)
                a->p.prices[i] = demand[(a->p.trips % 3 + i) % 3];
        }
        if (revenue) {
            pay(a, revenue);
            m->banked += revenue;
            char msg[96];
            snprintf(msg, sizeof msg, "%s   +%d CR", docked ? "港で売却" : "回収品精算", revenue);
            notify(a, msg);
            save_profile(a);
        }
    }
}

static void rock(float x, float y, float r, int seed) {
    float lx = x, ly = y;
    for (int j = 0; j <= 11; j++) {
        int i = j % 11;
        float a = i * .5712f + seed;
        float radius = r * (.9f + .13f * sinf(i * 11.36f + seed));
        float px = x + radius * cosf(a), py = y + radius * sinf(a);
        if (j) {
            float light = (ly + py - y * 2 + .35f * (px + lx - x * 2)) / r;
            Color c = light < -1.55f ? 0x888b9bff
                      : light < -.6f ? 0x535a70ff
                      : light < .65f ? 0x373948ff
                                     : 0x171f2fff;
            tri(lx, ly, px, py, x + r * .31f, y + r * .18f, c);
            if (light < -.65f)
                line(lx, ly, px, py, 1.3f, 0xb8b4ccff);
        }
        lx = px;
        ly = py;
    }
    disk(x - .21f * r, y + .13f * r, .19f * r, 0x06162870);
    disk(x + .13f * r, y - .52f * r, .1f * r, 0x06162866);
}
void market_field(App *a) {
    Game *g = &a->g;
    float x, y, z;
    EACH_ROCK(i) {
        if (!project(g, rocks[i].p, &x, &y, &z))
            continue;
        float r = fminf(640, rocks[i].r * g->focal / z);
        if (x < -r || x > 1600 + r || y < -r || y > 900 + r)
            continue;
        rock(x, y, r, i);
    }
    marketState *m = &a->market;
    if (a->p.structures) {
        room_begin_space(a);
        habitat_draw(a, haven[a->mission], m->passage > 0 ? DIM : tint[a->mission]);
        room_end();
    } else if (project(g, haven[a->mission], &x, &y, &z) && z > 25) {
        float r = g->focal * 46 / z;
        Color light = m->passage > 0 ? DIM : tint[a->mission];
        for (int j = -1; j <= 1; j += 2) {
            line(x, y + r * .86f, x + j * 1.63f * r, y + r * .86f, 3, 0x92a2baff);
            for (int k = 0; k < 3; k++) {
                float px = x + j * r * (1.28f + .24f * k);
                box(px - .1f * r, y + .31f * r, .2f * r, 1.12f * r, 0x62758dff);
                for (int i = 0; i < 6; i++)
                    box(px - .09f * r, y + (.33f + i * .18f) * r, .18f * r, .15f * r, 0x143c69ff);
            }
        }
        ring(x, y, r, .21f * r, 0x374a64ff);
        ring(x, y, r * .94f, 2, light);
        ring(x, y, r * .73f, 2, light);
        for (int i = 0; i < 16; i++) {
            float t = i * .392699f + g->time * .13f;
            float dx = cosf(t) * r, dy = sinf(t) * r;
            line(x + dx * .78f, y + dy * .78f, x + dx * 1.13f, y + dy * 1.13f, r * .09f,
                 i % 2 ? 0xa4b5cdff : 0xea903aff);
            glow(x + dx * 1.13f, y + dy * 1.13f, .1f * r, light);
        }
    }
    if (a->p.carrier && project(g, m->carrier, &x, &y, &z) && z > 16)
        capital_ship(x, y, fminf(755, g->focal * 156 / z), .73f - g->yaw, -g->pitch, -g->bank, 3, .26f,
                     g->time);
}

static void beacon(App *a, Vec p, const char *name, Color c, bool active) {
    Game *g = &a->g;
    float x, y, z;
    bool inside = project(g, p, &x, &y, &z) && x > 138 && x < 1462 && y > 170 && y < 700;
    if (!inside) {
        if (!active)
            return;
        Vec d = sub(p, g->pos);
        float t = atan2f(d.x, d.z) - g->yaw;
        float h = atan2f(d.y, hypotf(d.x, d.z)) - g->pitch;
        float ang = atan2f(-h, atan2f(sinf(t), cosf(t)));
        x = 800 + 500 * cosf(ang);
        y = 450 + 205 * sinf(ang);
        for (int i = -1; i <= 1; i += 2)
            line(x, y, x - 17 * cosf(ang + i * .6f), y - 17 * sinf(ang + i * .6f), 3, c);
    } else if (active)
        ring(x, y, 19, 2, c);
    char b[95];
    snprintf(b, sizeof b, "%s   %d m", name, (int)dist(g->pos, p));
    float w = measure(17, b);
    box(x - w * .5f - 6, y + 24, w + 12, 24, PANEL);
    centered(x, y + 26, 17, c, b);
}
void market_hud(App *a) {
    marketState *m = &a->market;
    Game *g = &a->g;
    int s = a->mission;
    if (m->moored || m->outbound || m->clamp_time)
        return;
    beacon(a, haven[s], "HAVEN", tint[s], a->nav == 1);
    if (a->p.carrier)
        beacon(a, m->carrier, "AEGIS", ICE, a->nav == 2);
    if (a->console.travel[0] || a->console.travel[1])
        return;
    if (a->p.view == 1 && a->p.detailed) {
        char line[96];
        snprintf(line, sizeof line, "P   HAVEN   %.0f m    /    %d CR", dist(g->pos, haven[s]), m->banked);
        box(1210, 555, 338, 37, PANEL);
        text(1222, 562, 17, tint[s], line);
        return;
    }
    char b[160], status[64];
    box(1010, 772, 554, 104, PANEL);
    box(1010, 772, 3, 104, tint[s]);
    snprintf(b, sizeof b, "P   %s港   %d m      回収 %d      精算 %d CR", port[s],
             (int)dist(g->pos, haven[s]), m->salvage, m->banked);
    text(1030, 782, 19, tint[s], b);
    if (m->raider >= 0 && m->raider < g->unit_count) {
        beacon(a, g->units[m->raider].pos, "海賊", SUN, true);
        if (m->stolen)
            snprintf(b, sizeof b, "積荷を奪還   納品前に海賊を撃破");
        else
            snprintf(b, sizeof b, "海賊の捕捉   %.1f 秒   加速または護衛で回避", m->lock);
    } else if (m->cargo)
        snprintf(b, sizeof b, "%s   %d 箱     港で %d CR", goods[a->p.port], m->cargo,
                 m->cargo * price(a, s));
    else if (m->boost > 0)
        snprintf(b, sizeof b, "%s   %.1f 秒", bonus[s], m->boost);
    else
        snprintf(b, sizeof b, "港のリングを通過すると %s", bonus[s]);
    text(1030, 812, 19, m->cargo ? SUN : WHITE, b);
    snprintf(status, sizeof status, "O   母船   %d m   待機 %d 秒", (int)dist(g->pos, m->carrier),
             (int)ceilf(fmaxf(0, m->refit)));
    snprintf(b, sizeof b, "修理待機 %d 秒     %s", (int)ceilf(fmaxf(0, m->repair)),
             a->p.carrier ? status : "誘導中に再入力で解除");
    text(1030, 842, 18, DIM, b);
}

static int cruise_freight_test(Profile invoice) {
    App a = {.preview = true, .p = invoice};
    free_flight(&a);
    free_flight(&a); // Restart before reaching HAVEN.
    if (a.market.cargo != 2 || a.p.freight != 2 || a.p.port || a.p.credits || a.mission != 1)
        return 1;

    // Restore only persistent state, then take the chart route to the buyer.
    Profile saved = a.p;
    a.page = HUB;
    open_ops(&a, 3);
    market_key(&a, SDLK_BACKSPACE);
    if (a.p.freight || a.market.cargo || a.p.credits != 2 * cost[0])
        return 1;
    a = (App){.preview = true, .p = saved, .cruising = true};
    open_ops(&a, 7);
    depart(&a, 2);
    if (a.op != 7)
        return 1;
    depart(&a, 1);
    passage_tick(&a, 10);
    if (!a.cruising || a.op || a.p.port || a.market.cargo != 2 || a.p.freight != 2)
        return 1;
    int proceeds = 2 * price(&a, 1);
    a.g.pos = haven[1];
    market_tick(&a, (Input){0}, .1f);
    market_tick(&a, (Input){0}, .1f);
    if (a.p.credits != proceeds || a.p.port != 1 || a.p.trips != 1 || a.p.freight || a.market.cargo)
        return 1;
    free_flight(&a);
    a.g.pos = haven[1];
    market_tick(&a, (Input){0}, .1f);
    return a.p.credits != proceeds || a.p.trips != 1 || a.market.cargo;
}

static int manual_entry_test(void) {
    App a = {.preview = true, .cruising = true};
    Game *g = &a.g;
    Vec axis = mul(haven[0], 1 / len(haven[0]));
    Vec side = {axis.z, 0, -axis.x};
    for (int mode = 0; mode < 4; mode++) {
        start_game(g, 0, 3);
        g->realistic = mode / 2;
        g->inertia = mode % 2;
        align_bay(&a, 1);
        g->yaw += .14f;
        g->pos = add(sub(haven[0], mul(axis, 215)), mul(side, 26));
        g->vel = add(mul(axis, 187), mul(side, 47));
        a.market = (marketState){.previous = g->pos};
        Input in = {.throttle = 1};
        for (int j = 0; j < 180 && !a.market.clamp_time; j++) {
            step_game(g, in, 1.f / 60);
            market_tick(&a, in, 1.f / 60);
        }
        if (!a.market.clamp_time || len(g->vel) > 125 || fabsf(dot(g->vel, side)) > 30)
            return 1;
    }
    g->pos = sub(haven[0], mul(axis, 90));
    a.market = (marketState){.previous = g->pos};
    for (int j = 0; j < 4; j++) {
        Vec before = g->vel = add(mul(axis, 120), mul(side, j == 0 ? 200 : 20));
        market_tick(&a, (Input){.throttle = j != 1, .boost = j == 2, .brake = j == 3}, 1.f / 60);
        if (a.market.trim || a.market.clamp_time || dist(before, g->vel) > .01f)
            return 1;
    }
    return 0;
}

static int guided_entry_test(void) {
    for (int i = 0; i < 9; i++) {
        App a = {.preview = true};
        load_profile(&a);
        int s = a.p.port = i % 3;
        free_flight(&a);
        Vec axis = mul(haven[s], 1 / len(haven[s]));
        Vec side = {axis.z, 0, -axis.x};
        a.g.pos = add(haven[s], i < 3 ? mul(axis, 450) : i < 6 ? mul(side, 450) : mul(axis, -450));
        berth_request(&a);
        for (int j = 0; j < 600 && !a.market.clamp_time; j++)
            simulate(&a, (Input){0}, .05f);
        Vec rel = sub(a.market.capture_pos, haven[s]);
        float gap = -dot(rel, axis);
        if (!a.market.clamp_time || gap < 95 || len(add(rel, mul(axis, gap))) > 5) {
            fprintf(stderr, "Dock approach %d gap %.2f distance %.2f\n", i, gap, dist(a.g.pos, haven[s]));
            return 1;
        }
    }
    return 0;
}

int market_test(void) {
    if (manual_entry_test() || guided_entry_test())
        return 1;
    App a = {.preview = true};
    load_profile(&a);
    a.op = 3;
    a.p.credits = 69;
    market_key(&a, SDLK_RIGHT);
    market_key(&a, SDLK_RETURN);
    if (a.p.credits != 69 || a.p.freight)
        return 1;
    a.p.credits = 70;
    market_key(&a, SDLK_RETURN);
    if (a.p.credits || a.p.freight != 2 || a.p.destination != 1)
        return 1;
    if (cruise_freight_test(a.p))
        return 1;
    a.page = FLIGHT;
    Game *g = &a.g;
    start_game(g, 0, 1);
    market_start(&a);
    if (a.market.cargo != 2 || a.p.freight)
        return 1;
    g->time = 2;
    g->vel = (Vec){0};
    for (int i = 0; i < 27; i++)
        market_tick(&a, (Input){0}, .1f);
    if (!a.market.stolen || a.market.cargo != 1 || a.market.raider < 0)
        return 1;
    g->units[a.market.raider].hp = 0;
    market_tick(&a, (Input){0}, .1f);
    if (a.market.cargo != 2)
        return 1;
    market_key(&a, SDLK_p);
    if (a.nav != 1)
        return 1;
    g->pos = a.waypoint;
    g->hp = 36;
    g->kills = 2;
    market_tick(&a, (Input){0}, .1f);
    market_tick(&a, (Input){0}, .1f);
    if (a.nav || a.p.trips != 1 || a.p.port != 1 || a.p.credits != 174 || a.market.cargo || g->hp != 68)
        return 1;
    a.p.carrier = 1;
    market_key(&a, SDLK_o);
    g->pos = a.waypoint;
    g->energy = 3;
    market_tick(&a, (Input){0}, .1f);
    if (a.nav || g->energy != 100)
        return 1;
    g->pos = rocks[0].p;
    market_tick(&a, (Input){0}, .1f);
    if (g->shield >= 100 || !market_blocked((Vec){0}, rocks[0].p))
        return 1;
    return 0;
}
