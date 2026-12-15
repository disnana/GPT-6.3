#pragma once
#include <stdbool.h>

// Route stores zone + 1. Zero initialization always means no route.
typedef struct {
    int route;
    float closing, distance;
    bool hold_short, holding, fast, departing;
    enum { FTL_NONE, FTL_DEPART, FTL_RESUME } pending;
} Voyage;
