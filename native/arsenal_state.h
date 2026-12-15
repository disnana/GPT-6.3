#pragma once
#include "star.h"

typedef struct {
    Vec pos, dir;
    float age, power;
    int target;
} Dart;

typedef struct {
    int selected, locks[6], count, kills;
    bool fire, scanning, jam, direct;
    int held, tapped;
    float cooldown[4], reload, progress, charge, core_cd, arc_time, skim[256];
    Vec beam[4], well, chain[256];
    Vec echo;
    bool split;
    int jumps;
    float flash[4], well_life, well_tick, well_power;
    Dart darts[6];
} arsenalState;
