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

bool voyage_key(App *a, SDL_Keycode key) {
    if (!a->cruising || a->page != FLIGHT || a->op || a->walk.active || a->crew.orders || a->crew.open ||
        a->market.clamp_time > 0 || (key != SDLK_b && key != SDLK_BACKSLASH && key != SDLK_SEMICOLON))
        return false;
    Voyage *v = &a->voyage;
    if (a->market.approach) {
        notify(a, L("入港誘導中   ENTER で解除", "Docking   ENTER to cancel"));
        return true;
    }
    if (key == SDLK_b) {
        int first = (a->mission + 1) % 3 + 1;
        int second = (a->mission + 2) % 3 + 1;
        int route = !v->route ? first : v->route == first ? second : 0;
        if (a->nav == 3)
            a->nav = 0;
        *v = (Voyage){.route = route};
        if (route)
            telemetry(a, 1);
        audio_event(route ? SOUND_ROCKER : SOUND_RETRACT);
    } else if (a->nav == 3) {
        a->nav = 0;
        audio_event(SOUND_RETRACT);
    } else if (!v->route) {
        notify(a, L("B   目的地を選択してください", "B   Select a destination first"));
    } else {
        a->nav = 3;
        a->waypoint = destination(a, v->route - 1);
        a->g.assist = a->g.inertia = 0;
        audio_event(SOUND_DEPLOY);
    }
    return true;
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
    const bool arrived = length(sub(a->g.pos, berth_center(a))) < 104;
    if (arrived && a->p.port != a->mission && !a->p.freight && !a->market.cargo) {
        a->p.port = a->mission;
        save_profile(a);
    }
    if (!v->route)
        return;
    telemetry(a, dt);
    if (v->route != a->mission + 1)
        return;
    if (a->nav == 3 && v->distance < 700 && !a->g.hyper && !a->spool && !a->market.approach &&
        !a->walk.docked && a->interdict.left <= 0) {
        berth_request(a);
        if (a->market.approach)
            *v = (Voyage){0};
    } else if (arrived && a->nav != 3) {
        *v = (Voyage){0};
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
        int seconds = (int)fminf(59999, ceilf(v->distance / v->closing));
        snprintf(eta, sizeof eta, "ETA   %02d:%02d", seconds / 60, seconds % 60);
    }
    snprintf(line1, sizeof line1, "B   %s    %.2f km", names[zone][english], v->distance * .001f);
    box(55, 132, 372, 70, PANEL);
    box(55, 132, 3, 70, hues[zone]);
    text(74, 138, 17, hues[zone], line1);
    text(410 - measure(16, eta), 139, 16, WHITE, eta);
    text(74, 169, 16, a->nav == 3 ? GOLD : ICE,
         a->nav == 3 ? L(";   自動航行を解除     H   超光速", ";   Cancel autopilot     H   FTL")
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

    return auto_dock_test(false) || auto_dock_test(true);
}
