#include "ops.h"

// The fourth tune is a reward for completing that hull's three paid refits.
// Keep older tunes at their original indices for SF10 and SF11 saves.
int component_bonus(const Profile *p, int gear) {
    // Index 0 is the reactor (gear -1), followed by gear 0 through 5.
    static const int slot[] = {0, 2, 1, 1, 0, 2, 0};
    static const int delta[][4] = {
        {0, -1, 1, 2}, {0, 2, -1, 3}, {0, -1, 2, 3}, {0, 2, -1, 3},
        {0, 2, -1, 3}, {0, -1, 2, 3}, {0, 0, 0, 0}};
    return delta[gear + 1][p->parts[p->model][slot[gear + 1]]];
}

int installed_reactor(const Profile *p) {
    return p->reactor + (p->model == 0 ? p->refit[0] : 0) + component_bonus(p, -1);
}

int parts_test(void) {
    for (int i = 0; i < 5; i++) {
        App a = {.preview = true};
        a.p.model = i;
        a.p.owned = 1 | (1 << i);
        a.parts_open = true;
        parts_key(&a, SDLK_4);
        parts_key(&a, SDLK_x);
        parts_tap(&a, 1330, 255, true);
        if (a.parts_draft[0] || a.parts_draft[1] || a.parts_draft[2])
            return 1;
        a.p.refit[i] = 3;
        parts_tap(&a, 1330, 255, true);
        parts_key(&a, SDLK_DOWN);
        parts_key(&a, SDLK_4);
        parts_key(&a, SDLK_DOWN);
        parts_key(&a, SDLK_LEFT);
        for (int j = 0; j < 3; j++)
            if (a.parts_draft[j] != 3 || a.p.parts[i][j])
                return 1;
        parts_key(&a, SDLK_ESCAPE);
        if (a.parts_open || a.p.parts[i][0])
            return 1;
        a.parts_open = true;
        for (int j = 0; j < 3; j++)
            a.parts_draft[j] = 0;
        parts_key(&a, SDLK_x);
        parts_key(&a, SDLK_RETURN);
        if (a.parts_open || a.p.credits)
            return 1;
        for (int j = 0; j < 3; j++)
            if (a.p.parts[i][j] != 3)
                return 1;

        // Compare every combination against the same refitted hull, including
        // maximum shared upgrades. Reapplying must never duplicate bonuses.
        int *p = a.p.parts[i];
        p[0] = p[1] = p[2] = 0;
        a.p.reactor = 3;
        for (int j = 0; j < 5; j++)
            a.p.gear[j] = 3;
        refit_apply(&a);
        int base[6];
        for (int j = 0; j < 6; j++)
            base[j] = a.g.gear[j];
        int reactor = a.g.reactor;
        for (int n = 0; n < 64; n++) {
            p[0] = n % 4;
            p[1] = n / 4 % 4;
            p[2] = n / 16;
            refit_apply(&a);
            refit_apply(&a);
            const int *g = a.g.gear;
            if (g[3] - base[3] != (int[]){0,2,-1,3}[p[0]] || a.g.reactor - reactor != (int[]){0,-1,1,2}[p[0]] ||
                g[2] - base[2] != (int[]){0,2,-1,3}[p[1]] || g[1] - base[1] != (int[]){0,-1,2,3}[p[1]] ||
                g[0] - base[0] != (int[]){0,2,-1,3}[p[2]] || g[4] - base[4] != (int[]){0,-1,2,3}[p[2]] ||
                g[5] != base[5])
                return 1;
        }
    }
    return 0;
}
