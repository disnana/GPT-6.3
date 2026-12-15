#include "interior.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define L(j,e) (english ? (e) : (j))
#define ICE 0xe7f7ffffu
#define SUN 0xffc668ffu
#define DIM 0x91aac4ffu
#define GRID 0x27435bffu
enum { READY, RUN, EARLY, BOOST, FINISHED };
enum { GATES = 15 };

// Fixed layouts make course records comparable. A dot on the horizon
// previews the next lane before the current hoop reaches the ship.
static int lane_at(int port, int gate) {
    static const char course[3][GATES + 1] = {
        "012101210201021", "210120212010201", "021020120212020"
    };
    return course[port][gate] - '1';
}
static float interval(int port, int gate) {
    return 1.55f - .16f * port - .036f * gate;
}
static bool aligned(const PortRace *r, int port) {
    return fabsf(r->pos - lane_at(port, r->gate)) < .32f;
}
void port_race_open(App *a) {
    a->race = (PortRace){.best = a->p.race_best[port_id(a)]};
}
void port_race_key(App *a, SDL_Keycode key) {
    PortRace *r = &a->race;
    const int port = port_id(a);
    if (r->state == READY || r->state == FINISHED) {
        if (key == SDLK_SPACE || key == SDLK_RETURN) {
            port_race_open(a);
            r->state = RUN;
            audio_event(SOUND_LAUNCH);
        }
        return;
    }
    if (key == SDLK_LEFT || key == SDLK_a)
        r->lane = SDL_max(-1, r->lane - 1);
    else if (key == SDLK_RIGHT || key == SDLK_d)
        r->lane = SDL_min(1, r->lane + 1);
    else if (key == SDLK_SPACE && r->state == RUN) {
        bool good = interval(port, r->gate) - r->time <= .24f && aligned(r, port);
        r->state = good ? BOOST : EARLY;
        audio_event(good ? SOUND_RELEASE : SOUND_ROCKER);
    }
}
void port_race_tick(App *a, float dt) {
    PortRace *r = &a->race;
    const int port = port_id(a);
    while (dt > 0 && r->state >= RUN && r->state <= BOOST) {
        float span = interval(port, r->gate);
        float step = fminf(dt, span - r->time);
        float delta = SDL_clamp(r->lane - r->pos, -6 * step, 6 * step);
        r->pos += delta;
        dt -= step;
        r->time += step;
        if (r->time < span)
            break;
        if (aligned(r, port)) {
            ++r->hits;
            ++r->combo;
            r->score += 100 + 10 * r->combo + (r->state == BOOST ? 100 : 0);
            audio_event(SOUND_COUNTER);
        } else {
            r->combo = 0;
            audio_event(SOUND_RETRACT);
        }
        r->time = 0;
        r->state = RUN;
        if (++r->gate == GATES) {
            r->state = FINISHED;
            int award = r->hits >= 10 ? r->score * (3 + port) / 40 : 0;
            r->payout = SDL_min(award, 9999999 - a->p.credits);
            a->p.credits += r->payout;
            if (r->score > r->best)
                a->p.race_best[port] = r->score;
            if (r->score > r->best || r->payout)
                port_save(a);
            audio_event(r->hits >= 10 ? 3 : SOUND_PANEL);
        }
    }
}

static void middle(float x, float y, int size, Color ink, const char *s) {
    text(x - measure(size, s) / 2, y, size, ink, s);
}
static void circuit(const App *a, int p, Color accent) {
    const PortRace *r = &a->race;
    float remaining = interval(p, r->gate) - r->time;
    float t = r->time / interval(p, r->gate);
    bool ready = remaining <= .24f && aligned(r, p);
    box(215, 213, 835, 463, 0x040d1eff);
    for (int i = 1; i <= 102; i++)
        disk(220 + i * 137 % 824, 224 + i * 277 % 196, i % 4 ? 1 : 1.8f, DIM);
    disk(631, 388, 136, 0x152743ff);
    ring(631, 388, 136, 3, accent);
    box(215, 370, 835, 306, 0x071625ff);
    for (int i = -3; i <= 3; i += 2)
        line(631 + i * 13, 370, 631 + i * 131, 674, 3, abs(i) == 3 ? accent : GRID);
    for (int j = 0; j < 9; j++) {
        float k = (j + t) / 9;
        float y = 370 + 304 * k * k, w = 39 + 354 * k * k;
        line(631 - w, y, 631 + w, y, 2, GRID);
    }
    for (int j = 2; j >= 0; j--) {
        if (r->gate + j >= GATES)
            continue;
        float depth = 1 / (1 + 2 * (1 - t + j));
        float x = 631 + 210 * depth * lane_at(p, r->gate + j);
        float y = 308 + 276 * depth, radius = 79 * depth;
        Color c = j ? DIM : ready || r->state == BOOST ? SUN : accent;
        ring(x, y, radius, 6 * depth, c);
        ring(x, y, radius + 6 * depth, 2, c);
        if (!j) {
            tri(x, y - radius - 13, x - 9, y - radius - 27, x + 9, y - radius - 27, c);
            middle(x, y - radius - 57, 18, c, L("通過点", "GATE"));
        }
    }
    float x = 631 + r->pos * 210;
    float bank = (r->lane - r->pos) * .32f;
    float jet = r->state == BOOST ? 76 : 39;
    for (int s = -1; s <= 1; s += 2) {
        float y = 592 + s * bank * 24;
        tri(x + s * 16, y + jet, x + s * 8, y, x + s * 24, y, accent);
        tri(x, 552, x + s * 59, 592 + s * bank * 59, x, 584, ICE);
        tri(x + s * 12, 551, x + s * 27, y, x + s * 5, y, DIM);
        line(x + s * 8, y, x + s * 24, y, 5, SUN);
    }
    tri(x, 532, x - 12, 588, x + 12, 588, accent);
    tri(x, 546, x - 7, 573, x + 7, 573, GRID);
    box(1090, 525, 260, 13, GRID);
    float window = .24f / interval(p, r->gate);
    box(1350 - 260 * window, 525, 260 * window, 13, SUN);
    box(1088 + 260 * t, 519, 4, 25, ICE);
    const char *label = r->state == BOOST ? L("加速成功", "BOOST")
                      : r->state == EARLY ? L("加速失敗", "BOOST MISSED")
                      : ready ? L("SPACE   今！", "SPACE   NOW") : L("加速待機", "STANDBY");
    middle(1220, 565, 25, ready || r->state == BOOST ? SUN : ICE, label);
}

void port_race_draw(const App *a) {
    int p = port_id(a);
    const PortRace *r = &a->race;
    Color accent = (Color[]){0x6cedffff, 0xffb363ff, 0xcc9effff}[p];
    const char *track[] = {L("メリディアン", "Meridian"), L("リング", "Ring"), L("アンブラ", "Umbra")};
    char buf[160];
    box(0, 0, 1600, 900, 0x020918bc);
    box(185, 112, 1230, 678, 0x081829ff);
    box(185, 112, 365, 4, accent);
    snprintf(buf, sizeof buf, L("軌道レース    /    %s    Lv.%d", "Orbital sprint    /    %s    Lv.%d"), track[p], p + 1);
    text(215, 146, 32, ICE, buf);
    snprintf(buf, sizeof buf, L("自己最高   %04d", "PERSONAL BEST   %04d"), a->p.race_best[p]);
    text(1370 - measure(24, buf), 155, 24, SUN, buf);
    box(1065, 213, 310, 463, 0x10273bff);
    snprintf(buf, sizeof buf, L("通過    %02d / 15", "CLEARED    %02d / 15"), r->hits);
    text(1090, 247, 24, accent, buf);
    for (int i = 0; i < GATES; ++i)
        box(1090 + 17.5f * i, 297, 13, 7, i < r->gate ? accent : i == r->gate ? SUN : GRID);
    snprintf(buf, sizeof buf, "%04d", r->score);
    middle(1220, 330, 54, ICE, buf);
    snprintf(buf, sizeof buf, "%02d   COMBO", r->combo);
    middle(1220, 407, 24, accent, buf);
    if (r->state == FINISHED) {
        box(215, 213, 835, 463, 0x10273bff);
        middle(631, 306, 39, accent, r->score > r->best ? L("自己記録更新", "NEW RECORD") : L("完走", "FINISH"));
        snprintf(buf, sizeof buf, "+ %d CR", r->payout);
        middle(631, 396, 46, SUN, buf);
        middle(631, 525, 23, ICE, L("SPACE   再挑戦", "SPACE   Race again"));
    } else {
        circuit(a, p, accent);
        if (r->state == READY) {
            box(405, 250, 452, 69, 0x07131df0);
            middle(631, 268, 26, ICE, L("SPACE   スタート", "SPACE   Start race"));
        }
    }
    middle(1220, 625, 18, DIM, L("10 個の輪を通過で賞金", "Clear 10 for a prize"));
    text(215, 706, 21, ICE, L("A / D   左右に移動し、光る輪を通過。黄色の瞬間に SPACE で加速ボーナス（各輪 1 回）",
        "A / D   Steer through the bright hoop. Press SPACE on gold for a boost bonus (one try per hoop)."));
    text(215, 750, 17, DIM, L("ESC   港に戻る", "ESC   Back to port"));
}

int port_race_test(void) {
    App a = {.preview = true, .page = HOME};
    for (int p = 0; p < 3; ++p) {
        a.p.port = p;
        port_race_open(&a);
        port_race_key(&a, SDLK_SPACE);
        for (int i = 0; i < GATES; ++i) {
            int d = lane_at(p, i) - a.race.lane;
            for (int j = 0; j < abs(d); ++j)
                port_race_key(&a, d > 0 ? SDLK_d : SDLK_a);
            port_race_tick(&a, interval(p, i) - .1f);
            port_race_key(&a, SDLK_SPACE);
            port_race_tick(&a, .1001f);
        }
        if (a.race.state != FINISHED || a.p.race_best[p] != 4200 || !a.race.payout)
            return 1;
        int credits = a.p.credits;
        port_race_tick(&a, 30);
        port_race_key(&a, SDLK_SPACE);
        port_race_tick(&a, 30);
        if (a.race.payout || a.p.credits != credits || a.p.race_best[p] != 4200)
            return 1;
    }
    return 0;
}
