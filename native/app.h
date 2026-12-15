#pragma once
#include "arsenal_state.h"
#include "auto.h"
#include "battle_state.h"
#include "bounty_state.h"
#include "career_state.h"
#include "fleet_state.h"
#include "interdict_state.h"
#include "market_state.h"
#include "voyage.h"
#include "radio_state.h"
#include "star.h"
typedef struct {
    Vec pos;
    float life, age, progress;
    int grade;
    bool working;
} Wreck;
typedef struct {
    bool active, complete;
    unsigned claimed;
    int stage, band;
    float elapsed, flash;
    int payout;
} Observatory;

enum Page { HOME, CONTRACT, HANGAR, OPTIONS, GUIDE, FLIGHT, PAUSE, REPORT, HUB };
typedef struct {
    bool valid, docked;
    int model, port;
    float x, z, pitch, yaw;
} DeckPose;
typedef struct {
    float x, z, yaw, pitch;
    float stride, zoom, pace, bob;
    bool active, station, docked, left_foot, sprint;
    bool yard;
    float yard_time;
    float hatch, equalize;
    unsigned berth_lights;
    bool opening;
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
    int seat[3];
    int wrist_mission;
    int module[4];
    int stock[3], experience[3];
    int hud_x[3], hud_y[3]; // Offsets in the 1600 x 900 design space.
    int refit[5]; // SF10: individual hull tiers, in hangar order.
    int parts[5][3]; // Per hull, three interchangeable component slots.
    int hud_yaw[3], hud_pitch[3], hud_roll[3]; // SF11: panel angles in degrees.
    int hud_orbit[3]; // Horizontal position around the seat, in degrees.
    int furniture, annex, prizes, spares; // SF12: home layout and captured hulls.
    int parcel_from, parcel_to, deliveries, race_best[3], port_tier[3]; // SF13
    int survey[3], deck_hidden, deck_left; // SF14
} Profile;
typedef struct {
    float energy[100], heat[100], shield[100];
    int next, count;
    float time;
} Telemetry;
typedef struct {
    int mask, hover, pressed;
    float travel[3], spring;
    int drag, front;
    float grab_u, grab_v;
    bool layout;
    bool pointer, latched, wrist_auto, wrist_manual, operations, recovery, link;
} ConsoleState;
typedef struct {
    float dx, dy, turn, lift;
    bool active;
} MouseStick;
typedef struct {
    int state, lane, gate, score, combo, hits, payout, best;
    float pos, time;
} PortRace;
typedef struct {
    enum Page page;
    Profile p;
    struct {
        float hold[3], timer[3];
        int action[3], row, directive[3], step, category, choice, recent[3];
        bool piloting, open, orders, resume;
    } crew;
    Telemetry tele;
    ConsoleState console;
    struct {
        float dx, dy, zoom, goal, pressed_at;
        int pressed;
        bool hand;
    } helm;
    Observatory observatory;
    Walk walk, before_inspection;
    int port_ui, port_row;
    int deck_pin[2]; // zero for automatic guidance, otherwise destination + 1
    PortRace race;
    Walk home_pose, carrier_pose;
    int home_draft;
    bool aboard, capture_mode;
    float sortie, hangar_hp[256];
    int sortie_mode, sortie_unit;
    float meal, rest, pastime;
    int recipe, leisure;
    int watch, shift;
    float watch_time;
    int coolant_bus;
    float maintenance;
    int inspection_model;
    DeckPose deck_pose;
    AutoState copilot;
    float generator, shield_transfer, overload, chat_until;
    float eclipse_charge, eclipse_lock;
    bool eclipse_held;
    int eclipse_target;
    Vec eclipse_point;
    int speaker, dialogue;
    bool cruising;
    int seated_ai;
    Vec stick;
    float pedals;
    int grip;
    float drag_x, drag_y;
    MouseStick mouse_stick;
    unsigned char lod[256];
    struct Attitude {
        float yaw, pitch, bank, power;
    } attitude[256];
    bool free_look;
    float look_yaw, look_pitch;
    bool suppress_click;
    Game g;
    bool residence;
    struct {
        Wreck wrecks[24];
        int goods[3], teams;
        float range;
    } recovery;
    int row, mission, reward;
    bool compare_hulls, refit_offer;
    bool parts_open, wait_throttle_release, resume_walk;
    int parts_row, parts_draft[3];
    int reel_frame;
    bool aft_view, front_view;
    bool end, preview, save_error, cinematic, flight_settings;
    float budget_scale, frame_avg, budget_time;
    float camera_start;
    float time, entered, spool;
    struct {
        float left, yaw, pitch;
        enum WakeKind { WAKE_DRIVE, WAKE_LANE, WAKE_GATE, WAKE_JUMP, WAKE_FORCED } kind;
    } wake;
    char *dir;
    int op, cursor, column, option, mode, wave, deployed, nav;
    Vec waypoint;
    char notice[256];
    float notice_until;
    careerState career;
    battleState battle;
    fleetState fleet;
    marketState market;
    Voyage voyage;
    arsenalState arsenal;
    radioState radio;
    float passage, travel;
    int arrival;
    bool dock_on_arrival;
    interdictState interdict;
    bountyState bounty;
} App;
float deck_extension(int model);
float hull_length(int model);
float hull_scale(int model);
float hull_beam(int model);
void menu(App *a);
int component_bonus(const Profile *p, int gear);
int installed_reactor(const Profile *p);
void parts_draw(const App *a);
void parts_tap(App *a, float x, float y, bool press);
void parts_key(App *a, SDL_Keycode key);
int parts_test(void);
void refit_apply(App *a);
int refit_test(void);
void hud(const App *, int view, int range);
void reel_titles(const App *a);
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
bool wrist_mission_active(const App *);
void wrist_contract(const App *, char *, size_t);
void wrist_bounty(const App *, char *, size_t, char *, size_t);
void console_tick(App *, float);
bool console_key(App *, SDL_Keycode);
SDL_Keycode console_hit(App *, float, float);
void console_draw(const App *);
bool console_editing(const App *);
void console_toolbar(const App *);
void repeater_draw(const App *);
void scope_draw(const App *, float, float);
void systems_draw(const App *, float, float);
void vector_draw(const App *, float, float);
bool aux_toggle(SDL_Window *, const uint8_t *);
Uint32 aux_id(void);
void aux_close(void);
bool aux_frame(const Vertex *, int);
int console_test(void);
void crew_menu(const App *);
void crew_ai(App *, Input *, float);
const char *crew_activity(const App *, int);
int crew_ai_test(void);
void crew_pads_open(void);
void crew_pads_close(void);
void crew_pad_event(const SDL_Event *);
int crew_pads(void);
SDL_Keycode crew_pad_key(const App *, const SDL_Event *);
SDL_Keycode crew_input(App *, SDL_Keycode);
void crew_key(App *, SDL_Keycode);
void crew_strip(const App *, bool);
int crew_test(void);
void orders_draw(const App *);
void orders_key(App *, SDL_Keycode);
void orders_mouse(App *, float, float, bool);
int orders_test(void);
const char *crew_owner(const App *, int);
const char *order_name(int role, int id);
