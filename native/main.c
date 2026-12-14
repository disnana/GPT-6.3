#define _POSIX_C_SOURCE 200809L
#include "ops.h"
#include "platform.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(Game) == 16668 && sizeof(Input) == 32, "C/Rust ABI mismatch");
static const SDL_Keycode commands[] = {0,      SDLK_TAB,    SDLK_l, SDLK_t,      SDLK_h,
                                       SDLK_y, SDLK_g,      SDLK_j, SDLK_c,      SDLK_v,
                                       SDLK_m, SDLK_ESCAPE, SDLK_f, SDLK_LSHIFT, SDLK_SPACE};
static const char *buttons[] = {"",     "目標", "自動", "電力", "高速", "編隊", "転移", "給電",
                                "慣性", "視点", "索敵", "停止", "射撃", "加速", "追尾"};
typedef struct {
    SDL_FingerID id;
    int action;
    float x, y, u, v;
} Finger;
static Finger fingers[10];

static void command(App *a, SDL_Keycode key) {
    if (a->op) {
        operations_key(a, key);
        return;
    }
    if (key == SDLK_ESCAPE) {
        back(a);
        return;
    }
    if (a->page == HOME || a->page == HUB) {
        int op = key == SDLK_k ? 1 : key == SDLK_l ? 2 : key == SDLK_m ? 3 : key == SDLK_e ? 4 : 0;
        if (op) {
            open_ops(a, op);
            return;
        }
    }
    if (a->page == CONTRACT && (key == SDLK_LEFT || key == SDLK_RIGHT)) {
        a->mode = (a->mode + (key == SDLK_LEFT ? 3 : 1)) % 4;
        audio_event(0);
        return;
    }
    if (a->page != FLIGHT) {
        if (key == SDLK_UP || key == SDLK_w)
            move_row(a, -1);
        if (key == SDLK_DOWN || key == SDLK_s)
            move_row(a, 1);
        if (key == SDLK_RETURN || key == SDLK_SPACE)
            choose(a, 1);
        if (a->page == OPTIONS && a->row < 5 && (key == SDLK_LEFT || key == SDLK_RIGHT))
            choose(a, key == SDLK_LEFT ? -1 : 1);
        return;
    }
    arsenal_key(a, key);
    market_key(a, key);
    if (key == SDLK_l || key == SDLK_c)
        a->nav = 0;
    int act = key == SDLK_u ? 9 : key == SDLK_z ? 10 : key == SDLK_x ? 11 : 0;
    if (key == SDLK_a || key == SDLK_d) {
        static SDL_Keycode last;
        static float at;
        if (last == key && a->time - at < .28f) {
            act = key == SDLK_a ? 12 : 13;
            last = 0;
        } else {
            last = key;
            at = a->time;
        }
    }
    if (act)
        step_game(&a->g, (Input){.action = act}, 0);
    if (key == SDLK_v)
        a->p.view = (a->p.view + 1) % 3;
    if (key == SDLK_m)
        a->p.range = (a->p.range + 1) % 4;
    for (int i = 1; i <= 8; i++)
        if (key == commands[i])
            step_game(&a->g, (Input){.action = i}, 0);
}
static void tap(App *a, float x, float y, bool press) {
    if (a->op)
        return;
    if (a->page == CONTRACT && y >= 260 && y < 321 && x >= 80 && x < 540) {
        if (press) {
            command(a, x < 230 ? SDLK_LEFT : SDLK_RIGHT);
        }
        return;
    }
    int row = pick(a, x, y);
    if (row < 0)
        return;
    if (a->row != row) {
        a->row = row;
        audio_event(0);
    }
    if (press)
        choose(a, 1);
}
static float axis(float x) { return SDL_clamp(x, -1.f, 1.f); }
static void finger(App *a, SDL_TouchFingerEvent e, float x, float y) {
    a->touch = true;
    if (a->page != FLIGHT) {
        if (e.type == SDL_FINGERDOWN)
            tap(a, x, y, true);
        return;
    }
    for (int i = 0; i < 10; i++) {
        Finger *f = fingers + i;
        if (e.type == SDL_FINGERDOWN && !f->action) {
            int id = y < 770 ? (x < 800 ? -1 : -2) : 1 + (int)(x / 115);
            if (id > 14 || x < 0 || x >= 1600)
                return;
            *f = (Finger){e.fingerId, id, x, y, x, y};
            if (id > 0)
                command(a, commands[id]);
            return;
        }
        if (f->action && e.fingerId == f->id) {
            if (e.type == SDL_FINGERUP)
                f->action = 0;
            f->u = x;
            f->v = y;
            return;
        }
    }
}
static void touch_bar(void) {
    for (int i = 1; i <= 14; i++) {
        float x = (i - 1) * 115;
        box(x + 2, 774, 105, 101, i == 12 ? 0xbc5813ed : 0x0b2036ed);
        text(x + 26, 809, 26, 0xffffffff, buttons[i]);
    }
    for (int i = 0; i < 10; i++) {
        Finger f = fingers[i];
        if (f.action < 0) {
            ring(f.x, f.y, 73, 2, 0x67dcf9cc);
            disk(f.u, f.v, 20, 0x93f8ffff);
        }
    }
}
static Input sample(App *a, float mx, float my, float dt) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    float factor = .0021f * a->p.sensitivity / fmaxf(.002f, dt);
    Input in = {axis(mx * factor + k[SDL_SCANCODE_RIGHT] - k[SDL_SCANCODE_LEFT]),
                axis(-my * factor + k[SDL_SCANCODE_UP] - k[SDL_SCANCODE_DOWN]),
                k[SDL_SCANCODE_W] - k[SDL_SCANCODE_S],
                k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A],
                k[SDL_SCANCODE_F] || (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK),
                k[SDL_SCANCODE_LSHIFT],
                k[SDL_SCANCODE_SPACE],
                0};
    for (int i = 0; i < 10; i++) {
        Finger f = fingers[i];
        float dx = axis((f.u - f.x) / 80), dy = axis((f.y - f.v) / 80);
        switch (f.action) {
        case -1:
            in.strafe = dx;
            in.throttle = dy;
            break;
        case -2:
            in.turn = dx;
            in.lift = dy;
            break;
        case 12:
            in.fire = 1;
            break;
        case 13:
            in.boost = 1;
            break;
        case 14:
            in.track = 1;
            break;
        }
    }
    return in;
}
static void pilot(App *a) {
    Game *g = &a->g;
    Input in = {.fire = g->heat < 91 && g->target >= 0 && g->units[g->target].kind <= 1,
                .action = !g->assist ? 2 : 0};
    simulate(a, in, 1.f / 60);
}
static bool frame(App *a, const char *path) {
    used = 0;
    bool live = a->page == FLIGHT && !a->op;
    if (a->op)
        operation_screen(a);
    else if (live) {
        market_field(a);
        playfield(a);
        instruments(a);
        if (a->touch)
            touch_bar();
    } else
        menu(a);
    if (a->time < a->notice_until) {
        float w = measure(22, a->notice);
        box(777 - w / 2, 571, w + 46, 46, 0x021024ed);
        text(800 - w / 2, 582, 22, 0xffc176ff, a->notice);
    }
    float fade = 1 - (a->time - a->entered) * 5;
    if (fade > 0)
        box(0, 0, 1600, 900, 0x040a1400u + (unsigned)(fade * 145));
    if (used >= MAX_VERTS - 6)
        return false;
    return gpu_frame(batch, used, (Sky){a->time, a->g.yaw, a->g.pitch, live ? 1 + a->mission : 0}, path);
}
static int capture(App *a) {
    a->time = 1;
    if (!frame(a, "home.ppm"))
        return 1;
    command(a, SDLK_RETURN);
    a->time += 1;
    if (!frame(a, "contracts.ppm"))
        return 1;
    command(a, SDLK_RETURN);
    for (int i = 0; i < 2400; i++) {
        pilot(a);
        a->time += 1.f / 60;
        audio_update(&a->g, .5f);
        if (i == 55 && !frame(a, "pursuit.ppm"))
            return 1;
        if (i == 615 && !frame(a, "battle.ppm"))
            return 1;
        if (i == 220) {
            command(a, SDLK_v);
            if (!frame(a, "cockpit.ppm"))
                return 1;
        }
        if (a->g.status)
            break;
    }
    finish(a);
    a->time += 1;
    return a->page != REPORT || !a->reward || !frame(a, "report.ppm");
}
static int test(App *a) {
#define CHECK(name)                                                                                          \
    if (name##_test()) {                                                                                     \
        fprintf(stderr, #name " failed\n");                                                                  \
        return 1;                                                                                            \
    }
    CHECK(career)
    CHECK(fleet)
    CHECK(arsenal)
    CHECK(market)
    CHECK(battle)
#undef CHECK
    for (int m = 0; m < 3; m++) {
        a->page = HOME;
        a->row = 0;
        command(a, SDLK_RETURN);
        a->row = m;
        command(a, SDLK_RETURN);
        if (a->page != FLIGHT || a->g.mission != m)
            return 1;
        command(a, SDLK_ESCAPE);
        if (a->page != PAUSE)
            return 1;
        command(a, SDLK_RETURN);
        for (int n = 0; n < 5400 && !a->g.status; n++)
            pilot(a);
        finish(a);
        int paid = a->p.credits;
        finish(a);
        if (a->page != REPORT || a->g.status != 1 || !a->reward || paid != a->p.credits) {
            fprintf(stderr, "mission %d status %d pods %d kills %d time %.1f\n", m, a->g.status, a->g.rescued,
                    a->g.kills, a->g.time);
            return 1;
        }
        printf("Mission %d / %.1fs / %d CR\n", m, a->g.time, a->reward);
        choose(a, 1);
        move_row(a, 1);
        choose(a, 1);
        a->row = (m + 1) % 3;
        choose(a, 1);
        if (a->p.model != (m + 1) % 3)
            return 1;
    }
    a->row = 5;
    choose(a, 1);
    App restored = {.preview = true, .dir = a->dir};
    load_profile(&restored);
    if (restored.p.owned != 7 || restored.p.credits != a->p.credits || restored.p.reactor != 1 ||
        restored.p.missions != 3)
        return 1;
    tap(&restored, 220, 390, true);
    tap(&restored, 210, 350, true);
    if (restored.page != FLIGHT || restored.g.reactor != 1)
        return 1;
    finger(&restored, (SDL_TouchFingerEvent){.type = SDL_FINGERDOWN, .fingerId = 42}, 855, 810);
    if (!restored.g.inertia)
        return 1;
    puts("STARFALL_NATIVE_PASS");
    return 0;
}
int main(int argc, char **argv) {
    App a = {0};
    SDL_SetMainReady();
    a.preview = argc == 2 && (!strcmp(argv[1], "--capture") || !strcmp(argv[1], "--test"));
    if (argc > 1 && !a.preview)
        return 2;
    if (a.preview) {
        load_profile(&a);
        if (!strcmp(argv[1], "--test")) {
            char dir[80];
            if (!test_folder(dir, sizeof dir))
                return 1;
            char prefix[128], path[160];
            snprintf(prefix, sizeof prefix, "%s/", dir);
            a.dir = prefix;
            int status = test(&a);
            snprintf(path, sizeof path, "%spilot.dat", prefix);
            remove(path);
            remove_dir(dir);
            return status;
        }
    }
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        SDL_Log("%s", SDL_GetError());
        return 1;
    }
    if (!a.preview)
        load_profile(&a);
    SDL_Window *w =
        SDL_CreateWindow("STARFALL   /   ARMADA", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720,
                         SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    const uint8_t *pixels = font_init();
    int result = 1;
    if (!w || !pixels || !gpu_init(w, pixels)) {
        SDL_Log("Startup failed. Run in native/ with Vulkan and Pilot.otf available. %s", SDL_GetError());
        goto done;
    }
    audio_init();
    if (a.preview) {
        result = capture(&a);
        goto done;
    }
    result = 0;
    Uint64 now = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency();
    while (!a.end) {
        Uint64 begin = SDL_GetPerformanceCounter();
        float dt = fminf(.1f, (float)(begin - now) / freq);
        now = begin;
        a.time += dt;
        int width, height;
        SDL_GetWindowSize(w, &width, &height);
        float scale = fmaxf(.001f, fminf(width / 1600.f, height / 900.f));
        float ox = (width - 1600 * scale) * .5f, oy = (height - 900 * scale) * .5f;
        float mx = 0, my = 0;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            enum Page before = a.page;
            switch (e.type) {
            case SDL_QUIT:
                a.end = true;
                break;
            case SDL_WINDOWEVENT:
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST && a.page == FLIGHT && !a.op)
                    back(&a);
                break;
            case SDL_KEYDOWN:
                if (e.key.repeat)
                    break;
                if (e.key.keysym.sym == SDLK_F11)
                    SDL_SetWindowFullscreen(w, (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN)
                                                   ? 0
                                                   : SDL_WINDOW_FULLSCREEN_DESKTOP);
                else
                    command(&a, e.key.keysym.sym);
                break;
            case SDL_MOUSEMOTION:
                if (a.page == FLIGHT) {
                    mx += e.motion.xrel;
                    my += e.motion.yrel;
                } else
                    tap(&a, (e.motion.x - ox) / scale, (e.motion.y - oy) / scale, false);
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (e.button.button == SDL_BUTTON_RIGHT)
                    command(&a, SDLK_ESCAPE);
                else if (a.page != FLIGHT && e.button.button == SDL_BUTTON_LEFT)
                    tap(&a, (e.button.x - ox) / scale, (e.button.y - oy) / scale, true);
                break;
            case SDL_FINGERDOWN:
            case SDL_FINGERUP:
            case SDL_FINGERMOTION:
                finger(&a, e.tfinger, (e.tfinger.x * width - ox) / scale,
                       (e.tfinger.y * height - oy) / scale);
                break;
            }
            if (before != a.page) {
                memset(fingers, 0, sizeof fingers);
                mx = my = 0;
            }
        }
        if (a.end)
            break;
        if (SDL_GetWindowFlags(w) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(80);
            continue;
        }
        if (a.page == FLIGHT && !a.op)
            simulate(&a, sample(&a, mx, my, dt), dt);
        bool lock = a.page == FLIGHT && !a.touch && !a.op;
        if (lock != (bool)SDL_GetRelativeMouseMode())
            SDL_SetRelativeMouseMode(lock ? SDL_TRUE : SDL_FALSE);
        audio_update(a.page == FLIGHT ? &a.g : NULL, a.p.volume * .1f);
        if (!frame(&a, NULL)) {
            result = 1;
            break;
        }
        double ms = 1000. / (60 << a.p.limit) - 1000. * (SDL_GetPerformanceCounter() - begin) / freq;
        if (ms > 1)
            SDL_Delay((Uint32)ms);
    }
    save_profile(&a);
done:
    audio_close();
    gpu_close();
    SDL_DestroyWindow(w);
    SDL_free(a.dir);
    SDL_Quit();
    return result;
}
