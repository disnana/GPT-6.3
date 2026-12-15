#pragma once
#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    float x, y, u, v;
    uint32_t rgba;
} Vertex; // screen px 1600x900 top left. memory R G B A. UV negative x = solid, otherwise atlas red coverage
#define MAX_MESHES 1024
typedef struct {
    int first, count;
    bool monitor;
} MeshRun;
extern int mesh_count;
extern MeshRun meshes[MAX_MESHES];
extern int detailed;
#define MAX_VERTS 524288
#define ATLAS 2048
typedef struct { float row[12]; } DockFrame;
typedef struct {
    float time, yaw, pitch, scene, quality, glow, bank, focal, realistic, eyeX, eyeZ, headYaw, headPitch;
    float driveYaw, drivePitch, drive, motion; // negative exit bands, charge 0..1, active 2, motion 0..1
    DockFrame dock;
} Sky; // scene 0 menu, 1 flight
bool gpu_init(SDL_Window *w, const uint8_t *atlas);
bool gpu_frame(const Vertex *v, int count, Sky sky, const char *ppm); // optional screenshot
void gpu_close(void);
// color arguments 0xRRGGBBAA
typedef uint32_t Color;
void tri(float x, float y, float x2, float y2, float x3, float y3, Color c);
void line(float x, float y, float x2, float y2, float width, Color c);
void box(float x, float y, float w, float h, Color c);
void disk(float x, float y, float radius, Color c);
void ring(float x, float y, float radius, float width, Color c);
void glow(float x, float y, float radius, Color c);
void text(float x, float y, float size, Color c, const char *s); // y top
float measure(float size, const char *s);
void capital_ship(float x, float y, float span, float yaw, float pitch, float roll, int type, float thrust,
                  float time);
void ship(float x, float y, float span, float yaw, float pitch, float roll, int model, float thrust,
          float time); // yaw,pitch,roll radians, 0 = rear, positive yaw nose to right, pitch up. model 0-2
                       // player,3 enemy,4 ally
typedef struct {
    float x, y, z;
} Vec;
typedef struct {
    Vec pos, vel;
    float hp, shield, flash;
    int kind, victim;
    float since_hit;
} Unit; // hp <=0 dead, kind 0 enemy,1 heavy,2 ally,3 rescue pod,4 carrier
typedef struct {
    Vec pos, vel;
    float life, damage;
    int heavy, guard; // guard = -1 in flight, otherwise ally index during interception flash
} EnemyBolt;
typedef struct {
    Vec pos, vel;
    float yaw, pitch, roll, hp, shield, heat, energy, boost, time, shot, hurt, hyper;
    int target, kills, rescued, status, unit_count, priority, assist, formation, model, mission, cold;
    Unit units[256];
    Vec anchor, momentum;
    float anchor_yaw, anchor_pitch, warp_cd, drive_cd, fire_cd, quiet;
    int inertia, reactor, victim;
    float recharge_delay;
    Vec contact;
    int difficulty, gear[6];
    float skill_active, skill_cd;
    int order, chip[256], part[256], frame[256];
    float order_cd, order_active, pivot, pivot_cd, dash_cd;
    Vec decoy, decoy_vel;
    float stasis[256], overdrive;
    int hull_hits;
    EnemyBolt bolts[192];
    int bolt_count;
    float guard_cd[256];
    float bank, armor;
    int drive, realistic;
    float focal, counter;
    uint8_t wreck[256]; // one-shot salvage event per unit, consumed before slots are reused
    int port_tier[3];
} Game; // hp,shield,energy,boost,heat 0..100, shot/hurt fraction 0..1. status 0 live 1 win 2 lost. forward +Z
        // right +X up +Y
typedef struct {
    float turn, lift, throttle, strafe;
    int fire, boost, track, action;
    float climb, bank;
    int brake;
} Input; // axes -1..1; action 1 target 2 assist 3 power 4 hyper 5 formation 6 warp 7 transfer 8 drift 9 skill
         // 10 order 11 pivot 12 dash left 13 right
float evade_window(const Game *g);
void start_game(Game *g, int model, int mission);
void step_game(Game *g, Input input, float dt);
int ftl_cost(int drive);
void hull_damage(Game *g, float damage);
void damage_unit(Game *g, int index, float amount);
bool project(const Game *g, Vec p, float *x, float *y, float *depth); // false if behind
void audio_init(void);
void audio_update(const Game *game, float volume); // NULL menu
enum {
    SOUND_SEAL = 6,
    SOUND_PANEL,
    SOUND_DECK_L,
    SOUND_DECK_R,
    SOUND_PORT_L,
    SOUND_PORT_R,
    SOUND_DEPLOY,
    SOUND_RETRACT,
    SOUND_ROCKER,
    SOUND_COUNTER,
    SOUND_PRESSURE,
    SOUND_HATCH,
    SOUND_RELEASE,
    SOUND_LAUNCH,
    SOUND_EXIT,
    SOUND_INTERDICT
};
void audio_module(int slot, int variant);
void audio_event(int event); // 0 hover 1 accept 2 launch 3 victory 4 defeat
void audio_close(void);
extern Vertex batch[MAX_VERTS];
extern int used;
const uint8_t *font_init(void);
void draw_glow(float fraction);
void gpu_settings(int vsync, int aa);
void audio_mix(float music, float effects);

extern bool english;
const char *translated(const char *s);
void deck_camera(Game *camera, float x, float z, float yaw, float pitch);
