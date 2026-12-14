#pragma once
typedef struct {
    Vec carrier, track, drift, previous;
    int cargo, raider, salvage, kills, banked;
    bool raided, stolen;
    float lock, cover, repair, refit, passage, boost, bump, salvo;
} marketState;
