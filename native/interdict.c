#include "ops.h"
#include <math.h>
#include <stdio.h>

// The first jump out leaves a trace. A pirate sends a boarding capsule
// along it and must maintain the link until touchdown.
static const float window = 6.f, radius = 170.f;
static float gap(Vec a, Vec b) { return hypotf(hypotf(a.x - b.x, a.z - b.z), a.y - b.y); }

static int boarder(const App *a) {
    const Game *g = &a->g;
    int best = -1;
    float range = INFINITY;
    for (int i = 1; i < g->unit_count; i++) {
        const Unit *u = &g->units[i];
        if (u->kind > 1 || u->hp <= 0)
            continue;
        // Prefer a separate pirate so the pilot can still scan the bounty.
        float d = gap(u->pos, g->units[0].pos) + (i == a->bounty.target ? 4000.f : 0.f);
        if (d < range) {
            best = i;
            range = d;
        }
    }
    return best;
}

// The Ring–Umbra lane crosses a pirate patrol. Meridian is a longer, safe
// detour. Distances to both ports remain continuous across a zone rebase.
// "returning" is the carrier recall flag in missions. Free flight uses
// it to distinguish an incoming FTL interception from a sublight patrol.
static const float warning_time = 5.f, jammer_time = 2.f;
// Reinforcements scale with deployed wings, not hangar inventory. Reserve
// the count at warning time so the preview and bounty match the encounter.
static int patrol_size(const App *a, bool roaming) {
    int level = SDL_clamp(a->g.difficulty, 0, 4);
    int escorts = SDL_max(0, a->deployed - 2);
    if (!roaming)
        return 2 + level / 2 + SDL_min(8, escorts / 6);
    int locals = a->mission == 2 ? 5 : 3;
    return SDL_min(32, locals + level - 1 + a->interdict.wave + (escorts + 3) / 4);
}

static void patrol_arrive(App *a) {
    Game *g = &a->g;
    interdictState *s = &a->interdict;
    s->pirate = g->unit_count;
    s->raiders = s->incoming ? s->incoming : patrol_size(a, false);
    s->incoming = 0;
    float sy = sinf(g->yaw), cy = cosf(g->yaw), sp = sinf(g->pitch), cp = cosf(g->pitch);
    for (int i = 0; i < s->raiders; i++) {
        int slot = g->unit_count++;
        bool jammer = s->returning && i == 0;
        bool heavy = jammer || (s->roaming ? i % (s->region == 2 ? 3 : 4) == 0 : i % 4 == 2);
        float ahead = 315 + 55 * i, side = i == 0 ? 45 : i == 1 ? -96 : 158, lift = 16 - 23 * i;
        if (s->roaming || i >= 3) {
            // Rotate a spread of ships about the actual flight axis. A new
            // wing arrives from a different bearing even if the pilot parks.
            float angle = i * 2.399963f + s->wave * 1.17f;
            float reach = 58 + 52 * sqrtf((float)i);
            side = reach * cosf(angle);
            lift = reach * sinf(angle);
            ahead = 305 + 39 * (i % 4);
        }
        Vec at = {g->pos.x + sy * cp * ahead + cy * side, g->pos.y + sp * ahead + lift,
                  g->pos.z + cy * cp * ahead - sy * side};
        if (s->roaming || i >= 3) {
            at.x -= sy * sp * lift;
            at.y += (cp - 1) * lift;
            at.z -= cy * sp * lift;
        }
        // The jammer emerges 43 m off the bow. The drive controller
        // handles the gravity well, braking and cooldown on this frame.
        if (jammer)
            at = (Vec){g->pos.x + sy * cp * 40 + cy * 16, g->pos.y + sp * 40,
                       g->pos.z + cy * cp * 40 - sy * 16};
        float shield = heavy ? (g->difficulty == 4 ? 45 : 35) : 0;
        if (s->roaming && !heavy)
            shield = s->region == 2 ? 20 : 10;
        int rank = s->roaming ? s->wave : 0;
        shield += rank * (heavy ? 5 : 3);
        g->units[slot] = (Unit){.kind = heavy, .hp = 100 + rank * 8, .shield = shield, .pos = at, .victim = -1};
        g->stasis[slot] = a->arsenal.skim[slot] = 0;
        a->attitude[slot] = (struct Attitude){.yaw = g->yaw + 3.14159265f, .pitch = -g->pitch, .power = .7f};
    }
    g->target = s->pirate;
    notify(a, english ? "Pirates inbound   /   Intercept available" : "宙賊接近   /   迎撃可能");
    audio_event(SOUND_DEPLOY);
}

static void patrol_end(App *a, bool cleared) {
    Game *g = &a->g;
    interdictState *s = &a->interdict;
    if (!s->warning) {
        // Free flight has no other hostile spawns. Preserve the escort prefix.
        g->unit_count = s->pirate;
        g->target = g->victim = -1;
        g->bolt_count = 0;
        s->raiders = 0;
    }
    if (s->roaming && cleared)
        s->wave = SDL_min(10, s->wave + 1);
    s->regroup = s->region == 2 ? 16 : 38;
    s->roaming = s->returning = false;
    s->incoming = 0;
    s->warning = s->breakaway = 0;
    if (!cleared) {
        notify(a, english ? "Pirates lost contact" : "宙賊の追跡を回避");
        return;
    }
    int reward = SDL_min(9999999 - a->p.credits, s->bounty);
    a->p.credits += reward;
    save_profile(a);
    char msg[96];
    snprintf(msg, sizeof msg, english ? "Pirate patrol cleared   +%d CR" : "宙賊部隊を撃退   +%d CR", reward);
    notify(a, msg);
    audio_event(1);
}

static void patrol_tick(App *a, Input in, float dt) {
    Game *g = &a->g;
    interdictState *s = &a->interdict;
    if (a->op || g->status || g->hp <= 0 || dt <= 0)
        return;
    float ring_port = voyage_range(a, 1), umbra = voyage_range(a, 2);
    float port = fminf(fminf(ring_port, umbra), voyage_range(a, 0));
    bool safe = a->market.approach || a->market.moored || a->market.outbound ||
                a->market.clamp_time || a->p.freight || a->market.cargo ||
                a->nav == 1 || (s->roaming && a->nav);
    if (s->raiders) {
        float nearest = INFINITY;
        s->raiders = 0;
        for (int i = s->pirate; i < g->unit_count; i++) {
            if (g->units[i].hp <= 0)
                continue;
            s->raiders++;
            nearest = fminf(nearest, gap(g->units[i].pos, g->pos));
        }
        if (s->returning && g->units[s->pirate].hp <= 0)
            s->returning = false;
        if (!s->raiders || nearest > 950 || port < (s->roaming ? 400 : 1700) || g->hyper > 0 || safe)
            patrol_end(a, !s->raiders);
        return;
    }
    if (s->warning > 0) {
        if (s->returning && g->hyper <= 0) {
            // Early disengagement avoids the close intercept but leaves
            // a sublight pursuit. Give the pilot time to break away.
            s->returning = false;
            s->warning = fmaxf(1.5f, s->warning);
        }
        s->breakaway = !s->returning && in.boost && g->boost > 0 ? s->breakaway + dt : 0;
        if (s->breakaway >= .999f || (!s->returning && g->hyper > 0) ||
            port < (s->roaming ? 520 : 2600) || safe) {
            patrol_end(a, false);
            return;
        }
        s->warning = fmaxf(0, s->warning - dt);
        if (s->warning < .0001f) {
            s->warning = 0;
            patrol_arrive(a);
        }
        return;
    }
    // Preserve the single Ring–Umbra lane encounter, including the
    // dedicated FTL warning. Roaming waves never replace that interception.
    if (port < 1100)
        s->triggered = false;
    if (s->region != a->mission || port < 520) {
        s->region = a->mission;
        s->wave = 0;
        s->exposed = 0;
    }
    s->regroup = fmaxf(0, s->regroup - dt);
    if (safe || port < 520)
        return;
    bool lane = !s->triggered && port >= 3200 && ring_port + umbra <= 13300;
    if (!lane) {
        if (!s->region || a->nav || g->hyper || a->spool || a->voyage.holding)
            return;
        s->exposed += dt;
        if (s->regroup > 0 || s->exposed < (s->region == 2 ? 8 : 20))
            return;
    }
    int count = patrol_size(a, !lane);
    if (g->unit_count > (int)SDL_arraysize(g->units) - count)
        return;
    if (lane)
        s->triggered = true;
    s->incoming = count;
    s->roaming = !lane;
    s->returning = g->hyper > 0;
    s->warning = s->returning ? jammer_time : warning_time;
    s->bounty = lane ? 150 + 40 * g->difficulty + 20 * SDL_max(0, count - 3)
                     : 75 + count * ((s->region == 2 ? 60 : 45) + 8 * s->wave);
    const char *contact = s->region == 2 ? (english ? "Umbra   /   Pirate squadron" : "アンブラ   /   宙賊艦隊接近")
                                         : (english ? "Ring   /   Pirate patrol" : "リング   /   宙賊巡回隊接近");
    notify(a, !lane ? contact
              : s->returning
                  ? (english ? "FTL interdiction   /   H to brake" : "超光速妨害を検知   /   H で減速")
                  : (english ? "Pirate signal   /   Ring–Umbra" : "リング・アンブラ航路に宙賊反応"));
    audio_event(SOUND_PRESSURE);
}

static void patrol_hud(const App *a) {
    const interdictState *s = &a->interdict;
    if ((!s->raiders && !s->warning) || a->crew.orders || a->g.status || a->page != FLIGHT)
        return;
    char headline[120];
    if (s->warning && s->returning)
        snprintf(headline, sizeof headline,
                 english ? "FTL INTERDICTION   %.1fs     /     %d CR"
                         : "宙賊の重力干渉まで %.1f 秒    /    %d CR",
                 s->warning, s->bounty);
    else if (s->roaming && !s->warning)
        snprintf(headline, sizeof headline,
                 english ? "WAVE %02d    /    %d pirates    /    %d CR"
                         : "第 %02d 波    /    宙賊 残り %d 機    /    %d CR",
                 s->wave + 1, s->raiders, s->bounty);
    else if (s->warning)
        snprintf(headline, sizeof headline,
                 english ? "PIRATES   %d ships   /   %.1fs   /   %d CR"
                         : "宙賊接近   %d 機   /   %.1f 秒   /   %d CR",
                 s->incoming, s->warning, s->bounty);
    else
        snprintf(headline, sizeof headline,
                 english ? "PIRATES   %d remaining     /     %d CR"
                         : "宙賊部隊   残り %d 機     /     討伐報酬 %d CR",
                 s->raiders, s->bounty);
    const char *hint = a->walk.active ? (english ? "H   FTL escape      F10   Take helm"
                                                 : "H   超光速で離脱     F10   操縦席へ")
                       : s->warning   ? (english ? "Hold SHIFT for 1s to evade    /    H   FTL"
                                                 : "SHIFT 1秒長押しで回避     /     H   超光速")
                                      : (english ? "Break contact at 950 m    /    H   FTL"
                                                 : "950 m 離れると追跡解除     /     H   超光速");
    if (s->returning)
        hint = s->warning ? (english ? "H   Brake before the jammer closes" : "H   妨害艦が接近する前に減速")
                          : (english ? "Jammer present   /   Break away or intercept"
                                     : "妨害艦を確認   /   距離を取るか迎撃");
    if (a->voyage.pending == FTL_RESUME)
        hint = english ? "FTL resumes after contact   /   H to cancel" : "離脱後に超光速再開   /   H で取消";
    float x = 548, y = a->walk.active || a->console.travel[2] > 0 ? 60 : 232;
    box(x, y, 504, 65, 0x190f1bef);
    box(x, y, 3, 65, 0xff835fff);
    text(x + 18, y + 6, 19, 0xffb177ff, headline);
    text(x + 18, y + 34, 16, 0xf6f7ffff, hint);
    if (s->warning)
        box(x, y + 63, 504 * s->warning / (s->returning ? jammer_time : warning_time), 2, 0xff835fff);
    if (s->breakaway)
        box(x, y + 63, 504 * s->breakaway, 2, 0x79f6f3ff);
}

void interdict_tick(App *a, Input in, float dt) {
    if (a->cruising) {
        patrol_tick(a, in, dt);
        return;
    }
    Game *g = &a->g;
    interdictState *s = &a->interdict;
    Unit *carrier = &g->units[0];
    if (a->mode || a->mission != 2 || g->status || g->unit_count < 2 || carrier->kind != 4 ||
        carrier->hp <= 0 || g->hp <= 0)
        return;
    if (!s->triggered && g->warp_cd > 9.f) {
        s->triggered = true;
        s->pirate = boarder(a);
        if (s->pirate < 0)
            return;
        s->left = window;
        if (!a->preview)
            audio_event(0);
    }
    if (s->left <= 0)
        return;
    bool close = gap(g->pos, carrier->pos) <= radius;
    // Keyboard commands can be applied as zero-time steps before simulate().
    // Confirm the jump at the anchor, not just a key press or timer expiry.
    bool recalled = s->returning && g->warp_cd <= 7.f && gap(g->pos, g->anchor) < 8.f;
    bool stopped = g->units[s->pirate].hp <= 0 || (recalled && close);
    s->returning = g->warp_cd > 7.f;
    s->left -= dt;
    if (!stopped && s->left > .0001f)
        return;
    s->left = 0;
    if (stopped || close) {
        carrier->shield += 25;
        notify(a, english ? "Boarding repelled    /    Carrier shield +25"
                          : "強襲阻止    /    母船シールド +25");
        if (!a->preview)
            audio_event(1);
    } else {
        float loss = fminf(25.f, fmaxf(0.f, carrier->hp - 1.f));
        carrier->hp -= loss;
        carrier->flash = 1;
        char msg[128];
        snprintf(msg, sizeof msg,
                 english ? "Boarding breach    /    Carrier hull -%.0f"
                         : "強襲艇が侵入    /    母船耐久 -%.0f",
                 loss);
        notify(a, msg);
    }
}

static int tabs(const Game *g, int target) {
    int steps = 0;
    for (int i = 1; i <= g->unit_count; i++) {
        int id = (g->target + i) % g->unit_count;
        const Unit *u = &g->units[id];
        if (u->hp > 0 && u->kind <= 1)
            steps++;
        if (id == target)
            break;
    }
    return steps;
}
void interdict_hud(App *a) {
    if (a->cruising) {
        patrol_hud(a);
        return;
    }
    const interdictState *s = &a->interdict;
    const Game *g = &a->g;
    if (s->left <= 0 || g->status || a->page != FLIGHT)
        return;
    const Unit *pirate = &g->units[s->pirate];
    if (pirate->hp <= 0)
        return;
    Vec carrier = g->units[0].pos;
    float distance = gap(g->pos, carrier);
    bool guard = distance <= radius;
    bool recall = g->warp_cd > 7.f && gap(g->anchor, carrier) <= radius;
    Color tone = guard ? 0x72f5dfff : 0xff8864ff;
    char title[128], hint[144], select[48];
    if (g->target == s->pirate)
        snprintf(select, sizeof select, "%s", english ? "LOCKED" : "捕捉中");
    else
        snprintf(select, sizeof select, "TAB x%d", tabs(g, s->pirate));
    snprintf(title, sizeof title,
             english ? "BOARDING   %.1fs     Carrier   %.0f m     %s"
                     : "母船強襲まで %.1f 秒    母船 %.0f m    %s",
             s->left, distance, select);
    const char *order = guard    ? (english ? "Hold within 170 m" : "母船の170 m圏内を維持")
                        : recall ? (english ? "G to recall now" : "G で母船へ帰還")
                                 : (english ? "Guard within 170 m" : "母船の170 m圏内へ");
    snprintf(hint, sizeof hint, english ? "%s  or destroy the marked pirate" : "%s、または赤印の海賊を撃破",
             order);
    box(530, 150, 540, 69, 0x041224f5);
    box(530, 215, 540 * s->left / window, 4, tone);
    text(548, 154, 20, tone, title);
    text(548, 185, 17, 0xe1f5ffff, hint);
    float x, y, z;
    if (project(g, pirate->pos, &x, &y, &z) && x > 38 && x < 1562 && y > 240 && y < 730) {
        float r = 32 + 3 * sinf(9 * g->time);
        for (int side = -1; side <= 1; side += 2)
            for (int dy = -1; dy <= 1; dy += 2)
                line(x + side * r, y, x + side * (r + 12), y + dy * 9, 3, 0xff6858ff);
    }
}

static int jammer_test(void) {
    for (int mode = 0; mode < 3; mode++) {
        App a = {.preview = true};
        load_profile(&a);
        a.p.port = 1;
        free_flight(&a);
        Game *g = &a.g;
        interdictState *s = &a.interdict;
        g->pos = (Vec){1150, 0, -4970};
        g->model = 1; // Smallest gravity coupling radius.
        g->hyper = mode == 2 ? 0 : 1;
        int escorts = g->unit_count;
        a.op = 7;
        patrol_tick(&a, (Input){0}, .1f);
        if (s->triggered || s->warning)
            return 1;
        a.op = 0;
        patrol_tick(&a, (Input){0}, .1f);
        if (mode == 2) {
            // A reactive jump from sublight still escapes the normal patrol.
            if (s->warning != warning_time || s->returning)
                return 1;
            g->hyper = 1;
            patrol_tick(&a, (Input){0}, .1f);
            if (s->warning || s->raiders)
                return 1;
            continue;
        }
        if (s->warning != jammer_time || !s->returning)
            return 1;
        for (int i = 0; i < 19; i++)
            patrol_tick(&a, (Input){.boost = 1}, .1f);
        if (!s->warning || s->raiders || g->unit_count != escorts)
            return 1;
        if (mode == 1) {
            ftl_key(&a);
            for (int i = 0; i < 11; i++)
                patrol_tick(&a, (Input){.boost = 1}, .1f);
            if (s->warning || s->raiders || s->returning || g->hyper)
                return 1;
            continue;
        }
        patrol_tick(&a, (Input){0}, .1f);
        if (!s->raiders || s->warning || g->target != escorts || g->units[escorts].kind != 1 ||
            gap(g->pos, g->units[escorts].pos) >= 54)
            return 1;
        ftl_tick(&a, 0, false);
        if (g->hyper || !s->raiders)
            return 1;
    }
    return 0;
}

static int patrol_route_test(bool hyper) {
    for (int port = 1; port <= 2; port++) {
        App a = {.preview = true};
        load_profile(&a);
        a.p.port = port;
        free_flight(&a);
        voyage_key(&a, port == 1 ? SDLK_F15 : SDLK_F14);
        voyage_key(&a, SDLK_SEMICOLON);
        if (hyper)
            ftl_key(&a);
        bool warned = false, attacked = false, resumed = false;
        for (int i = 0; i < 1250 && !a.walk.docked; i++) {
            simulate(&a, (Input){0}, .1f);
            if (hyper && !warned && a.interdict.warning && a.interdict.warning != jammer_time)
                return 1;
            if (hyper && !attacked && a.interdict.raiders &&
                (a.g.hyper || !a.g.drive_cd || gap(a.g.vel, (Vec){0}) > 80.01f || a.nav != 3))
                return 1;
            if (hyper && !attacked && a.interdict.raiders) {
                if (a.voyage.pending != FTL_RESUME)
                    return 1;
                App manual = a;
                ftl_key(&manual);
                if (manual.voyage.pending || manual.spool || manual.nav != 3)
                    return 1;
                manual = a;
                voyage_key(&manual, SDLK_SEMICOLON);
                if (manual.voyage.pending || manual.nav)
                    return 1;
                manual = a;
                voyage_key(&manual, SDLK_F13);
                if (manual.voyage.pending || manual.nav)
                    return 1;
            }
            if (a.interdict.raiders && (a.g.hyper || a.spool))
                return 1;
            if (attacked && a.g.hyper)
                resumed = true;
            warned |= a.interdict.warning > 0;
            attacked |= a.interdict.raiders > 0;
        }
        if (resumed != hyper || a.voyage.pending || !warned || !attacked || !a.walk.docked || a.p.port != 3 - port || a.interdict.raiders ||
            a.g.target != -1 || a.g.status || a.nav)
            return 1;
    }
    return 0;
}

static int patrol_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.port = 1;
    a.p.level = 2;
    a.p.count = 1;
    a.p.wing[0] = (Wing){.active = 1};
    free_flight(&a);
    Game *g = &a.g;
    int credits = a.p.credits;
    voyage_key(&a, SDLK_F15);
    voyage_key(&a, SDLK_SEMICOLON);
    for (int i = 0; i < 350 && !a.interdict.warning; i++)
        simulate(&a, (Input){0}, .1f);
    if (!a.interdict.warning || voyage_range(&a, 1) < 3200 || g->unit_count != 1)
        return 1;
    for (int i = 0; i < 11; i++)
        simulate(&a, (Input){.boost = 1}, .1f);
    if (a.interdict.warning || a.interdict.raiders || a.nav != 3 || a.p.credits != credits)
        return 1;
    a.interdict = (interdictState){0};
    a.p.freight = a.market.cargo = 1;
    simulate(&a, (Input){0}, .1f);
    if (a.interdict.triggered || !a.p.freight || !a.market.cargo)
        return 1;
    a.p.freight = a.market.cargo = 0;
    for (int i = 0; i < 65 && !a.interdict.raiders; i++)
        simulate(&a, (Input){0}, .1f);
    if (a.interdict.raiders != 3 || a.nav != 3 || g->unit_count != 4)
        return 1;
    // Leave the route and let the actual combat AI clear the patrol.
    voyage_key(&a, SDLK_SEMICOLON);
    a.copilot.mode = 1;
    for (int i = 0; i < 1800 && a.interdict.raiders; i++)
        simulate(&a, (Input){0}, 1.f / 60);
    if (a.interdict.raiders || g->unit_count != 1 || g->units[0].kind != 2 || g->kills != 3 ||
        g->target != -1 || a.p.credits != credits + 230 || a.p.port != 1 || g->status || g->bolt_count)
        return 1;
    for (int i = 0; i < 120; i++)
        simulate(&a, (Input){0}, 1.f / 60);
    if (a.p.credits != credits + 230 || a.interdict.warning || a.interdict.raiders)
        return 1;
    // A live patrol crossing the port safety boundary withdraws without pay.
    patrol_arrive(&a);
    g->pos = berth_center(&a);
    patrol_tick(&a, (Input){0}, .1f);
    patrol_tick(&a, (Input){0}, .1f);
    return a.interdict.triggered || a.interdict.raiders || a.p.credits != credits + 230 ||
           g->unit_count != 1 || g->kills != 3;
}

static int roaming_test(void) {
    for (int zone = 0; zone < 3; zone++) {
        App a = {.preview = true};
        load_profile(&a);
        a.p.port = zone;
        a.p.level = 1;
        free_flight(&a);
        Game *g = &a.g;
        interdictState *s = &a.interdict;
        int escorts = g->unit_count, credits = a.p.credits;
        // An untargeted pilot coasting near the initial free-flight position.
        for (int i = 0; i < 6; ++i) {
            a.nav = i < 3 ? i + 1 : 0;
            a.market.cargo = i == 3;
            g->hyper = i == 4;
            a.market.approach = i == 5;
            patrol_tick(&a, (Input){0}, 60);
            if (s->warning || s->raiders)
                return 1;
        }
        a.market.approach = false;
        patrol_tick(&a, (Input){0}, 8);
        if ((s->warning > 0) != (zone == 2))
            return 1;
        if (zone != 2)
            patrol_tick(&a, (Input){0}, 12);
        if (!zone) {
            if (s->warning || s->raiders)
                return 1;
            continue;
        }
        int count = zone == 2 ? 5 : 3;
        if (!s->roaming || s->incoming != count || s->warning != warning_time)
            return 1;
        patrol_tick(&a, (Input){0}, warning_time);
        if (s->raiders != count || g->target != escorts || g->units[escorts].kind != 1)
            return 1;
        int reward = s->bounty;
        for (int i = escorts; i < g->unit_count; ++i)
            damage_unit(g, i, 500);
        patrol_tick(&a, (Input){0}, .1f);
        if (s->raiders || g->unit_count != escorts || a.p.credits != credits + reward)
            return 1;
        patrol_tick(&a, (Input){0}, 15);
        if (s->warning || a.p.credits != credits + reward)
            return 1;
        patrol_tick(&a, (Input){0}, zone == 2 ? 1 : 23);
        if (!s->warning || s->incoming != count + 1 || s->bounty <= reward)
            return 1;
        patrol_tick(&a, (Input){0}, warning_time);
        if (g->units[escorts].hp <= 100 || g->units[escorts].shield <= 35)
            return 1;
        g->pos = berth_center(&a);
        patrol_tick(&a, (Input){0}, .1f);
        if (s->raiders || g->unit_count != escorts || a.p.credits != credits + reward)
            return 1;
    }
    return 0;
}

int interdict_test(void) {
    if (roaming_test() || patrol_test() || patrol_route_test(false) || patrol_route_test(true) || jammer_test())
        return 1;
    App a = {.mission = 2, .preview = true};
    Game *g = &a.g;
    start_game(g, 0, 2);
    const Input jump = {.action = 6}, idle = {0};
    interdict_tick(&a, idle, .01f);
    if (a.interdict.triggered)
        return 1;
    // Exercise both real jumps. Initial position is inside guard range.
    g->pos = g->units[0].pos;
    step_game(g, jump, 0);
    interdict_tick(&a, idle, .01f);
    if (a.interdict.left <= 0)
        return 1;
    step_game(g, jump, 0);
    interdict_tick(&a, idle, .01f);
    if (a.interdict.left > 0 || g->units[0].shield != 125)
        return 1;
    for (int i = 0; i < 4; i++) {
        a.interdict = (interdictState){0};
        start_game(g, 0, 2);
        g->warp_cd = 10;
        a.mode = 1;
        interdict_tick(&a, idle, .01f);
        if (a.interdict.triggered)
            return 1;
        a.mode = 0;
        interdict_tick(&a, idle, .01f);
        if (i == 0)
            damage_unit(g, a.interdict.pirate, 500);
        if (i == 1)
            g->pos = g->units[0].pos;
        if (i == 3)
            g->units[0].hp = 12;
        interdict_tick(&a, idle, 5.9f);
        if (i > 0 && a.interdict.left <= 0)
            return 1;
        interdict_tick(&a, idle, .1f);
        interdict_tick(&a, idle, 7);
        if (a.interdict.left > 0 || g->units[0].shield != (i < 2 ? 125 : 100) ||
            g->units[0].hp != (i < 2    ? 100
                               : i == 2 ? 75
                                        : 1))
            return 1;
    }
    return 0;
}
