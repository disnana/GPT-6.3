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
    a->cursor = a->column = a->option = 0;
    a->notice_until = 0;
}
void start_sortie(App *a, int mission) {
    a->op = 0;
    a->nav = 0;
    a->notice_until = 0;
    a->mission = mission;
    start_game(&a->g, a->p.model, mission);
    a->g.reactor = a->p.reactor;
    a->g.difficulty = a->p.level;
    memcpy(a->g.gear, a->p.gear, sizeof a->p.gear);
    a->page = FLIGHT;
    a->entered = a->time;
    a->row = 0;
    battle_start(a);
    fleet_start(a);
    career_start(a);
    arsenal_start(a);
    market_start(a);
    audio_event(2);
}
void operations_key(App *a, SDL_Keycode key) {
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
    case 5:
        battle_key(a, key);
        break;
    }
}
void operation_screen(App *a) {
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
    case 5:
        battle_draw(a);
        break;
    }
}
void simulate(App *a, Input in, float dt) {
    Game *g = &a->g;
    if (a->nav) {
        g->assist = 0;
        g->inertia = 0;
        in.track = 0;
        float x = a->waypoint.x - g->pos.x, y = a->waypoint.y - g->pos.y, z = a->waypoint.z - g->pos.z;
        float angle = atan2f(x, z) - g->yaw;
        in.turn = SDL_clamp(atan2f(sinf(angle), cosf(angle)) * 3, -1.f, 1.f);
        in.lift = SDL_clamp((atan2f(y, hypotf(x, z)) - g->pitch) * 3, -1.f, 1.f);
        in.throttle = hypotf(in.turn, in.lift) > .65f ? -1 : 1;
    }
    arsenal_input(a, &in);
    step_game(g, in, dt);
    arsenal_tick(a, in, dt);
    fleet_tick(a, in, dt);
    battle_tick(a, in, dt);
    market_tick(a, in, dt);
    career_tick(a, in, dt);
    if (!a->op)
        finish(a);
}
void instruments(App *a) {
    market_hud(a);
    fleet_hud(a);
    battle_hud(a);
    career_hud(a);
    arsenal_hud(a);
    const char *skills[] = {"再起動", "位相突進", "防御ドーム", "分身", "太陽嵐"};
    char buf[128];
    snprintf(buf, sizeof buf, "U  %s   %.1f s     Z  %s", skills[a->g.model], a->g.skill_cd,
             a->g.order ? "集中" : "迎撃");
    box(55, 425, 374, 33, 0x061422db);
    text(67, 431, 17, 0x8aeafaff, buf);
}
