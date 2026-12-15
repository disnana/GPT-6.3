#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(jp, en) (english ? (en) : (jp))
#define ICE 0x79f6f3ff
#define GOLD 0xffcb77ff
#define WHITE 0xeffaffff
#define PANEL 0x041427e4

// World-space zone origins (metres). Berths have their own local offsets.
// All six direct routes clear both endpoint asteroid fields.
static const Vec origin[] = {{0, 0, 0}, {11000, 1500, 5500}, {14000, 500, -7000}};
static const char *const names[][2] = {
    {"メリディアン", "Meridian"}, {"リング", "Ring"}, {"アンブラ", "Umbra"}};
static const Color hues[] = {ICE, GOLD, 0xcdb4ffff};

static Vec add(Vec a, Vec b) { return (Vec){a.x + b.x, a.y + b.y, a.z + b.z}; }
static Vec sub(Vec a, Vec b) { return (Vec){a.x - b.x, a.y - b.y, a.z - b.z}; }
static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float length(Vec a) { return sqrtf(dot(a, a)); }
static Vec destination(const App *a, int zone) {
    return add(sub(origin[zone], origin[a->mission]), berth_position(zone));
}
float voyage_range(const App *a, int zone) {
    if ((unsigned)zone >= SDL_arraysize(origin))
        return 0;
    if (a->page == HOME && preflight(a)) {
        int from = a->p.port;
        return length(sub(add(origin[zone], berth_position(zone)), add(origin[from], berth_position(from))));
    }
    return length(sub(destination(a, zone), a->g.pos));
}
float voyage_distance(const App *a) { return length(a->g.pos); }

// Keep every active world-space point in the same local frame. Velocities,
// angles, pilot inputs and the Rust free-flight mission are unchanged.
static void rebase(App *a, int next) {
    Game *g = &a->g;
    const Vec shift = sub(origin[a->mission], origin[next]);
    a->mission = next;
    g->pos = add(g->pos, shift);
    g->anchor = add(g->anchor, shift);
    g->decoy = add(g->decoy, shift);
    g->contact = add(g->contact, shift);
    for (int i = 0; i < g->unit_count; i++)
        g->units[i].pos = add(g->units[i].pos, shift);
    for (int i = 0; i < g->bolt_count; i++)
        g->bolts[i].pos = add(g->bolts[i].pos, shift);
    marketState *m = &a->market;
    m->previous = add(m->previous, shift);
    m->carrier = add(m->carrier, shift);
    m->track = add(m->track, shift);
    m->capture_pos = add(m->capture_pos, shift);
    for (size_t i = 0; i < SDL_arraysize(a->recovery.wrecks); ++i) {
        Wreck *w = &a->recovery.wrecks[i];
        if (w->life > 0)
            w->pos = add(w->pos, shift);
    }
    a->waypoint = add(a->waypoint, shift);
    a->battle.mark = add(a->battle.mark, shift);
    a->eclipse_point = add(a->eclipse_point, shift);
    arsenalState *s = &a->arsenal;
    s->well = add(s->well, shift);
    s->echo = add(s->echo, shift);
    for (int i = 0; i < 4; i++)
        s->beam[i] = add(s->beam[i], shift);
    for (int i = 0; i < s->jumps; i++)
        s->chain[i] = add(s->chain[i], shift);
    for (unsigned i = 0; i < SDL_arraysize(s->darts); i++)
        s->darts[i].pos = add(s->darts[i].pos, shift);
}

static void telemetry(App *a, float dt) {
    Voyage *v = &a->voyage;
    Vec d = sub(destination(a, v->route - 1), a->g.pos);
    v->distance = length(d);
    float speed = dot(a->g.vel, d) / fmaxf(1, v->distance);
    v->closing += (speed - v->closing) * (1 - expf(-dt * 4));
}

static void engage_route(App *a) {
    a->voyage.holding = false;
    a->nav = 3;
    a->waypoint = destination(a, a->voyage.route - 1);
    a->g.assist = a->g.inertia = 0;
    audio_event(SOUND_DEPLOY);
}

bool preflight(const App *a) {
    if (a->op || a->crew.open || a->crew.orders || a->walk.station || a->walk.yard)
        return false;
    if (a->page == HOME)
        return a->walk.active && a->walk.docked;
    return a->page == FLIGHT && a->cruising && a->market.moored;
}

// The home menu has no live flight. Initialise the ship at the origin
// berth, including when the invoice points to a different destination.
void prepare_berth(App *a) {
    int port = a->p.port;
    Voyage plan = a->voyage;
    ConsoleState panels = a->console;
    free_flight(a);
    a->voyage = plan;
    a->console = panels;
    a->mission = port;
    berth_pose(a);
}

void clear_berth(App *a) {
    Voyage *v = &a->voyage;
    v->departing = false;
    if (!v->route) {
        // Neutral assisted flight would accelerate again. Hand over at rest.
        a->g.vel = a->stick = (Vec){0};
        a->g.inertia = !a->g.realistic;
        a->g.assist = a->nav = 0;
        a->pedals = 0;
        notify(a, L("出港完了   /   港外で停船", "Clear of port   /   Holding position"));
        audio_event(SOUND_RETRACT);
        return;
    }
    telemetry(a, 1);
    engage_route(a);
    notify(a, L("出港完了   /   目的港へ自動航行", "Clear of port   /   Course engaged"));
    // Never synthesize H here: it is a toggle and would stop a live drive.
    v->pending = v->fast && !a->g.hyper && !a->spool ? FTL_DEPART : FTL_NONE;
    v->fast = false;
    if (v->pending)
        notify(a, L("出港完了   /   針路調整中   H で予約解除", "Clear of port   /   Aligning   H to cancel FTL"));
}

static bool plan_departure(App *a, SDL_Keycode key) {
    int port = a->page == HOME ? a->p.port : a->mission;
    Voyage *v = &a->voyage;
    if (key == SDLK_h && (!v->route || v->route == port + 1)) {
        notify(a, L("超光速航行には目的港を選択", "Select a port for FTL"));
        return true;
    }
    if (key == SDLK_h)
        v->fast = !v->fast;
    else if (key == SDLK_F16)
        v->hold_short = !v->hold_short;
    else if (key == SDLK_b || (key >= SDLK_F13 && key <= SDLK_F15)) {
        int dest = key == SDLK_b ? (v->route ? v->route : port + 1) % 3 : key - SDLK_F13;
        if (dest == port) {
            *v = (Voyage){0};
        } else {
            v->route = dest + 1;
            v->distance = voyage_range(a, dest);
        }
    } else if (key == SDLK_SEMICOLON || key == SDLK_BACKSLASH) {
        Walk deck = a->walk;
        if (deck.opening || deck.hatch || deck.equalize) {
            notify(a, L("船尾のエアロックを閉じてください", "Seal the aft airlock first"));
            return true;
        }
        if (!v->route || v->route == port + 1)
            *v = (Voyage){0};
        if (a->page == HOME)
            prepare_berth(a);
        v->departing = true;
        a->suppress_click = true;
        a->wait_throttle_release = false;
        a->console.layout = a->console.latched = false;
        a->walk.active = false;
        launch_tick(a, (Input){.throttle = 1}, .001f);
        if (deck.active) {
            a->walk = deck;
            a->walk.docked = false;
            a->seated_ai = a->copilot.mode;
            a->copilot = (AutoState){.mode = 1};
        }
        return true;
    } else
        return false;
    audio_event(SOUND_ROCKER);
    return true;
}

bool voyage_key(App *a, SDL_Keycode key) {
    if (preflight(a))
        return plan_departure(a, key);
    bool select = key >= SDLK_F13 && key <= SDLK_F15;
    bool toggle = key == SDLK_BACKSLASH || key == SDLK_SEMICOLON;
    if (!a->cruising || a->page != FLIGHT || a->op || a->walk.docked || a->crew.orders || a->crew.open ||
        a->market.moored || a->market.outbound > 0 || a->market.clamp_time > 0 ||
        (!select && !toggle && key != SDLK_b && key != SDLK_F16))
        return false;
    Voyage *v = &a->voyage;
    if (key == SDLK_F16) {
        v->hold_short = !v->hold_short;
        if (a->market.approach && v->hold_short) {
            berth_request(a);
            v->route = a->mission + 1;
            telemetry(a, 1);
            engage_route(a);
        }
        notify(a, v->hold_short ? L("到着時   港の手前で停止", "Arrival   Hold short of port")
                                : L("到着時   自動着艦", "Arrival   Auto dock"));
        return true;
    }
    if (a->market.approach) {
        if (key == SDLK_b) {
            notify(a, L("入港誘導中   ; で解除", "Docking   ; to cancel"));
            return true;
        }
        berth_request(a);
        if (toggle)
            return true;
    }
    // A running drive stays under manual control. Releasing
    // guidance must not leave a delayed ignition on the previous heading.
    if (v->pending == FTL_RESUME)
        notify(a, L("航路解除   /   超光速再開を取消", "Route changed   /   FTL resume cancelled"));
    v->pending = FTL_NONE;
    if (a->nav == 3 && a->spool > 0)
        ftl_key(a);
    if (select || key == SDLK_b) {
        int first = (a->mission + 1) % 3 + 1;
        int second = (a->mission + 2) % 3 + 1;
        int route = select ? key - SDLK_F13 + 1
                    : !v->route || v->route == a->mission + 1 ? first
                    : v->route == first ? second : 0;
        if (select || a->nav == 3)
            a->nav = 0;
        *v = (Voyage){.route = route, .hold_short = v->hold_short};
        if (route)
            telemetry(a, 1);
        audio_event(route ? SOUND_ROCKER : SOUND_RETRACT);
    } else if (a->nav == 3) {
        a->nav = 0;
        audio_event(SOUND_RETRACT);
    } else if (v->holding && v->route == a->mission + 1) {
        berth_request(a);
        if (a->market.approach)
            *v = (Voyage){.hold_short = v->hold_short};
    } else if (!v->route) {
        notify(a, L("B   目的地を選択してください", "B   Select a destination first"));
    } else {
        engage_route(a);
    }
    return true;
}

static void hold_arrival(App *a) {
    Voyage *v = &a->voyage;
    Game *g = &a->g;
    if (g->hyper > 0 || a->spool > 0)
        ftl_key(a);
    if (v->distance > 505) {
        float speed = length(g->vel);
        float limit = fmaxf(12, (v->distance - 500) * .85f);
        if (speed > limit) {
            float k = limit / speed;
            g->vel = (Vec){g->vel.x * k, g->vel.y * k, g->vel.z * k};
        }
        return;
    }
    // Neutral arcade flight cruises at 72 m/s. Set free drift with zero
    // momentum instead, so leaving the helm unattended really holds position.
    g->vel = (Vec){0};
    g->inertia = !g->realistic;
    a->nav = 0;
    v->closing = 0;
    v->holding = true;
    notify(a, a->walk.active ? L("停船完了", "Holding position")
                             : L("停船完了   ENTER で着艦", "Holding position   ENTER to dock"));
    audio_event(SOUND_RETRACT);
}

void voyage_tick(App *a, float dt) {
    if (!a->cruising || a->g.status || dt <= 0)
        return;
    Vec world = add(a->g.pos, origin[a->mission]);
    int next = a->mission;
    float nearest = voyage_distance(a);
    // A small dead band prevents coordinate churn while coasting along a seam.
    for (int i = 0; i < 3; i++) {
        float distance = length(sub(world, origin[i]));
        if (distance + 2 < nearest) {
            nearest = distance;
            next = i;
        }
    }
    if (next != a->mission)
        rebase(a, next);
    Voyage *v = &a->voyage;
    if (v->pending)
        ftl_departure(a);
    if (v->holding && (a->nav || length(a->g.vel) > .05f))
        v->holding = false;
    const bool arrived = (!a->market.approach || a->market.final_leg) && !a->g.hyper && length(sub(a->g.pos, berth_center(a))) < 104;
    if (arrived && a->p.port != a->mission && !a->p.freight && !a->market.cargo) {
        a->p.port = a->mission;
        save_profile(a);
    }
    if (!v->route)
        return;
    telemetry(a, dt);
    if (v->route != a->mission + 1)
        return;
    if (a->nav == 3 && v->hold_short && v->distance < 760 && !a->walk.docked &&
        !a->market.approach && a->interdict.left <= 0) {
        hold_arrival(a);
    } else if (a->nav == 3 && v->distance < 700 && !a->g.hyper && !a->spool && !a->market.approach &&
        !a->walk.docked && a->interdict.left <= 0) {
        berth_request(a);
        if (a->market.approach)
            *v = (Voyage){.hold_short = v->hold_short};
    } else if (arrived && a->nav != 3) {
        *v = (Voyage){.hold_short = v->hold_short};
    }
}

static void marker(const App *a, int zone, bool selected) {
    const Game *g = &a->g;
    Vec p = destination(a, zone);
    Vec d = sub(p, g->pos);
    float x, y, z;
    bool visible = project(g, p, &x, &y, &z) && x > 155 && x < 1445 && y > 210 && y < 705;
    Color c = hues[zone];
    if (!visible) {
        if (!selected)
            return;
        float delta = atan2f(d.x, d.z) - g->yaw;
        float dx = atan2f(sinf(delta), cosf(delta));
        float dy = g->pitch - atan2f(d.y, hypotf(d.x, d.z));
        float angle = atan2f(dy, dx) + g->bank;
        x = 800 + 426 * cosf(angle);
        y = 450 + 194 * sinf(angle);
        for (int j = -1; j <= 1; j += 2)
            line(x, y, x - 16 * cosf(angle + j * .55f), y - 16 * sinf(angle + j * .55f), 3, c);
    } else {
        float r = selected ? 18 : 9;
        for (int i = -1; i <= 1; i += 2)
            for (int j = -1; j <= 1; j += 2)
                line(x + i * r, y, x, y + j * r, selected ? 2 : 1, c);
    }
    if (zone == a->mission && visible)
        return; // HAVEN already labels the local station.
    char label[72];
    snprintf(label, sizeof label, "%s   %.1f km", names[zone][english], length(d) * .001f);
    float width = measure(16, label);
    box(x - width * .5f - 6, y - 48, width + 12, 24, PANEL);
    text(x - width * .5f, y - 46, 16, c, label);
}

void voyage_hud(const App *a) {
    if (!a->cruising || a->free_look || a->crew.orders || a->market.clamp_time > 0 || a->market.approach)
        return;
    const Voyage *v = &a->voyage;
    for (int i = 0; i < 3; i++)
        if (v->route ? v->route == i + 1 : i != a->mission)
            marker(a, i, v->route != 0);
    if (a->console.travel[0] > 0)
        return;
    if (!v->route) {
        box(55, 132, 372, 34, PANEL);
        text(74, 138, 16, ICE, L("B   他の宙域を選択", "B   Choose another sector"));
        return;
    }
    int zone = v->route - 1;
    char line1[96], eta[40] = "ETA   --:--";
    if (v->closing > 1) {
        float remaining = v->hold_short && a->nav == 3 ? fmaxf(0, v->distance - 500) : v->distance;
        int seconds = (int)fminf(59999, ceilf(remaining / v->closing));
        snprintf(eta, sizeof eta, "ETA   %02d:%02d", seconds / 60, seconds % 60);
    }
    snprintf(line1, sizeof line1, "B   %s    %.2f km", names[zone][english], v->distance * .001f);
    box(55, 132, 372, 70, PANEL);
    box(55, 132, 3, 70, hues[zone]);
    text(74, 138, 17, hues[zone], line1);
    text(410 - measure(16, eta), 139, 16, WHITE, eta);
    text(74, 169, 16, a->nav == 3 ? GOLD : ICE,
         v->holding ? L("停船中   ENTER で着艦", "Holding position   ENTER to dock")
         : a->nav == 3 ? L(";   自動航行を解除     H   超光速", ";   Cancel autopilot     H   FTL")
         : v->hold_short ? L(";   港の手前で停止     H   超光速", ";   Fly and hold     H   FTL")
                     : L(";   自動航行と着艦     H   超光速", ";   Auto fly and dock     H   FTL"));
}

static int auto_dock_test(bool walking) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.realistic = 1;
    free_flight(&a);
    voyage_key(&a, SDLK_b);
    voyage_key(&a, SDLK_SEMICOLON);
    if (walking) {
        a.seated_ai = 2;
        a.copilot.mode = 1;
        walk_enter(&a, false);
        a.walk.x = .2f;
        a.walk.z = -3.45f - deck_extension(a.p.model);
        a.walk.yaw = 3.14159265f;
        a.walk.pitch = .12f;
        a.walk.berth_lights = 1;
    }
    Walk before = a.walk;
    for (int i = 0; i < 1500 && !a.walk.docked; i++) {
        simulate(&a, (Input){0}, .1f);
        if (a.g.mission != 3 || a.page != FLIGHT || a.g.status)
            return 1;
    }
    if (!a.walk.active || !a.walk.docked || !a.market.moored || a.p.port != 1 || a.mission != 1 ||
        a.nav || a.voyage.route || a.market.approach || a.market.clamp_time)
        return 1;
    if (!walking)
        return 0;
    if (a.walk.x != before.x || a.walk.z != before.z || a.walk.yaw != before.yaw ||
        a.walk.pitch != before.pitch || !a.walk.berth_lights || a.copilot.mode != a.seated_ai ||
        a.walk.opening || a.walk.station)
        return 1;
    walk_key(&a, SDLK_e);
    walk_tick(&a, 0, 0, 0, 0, 1.65f);
    walk_tick(&a, 0, 0, 1, 0, 1);
    return !a.walk.station;
}

static int hold_short_test(int realistic) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.realistic = realistic;
    a.p.seat[0] = 1;
    free_flight(&a);
    walk_enter(&a, false);
    a.copilot.mode = 1;
    voyage_key(&a, SDLK_F13);
    voyage_key(&a, SDLK_SEMICOLON);
    simulate(&a, (Input){0}, .1f);
    if (!a.market.approach)
        return 1;
    voyage_key(&a, SDLK_SEMICOLON);
    if (a.nav || a.market.approach)
        return 1;
    voyage_key(&a, SDLK_F14);
    voyage_key(&a, SDLK_SEMICOLON);
    voyage_key(&a, SDLK_F15);
    if (a.nav || a.voyage.route != 3 || voyage_range(&a, 2) < 10000)
        return 1;
    voyage_key(&a, SDLK_F16);
    voyage_key(&a, SDLK_SEMICOLON);
    for (int i = 0; i < 1500 && a.nav; i++)
        simulate(&a, (Input){0}, .1f);
    float d = voyage_range(&a, 2);
    if (!a.voyage.holding || a.nav || a.market.approach || d < 450 || d > 550 || a.mission != 2)
        return 1;
    Vec stopped = a.g.pos;
    for (int i = 0; i < 120; i++)
        simulate(&a, (Input){0}, .1f);
    if (!a.voyage.holding || length(sub(a.g.pos, stopped)) > .01f || length(a.g.vel) > .01f ||
        !a.walk.active || a.walk.docked || a.p.port == 2)
        return 1;
    if (realistic)
        voyage_key(&a, SDLK_F16);
    voyage_key(&a, SDLK_SEMICOLON);
    simulate(&a, (Input){0}, .1f);
    if (!a.market.approach || a.voyage.holding)
        return 1;
    if (a.voyage.hold_short)
        voyage_key(&a, SDLK_F16);
    voyage_key(&a, SDLK_F16);
    simulate(&a, (Input){0}, .1f);
    if (!a.voyage.holding || a.market.approach || a.nav)
        return 1;
    berth_request(&a);
    voyage_key(&a, SDLK_F14);
    return a.market.approach || a.nav || a.voyage.route != 2 || !a.voyage.hold_short;
}

int voyage_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    if (voyage_key(&a, SDLK_b))
        return 1;
    free_flight(&a);
    voyage_key(&a, SDLK_b);
    voyage_key(&a, SDLK_BACKSLASH);
    if (a.nav != 3 || a.voyage.route != 2)
        return 1;
    voyage_key(&a, SDLK_SEMICOLON);
    if (a.nav || a.voyage.route != 2)
        return 1;
    voyage_key(&a, SDLK_b);
    if (a.voyage.route != 3)
        return 1;
    voyage_key(&a, SDLK_b);
    if (a.voyage.route)
        return 1;

    // Cross the seam by hand with a return anchor and an escort. Verify
    // continuity in absolute space and preserve the origin of the invoice.
    Game *g = &a.g;
    g->pos = (Vec){5600, 750, 2750};
    g->vel = (Vec){125, 0, 95};
    g->units[0].pos = add(g->pos, (Vec){-40, 6, 20});
    g->anchor = add(g->pos, (Vec){-240, 0, 0});
    g->warp_cd = 9;
    a.market.previous = g->pos;
    a.market.carrier = add(g->pos, (Vec){165, -68, -94});
    Vec absolute = g->pos;
    voyage_tick(&a, .05f);
    if (a.mission != 1 || a.p.port != 0 || g->mission != 3 || g->vel.x != 125 || g->warp_cd != 9 ||
        length(sub(add(g->pos, origin[1]), absolute)) > .01f || g->units[0].pos.x - g->pos.x != -40 ||
        g->pos.x - g->anchor.x != 240 || a.market.previous.z != g->pos.z ||
        a.market.carrier.y - g->pos.y != -68)
        return 1;
    a.p.freight = a.market.cargo = 2;
    a.p.destination = 2;
    g->pos = berth_center(&a);
    voyage_tick(&a, .05f);
    if (a.p.port || !a.p.freight)
        return 1;

    return auto_dock_test(false) || auto_dock_test(true) || hold_short_test(0) || hold_short_test(1);
}
