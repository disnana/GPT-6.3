#pragma once
#include "app.h"
enum CrewDirective { AI_ADAPTIVE, AI_PURSUIT, AI_PROTECT, AI_COOL, AI_STANDBY };
enum HelmDirective { AI_COURSE = 5, AI_BRAKE };
enum TacticalDirective { AI_LOCK = 5, AI_NEAREST, AI_HEAVY, AI_RESCUE };
enum EngineerDirective { AI_SAVE = 5, AI_REPAIR, AI_BOOST };
enum CrewActivity {
    CREW_IDLE,
    CREW_MANUAL,
    CREW_FOLLOW,
    CREW_CATCHUP,
    CREW_NAV,
    CREW_TRANSIT,
    CREW_RESCUE,
    CREW_FOCUS,
    CREW_SCREEN,
    CREW_MARK,
    CREW_SEARCH,
    CREW_BALANCE,
    CREW_DRIVE,
    CREW_COOL,
    CREW_SHIELD,
    CREW_REPAIR,
    CREW_RECHARGE,
    CREW_VENT,
    CREW_COURSE,
    CREW_BRAKE,
    CREW_BOOST,
    CREW_LOCK
};
const char *crew_activity(const App *, int role);
