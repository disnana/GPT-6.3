#pragma once
#include "ops.h"
void room_stream_tick(float dt);
void room_stream_close(void);
void room_begin_space(const App *);
void architectural_detail(const App *);
void habitat_draw(const App *, Vec center, Color accent);
void display_panel(const App *, int id);
void bridge_panel(const App *, int id);
void room_monitors(const App *);
void room_begin(const App *, bool adjacent);
void room_box(float x, float y, float z, float width, float height, float depth, Color color);
void room_sign(float x, float y, float z, const char *label, Color color);
void room_end(void);
void interior_draw(App *);
void walk_enter(App *, bool docked);
void walk_tick(App *, float dx, float dy, float forward, float strafe, float dt);
void walk_key(App *, SDL_Keycode key);
void walk_hud(App *);
int walk_test(void);
int helm_focus(const App *);
float helm_press(const App *, int);
bool helm_lit(const App *, int);
void helm_draw(const App *);
SDL_Keycode helm_select(App *);
Vec helm_ray(const App *, float x, float y);
void glass_project(const App *, int, int);
bool glass_uv(const App *, int, float, float, float *, float *);
int helm_test(void);

float wrist_height(const App *);
void wrist_draw(const App *);

typedef struct {
    Vec center, right, up, forward;
    float width, height;
} Mount;
void angled_box(Vec center, Vec size, float yaw, float pitch, float roll, Color color);
Mount basis_at(Vec center, float yaw, float pitch, float roll);
Mount instrument(int bay);
Vec mounted(Mount m, float x, float y, float z);
Vec helm_target(int id);
void mount_box(Mount m, float x, float y, float z, float w, float h, float d, Color color);
int rack_pick(Vec direction);
void rack_draw(const App *);
void grips_draw(const App *);
int grip_pick(const App *, Vec);
int grip_test(void);
void helm_drag(App *, Input *, float, float);
void canopy_draw(const App *);
bool yard_key(App *, SDL_Keycode);
void yard_tick(App *, float, float, float, float, float);
void yard_draw(App *);
void yard_gate(const App *);
void yard_hint(const App *);
int yard_test(void);
void yard_ship(const App *, float height, float z);
void room_hull_face(Vec a, Vec b, Vec c, Vec d, Color color);
