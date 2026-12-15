#include "ops.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

void notify(App *a, const char *s) {
    snprintf(a->notice, sizeof a->notice, "%s", s);
    a->notice_until = a->time + 2.3f;
}
void open_ops(App *a, int op) {
    if (!op && a->op != 5)
        save_profile(a);
    a->op = op;
    a->fleet.batch = 0;
    a->cursor = a->column = a->option = 0;
    if (op == 7)
        a->cursor = a->p.freight ? a->p.destination : (a->p.port + 1) % 3;
    a->notice_until = 0;
}
static void launch_ship(App *a, int mission, bool cruise) {
    a->cruising = cruise;
    a->aboard = a->capture_mode = false;
    a->sortie_mode = a->sortie_unit = a->coolant_bus = 0;
    a->sortie = a->maintenance = 0;
    memset(a->hangar_hp, 0, sizeof a->hangar_hp);
    memset(&a->recovery, 0, sizeof a->recovery);
    a->observatory = (Observatory){0};
    a->voyage = (Voyage){0};
    a->eclipse_lock = a->eclipse_charge = 0;
    a->eclipse_held = false;
    a->generator = a->shield_transfer = a->overload = a->chat_until = 0;
    a->speaker = -1;
    a->walk = (Walk){0};
    a->deck_pose.valid = false;
    a->resume_walk = false;
    a->copilot = (AutoState){0};
    memset(&a->crew, 0, sizeof a->crew);
    a->aft_view = a->front_view = false;
    a->tele = (Telemetry){0};
    a->stick = (Vec){0};
    a->grip = 0;
    a->pedals = 0;
    a->mouse_stick = (MouseStick){0};
    a->console = (ConsoleState){0};
    a->op = 0;
    a->cinematic = a->walk.active = a->free_look = false;
    a->nav = 0;
    a->spool = 0;
    a->wake.left = 0;
    a->notice_until = 0;
    memset(a->lod, 0, sizeof a->lod);
    a->mission = mission;
    start_game(&a->g, a->p.model, cruise ? 3 : mission);
    a->g.drive = a->p.drive;
    a->g.realistic = a->p.realistic;
    a->g.difficulty = a->p.level;
    refit_apply(a);
    a->page = FLIGHT;
    a->entered = a->time;
    a->row = 0;
    if (!cruise)
        battle_start(a);
    else {
        a->battle = (battleState){0};
        a->bounty = (bountyState){0};
    }
    fleet_start(a);
    career_start(a);
    arsenal_start(a);
    market_start(a);
    a->g.armor = (a->p.staff & 2) ? 20 : 0;
    a->interdict = (interdictState){0};
    if (!cruise)
        bounty_start(a);
    radio_start(a);
    audio_event(2);
}
void start_sortie(App *a, int mission) { launch_ship(a, mission, false); }
void free_flight(App *a) {
    a->mode = 0;
    launch_ship(a, a->p.freight ? a->p.destination : a->p.port, true);
    Vec d = a->waypoint;
    a->g.yaw = atan2f(d.x, d.z);
    a->g.pitch = atan2f(d.y, hypotf(d.x, d.z));
    a->g.vel = (Vec){0};
}
void operations_key(App *a, SDL_Keycode key) {
    if (a->op == 10) {
        observatory_key(a, key);
        if (!a->observatory.active)
            open_ops(a, 0);
        return;
    }
    if (a->op == 6 && a->option) {
        homestead_key(a, key);
        return;
    }
    if (a->op == 2 && a->fleet.batch) {
        fleet_key(a, key);
        return;
    }
    if (a->op == 4) {
        if (key == SDLK_TAB || (a->column && key == SDLK_ESCAPE)) {
            a->column = !a->column;
            a->cursor = 0;
            a->option = a->p.module[0];
            if (!a->column)
                save_profile(a);
            audio_event(a->column ? SOUND_DEPLOY : SOUND_RETRACT);
            return;
        }
        if (a->column) {
            modules_key(a, key);
            return;
        }
    }
    if (a->op == 8) {
        if (key == SDLK_ESCAPE) {
            a->passage = 0;
            a->dock_on_arrival = false;
            open_ops(a, 7);
        } else if (key == SDLK_RETURN || key == SDLK_SPACE || key == SDLK_KP_ENTER)
            passage_tick(a, a->passage);
        return;
    }
    if (key == SDLK_ESCAPE) {
        if (a->op == 5) {
            a->op = 0;
            a->page = HOME;
            a->row = 0;
        } else
            open_ops(a, 0);
        return;
    }
    switch (a->op) {
    case 1:
    case 4:
        career_key(a, key);
        break;
    case 2:
        fleet_key(a, key);
        break;
    case 3:
        market_key(a, key);
        break;
    case 9:
        journal_key(a, key);
        break;
    case 7:
        navigation_key(a, key);
        break;
    case 6:
        homestead_key(a, key);
        break;
    case 5:
        battle_key(a, key);
        break;
    }
}
void operation_screen(App *a) {
    if (a->op == 10) {
        observatory_draw(a);
        return;
    }
    if (a->op == 4 && a->column) {
        modules_draw(a);
        return;
    }
    switch (a->op) {
    case 1:
    case 4:
        career_draw(a);
        break;
    case 2:
        fleet_draw(a);
        break;
    case 3:
        market_draw(a);
        break;
    case 9:
        journal_draw(a);
        break;
    case 8:
        transit_draw(a);
        break;
    case 7:
        navigation_draw(a);
        break;
    case 6:
        homestead_draw(a);
        break;
    case 5:
        battle_draw(a);
        break;
    }
}
void simulate(App *a, Input in, float dt) {
    Game *g = &a->g;
    memcpy(g->port_tier, a->p.port_tier, sizeof g->port_tier);
    if (a->wake.left > 0) {
        float duration = a->wake.kind == WAKE_JUMP ? .38f : a->wake.kind == WAKE_FORCED ? .54f : .86f;
        a->wake.left = fmaxf(0, a->wake.left - dt / duration);
    }
    if (a->market.moored || a->market.outbound > 0) {
        launch_tick(a, in, dt);
        return;
    }
    if (a->market.clamp_time > 0) {
        berth_tick(a, dt);
        return;
    }
    bool steering = (a->grip == 2 || a->mouse_stick.active) && (in.turn || in.lift);
    if (steering)
        a->nav = 0;
    bool handFlown = in.throttle > 0 && !a->nav;
    crew_ai(a, &in, dt);
    auto_tick(a, &in, dt);
    if (g->realistic && in.brake == 1) {
        a->nav = 0;
        g->assist = 0;
        a->spool = 0;
        if (g->hyper > 0)
            ftl_key(a);
    }
    bool intercept = a->cruising && a->nav == 3 && a->interdict.raiders && in.track;
    if (a->nav && !intercept) {
        in.brake = 2;
        g->assist = 0;
        g->inertia = 0;
        in.track = 0;
        float x = a->waypoint.x - g->pos.x, y = a->waypoint.y - g->pos.y, z = a->waypoint.z - g->pos.z;
        float angle = atan2f(x, z) - g->yaw;
        in.turn = SDL_clamp(atan2f(sinf(angle), cosf(angle)) * 3, -1.f, 1.f);
        in.lift = SDL_clamp((atan2f(y, hypotf(x, z)) - g->pitch) * 3, -1.f, 1.f);
        in.throttle = hypotf(in.turn, in.lift) > .65f ? -1 : 1;
    }
    if (a->nav && !intercept) {
        // Navigation computes world-space angles, manual thrust uses the rolled cockpit.
        float cs = cosf(g->bank), sn = sinf(g->bank), t = in.turn;
        in.turn = cs * t + sn * in.lift;
        in.lift = cs * in.lift - sn * t;
    }
    float response = 1 - expf(-dt * 13);
    float yaw = g->yaw, pitch = g->pitch;
    float previous_hp = g->hp, previous_shield = g->shield, previous_armor = g->armor;
    if (g->hyper > 0)
        ftl_tick(a, 0, false);
    if (!a->cruising)
        interdict_tick(a, in, dt);
    arsenal_input(a, &in);
    // Let the pilot take the stick without losing a latched tracking preference.
    bool resume = steering && g->assist && in.action != 2;
    if (resume)
        g->assist = 0;
    Vec start = g->pos, drift = g->vel;
    float warp_cd = g->warp_cd;
    bool in_drive = g->hyper > 0;
    step_game(g, in, dt);
    if (in_drive && !g->hyper)
        warp_exit(a, WAKE_DRIVE);
    else if (in.action == 6 && (g->warp_cd > warp_cd || warp_cd - g->warp_cd > dt + .001f))
        warp_exit(a, WAKE_JUMP);
    if (a->market.approach && a->nav == 1 && !g->hyper && !g->status && dt > 0)
        berth_guide(a, start, drift, dt);
    if (resume)
        g->assist = 1;
    // The Rust pilot can steer by tracking internally. Drive the physical controls
    // from the actual turn in the rolled cockpit frame, including AI flight.
    float x = in.turn, y = in.lift, power = in.boost ? 1.f : in.throttle * .75f;
    if (dt > 0 && (g->assist || in.track || a->nav || g->pivot > 0)) {
        float dx = remainderf(g->yaw-yaw, 6.2831853f)/(2.35f*dt);
        float dy = (g->pitch-pitch)/(2.35f*dt);
        float c = cosf(g->bank), s = sinf(g->bank);
        x = SDL_clamp(c*dx + s*dy,-1,1);
        y = SDL_clamp(c*dy - s*dx,-1,1);
        if (!in.throttle && !in.boost)
            power = SDL_clamp((hypotf(hypotf(g->vel.x,g->vel.z),g->vel.y)-72)/86.f,-.75f,.75f);
    }
    a->stick.x += (x - a->stick.x) * response;
    a->stick.y += (y - a->stick.y) * response;
    a->pedals += (in.bank - a->pedals) * response;
    a->stick.z += (power - a->stick.z) * response;
    if (a->cruising)
        voyage_tick(a, dt);
    arsenal_tick(a, in, dt);
    life_tick(a, dt);
    if (!a->aboard && a->sortie_mode)
        carrier_step(a, 0, 0, 0, 0, dt);
    engineering_tick(a, dt);
    fleet_tick(a, in, dt);
    recovery_tick(a, dt);
    if (!a->cruising) {
        bounty_tick(a, in, dt);
        battle_tick(a, in, dt);
    }
    Input pilot = in;
    if (!handFlown)
        pilot.throttle = 0;
    market_tick(a, pilot, dt);
    if (a->cruising)
        interdict_tick(a, in, dt);
    if (a->spool > 0 || (a->cruising && g->hyper > 0))
        ftl_tick(a, dt, g->armor < previous_armor || g->hp < previous_hp || g->shield < previous_shield);
    if (!a->cruising) {
        career_tick(a, in, dt);
        radio_tick(a, dt);
    }
    telemetry_sample(a);
    if (!a->op)
        finish(a);
}
void instruments(App *a) {
    market_hud(a);
    fleet_hud(a);
    if (!a->cruising) {
        battle_hud(a);
        career_hud(a);
    }
    arsenal_hud(a);
    if (!a->cruising) {
        radio_hud(a);
        bounty_hud(a);
    }
    interdict_hud(a);
    if (a->spool > 0) {
        char charge[32];
        snprintf(charge, sizeof charge, "SPOOL    %.1f", a->spool);
        box(1012, 700, 150, 36, 0x061422ff);
        text(1022, 705, 18, 0xffbb54ff, charge);
    }
    const char *skills[] = {"再起動", "位相突進", "防御ドーム", "分身", "太陽嵐"};
    char buf[128];
    snprintf(buf, sizeof buf, "U  %s   %.1f s     Z  %s", skills[a->g.model], a->g.skill_cd,
             a->g.order ? "集中" : "迎撃");
    float y = wrist_mission_active(a) ? 56 : 425;
    box(55, y, 374, 33, 0x061422db);
    text(67, y + 6, 17, 0x8aeafaff, buf);
}
