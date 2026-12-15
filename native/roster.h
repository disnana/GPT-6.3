#pragma once
#include "app.h"

void roster_open(App *a);
void roster_key(App *a, SDL_Keycode key);
void roster_tap(App *a, float x, float y);
void roster_draw(App *a);
int roster_test(void);
