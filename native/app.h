#pragma once
#include "arsenal_state.h"
#include "battle_state.h"
#include "career_state.h"
#include "fleet_state.h"
#include "market_state.h"
#include "star.h"
enum Page { HOME, CONTRACT, HANGAR, OPTIONS, GUIDE, FLIGHT, PAUSE, REPORT, HUB };
typedef struct {
    int model, chip, part, active, chips, parts;
} Wing;
typedef struct {
    int credits, owned, model, missions, volume, view, range, sensitivity, limit, reactor;
    int level, gear[6], deal, rep, fulfilled[6], medals[5], records[5], trophies[5], count, carrier;
    int port, prices[3], trips, freight, destination, mask, linked;
    Wing wing[120];
} Profile;
typedef struct {
    enum Page page;
    Profile p;
    Game g;
    int row, mission, reward;
    bool end, touch, preview, save_error;
    float time, entered;
    char *dir;
    int op, cursor, column, option, mode, wave, deployed, nav;
    Vec waypoint;
    char notice[256];
    float notice_until;
    careerState career;
    battleState battle;
    fleetState fleet;
    marketState market;
    arsenalState arsenal;
} App;
void menu(App *a);
void choose(App *a, int delta);
void move_row(App *a, int delta);
void back(App *a);
int pick(const App *a, float x, float y);
void load_profile(App *a);
void save_profile(App *a);
void finish(App *a);
void playfield(App *a);
