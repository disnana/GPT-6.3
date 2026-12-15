#pragma once
#include <stdbool.h>
typedef struct {
    int pirate;
    float left;
    bool triggered, returning;
    // In free flight, pirate indexes the first slot appended after the fleet.
    float warning, breakaway;
    int raiders, bounty;
} interdictState;
