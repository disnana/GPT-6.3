#pragma once

// Transient bridge controls. Never persist an active autopilot across sorties.
typedef struct {
    int mode, activity, last_mask;
    float helm_hold, firing_hold, retarget, flash;
} AutoState;
