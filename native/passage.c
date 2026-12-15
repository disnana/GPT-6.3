#include "ops.h"

// A lane connects each pair of systems. Travel is independent of the
// in-system thruster profile; no encounter simulation runs in transit.
float travel_time(const App *a, int dest, int route) {
    static const float seconds[][3] = {{0, 4, 6}, {4, 0, 5}, {6, 5, 0}};
    if ((unsigned)dest >= 3 || (unsigned)route > 1)
        return -1;
    if (dest == a->p.port)
        return 0;
    if (route == 1)
        return a->p.rep >= 260 ? .9f : -1;
    return seconds[a->p.port][dest];
}
void depart(App *a, int dest) {
    float seconds = travel_time(a, dest, a->p.route);
    if (a->op != 7)
        return;
    if (seconds <= 0) {
        notify(a, seconds < 0 ? (english ? "Permit requires 260 REP" : "ゲート通行許可には信用260が必要です")
                              : (english ? "Already here" : "現在の寄港地です"));
        return;
    }
    if (a->p.freight && dest != a->p.destination) {
        notify(a, english ? "Select the cargo destination" : "積荷の納品先を選んでください");
        return;
    }
    a->dock_on_arrival = false;
    a->arrival = dest;
    a->passage = a->travel = seconds;
    save_profile(a);
    open_ops(a, 8);
    audio_event(2);
}
void passage_tick(App *a, float dt) {
    if (a->op != 8)
        return;
    a->passage -= dt;
    if (a->passage > 0)
        return;
    a->passage = 0;
    a->mode = 0;
    a->wave = 1;
    bool gate = a->p.route == 1;
    // Cargo remains invoiced at origin prices until docking at the destination.
    if (!a->p.freight)
        a->p.port = a->arrival;
    bool dock = a->dock_on_arrival;
    a->dock_on_arrival = false;
    if (dock || a->cruising)
        free_flight(a);
    else
        start_sortie(a, a->arrival);
    warp_exit(a, gate ? WAKE_GATE : WAKE_LANE);
    if (gate)
        a->market.raided = true;
    save_profile(a);
    if (dock) {
        berth_request(a);
        notify(a, english ? "Docking at destination   /   ENTER to cancel" : "目的港へ着艦誘導中   /   ENTER で解除");
        return;
    }
    notify(a, a->market.cargo
                  ? (english ? "Arrival   /   P to deliver" : "到着   /   P で納品先へ誘導")
                  : (english ? "Arrival   /   Fleet synchronized" : "通常空間復帰   /   編隊同期完了"));
}
static int dock_route_test(int dest, int gate) {
    App a = {.preview = true};
    load_profile(&a);
    a.p.port = (dest + 2) % 3;
    a.p.route = gate;
    a.p.rep = 260;
    if (gate) {
        a.p.destination = dest;
        a.p.freight = 2;
    }
    open_ops(&a, 7);
    navigation_tap(&a, 1360, 690);
    if (a.op != 8 || !a.dock_on_arrival)
        return 1;
    operations_key(&a, SDLK_ESCAPE);
    if (a.op != 7 || a.dock_on_arrival || a.p.port == dest)
        return 1;
    navigation_key(&a, SDLK_d);
    passage_tick(&a, 9);
    if (!a.wake.left || a.wake.kind != (gate ? WAKE_GATE : WAKE_LANE))
        return 1;
    if (!a.cruising || !a.market.approach || a.op || a.mission != dest || a.interdict.warning)
        return 1;
    for (int i = 0; i < 400 && !a.walk.docked; i++)
        simulate(&a, (Input){0}, .05f);
    return !a.market.moored || !a.walk.docked || !a.walk.active || a.p.port != dest ||
           a.p.freight || a.market.cargo || a.p.trips != gate;
}

int passage_test(void) {
    for (int port = 0; port < 3; port++)
        if (dock_route_test(port, 0) || dock_route_test(port, 1))
            return 1;
    App a = {.preview = true};
    load_profile(&a);
    open_ops(&a, 7);
    a.p.route = 1;
    depart(&a, 1);
    if (a.op != 7)
        return 1;
    a.p.route = 0;
    depart(&a, 2);
    if (a.op != 8 || a.travel != 6)
        return 1;
    passage_tick(&a, 3);
    operations_key(&a, SDLK_ESCAPE);
    if (a.op != 7 || a.p.port)
        return 1;
    a.p.rep = 260;
    a.p.freight = 2;
    a.p.destination = 1;
    a.p.route = 1;
    depart(&a, 2);
    if (a.op != 7)
        return 1;
    depart(&a, 1);
    if (a.op != 8 || a.p.freight != 2)
        return 1;
    operations_key(&a, SDLK_RETURN);
    if (a.op || a.page != FLIGHT || a.mission != 1 || a.p.port != 0 || a.market.cargo != 2 ||
        !a.market.raided)
        return 1;
    a.page = HOME;
    open_ops(&a, 7);
    a.p.route = 0;
    depart(&a, 2);
    passage_tick(&a, 7);
    return a.p.port != 2 || a.page != FLIGHT || a.market.raided;
}
