#pragma once
#include "star.h"
enum Page { HOME, CONTRACT, HANGAR, OPTIONS, GUIDE, FLIGHT, PAUSE, REPORT };
typedef struct {
    int credits, owned, model, missions, volume, view, range, sensitivity, limit, reactor;
} Profile;
typedef struct {
    enum Page page;
    Profile p;
    Game g;
    int row, mission, reward;
    bool end, touch, preview, save_error;
    float time, entered;
    char *dir;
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
