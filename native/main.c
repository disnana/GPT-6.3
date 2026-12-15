#define _POSIX_C_SOURCE 200809L
#include "interior.h"
#include "platform.h"
#ifdef _WIN32
#include <shellapi.h>
#endif
#include <SDL_vulkan.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(Game) == 25668 && sizeof(Input) == 44, "C/Rust ABI mismatch");
static const SDL_Keycode commands[] = {0,      SDLK_TAB,    SDLK_l, SDLK_t,      SDLK_h,
                                       SDLK_y, SDLK_g,      SDLK_j, SDLK_c,      SDLK_v,
                                       SDLK_m, SDLK_ESCAPE, SDLK_f, SDLK_LSHIFT, SDLK_SPACE};
static void return_to_deck(App *a, bool docked) {
    walk_enter(a, docked);
    if (a->deck_pose.valid && a->deck_pose.docked == docked && a->deck_pose.model == a->p.model &&
        a->deck_pose.port == a->p.port) {
        a->walk.x = a->deck_pose.x;
        a->walk.z = a->deck_pose.z;
        a->walk.pitch = a->deck_pose.pitch;
        a->walk.yaw = a->deck_pose.yaw;
    }
    a->deck_pose.valid = false;
}
static void command(App *a, SDL_Keycode key) {
    if (key == SDLK_F3) {
        a->p.language ^= 1;
        english = a->p.language;
        save_profile(a);
        return;
    }
    if (a->port_ui) {
        port_key(a, key);
        return;
    }
    if (a->aboard) {
        carrier_key(a, key);
        return;
    }
    if (a->residence) {
        residence_key(a, key);
        return;
    }
    if (a->page == HANGAR && !a->op && !a->parts_open && !a->compare_hulls) {
        if (a->walk.active && a->walk.yard) {
            yard_key(a, key);
            return;
        }
        if (key == SDLK_h) {
            yard_inspect(a, a->row < 5 ? a->row : a->p.model);
            return;
        }
    }
    if (a->parts_open) {
        parts_key(a, key);
        return;
    }
    if (a->page == HANGAR && !a->compare_hulls && !a->op && key == SDLK_c) {
        a->refit_offer = false;
        a->parts_open = true;
        a->parts_row = 0;
        memcpy(a->parts_draft, a->p.parts[a->p.model], sizeof a->parts_draft);
        audio_event(SOUND_PANEL);
        return;
    }
    if (a->page == HANGAR && !a->op && (key == SDLK_TAB || a->compare_hulls)) {
        if (key == SDLK_TAB || key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_SPACE) {
            a->compare_hulls = !a->compare_hulls;
            audio_event(a->compare_hulls ? SOUND_DEPLOY : SOUND_RETRACT);
        }
        return;
    }
    if (a->crew.open) {
        crew_key(a, key);
        return;
    }
    if (a->op) {
        operations_key(a, key);
        return;
    }
    if (a->page == HOME && !a->walk.active && key == SDLK_F1) {
        if (a->resume_walk) {
            command(a, SDLK_F10);
        } else {
            a->voyage = (Voyage){0};
            prepare_berth(a);
        }
        if (!(a->console.mask & 4))
            console_key(a, SDLK_F1);
        a->console.layout = false;
        a->console.latched = true;
        return;
    }
    if (link_key(a, key))
        return;
    if (wrist_ops_available(a) && (a->console.mask & 4) && key >= SDLK_F17 && key <= SDLK_F24) {
        if (key >= SDLK_F22) {
            if (a->console.recovery) {
                if (key == SDLK_F22)
                    capture_key(a);
                else
                    prize_action(a, key - SDLK_F23);
            }
            return;
        }
        if (key == SDLK_F17 || key == SDLK_F21)
            a->console.link = false;
        if (key == SDLK_F21) {
            a->console.recovery = !a->console.recovery;
            a->console.operations = false;
            audio_event(SOUND_ROCKER);
        } else if (key == SDLK_F17) {
            a->console.recovery = false;
            a->console.operations = !a->console.operations;
            audio_event(SOUND_ROCKER);
        } else if (a->console.recovery)
            fabricate(a, key - SDLK_F18);
        else if (a->console.operations)
            use_supply(a, key - SDLK_F18);
        return;
    }
    if (preflight(a)) {
        if (key == SDLK_F1 || key == SDLK_DELETE) {
            console_key(a, key);
            a->console.layout = false;
            a->console.latched = (a->console.mask & 4) != 0;
            return;
        }
        if ((a->console.mask & 4) && voyage_key(a, key))
            return;
    }
    if (a->voyage.departing && a->market.outbound > 0 && key == SDLK_h) {
        if (a->voyage.fast) {
            a->voyage.fast = false;
            notify(a, english ? "FTL request cancelled" : "超光速の予約を解除");
        }
        return;
    }
    if (a->page == FLIGHT && a->voyage.departing && a->voyage.route && (key == SDLK_SEMICOLON || key == SDLK_BACKSLASH)) {
        a->voyage.departing = false;
        notify(a, english ? "Manual control after departure" : "出港後は手動操縦に切替");
        return;
    }
    if (a->cruising && a->page == FLIGHT && !a->crew.orders && !a->walk.yard && key == SDLK_n &&
        a->walk.active && a->walk.docked) {
        open_ops(a, 7);
        return;
    }
    if (a->walk.active) {
        if (!a->walk.yard && !a->crew.orders && key == SDLK_TAB) {
            directory_open(a);
            return;
        }
        if (a->walk.station && !a->walk.yard && key == SDLK_r) {
            survey_scan(a);
            return;
        }
        bool airborne = a->page == FLIGHT && !a->walk.docked;
        if (airborne && (a->crew.orders || key == SDLK_9)) {
            orders_key(a, key);
            return;
        }
        if (airborne && voyage_key(a, key))
            return;
        if (airborne && (a->cruising || a->g.hyper || a->spool) && key == SDLK_h && !a->market.approach && !a->market.clamp_time) {
            ftl_key(a);
            return;
        }
        bool wrist = key == SDLK_F1 || (key == SDLK_DELETE && a->console.mask);
        bool power = a->page == FLIGHT && key >= SDLK_5 && key <= SDLK_8;
        bool dash = a->page == FLIGHT && !a->walk.station && !a->walk.yard &&
                    (key == SDLK_k || key == SDLK_LEFTBRACKET || key == SDLK_RIGHTBRACKET);
        if ((wrist || power || dash) && console_key(a, key))
            return;
        if (yard_key(a, key))
            return;
        if (a->walk.station)
            bazaar_key(a, key);
        if (airborne && key == SDLK_m) {
            carrier_enter(a);
            return;
        }
        if (key == SDLK_t || key == SDLK_y || key == SDLK_u) {
            social_key(a, key);
            return;
        }
        if (airborne && key == SDLK_INSERT) {
            auto_key(a);
            return;
        }
        if (airborne && (key == SDLK_g || key == SDLK_v || key == SDLK_j || (key >= SDLK_1 && key <= SDLK_4))) {
            engineering_key(a, key);
            return;
        }
        if (key == SDLK_ESCAPE) {
            if (a->page == FLIGHT)
                back(a);
            else {
                a->resume_walk = true;
                a->walk.active = false;
                a->deck_pose = (DeckPose){.model = a->p.model, .port = a->p.port};
            }
            return;
        }
        if (life_key(a, key))
            return;
        walk_key(a, key);
        if (!a->walk.active && key == SDLK_F10) {
            a->deck_pose = (DeckPose){true, a->walk.docked, a->p.model, a->p.port,
                                      a->walk.x, a->walk.z, a->walk.pitch, a->walk.yaw};
        }
        if (!a->walk.active && a->market.moored)
            a->wait_throttle_release = true;
        if (!a->walk.active && airborne) {
            a->copilot = (AutoState){.mode = a->seated_ai};
            a->suppress_click = true;
        }
        return;
    }
    if (a->page == HOME && key == SDLK_F8) {
        free_flight(a);
        return;
    }
    if (a->page == HOME && key == SDLK_p) {
        a->resume_walk = a->deck_pose.valid = false;
        walk_enter(a, true);
        a->walk.station = true;
        a->walk.z = -8.4f;
        audio_event(SOUND_SEAL);
        return;
    }
    if (a->page == FLIGHT && (a->market.clamp_time > 0 || a->market.outbound || a->market.moored)) {
        if (key == SDLK_ESCAPE)
            back(a);
        else if (key == SDLK_F10 && a->market.moored)
            return_to_deck(a, true);
        return;
    }
    if (key == SDLK_BACKSPACE && (a->page == HOME || a->page == PAUSE || a->page == FLIGHT)) {
        crew_key(a, key);
        return;
    }
    if (a->page == FLIGHT) {
        bool keypad = key >= SDLK_KP_1 && key <= SDLK_KP_PERIOD;
        if ((a->crew.orders && !keypad) || key == SDLK_9) {
            orders_key(a, key);
            return;
        }
        if (key == SDLK_INSERT) {
            auto_key(a);
            return;
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            berth_request(a);
            return;
        }
        if (key == SDLK_HOME || key == SDLK_END) {
            bool front = key == SDLK_END && !a->front_view;
            a->aft_view = key == SDLK_HOME && !a->aft_view;
            a->front_view = front;
            a->cinematic = front;
            a->free_look = false;
            return;
        }
        if (key == SDLK_F4 || key == SDLK_F9 || key == SDLK_F10 || key == SDLK_v ||
            (key >= SDLK_F5 && key <= SDLK_F8)) {
            if (a->front_view)
                a->cinematic = false;
            a->front_view = a->aft_view = false;
        }
        key = crew_input(a, key);
    }
    if (a->page == FLIGHT && console_key(a, key))
        return;
    if (key == SDLK_F10 && a->page == HOME && a->resume_walk) {
        a->resume_walk = a->deck_pose.valid = false;
        if (a->deck_pose.model == a->p.model && a->deck_pose.port == a->p.port) {
            a->walk.active = true;
            return;
        }
    }
    if (key == SDLK_F10 && a->page == PAUSE && !a->resume_walk &&
        (a->market.clamp_time > 0 || a->market.moored || a->market.outbound))
        return;
    if (key == SDLK_F10 && (a->page == HOME || a->page == FLIGHT || a->page == PAUSE)) {
        if (a->page == PAUSE) {
            back(a);
            if (a->walk.active)
                return;
        }
        a->cinematic = a->free_look = false;
        a->front_view = a->aft_view = a->console.pointer = false;
        a->arsenal.held = a->arsenal.tapped = 0;
        if (a->page == FLIGHT) {
            a->seated_ai = a->copilot.mode;
            a->copilot = (AutoState){.mode = 1};
        }
        return_to_deck(a, a->page == HOME);
        return;
    }
    if ((a->page == FLIGHT || a->page == PAUSE) && key == SDLK_F2) {
        a->flight_settings = true;
        a->page = OPTIONS;
        a->row = 0;
        return;
    }
    if ((a->page == FLIGHT || a->page == PAUSE) && (key == SDLK_v || (key >= SDLK_F5 && key <= SDLK_F8))) {
        a->p.view = key == SDLK_v ? (a->p.view + 1) % 4 : key - SDLK_F5;
        a->front_view = a->aft_view = a->free_look = a->cinematic = false;
        return;
    }
    if (a->page == FLIGHT && key == SDLK_F4) {
        a->cinematic = false;
        if (a->p.view != 1 && a->p.view != 3)
            a->p.view = 1;
        a->free_look = !a->free_look;
        a->look_yaw = a->look_pitch = 0;
        a->helm.dx = a->helm.dy = a->helm.zoom = a->helm.goal = 0;
        a->helm.hand = false;
        a->console.hover = 0;
        return;
    }
    if (key == SDLK_ESCAPE) {
        back(a);
        return;
    }
    if (a->page == OPTIONS) {
        options_key(a, key);
        return;
    }
    if (a->page == GUIDE) {
        guide_key(a, key);
        return;
    }
    if (a->page == HOME && key == SDLK_F2) {
        a->page = OPTIONS;
        a->row = 0;
        return;
    }
    if ((a->page == HOME || a->page == HUB || a->page == REPORT) && key == SDLK_j) {
        open_ops(a, 9);
        return;
    }
    if (a->page == HOME || a->page == HUB) {
        int op = key == SDLK_n   ? 7
                 : key == SDLK_d ? 6
                 : key == SDLK_k ? 1
                 : key == SDLK_l ? 2
                 : key == SDLK_m ? 3
                 : key == SDLK_e ? 4
                                 : 0;
        if (op) {
            open_ops(a, op);
            return;
        }
    }
    if (a->page == CONTRACT && (key == SDLK_LEFT || key == SDLK_RIGHT)) {
        a->mode = (a->mode + (key == SDLK_LEFT ? 3 : 1)) % 4;
        audio_event(0);
        return;
    }
    if (a->page != FLIGHT) {
        if (key == SDLK_UP || key == SDLK_w)
            move_row(a, -1);
        if (key == SDLK_DOWN || key == SDLK_s)
            move_row(a, 1);
        if (key == SDLK_RETURN || key == SDLK_SPACE)
            choose(a, 1);

        return;
    }
    if (key == SDLK_F9) {
        a->free_look = false;
        a->cinematic = !a->cinematic;
        a->camera_start = a->g.time;
        return;
    }

    if (key == SDLK_h) {
        if (a->market.approach)
            return;
        ftl_key(a);
        return;
    }
    if (key == SDLK_g) {
        a->eclipse_charge = 0;
        a->spool = 0;
    }
    if (key == SDLK_TAB)
        a->copilot.retarget = 4;
    if (voyage_key(a,key))
        return;
    arsenal_key(a, key);
    market_key(a, key);
    if (key == SDLK_l || key == SDLK_c)
        a->nav = 0;
    int act = key == SDLK_u ? 9 : key == SDLK_z ? 10 : key == SDLK_x ? 11 : 0;
    if (key == SDLK_COMMA || key == SDLK_PERIOD)
        act = key == SDLK_COMMA ? 12 : 13;
    if (key == SDLK_a || key == SDLK_d) {
        static SDL_Keycode last;
        static float at;
        if (last == key && a->time - at < .28f) {
            act = key == SDLK_a ? 12 : 13;
            last = 0;
        } else {
            last = key;
            at = a->time;
        }
    }
    if (act) {
        float previous = a->g.counter;
        step_game(&a->g, (Input){.action = act}, 0);
        if (a->g.counter > previous)
            audio_event(SOUND_COUNTER);
    }

    if (key == SDLK_m)
        a->p.range = (a->p.range + 1) % 4;
    for (int i = 1; i <= 8; i++)
        if (key == commands[i]) {
            float previous = a->g.warp_cd;
            step_game(&a->g, (Input){.action = i}, 0);
            if (i == 6 && previous != a->g.warp_cd)
                warp_exit(a, WAKE_JUMP);
        }
}
static void tap(App *a, float x, float y, bool press) {
    if (a->parts_open) {
        parts_tap(a, x, y, press);
        return;
    }
    if (a->page == HANGAR && !a->op && !a->compare_hulls &&
        x >= 1024 && x < 1501 && y >= 565 && y < 617) {
        if (press)
            command(a, x >= 1240 ? SDLK_h : SDLK_c);
        return;
    }
    if (a->page == HANGAR && !a->op && (a->compare_hulls || (x >= 1024 && x < 1501 && y >= 627 && y < 679))) {
        if (press)
            command(a, SDLK_TAB);
        return;
    }
    if (press && !a->op && (a->page == HOME || a->page == PAUSE) && x >= 1024 && x <= 1501 && y >= 514 &&
        y <= 563) {
        command(a, SDLK_BACKSPACE);
        return;
    }
    if (press && !a->op && (a->page == HOME || a->page == PAUSE) && x >= 1024 && x <= 1501 && y >= 573 &&
        y <= 622) {
        command(a, x < 1250 ? (a->page == PAUSE ? SDLK_F2 : SDLK_p) : SDLK_F10);
        return;
    }
    if (a->page == OPTIONS) {
        options_tap(a, x, y, press);
        return;
    }
    if (a->page == GUIDE) {
        options_tap(a, x, y, press);
        return;
    }
    if (a->op) {
        if (!press)
            return;
        if (a->op == 10) {
            observatory_tap(a, x, y);
            return;
        }
        if (a->op == 2 && (a->fleet.batch || (x >= 410 && x < 718 && y >= 83 && y < 139))) {
            fleet_tap(a, x, y);
            return;
        }
        if (a->op == 6 && homestead_tap(a, x, y))
            return;
        if (a->op == 4 && a->column) {
            modules_tap(a, x, y);
            return;
        }
        if (a->op == 4 && x >= 1080 && x <= 1500 && y >= 772 && y < 852) {
            command(a, SDLK_TAB);
            return;
        }
        if (a->op == 9) {
            journal_tap(a, x, y);
            return;
        }
        if (a->op == 7) {
            navigation_tap(a, x, y);
            return;
        }
        if (a->op == 8) {
            command(a, SDLK_RETURN);
            return;
        }
        if (a->op == 6 && x >= 80 && x <= 630 && y >= 195 && y < 723 && fmodf(y - 195, 88) < 78) {
            a->cursor = (int)((y - 195) / 88);
            command(a, SDLK_RETURN);
        } else if ((a->op == 1 || a->op == 4) && x >= 105 && x <= 675 && y >= 220 && y < 736) {
            a->cursor = (int)((y - 220) / 86);
            command(a, SDLK_RETURN);
        } else if (a->op == 1 && x < 580 && y > 150 && y < 210)
            command(a, x < 330 ? SDLK_LEFT : SDLK_RIGHT);
        else if (a->op == 5 && x > 345 && x < 1250 && y >= 322 && y < 637)
            command(a, SDLK_1 + (int)((y - 322) / 105));
        else if (a->op == 3) {
            if (y > 743 && y < 810)
                command(a, x > 800 ? SDLK_RETURN : a->p.freight ? SDLK_BACKSPACE : SDLK_ESCAPE);
            else if (x > 805 && x < 1413 && y > 345 && y < 438 && !a->p.freight) {
                a->column = SDL_max(0, (int)((x - 825) * (2 + grade(a) + 2 * a->p.carrier) / 588));
            } else if (x < 755 && y > 210 && y < 680 && !a->p.freight) {
                int id = x < 425 ? 0 : y < 460 ? 1 : 2;
                if (id != a->p.port)
                    a->cursor = (id + 2 - a->p.port) % 3;
            }
        } else if (a->op == 2 && x > 815 && y > 150 && y < 710)
            command(a, y > 555 ? SDLK_RETURN : x < 1160 ? SDLK_LEFT : SDLK_RIGHT);
        else if (a->op == 2 && x > 107 && x < 782 && y >= 227 && y < 699) {
            int n = a->fleet.first + (int)((y - 227) / 59);
            if (n < a->p.count + (a->p.count < 120)) {
                a->cursor = n;
                a->column = n == a->p.count ? 0 : x < 510 ? 0 : x < 656 ? 1 : 2;
                a->option = 0;
                if (a->column == 2)
                    command(a, SDLK_SPACE);
            }
        }
        return;
    }
    if ((a->page == HOME || a->page == REPORT) && press && x >= 580 && x < 1000 && y >= 690 && y < 790) {
        command(a, SDLK_j);
        return;
    }
    if (a->page == HOME && press && x >= 639 && x < 910 && y >= 36 && y < 87) {
        command(a, SDLK_F1);
        return;
    }
    if (a->page == HOME && press && x >= 930 && x < 1220 && y >= 36 && y < 87) {
        command(a, SDLK_F8);
        return;
    }
    if (a->page == HOME && press && x >= 1024 && x < 1501 && y >= 633 && y < 680) {
        command(a, x < 1250 ? SDLK_n : SDLK_d);
        return;
    }
    if (a->page == CONTRACT && y >= 260 && y < 321 && x >= 80 && x < 540) {
        if (press) {
            command(a, x < 230 ? SDLK_LEFT : SDLK_RIGHT);
        }
        return;
    }
    int row = pick(a, x, y);
    if (row < 0)
        return;
    if (a->row != row) {
        a->refit_offer = false;
        a->row = row;
        audio_event(0);
    }
    if (press)
        choose(a, 1);
}
static float axis(float x) { return SDL_clamp(x, -1.f, 1.f); }
// A held wheel acts like a spring-centred stick, not a mouse velocity. Accumulate
// raw deltas without dt, clamp radially and discard excess travel at the rim.
static void mouse_stick(App *a, float mx, float my, bool held) {
    MouseStick *s = &a->mouse_stick;
    if (!held || a->page != FLIGHT || a->op || a->walk.active || a->crew.open || a->crew.orders ||
        a->console.pointer || a->free_look || a->nav || a->market.approach || a->market.clamp_time > 0) {
        *s = (MouseStick){0};
        return;
    }
    s->active = true;
    float gain = a->p.sensitivity / 700.f;
    s->dx += mx * gain;
    s->dy -= my * gain;
    float radius = hypotf(s->dx, s->dy);
    if (radius > 1) {
        s->dx /= radius;
        s->dy /= radius;
        radius = 1;
    }
    const float dead = .035f;
    float scale = radius > dead ? (radius - dead) / ((1 - dead) * radius) : 0;
    s->turn = s->dx * scale;
    s->lift = s->dy * scale;
}

static int mouse_stick_test(void) {
    App a = {.page = FLIGHT, .p.sensitivity = 5};
    MouseStick *s = &a.mouse_stick;
    mouse_stick(&a, 3, 0, true);
    if (!s->active || s->turn || s->lift)
        return 1;
    mouse_stick(&a, 67, -35, true);
    float turn = s->turn, lift = s->lift;
    mouse_stick(&a, 0, 0, true);
    if (turn < .45f || turn > .5f || lift <= 0 || s->turn != turn || s->lift != lift)
        return 1;
    mouse_stick(&a, 1400, -980, true);
    if (fabsf(hypotf(s->turn, s->lift) - 1) > .0001f)
        return 1;
    mouse_stick(&a, 0, 0, false);
    if (s->active || s->turn || s->lift || s->dx || s->dy)
        return 1;
    bool *blocked[] = {&a.crew.orders, &a.free_look, &a.console.pointer, &a.walk.active, &a.crew.open};
    for (int i = 0; i < (int)SDL_arraysize(blocked); i++) {
        mouse_stick(&a, -60, 12, true);
        *blocked[i] = true;
        mouse_stick(&a, 90, -45, true);
        if (s->active || s->turn || s->lift)
            return 1;
        *blocked[i] = false;
    }
    return 0;
}

// Free look uses the projected hand. Fixed views and cabin HUDs use the OS cursor.
static bool hand_view(const App *a) {
    return !a->walk.active && a->free_look && a->p.view == 1;
}
static bool pointer_allowed(const App *a) {
    if (a->port_ui || a->aboard || a->page == HANGAR || a->crew.open || a->crew.orders || a->op || a->cinematic)
        return false;
    if (a->walk.active)
        return (a->console.mask & 4) || (a->page == FLIGHT && !a->walk.station &&
                                         !a->walk.yard && (a->console.mask & 3));
    return a->page == FLIGHT && (hand_view(a) || (!a->free_look && a->console.mask));
}
static bool pointer_active(const App *a, bool alt) {
    return pointer_allowed(a) && (alt || a->console.layout || a->console.latched || a->console.drag);
}

// Layout temporarily releases the pointer without changing its prior latch.
static void pointer_toggle(App *a, bool layout) {
    console_drop(a);
    if (layout)
        a->console.layout = !a->console.layout;
    else {
        a->console.layout = false;
        a->console.latched = !a->console.latched;
    }
}

static Input sample(App *a, float mx, float my, float dt) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    Uint32 buttons = SDL_GetMouseState(NULL, NULL);
    if (!(buttons & SDL_BUTTON_LMASK) || !a->free_look || a->p.view != 1 || a->crew.orders ||
        a->market.approach || a->market.clamp_time > 0)
        a->grip = 0;
    float drag_x = mx, drag_y = my;
    if (a->grip)
        mx = my = 0;
    if (a->console.pointer || a->crew.orders)
        mx = my = 0;
    if (a->free_look) {
        a->helm.hand = a->grip || pointer_active(a, SDL_GetModState() & KMOD_ALT);
        if (a->helm.hand)
            mx = my = 0;
        else
            a->helm.dx = a->helm.dy = 0;
        a->helm.zoom += (a->helm.goal - a->helm.zoom) * (1 - expf(-dt * 15));
        float speed = .00055f * a->p.sensitivity / (1 + a->helm.zoom);
        a->look_yaw = remainderf(a->look_yaw + mx * speed, 6.2831853f);
        a->look_pitch = SDL_clamp(a->look_pitch - my * speed, -1.38f, 1.38f);
        mx = my = 0;
    }
    float factor = .0021f * a->p.sensitivity / fmaxf(.002f, dt);
    mouse_stick(a, mx, my, (buttons & SDL_BUTTON_MMASK) != 0);
    float turn = a->mouse_stick.active ? a->mouse_stick.turn : mx * factor;
    float lift = a->mouse_stick.active ? a->mouse_stick.lift : -my * factor;
    bool pressed = (buttons & SDL_BUTTON_LMASK) != 0;
    if (!pressed)
        a->suppress_click = false;
    Input in = {axis(turn + k[SDL_SCANCODE_RIGHT] - k[SDL_SCANCODE_LEFT]),
                axis(lift + k[SDL_SCANCODE_UP] - k[SDL_SCANCODE_DOWN]),
                k[SDL_SCANCODE_W] - k[SDL_SCANCODE_S],
                k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A],
                k[SDL_SCANCODE_F] || (pressed && !a->crew.orders && !a->suppress_click &&
                                      !a->console.pointer && !(a->free_look && a->p.view == 1)),
                k[SDL_SCANCODE_LSHIFT],
                k[SDL_SCANCODE_SPACE],
                0,
                k[SDL_SCANCODE_PAGEUP] - k[SDL_SCANCODE_PAGEDOWN],
                k[SDL_SCANCODE_Q] - k[SDL_SCANCODE_E],
                k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_RCTRL]};
    if (a->wait_throttle_release) {
        a->wait_throttle_release = a->market.moored && k[SDL_SCANCODE_W];
        if (a->wait_throttle_release)
            in.throttle = 0;
    }
    if (a->grip)
        helm_drag(a, &in, drag_x, drag_y);
    if (a->crew.orders)
        in.turn = in.lift = 0;
    return in;
}
static void pilot(App *a) {
    Game *g = &a->g;
    Input in = {.fire = g->heat < 91 && g->target >= 0 && g->units[g->target].kind <= 1,
                .action = !g->assist ? 2 : 0};
    simulate(a, in, 1.f / 60);
}
static float drive_visual(const App *a) {
    if (a->page != FLIGHT || a->walk.docked || a->op || a->market.moored)
        return 0;
    if (a->g.hyper > 0)
        return 1 + a->g.hyper;
    if (a->wake.left > 0 && !a->spool)
        return -(2.f * a->wake.kind + a->wake.left);
    return a->spool > 0 ? 1 - a->spool / (a->p.estate == 3 ? .4f : .7f) : 0;
}
// Orbit a copy. Both simulation and targeting keep the pilot's coordinate frame.
static bool orbit_frame(const App *live, const char *path) {
    App camera = *live;
    Game *g = &camera.g;
    float t = g->time - camera.camera_start;
    float extent = fmaxf(hull_beam(g->model), hull_length(g->model));
    float distance = (extent * .77f + 16 + 7 * sinf(t * .71f)) * g->focal / 730;
    float arc = 1.31f * cosf(t * .48f);
    if (live->front_view) {
        distance = (hull_beam(g->model) * .68f + 15) * g->focal / 730;
        arc = 3.14159265f;
    }
    g->bank = 0;
    g->yaw -= arc;
    g->pitch =
        live->front_view ? SDL_clamp(-live->g.pitch - .12f, -1.55f, 1.55f) : -.26f + .17f * sinf(t * .52f);
    bool flyby = live->reel_frame > 1140 && live->reel_frame <= 1260 && live->battle.boss >= 0;
    if (flyby) {
        int id = live->battle.boss;
        float progress = (live->reel_frame - 1140) / 120.f;
        g->pos = g->units[id].pos;
        g->yaw = live->attitude[id].yaw - 2.42f + 1.41f * progress;
        g->pitch = -.36f + .25f * progress;
        distance = 149 - 26 * progress;
    }
    g->pos.x -= distance * sinf(g->yaw) * cosf(g->pitch);
    g->pos.y -= distance * sinf(g->pitch);
    g->pos.z -= distance * cosf(g->yaw) * cosf(g->pitch);
    market_field(&camera);
    playfield(&camera);
    float x, y, z;
    if (!flyby) {
        if (!project(g, live->g.pos, &x, &y, &z))
            return false;
        ship(x, y, 112 * hull_scale(g->model) * g->focal / z, arc,
             (live->front_view ? -live->g.pitch : live->g.pitch) - g->pitch, g->roll + live->g.bank,
             g->model >= 3 ? g->model + 2 : g->model, .8f, g->time);
    }
    if (live->front_view) {
        text(60, 58, 20, 0x7fffffff, english ? "END    /    FRONT CAMERA" : "END    /    機体正面カメラ");
    } else {
        box(0, 0, 1600, 82, 0x000000ff);
        box(0, 818, 1600, 82, 0x000000ff);
    }
    if (live->reel_frame)
        reel_titles(live);
    if (live->crew.orders)
        orders_draw(live);
    return used < MAX_VERTS - 6 &&
           gpu_frame(batch, used,
                     (Sky){camera.time, g->yaw, g->pitch, 1 + camera.mission, camera.p.quality,
                           camera.p.glow * .25f, 0, g->focal, detailed, 0, 0, 0, 0,
                           live->wake.left > 0 ? live->wake.yaw : live->g.yaw,
                           live->wake.left > 0 ? live->wake.pitch : live->g.pitch, drive_visual(live), live->p.motion * .1f, dock_frame},
                     path);
}
static float focal_length(const Profile *p) {
    if (p->fov == 3)
        return 730;
    float degrees = (float[]){48, 54, 60, 63.3f, 70, 78, 86}[p->fov];
    return 450.f / tanf(degrees * .00872664626f);
}
// Use render time before the frame limiter sleeps. Smooth load spikes and
// recover more slowly than we shed detail to avoid oscillating at the limit.
static void adapt(App *a, float ms, int hz, float dt) {
    if (!a->p.adaptive) {
        a->frame_avg = a->budget_scale = a->budget_time = 0;
        return;
    }
    float target = 1000.f / (hz ? hz : 100);
    float ratio = fminf(ms / target, 3);
    a->frame_avg += (ratio - a->frame_avg) * (1 - expf(-dt * 4));
    a->budget_time += dt;
    if (a->budget_time < .4f)
        return;
    float change = a->frame_avg > 1.07f ? .44f : a->frame_avg < .84f ? -.17f : 0;
    a->budget_scale = SDL_clamp(a->budget_scale + dt * change, 0, 1);
}
static void room_people(const App *a) {
    if (a->walk.station) {
        bazaar_room(a);
        yard_gate(a);
    } else {
        quarters_draw(a);
        life_draw(a);
        social_room(a);
    }
}

static void deck_step(App *a, float dx, float dy, float forward, float strafe, float dt) {
    console_tick(a, dt);
    if (a->walk.docked)
        life_tick(a, dt);
    if (a->aboard)
        carrier_step(a, dx, dy, forward, strafe, dt);
    else if (a->crew.orders) {
        if (a->p.seat[1] != 3 && a->p.seat[2] != 3)
            dt *= .25f;
    } else if (a->walk.yard)
        yard_tick(a, dx, dy, forward, strafe, dt);
    else
        walk_tick(a, dx, dy, forward, strafe, dt);
    if (a->page == FLIGHT && !a->walk.docked && !a->op) {
        simulate(a, (Input){0}, dt);
        if (a->page != FLIGHT)
            a->aboard = a->walk.active = false;
        if (!a->walk.active || a->walk.docked || a->op)
            a->crew.orders = false;
    }
}
static void draw_room(App *a) {
    if (a->walk.docked) {
        a->walk.station = !a->walk.station;
        room_begin(a, true);
        interior_draw(a);
        room_people(a);
        room_end();
        room_monitors(a);
        a->walk.station = !a->walk.station;
    }
    room_begin(a, false);
    interior_draw(a);
    room_people(a);
    room_end();
    room_monitors(a);
}
static void flight_view(App *a) {
    App camera;
    App *scene = a;
    if (a->free_look) {
        camera = *a;
        deck_camera(&camera.g, 0, 3, a->look_yaw, a->look_pitch);
        camera.g.shot = 0;
        scene = &camera;
    }
    if (a->aft_view) {
        camera = *a;
        camera.p.view = 1;
        scene = &camera;
    }
    bool bay = a->market.moored || a->market.clamp_time > 0 || a->market.outbound > 0;
    if (bay) {
        if (scene == a)
            camera = *a;
        camera.p.view = 1;
        scene = &camera;
    }
    market_field(scene);
    playfield(scene);
    corridor_draw(scene);
    eclipse_fx(scene);
    bool cabin = bay || a->aft_view || (a->p.view == 1 && (detailed || a->free_look));
    if (cabin) {
        a->walk = (Walk){.z = a->aft_view ? 1.86f : 3,
                         .yaw = a->free_look ? a->look_yaw : 0,
                         .pitch = a->free_look ? a->look_pitch : 0};
        draw_room(a);
    }
    if (bay) {
        berth_hud(a);
        if (preflight(a) && a->console.travel[2] > 0)
            wrist_draw(a);
        return;
    }
    if (a->free_look) {
        if (a->p.view == 1) {
            console_hit(a, 800 + a->helm.dx, 450 + a->helm.dy);
            console_draw(a);
            helm_draw(a);
        }
        box(270, 820, 1060, 46, 0x031526e0);
        text(295, 831, 18, 0x92eeffff,
             a->p.view == 1
                 ? (english ? "F4   Lock     ALT / -   Pointer     LMB   Use     Wheel   Zoom     K   "
                              "Panels    F1   Palm    F10   Stand    ESC   Menu"
                            : "F4  視点固定    ALT / -  ポインター    左クリック  操作    "
                              "ホイール  拡大    K  計器    F1  手元    F10  離席    ESC  メニュー")
             : english ? "F4   Lock view       F10   Leave seat       ESC   Menu"
                       : "F4   視点固定       F10   席を離れる       ESC   メニュー");
    } else {
        bool overlay = a->console.travel[0] > 0 || a->console.travel[1] > 0;
        hud(a, overlay ? 4 : cabin ? 5 : a->p.view, (int[]){300, 600, 1200, 0}[a->p.range]);
        if (!overlay)
            instruments(a);
        else {
            arsenal_hud(a);
            market_hud(a);
        }
        console_draw(a);
        if (!a->crew.orders)
            crew_strip(a, false);
        if (overlay)
            interdict_hud(a);
        if (!a->crew.orders && !a->market.approach)
            auto_hud(a);
    }
    if (!a->crew.orders) {
        if (a->free_look && a->cruising)
            interdict_hud(a);
        berth_hud(a);
        if (a->cruising)
            voyage_hud(a);
        eclipse_hud(a);
    }
}
static bool frame(App *a, const char *path) {
    mesh_count = 0;
    dock_frame = (DockFrame){0};
    detailed = a->p.detailed;
    a->g.focal = focal_length(&a->p);
    used = 0;
    english = a->p.language;
    draw_glow(a->p.glow * .25f);
    gpu_settings(a->p.vsync, a->p.aa);
    bool walking = a->walk.active && !a->op;
    bool exterior = walking && !a->aboard && !a->walk.station && !a->walk.yard &&
                    (!a->walk.docked || a->page == HOME || a->market.moored);
    float deckYaw = 0, deckPitch = 0, deckBank = 0;
    if (walking)
        a->g.focal *= 1 + a->walk.zoom;
    else if (a->free_look && a->p.view == 1)
        a->g.focal *= 1 + a->helm.zoom;
    bool live = a->page == FLIGHT && !a->op && !walking && !a->crew.open;
    if (live && a->cinematic)
        return orbit_frame(a, path);
    if (a->residence)
        residence_draw(a);
    else if (a->crew.open)
        crew_menu(a);
    else if (a->op)
        operation_screen(a);
    else if (a->page == OPTIONS)
        options_draw(a);
    else if (a->page == GUIDE)
        guide_draw(a);
    else if (walking && a->aboard)
        carrier_draw(a);
    else if (walking && a->walk.yard)
        yard_draw(a);
    else if (walking) {
        if (exterior) {
            App window = *a;
            // Port walks have no live sortie. Build a view without starting one.
            if (a->page == HOME) {
                window.mode = 0;
                window.mission = a->p.port;
                window.g = (Game){.focal = a->g.focal, .model = a->p.model, .target = -1};
                window.market = (marketState){0};
                memset(&window.recovery, 0, sizeof window.recovery);
                fleet_start(&window);
                berth_pose(&window);
            }
            window.p.view = 1;
            deck_camera(&window.g, a->walk.x, a->walk.z, a->walk.yaw, a->walk.pitch);
            deckYaw = window.g.yaw;
            deckPitch = window.g.pitch;
            deckBank = window.g.bank;
            market_field(&window);
            playfield(&window);
            corridor_draw(&window);
            if (!a->walk.docked && cosf(a->walk.yaw) > .5f)
                module_fx(&window);
        }
        draw_room(a);
        if (!a->port_ui) {
            console_deck(a);
            walk_hud(a);
            life_hud(a);
            if (a->market.outbound > 0)
                berth_hud(a);
            if (preflight(a) && !(a->console.mask & 4)) {
                box(46, 395, 368, 36, 0x021322df);
                text(65, 401, 17, 0x79ffffff, english ? "F1   Departure plan" : "F1   出港計画・自動出港");
            } else if (a->walk.docked && a->cruising && !preflight(a)) {
                box(46, 395, 368, 36, 0x021322df);
                text(65, 401, 17, 0x79ffffff,
                     english ? "N    Free flight / Star chart" : "N    星図から別の港へ");
            }
            if (a->walk.station) {
                bazaar_hud(a);
                yard_hint(a);
            }
            if (!a->walk.docked) {
                engineering_hud(a);
                auto_hud(a);
                if (a->cruising)
                    interdict_hud(a);
            }
            social_hud(a);
        }
    } else if (live)
        flight_view(a);
    else if (a->parts_open)
        parts_draw(a);
    else
        menu(a);
    // A wrist display travels through the airlock with the wearer. Draw
    // after the room depth pass, including station and drydock views.
    if (walking && !a->port_ui && !a->aboard && a->page != HANGAR && !a->crew.open && !a->crew.orders && a->console.travel[2] > 0)
        wrist_draw(a);
    if ((live || (walking && !a->walk.docked && !a->crew.open)) && a->crew.orders)
        orders_draw(a);
    if (!a->crew.open && !a->crew.orders && a->time < a->notice_until) {
        float w = measure(22, a->notice);
        float top = a->console.travel[2] > 0 && (walking || live) ? 141 : 571;
        box(777 - w / 2, top, w + 46, 46, 0x021024ed);
        text(800 - w / 2, top + 11, 22, 0xffc176ff, a->notice);
    }
    if (a->port_ui)
        port_draw(a);
    else if ((walking && !a->aboard) || preflight(a) || (live && !a->market.moored && !a->market.outbound && !a->market.clamp_time))
        console_toolbar(a);
    float fade = 1 - (a->time - a->entered) * 5;
    if (fade > 0)
        box(0, 0, 1600, 900, 0x040a1400u + (unsigned)(fade * 145));
    if (used >= MAX_VERTS - 6)
        return false;
    float yaw = a->g.yaw, pitch = a->g.pitch, bank = a->g.bank;
    if (a->residence || a->aboard) {
        yaw = a->walk.yaw;
        pitch = a->walk.pitch;
        bank = 0;
    } else if (walking) {
        yaw = (a->walk.docked ? 3.14159265f : a->g.yaw) + a->walk.yaw + (a->walk.station ? 3.14159265f : 0);
        pitch = (a->walk.docked ? 0 : a->g.pitch) + a->walk.pitch;
        if (exterior) {
            yaw = deckYaw;
            pitch = deckPitch;
        }
    } else if (live && a->free_look) {
        Game head = a->g;
        deck_camera(&head, 0, 3, a->look_yaw, a->look_pitch);
        yaw = head.yaw;
        pitch = head.pitch;
        bank = head.bank;
    }
    if (live && !a->free_look && a->p.motion) {
        float strength = (a->g.hurt * 4.f + a->g.shot * .38f) * a->p.motion * .1f;
        float dx = cosf(a->time * 93) * strength, dy = sinf(a->time * 78) * strength;
        yaw -= dx / a->g.focal;
        pitch += dy / a->g.focal;
        for (int i = 0; i < used; i++) {
            batch[i].x += dx;
            batch[i].y += dy;
        }
    }
    float deep = a->cruising ? SDL_clamp((voyage_distance(a) - 1000) / 4850.f, 0, 1) : 0;
    deep = .4f*deep*deep*(3-2*deep);
    return gpu_frame(batch, used,
                     (Sky){a->time, yaw, pitch,
                           walking && a->walk.docked ? 1 + (a->page == FLIGHT ? a->mission : a->p.port)
                           : live || walking         ? 1 + a->mission + deep
                                                     : 0,
                           a->p.quality * (detailed ? 1 - a->budget_scale : 1), a->p.glow * .25f,
                           walking ? (exterior ? deckBank : 0) : bank,
                           live || walking || a->residence ? a->g.focal : 730, detailed,
                           a->walk.station ? -a->walk.x : a->walk.x,
                           a->walk.station ? -15.9f - a->walk.z : a->walk.z,
                           a->walk.yaw + (a->walk.station ? 3.14159265f : 0), a->walk.pitch,
                           a->wake.left > 0 ? a->wake.yaw : a->g.yaw,
                           a->wake.left > 0 ? a->wake.pitch : a->g.pitch, drive_visual(a), a->p.motion * .1f, dock_frame},
                     path);
}
// Exercise the same C inputs, settlement code and Rust AI used in live sorties.
// Each scenario owns disposable coordinates, money and progression.
static int berth_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    tap(&a, 1100, 599, true);
    if (!a.walk.active || !a.walk.station || !a.walk.docked)
        return 1;
    for (int i = 0; i < 6; i++) {
        a.p.realistic = i / 3;
        start_sortie(&a, i % 3);
        command(&a, SDLK_9);
        orders_mouse(&a, 650, 486, true);
        orders_mouse(&a, 905, 486, true);
        if (a.crew.orders || a.copilot.mode != 1)
            return 1;
        if (!a.market.approach || a.nav != 1)
            return 1;
        command(&a, SDLK_RETURN);
        if (a.market.approach || a.nav)
            return 1;
        command(&a, SDLK_RETURN);
        for (int j = 0; j < 1200 && !a.walk.active && a.page == FLIGHT; j++)
            simulate(&a, (Input){0}, 1.f / 60);
        if (!a.walk.active || !a.walk.docked || a.page != FLIGHT || a.walk.station || a.nav || a.g.kills) {
            fprintf(stderr, "berth %d page %d nav %d kills %d time %.2f\n", i, a.page, a.nav, a.g.kills,
                    a.g.time);
            return 1;
        }
        float t = a.g.time;
        command(&a, SDLK_e);
        walk_tick(&a,0,0,0,0,1.65f);
        walk_tick(&a, 0, 0, 1, 0, .8f);
        if (!a.walk.station)
            return 1;
        walk_tick(&a, 0, 0, -1, 0, .78f);
        if (a.walk.station || a.g.time != t)
            return 1;
        command(&a, SDLK_e);
        walk_tick(&a,0,0,0,0,1.7f);
        command(&a, SDLK_F10);
        if (!a.market.moored || a.walk.active)
            return 1;
        for (int j = 0; j < 195; ++j)
            simulate(&a, (Input){.throttle = 1}, 1.f/60);
        if (a.walk.active || a.g.time <= t || a.g.mission != i % 3)
            return 1;
    }
    return 0;
}

static int undock_test(void) {
    for (int i = 0; i < 12; ++i) {
        App a = {.preview = true};
        load_profile(&a);
        int port = a.p.port = i % 3;
        a.p.realistic = i / 6;
        bool deck = (i / 3) % 2;
        if (deck)
            command(&a, SDLK_F10);
        command(&a, SDLK_F1);
        command(&a, SDLK_b);
        command(&a, SDLK_h);
        command(&a, SDLK_F13 + port);
        if (a.voyage.route || a.voyage.fast)
            return 1;
        command(&a, SDLK_SEMICOLON);
        if (!a.voyage.departing || !a.market.outbound)
            return 1;
        for (int j = 0; j < 80; ++j) {
            if (deck)
                deck_step(&a, 0, 0, 0, 0, .05f);
            else
                simulate(&a, (Input){0}, .05f);
        }
        Vec v = a.g.vel;
        if (a.walk.active != deck || a.walk.docked || a.market.moored || a.market.outbound ||
            a.voyage.departing || a.voyage.route || a.nav || a.g.hyper || a.spool ||
            a.mission != port || fabsf(voyage_range(&a, port) - 160) > .5f ||
            fabsf(v.x) + fabsf(v.y) + fabsf(v.z) > .1f)
            return 1;
    }
    return 0;
}
static int departure_test(void) {
    for (int i = 0; i < 4; ++i) {
        App a = {.preview = true};
        load_profile(&a);
        int port = a.p.port = i % 2 ? 1 : 0, dest = 1 - port;
        bool walking = i >= 2, fast = i != 1;
        if (walking)
            command(&a, SDLK_F10);
        command(&a, SDLK_F1);
        console_tick(&a, .3f);
        if (!preflight(&a) || !wrist_navigation(&a) || !(a.console.mask & 4))
            return 1;
        command(&a, SDLK_F13 + dest);
        if (fast)
            command(&a, SDLK_h);
        if (i == 3)
            command(&a, SDLK_F16);
        if (walking) {
            a.walk.hatch = 1;
            command(&a, SDLK_SEMICOLON);
            if (a.page != HOME || a.market.outbound)
                return 1;
            a.walk.hatch = 0;
            a.walk.x = .7f;
        }
        command(&a, SDLK_SEMICOLON);
        if (a.page != FLIGHT || !a.market.outbound || !a.voyage.departing ||
            a.walk.active != walking || a.walk.docked || a.mission != port)
            return 1;
        bool hyper = false;
        for (int t = 0; t < 3600 && !a.market.moored && !a.voyage.holding; ++t) {
            a.time += .05f;
            if (walking)
                deck_step(&a, 0, 0, 0, 0, .05f);
            else
                simulate(&a, (Input){0}, .05f);
            hyper |= a.g.hyper > 0;
        }
        if (a.mission != dest || hyper != fast || (i == 3 ? !a.voyage.holding : !a.market.moored) ||
            (walking && (!a.walk.active || a.walk.x != .7f))) {
            fprintf(stderr, "Departure %d sector %d nav %d range %.1f hyper %d hold %d moored %d\n",
                    i, a.mission, a.nav, voyage_range(&a, dest), hyper, a.voyage.holding, a.market.moored);
            return 1;
        }
    }
    App a = {.preview = true};
    load_profile(&a);
    free_flight(&a);
    command(&a, SDLK_F1);
    command(&a, SDLK_F17);
    a.g.hp = 50;
    int count = a.p.stock[0];
    command(&a, SDLK_F18);
    if (a.g.hp != 85 || a.p.stock[0] != count - 1)
        return 1;
    command(&a, SDLK_F17);
    command(&a, SDLK_F18);
    return a.g.hp != 85;
}

static int drive_test(void) {
    App run = {.preview = true};
    load_profile(&run);
    start_sortie(&run, 0);
    command(&run, SDLK_h);
    if (run.spool <= 0 || run.g.hyper > 0)
        return 1;
    command(&run, SDLK_h);
    if (run.spool > 0)
        return 1;
    command(&run, SDLK_h);
    run.g.energy = 20;
    simulate(&run, (Input){0}, 1.f / 60);
    if (run.spool > 0 || run.g.hyper > 0)
        return 1;
    run.g.energy = 100;
    command(&run, SDLK_h);
    for (int i = 0; i < 44; i++)
        simulate(&run, (Input){0}, 1.f / 60);
    if (!run.g.hyper || run.spool || run.wake.left)
        return 1;
    command(&run, SDLK_h);
    if (run.g.hyper || drive_visual(&run) >= 0 || run.wake.kind != WAKE_DRIVE)
        return 1;
    for (int i = 0; i < 60; i++)
        simulate(&run, (Input){0}, 1.f / 60);
    if (drive_visual(&run) != 0)
        return 1;
    free_flight(&run);
    command(&run, SDLK_g);
    if (!run.wake.left || run.wake.kind != WAKE_JUMP)
        return 1;
    command(&run, SDLK_g);
    simulate(&run, (Input){0}, .1f);
    float remaining = run.wake.left;
    command(&run, SDLK_g);
    return run.wake.left != remaining || remaining >= 1;
}
static int campaign_test(void) {
    for (int mode = 1; mode <= 3; mode++) {
        int count = mode == 3 ? 3 : 1;
        for (int id = 0; id < count; id++) {
            App run = {.preview = true};
            load_profile(&run);
            run.p.model = 2;
            run.p.owned = 7;
            run.p.level = 0;
            command(&run, SDLK_RETURN);
            for (int n = 0; n < mode; n++)
                command(&run, SDLK_RIGHT);
            for (int n = 0; n < id; n++)
                command(&run, SDLK_DOWN);
            command(&run, SDLK_RETURN);
            int choices = 0;
            for (int i = 0; i < 12000 && run.page == FLIGHT; i++) {
                if (run.op == 5) {
                    choices++;
                    command(&run, SDLK_2);
                }
                pilot(&run);
                if (mode == 1 && run.wave >= 4)
                    break;
            }
            printf("Mode %d sector %d wave %d status %d choices %d earned %d CR\n", mode, id, run.wave,
                   run.g.status, choices, run.p.credits);
            if (!run.p.credits)
                return 1;
            if (mode == 1) {
                if (run.wave < 4 || run.career.wave_paid != 3)
                    return 1;
            } else if (run.g.status != 1 || run.page != REPORT)
                return 1;
            if (mode == 2 && (choices != 2 || run.p.missions != 3 || run.p.trophies[0] != 7))
                return 1;
        }
    }
    App run = {.preview = true};
    load_profile(&run);
    run.p.credits = 1000;
    command(&run, SDLK_m);
    command(&run, SDLK_RETURN);
    if (run.p.freight != 1 || run.op || run.p.credits >= 1000)
        return 1;
    command(&run, SDLK_RETURN);
    command(&run, SDLK_RETURN);
    command(&run, SDLK_p);
    for (int i = 0; i < 1800 && !run.p.trips && run.page == FLIGHT; i++)
        simulate(&run, (Input){0}, 1.f / 60);
    printf("Freight delivery: %d trips / %d CR\n", run.p.trips, run.p.credits);
    return run.p.trips != 1 || run.p.port != 1 || run.p.credits <= 1000;
}

static bool gallery(App *a) {
    const char *screens[] = {"", "guild.ppm", "fleet.ppm", "market.ppm", "gear.ppm"};
    command(a, SDLK_RETURN);
    a->time += 1;
    for (int i = 1; i <= 4; i++) {
        open_ops(a, i);
        if (!frame(a, screens[i]))
            return false;
        command(a, SDLK_ESCAPE);
    }
    command(a, SDLK_F2);
    a->time++;
    App style = *a;
    style.row = 2;
    style.p.detailed = 2;
    if (!frame(&style, "cinema-settings.ppm"))
        return false;
    if (!frame(a, "settings.ppm"))
        return false;
    command(a, SDLK_ESCAPE);
    command(a, SDLK_F3);
    a->time++;
    if (!frame(a, "english.ppm"))
        return false;
    command(a, SDLK_F3);
    App demo = *a;
    demo.page = HANGAR;
    {
        App show = demo;
        show.row = 4;
        show.time += 2;
        if (!frame(&show, "showroom.ppm"))
            return false;
        show.p.detailed = 2;
        if (!frame(&show, "cinema-ship.ppm"))
            return false;
        // The short Swift has the largest pressure-hull fit multiplier.
        // Check the shoulder fins against its roof as well as the wide Helios.
        show.row = 1;
        if (!frame(&show, "cinema-swift.ppm"))
            return false;
        show.row = 4;
        show.p.detailed = 1;
        command(&show, SDLK_h);
        if (!show.walk.yard || !frame(&show, "helios.ppm"))
            return false;
        show.walk.x = -hull_beam(4) * .5f - 4;
        show.walk.z = -7;
        show.walk.yaw = -1.15f;
        show.walk.pitch = .33f;
        if (!frame(&show, "workshop.ppm"))
            return false;
    }
    demo.row = 2;
    demo.time += 2;
    command(&demo, SDLK_TAB);
    if (!demo.compare_hulls || !frame(&demo, "comparison.ppm"))
        return false;
    command(&demo, SDLK_ESCAPE);
    if (demo.compare_hulls || demo.page != HANGAR)
        return false;
    {
        App hangar = demo;
        hangar.p.credits = 8760;
        hangar.p.owned |= 4;
        hangar.p.model = 2;
        hangar.p.refit[2] = 1;
        hangar.row = 6;
        command(&hangar, SDLK_RETURN);
        if (!hangar.refit_offer || !frame(&hangar, "refit.ppm"))
            return false;
        command(&hangar, SDLK_ESCAPE);
        tap(&hangar, 1130, 584, true);
        command(&hangar, SDLK_RIGHT);
        command(&hangar, SDLK_DOWN);
        command(&hangar, SDLK_LEFT);
        if (!hangar.parts_open || !frame(&hangar, "parts.ppm"))
            return false;
        hangar.p.refit[2] = 3;
        command(&hangar, SDLK_x);
        if (!frame(&hangar, "ultimate.ppm"))
            return false;
        command(&hangar, SDLK_ESCAPE);
        if (hangar.parts_open || hangar.p.parts[2][0])
            return false;
        command(&hangar, SDLK_c);
        command(&hangar, SDLK_RIGHT);
        command(&hangar, SDLK_RETURN);
        if (hangar.parts_open || hangar.p.parts[2][0] != 1 || hangar.p.parts[0][0])
            return false;
    }
    demo.page = HOME;
    {
        App plan = {.preview = true};
        load_profile(&plan);
        plan.p.detailed = 2;
        command(&plan, SDLK_F1);
        command(&plan, SDLK_b);
        command(&plan, SDLK_h);
        plan.time += .5f;
        console_tick(&plan, .5f);
        if (!preflight(&plan) || !frame(&plan, "departure.ppm"))
            return false;
        command(&plan, SDLK_SEMICOLON);
        for (int i = 0; i < 75; ++i) {
            plan.time += .05f;
            simulate(&plan, (Input){0}, .05f);
        }
        command(&plan, SDLK_F17);
        if (!plan.console.operations || !frame(&plan, "wrist-ops.ppm"))
            return false;
    }
    {
        App raid = {.preview = true};
        load_profile(&raid);
        raid.p.port = 2;
        raid.p.level = 1;
        raid.p.detailed = 2;
        free_flight(&raid);
        for (int i = 0; i < 400 && !raid.interdict.raiders; i++) {
            raid.time += .05f;
            interdict_tick(&raid, (Input){0}, .05f);
        }
        if (!raid.interdict.raiders || !frame(&raid, "umbra-raid.ppm"))
            return false;
    }
    {
        App salvage = {.preview = true};
        load_profile(&salvage);
        salvage.p.carrier = 1;
        salvage.p.detailed = 2;
        free_flight(&salvage);
        salvage.p.view = 3;
        salvage.g.yaw = salvage.g.pitch = 0;
        salvage.g.unit_count = 2;
        salvage.g.units[1] = (Unit){.pos = {0, 0, 88}, .hp = 10};
        damage_unit(&salvage.g, 1, 22);
        recovery_tick(&salvage, 2.5f);
        salvage.g.units[0] = (Unit){.pos = {-4, 0, 46}, .kind = 1, .hp = 10};
        damage_unit(&salvage.g, 0, 16);
        recovery_tick(&salvage, .9f);
        salvage.time += 2;
        command(&salvage, SDLK_F1);
        console_tick(&salvage, .3f);
        command(&salvage, SDLK_F21);
        if (!salvage.console.recovery || !frame(&salvage, "recovery.ppm"))
            return false;
    }
    {
        App home = demo;
        command(&home, SDLK_p);
        command(&home, SDLK_F1);
        deck_step(&home, 0, 0, 0, 0, .3f);
        if (!home.walk.station || !pointer_allowed(&home) || home.console.travel[2] < 1 ||
            !frame(&home, "wrist-home.ppm"))
            return false;
    }
    demo.p.model = 2;
    command(&demo, SDLK_F10);
    demo.walk.z = -4.2f;
    demo.walk.yaw = 3.14159265f;
    demo.walk.pitch = -.06f;
    if (!frame(&demo, "atlas.ppm"))
        return false;
    start_sortie(&demo, 2);
    demo.time += 1;
    command(&demo, SDLK_F7);
    if (!frame(&demo, "heavy.ppm"))
        return false;
    demo = *a;
    demo.time += 2;
    command(&demo, SDLK_F10);
    demo.walk.x = -1.42f;
    demo.walk.z = -.23f;
    demo.walk.yaw = -1.5707963f;
    if (!frame(&demo, "reactor.ppm"))
        return false;
    demo.walk.x = 0;
    demo.walk.z = 3;
    demo.walk.yaw = 3.14159265f;
    if (!demo.walk.active || !frame(&demo, "cabin.ppm"))
        return false;
    walk_tick(&demo, 0, 0, 1, 0, 1.94f + deck_extension(demo.p.model) / 3.7f);
    command(&demo, SDLK_e);
    walk_tick(&demo,0,0,0,0,1.2f);
    if (!frame(&demo, "airlock.ppm"))
        return false;
    walk_tick(&demo, 0, 0, 1, 0, 1.45f);
    if (!demo.walk.station || !frame(&demo, "station.ppm"))
        return false;
    demo.walk.x = -6.1f;
    demo.walk.z = -3.23f;
    demo.walk.yaw = -1.5707963f;
    if (!frame(&demo, "trade-counter.ppm"))
        return false;
    command(&demo, SDLK_e);
    if (demo.op != 3)
        return false;
    command(&demo, SDLK_ESCAPE);
    demo.p.realistic = 1;
    start_sortie(&demo, 1);
    demo.time += 1;
    command(&demo, SDLK_F6);
    for (int i = 0; i < 80; i++)
        simulate(&demo, (Input){.throttle = 1, .strafe = .42f}, 1.f / 120);
    if (!frame(&demo, "realflight.ppm"))
        return false;
    command(&demo, SDLK_F2);
    command(&demo, SDLK_END);
    command(&demo, SDLK_UP);
    command(&demo, SDLK_RETURN);
    if (!demo.p.wrist_mission || !frame(&demo, "wrist-settings.ppm"))
        return false;
    command(&demo, SDLK_ESCAPE);
    command(&demo, SDLK_ESCAPE);
    demo.time += 1;
    console_tick(&demo, .25f);
    if (!wrist_mission_active(&demo) || demo.console.mask != 4 || !frame(&demo, "wrist-flight.ppm"))
        return false;
    {
        App desk = demo;
        command(&desk, SDLK_k);
        console_tick(&desk, .25f);
        if (desk.console.mask != 7 || !frame(&desk, "workspace.ppm"))
            return false;
        {
            App layout = desk;
            command(&layout, SDLK_F4);
            layout.helm.hand = true;
            layout.console.layout = true;
            if (!console_grab(&layout, 220, 838, false))
                return false;
            float track[] = {459, 785, 1037, 1170};
            for (int j = 0; j < 4; j++) {
                if (!console_grab(&layout, track[j], 862, false))
                    return false;
                console_move(&layout, track[j], 862);
                console_drop(&layout);
            }
            layout.helm.dx = 370;
            layout.helm.dy = 412;
            if (layout.p.hud_yaw[1] != -17 || layout.p.hud_pitch[1] != 7 ||
                layout.p.hud_roll[1] != 10 || layout.p.hud_orbit[1] != -134 ||
                layout.p.hud_orbit[0] || !frame(&layout, "hud-orbit.ppm"))
                return false;
            if (!console_grab(&layout, 1450, 840, false) || layout.p.hud_orbit[1] ||
                layout.p.hud_yaw[1] || layout.p.hud_pitch[1] || layout.p.hud_roll[1])
                return false;
        }
        {
            App away = desk;
            command(&away, SDLK_F10);
            away.walk.z = -2.8f;
            away.walk.yaw = 3.14159265f;
            away.walk.pitch = -.08f;
            deck_step(&away, 0, 0, 0, 0, .05f);
            if (!wrist_mission_active(&away) || !pointer_allowed(&away) ||
                !frame(&away, "wrist-away.ppm"))
                return false;
            command(&away, SDLK_7);
            if (away.g.priority != 2)
                return false;
            command(&away, SDLK_F10);
            if (away.walk.active || away.console.mask != 7)
                return false;
        }
        int first = used;
        box(224, 30, 1, 1, 0xffffffff);
        glass_project(&desk, 0, first);
        float x = batch[first].x, y = batch[first].y;
        used = first;
        if (!console_grab(&desk, x, y, false))
            return false;
        console_move(&desk, x+92, y-88);
        if (!frame(&desk, "reposition.ppm"))
            return false;
    }
    {
        App nova = demo;
        nova.p.wrist_mission = 0;
        console_tick(&nova, .25f);
        nova.g.energy = 100;
        nova.g.vel = (Vec){0};
        for (int i = 0; i < 250; ++i) {
            eclipse_input(&nova, true, 1.f/120);
            simulate(&nova, (Input){.track = 1}, 1.f/120);
        }
        eclipse_input(&nova, false, 1.f/120);
        for (int i = 0; i < 16; ++i)
            simulate(&nova, (Input){0}, 1.f/120);
        if (!nova.eclipse_lock || !frame(&nova, "starfall.ppm"))
            return false;
    }
    command(&demo, SDLK_F4);
    demo.look_yaw = -.475f;
    demo.look_pitch = -.1f;
    demo.helm.zoom = .78f;
    if (!frame(&demo, "wrist-mission.ppm"))
        return false;
    command(&demo, SDLK_F4);
    command(&demo, SDLK_F1);
    console_tick(&demo, .3f);
    if (demo.console.mask || !wrist_mission_active(&demo))
        return false;
    command(&demo, SDLK_F5);
    console_tick(&demo, .25f);
    if (wrist_mission_active(&demo))
        return false;
    command(&demo, SDLK_F6);
    console_tick(&demo, .25f);
    if (demo.console.mask != 4)
        return false;
    command(&demo, SDLK_HOME);
    console_tick(&demo, .25f);
    if (demo.console.mask || wrist_mission_active(&demo))
        return false;
    demo.p.wrist_mission = 0;
    command(&demo, SDLK_F6);
    command(&demo, SDLK_F4);
    demo.look_pitch = -.83f;
    {
        App hands = demo;
        hands.stick = (Vec){0};
        hands.helm.hand = true;
        hands.g.focal = focal_length(&hands.p);
        float c = cosf(hands.look_pitch), s = sinf(hands.look_pitch);
        float depth = c * .357f - s * .43f;
        hands.helm.dx = hands.g.focal * .245f / depth;
        hands.helm.dy = hands.g.focal * (.43f * c + s * .357f) / depth;
        if (helm_select(&hands) || hands.grip != 2)
            return false;
        Input in = {0};
        helm_drag(&hands, &in, 83, -48);
        for (int i = 0; i < 12; i++)
            simulate(&hands, in, 1.f / 120);
        if (!frame(&hands, "grips.ppm"))
            return false;
    }
    demo.look_pitch = -.47f;
    if (!frame(&demo, "bridge.ppm"))
        return false;
    App linked = demo;
    command(&linked, SDLK_F4);
    command(&linked, SDLK_k);
    console_tick(&linked, .25f);
    for (int i = 0; i < 480 && linked.page == FLIGHT; i++) {
        simulate(&linked,
                 (Input){.throttle = .5f, .fire = (i % 200) < 110, .boost = i % 140 < 60, .track = 1},
                 1.f / 120);
    }
    if (linked.page != FLIGHT || !frame(&linked, "panels.ppm"))
        return false;
    used = mesh_count = 0;
    repeater_draw(&linked);
    if (!gpu_frame(batch, used, (Sky){.focal = 730}, "telemetry.ppm"))
        return false;
    linked.g.bolt_count = 1;
    linked.g.vel = (Vec){0};
    linked.g.boost = 100;
    linked.g.bolts[0] =
        (EnemyBolt){.pos = linked.g.pos, .vel = {0, 0, -300}, .life = 2, .damage = 10, .guard = -1};
    linked.g.bolts[0].pos.z += 35;
    if (evade_window(&linked.g) <= 0)
        return false;
    command(&linked, SDLK_COMMA);
    if (linked.g.counter != 1.5f || linked.g.boost != 80 || !frame(&linked, "counter.ppm"))
        return false;
    Vec aim = helm_target(12);
    demo.look_yaw = atan2f(aim.x, aim.z);
    demo.look_pitch = atan2f(aim.y, hypotf(aim.x, aim.z));
    demo.helm.zoom = demo.helm.goal = .75f;
    if (helm_focus(&demo) != 12)
        return false;
    command(&demo, helm_select(&demo));
    if (demo.g.priority != 1 || !frame(&demo, "switch.ppm"))
        return false;
    demo.helm.zoom = demo.helm.goal = 0;
    command(&demo, SDLK_k);
    console_tick(&demo, .25f);
    demo.look_pitch = -.04f;
    demo.look_yaw = .54f;
    if (!frame(&demo, "glass.ppm"))
        return false;
    command(&demo, SDLK_k);
    console_tick(&demo, .25f);
    demo.look_pitch = -.16f;
    demo.look_yaw = -.23f;
    demo.helm.hand = true;
    demo.helm.zoom = .55f;
    demo.helm.dx = -75;
    demo.helm.dy = 126;
    command(&demo, SDLK_F1);
    console_tick(&demo, .25f);
    if (!frame(&demo, "palm.ppm"))
        return false;
    command(&demo, SDLK_F1);
    console_tick(&demo, .25f);
    demo.helm.hand = false;
    demo.helm.dx = demo.helm.dy = demo.helm.zoom = 0;
    demo.look_pitch = 0;
    demo.look_yaw = 1.25f;
    if (!frame(&demo, "freelook.ppm"))
        return false;
    command(&demo, SDLK_F8);
    if (!frame(&demo, "frameless.ppm"))
        return false;
    demo.g.pos = (Vec){244, 70, 337};
    demo.g.yaw = .69f;
    demo.g.pitch = .19f;
    if (!frame(&demo, "haven.ppm"))
        return false;
    command(&demo, SDLK_HOME);
    if (!frame(&demo, "observer.ppm"))
        return false;
    command(&demo, SDLK_END);
    if (!frame(&demo, "front.ppm"))
        return false;
    command(&demo, SDLK_END);
    App team = demo;
    team.p.staff = 7;
    command(&team, SDLK_BACKSPACE);
    command(&team, SDLK_2);
    command(&team, SDLK_UP);
    command(&team, SDLK_RIGHT);
    if (team.p.seat[2] != 2 || !frame(&team, "crew.ppm"))
        return false;
    command(&team, SDLK_RETURN);
    command(&team, SDLK_9);
    command(&team, SDLK_4);
    if (!frame(&team, "orders.ppm"))
        return false;
    command(&team, SDLK_4);
    if (!frame(&team, "send.ppm"))
        return false;
    command(&team, SDLK_RETURN);
    if (team.crew.directive[2] != 3 || team.crew.orders)
        return false;
    command(&team, SDLK_9);
    command(&team, SDLK_4);
    command(&team, SDLK_3);
    command(&team, SDLK_RETURN);
    command(&team, SDLK_9);
    command(&team, SDLK_1);
    command(&team, SDLK_1);
    command(&team, SDLK_RETURN);
    command(&team, SDLK_9);
    command(&team, SDLK_7);
    command(&team, SDLK_RETURN);
    if (team.crew.directive[2] != 3)
        return false;
    command(&team, SDLK_9);
    if (!frame(&team, "order-list.ppm"))
        return false;
    demo.p.detailed = 0;
    demo.p.structures = 0;
    command(&demo, SDLK_F5);
    if (!frame(&demo, "classic.ppm"))
        return false;
    App sample = *a;
    sample.p.credits = 8000;
    sample.p.rep = 350;
    sample.p.claims = 3;
    command(&sample, SDLK_j);
    if (sample.op != 9 || !frame(&sample, "journal.ppm"))
        return false;
    command(&sample, SDLK_ESCAPE);
    command(&sample, SDLK_d);
    for (int i = 0; i < 6; i++) {
        command(&sample, SDLK_RETURN);
        command(&sample, SDLK_DOWN);
    }
    sample.cursor = 1;
    sample.notice_until = 0;
    if (sample.p.staff != 7 || sample.p.estate != 3 || !frame(&sample, "homestead.ppm"))
        return false;
    {
        App loft = sample;
        loft.p.detailed = 2;
        command(&loft, SDLK_h);
        loft.time += 1;
        if (!loft.residence || !frame(&loft, "residence.ppm"))
            return false;
        command(&loft, SDLK_f);
        command(&loft, SDLK_RIGHT);
        if (!frame(&loft, "furniture.ppm"))
            return false;
        command(&loft, SDLK_RETURN);
        loft.p.owned = 31;
        loft.p.model = 4;
        loft.p.credits = 5000;
        command(&loft, SDLK_j);
        command(&loft, SDLK_RETURN);
        loft.time += 1;
        if (!loft.p.annex || !frame(&loft, "annex.ppm"))
            return false;
        command(&loft, SDLK_j);
        loft.walk.x = .3f;
        loft.walk.z = 1.6f;
        loft.walk.yaw = -2.22f;
        loft.walk.pitch = -.18f;
        if (!frame(&loft, "loft.ppm"))
            return false;
    }
    command(&sample, SDLK_ESCAPE);
    command(&sample, SDLK_n);
    if (sample.op != 7 || !frame(&sample, "chart.ppm"))
        return false;
    {
        App trip = sample;
        command(&trip, SDLK_d);
        passage_tick(&trip, trip.travel * .6f);
        if (!trip.dock_on_arrival || !frame(&trip, "dock-route.ppm"))
            return false;
        passage_tick(&trip, trip.travel);
        for (int i = 0; i < 14; i++) {
            trip.time += 1.f / 60;
            simulate(&trip, (Input){0}, 1.f / 60);
        }
        if (!trip.wake.left || !frame(&trip, "warp-exit.ppm"))
            return false;
    }
    command(&sample, SDLK_RETURN);
    passage_tick(&sample, sample.travel * .48f);
    if (sample.op != 8 || !frame(&sample, "lane.ppm"))
        return false;
    command(&sample, SDLK_ESCAPE);
    command(&sample, SDLK_RIGHT);
    sample.cursor = 2;
    command(&sample, SDLK_RETURN);
    passage_tick(&sample, sample.travel * .45f);
    if (sample.op != 8 || !frame(&sample, "gateway.ppm"))
        return false;
    command(&sample, SDLK_RETURN);
    command(&sample, SDLK_g);
    simulate(&sample, (Input){0}, 1.f / 60);
    sample.time += 1;
    sample.notice_until = 0;
    if (sample.interdict.left <= 0 || !frame(&sample, "ambush.ppm"))
        return false;
    for (int i = 0; i < 4; i++) {
        sample = *a;
        sample.mode = i == 3 ? 0 : 2;
        sample.wave = 1;
        sample.p.count = 0;
        sample.p.view = 3;
        start_sortie(&sample, i == 3 ? 2 : i);
        int flagship = i == 3 ? 0 : sample.battle.boss;
        if (flagship < 0)
            return false;
        Vec pos = sample.g.units[flagship].pos;
        sample.g.pos = (Vec){pos.x - 100, pos.y + 54, pos.z - 76};
        sample.g.yaw = atan2f(100, 76);
        sample.g.pitch = -atan2f(54, hypotf(100, 76));
        sample.time += 1;
        if (!frame(&sample, (const char *[]){"iris.ppm", "moloch.ppm", "zenith.ppm", "aegis.ppm"}[i]))
            return false;
    }
    sample = *a;
    open_ops(&sample, 4);
    command(&sample, SDLK_TAB);
    command(&sample, SDLK_RIGHT);
    command(&sample, SDLK_RETURN);
    tap(&sample, 1080, 391, true);
    tap(&sample, 822, 542, true);
    tap(&sample, 820, 681, true);
    command(&sample, SDLK_4);
    if (!sample.p.linked || sample.p.mask != 7)
        return false;
    tap(&sample, 275, 673, true);
    if (sample.p.mask != 15 || sample.p.module[0] != 1 || sample.p.module[1] != 2 ||
        sample.p.module[2] != 1 || sample.p.module[3] != 1 || !frame(&sample, "modules.ppm"))
        return false;
    command(&sample, SDLK_ESCAPE);
    command(&sample, SDLK_ESCAPE);
    start_sortie(&sample, 1);
    command(&sample, SDLK_F6);
    sample.time += 1;
    simulate(&sample, (Input){.fire = 1}, 1.f / 60);
    for (int slot = 0; slot < 4; slot++)
        if (!sample.arsenal.flash[slot])
            return false;
    if (!sample.arsenal.jam || !frame(&sample, "linked.ppm"))
        return false;
    command(&sample, SDLK_i);
    if (sample.p.linked)
        return false;
    start_sortie(&sample, 1);
    command(&sample, SDLK_F6);
    command(&sample, SDLK_0);
    sample.time += 3;
    simulate(&sample, (Input){.fire = 1}, 1.f / 60);
    command(&sample, SDLK_3);
    simulate(&sample, (Input){.fire = 1}, 1.f / 60);
    if (sample.arsenal.selected || !sample.arsenal.flash[0] || !sample.arsenal.flash[2] ||
        sample.arsenal.flash[1] || sample.arsenal.flash[3] || !frame(&sample, "direct.ppm"))
        return false;
    for (int s = 1; s < 4; s++) {
        start_sortie(&sample, 1);
        sample.time += 1;
        command(&sample, SDLK_F5);
        command(&sample, SDLK_1 + s);
        simulate(&sample, (Input){.fire = 1}, 1.f / 60);
        for (int j = 0; j < 6; j++)
            simulate(&sample, (Input){0}, 1.f / 60);
        if (!sample.arsenal.flash[s] ||
            !frame(&sample, (const char *[]){"", "aurora.ppm", "frost.ppm", "eclipse.ppm"}[s]))
            return false;
    }
    for (int slot = 0; slot < 4; slot++) {
        sample.p.module[slot] = 3;
        start_sortie(&sample, 1);
        sample.time += 1;
        command(&sample, SDLK_F5);
        command(&sample, SDLK_1 + slot);
        simulate(&sample, (Input){.fire = 1}, 1.f / 60);
        for (int j = 0; j < (slot ? 5 : 1); j++)
            simulate(&sample, (Input){0}, 1.f / 60);
        if (!sample.arsenal.flash[slot] ||
            !frame(&sample, (const char *[]){"comet.ppm", "brand.ppm", "dawn.ppm", "echo.ppm"}[slot]))
            return false;
    }
    a->mode = 2;
    a->wave = 1;
    start_sortie(a, 0);
    for (int i = 0; i < 150; i++)
        pilot(a);
    a->time += 2.5f;
    if (!frame(a, "hunt.ppm"))
        return false;
    a->mode = 1;
    a->p.count = 120;
    for (int i = 0; i < 120; i++)
        a->p.wing[i] =
            (Wing){.active = 1, .model = i % 5, .chip = i % 5, .part = i % 4, .chips = 31, .parts = 15};
    start_sortie(a, 1);
    a->p.view = 0;
    for (int i = 0; i < 60; i++)
        pilot(a);
    a->time += 1;
    if (a->deployed != 120 || !frame(a, "armada.ppm"))
        return false;
    App window = *a;
    window.p.detailed = 1;
    command(&window, SDLK_F10);
    window.walk.x = 1.5f;
    window.walk.z = -1.6f;
    window.walk.yaw = 1.57f;
    if (!frame(&window, "fleet-window.ppm"))
        return false;
    command(a, SDLK_F9);
    Game snapshot = a->g;
    return a->cinematic && frame(a, "orbit.ppm") && !memcmp(&snapshot, &a->g, sizeof snapshot);
}

static bool dock_gallery(void) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.detailed = a.p.structures = 1;
    start_sortie(&a, 1);
    command(&a, SDLK_F6);
    command(&a, SDLK_INSERT);
    for (int i = 0; i < 360; i++) {
        a.time += 1.f / 60;
        simulate(&a, (Input){0}, 1.f / 60);
        if (i > 150 && a.copilot.flash > .19f)
            break;
    }
    if (!a.copilot.last_mask || !frame(&a, "auto.ppm"))
        return false;
    start_sortie(&a, 1);
    command(&a, SDLK_RETURN);
    for (int i = 0; i < 900 && a.market.clamp_time < .45f; i++) {
        a.time += 1.f / 60;
        simulate(&a, (Input){0}, 1.f / 60);
    }
    if (!a.market.clamp_time || !frame(&a, "docking.ppm"))
        return false;
    a.p.detailed = 2;
    if (!frame(&a, "cinema-dock.ppm"))
        return false;
    a.p.detailed = 1;
    for (int i = 0; i < 120 && !a.walk.active; i++) {
        a.time += 1.f / 60;
        simulate(&a, (Input){0}, 1.f / 60);
    }
    App comparison = {.preview = true};
    load_profile(&comparison);
    comparison.p.port = 1;
    free_flight(&comparison);
    berth_request(&comparison);
    for (int i = 0; i < 165; i++)
        simulate(&comparison, (Input){0}, 1.f / 60);
    comparison.time += 2.75f;
    comparison.p.detailed = 2;
    if (!frame(&comparison, "cinema-port.ppm"))
        return false;
    if (!a.walk.docked || !frame(&a, "gangway.ppm"))
        return false;
    {
        App bay = a;
        command(&bay, SDLK_F10);
        bay.p.view = 1;
        bay.notice_until = 0;
        if (bay.walk.active || !frame(&bay, "moored.ppm"))
            return false;
        for (int i = 0; i < 70; i++) {
            bay.time += 1.f / 60;
            simulate(&bay, (Input){.throttle = 1}, 1.f / 60);
        }
        if (!bay.market.outbound || !frame(&bay, "launch.ppm"))
            return false;
    }
    command(&a, SDLK_e);
    walk_tick(&a,0,0,0,0,1.65f);
    walk_tick(&a, 0, 0, 1, 0, 1.89f);
    if (!a.walk.station || !frame(&a, "ringport.ppm"))
        return false;
    {
        App port = a;
        command(&port, SDLK_F1);
        deck_step(&port, 0, 0, 0, 0, .3f);
        if (!pointer_allowed(&port) || !frame(&port, "wrist-port.ppm"))
            return false;
        command(&port, SDLK_F1);
        if (pointer_allowed(&port))
            return false;
    }
    a.walk.x = 6.4f;
    a.walk.z = 5;
    a.walk.yaw = 1.5707963f;
    if (!frame(&a, "service.ppm"))
        return false;
    a.page = HOME;
    a.walk.active = false;
    a.p.port = 2;
    command(&a, SDLK_p);
    return a.walk.station && frame(&a, "umbra.ppm");
}

static int route_controls_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.seat[2] = 1;
    a.p.hud_roll[2] = 8;
    command(&a, SDLK_F8);
    command(&a, SDLK_F6);
    command(&a, SDLK_F4);
    command(&a, SDLK_F1);
    console_tick(&a, .3f);
    a.look_yaw = -.22f;
    a.look_pitch = -.1f;
    a.helm.hand = true;
    a.g.focal = focal_length(&a.p);
    if (!hand_view(&a) || !wrist_navigation(&a))
        return 1;

    // Exercise both input paths using screen positions from the rendered glass.
    // The last click cancels a real approach, independently of route guidance.
    const struct {
        int u, v;
        SDL_Keycode key;
    } clicks[] = {{150, -192, SDLK_F13}, {150, -146, SDLK_F14},      {150, -100, SDLK_F15},
                  {120, -44, SDLK_F16},  {340, -44, SDLK_SEMICOLON}, {340, -44, SDLK_SEMICOLON}};
    for (int deck = 0; deck < 2; ++deck) {
        if (deck) {
            command(&a, SDLK_F10);
            a.walk.yaw = 2.6f;
            a.walk.z = -2;
            a.walk.zoom = .5f;
            a.g.focal = focal_length(&a.p) * (1 + a.walk.zoom);
            if (!a.walk.active || hand_view(&a))
                return 1;
        }
        if (!pointer_active(&a, true))
            return 1;
        bool hold = a.voyage.hold_short;
        for (size_t i = 0; i < SDL_arraysize(clicks) + deck; ++i) {
            size_t k = SDL_min(i, SDL_arraysize(clicks) - 1);
            if (i == SDL_arraysize(clicks)) {
                berth_request(&a);
                if (!a.market.approach)
                    return 1;
            }
            int first = used;
            box(clicks[k].u, clicks[k].v, 1, 1, 0xffffffff);
            glass_project(&a, 2, first);
            if (used == first)
                return 1;
            float x = roundf(batch[first].x), y = roundf(batch[first].y);
            used = first;
            if (x < 0 || x >= 1600 || y < 0 || y >= 900 || console_grab(&a, x, y, false))
                return 1;
            a.helm.dx = x - 800;
            a.helm.dy = y - 450;
            SDL_Keycode key = deck ? console_hit(&a, x, y) : helm_select(&a);
            if (key != clicks[k].key)
                return 1;
            command(&a, key);
            if ((i < 3 && a.voyage.route != (int)i + 1) || (i == 3 && a.voyage.hold_short == hold) ||
                a.nav != (i == 4 ? 3 : 0) || a.market.approach)
                return 1;
        }
    }

    // Orders capture input without moving the pilot or pausing the simulation.
    command(&a, SDLK_9);
    if (!a.crew.orders || pointer_allowed(&a))
        return 1;
    float time = a.g.time;
    deck_step(&a, 30, 20, 1, 1, .08f);
    if (a.g.time <= time || a.walk.z != -2 || a.walk.yaw != 2.6f)
        return 1;
    command(&a, SDLK_4); // Engineering
    command(&a, SDLK_4); // Cooling
    if (a.crew.step != 2 || a.crew.directive[2])
        return 1;
    orders_mouse(&a, 1010, 598, true);
    if (a.crew.orders || a.crew.directive[2] != 3 || !pointer_allowed(&a))
        return 1;
    command(&a, SDLK_9);
    command(&a, SDLK_ESCAPE);
    return a.crew.orders || !a.walk.active || a.page != FLIGHT || !wrist_navigation(&a);
}

static int skywalk_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    command(&a, SDLK_p);
    Walk *w = &a.walk;
    deck_step(&a, 0, 0, 1, 0, 10.5f);
    if (w->z < 42 || !w->station)
        return 1;
    command(&a, SDLK_e);
    if (a.op != 10 || !a.observatory.active)
        return 1;
    tap(&a, 1149, 375, true);
    observatory_tick(&a, 1.14f);
    tap(&a, 981, 540, true);
    if (a.observatory.stage != 1)
        return 1;
    command(&a, SDLK_ESCAPE);
    if (a.op || a.observatory.active || w->z < 42)
        return 1;
    for (int i = -1; i <= 1; i += 2) {
        w->x = i * 12;
        w->z = 31;
        w->yaw = i * 1.5707963f;
        command(&a, SDLK_e);
        if (a.op != (i < 0 ? 9 : 7))
            return 1;
        command(&a, SDLK_ESCAPE);
        w->yaw = 0;
        deck_step(&a, 0, 0, -1, 0, 3);
        if (w->z < 23.5f || fabsf(w->x) < 11)
            return 1;
    }
    w->x = 0;
    deck_step(&a, 0, 0, -1, 0, 6);
    return !w->station || w->z > 0;
}

static int inspection_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    command(&a, SDLK_p);
    command(&a, SDLK_ESCAPE);
    a.page = HANGAR;
    a.row = 4;
    int money = a.p.credits, model = a.p.model, owned = a.p.owned;
    tap(&a, 1370, 580, true);
    if (!a.walk.yard || a.inspection_model != 4)
        return 1;
    for (int i = 0; i < 5; i++) {
        command(&a, SDLK_RIGHT);
        command(&a, SDLK_SPACE);
        if (!a.walk.active || a.inspection_model != i || a.walk.yard_time >= 0)
            return 1;
        deck_step(&a, 0, 0, 1, 0, .2f);
    }
    command(&a, SDLK_ESCAPE);
    if (a.walk.active || a.row != 4 || a.page != HANGAR || a.p.model != model || a.p.owned != owned ||
        a.p.credits != money)
        return 1;
    command(&a, SDLK_ESCAPE);
    command(&a, SDLK_F10);
    return !a.walk.active || !a.walk.station || a.walk.yard;
}

static int living_test(void) {
    App home = {.preview = true};
    load_profile(&home);
    command(&home, SDLK_p);
    home.walk.yaw = .67f;
    command(&home, SDLK_ESCAPE);
    if (home.page != HOME || home.walk.active)
        return 1;
    command(&home, SDLK_F10);
    if (!home.walk.active || !home.walk.station || home.walk.yaw != .67f)
        return 1;
    App a = {.preview = true};
    load_profile(&a);
    for (int i = 0; i < 30; i++) {
        a.page = HOME;
        a.p.model = i % 5;
        a.p.port = (i / 5) % 3;
        a.p.realistic = i / 15;
        command(&a, SDLK_F8);
        if (!a.cruising || a.g.target != -1 || a.page != FLIGHT)
            return 1;
        for (int j = 0; j < 1000 && !a.walk.active; j++)
            simulate(&a, (Input){.throttle = 1}, 1.f / 60);
        if (!a.walk.active || !a.walk.docked || a.p.missions || a.reward) {
            fprintf(stderr, "manual docking %d failed: %.2fs, status %d\n", i, a.g.time, a.g.status);
            return 1;
        }
        command(&a, SDLK_e);
        deck_step(&a,0,0,0,0,1.65f);
        deck_step(&a, 0, 0, 1, 0, 1);
        if (!a.walk.station)
            return 1;
        command(&a, SDLK_ESCAPE);
        if (a.page != PAUSE || a.walk.active)
            return 1;
        command(&a, SDLK_F10);
        if (!a.walk.active || !a.walk.station || !a.walk.opening)
            return 1;
        deck_step(&a, 0, 0, -1, 0, 1);
        command(&a, SDLK_F10);
        if (!a.walk.active)
            return 1;
        command(&a, SDLK_e);
        deck_step(&a,0,0,0,0,1.7f);
        command(&a, SDLK_F10);
        if (a.walk.active)
            return 1;
        for (int j = 0; j < 225; j++)
            simulate(&a, (Input){.throttle = 1}, 1.f / 60);
        if (a.walk.active || a.market.moored || a.market.outbound || a.market.approach || a.page != FLIGHT)
            return 1;
    }
    a.walk = (Walk){.active = true, .docked = true, .station = true};
    command(&a, SDLK_n);
    if (a.op != 7)
        return 1;
    int dest = (a.p.port + 1) % 3;
    depart(&a, dest);
    passage_tick(&a, 9);
    if (!a.cruising || a.g.mission != 3 || a.mission != dest || a.walk.active || a.op)
        return 1;
    a.p.model = 0;
    a.p.realistic = 0;
    start_sortie(&a, 1);
    command(&a, SDLK_F10);
    for (int i = 0; i < 150; i++)
        deck_step(&a, 0, 0, .3f, 0, 1.f / 60);
    if (a.g.time < 2.4f || !a.copilot.last_mask || !a.walk.active)
        return 1;
    // Losing focus pauses a live walk. Resume through either menu route
    // without standing up again or overwriting the seated AI preference.
    for (int i = 0; i < 3; i++) {
        a.walk.yaw = -1.32f;
        float z = a.walk.z;
        int ai = a.copilot.mode;
        command(&a, SDLK_ESCAPE);
        if (a.page != PAUSE || a.walk.active)
            return 1;
        command(&a, i == 0 ? SDLK_RETURN : i == 1 ? SDLK_F10 : SDLK_ESCAPE);
        if (a.page != FLIGHT || !a.walk.active || a.walk.yaw != -1.32f ||
            a.walk.z != z || a.copilot.mode != ai || a.seated_ai)
            return 1;
    }
    a.walk.yaw = 1.72f;
    a.walk.pitch = -.28f;
    float previous_z = a.walk.z;
    command(&a, SDLK_F10);
    if (a.walk.active || a.copilot.mode)
        return 1;
    command(&a, SDLK_F10);
    if (!a.walk.active || a.walk.z != previous_z || a.walk.yaw != 1.72f || a.walk.pitch != -.28f)
        return 1;
    for (int i = 0; i < 3600 && a.walk.active; i++)
        deck_step(&a, 0, 0, 0, 0, 1.f / 60);
    if (a.page != REPORT || a.walk.active || a.g.status != 1 || a.p.missions != 1)
        return 1;
    return 0;
}

static bool living_gallery(void) {
    {
        App port = {.preview = true};
        load_profile(&port);
        command(&port, SDLK_p);
        port.time = 10;
        port.walk.z = 11.7f;
        port.walk.yaw = .12f;
        if (!frame(&port, "skywalk.ppm"))
            return false;
        port.walk.z = 24;
        port.walk.pitch = .19f;
        if (!frame(&port, "panorama.ppm"))
            return false;
        port.walk.z = 41.15f;
        port.walk.pitch = -.18f;
        port.walk.yaw = 0;
        if (!frame(&port, "receiver.ppm"))
            return false;
        command(&port, SDLK_e);
        port.observatory.band = 6;
        observatory_tick(&port, 1.14f);
        if (port.op != 10 || !frame(&port, "observatory.ppm"))
            return false;
    }
    App a = {.preview = true};
    load_profile(&a);
    a.time = 4;
    command(&a, SDLK_F8);
    a.time += 1;
    if (!frame(&a, "cruise.ppm"))
        return false;
    {
        App lane = a;
        command(&lane, SDLK_b);
        command(&lane, SDLK_SEMICOLON);
        for (int i = 0; i < 2040; i++) {
            lane.time += 1.f / 60;
            simulate(&lane, (Input){0}, 1.f / 60);
        }
        if (lane.nav != 3 || !frame(&lane, "voyage.ppm"))
            return false;
    }
    {
        App ship = a;
        command(&ship, SDLK_F6);
        command(&ship, SDLK_F4);
        command(&ship, SDLK_F1);
        console_tick(&ship, .3f);
        command(&ship, SDLK_b);
        if (!frame(&ship, "helm-route.ppm"))
            return false;
        command(&ship, SDLK_F10);
        ship.walk.z = -1.5f;
        ship.walk.yaw = -1.35f;
        command(&ship, SDLK_F15);
        command(&ship, SDLK_F16);
        command(&ship, SDLK_SEMICOLON);
        for (int i = 0; i < 280; i++) {
            ship.time += .05f;
            deck_step(&ship, 0, 0, 0, 0, .05f);
        }
        if (ship.nav != 3 || !frame(&ship, "wrist-route.ppm"))
            return false;
        command(&ship, SDLK_9);
        if (!ship.crew.orders || !frame(&ship, "deck-orders.ppm"))
            return false;
        command(&ship, SDLK_ESCAPE);
        for (int i = 0; i < 3500 && !ship.voyage.holding; i++) {
            ship.time += .05f;
            deck_step(&ship, 0, 0, 0, 0, .05f);
        }
        if (!ship.voyage.holding || ship.mission != 2 || !frame(&ship, "wrist-hold.ppm"))
            return false;
    }
    {
        App drive = a;
        command(&drive, SDLK_F10);
        command(&drive, SDLK_F1);
        command(&drive, SDLK_F14);
        command(&drive, SDLK_SEMICOLON);
        for (int i = 0; i < 140; i++)
            deck_step(&drive, 0, 0, 0, 0, .05f);
        command(&drive, SDLK_h);
        for (int i = 0; i < 10; i++) {
            drive.time += .05f;
            deck_step(&drive, 0, 0, 0, 0, .05f);
        }
        if (drive.spool <= 0 || !frame(&drive, "spool.ppm"))
            return false;
        for (int i = 0; i < 16; i++) {
            drive.time += .05f;
            deck_step(&drive, 0, 0, 0, 0, .05f);
        }
        if (!drive.g.hyper || !frame(&drive, "hyperspace.ppm"))
            return false;
        drive.walk.x = 1.6f;
        drive.walk.z = -1.7f;
        drive.walk.yaw = 1.57f;
        if (!frame(&drive, "drive-window.ppm"))
            return false;
    }
    {
        App lane = {.preview = true};
        load_profile(&lane);
        lane.p.port = 1;
        command(&lane, SDLK_F8);
        command(&lane, SDLK_F15);
        command(&lane, SDLK_SEMICOLON);
        command(&lane, SDLK_F10);
        command(&lane, SDLK_F1);
        command(&lane, SDLK_h);
        for (int i = 0; i < 400 && !lane.interdict.warning; i++) {
            lane.time += .05f;
            deck_step(&lane, 0, 0, 0, 0, .05f);
        }
        if (!lane.g.hyper || !lane.interdict.returning || !frame(&lane, "jam-warning.ppm"))
            return false;
        for (int i = 0; i < 60 && lane.g.hyper; i++) {
            lane.time += .05f;
            deck_step(&lane, 0, 0, 0, 0, .05f);
        }
        if (lane.wake.kind != WAKE_FORCED || !lane.wake.left)
            return false;
        if (lane.g.hyper || lane.g.drive_cd <= 0 || !lane.interdict.raiders || lane.nav != 3 ||
            !frame(&lane, "jam-exit.ppm"))
            return false;
    }
    {
        App patrol = {.preview = true};
        load_profile(&patrol);
        patrol.p.port = 1;
        command(&patrol, SDLK_F8);
        command(&patrol, SDLK_F15);
        command(&patrol, SDLK_F16);
        command(&patrol, SDLK_SEMICOLON);
        command(&patrol, SDLK_F10);
        patrol.p.detailed = 1;
        bool warned = false, contact = false;
        for (int i = 0; i < 4500 && !patrol.voyage.holding; i++) {
            patrol.time += .05f;
            deck_step(&patrol, 0, 0, 0, 0, .05f);
            if (!warned && patrol.interdict.warning > 0) {
                if (!frame(&patrol, "pirate-warning.ppm"))
                    return false;
                warned = true;
            }
            if (!contact && patrol.interdict.raiders && patrol.copilot.last_mask) {
                if (!frame(&patrol, "pirate-contact.ppm"))
                    return false;
                contact = true;
            }
        }
        if (!warned || !contact || !patrol.voyage.holding || patrol.mission != 2 || !patrol.g.kills) {
            fprintf(stderr, "Patrol: warning %d contact %d hold %d sector %d kills %d\n",
                    warned, contact, patrol.voyage.holding, patrol.mission, patrol.g.kills);
            return false;
        }
    }
    bool entered = false;
    for (int i = 0; i < 900 && !a.walk.active; i++) {
        a.time += 1.f / 60;
        simulate(&a, (Input){.throttle = 1}, 1.f / 60);
        if (!entered && a.market.trim && !a.market.approach) {
            entered = true;
            if (!frame(&a, "trim.ppm"))
                return false;
        }
    }
    if (!entered || !a.walk.active)
        return false;
    a.p.credits = 480;
    a.p.staff = 7;
    command(&a, SDLK_e);
    deck_step(&a,0,0,0,0,1.65f);
    deck_step(&a, 0, 0, 1, 0, 1);
    a.walk.x = -4.8f;
    a.walk.z = 9.12f;
    a.walk.yaw = -1.5708f;
    a.walk.pitch = .05f;
    if (!frame(&a, "diner.ppm"))
        return false;
    a.walk.x = 5;
    a.walk.yaw = 1.5708f;
    command(&a, SDLK_h);
    deck_step(&a, 0, 0, 0, 0, 3.2f);
    if (!a.walk.yard || !frame(&a, "drydock.ppm"))
        return false;
    command(&a, SDLK_h);
    start_sortie(&a, 1);
    a.time += 3;
    command(&a, SDLK_F6);
    command(&a, SDLK_F4);
    a.look_yaw = 1.08f;
    a.look_pitch = -.625f;
    a.helm.hand = true;
    a.helm.dx = -31;
    a.helm.dy = 24;
    if (!frame(&a, "radar-bank.ppm"))
        return false;
    {
        App bridge = a;
        bridge.helm.hand = false;
        bridge.helm.dx = bridge.helm.dy = 0;
        bridge.look_yaw = 3.14159265f;
        bridge.look_pitch = -.05f;
        if (!frame(&bridge, "rear-crew.ppm"))
            return false;
        command(&bridge, SDLK_F10);
        bridge.p.seat[0] = bridge.p.seat[1] = bridge.p.seat[2] = 2;
        bridge.walk.z = .55f;
        bridge.walk.pitch = -.145f;
        if (!frame(&bridge, "crew-seats.ppm"))
            return false;
        bridge.p.seat[0] = bridge.p.seat[1] = bridge.p.seat[2] = 0;
        bridge.walk.x = .48f;
        bridge.walk.z = -6.69f;
        bridge.walk.yaw = -1.571f;
        bridge.walk.pitch = -.16f;
        if (!frame(&bridge, "quarters.ppm"))
            return false;
    }
    command(&a, SDLK_F10);
    for (int i = 0; i < 150; i++) {
        a.time += 1.f / 60;
        deck_step(&a, 0, 0, 0, 0, 1.f / 60);
    }
    if (!frame(&a, "watch.ppm"))
        return false;
    {
        App glass = a;
        command(&glass, SDLK_k);
        command(&glass, SDLK_F1);
        console_tick(&glass, .3f);
        glass.walk.z = 2.45f;
        if (!frame(&glass, "deck-hud.ppm"))
            return false;
    }
    a.walk.x = 1.4f;
    a.walk.z = -2;
    a.walk.yaw = 1.57f;
    if (!frame(&a, "porthole.ppm"))
        return false;
    a.walk.x = -1.55f;
    a.walk.z = -1.25f;
    a.walk.yaw = -1.85f;
    {
        App reactor = a;
        reactor.g.shield = 24;
        reactor.g.energy = 88;
        command(&reactor, SDLK_4);
        engineering_tick(&reactor, .5f);
        reactor.notice_until = 0;
        if (!reactor.shield_transfer || !frame(&reactor, "transfer.ppm"))
            return false;
    }
    command(&a, SDLK_g);
    a.notice_until = 0;
    if (!frame(&a, "generator.ppm"))
        return false;
    a.walk.x = -.60f;
    a.walk.z = -6.15f;
    a.walk.yaw = -1.825f;
    a.walk.pitch = -.24f;
    command(&a, SDLK_t);
    return frame(&a, "dialogue.ppm");
}

static bool command_gallery(void) {
    App a = {.preview = true, .time = 5};
    load_profile(&a);
    a.p.estate = 1;
    a.p.staff = 1;
    a.p.credits = 12000;
    command(&a, SDLK_d);
    tap(&a, 1300, 803, true);
    command(&a, SDLK_TAB);
    if (a.option != 2 || !frame(&a, "staffing.ppm"))
        return false;
    command(&a, SDLK_ESCAPE);
    command(&a, SDLK_ESCAPE);
    command(&a, SDLK_l);
    tap(&a, 575, 109, true);
    if (!a.fleet.batch || !frame(&a, "recruit.ppm"))
        return false;
    command(&a, SDLK_RETURN);
    if (a.p.count != 7 || a.fleet.batch)
        return false;
    a.p.credits = 233753;
    a.p.count = 120;
    for (int i = 0; i < a.p.count; ++i)
        a.p.wing[i] = (Wing){.active = 1, .chips = 1, .parts = 1};
    command(&a, SDLK_b);
    command(&a, SDLK_TAB);
    a.notice_until = 0;
    for (int i = 0; i < 3; ++i) {
        if (!frame(&a, (const char *[]){"balance.ppm", "pursuit-plan.ppm", "guard-plan.ppm"}[i]))
            return false;
        command(&a, SDLK_RIGHT);
    }
    command(&a, SDLK_RETURN);
    if (!a.fleet.confirm || !frame(&a, "unlock-plan.ppm"))
        return false;
    command(&a, SDLK_y);
    a.notice_until = 0;
    if (a.fleet.batch || a.p.credits != 209633 || !frame(&a, "formation.ppm"))
        return false;
    command(&a, SDLK_b);
    command(&a, SDLK_TAB);
    command(&a, SDLK_TAB);
    command(&a, SDLK_RIGHT);
    command(&a, SDLK_PAGEUP);
    if (a.fleet.batch != 3 || !frame(&a, "sort.ppm"))
        return false;
    command(&a, SDLK_RETURN);
    return a.fleet.confirm && frame(&a, "dismiss.ppm");
}

static bool onboard_gallery(void) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.staff = 7;
    a.p.carrier = 1;
    a.p.credits = 7500;
    a.p.detailed = 2;
    a.p.prizes = 3;
    a.p.spares = 5;
    free_flight(&a);
    a.time += 1;
    command(&a, SDLK_F10);
    command(&a, SDLK_m);
    command(&a, SDLK_2);
    carrier_step(&a, 0, 0, 0, 0, 3.5f);
    a.time += 3.5f;
    if (!a.aboard || a.deployed != 1 || !frame(&a, "carrier-bay.ppm"))
        return false;
    command(&a, SDLK_1);
    carrier_step(&a, 0, 0, 0, 0, 1.4f);
    a.time += 1.4f;
    if (!frame(&a, "catapult.ppm"))
        return false;
    command(&a, SDLK_m);
    deck_step(&a, 0, 0, 0, 0, .05f);
    if (a.aboard || !a.walk.active)
        return false;
    a.walk = (Walk){.active = true, .x = -1.95f, .z = -3.05f, .yaw = 3.14159f, .pitch = -.13f};
    command(&a, SDLK_r);
    command(&a, SDLK_e);
    for (int i = 0; i < 48; i++) {
        a.time += .05f;
        deck_step(&a, 0, 0, 0, 0, .05f);
    }
    if (a.meal >= 0 || a.deployed != 2 || !frame(&a, "galley.ppm"))
        return false;
    a.walk.x = 1.95f;
    command(&a, SDLK_e);
    life_tick(&a, .7f);
    if (a.pastime >= 0 || !frame(&a, "arcade.ppm"))
        return false;
    a.walk = (Walk){.active = true, .z = -6.76f, .yaw = 1.570796f};
    command(&a, SDLK_e);
    command(&a, SDLK_r);
    life_tick(&a, 1.1f);
    if (a.rest >= 0 || !frame(&a, "bunk-rest.ppm"))
        return false;
    command(&a, SDLK_r);
    a.walk = (Walk){.active = true, .x = -1.55f, .z = -1.25f, .yaw = -1.85f};
    a.g.hp = 40;
    command(&a, SDLK_j);
    command(&a, SDLK_v);
    engineering_tick(&a, .8f);
    if (!a.maintenance || !frame(&a, "repairs.ppm"))
        return false;
    a.walk = (Walk){.active = true, .z = -3.25f};
    command(&a, SDLK_t);
    command(&a, SDLK_u);
    command(&a, SDLK_y);
    a.notice_until = 0;
    if (!a.watch || !frame(&a, "crew-watch.ppm"))
        return false;
    command(&a, SDLK_F1);
    console_tick(&a, .4f);
    command(&a, SDLK_APP1);
    if (!a.console.link || !frame(&a, "comms.ppm"))
        return false;
    command(&a, SDLK_F21);
    command(&a, SDLK_F22);
    a.notice_until = 0;
    if (!a.capture_mode || !frame(&a, "prizes.ppm"))
        return false;
    command(&a, SDLK_F23);
    command(&a, SDLK_F24);
    return a.p.count == 3 && a.p.prizes == 1 && a.p.spares == 5;
}

static bool moored_gallery(void) {
    App bay = {.preview = true};
    load_profile(&bay);
    bay.p.detailed = 2;
    bay.p.owned = 31;
    bay.p.model = 4;
    bay.p.refit[4] = 3;
    bay.p.port = 2;
    bay.p.staff = 7;
    bay.p.seat[0] = bay.p.seat[1] = bay.p.seat[2] = 2;
    bay.p.credits = 1864450;
    bay.p.hud_x[2] = 40;
    bay.p.hud_y[2] = -200;
    bay.p.count = 120;
    for (int i = 0; i < bay.p.count; i++)
        bay.p.wing[i] = (Wing){.model = i % 5, .active = 1, .chips = 1, .parts = 1};
    command(&bay, SDLK_F1);
    bay.time += 1;
    console_tick(&bay, .5f);
    bay.console.pointer = true;
    if (!preflight(&bay) || console_editing(&bay) || !frame(&bay, "umbra-seat.ppm"))
        return false;
    DockFrame seated = dock_frame;
    command(&bay, SDLK_F10);
    bay.console.latched = bay.console.pointer = false;
    bay.walk.z = 0;
    if (!bay.walk.active || !bay.walk.docked || !(bay.console.mask & 4) ||
        console_editing(&bay) || !frame(&bay, "umbra-deck.ppm"))
        return false;
    // Forward-facing deck and helm must share dock orientation, with parallax.
    for (int i = 0; i < 12; i++)
        if (i % 4 != 3 && fabsf(seated.row[i] - dock_frame.row[i]) > .001f)
            return false;
    if (fabsf(seated.row[11] - dock_frame.row[11]) < 2.9f)
        return false;
    if (!pointer_active(&bay, true) || console_editing(&bay))
        return false;
    pointer_toggle(&bay, false);
    bay.console.pointer = pointer_active(&bay, false);
    if (!bay.console.pointer || console_editing(&bay) || !frame(&bay, "umbra-pointer.ppm"))
        return false;
    pointer_toggle(&bay, true);
    if (!console_editing(&bay) || !frame(&bay, "umbra-layout.ppm"))
        return false;
    pointer_toggle(&bay, true);
    return !console_editing(&bay) && pointer_active(&bay, false);
}
static bool services_gallery(void) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.port = 0;
    a.p.detailed = 2;
    a.p.spares = 14;
    a.p.prizes = 4;
    a.p.credits = 85000;
    a.p.deliveries = 5;
    a.p.stock[0] = a.p.stock[1] = a.p.stock[2] = 2;
    command(&a, SDLK_p);
    a.time += 1;
    if (!a.walk.station || !a.walk.active)
        return false;
    a.walk.x = -10.9f;
    a.walk.z = 26;
    a.walk.yaw = -1.5707963f;
    if (!frame(&a, "courier-desk.ppm"))
        return false;
    command(&a, SDLK_e);
    if (a.port_ui != 1 || !frame(&a, "courier.ppm"))
        return false;
    port_click(&a, 920, 680);
    if (a.p.parcel_to != 2)
        return false;
    command(&a, SDLK_ESCAPE);
    a.page = FLIGHT;
    a.mission = 1;
    a.market.moored = true;
    a.cruising = true;
    command(&a, SDLK_e);
    if (a.port_ui != 1 || !frame(&a, "parcel.ppm"))
        return false;
    command(&a, SDLK_RETURN);
    if (a.p.parcel_to || a.p.deliveries != 6 || a.p.credits <= 85000)
        return false;
    command(&a, SDLK_ESCAPE);
    a.walk.x = 10.9f;
    a.walk.yaw *= -1;
    a.p.port_tier[1] = 1;
    if (!frame(&a, "exchange-desk.ppm"))
        return false;
    command(&a, SDLK_e);
    command(&a, SDLK_7);
    if (a.port_ui != 2 || !frame(&a, "exchange.ppm"))
        return false;
    port_click(&a, 1200, 642);
    if (a.p.port_tier[1] != 2 || a.p.spares != 2)
        return false;
    command(&a, SDLK_ESCAPE);
    a.walk.z = 37;
    if (!frame(&a, "race-desk.ppm"))
        return false;
    command(&a, SDLK_e);
    command(&a, SDLK_SPACE);
    command(&a, SDLK_d);
    port_race_tick(&a, 1.24f);
    if (a.port_ui != 3 || !frame(&a, "port-race.ppm"))
        return false;
    command(&a, SDLK_ESCAPE);
    return !a.port_ui && a.walk.station && a.walk.active && a.market.moored;
}
static bool directory_gallery(void) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.owned = 31;
    a.p.model = 4;
    a.p.detailed = 2;
    a.p.port = 2;
    a.p.hud_y[2] = -200;
    a.p.hud_x[2] = 40;
    free_flight(&a);
    command(&a, SDLK_F10);
    command(&a, SDLK_F1);
    a.walk.z = 0;
    a.time = 1;
    console_tick(&a, .5f);
    command(&a, SDLK_TAB);
    command(&a, SDLK_DOWN);
    if (a.port_ui != DECK_ATLAS || !frame(&a, "deck-atlas.ppm"))
        return false;
    command(&a, SDLK_RETURN);
    if (a.port_ui || deck_target(&a) != 1 || !frame(&a, "deck-guide.ppm"))
        return false;
    a = (App){.preview = true};
    load_profile(&a);
    a.p.detailed = 2;
    a.p.port = 2;
    command(&a, SDLK_p);
    a.time = 1;
    command(&a, SDLK_TAB);
    if (!frame(&a, "station-atlas.ppm"))
        return false;
    command(&a, SDLK_F3);
    if (!frame(&a, "station-atlas-en.ppm"))
        return false;
    command(&a, SDLK_F3);
    command(&a, SDLK_ESCAPE);
    a.walk.x = -6;
    a.walk.z = 5;
    a.walk.yaw = -1.57f;
    command(&a, SDLK_r);
    if (a.p.survey[2] != 1 || deck_target(&a) != 9 || !frame(&a, "survey.ppm"))
        return false;
    a.time += 5;
    a.walk.x = 0;
    a.walk.yaw = 0;
    return frame(&a, "skywalk-guide.ppm");
}
static int capture(App *a) {
    if (!directory_gallery())
        return 1;
    if (!services_gallery())
        return 1;
    if (!moored_gallery())
        return 1;
    if (!onboard_gallery())
        return 1;
    if (!command_gallery())
        return 1;
    if (!living_gallery())
        return 1;
    if (!dock_gallery())
        return 1;
    a->time = 1;
    if (!frame(a, "home.ppm"))
        return 1;
    {
        App veteran = *a;
        veteran.p.count = 120;
        veteran.p.owned = 31;
        veteran.p.model = 4;
        veteran.p.rep = veteran.p.credits = 9999999;
        veteran.p.missions = 999999;
        veteran.p.detailed = 2;
        for (int i = 0; i < veteran.p.count; i++)
            veteran.p.wing[i].active = 1;
        if (!frame(&veteran, "home-max.ppm"))
            return 1;
        veteran.p.language = 1;
        if (!frame(&veteran, "home-max-en.ppm"))
            return 1;
        veteran.p.language = 0;
        tap(&veteran, 700, 60, true);
        command(&veteran, SDLK_SEMICOLON);
        for (int i = 0; i < 43; ++i) {
            veteran.time += .05f;
            console_tick(&veteran, .05f);
            simulate(&veteran, (Input){0}, .05f);
        }
        if (!veteran.voyage.departing || !frame(&veteran, "undock.ppm"))
            return 1;
    }
    command(a, SDLK_RETURN);
    a->time += 1;
    if (!frame(a, "contracts.ppm"))
        return 1;
    command(a, SDLK_RETURN);
    for (int i = 0; i < 2400; i++) {
        pilot(a);
        a->time += 1.f / 60;
        audio_update(&a->g, .5f);
        if (i == 55 && !frame(a, "pursuit.ppm"))
            return 1;
        if (i == 615 && !frame(a, "battle.ppm"))
            return 1;
        if (i == 220) {
            command(a, SDLK_v);
            if (!frame(a, "cockpit.ppm"))
                return 1;
        }
        if (a->g.status)
            break;
    }
    finish(a);
    a->time += 1;
    return a->page != REPORT || !a->reward || !frame(a, "report.ppm") || !gallery(a);
}
static int pause_view_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    free_flight(&a);
    command(&a, SDLK_k);
    command(&a, SDLK_F1);
    console_tick(&a, .3f);
    int mask = a.console.mask;
    if (!mask)
        return 1;
    const SDL_Keycode modes[] = {SDLK_F6, SDLK_F4, SDLK_END, SDLK_HOME, SDLK_F9};
    for (int i = 0; i < (int)SDL_arraysize(modes); ++i) {
        command(&a, modes[i]);
        if (a.free_look)
            sample(&a, 90, 50, .01f);
        float yaw = a.look_yaw, pitch = a.look_pitch;
        bool looking = a.free_look, front = a.front_view, rear = a.aft_view, orbit = a.cinematic;
        command(&a, SDLK_ESCAPE);
        if (a.page != PAUSE || a.console.mask != mask)
            return 1;
        command(&a, SDLK_F2);
        command(&a, SDLK_ESCAPE);
        if (a.page != PAUSE)
            return 1;
        command(&a, i % 2 ? SDLK_ESCAPE : SDLK_RETURN);
        if (a.page != FLIGHT || a.console.mask != mask || a.free_look != looking || a.front_view != front ||
            a.aft_view != rear || a.cinematic != orbit || a.look_yaw != yaw || a.look_pitch != pitch)
            return 1;
    }
    return 0;
}

static int controls_test(void) {
    App run = {.preview = true};
    load_profile(&run);
    for (int mode = 0; mode <= 1; mode++) {
        run.p.realistic = mode;
        start_sortie(&run, 0);
        for (int view = 0; view < 4; view++) {
            command(&run, SDLK_F5 + view);
            if (run.p.view != view || run.g.realistic != mode)
                return 1;
        }
        command(&run, SDLK_v);
        if (run.p.view != 0)
            return 1;
        command(&run, SDLK_F4);
        float yaw = run.g.yaw;
        sample(&run, 90, 50, .01f);
        if (!run.free_look || run.g.yaw != yaw || run.look_yaw == 0)
            return 1;
        command(&run, SDLK_F4);
        command(&run, SDLK_F2);
        command(&run, SDLK_RETURN);
        command(&run, SDLK_ESCAPE);
        if (run.page != PAUSE || run.g.realistic == mode)
            return 1;
    }
    for (int i = 0; i < 360; i++)
        adapt(&run, 21, 100, .01f);
    if (run.budget_scale < .9f)
        return 1;
    for (int i = 0; i < 720; i++)
        adapt(&run, 4, 100, .01f);
    return run.budget_scale > .1f;
}
static int test(App *a) {
#define CHECK(name)                                                                                          \
    if (name##_test()) {                                                                                     \
        fprintf(stderr, #name " failed\n");                                                                  \
        return 1;                                                                                            \
    }
    CHECK(directory)
    CHECK(survey)
    CHECK(dispatch)
    CHECK(port_parts)
    CHECK(port_race)
    CHECK(life)
    CHECK(carrier)
    CHECK(engineering)
    CHECK(social)
    CHECK(bazaar)
    CHECK(yard)
    CHECK(route_controls)
    CHECK(observatory)
    CHECK(skywalk)
    CHECK(inspection)
    CHECK(living)
    CHECK(auto)
    CHECK(quarters)
    CHECK(voyage)
    CHECK(undock)
    CHECK(departure)
    CHECK(recovery)
    CHECK(residence)
    CHECK(berth)
    CHECK(crew)
    CHECK(crew_ai)
    CHECK(orders)
    CHECK(helm)
    CHECK(console)
    CHECK(pause_view)
    CHECK(controls)
    CHECK(mouse_stick)
    CHECK(grip)
    CHECK(options)
    CHECK(walk)
    CHECK(refit)
    CHECK(parts)
    CHECK(journal)
    CHECK(navigation)
    CHECK(passage)
    CHECK(ftl)
    CHECK(homestead)
    CHECK(bounty)
    CHECK(interdict)
    CHECK(import)
    CHECK(career)
    CHECK(fleet)
    CHECK(arsenal)
    CHECK(modules)
    CHECK(market)
    CHECK(battle)
    CHECK(drive)
    CHECK(campaign)
#undef CHECK
    for (int m = 0; m < 3; m++) {
        a->page = HOME;
        a->row = 0;
        command(a, SDLK_RETURN);
        a->row = m;
        command(a, SDLK_RETURN);
        if (a->page != FLIGHT || a->g.mission != m)
            return 1;
        command(a, SDLK_ESCAPE);
        if (a->page != PAUSE)
            return 1;
        command(a, SDLK_RETURN);
        for (int n = 0; n < 5400 && !a->g.status; n++)
            pilot(a);
        finish(a);
        int paid = a->p.credits;
        finish(a);
        if (a->page != REPORT || a->g.status != 1 || !a->reward || paid != a->p.credits) {
            fprintf(stderr, "mission %d status %d pods %d kills %d time %.1f\n", m, a->g.status, a->g.rescued,
                    a->g.kills, a->g.time);
            return 1;
        }
        printf("Mission %d / %.1fs / %d CR\n", m, a->g.time, a->reward);
        choose(a, 1);
        move_row(a, 1);
        choose(a, 1);
        a->row = (m + 1) % 3;
        choose(a, 1);
        if (a->p.model != (m + 1) % 3)
            return 1;
    }
    a->row = 5;
    choose(a, 1);
    App restored = {.preview = true, .dir = a->dir};
    load_profile(&restored);
    if (restored.p.owned != 7 || restored.p.credits != a->p.credits || restored.p.reactor != 1 ||
        restored.p.missions != 3)
        return 1;
    tap(&restored, 220, 390, true);
    tap(&restored, 210, 350, true);
    if (restored.page != FLIGHT || restored.g.reactor != 1)
        return 1;
    command(&restored, SDLK_c);
    if (!restored.g.inertia)
        return 1;
    restored.p.view = 3;
    restored.p.realistic = 1;
    restored.p.fov = 6;
    restored.p.preload = 3;
    restored.p.chapter = 4;
    restored.p.route = 1;
    restored.p.estate = 3;
    restored.p.claims = 10;
    restored.p.staff = 7;
    restored.p.language = 1;
    restored.p.glow = 2;
    restored.p.motion = 0;
    save_profile(&restored);
    App verify = {.preview = true, .dir = a->dir};
    load_profile(&verify);
    if (!verify.p.realistic || verify.p.view != 3 || verify.p.fov != 6 || verify.p.preload != 3)
        return 1;
    if (verify.p.chapter != 4 || verify.p.route != 1 || verify.p.estate != 3 || verify.p.staff != 7 ||
        verify.p.claims != 10)
        return 1;
    start_sortie(&verify, 0);
    command(&verify, SDLK_h);
    if (verify.g.armor != 20 || verify.spool != .4f)
        return 1;
    if (verify.p.language != 1 || verify.p.glow != 2 || verify.p.motion != 0 || verify.save_error)
        return 1;
    char filename[256];
    snprintf(filename, sizeof filename, "%spilot-rework.dat", a->dir);
    // SF3 ended at language. Recreate its envelope and verify that the
    // original pilot survives the upgrade with new fields initialized.
    if (!legacy_profile_test(&verify, filename))
        return 1;
    FILE *old = profile_file(filename, 1);
    if (!old)
        return 1;
    fputs("SF1 956 7 2 6 8 0 1 5 2 1\n", old);
    fclose(old);
    load_profile(&verify);
    if (verify.p.credits != 956 || verify.p.model != 2 || verify.p.count != 2 || verify.p.level != 1)
        return 1;
    puts("STARFALL_NATIVE_PASS");
    return 0;
}
static int cmp_ms(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}
static int benchmark(App *a, SDL_Window *window, bool armada, int count) {
    int w, h;
    SDL_Vulkan_GetDrawableSize(window, &w, &h);
    if (w != 2560 || h != 1440) {
        SDL_Log("WQHD required, drawable is %dx%d", w, h);
        return 1;
    }
    a->p.count = armada ? 120 : 2;
    for (int i = 0; i < a->p.count; i++)
        a->p.wing[i] =
            (Wing){.active = 1, .model = i % 5, .chip = i % 5, .part = i % 4, .chips = 31, .parts = 15};
    a->mode = 1;
    a->wave = 3;
    start_sortie(a, 1);
    double ms[1200], total = 0;
    int warm = SDL_min(60, count);
    const double scale = 1000. / SDL_GetPerformanceFrequency();
    for (int i = -warm; i < count; i++) {
        Uint64 begin = SDL_GetPerformanceCounter();
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE))
                return 2;
        a->time += 1.f / 120;
        if (a->page != FLIGHT)
            return 1;
        simulate(a, (Input){.fire = 1, .action = !a->g.assist ? 2 : 0}, 1.f / 120);
        audio_update(&a->g, .5f);
        if (!frame(a, NULL))
            return 1;
        if (i >= 0) {
            ms[i] = (SDL_GetPerformanceCounter() - begin) * scale;
            total += ms[i];
        }
    }
    qsort(ms, count, sizeof(double), cmp_ms);
    SDL_Log("WQHD 2560x1440 | pilots %d | frames %d | avg %.1f FPS | p99 %.2f ms", a->deployed, count,
            1000. * count / total, ms[(count * 99 - 1) / 100]);
    return 0;
}

// Fixed ticks also let the recording harness drive the exact same sequence off-screen.
enum { REEL_FRAMES = 30 * 60 };
static float ease_camera(float u) {
    u = SDL_clamp(u, 0, 1);
    return u * u * (3 - 2 * u);
}
static void reel_tick(App *a, int n) {
    if (n == 0) {
        a->p.count = 8;
        for (int i = 0; i < a->p.count; i++)
            a->p.wing[i] =
                (Wing){.active = 1, .model = i % 5, .chip = i % 5, .part = i % 4, .chips = 31, .parts = 15};
        a->p.module[0] = 1;
        a->p.module[1] = 2;
        a->p.module[2] = 1;
        a->p.module[3] = 2;
        a->p.wrist_mission = 1;
        a->p.detailed = a->p.structures = 1;
        a->p.seat[1] = a->p.seat[2] = 1;
    }
    if (n == 0 || n == 450 || n == 720 || n == 1020 || n == 1260 || n == 1500) {
        a->p.model = n < 720 ? 2 : n < 1020 ? 0 : n < 1260 ? 3 : n < 1500 ? 1 : 4;
        a->mode = n == 1020 ? 2 : 0;
        a->wave = 1;
        start_sortie(a, n == 0 || n == 1260 ? 2 : n == 720 ? 0 : 1);
        if (n == 450 || n == 1260) {
            command(a, SDLK_F6);
            if (n == 450)
                command(a, SDLK_F4);
            else
                command(a, SDLK_k);
        } else if (n == 720)
            command(a, SDLK_F5);
        else
            command(a, SDLK_F9);
    }
    a->time += 1.f / 60;
    a->reel_frame = n + 1;
    if (n == 240) {
        a->cinematic = false;
        walk_enter(a, true);
        a->walk.z = -4.1f;
        a->walk.yaw = 3.14159265f;
    }
    if (n >= 240 && n < 450) {
        float u = (n - 240) / 210.f;
        a->walk.pitch = -.09f;
        a->walk.yaw = 3.14159265f + .31f * sinf(u * 6.2831853f);
        a->walk.sprint = n >= 299 && n < 365;
        walk_tick(a, 0, 0, .77f, 0, 1.f / 60);
    } else {
        if (n >= 450 && n < 720) {
            float u = ease_camera((n - 469) / 68.f) - ease_camera((n - 640) / 69.f);
            a->look_yaw = -.475f * u;
            a->look_pitch = -.1f * u;
            a->helm.zoom = .78f * u;
            if (n == 588)
                command(a, SDLK_7);
        }
        if (n == 743)
            command(a, SDLK_2);
        if (n == 810)
            command(a, SDLK_3);
        if (n == 911)
            command(a, SDLK_1);
        if (n == 1310)
            command(a, SDLK_4);
        if (n == 1355)
            command(a, SDLK_1);
        if (n == 835)
            command(a, SDLK_F7);
        if (n == 1390)
            command(a, SDLK_k);
        if (n == 1420)
            command(a, SDLK_F1);
        if (n >= 720 && n < 1020 && evade_window(&a->g) > .005f && evade_window(&a->g) < .15f)
            command(a, SDLK_COMMA);
        console_tick(a, 1.f / 60);
        pilot(a);
    }
    audio_update(a->walk.active ? NULL : &a->g, .65f);
}
static int trailer(App *a) {
    Uint64 start = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency();
    for (int n = 0; n < REEL_FRAMES; n++) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE))
                return 0;
        reel_tick(a, n);
        if (!frame(a, NULL))
            return 1;
        double remaining = 1000. * ((n + 1) / 60. - (double)(SDL_GetPerformanceCounter() - start) / freq);
        if (remaining >= 1)
            SDL_Delay((Uint32)remaining);
    }
    return 0;
}
int main(int argc, char **argv) {
    App a = {0};
#ifdef _WIN32
    if (argc == 1) {
        DWORD ids[2];
        if (GetConsoleProcessList(ids, 2) == 1)
            FreeConsole();
    }
#endif
    SDL_SetMainReady();
    if (argc == 3 && !strcmp(argv[1], "--import-godot")) {
#ifdef _WIN32
        // Narrow argv follows the Windows code page. SDL paths are UTF-8.
        int n = 0;
        LPWSTR *args = CommandLineToArgvW(GetCommandLineW(), &n);
        char name[4096];
        bool ok =
            args && n == 3 && WideCharToMultiByte(CP_UTF8, 0, args[2], -1, name, sizeof name, NULL, NULL);
        if (args)
            LocalFree(args);
        return ok ? import_profile(name) : 1;
#else
        return import_profile(argv[2]);
#endif
    }
    bool bench =
        (argc == 2 || argc == 3) && (!strcmp(argv[1], "--bench") || !strcmp(argv[1], "--fleet-bench"));
    int count = 1200;
    if (bench && argc == 3) {
        char *tail = NULL;
        long n = strtol(argv[2], &tail, 10);
        if (*tail || n < 1 || n > 1200)
            return 2;
        count = (int)n;
    }
    bool reel = argc == 2 && !strcmp(argv[1], "--trailer");
    a.preview = reel || bench || (argc == 2 && (!strcmp(argv[1], "--capture") || !strcmp(argv[1], "--test")));
    if (argc > 1 && !a.preview)
        return 2;
    if (a.preview) {
        load_profile(&a);
        if (!strcmp(argv[1], "--test")) {
            char dir[80];
            if (!test_folder(dir, sizeof dir))
                return 1;
            char prefix[128], path[160];
            snprintf(prefix, sizeof prefix, "%s/", dir);
            a.dir = prefix;
            int status = test(&a);
            snprintf(path, sizeof path, "%spilot-rework.dat", prefix);
            remove(path);
            remove_dir(dir);
            return status;
        }
    }

#ifdef _WIN32
    // Explorer shortcuts can start the game outside the directory containing its resources.
    if (!a.preview || reel || bench) {
        wchar_t path[4096];
        char *base = SDL_GetBasePath();
        bool ok = base && wide_path(base, path) && _wchdir(path) == 0;
        SDL_free(base);
        if (!ok)
            return 1;
    }
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        SDL_Log("%s", SDL_GetError());
        return 1;
    }
    if (!a.preview)
        load_profile(&a);
    SDL_Window *w = SDL_CreateWindow("STARFALL   /   ARMADA", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     bench ? 2560 : 1280, bench ? 1440 : 720,
                                     SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    gpu_settings(a.p.vsync, a.p.aa);
    const uint8_t *pixels = font_init();
    int result = 1;
    if (!w || !pixels || !gpu_init(w, pixels)) {
        SDL_Log("Startup failed. Run in native/ with Vulkan and Pilot.otf available. %s", SDL_GetError());
        if (!a.preview)
            SDL_ShowSimpleMessageBox(
                SDL_MESSAGEBOX_ERROR, "STARFALL",
                "Vulkan 対応ドライバーと、展開したフォルダーの Pilot.otf・SPV "
                "ファイルを確認してください。\nCheck your Vulkan driver and extract all game files.",
                w);
        goto done;
    }
    audio_init();
    if (a.preview) {
        result = reel    ? trailer(&a)
                 : bench ? benchmark(&a, w, !strcmp(argv[1], "--fleet-bench"), count)
                         : capture(&a);
        goto done;
    }
    crew_pads_open();
    result = 0;
    Uint64 now = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency();
    float next_aux = 0;
    bool alt = SDL_GetModState() & KMOD_ALT;
    while (!a.end) {
        Uint64 begin = SDL_GetPerformanceCounter();
        float dt = fminf(.1f, (float)(begin - now) / freq);
        now = begin;
        a.time += dt;
        int width, height;
        SDL_GetWindowSize(w, &width, &height);
        float scale = fmaxf(.001f, fminf(width / 1600.f, height / 900.f));
        float ox = (width - 1600 * scale) * .5f, oy = (height - 900 * scale) * .5f;
        float mx = 0, my = 0;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            crew_pad_event(&e);
            if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                SDL_Keycode action = crew_pad_key(&a, &e);
                if (action && !a.crew.open && SDL_GetKeyboardFocus() == w) {
                    bool orders = a.crew.orders;
                    a.crew.orders = false;
                    command(&a, action);
                    a.crew.orders = orders;
                }
                continue;
            }
            bool was_menu = a.crew.open || a.crew.orders;
            enum Page before = a.page;
            bool was_walking = a.walk.active, was_hand = hand_view(&a);
            int before_op = a.op;
            if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_F12) {
                if (!aux_toggle(w, pixels))
                    notify(&a, english ? "Display unavailable" : "副画面を開けません");
                else
                    audio_event(aux_id() ? SOUND_DEPLOY : SOUND_RETRACT);
                next_aux = 0;
                continue;
            }
            if (e.type == SDL_WINDOWEVENT && e.window.windowID != SDL_GetWindowID(w)) {
                if (e.window.windowID == aux_id() && e.window.event == SDL_WINDOWEVENT_CLOSE)
                    aux_close();
                continue;
            }
            if ((e.type == SDL_KEYDOWN && e.key.windowID && e.key.windowID != SDL_GetWindowID(w)) ||
                (e.type == SDL_MOUSEMOTION && e.motion.windowID != SDL_GetWindowID(w)) ||
                (e.type == SDL_MOUSEBUTTONDOWN && e.button.windowID != SDL_GetWindowID(w)) ||
                (e.type == SDL_MOUSEWHEEL && e.wheel.windowID != SDL_GetWindowID(w)))
                continue;
            switch (e.type) {
            case SDL_QUIT:
                a.end = true;
                break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    alt = a.console.layout = a.console.latched = false;
                    console_drop(&a);
                    a.grip = 0;
                }
                if (e.window.event == SDL_WINDOWEVENT_CLOSE)
                    a.end = true;
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && a.page == FLIGHT && !a.crew.open &&
                    !a.op && SDL_GetKeyboardFocus() != w) {
                    a.crew.orders = false;
                    if (a.walk.active && a.walk.docked)
                        break;
                    back(&a);
                }
                break;
            case SDL_KEYUP:
                alt = e.key.keysym.mod & KMOD_ALT;
                if (e.key.keysym.sym >= SDLK_1 && e.key.keysym.sym <= SDLK_4)
                    a.arsenal.held &= ~(1 << (e.key.keysym.sym - SDLK_1));
                break;
            case SDL_KEYDOWN:
                if (e.key.repeat)
                    break;
                alt = e.key.keysym.mod & KMOD_ALT;
                if (e.key.keysym.sym == SDLK_MINUS && pointer_allowed(&a)) {
                    pointer_toggle(&a, (e.key.keysym.mod & KMOD_SHIFT) != 0);
                    mx = my = 0;
                } else if (e.key.keysym.sym == SDLK_F11)
                    SDL_SetWindowFullscreen(w, (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN)
                                                   ? 0
                                                   : SDL_WINDOW_FULLSCREEN_DESKTOP);
                else
                    command(&a, e.key.keysym.sym);
                break;
            case SDL_MOUSEWHEEL:
                if (a.port_ui || a.crew.open || a.crew.orders) {
                    command(&a, a.crew.orders ? (e.wheel.y > 0 ? SDLK_LEFT : SDLK_RIGHT)
                                              : (e.wheel.y > 0 ? SDLK_UP : SDLK_DOWN));
                    break;
                }
                if (a.console.drag)
                    break;
                if (a.page == FLIGHT && !a.op && !a.walk.active && a.free_look && a.p.view == 1)
                    a.helm.goal = SDL_clamp(a.helm.goal + e.wheel.y * .25f, 0, 1.5f);
                else if (a.page != FLIGHT || a.op)
                    command(&a, e.wheel.y > 0 ? SDLK_UP : SDLK_DOWN);
                break;
            case SDL_MOUSEMOTION:
                if (a.port_ui)
                    break;
                if (a.crew.orders) {
                    orders_mouse(&a, (e.motion.x - ox) / scale, (e.motion.y - oy) / scale, false);
                    break;
                }
                if (a.crew.open)
                    break;
                // Resolve each event before the next click/release, even at low FPS.
                if (pointer_active(&a, alt) && !a.grip) {
                    float x = (e.motion.x - ox) / scale, y = (e.motion.y - oy) / scale;
                    if (hand_view(&a)) {
                        a.helm.dx = SDL_clamp(a.helm.dx + e.motion.xrel * 1.2f, -786, 786);
                        a.helm.dy = SDL_clamp(a.helm.dy + e.motion.yrel * 1.2f, -436, 436);
                        x = 800 + a.helm.dx;
                        y = 450 + a.helm.dy;
                    }
                    if (a.console.drag)
                        console_move(&a, x, y);
                    else
                        console_hit(&a, x, y);
                } else if ((a.walk.active || a.page == FLIGHT || a.residence) && !a.op) {
                    mx += e.motion.xrel;
                    my += e.motion.yrel;
                } else
                    tap(&a, (e.motion.x - ox) / scale, (e.motion.y - oy) / scale, false);
                break;
            case SDL_MOUSEBUTTONUP:
                if (e.button.button == SDL_BUTTON_LEFT && a.console.drag) {
                    if (!hand_view(&a))
                        console_move(&a, (e.button.x - ox) / scale, (e.button.y - oy) / scale);
                    console_drop(&a);
                    mx = my = 0;
                }
                if (e.button.button == SDL_BUTTON_LEFT && a.grip) {
                    a.grip = 0;
                    mx = my = 0;
                }
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (a.port_ui) {
                    if (e.button.button == SDL_BUTTON_LEFT)
                        port_click(&a, (e.button.x - ox) / scale, (e.button.y - oy) / scale);
                    break;
                }
                if (a.residence) {
                    if (e.button.button == SDL_BUTTON_LEFT)
                        residence_key(&a, SDLK_e);
                    break;
                }
                if (a.crew.open || a.crew.orders) {
                    if (e.button.button == SDL_BUTTON_LEFT) {
                        float x = (e.button.x - ox) / scale, y = (e.button.y - oy) / scale;
                        a.suppress_click = true;
                        if (a.crew.orders)
                            orders_mouse(&a, x, y, true);
                        else if (x >= 90 && x < 1510 && y >= 245 && y < 635) {
                            a.crew.row = (int)((x - 90) / 480);
                            crew_key(&a, x < 320 + 480 * a.crew.row ? SDLK_LEFT : SDLK_RIGHT);
                        } else if (y >= 790 && x > 1100)
                            crew_key(&a, SDLK_RETURN);
                    }
                    break;
                }
                if (a.page == FLIGHT && !a.op && !a.walk.active &&
                    (e.button.button == SDL_BUTTON_X1 || e.button.button == SDL_BUTTON_X2))
                    command(&a, e.button.button == SDL_BUTTON_X1 ? SDLK_COMMA : SDLK_PERIOD);
                else if (a.page == FLIGHT && !a.op && !a.walk.active && a.free_look && a.p.view == 1 &&
                         e.button.button == SDL_BUTTON_LEFT) {
                    a.suppress_click = true;
                    if (console_grab(&a, 800 + a.helm.dx, 450 + a.helm.dy, e.button.clicks >= 2)) {
                        mx = my = 0;
                        break;
                    }
                    SDL_Keycode key = helm_select(&a);
                    if (a.grip)
                        mx = my = 0;
                    if (key)
                        command(&a, key);
                } else if (pointer_active(&a, alt) && e.button.button == SDL_BUTTON_LEFT) {
                    a.suppress_click = true;
                    float x = (e.button.x - ox) / scale, y = (e.button.y - oy) / scale;
                    if (console_grab(&a, x, y, e.button.clicks >= 2))
                        break;
                    SDL_Keycode action = console_hit(&a, x, y);
                    if (action && a.walk.active && !a.walk.docked &&
                        (action == SDLK_t || action == SDLK_TAB || action == SDLK_j || action == SDLK_l ||
                         action == SDLK_p || action == SDLK_m)) {
                        if (action == SDLK_p)
                            market_key(&a, action);
                        else if (action == SDLK_m)
                            a.p.range = (a.p.range+1)%4;
                        else
                            step_game(&a.g, (Input){.action = action == SDLK_t ? 3 : action == SDLK_TAB ? 1 :
                                                             action == SDLK_j ? 7 : 2},0);
                    } else if (action)
                        command(&a, action);
                } else if (a.walk.active && !a.op && e.button.button == SDL_BUTTON_LEFT) {
                    a.suppress_click = true;
                    command(&a, SDLK_e);
                } else if (((!a.walk.active && a.page != FLIGHT) || a.op) &&
                           e.button.button == SDL_BUTTON_LEFT)
                    tap(&a, (e.button.x - ox) / scale, (e.button.y - oy) / scale, true);
                break;
            }
            if (was_menu != (a.crew.open || a.crew.orders) || before != a.page ||
                was_walking != a.walk.active || was_hand != hand_view(&a) || before_op != a.op) {
                console_drop(&a);
                a.console.layout = false;
                if (!(before == HOME && preflight(&a) && (a.console.mask & 4)))
                    a.console.latched = false;
                a.grip = 0;
                a.mouse_stick = (MouseStick){0};
                a.arsenal.held = a.arsenal.tapped = 0;
                mx = my = 0;
            }
        }
        if (a.end)
            break;
        if (SDL_GetWindowFlags(w) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(80);
            continue;
        }
        if (!pointer_allowed(&a)) {
            a.console.layout = a.console.latched = false;
            console_drop(&a);
        } else if (a.console.drag && !(SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK))
            console_drop(&a);
        bool pointer = !hand_view(&a) && pointer_active(&a, alt);
        if (pointer != a.console.pointer) {
            mx = my = 0;
            a.console.hover = 0;
            a.console.pointer = pointer;
        }
        if (a.page != FLIGHT || a.op || a.crew.open || a.crew.orders || a.walk.active) {
            a.eclipse_charge = 0;
            a.eclipse_held = false;
        }
        if (a.port_ui) {
            mx = my = 0;
            if (a.port_ui == DECK_ATLAS) {
                bool station = a.walk.station;
                deck_step(&a, 0, 0, 0, 0, dt);
                if (!a.walk.active || a.walk.station != station || a.op)
                    a.port_ui = 0;
            } else if (a.port_ui == 3)
                port_race_tick(&a, dt);
        } else if (a.residence) {
            const Uint8 *k = SDL_GetKeyboardState(NULL);
            a.walk.sprint = k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_RSHIFT];
            residence_step(&a, mx, my, k[SDL_SCANCODE_W] - k[SDL_SCANCODE_S],
                           k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A], dt);
        } else if (a.op == 10)
            observatory_tick(&a, dt);
        else if (a.op == 8)
            passage_tick(&a, dt);
        else if (a.walk.active && !a.op && !a.crew.open) {
            const Uint8 *k = SDL_GetKeyboardState(NULL);
            a.walk.sprint = k[SDL_SCANCODE_LSHIFT] || k[SDL_SCANCODE_RSHIFT];
            float zoom = k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_RCTRL];
            a.walk.zoom += (zoom - a.walk.zoom) * (1 - expf(-dt * 16));
            deck_step(&a, mx, my, k[SDL_SCANCODE_W] - k[SDL_SCANCODE_S],
                      k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A], dt);
        } else if (a.page == FLIGHT && !a.op && !a.crew.open) {
            float sim_dt = (a.crew.orders && a.p.seat[1] != 3 && a.p.seat[2] != 3) ? dt * .25f : dt;
            console_tick(&a, dt);
            if (!a.crew.orders && !a.market.moored && !a.market.clamp_time && !a.market.outbound)
                eclipse_input(&a, SDL_GetKeyboardState(NULL)[SDL_SCANCODE_SLASH], sim_dt);
            simulate(&a, sample(&a, mx, my, sim_dt), sim_dt);
            if (a.page != FLIGHT || a.op || a.walk.active)
                a.crew.orders = false;
        }
        bool lock = (a.page == FLIGHT || a.walk.active || a.residence) && !a.crew.open && !a.crew.orders && !a.op &&
                    !a.port_ui && !a.console.pointer;
        if (lock != (bool)SDL_GetRelativeMouseMode())
            SDL_SetRelativeMouseMode(lock ? SDL_TRUE : SDL_FALSE);
        audio_mix(a.p.music * .1f, a.p.effects * .1f);
        audio_update(a.page == FLIGHT ? &a.g : NULL, a.p.volume * .1f);
        if (!frame(&a, NULL)) {
            result = 1;
            break;
        }
        if (aux_id() && a.time >= next_aux) {
            next_aux = a.time + 1.f / 30.f;
            used = mesh_count = 0;
            repeater_draw(&a);
            if (!aux_frame(batch, used)) {
                aux_close();
                notify(&a, english ? "Display disconnected" : "副画面が切断されました");
            }
        }
        int hz = (int[]){60, 120, 240, 0, 30, 90, 100, 144, 165}[a.p.limit];
        room_stream_tick(dt);
        double cost = 1000. * (SDL_GetPerformanceCounter() - begin) / freq;
        adapt(&a, cost, hz, dt);
        double ms = (hz ? 1000. / hz : 0) - cost;
        if (ms > 1)
            SDL_Delay((Uint32)ms);
    }
    save_profile(&a);
done:
    crew_pads_close();
    aux_close();
    room_stream_close();
    audio_close();
    gpu_close();
    SDL_DestroyWindow(w);
    SDL_free(a.dir);
    SDL_Quit();
    return result;
}
