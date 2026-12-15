#include "ops.h"

// Signed increments are applied to the sortie copy after refitting. A stock
// hull still has at least 3 EN/s and 27 effective shield with any loadout.
int component_bonus(const Profile *p, int gear) {
    // Index 0 is the reactor (gear -1), followed by gear 0 through 5.
    static const int slot[] = {0, 2, 1, 1, 0, 2, 0};
    static const int delta[][3] = {
        {0, -1, 1}, {0, 2, -1}, {0, -1, 2}, {0, 2, -1}, {0, 2, -1}, {0, -1, 2}, {0, 0, 0}};
    return delta[gear + 1][p->parts[p->model][slot[gear + 1]]];
}

int installed_reactor(const Profile *p) {
    return p->reactor + (p->model == 0 ? p->refit[0] : 0) + component_bonus(p, -1);
}

int parts_test(void) {
    App a = {.preview = true};
    for (int i = 0; i < 5; i++) {
        a.p.model = i;
        for (int n = 0; n < 27; n++) {
            int *p = a.p.parts[i];
            p[0] = n % 3;
            p[1] = n / 3 % 3;
            p[2] = n / 9;
            refit_apply(&a);
            refit_apply(&a);
            const int *g = a.g.gear;
            if (g[3] != (int[]){0,2,-1}[p[0]] || a.g.reactor != (int[]){0,-1,1}[p[0]] ||
                g[2] != (int[]){0,2,-1}[p[1]] || g[1] != (int[]){0,-1,2}[p[1]] ||
                g[0] != (int[]){0,2,-1}[p[2]] || g[4] != (int[]){0,-1,2}[p[2]])
                return 1;
        }
    }
    return 0;
}
