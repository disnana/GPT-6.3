#include "app.h"
#include <stdio.h>
#include <string.h>

#define L(j, e) (english ? (e) : (j))
static const int contract[] = {1, 4, 2};
static bool allowed(const App *a, int role, int value) {
    return value == 2 ? (a->p.staff & contract[role]) != 0 : value != 3 || role > 0;
}
static void clear_assignment(App *a, int role) {
    if (!role && a->crew.piloting) {
        a->g.assist = 0;
        a->crew.piloting = false;
    }
    a->crew.timer[role] = a->crew.hold[role] = 0;
    a->crew.action[role] = 0;
    a->crew.directive[role] = 0;
}
void crew_key(App *a, SDL_Keycode key) {
    if (!a->crew.open) {
        a->crew.resume = a->crew.orders;
        a->crew.orders = false;
        a->crew.open = true;
        a->notice_until = 0;
        a->console.pointer = false;
        audio_event(SOUND_DEPLOY);
        return;
    }
    int i = a->crew.row;
    if (key == SDLK_BACKSPACE || key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        a->crew.open = false;
        a->crew.orders = a->crew.resume;
        a->crew.resume = false;
        save_profile(a);
        audio_event(SOUND_RETRACT);
        return;
    }
    if (key >= SDLK_0 && key <= SDLK_3) {
        int n = key - SDLK_0;
        for (int r = 0; r < 3; r++) {
            clear_assignment(a, r);
            a->p.seat[r] = (!r || !n) ? 0 : r < n ? 3 : 1;
        }
    } else if (key == SDLK_UP || key == SDLK_DOWN || key == SDLK_TAB) {
        a->crew.row = (i + (key == SDLK_UP ? 2 : 1)) % 3;
    } else if (key == SDLK_LEFT || key == SDLK_RIGHT) {
        int mode = a->p.seat[i];
        do {
            mode = (mode + (key == SDLK_LEFT ? 3 : 1)) % 4;
        } while (!allowed(a, i, mode));
        clear_assignment(a, i);
        a->p.seat[i] = mode;
    } else
        return;
    audio_event(SOUND_ROCKER);
}
SDL_Keycode crew_input(App *a, SDL_Keycode k) {
    if (a->p.seat[1] == 3) {
        if (k == SDLK_KP_7)
            k = SDLK_TAB;
        if (k == SDLK_KP_8)
            k = SDLK_y;
        if (k == SDLK_KP_9)
            k = SDLK_z;
        if (k == SDLK_KP_4)
            k = SDLK_m;
    }
    if (a->p.seat[2] == 3) {
        if (k == SDLK_KP_1)
            k = SDLK_5;
        if (k == SDLK_KP_2)
            k = SDLK_6;
        if (k == SDLK_KP_3)
            k = SDLK_7;
        if (k == SDLK_KP_0)
            k = SDLK_8;
        if (k == SDLK_KP_PERIOD)
            k = SDLK_j;
    }
    int role = -1;
    switch (k) {
    case SDLK_l:
        a->crew.piloting = false; // Pilot now owns the assist switch.
        /* fall through */
    case SDLK_c:
    case SDLK_x:
    case SDLK_g:
    case SDLK_h:
    case SDLK_p:
    case SDLK_o:
    case SDLK_COMMA:
    case SDLK_PERIOD:
        role = 0;
        break;
    case SDLK_TAB:
    case SDLK_y:
    case SDLK_z:
        role = 1;
        break;
    case SDLK_t:
    case SDLK_j:
        role = 2;
        break;
    }
    if (k >= SDLK_5 && k <= SDLK_8 && ((a->console.mask & 4) || a->p.seat[2] == 3))
        role = 2;
    if (role >= 0 && (a->p.seat[role] == 1 || a->p.seat[role] == 2))
        a->crew.hold[role] = 4;
    return k;
}
const char *crew_owner(const App *a, int role) {
    switch (a->p.seat[role]) {
    case 1:
        return "AI";
    case 2:
        return role == 0 ? L("イロ", "IRO") : role == 1 ? L("エナ", "ENA") : L("ノア", "NOA");
    case 3:
        return role == 2 && a->p.seat[1] == 3 ? "P3" : "P2";
    default:
        return "P1";
    }
}
void crew_strip(const App *a, bool remote) {
    if (!remote && !(a->p.seat[0] || a->p.seat[1] || a->p.seat[2]))
        return;
    const char *role[] = {L("操縦", "FLIGHT"), L("索敵", "TACTICS"), L("機関", "POWER")};
    for (int i = 0; i < 3; i++) {
        int column = i == 1 ? 0 : i == 0 ? 1 : 2;
        float x = remote ? 68 + column * 502 : 493 + i * 205, y = remote                ? 730
                                                                  : a->console.mask & 3 ? 187
                                                                                        : 142;
        float w = remote ? 460 : 201;
        Color col = a->crew.hold[i] > 0 ? 0xffc56aff : 0x73fcf3ff;
        box(x, y, w, 36, 0x041322e0);
        box(x, y, 3, 36, col);
        char label[144];
        snprintf(label, sizeof label, "%s   /   %s", role[i], crew_owner(a, i));
        text(x + 12, y + 6, 16, col, label);
        if (remote) {
            const char *msg = a->crew.hold[i] > 0    ? L("手動優先", "Manual override")
                              : a->crew.directive[i] ? order_name(i, a->crew.directive[i])
                                                     : crew_activity(a, i);
            text(x + w - measure(16, msg) - 14, y + 6, 16, 0xe2f3ffff, msg);
        } else if (a->crew.hold[i] > 0)
            box(x, y + 33, w * a->crew.hold[i] / 4, 3, col);
    }
}
int crew_test(void) {
    App a = {.preview = true};
    load_profile(&a);
    crew_key(&a, SDLK_BACKSPACE);
    for (int n = 0; n < 4; n++) {
        crew_key(&a, SDLK_0 + n);
        if (a.p.seat[0] || a.p.seat[1] != (n > 1 ? 3 : n ? 1 : 0) || a.p.seat[2] != (n > 2 ? 3 : n ? 1 : 0))
            return 1;
    }
    if (crew_input(&a, SDLK_KP_7) != SDLK_TAB || crew_input(&a, SDLK_KP_0) != SDLK_8)
        return 1;
    crew_key(&a, SDLK_0);
    if (crew_input(&a, SDLK_KP_7) == SDLK_TAB)
        return 1;
    for (int i = 0; i < 3; i++) {
        crew_key(&a, SDLK_RIGHT);
        crew_key(&a, SDLK_RIGHT);
        if (a.p.seat[i] == 2)
            return 1;
        a.p.staff |= contract[i];
        a.p.seat[i] = 1;
        crew_key(&a, SDLK_RIGHT);
        if (a.p.seat[i] != 2)
            return 1;
        crew_key(&a, SDLK_DOWN);
    }
    crew_key(&a, SDLK_RETURN);
    crew_input(&a, SDLK_t);
    return a.crew.open || a.crew.hold[2] != 4;
}
