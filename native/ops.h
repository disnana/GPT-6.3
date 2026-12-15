#pragma once
#include "app.h"
// Operations screens share the same navigation: op=1 career, 2 fleet, 3 market, 4 gear, 5 choice,
// 6 homestead, 7 navigation, 8 transit, 9 journal.
#define OPS_API(name)                                                                                        \
    void name##_draw(App *a);                                                                                \
    void name##_key(App *a, SDL_Keycode key);                                                                \
    void name##_start(App *a);                                                                               \
    void name##_tick(App *a, Input in, float dt);                                                            \
    void name##_hud(App *a);                                                                                 \
    int name##_test(void)
void journal_draw(App *);
void journal_banner(App *);
void journal_key(App *, SDL_Keycode);
void journal_tap(App *, float, float);
void journal_finish(App *);
void journal_delivered(App *);
int journal_test(void);
void navigation_draw(App *);
void navigation_key(App *, SDL_Keycode);
void navigation_tap(App *, float, float);
int navigation_test(void);
float travel_time(const App *, int dest, int route);
void depart(App *, int dest);
void passage_tick(App *, float dt);
void transit_draw(App *);
int passage_test(void);
void ftl_key(App *);
void ftl_tick(App *, float dt, bool hit);
int ftl_test(void);
void homestead_draw(App *);
bool homestead_tap(App *, float, float);
void fleet_tap(App *, float, float);
void homestead_key(App *, SDL_Keycode);
int homestead_test(void);
void bounty_start(App *);
void bounty_pay(App *);
void bounty_tick(App *, Input, float);
void bounty_hud(App *);
int bounty_test(void);
void interdict_tick(App *, Input, float);
void interdict_hud(App *);
int interdict_test(void);
OPS_API(fleet);
OPS_API(career);
OPS_API(market);
void auto_key(App *);
void auto_tick(App *, Input *, float);
void auto_hud(App *);
int auto_test(void);
int service_price(const App *, int);
void console_deck(const App *);
bool quarters_focus(const App *);
int quarters_test(void);
float voyage_distance(const App *);
float voyage_range(const App *, int);
Vec berth_position(int zone);
Vec berth_center(const App *);
void corridor_draw(const App *);
bool voyage_key(App *, SDL_Keycode);
void voyage_tick(App *, float);
void voyage_hud(const App *);
int voyage_test(void);
void quarters_draw(const App *);
bool quarters_key(App *, SDL_Keycode);
void quarters_hud(const App *);
void berth_request(App *);
void berth_guide(App *, Vec start, Vec drift, float dt);
void launch_tick(App *, Input, float);
void berth_tick(App *, float);
void berth_hud(const App *);
OPS_API(battle);
OPS_API(arsenal);
float link_heat(const App *a, int mask);
void link_toggle(App *a, int slot);
void notify(App *a, const char *s);
void open_ops(App *a, int op);
void free_flight(App *);
void start_sortie(App *a, int mission);
void career_pay(App *a);
int grade(const App *a);
void damage_unit(Game *g, int index, float amount);
int fleet_active(const App *a);
int modules_test(void);
void modules_draw(App *);
void modules_key(App *, SDL_Keycode);
void modules_tap(App *, float, float);
const char *module_name(int slot, int variant);
void module_fx(const App *);
void arsenal_input(App *a, Input *in);
void market_field(App *a);
void operations_key(App *, SDL_Keycode);
void operation_screen(App *);
void simulate(App *, Input, float);
void instruments(App *);
bool market_blocked(Vec from, Vec to);
void eclipse_input(App *, bool held, float dt);
void eclipse_fx(const App *);
void eclipse_hud(const App *);
void engineering_key(App *, SDL_Keycode);
void engineering_tick(App *, float);
void engineering_hud(App *);
int engineering_test(void);
void social_key(App *, SDL_Keycode);
void social_hud(App *);
void social_reward(App *);
int social_test(void);
void social_room(const App *);
void bazaar_room(const App *);
void bazaar_hud(App *);
void bazaar_key(App *, SDL_Keycode);
int bazaar_test(void);

void observatory_open(App *);
void observatory_tap(App *, float, float);
void observatory_key(App *, SDL_Keycode);
void observatory_tick(App *, float);
void observatory_draw(const App *);
int observatory_test(void);
