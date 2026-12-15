#pragma once

// Route stores zone + 1. Zero initialization always means no route.
typedef struct {
    int route;
    float closing, distance;
} Voyage;
