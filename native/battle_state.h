#pragma once
typedef struct {
    int boss, type, phase, perks[3], stage, waiting;
    float maximum, timer, warning, charge, flash, spawn, last_hp, collision;
    Vec mark, velocity;
} battleState;
