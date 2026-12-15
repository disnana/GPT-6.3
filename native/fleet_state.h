#pragma once
#include <stdbool.h>
typedef struct {
    int first;
    int batch, preset, quantity;
    int filter, amount, sort;
    bool confirm, owned_only;
} fleetState;
