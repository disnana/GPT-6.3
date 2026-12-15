#define _POSIX_C_SOURCE 200809L
#include "ops.h"
#include "platform.h"
#ifdef _WIN32
#include <shellapi.h>
#endif
#include <SDL_vulkan.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(sizeof(Game) == 25388 && sizeof(Input) == 40, "C/Rust ABI mismatch");
static const SDL_Keycode commands[] = {0,      SDLK_TAB,    SDLK_l, SDLK_t,      SDLK_h,
                                       SDLK_y, SDLK_g,      SDLK_j, SDLK_c,      SDLK_v,
                                       SDLK_m, SDLK_ESCAPE, SDLK_f, SDLK_LSHIFT, SDLK_SPACE};
static void command(App *a, SDL_Keycode key) {
    if (key == SDLK_F3) {
        a->p.language ^= 1;
        english = a->p.language;
        save_profile(a);
        return;
    }
    if (a->op) {
        operations_key(a, key);
        return;
    }
    if (key == SDLK_ESCAPE) {
        back(a);
        return;
    }
    if (a->page == OPTIONS) {
        options_key(a, key);
        return;
    }
    if (a->page == GUIDE) {
        guide_key(a, key);
        return;
    }
    if (a->page == HOME && key == SDLK_F2) {
        a->page = OPTIONS;
        a->row = 0;
        return;
    }
    if ((a->page == HOME || a->page == HUB || a->page == REPORT) && key == SDLK_j) {
        open_ops(a, 9);
        return;
    }
    if (a->page == HOME || a->page == HUB) {
        int op = key == SDLK_n   ? 7
                 : key == SDLK_d ? 6
                 : key == SDLK_k ? 1
                 : key == SDLK_l ? 2
                 : key == SDLK_m ? 3
                 : key == SDLK_e ? 4
                                 : 0;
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

        return;
    }
    if (key == SDLK_F9) {
        a->cinematic = !a->cinematic;
        a->camera_start = a->g.time;
        return;
    }
    if (key == SDLK_v)
        a->cinematic = false;
    if (key == SDLK_h) {
        ftl_key(a);
        return;
    }
    if (key == SDLK_g)
        a->spool = 0;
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
    if (a->page == OPTIONS) {
        options_tap(a, x, y, press);
        return;
    }
    if (a->page == GUIDE) {
        options_tap(a, x, y, press);
        return;
    }
    if (a->op) {
        if (!press)
            return;
        if (a->op == 9) {
            journal_tap(a, x, y);
            return;
        }
        if (a->op == 7) {
            navigation_tap(a, x, y);
            return;
        }
        if (a->op == 8) {
            command(a, SDLK_RETURN);
            return;
        }
        if (a->op == 6 && x >= 80 && x <= 630 && y >= 195 && y < 723 && fmodf(y - 195, 88) < 78) {
            a->cursor = (int)((y - 195) / 88);
            command(a, SDLK_RETURN);
        } else if ((a->op == 1 || a->op == 4) && x >= 105 && x <= 675 && y >= 220 && y < 736) {
            a->cursor = (int)((y - 220) / 86);
            command(a, SDLK_RETURN);
        } else if (a->op == 1 && x < 580 && y > 150 && y < 210)
            command(a, x < 330 ? SDLK_LEFT : SDLK_RIGHT);
        else if (a->op == 5 && x > 345 && x < 1250 && y >= 322 && y < 637)
            command(a, SDLK_1 + (int)((y - 322) / 105));
        else if (a->op == 3) {
            if (y > 743 && y < 810)
                command(a, x > 800 ? SDLK_RETURN : a->p.freight ? SDLK_BACKSPACE : SDLK_ESCAPE);
            else if (x > 805 && x < 1413 && y > 345 && y < 438 && !a->p.freight) {
                a->column = SDL_max(0, (int)((x - 825) * (2 + grade(a) + 2 * a->p.carrier) / 588));
            } else if (x < 755 && y > 210 && y < 680 && !a->p.freight) {
                int id = x < 425 ? 0 : y < 460 ? 1 : 2;
                if (id != a->p.port)
                    a->cursor = (id + 2 - a->p.port) % 3;
            }
        } else if (a->op == 2 && x > 815 && y > 150 && y < 710)
            command(a, y > 555 ? SDLK_RETURN : x < 1160 ? SDLK_LEFT : SDLK_RIGHT);
        else if (a->op == 2 && x > 107 && x < 782 && y >= 227 && y < 699) {
            int n = a->fleet.first + (int)((y - 227) / 59);
            if (n < a->p.count + (a->p.count < 120)) {
                a->cursor = n;
                a->column = n == a->p.count ? 0 : x < 510 ? 0 : x < 656 ? 1 : 2;
                a->option = 0;
                if (a->column == 2)
                    command(a, SDLK_SPACE);
            }
        }
        return;
    }
    if ((a->page == HOME || a->page == REPORT) && press && x >= 580 && x < 1000 && y >= 690 && y < 790) {
        command(a, SDLK_j);
        return;
    }
    if (a->page == HOME && press && x >= 1024 && x < 1501 && y >= 633 && y < 680) {
        command(a, x < 1250 ? SDLK_n : SDLK_d);
        return;
    }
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
                0,
                k[SDL_SCANCODE_PAGEUP] - k[SDL_SCANCODE_PAGEDOWN],
                k[SDL_SCANCODE_Q] - k[SDL_SCANCODE_E]};
    return in;
}
static void pilot(App *a) {
    Game *g = &a->g;
    Input in = {.fire = g->heat < 91 && g->target >= 0 && g->units[g->target].kind <= 1,
                .action = !g->assist ? 2 : 0};
    simulate(a, in, 1.f / 60);
}
// Orbit a copy. Both simulation and targeting keep the pilot's coordinate frame.
static bool orbit_frame(const App *live, const char *path) {
    App camera = *live;
    Game *g = &camera.g;
    float t = g->time - camera.camera_start;
    float distance = 36 + 10 * sinf(t * .71f);
    float arc = 1.31f * cosf(t * .48f);
    g->bank = 0;
    g->yaw -= arc;
    g->pitch = -.26f + .17f * sinf(t * .52f);
    g->pos.x -= distance * sinf(g->yaw) * cosf(g->pitch);
    g->pos.y -= distance * sinf(g->pitch);
    g->pos.z -= distance * cosf(g->yaw) * cosf(g->pitch);
    market_field(&camera);
    playfield(&camera);
    float x, y, z;
    if (!project(g, live->g.pos, &x, &y, &z))
        return false;
    ship(x, y, 14500 / z, arc, live->g.pitch - g->pitch, g->roll + live->g.bank,
         g->model >= 3 ? g->model + 2 : g->model, .8f, g->time);
    box(0, 0, 1600, 82, 0x000000ff);
    box(0, 818, 1600, 82, 0x000000ff);
    return used < MAX_VERTS - 6 && gpu_frame(batch, used,
                                             (Sky){camera.time, g->yaw, g->pitch, 1 + camera.mission,
                                                   camera.p.quality, camera.p.glow * .25f, 0},
                                             path);
}
static bool frame(App *a, const char *path) {
    used = 0;
    english = a->p.language;
    draw_glow(a->p.glow * .25f);
    gpu_settings(a->p.vsync, a->p.aa);
    bool live = a->page == FLIGHT && !a->op;
    if (live && a->cinematic)
        return orbit_frame(a, path);
    if (a->op)
        operation_screen(a);
    else if (a->page == OPTIONS)
        options_draw(a);
    else if (a->page == GUIDE)
        guide_draw(a);
    else if (live) {
        market_field(a);
        playfield(a);
        instruments(a);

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
    float yaw = a->g.yaw, pitch = a->g.pitch;
    if (live && a->p.motion) {
        float strength = (a->g.hurt * 4.f + a->g.shot * .38f) * a->p.motion * .1f;
        float dx = cosf(a->time * 93) * strength, dy = sinf(a->time * 78) * strength;
        yaw -= dx / 730;
        pitch += dy / 730;
        for (int i = 0; i < used; i++) {
            batch[i].x += dx;
            batch[i].y += dy;
        }
    }
    return gpu_frame(
        batch, used,
        (Sky){a->time, yaw, pitch, live ? 1 + a->mission : 0, a->p.quality, a->p.glow * .25f, a->g.bank},
        path);
}
// Exercise the same C inputs, settlement code and Rust AI used in live sorties.
// Each scenario owns disposable coordinates, money and progression.
static int drive_test(void) {
    App run = {.preview = true};
    load_profile(&run);
    start_sortie(&run, 0);
    command(&run, SDLK_h);
    if (run.spool <= 0 || run.g.hyper > 0)
        return 1;
    command(&run, SDLK_h);
    if (run.spool > 0)
        return 1;
    command(&run, SDLK_h);
    run.g.energy = 20;
    simulate(&run, (Input){0}, 1.f / 60);
    if (run.spool > 0 || run.g.hyper > 0)
        return 1;
    run.g.energy = 100;
    command(&run, SDLK_h);
    for (int i = 0; i < 44; i++)
        simulate(&run, (Input){0}, 1.f / 60);
    return run.g.hyper <= 0 || run.spool > 0;
}
static int campaign_test(void) {
    for (int mode = 1; mode <= 3; mode++) {
        int count = mode == 3 ? 3 : 1;
        for (int id = 0; id < count; id++) {
            App run = {.preview = true};
            load_profile(&run);
            run.p.model = 2;
            run.p.owned = 7;
            run.p.level = 0;
            command(&run, SDLK_RETURN);
            for (int n = 0; n < mode; n++)
                command(&run, SDLK_RIGHT);
            for (int n = 0; n < id; n++)
                command(&run, SDLK_DOWN);
            command(&run, SDLK_RETURN);
            int choices = 0;
            for (int i = 0; i < 12000 && run.page == FLIGHT; i++) {
                if (run.op == 5) {
                    choices++;
                    command(&run, SDLK_2);
                }
                pilot(&run);
                if (mode == 1 && run.wave >= 4)
                    break;
            }
            printf("Mode %d sector %d wave %d status %d choices %d earned %d CR\n", mode, id, run.wave,
                   run.g.status, choices, run.p.credits);
            if (!run.p.credits)
                return 1;
            if (mode == 1) {
                if (run.wave < 4 || run.career.wave_paid != 3)
                    return 1;
            } else if (run.g.status != 1 || run.page != REPORT)
                return 1;
            if (mode == 2 && (choices != 2 || run.p.missions != 3 || run.p.trophies[0] != 7))
                return 1;
        }
    }
    App run = {.preview = true};
    load_profile(&run);
    run.p.credits = 1000;
    command(&run, SDLK_m);
    command(&run, SDLK_RETURN);
    if (run.p.freight != 1 || run.op || run.p.credits >= 1000)
        return 1;
    command(&run, SDLK_RETURN);
    command(&run, SDLK_RETURN);
    command(&run, SDLK_p);
    for (int i = 0; i < 1800 && !run.p.trips && run.page == FLIGHT; i++)
        simulate(&run, (Input){0}, 1.f / 60);
    printf("Freight delivery: %d trips / %d CR\n", run.p.trips, run.p.credits);
    return run.p.trips != 1 || run.p.port != 1 || run.p.credits <= 1000;
}

static bool gallery(App *a) {
    const char *screens[] = {"", "guild.ppm", "fleet.ppm", "market.ppm", "gear.ppm"};
    command(a, SDLK_RETURN);
    a->time += 1;
    for (int i = 1; i <= 4; i++) {
        open_ops(a, i);
        if (!frame(a, screens[i]))
            return false;
        command(a, SDLK_ESCAPE);
    }
    command(a, SDLK_F2);
    a->time++;
    if (!frame(a, "settings.ppm"))
        return false;
    command(a, SDLK_ESCAPE);
    command(a, SDLK_F3);
    a->time++;
    if (!frame(a, "english.ppm"))
        return false;
    command(a, SDLK_F3);
    App sample = *a;
    sample.p.credits = 8000;
    sample.p.rep = 350;
    sample.p.claims = 3;
    command(&sample, SDLK_j);
    if (sample.op != 9 || !frame(&sample, "journal.ppm"))
        return false;
    command(&sample, SDLK_ESCAPE);
    command(&sample, SDLK_d);
    for (int i = 0; i < 6; i++) {
        command(&sample, SDLK_RETURN);
        command(&sample, SDLK_DOWN);
    }
    sample.cursor = 1;
    sample.notice_until = 0;
    if (sample.p.staff != 7 || sample.p.estate != 3 || !frame(&sample, "homestead.ppm"))
        return false;
    command(&sample, SDLK_ESCAPE);
    command(&sample, SDLK_n);
    if (sample.op != 7 || !frame(&sample, "chart.ppm"))
        return false;
    command(&sample, SDLK_RETURN);
    passage_tick(&sample, sample.travel * .48f);
    if (sample.op != 8 || !frame(&sample, "lane.ppm"))
        return false;
    command(&sample, SDLK_ESCAPE);
    command(&sample, SDLK_RIGHT);
    sample.cursor = 2;
    command(&sample, SDLK_RETURN);
    passage_tick(&sample, sample.travel * .45f);
    if (sample.op != 8 || !frame(&sample, "gateway.ppm"))
        return false;
    command(&sample, SDLK_RETURN);
    command(&sample, SDLK_g);
    simulate(&sample, (Input){0}, 1.f / 60);
    sample.time += 1;
    sample.notice_until = 0;
    if (sample.interdict.left <= 0 || !frame(&sample, "ambush.ppm"))
        return false;
    a->mode = 2;
    a->wave = 1;
    start_sortie(a, 0);
    for (int i = 0; i < 150; i++)
        pilot(a);
    a->time += 2.5f;
    if (!frame(a, "hunt.ppm"))
        return false;
    a->mode = 1;
    a->p.count = 120;
    for (int i = 0; i < 120; i++)
        a->p.wing[i] =
            (Wing){.active = 1, .model = i % 5, .chip = i % 5, .part = i % 4, .chips = 31, .parts = 15};
    start_sortie(a, 1);
    a->p.view = 0;
    for (int i = 0; i < 60; i++)
        pilot(a);
    a->time += 1;
    if (a->deployed != 120 || !frame(a, "armada.ppm"))
        return false;
    command(a, SDLK_F9);
    Game snapshot = a->g;
    return a->cinematic && frame(a, "orbit.ppm") && !memcmp(&snapshot, &a->g, sizeof snapshot);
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
    return a->page != REPORT || !a->reward || !frame(a, "report.ppm") || !gallery(a);
}
static int test(App *a) {
#define CHECK(name)                                                                                          \
    if (name##_test()) {                                                                                     \
        fprintf(stderr, #name " failed\n");                                                                  \
        return 1;                                                                                            \
    }
    CHECK(journal)
    CHECK(navigation)
    CHECK(passage)
    CHECK(ftl)
    CHECK(homestead)
    CHECK(bounty)
    CHECK(interdict)
    CHECK(import)
    CHECK(career)
    CHECK(fleet)
    CHECK(arsenal)
    CHECK(market)
    CHECK(battle)
    CHECK(drive)
    CHECK(campaign)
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
    command(&restored, SDLK_c);
    if (!restored.g.inertia)
        return 1;
    restored.p.chapter = 4;
    restored.p.route = 1;
    restored.p.estate = 3;
    restored.p.claims = 10;
    restored.p.staff = 7;
    restored.p.language = 1;
    restored.p.glow = 2;
    restored.p.motion = 0;
    save_profile(&restored);
    App verify = {.preview = true, .dir = a->dir};
    load_profile(&verify);
    if (verify.p.chapter != 4 || verify.p.route != 1 || verify.p.estate != 3 || verify.p.staff != 7 ||
        verify.p.claims != 10)
        return 1;
    start_sortie(&verify, 0);
    command(&verify, SDLK_h);
    if (verify.g.armor != 20 || verify.spool != .4f)
        return 1;
    if (verify.p.language != 1 || verify.p.glow != 2 || verify.p.motion != 0 || verify.save_error)
        return 1;
    char filename[256];
    snprintf(filename, sizeof filename, "%spilot.dat", a->dir);
    // SF3 ended at language. Recreate its envelope and verify that the
    // original pilot survives the upgrade with new fields initialized.
    if (!legacy_profile_test(&verify, filename))
        return 1;
    FILE *old = profile_file(filename, 1);
    if (!old)
        return 1;
    fputs("SF1 956 7 2 6 8 0 1 5 2 1\n", old);
    fclose(old);
    load_profile(&verify);
    if (verify.p.credits != 956 || verify.p.model != 2 || verify.p.count != 2 || verify.p.level != 1)
        return 1;
    puts("STARFALL_NATIVE_PASS");
    return 0;
}
static int cmp_ms(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}
static int benchmark(App *a, SDL_Window *window, bool armada, int count) {
    int w, h;
    SDL_Vulkan_GetDrawableSize(window, &w, &h);
    if (w != 2560 || h != 1440) {
        SDL_Log("WQHD required, drawable is %dx%d", w, h);
        return 1;
    }
    a->p.count = armada ? 120 : 2;
    for (int i = 0; i < a->p.count; i++)
        a->p.wing[i] =
            (Wing){.active = 1, .model = i % 5, .chip = i % 5, .part = i % 4, .chips = 31, .parts = 15};
    a->mode = 1;
    a->wave = 3;
    start_sortie(a, 1);
    double ms[1200], total = 0;
    int warm = SDL_min(60, count);
    const double scale = 1000. / SDL_GetPerformanceFrequency();
    for (int i = -warm; i < count; i++) {
        Uint64 begin = SDL_GetPerformanceCounter();
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE))
                return 2;
        a->time += 1.f / 120;
        if (a->page != FLIGHT)
            return 1;
        simulate(a, (Input){.fire = 1, .action = !a->g.assist ? 2 : 0}, 1.f / 120);
        audio_update(&a->g, .5f);
        if (!frame(a, NULL))
            return 1;
        if (i >= 0) {
            ms[i] = (SDL_GetPerformanceCounter() - begin) * scale;
            total += ms[i];
        }
    }
    qsort(ms, count, sizeof(double), cmp_ms);
    SDL_Log("WQHD 2560x1440 | pilots %d | frames %d | avg %.1f FPS | p99 %.2f ms", a->deployed, count,
            1000. * count / total, ms[(count * 99 - 1) / 100]);
    return 0;
}

static int trailer(App *a) {
    a->p.count = 12;
    for (int i = 0; i < a->p.count; i++)
        a->p.wing[i] =
            (Wing){.active = 1, .model = i % 5, .chip = i % 5, .part = i % 4, .chips = 31, .parts = 15};
    for (int scene = 0; scene < 3; scene++) {
        a->p.model = (int[]){0, 3, 4}[scene];
        start_sortie(a, scene);
        command(a, SDLK_F9);
        Uint64 start = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency();
        for (int i = 0; i < 360 && a->page == FLIGHT; i++) {
            SDL_Event e;
            while (SDL_PollEvent(&e))
                if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE))
                    return 0;
            pilot(a);
            a->time += 1.f / 60;
            audio_update(&a->g, .55f);
            if (!frame(a, NULL))
                return 1;
            double remaining = 1000. * ((i + 1) / 60. - (double)(SDL_GetPerformanceCounter() - start) / freq);
            if (remaining >= 1)
                SDL_Delay((Uint32)remaining);
        }
    }
    return 0;
}
int main(int argc, char **argv) {
    App a = {0};
    SDL_SetMainReady();
    if (argc == 3 && !strcmp(argv[1], "--import-godot")) {
#ifdef _WIN32
        // Narrow argv follows the Windows code page. SDL paths are UTF-8.
        int n = 0;
        LPWSTR *args = CommandLineToArgvW(GetCommandLineW(), &n);
        char name[4096];
        bool ok =
            args && n == 3 && WideCharToMultiByte(CP_UTF8, 0, args[2], -1, name, sizeof name, NULL, NULL);
        if (args)
            LocalFree(args);
        return ok ? import_profile(name) : 1;
#else
        return import_profile(argv[2]);
#endif
    }
    bool bench =
        (argc == 2 || argc == 3) && (!strcmp(argv[1], "--bench") || !strcmp(argv[1], "--fleet-bench"));
    int count = 1200;
    if (bench && argc == 3) {
        char *tail = NULL;
        long n = strtol(argv[2], &tail, 10);
        if (*tail || n < 1 || n > 1200)
            return 2;
        count = (int)n;
    }
    bool reel = argc == 2 && !strcmp(argv[1], "--trailer");
    a.preview = reel || bench || (argc == 2 && (!strcmp(argv[1], "--capture") || !strcmp(argv[1], "--test")));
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

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        SDL_Log("%s", SDL_GetError());
        return 1;
    }
    if (!a.preview)
        load_profile(&a);
    SDL_Window *w = SDL_CreateWindow("STARFALL   /   ARMADA", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                     bench ? 2560 : 1280, bench ? 1440 : 720,
                                     SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    gpu_settings(a.p.vsync, a.p.aa);
    const uint8_t *pixels = font_init();
    int result = 1;
    if (!w || !pixels || !gpu_init(w, pixels)) {
        SDL_Log("Startup failed. Run in native/ with Vulkan and Pilot.otf available. %s", SDL_GetError());
        goto done;
    }
    audio_init();
    if (a.preview) {
        result = reel    ? trailer(&a)
                 : bench ? benchmark(&a, w, !strcmp(argv[1], "--fleet-bench"), count)
                         : capture(&a);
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
            case SDL_MOUSEWHEEL:
                if (a.page != FLIGHT || a.op)
                    command(&a, e.wheel.y > 0 ? SDLK_UP : SDLK_DOWN);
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
                else if ((a.page != FLIGHT || a.op) && e.button.button == SDL_BUTTON_LEFT)
                    tap(&a, (e.button.x - ox) / scale, (e.button.y - oy) / scale, true);
                break;
            }
            if (before != a.page) {

                mx = my = 0;
            }
        }
        if (a.end)
            break;
        if (SDL_GetWindowFlags(w) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(80);
            continue;
        }
        if (a.op == 8)
            passage_tick(&a, dt);
        else if (a.page == FLIGHT && !a.op)
            simulate(&a, sample(&a, mx, my, dt), dt);
        bool lock = a.page == FLIGHT && !a.op;
        if (lock != (bool)SDL_GetRelativeMouseMode())
            SDL_SetRelativeMouseMode(lock ? SDL_TRUE : SDL_FALSE);
        audio_mix(a.p.music * .1f, a.p.effects * .1f);
        audio_update(a.page == FLIGHT ? &a.g : NULL, a.p.volume * .1f);
        if (!frame(&a, NULL)) {
            result = 1;
            break;
        }
        int hz = (int[]){60, 120, 240, 0, 30, 90, 100, 144, 165}[a.p.limit];
        double ms = (hz ? 1000. / hz : 0) - 1000. * (SDL_GetPerformanceCounter() - begin) / freq;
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
