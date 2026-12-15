#pragma once
#include <math.h>
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <stdint.h>
typedef struct {
  float x, z;
} V;
typedef struct {
  V p;
  float hp, maxhp, yaw, hit, swing, cd, slow;
  int kind, tier;
} Unit;
typedef struct {
  V a, b;
  float radius, life, duration;
  int kind;
} Effect;
typedef struct {
  Unit hero, god, core, mob[48], tower[10];
  Effect fx[160];
  float time, spawn, warn, cd, dash, inv, blast, mana, death, shake, streak,
      age;
  int stage, gold, kills, combo, phase, selected, offers[3], relic[12], reroll,
      picks, level[3], events, rng, slot, denied;
  int mirror, road, roads[2], omen, raid;
  float reward, grace, meteor, discovery;
  int slayer, judgment;
  int oath, fulfilled, kill_start;
  float counter, blessing;
  uint8_t deck[100];
  int left, last_spell, practice, spell;
  float timer, span;
  int condition, met, hits;
  V anchor, source;
  char title[96], hint[96];
} Game;
typedef struct {
  V move, aim;
  int attack, spell, dash, ult, build, autoaim, sanctuary, smite;
} Input;
typedef struct {
  int shards, level[3], music, volume, assist, quality, best;
  char mastery[100];
} Profile;
int profile_size(void);
int live_load(Game *, Profile *);
void live_commit(void);
int live_sync(Game *, Profile *);
void live_start(Game *, int, int, int, int);
void live_action(Game *, int);
void live_step(Game *, Input, float);
void live_clear_events(Game *);
int live_upgrade(int);
void live_options(int, int, int, int);
int live_flush(Profile *);
void reset(Game *, int seed, int damage, int defense, int supply);
void action(Game *, int key);
void simulate(Game *, Input, float);
int counter_ready(const Game *);
int cost(const Game *, V);
int abi(void);
void draw_mirror(Vector3 pos, float t, float hp, float hit, float attack,
                 float death);
static inline int cinematic(const Game *g) {
  return g->judgment == -1 ||
         (g->phase == 3 && g->fx[72].kind == 34 && g->fx[72].life > 0);
}
static inline int duel(const Game *g) { return g->mirror; }
void draw_god(Vector3 pos, int stage, float t, float hp, float hit,
              float attack, float death);
void draw_unit(Vector3 pos, int type, float yaw, float t, float move,
               float attack, float hit, int tier);
void draw_arena(float t, int stage, float core_hp, float core_hit);
void music_init(void);
void music_tick(float intensity, float music_volume, float fx_volume);
void sfx(int id);
void music_close(void);
void effects_begin(void);
void effects_end(void);
void draw_effect(int kind, Vector3 from, Vector3 to, float radius, float age,
                 float t);
void scene_init(int width, int height);
void scene_close(void);
V scene_draw(Game *g, float t, int title, Vector2 mouse);
const char *godname(int stage);
void hud(Game *g, V aim, int autoaim);
int draft(Game *g, Vector2 mouse, float t);
void collection(Game *g);
void label(const char *s, float x, float y, float size, Color c, int align);
extern const unsigned char typeface[], alphabet[], vertex[], material[],
    sky_code[], post_code[];
extern const int typeface_length;
extern bool safe_mode;
void boot_begin(void);
void boot_log(int level, const char *fmt, va_list args);
int boot_failure(const char *msg);

int routes(Game *g, Vector2 mouse, float t);
const char *road_name(int id);
