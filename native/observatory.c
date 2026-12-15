#include "ops.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define L(ja, en) (english ? (en) : (ja))
#define AQUA 0x79f2faffu
#define GOLD 0xffc66fffu
#define WHITE 0xeaf6ffffu
#define MUTED 0x9ab7ceffu
#define GRID 0x27465affu
#define TAU 6.283185307f
enum { FEE = 65, BANDS = 9, SAMPLES = 3 };

static int chart_port(const App *a) {
    return a->page == FLIGHT && (unsigned)a->mission < 3 ? a->mission : a->p.port;
}
// Each port hears a different sequence. Keep the three harmonics distinct.
static int target(const App *a) {
    static const int notes[][SAMPLES] = {{6, 2, 7}, {1, 5, 0}, {7, 3, 8}};
    return notes[chart_port(a)][a->observatory.stage];
}
static float phase(const Observatory *o) { return cosf(o->elapsed * (1.33f + .23f * o->stage)); }
static float window_size(const Observatory *o) { return .34f - .04f * o->stage; }
static bool aligned(const App *a) {
    const Observatory *o = &a->observatory;
    return o->band == target(a) && fabsf(phase(o)) <= window_size(o);
}
void observatory_open(App *a) {
    a->observatory = (Observatory){.active = true, .claimed = a->observatory.claimed, .band = 4};
    audio_event(SOUND_DEPLOY);
}
void observatory_tick(App *a, float dt) {
    Observatory *o = &a->observatory;
    if (!o->active)
        return;
    o->elapsed += dt;
    o->flash = copysignf(fmaxf(0, fabsf(o->flash) - dt), o->flash);
}
void observatory_key(App *a, SDL_Keycode key) {
    Observatory *o = &a->observatory;
    if (!o->active)
        return;
    if (key == SDLK_ESCAPE) {
        o->active = false;
        audio_event(SOUND_RETRACT);
        return;
    }
    if (o->complete) {
        if (key == SDLK_r)
            observatory_open(a);
        return;
    }
    int d = (key == SDLK_RIGHT || key == SDLK_d) - (key == SDLK_LEFT || key == SDLK_a);
    if (d) {
        o->band = (o->band + BANDS + d) % BANDS;
        o->flash = 0;
        audio_event(o->band == target(a) ? SOUND_PANEL : SOUND_ROCKER);
        return;
    }
    if (key != SDLK_SPACE && key != SDLK_e && key != SDLK_RETURN && key != SDLK_KP_ENTER)
        return;
    if (o->flash < -.42f && !aligned(a))
        return;
    if (!aligned(a)) {
        o->flash = -.72f;
        audio_event(SOUND_COUNTER);
        return;
    }
    o->flash = .55f;
    o->elapsed = 0;
    if (++o->stage < SAMPLES) {
        audio_event(1);
        return;
    }
    o->complete = true;
    unsigned bit = 1u << chart_port(a);
    if (!(o->claimed & bit)) {
        o->claimed |= bit;
        o->payout = SDL_min(FEE, 9999999 - a->p.credits);
        a->p.credits += o->payout;
        save_profile(a);
    }
    audio_event(o->payout > 0 ? 3 : 1);
}
void observatory_tap(App *a, float x, float y) {
    Observatory *o = &a->observatory;
    if (!o->active)
        return;
    if (o->complete && x >= 520 && x <= 1080 && y >= 678 && y <= 750) {
        if (x < 800)
            observatory_key(a, SDLK_r);
        else {
            observatory_key(a, SDLK_ESCAPE);
            open_ops(a, 0);
        }
    } else if (!o->complete && x >= 603 && x < 603 + 84 * BANDS && y >= 339 && y <= 477) {
        o->band = (int)((x - 603) / 84);
        o->flash = 0;
        audio_event(o->band == target(a) ? SOUND_PANEL : SOUND_ROCKER);
    } else if (x >= 606 && x <= 1356 && y >= 500 && y <= 645)
        observatory_key(a, SDLK_SPACE);
}

static void label(float x, float y, int size, Color c, const char *s) {
    text(x - measure(size, s) * .5f, y, size, c, s);
}
static void sky_map(const App *a) {
    const Observatory *o = &a->observatory;
    float t = o->elapsed;
    // Charted pulsar with spiral traces, a tilted dust disk and twin jets.
    box(242, 256, 322, 374, 0x080f20ff);
    for (int j = 0; j < 83; j++) {
        int x = 252 + (j * 317) % 302, y = 265 + (j * 137 + j * j * 7) % 345;
        disk(x, y, j % 9 ? .9f : 1.6f, j % 3 ? 0x6385a6ff : WHITE);
    }
    for (int i = 1; i <= 3; i++)
        ring(403, 430, 46 * i, 1, GRID);
    line(260, 430, 546, 430, 1, GRID);
    line(403, 279, 403, 575, 1, GRID);
    for (int s = -1; s <= 1; s += 2) {
        tri(393, 433, 413, 427, 403 + s * 49, 430 + s * 137, 0x8feaff82);
        for (int j = 0; j < 93; j++) {
            float q = j * .081f + t * .48f, r = 12 + j * 1.3f;
            float x = r * cosf(q), y = r * sinf(q) * .41f;
            disk(403 + s * (x - .32f * y), 430 + s * (y + .32f * x), 2.7f - j * .016f, j % 3 ? AQUA : GOLD);
        }
    }
    glow(403, 430, 80 + 13 * cosf(t * 4), 0x499dffff);
    disk(403, 430, 14, WHITE);
    ring(403, 430, 21, 2, AQUA);
    const char *sources[] = {"LYRA   /   071", "VELA   /   026", "ARA   /   139"};
    label(403, 585, 19, MUTED, sources[chart_port(a)]);
}
void observatory_draw(const App *a) {
    const Observatory *o = &a->observatory;
    if (!o->active)
        return;
    char s[160];
    box(0, 0, 1600, 900, 0x020714bc);
    box(199, 115, 1202, 670, GRID);
    box(201, 117, 1198, 666, 0x091826ff);
    box(201, 115, 181, 4, AQUA);
    text(242, 155, 33, WHITE, L("星の鼓動   /   電波観測室", "Stellar pulse   /   Radio observatory"));
    bool practice = (o->claimed & (1u << chart_port(a))) != 0;
    if (o->complete)
        snprintf(s, sizeof s, "%d CR", a->p.credits);
    else if (practice)
        snprintf(s, sizeof s, "%s", L("練習   /   報酬受取済", "Practice   /   Already paid"));
    else
        snprintf(s, sizeof s, L("観測報酬    +%d CR", "Survey reward    +%d CR"), FEE);
    text(1356 - measure(22, s), 164, 22, GOLD, s);
    box(242, 220, 1116, 1, GRID);
    sky_map(a);
    for (int i = 0; i < SAMPLES; i++)
        box(606 + i * 254, 256, 244, 6, i < o->stage ? AQUA : i == o->stage ? GOLD : GRID);
    if (o->complete) {
        label(981, 348, 35, AQUA, L("観測記録を送信しました", "Observation logged"));
        if (o->payout > 0)
            snprintf(s, sizeof s, "+%d CR", o->payout);
        else
            snprintf(s, sizeof s, "%s", L("追加報酬なし", "No additional payout"));
        label(981, 424, 28, GOLD, s);
        label(981, 527, 19, MUTED, L("各港の報酬は出撃ごとに一度です", "One reward per port per sortie"));
        label(800, 697, 24, WHITE,
              L("R    練習する         ESC    観測を終える", "R    Practice         ESC    Leave"));
        return;
    }
    int goal = target(a);
    bool tuned = o->band == goal, ready = aligned(a);
    snprintf(s, sizeof s, L("第 %d 波   /   目標  %d MHz", "Pulse %d   /   Target  %d MHz"), o->stage + 1,
             108 + goal * 2);
    text(606, 288, 21, GOLD, s);
    snprintf(s, sizeof s, L("受信  %d MHz", "Tuned  %d MHz"), 108 + o->band * 2);
    text(1356 - measure(21, s), 288, 21, AQUA, s);
    for (int i = 0; i < BANDS; i++) {
        float x = 645 + i * 84;
        bool selected = i == o->band;
        box(x - 39, 339, 78, 135, selected ? 0x164354ff : 0x0d2335ff);
        for (int j = -4; j <= 4; j++) {
            float h = 10 + 8 * sinf(i * 14.1f + j * 7.3f + o->elapsed * 4);
            if (i == goal)
                h += 76 - 16 * abs(j);
            box(x + 8 * j - 2, 435 - h, 4, h, i == goal ? GOLD : selected ? AQUA : 0x416078ff);
        }
        snprintf(s, sizeof s, "%d", 108 + i * 2);
        label(x, 444, 16, selected ? WHITE : MUTED, s);
        if (selected)
            box(x - 39, 473, 78, 4, AQUA);
    }
    float p = 981 + 355 * phase(o), w = 355 * window_size(o);
    box(606, 521, 750, 48, 0x102a3dff);
    box(981 - w, 521, w * 2, 48, ready ? 0x337d7bff : 0x24475aff);
    for (int i = -10; i <= 10; i++)
        box(981 + i * 35.5f, 521, 1, i % 5 ? 8 : 16, MUTED);
    for (int i = -1; i <= 1; i += 2)
        box(980 + i * w, 521, 2, 48, AQUA);
    box(p - 2, 514, 4, 62, WHITE);
    tri(p - 8, 506, p + 8, 506, p, 514, WHITE);
    const char *msg = !tuned  ? L("金色の信号に合わせる", "Tune to the gold signal")
                      : ready ? L("今！   SPACE", "NOW   /   SPACE")
                              : L("中央で記録", "Record inside the center zone");
    Color c = ready ? AQUA : WHITE;
    if (o->flash < 0 && !ready) {
        msg = tuned ? L("タイミングを合わせて再挑戦", "Try again on the next pass")
                    : L("周波数が違います", "Frequency mismatch");
        c = 0xff927aff;
    } else if (o->flash > 0) {
        msg = L("記録成功", "Pulse recorded");
        c = AQUA;
    }
    label(981, 593, 23, c, msg);
    box(242, 666, 1116, 1, GRID);
    label(800, 701, 21, WHITE,
          L("A / D    周波数を合わせる      SPACE    中央で記録      ESC    戻る",
            "A / D    Tune frequency      SPACE    Record in center zone      ESC    Leave"));
}

int observatory_test(void) {
    App a = {.preview = true};
    Observatory *o = &a.observatory;
    observatory_open(&a);
    observatory_key(&a, SDLK_SPACE);
    if (o->stage || o->flash >= 0)
        return 1;
    observatory_key(&a, SDLK_ESCAPE);
    if (o->active)
        return 1;
    observatory_open(&a);
    for (int n = 0; n < 6; n++) {
        a.page = FLIGHT;
        a.mission = n / 2;
        if (n % 2)
            observatory_key(&a, SDLK_r);
        else
            observatory_open(&a);
        for (int k = 0; k < SAMPLES; k++) {
            if (!o->active || o->complete || o->stage != k)
                return 1;
            for (int j = 0; j < BANDS && o->band != target(&a); j++)
                observatory_key(&a, SDLK_RIGHT);
            observatory_key(&a, SDLK_SPACE);
            if (o->stage != k || o->flash >= 0)
                return 1;
            for (int f = 0; f < 180 && !aligned(&a); f++)
                observatory_tick(&a, 1.f / 60);
            observatory_key(&a, SDLK_RETURN);
        }
        if (!o->complete || a.p.credits != FEE * (1 + a.mission))
            return 1;
    }
    return o->claimed != 7;
}
