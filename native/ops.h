#pragma once
#include "app.h"
// Operations screens share the same navigation: op=1 career, 2 fleet, 3 market, 4 gear, 5 choice.
#define OPS_API(name)                                                                                        \
    void name##_draw(App *a);                                                                                \
    void name##_key(App *a, SDL_Keycode key);                                                                \
    void name##_start(App *a);                                                                               \
    void name##_tick(App *a, Input in, float dt);                                                            \
    void name##_hud(App *a);                                                                                 \
    int name##_test(void)
OPS_API(fleet);
OPS_API(career);
OPS_API(market);
OPS_API(battle);
OPS_API(arsenal);
void notify(App *a, const char *s);
void open_ops(App *a, int op);
void start_sortie(App *a, int mission);
void career_pay(App *a);
int grade(const App *a);
void damage_unit(Game *g, int index, float amount);
int fleet_active(const App *a);
void arsenal_input(App *a, Input *in);
void market_field(App *a);
void operations_key(App *, SDL_Keycode);
void operation_screen(App *);
void simulate(App *, Input, float);
void instruments(App *);
bool market_blocked(Vec from, Vec to);
