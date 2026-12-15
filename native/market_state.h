#pragma once
typedef struct {
    Vec carrier, track, drift, previous;
    int cargo, raider, salvage, kills, banked;
    bool raided, stolen, approach, final_leg, trim;
    float clamp_time;
    bool moored;
    float outbound;
    Vec capture_pos;
    float lock, cover, repair, refit, passage, boost, bump, salvo;
} marketState;
