#pragma once
#include "arsenal_state.h"
#include "battle_state.h"
#include "bounty_state.h"
#include "career_state.h"
#include "fleet_state.h"
#include "interdict_state.h"
#include "market_state.h"
#include "radio_state.h"
#include "star.h"
enum Page { HOME, CONTRACT, HANGAR, OPTIONS, GUIDE, FLIGHT, PAUSE, REPORT, HUB };
typedef struct {
    float x, z, yaw, pitch;
    float stride, zoom;
    bool active, station, docked, left_foot;
} Walk;
typedef struct {
    int model, chip, part, active, chips, parts;
} Wing;
typedef struct {
    int credits, owned, model, missions, volume, view, range, sensitivity, limit, reactor;
    int level, gear[6], deal, rep, fulfilled[6], medals[5], records[5], trophies[5], count, carrier;
    int port, prices[3], trips, freight, destination, mask, linked;
    Wing wing[120];
    int music, effects, vsync, aa, quality, glow, motion, language;
    int estate, staff, claims, drive, route, chapter;
    int realistic, detailed, fov, adaptive, preload, structures;
} Profile;
typedef struct {
    float energy[100], heat[100], shield[100];
    int next, count;
    float time;
} Telemetry;
typedef struct {
    int mask, hover, pressed;
    float travel[3], spring;
    bool pointer;
} ConsoleState;
typedef struct {
    enum Page page;
    Profile p;
    Telemetry tele;
    ConsoleState console;
    struct {
        float dx, dy, zoom, goal, pressed_at;
        int pressed;
        bool hand;
    } helm;
    Walk walk;
    unsigned char lod[256];
    bool free_look;
    float look_yaw, look_pitch;
    bool suppress_click;
    Game g;
    int row, mission, reward;
    bool end, preview, save_error, cinematic, flight_settings;
    float budget_scale, frame_avg, budget_time;
    float camera_start;
    float time, entered, spool;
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
    radioState radio;
    float passage, travel;
    int arrival;
    interdictState interdict;
    bountyState bounty;
} App;
void menu(App *a);
void choose(App *a, int delta);
void move_row(App *a, int delta);
void back(App *a);
int pick(const App *a, float x, float y);
void load_profile(App *a);
void save_profile(App *a);
bool legacy_profile_test(App *a, const char *path);
void finish(App *a);
void playfield(App *a);
int options_test(void);
void options_draw(App *);
void options_key(App *, SDL_Keycode);
void options_tap(App *, float x, float y, bool press);
void guide_draw(App *);
void guide_key(App *, SDL_Keycode);
void radio_start(App *);
void radio_tick(App *, float dt);
void radio_hud(App *);
bool read_godot(Profile *, const char *);
int import_profile(const char *);
int import_test(void);
void telemetry_sample(App *);
void console_tick(App *, float);
bool console_key(App *, SDL_Keycode);
SDL_Keycode console_hit(App *, float, float);
void console_draw(const App *);
void repeater_draw(const App *);
void scope_draw(const App *, float, float);
void systems_draw(const App *, float, float);
void vector_draw(const App *, float, float);
bool aux_toggle(SDL_Window *, const uint8_t *);
Uint32 aux_id(void);
void aux_close(void);
bool aux_frame(const Vertex *, int);
int console_test(void);
