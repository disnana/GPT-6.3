#pragma once
#include <stdbool.h>

typedef struct {
    int target, alias, price, earned;
    float scan;
    bool down, settled;
} bountyState;
