#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(j, e) (english ? (e) : (j))
#define HONEY 0xffbb69feu
#define MINT 0x6affd5feu
#define LILAC 0xcfacfffeu
#define DARK 0x091522ffu
#define STEEL 0x35495effu
#define WHITE 0xe3f1ffffu

enum { GALLEY = 1, ARCADE, CABIN };
static const float cabinet = 2.07f;
static const float ready = -0.001f;
static const int prices[] = {0, 60, 120};

static int facility(const App *a) {
    const Walk *w = &a->walk;
    if (!w->active || w->station || w->yard || a->residence || a->aboard ||
        a->op || a->crew.open || a->crew.orders || (a->page != FLIGHT && a->page != HOME))
        return 0;
    float s = sinf(w->yaw), c = cosf(w->yaw);
    // Keep E available for the lamp on the upper starboard bunk.
    if (w->z < -5 && s > .5f && quarters_focus(a)) {
        float y = 1.62f + w->bob + (2.19f - w->x) / s * tanf(w->pitch);
        return y >= 1.55f ? CABIN : 0;
    }
    if (c > -.35f)
        return 0;
    float d = (-4.73f - w->z) / c;
    float x = w->x + s * d, y = 1.62f + w->bob + d * tanf(w->pitch);
    if (d < .1f || d > 2.65f || fabsf(fabsf(x) - cabinet) > .57f || y < .82f || y > 2.25f)
        return 0;
    return x < 0 ? GALLEY : ARCADE;
}

static bool rest_alarm(const App *a) {
    return a->page == FLIGHT && !a->walk.docked &&
           (a->g.hurt > 0 || a->interdict.warning > 0 || a->g.status);
}

// Negative timers count up during the activity. Positive timers count down
// independently of the player leaving the room or returning to the helm.
static float advance(float t, float dt) {
    return t > 0 ? fmaxf(0, t - dt) : fminf(0, t + dt);
}
void life_tick(App *a, float dt) {
    if (a->meal < 0) {
        float was = a->meal;
        a->meal = fminf(ready, was + dt);
        if (was < ready && a->meal == ready)
            notify(a, L("調理完了   /   船尾の調理台で食事", "Meal ready   /   Collect at the aft galley"));
    } else
        a->meal = advance(a->meal, dt);
    if (a->rest < 0 && (rest_alarm(a) || facility(a) != CABIN)) {
        a->rest = 0;
        notify(a, L("仮眠中断", "Nap interrupted"));
    } else {
        float was = a->rest;
        a->rest = advance(was, dt);
        if (was < 0 && !a->rest) {
            a->rest = 90;
            notify(a, L("休息完了   /   移動速度 +15%   90秒", "Rested   /   Movement +15% for 90s"));
            audio_event(SOUND_PANEL);
        }
    }
    if (a->pastime < 0 && facility(a) != ARCADE) {
        a->pastime = 0;
        a->leisure = 0;
    } else {
        float was = a->pastime;
        a->pastime = advance(was, dt);
        if (was < 0 && !a->pastime) {
            a->leisure = 0;
            notify(a, L("時間切れ   /   再挑戦できます", "Time up   /   Try again"));
        }
    }
}

static void galley(App *a, SDL_Keycode key) {
    if (a->meal > 0 || a->meal < ready)
        return;
    if (key == SDLK_r) {
        if (a->meal == ready) {
            a->meal = 0;
            return;
        }
        if (!a->meal)
            a->recipe = (a->recipe + 1) % 3;
        return;
    }
    int price = prices[a->recipe];
    if (price && !a->p.staff) {
        notify(a, L("乗員と一緒に食べる料理です", "Hire crew to share this dish"));
        return;
    }
    if (a->p.credits < price) {
        notify(a, L("食材費が足りません", "Insufficient credits for ingredients"));
        return;
    }
    if (!a->meal) {
        a->meal = -3 - 2 * a->recipe;
        return;
    }
    // Charge on collection only, so abandoning a prepared meal is harmless.
    if (price) {
        a->p.credits -= price;
        for (int i = 0; i < 3; ++i)
            if (a->p.staff & (1 << i))
                a->p.experience[i] = SDL_min(999, a->p.experience[i] + a->recipe);
        save_profile(a);
    }
    a->meal = 45;
    a->rest = fminf(120, fmaxf(0, a->rest) + 30);
    notify(a, price ? L("乗員と食事   /   全員の経験値が上昇", "Shared meal   /   Crew gained experience")
                    : L("コーヒー   /   移動速度 +15%   30秒", "Coffee   /   Movement +15% for 30s"));
}

static float cursor(const App *a) { return .5f + .49f * sinf(a->pastime * 4); }
static float target(const App *a) { return (float[]){.28f, .75f, .47f}[a->leisure]; }
static void arcade(App *a) {
    if (a->pastime > 0)
        return;
    if (!a->pastime) {
        a->pastime = -12;
        a->leisure = 0;
    } else if (fabsf(cursor(a) - target(a)) > .115f) {
        a->leisure = 0;
    } else if (++a->leisure == 3) {
        a->pastime = 45;
        a->leisure = 0;
        int reward = SDL_min(25, 9999999 - a->p.credits);
        a->p.credits += reward;
        save_profile(a);
        char msg[96];
        snprintf(msg, sizeof msg, L("星合わせ成功   /   +%d CR", "Star match   /   +%d CR"), reward);
        notify(a, msg);
    }
}

bool life_key(App *a, SDL_Keycode key) {
    if (key != SDLK_e && key != SDLK_r)
        return false;
    int id = facility(a);
    if (id == CABIN && key == SDLK_r) {
        if (a->rest < 0)
            a->rest = 0;
        else if (rest_alarm(a))
            notify(a, L("警報中は休めません", "Cannot sleep during an alarm"));
        else if (!a->rest)
            a->rest = -6;
    } else if (id == GALLEY)
        galley(a, key);
    else if (id == ARCADE && key == SDLK_e)
        arcade(a);
    else
        return false;
    audio_event(SOUND_ROCKER);
    return true;
}

void life_draw(const App *a) {
    if (a->walk.station || a->walk.yard || a->walk.z < -4.95f)
        return;
    for (int s = -1; s <= 1; s += 2) {
        float x = cabinet * s;
        Color tint = s < 0 ? (a->meal == ready ? MINT : HONEY) : LILAC;
        room_box(x, 1.50f, -4.88f, 1.03f, 1.35f, .15f, STEEL);
        room_box(x, 1.52f, -4.79f, .92f, .91f, .05f, DARK);
        room_box(x, 1.99f, -4.76f, .86f, .025f, .04f, tint);
        room_box(x, 1.06f, -4.75f, 1.04f, .074f, .32f, 0x8a9ab0ffu);
        room_box(x, .95f, -4.79f, .9f, .12f, .08f, DARK);
        for (int j = 0; j < 6; ++j)
            room_box(x - .36f + .14f*j, .95f, -4.736f, .09f, .045f, .04f, j % 2 ? tint : STEEL);
        room_sign(x, 2.25f, -4.72f, s < 0 ? L("調理台", "GALLEY") : L("星合わせ", "STAR MATCH"), tint);
    }
    float x = -cabinet;
    // Recipe lights, removable cup and a drip tray below the spout.
    for (int j = 0; j < 3; j++)
        room_box(x + (j - 1) * .17f, 1.82f, -4.61f, .115f, .041f, .028f, j == a->recipe ? MINT : DARK);
    for (int j = -3; j <= 3; j++)
        room_box(x + j * .058f, 1.10f, -4.66f, .036f, .01f, .15f, DARK);
    if (a->recipe == 0) {
        room_box(x + .19f, 1.19f, -4.68f, .03f, .12f, .045f, WHITE);
        for (int s = -1; s <= 1; s += 2)
            room_box(x + .16f, 1.19f + .05f * s, -4.68f, .08f, .025f, .045f, WHITE);
    }
    room_box(x, 1.81f, -4.72f, .72f, .25f, .19f, STEEL);
    room_box(x, 1.65f, -4.68f, .11f, .10f, .10f, DARK);
    room_box(x, 1.19f, -4.68f, .28f, .18f, .16f, WHITE);
    room_box(x, 1.19f, -4.596f, .095f, .046f, .01f, STEEL);
    room_box(x, 1.275f, -4.68f, .30f, .023f, .18f, HONEY);
    if (a->meal < ready)
        room_box(x, 1.445f, -4.68f, .034f, .32f, .034f, HONEY);
    if (a->meal < 0)
        room_box(x, 1.286f, -4.68f, .25f, .016f, .14f, 0x804522ffu);
    for (int i = 0; i < 9; ++i) {
        float h = .22f + .18f * sinf(2 * a->time + i);
        room_box(cabinet + .085f * (i - 4), 1.32f + h / 2, -4.75f, .055f, h, .016f, LILAC);
    }
    room_box(cabinet, 1.23f, -4.74f, .8f, .014f, .014f, STEEL);
    room_box(cabinet + .8f * (target(a) - .5f), 1.23f, -4.73f, .184f, .035f, .01f, MINT);
    room_box(cabinet + .8f * (cursor(a) - .5f), 1.23f, -4.72f, .02f, .12f, .01f, WHITE);
}

void life_hud(App *a) {
    int id = facility(a);
    if (!id)
        return;
    Color tint = id == GALLEY ? HONEY : id == CABIN ? MINT : LILAC;
    char title[128], hint[160];
    float timer = id == GALLEY ? a->meal : id == CABIN ? a->rest : a->pastime;
    float progress = -1;
    bool playing = id == ARCADE && timer < 0;
    if (id == GALLEY) {
        const char *food[] = {L("コーヒー", "Coffee"), L("野菜スープ", "Garden soup"),
                              L("星港カレー", "Starport curry")};
        snprintf(title, sizeof title, "%s   /   %s    %d CR", L("調理台", "GALLEY"),
                 food[a->recipe], prices[a->recipe]);
        if (timer == ready)
            snprintf(hint, sizeof hint, "%s", L("E   食事する      R   片付ける", "E   Eat      R   Clear tray"));
        else if (timer < 0) {
            snprintf(hint, sizeof hint, L("調理中   %.1f 秒", "Preparing   %.1fs"), -timer);
            progress = 1 + timer / (3 + 2 * a->recipe);
        } else if (a->recipe)
            snprintf(hint, sizeof hint, L("E   調理    R   次の料理    乗員全員の経験値 +%d",
                                         "E   Cook    R   Next dish    All crew +%d XP"), a->recipe);
        else
            snprintf(hint, sizeof hint, "%s", L("E   淹れる    R   次の料理    移動速度 +15%   30秒",
                                                "E   Brew    R   Next dish    Movement +15%   30s"));
    } else if (id == CABIN) {
        snprintf(title, sizeof title, "%s", L("寝台 04   /   船長     E   読書灯", "BUNK 04   /   CAPTAIN    E   Lamp"));
        if (timer < 0) {
            progress = 1 + timer / 6;
            unsigned shade = (unsigned)(155 * fminf(1, 10 * fminf(progress, 1 - progress)));
            box(0, 0, 1600, 900, 0x02041300u | shade);
            snprintf(hint, sizeof hint, L("仮眠中   %.1f 秒    R   起きる", "Resting   %.1fs    R   Wake up"), -timer);
        } else
            snprintf(hint, sizeof hint, "%s", L("R   仮眠する   6秒    移動速度 +15%   90秒",
                                                "R   Nap for 6s    Movement +15%   90s"));
    } else {
        snprintf(title, sizeof title, "%s   /   25 CR", L("星合わせ", "STAR MATCH"));
        if (playing)
            snprintf(hint, sizeof hint, L("E   緑の中で止める     %d / 3     %.1f 秒",
                                         "E   Match the green zone     %d / 3     %.1fs"), a->leisure, -timer);
        else
            snprintf(hint, sizeof hint, "%s", L("E   開始    12秒で3回連続成功", "E   Play    Match 3 in a row in 12s"));
    }
    if (timer > 0)
        snprintf(hint, sizeof hint, id == CABIN ? L("移動速度 +15%%   %.0f 秒", "Movement +15%%   %.0fs")
                                               : L("次の利用まで   %.0f 秒", "Available in   %.0fs"), ceilf(timer));
    box(508, 722, 584, 90, 0x041526f0u);
    box(508, 722, 4, 90, tint);
    text(532, 727, 19, tint, title);
    text(532, 756, fminf(20, 10600 / fmaxf(1, measure(20, hint))), WHITE, hint);
    if (playing) {
        box(532, 794, 536, 5, STEEL);
        box(532 + 536 * (target(a) - .115f), 791, 536 * .23f, 11, MINT);
        box(530 + 536 * cursor(a), 786, 4, 21, WHITE);
    } else if (progress >= 0)
        box(532, 794, 536 * progress, 4, tint);
}

int life_test(void) {
    App a = {.preview = true, .page = HOME};
    a.walk = (Walk){.active = true, .docked = true, .x = -2, .z = -3, .yaw = 3.14159f};
    if (!life_key(&a, SDLK_r) || !life_key(&a, SDLK_e) || a.meal)
        return 1;
    a.p.staff = 5;
    a.p.credits = 80;
    a.p.experience[2] = 999;
    life_key(&a, SDLK_e);
    if (a.meal >= ready || a.p.credits != 80)
        return 1;
    a.walk.active = false;
    a.page = FLIGHT;
    a.walk.docked = false;
    life_tick(&a, 8);
    if (a.meal != ready || life_key(&a, SDLK_e))
        return 1;
    a.walk.active = true;
    life_key(&a, SDLK_e);
    life_key(&a, SDLK_e);
    if (a.p.credits != 20 || a.p.experience[0] != 1 || a.p.experience[1] ||
        a.p.experience[2] != 999 || a.rest != 30)
        return 1;
    life_tick(&a, 50);
    a.walk.x = 0;
    a.walk.z = -6.76f;
    a.walk.yaw = 1.570796f;
    if (life_key(&a, SDLK_e) || !life_key(&a, SDLK_r) || a.rest >= 0)
        return 1;
    a.g.hurt = .5f;
    life_tick(&a, .1f);
    if (a.rest)
        return 1;
    a.g.hurt = 0;
    life_key(&a, SDLK_r);
    life_tick(&a, 6);
    if (a.rest != 90)
        return 1;
    a.walk.x = 2;
    a.walk.z = -3;
    a.walk.yaw = 3.14159f;
    life_key(&a, SDLK_e);
    for (int i = 0; i < 500 && a.pastime < 0; ++i) {
        life_tick(&a, .01f);
        if (fabsf(cursor(&a) - target(&a)) < .05f)
            life_key(&a, SDLK_e);
    }
    if (a.p.credits != 45 || a.pastime <= 0)
        return 1;
    a.walk.station = true;
    return life_key(&a, SDLK_e);
}
