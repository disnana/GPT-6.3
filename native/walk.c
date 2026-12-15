#include "interior.h"
#include <math.h>
#include <stdio.h>

#define L(jp, en) (english ? (en) : (jp))
#define AQUA 0x6cf3eaff
#define GOLD 0xffc879ff
#define WHITE 0xe9f6ffff
#define DIM 0xa2bbd4ff
#define INK 0x031325da
#define PI_F 3.141592654f

typedef struct {
    float x, z;
    int op;
    const char *jp, *en;
} Console;

enum { SEAT = -1, DOOR = -2 };
static const Console consoles[] = {
    {0, 4.4f, SEAT, "操縦席", "Helm"},  {-2.8f, 0, 4, "動力炉", "Reactor"}, {2.8f, 0, 7, "航法", "Nav"},
    {0, -4.9f, DOOR, "連絡口", "Dock"}, {0, -10.9f, DOOR, "自機", "Ship"},  {-7.4f, -3, 3, "交易所", "Trade"},
    {-7.4f, 5, 1, "ギルド", "Guild"},   {7.4f, -3, 2, "格納庫", "Fleet"},   {7.4f, 5, 6, "居住区", "Crew"},
    {-12.9f, 31, 9, "航海日誌", "Logbook"}, {12.9f, 31, 7, "星図", "Chart"},
    {0, 43, 10, "信号観測", "Signals"},
    {-12.9f, 26, 11, "港運局", "Courier"}, {12.9f, 26, 12, "部品市場", "Parts"},
    {12.9f, 37, 13, "軌道レース", "Race"},
};

static float console_z(const Console *c, float extra) { return c->z - (c == &consoles[3] ? extra : 0); }
static const Console *focus(const App *a) {
    const Walk *w = &a->walk;
    float extra = deck_extension(a->p.model);
    float nearest = 2.2f;
    const Console *best = NULL;
    for (int i = w->station ? 4 : 0; i < (w->station ? (int)SDL_arraysize(consoles) : 4); ++i) {
        const Console *c = &consoles[i];
        // Both doorway prompts point aft in local space. Suppress the return
        // prompt until the pilot actually turns back across the threshold.
        if (c->op == DOOR && cosf(w->yaw) > -.55f)
            continue;
        float x = c->x - w->x, z = console_z(c, extra) - w->z, d = hypotf(x, z);
        if (d <= nearest && (d < .35f || x * sinf(w->yaw) + z * cosf(w->yaw) > .55f * d)) {
            best = c;
            nearest = d;
        }
    }
    return best;
}

void walk_enter(App *a, bool docked) {
    a->walk = (Walk){.active = true, .docked = docked, .z = 3};
    a->notice_until = 0;
}

static void move(Walk *w, float extra, float forward, float strafe, float dt, float motion, bool rested) {
    float s = sinf(w->yaw), c = cosf(w->yaw);
    float blend = w->station ? SDL_clamp((w->z + 10.9f) * .5f, 0, 1) : 0;
    float speed = 3.7f + 1.3f * blend * blend * (3 - 2 * blend);
    speed *= (1 + .65f * w->pace) * (rested ? 1.15f : 1);
    float step = dt * speed / fmaxf(1, hypotf(forward, strafe));
    float wall = w->station ? (w->z > 23.5f ? 12.25f : 7.f) : 2.35f;
    float seam = w->station ? -10.9f : -5.f - extra;
    float rear = seam + (w->station ? 1.f : .48f);
    float x = SDL_clamp(w->x + (s * forward + c * strafe) * step, -wall, wall);
    float z = w->z + (c * forward - s * strafe) * step;
    // The bridge narrows at its aft machinery bulkhead. Slide along
    // the wall until clear instead of snapping the pilot to the aisle.
    if (extra && !w->station) {
        float low = -5.f - fminf(extra, 4.f) + .45f, high = -5.45f;
        bool cabin = w->z >= low && w->z <= high;
        if (w->z < -4.36f)
            x = SDL_clamp(x, cabin ? -1.91f : -1.29f, cabin ? 1.91f : 1.29f);
        if (fabsf(x) > 1.29f)
            z = cabin ? SDL_clamp(z, low, high) : fmaxf(z, -4.36f);
    }
    // The two room frames share a sill and differ by half a turn. Preserve
    // lateral displacement, view direction, and the remainder of this step.
    bool clear = w->docked && w->hatch >= 1 && w->opening;
    bool doorway = clear && fabsf(x) < 1.15f;
    if (w->z < rear && !doorway && clear) {
        x = SDL_clamp(x, -1.149f, 1.149f);
        doorway = true;
    }
    z = SDL_clamp(z, doorway ? seam - step : rear, w->station ? 42.35f : 3.02f);
    // Keep the threshold clear at both ends of the glass bridge. Slide
    // against the wall rather than snapping a visitor into the passage.
    if (w->station && z > 10.45f && z <= 23.5f) {
        if (fabsf(w->x) <= 3)
            x = SDL_clamp(x, -3.f, 3.f);
        else
            z = w->z < 11 ? 10.45f : 23.51f;
    }
    // Use actual displacement so pushing against a wall cannot sustain a run.
    float travel = hypotf(x - w->x, z - w->z);
    bool running = w->sprint && travel > dt * .1f;
    w->pace += (running - w->pace) * (1 - expf(-dt * (running ? 8 : 13)));
    // Normalized phase keeps footfalls continuous when gait or surface changes.
    float stride = (1.27f + .28f * blend) * (1 + .34f * w->pace);
    w->stride += travel / stride;
    if (w->stride >= 1) {
        audio_event((w->station ? SOUND_PORT_L : SOUND_DECK_L) + !w->left_foot);
        w->left_foot = !w->left_foot;
        w->stride -= 1;
    }
    float bob = -.026f * motion * w->pace * cosf(w->stride * 2 * PI_F) / (1 + w->zoom);
    w->bob += (bob - w->bob) * (1 - expf(-dt * 24));
    w->x = x;
    w->z = z;
    if (doorway && w->z < seam) {
        w->x = -w->x;
        w->z = -15.9f - extra - w->z;
        w->yaw = remainderf(w->yaw + PI_F, 2 * PI_F);
        w->station = !w->station;
        audio_event(SOUND_PORT_L);
    }
}

static void hatch_tick(Walk *w, float dt) {
    if (!w->docked)
        return;
    if (w->equalize > 0) {
        w->equalize = fmaxf(0, w->equalize - dt);
        if (!w->equalize)
            audio_event(w->opening ? SOUND_HATCH : SOUND_SEAL);
    } else if (w->opening && w->hatch < 1) {
        w->hatch = fminf(1, w->hatch + dt / .65f);
    } else if (!w->opening && w->hatch > 0) {
        w->hatch = fmaxf(0, w->hatch - dt / .65f);
        if (!w->hatch) {
            w->equalize = .85f;
            audio_event(SOUND_PRESSURE);
        }
    }
}
static bool sealed(const Walk *w) { return !w->opening && !w->hatch && !w->equalize; }
static bool too_close(const App *a) {
    float seam = a->walk.station ? -10.9f : -5 - deck_extension(a->p.model);
    return a->walk.z < seam + .48f;
}

static void take_seat(App *a, bool launch) {
    Walk *w = &a->walk;
    if (w->docked && !sealed(w)) {
        notify(a, L("船尾で E    エアロックを閉じてください", "Seal the aft airlock with E first"));
        return;
    }
    w->active = false;
    if (w->docked && launch && a->page == HOME) {
        prepare_berth(a);
    }
}
void walk_tick(App *a, float dx, float dy, float forward, float strafe, float dt) {
    Walk *w = &a->walk;
    if (!w->active || a->op)
        return;
    float gain = .0013f + .0003f * SDL_clamp(a->p.sensitivity, 1, 10);
    gain /= 1 + w->zoom;
    w->yaw = remainderf(w->yaw + dx * gain, 2 * PI_F);
    w->pitch = SDL_clamp(w->pitch - dy * gain, -1.28f, 1.28f);
    while (dt > 0) {
        float step = fminf(dt, 1.f / 60.f);
        hatch_tick(w, step);
        move(w, deck_extension(a->p.model), forward, strafe, step, a->p.motion * .1f, a->rest > 0);
        dt -= step;
    }
}

int service_price(const App *a, int op) {
    float v = op == 2 ? a->g.hp : op == 3 ? a->g.energy : a->g.armor;
    float limit = op == 6 ? 20 : 100;
    return (int)ceilf(fmaxf(0, limit - v) * (op == 2 ? .5f : op == 3 ? .2f : 1.5f));
}

// During a sortie the station services the live ship. Never enter a home
// operation that could change the active contract, destination or crew.
static void service(App *a, int op, char *msg, size_t size, bool confirm) {
    Game *g = &a->g;
    if (op == 1) {
        int target = a->bounty.target;
        if (a->bounty.price && !a->bounty.down && !a->bounty.settled &&
            (unsigned)target < (unsigned)g->unit_count && g->units[target].hp > 0) {
            snprintf(msg, size,
                     confirm ? L("賞金首を追跡対象に設定   /   %d CR", "Bounty selected   /   %d CR")
                             : L("E   ギルド   /   賞金首を選択   /   報奨 %d CR",
                                 "E   Guild   /   Select bounty   /   Reward %d CR"),
                     a->bounty.price);
            if (confirm) {
                g->target = target;
                a->copilot.retarget = 4;
                a->crew.hold[1] = 4;
            }
        } else {
            int hostiles = 0;
            for (int i = 0; i < g->unit_count; ++i)
                hostiles += g->units[i].kind <= 1 && g->units[i].hp > 0;
            snprintf(msg, size,
                     L("ギルド情報   /   敵機 %d   撃破 %d   救助 %d",
                       "Guild intel   /   Hostiles %d   Kills %d   Rescued %d"),
                     hostiles, g->kills, g->rescued);
        }
        return;
    }
    float *value = op == 2 ? &g->hp : op == 3 ? &g->energy : &g->armor;
    float limit = op == 6 ? 20 : 100;
    const char *name = op == 2   ? L("格納庫・船体修理", "Hangar / Hull repair")
                       : op == 3 ? L("交易所・電力補給", "Trade / Recharge")
                                 : L("居住区・整備班の追加装甲", "Crew / Armor plating");
    if (*value >= limit) {
        snprintf(msg, size, L("%s   /   最大値 %.0f", "%s   /   Full %.0f"), name, limit);
        return;
    }
    int price = service_price(a, op);
    if (!confirm) {
        snprintf(msg, size,
                 L("E   %s    %.0f → %.0f    /    %d CR    所持 %d CR",
                   "E   %s    %.0f → %.0f    /    %d CR    Balance %d CR"),
                 name, *value, limit, price, a->p.credits);
    } else if (a->p.credits < price) {
        snprintf(
            msg, size,
            L("所持金が不足しています   /   残り %d CR 必要", "Insufficient funds   /   Need %d more CR"),
            price - a->p.credits);
    } else {
        a->p.credits -= price;
        *value = limit;
        save_profile(a);
        snprintf(msg, size, L("%s 完了   /   残高 %d CR", "%s complete   /   Balance %d CR"), name,
                 a->p.credits);
    }
}

void walk_key(App *a, SDL_Keycode key) {
    Walk *w = &a->walk;
    if (!w->active || a->op)
        return;
    if (key == SDLK_F10 && !w->station) {
        take_seat(a, false);
        return;
    }
    if (!w->station && quarters_key(a, key))
        return;
    const Console *c = key == SDLK_F10 ? &consoles[4] : focus(a);
    if ((key != SDLK_F10 && key != SDLK_e) || !c)
        return;
    if (c->op != DOOR)
        audio_event(SOUND_PANEL);
    if (c->op == SEAT) {
        take_seat(a, true);
    } else if (c->op == DOOR) {
        if (w->docked && key == SDLK_e) {
            if (w->equalize || (w->opening ? w->hatch < 1 : w->hatch > 0))
                return;
            if (w->opening && too_close(a)) {
                notify(a, L("扉から少し離れてください", "Step clear of the hatch"));
                return;
            }
            w->opening = !w->opening;
            w->equalize = w->opening ? .85f : 0;
            audio_event(w->opening ? SOUND_PRESSURE : SOUND_HATCH);
        } else if (w->docked) {
            float goal = w->z > 23.5f ? 23.8f : console_z(c, deck_extension(a->p.model)) - .3f;
            w->yaw = atan2f(-w->x, goal - w->z);
            w->pitch = 0;
        }
    } else if (w->station && c->z > 20) {
        if (c->op >= 11) {
            a->port_ui = c->op - 10;
            a->port_row = 0;
            a->notice_until = 0;
            if (a->port_ui == 3)
                port_race_open(a);
        } else if (c->op == 10) {
            open_ops(a, 10);
            observatory_open(a);
        } else if (c->op == 7 && a->page == FLIGHT && !a->cruising)
            notify(a, L("任務中は宙域を移動できません", "Finish the contract before travelling"));
        else
            open_ops(a, c->op);
    } else if (w->docked && a->page != FLIGHT) {
        open_ops(a, c->op);
    } else if (w->station) {
        char msg[192];
        service(a, c->op, msg, sizeof msg, true);
        notify(a, msg);
    } else if (w->docked && c->op == 7) {
        notify(a, L("停泊中   /   操縦席で作戦を再開", "Docked   /   Return to the helm to resume"));
    } else if (c->op == 4) {
        step_game(&a->g, (Input){.action = 3}, 0);
    } else if (c->op == 7 && a->cruising) {
        if (!(a->console.mask & 4))
            console_key(a, SDLK_F1);
        a->console.front = 3;
        a->console.latched = true;
        a->console.layout = false;
    } else if (c->op == 7) {
        market_key(a, SDLK_p);
    }
}

static void center(float x, float y, int size, Color color, const char *s) {
    text(x - measure(size, s) * .5f, y, size, color, s);
}

// Measure the whole wearable (including the negative-v departure sheet) with
// the same transform as rendering and picking. Discard the two probe triangles.
static bool map_obstructed(const App *a) {
    if (a->console.travel[2] <= 0 || a->crew.open || a->crew.orders || a->aboard)
        return false;
    int first = used;
    float extra = wrist_height(a);
    box(0, -extra, 460, 260 + extra, WHITE);
    glass_project(a, 2, first);
    float right = 0, top = 900;
    for (int i = first; i < used; ++i) {
        right = fmaxf(right, batch[i].x);
        top = fminf(top, batch[i].y);
    }
    used = first;
    // Leave clearance for labels and the glowing rim.
    return right > 1304 && top < 300;
}

static void plan(const App *a, const Console *selected) {
    const Walk *w = &a->walk;
    const bool move = map_obstructed(a), berth = w->docked && !w->station;
    // Keep the berth map under the deck status. In space and at the
    // station this column belongs to engineering and the market.
    const float cx = move ? (berth ? 164 : 552) : 1438;
    const float top = move ? (berth ? 134 : 300) : 38;
    box(cx - 118, top, 236, 220, INK);
    if (w->station && w->z > 10.45f) {
        const float k = 5.25f, cy = top + 257;
        box(cx - 13*k, cy - 43*k, 26*k, 20*k, 0x16405aef);
        box(cx - 3*k, cy - 23*k, 6*k, 13*k, 0x215575ef);
        for (int i = 9; i < (int)SDL_arraysize(consoles); i++) {
            const Console *c = &consoles[i];
            Color tint = c == selected ? GOLD : WHITE;
            disk(cx + k*c->x, cy - k*c->z, 3, tint);
            center(cx + k*c->x, cy - k*c->z - 22, 14, tint, L(c->jp, c->en));
        }
        center(cx, top + 197, 14, GOLD, L("↓   港・自機", "↓   Ship"));
        float x = cx + w->x*k, y = cy - w->z*k, u = sinf(w->yaw), v = cosf(w->yaw);
        tri(x + 9*u, y - 9*v, x - 4*u + 4*v, y + 4*v + 4*u, x - 4*u - 4*v, y + 4*v - 4*u, AQUA);
        return;
    }
    float extra = w->station ? 0 : deck_extension(a->p.model);
    const float k = w->station ? 8.f : 170.f / (10 + extra), cy = top + 110 - extra * .5f * k;
    float x = (w->station ? 8.f : 3.2f) * k, y = (w->station ? 11.f : 5.f) * k;
    box(cx - x, cy - y, 2 * x, 2 * y, 0x133554b0);
    box(cx - x, cy - y, 2 * x, 1, DIM);
    box(cx - x, cy + y, 2 * x, 1, DIM);
    box(cx - x, cy - y, 1, 2 * y, DIM);
    box(cx + x, cy - y, 1, 2 * y, DIM);
    if (extra > 0) {
        float half = 1.55f * k;
        box(cx - half, cy + y, 2 * half, extra * k, 0x245465ff);
        box(cx - half, cy + y + extra * k, 2 * half, 1, DIM);
    }
    for (int i = w->station ? 4 : 0; i < (w->station ? 9 : 4); i++) {
        const Console *c = &consoles[i];
        float px = cx + c->x * k, py = cy - console_z(c, extra) * k;
        Color ink = c == selected ? GOLD : WHITE;
        disk(px, py, 3.5f, ink);
        const char *name = L(c->jp, c->en);
        if (c->x < 0)
            text(px - measure(14, name) - 7, py - 10, 14, ink, name);
        else if (c->x > 0)
            text(px + 7, py - 10, 14, ink, name);
        else
            center(px, py + (c->z > 0 ? -23 : 4), 14, ink, name);
    }
    if (w->station) {
        center(cx, top, 14, GOLD, L("↑ 展望デッキ", "↑ Skywalk"));
        disk(cx + 57, top + 37, 3.5f, AQUA);
        text(cx + 63, top + 25, 14, AQUA, L("ドック", "Dock"));
    }
    if (!w->station) {
        float aft = cy + 4.73f * k;
        disk(cx - 2.07f * k, aft, 3, GOLD);
        disk(cx + 2.07f * k, aft, 3, AQUA);
        text(cx - 2.07f*k - 7 - measure(14, L("調理台", "Galley")), aft - 9, 14, GOLD, L("調理台", "Galley"));
        text(cx + 2.07f*k + 7, aft - 9, 14, AQUA, L("娯楽", "Arcade"));
        if (extra)
            text(cx + 2.07f*k + 7, aft + 12, 14, WHITE, L("寝台 04", "Bunk 04"));
    }
    float px = cx + w->x * k, py = cy - w->z * k, s = sinf(w->yaw), c = cosf(w->yaw);
    tri(px + 11 * s, py - 11 * c, px - 5 * s + 5 * c, py + 5 * c + 5 * s, px - 5 * s - 5 * c,
        py + 5 * c - 5 * s, AQUA);
}

void walk_hud(App *a) {
    const Walk *w = &a->walk;
    if (!w->active || a->op)
        return;
    const Console *c = !w->station && quarters_focus(a) ? NULL : focus(a);
    plan(a, c);
    box(46, 40, 368, 79, INK);
    box(46, 40, 3, 79, AQUA);
    const char *ports[] = {L("メリディアン", "Meridian"), L("リング", "Ring"), L("アンブラ", "Umbra")};
    int port = a->page == FLIGHT ? a->mission : a->p.port;
    char label[96];
    snprintf(label, sizeof label, "%s   /   %s",
             w->station && w->z > 23.5f ? L("展望デッキ", "Observatory")
             : w->station && w->z > 10.45f ? L("連絡橋", "Skywalk")
             : w->station ? L("ステーション", "Station") : L("船内デッキ", "Flight deck"),
             ports[SDL_clamp(port, 0, 2)]);
    text(65, 49, 20, AQUA, w->docked ? label : L("船内デッキ", "Ship   /   Flight deck"));
    text(65, 84, 16, DIM,
         w->equalize > 0 ? L("停泊中   /   気圧調整中", "Docked   /   Equalizing")
         : w->docked && sealed(w) ? L("停泊中   /   エアロック閉鎖", "Docked   /   Sealed")
         : w->docked && (!w->opening || w->hatch < 1) ? L("停泊中   /   扉作動中", "Docked   /   Cycling")
         : w->docked ? L("停泊中   /   エアロック開放", "Docked   /   Open")
         : a->copilot.mode == 1 ? L("航行中   /   AI操縦   INS 切替", "In flight   /   INS   AI mode")
         : a->copilot.mode == 2 ? L("航行中   /   AI射撃のみ", "In flight   /   Fire only")
                                : L("航行中   /   戦闘AI 解除", "In flight   /   AI off"));
    if (w->station && !map_obstructed(a)) {
        box(46, 128, 368, 75, INK);
        text(65, 137, 16, AQUA, w->z < 23.5f ? L("連絡橋の先   /   展望デッキ", "Across the skywalk")
                                            : L("左   港運局     右   市場・レース", "Left: courier   Right: parts & race"));
        if (a->p.parcel_to) {
            snprintf(label, sizeof label, L("配送先   %s   /   港運局", "Parcel   /   %s courier"), ports[a->p.parcel_to - 1]);
            text(65, 169, 16, GOLD, label);
        } else
            text(65, 169, 16, DIM, L("配送契約   /   恒久改修   /   軌道レース", "Courier   /   Refits   /   Racing"));
    }
    ring(800, 450, c ? 7 : 5, 1.5f, c ? GOLD : WHITE);
    disk(800, 450, 1.5f, WHITE);
    if (c) {
        char msg[160];
        if (c->op == DOOR) {
            const char *label = !w->docked   ? L("航行中は開放できません", "Airlock sealed in flight")
                                : w->equalize ? L("気圧調整中", "Equalizing pressure")
                                : sealed(w) ? L("E   エアロックを開く", "E   Open airlock")
                                : !w->opening ? L("エアロック閉鎖中", "Sealing airlock")
                                : w->hatch < 1 ? L("エアロック開放中", "Opening airlock")
                                : too_close(a) ? L("W   通過    /    S   少し下がって E で閉鎖",
                                                    "W   Cross    /    S   Step back, then E to seal")
                                : w->station ? L("W   乗船      E   閉鎖", "W   Board ship     E   Close")
                                             : L("W   下船      E   閉鎖", "W   Disembark     E   Close");
            snprintf(msg, sizeof msg, "%s", label);
        } else if (c->op == SEAT && w->docked) {
            const char *label = !sealed(w)
                ? L("船尾に戻り、エアロックを E で閉じてください", "Return aft and press E to seal the airlock")
                : L("E   操縦席に座る    /    W   出港", "E   Take the helm    /    W   Depart");
            snprintf(msg, sizeof msg, "%s", label);
        } else if (w->station && c->z > 20) {
            snprintf(msg, sizeof msg, "E    /    %s", L(c->jp, c->en));
        } else if (a->page == FLIGHT && w->station) {
            service(a, c->op, msg, sizeof msg, false);
        } else if (a->page == FLIGHT && w->docked && c->op == 7) {
            snprintf(msg, sizeof msg, "%s",
                     L("停泊中   /   操縦席で作戦を再開", "Docked   /   Return to the helm to resume"));
        } else if ((!w->docked || a->page == FLIGHT) && c->op == 4) {
            const char *modes[] = {L("均等", "Balanced"), L("推進", "Drive"), L("冷却", "Cooling"),
                                   L("防壁", "Shield")};
            snprintf(msg, sizeof msg, L("E   電力配分を変更    /    現在 %s", "E   Cycle power    /    %s"),
                     modes[a->g.priority]);
        } else if (!w->docked && c->op == 7 && a->cruising) {
            snprintf(msg, sizeof msg, "%s", L("E   航路と到着方法を設定", "E   Set route and arrival"));
        } else if (!w->docked && c->op == 7) {
            snprintf(msg, sizeof msg, "%s",
                     a->nav == 1 ? L("E   港への自動航行を解除", "E   Cancel HAVEN approach")
                                 : L("E   港への自動航行を設定", "E   Set HAVEN approach"));
        } else {
            snprintf(msg, sizeof msg, "E    /    %s",
                     c->op == 4   ? L("機体を改装", "Upgrade modules")
                     : c->op == 7 ? L("星図を開く", "Open star chart")
                                  : L(c->jp, c->en));
        }
        float width = measure(21, msg) + 46;
        box(800 - width / 2, 725, width, 49, INK);
        center(800, 736, 21, GOLD, msg);
    }
    if (!w->station)
        quarters_hud(a);
    if (console_editing(a))
        return;
    const char *help =
        w->station
            ? L("WASD   移動     Shift   走る     Ctrl   拡大     F10   自機を向く    ESC   メニュー     E   扉を操作     W   乗船",
                "WASD   Move     Shift   Run     Ctrl   Zoom     F10   Face ship    ESC   Menu     E   Hatch     W   Board")
        : w->docked && !sealed(w)
            ? L("WASD   移動     Shift   走る     乗船後は船尾を向いて E   閉鎖   →   気圧調整後に操縦席へ",
                "WASD   Move     Shift   Run     After boarding, face aft and press E to seal before returning to the helm")
        : w->docked && a->page == HOME
            ? L("WASD   移動     Shift   走る     Ctrl   拡大     E   操縦席で出港準備     ESC   ホームへ",
                "WASD   Move     Shift   Run     Ctrl   Zoom     E   Take the helm to depart     ESC   Home")
            : L("WASD   移動     Shift   走る     Ctrl   拡大     E / 左クリック   使用     9   指示     F10   操縦席    ESC   メニュー",
                "WASD   Move      Shift   Run      Ctrl   Zoom      E / LMB   Use     9   Orders     F10   Helm    ESC   Menu");
    if (w->station && w->z > 10.45f)
        help = L("WASD   移動     Shift   走る     E   端末を使う     F10   帰路を向く     ESC   メニュー",
                 "WASD   Move     Shift   Run     E   Terminal     F10   Face return path     ESC   Menu");
    char guide[384];
    snprintf(guide, sizeof guide, "%s     %s", help,
             (a->console.mask & 4) ? L("F1  収納    -  ポインター", "F1  Stow    -  Pointer")
                                   : L("F1  手元", "F1  Wrist"));
    help = guide;
    if (!w->docked && a->cruising && !(a->console.mask & 4))
        help = L("WASD  移動    Shift  走る    E  使用    F1  航路設定    B  目的港    ;  自動航行    H  超光速    9  指示    F10  操縦席    ESC  メニュー",
                 "WASD  Move    Shift  Run    E  Use    F1  Route    B  Port    ;  Autopilot    H  FTL    9  Orders    F10  Helm    ESC  Menu");
    float width = measure(17, help) + 42;
    box(800 - width / 2, 816, width, 40, INK);
    center(800, 824, 17, WHITE, help);
}

int walk_test(void) {
    if (quarters_test())
        return 1;
    App a = {.preview = true, .page = HOME};
    Walk *w = &a.walk;
    w->active = w->docked = true;
    a.console.travel[2] = 1;
    int first = used;
    glass_move(&a, 2, 230, -240, 1330, 90);
    if (!map_obstructed(&a) || used != first)
        return 1;
    glass_move(&a, 2, 230, -240, 600, 90);
    if (map_obstructed(&a) || used != first)
        return 1;
    a = (App){.preview = true, .page = HOME};
    for (int i = 0; i < 5; i++) {
        a.p.model = i;
        float extra = deck_extension(i);
        walk_enter(&a, true);
        w->yaw = PI_F;
        walk_tick(&a, 0, 0, 1, 0, 7);
        if (w->station || !sealed(w))
            return 1;
        walk_key(&a, SDLK_e);
        walk_tick(&a, 0, 0, 1, 0, .6f);
        if (!w->equalize || w->station)
            return 1;
        walk_tick(&a, 0, 0, 0, 0, 1);
        if (w->hatch != 1)
            return 1;
        w->z = 3;
        walk_tick(&a, 0, 0, 1, 0, (7.94f + extra) / 3.7f);
        if (w->station || focus(&a) != &consoles[3])
            return 1;
        walk_tick(&a, 0, 0, 1, 0, .03f);
        if (!w->station || fabsf(w->z + 10.849f) > .005f)
            return 1;
        walk_tick(&a, 0, 0, -1, 0, .03f);
        if (w->station || fabsf(w->z + 4.94f + extra) > .005f)
            return 1;
        walk_key(&a, SDLK_e); // Never close on a pilot standing in the doorway.
        if (!w->opening)
            return 1;
        walk_tick(&a, 0, 0, -1, 0, .28f);
        walk_key(&a, SDLK_e);
        walk_key(&a, SDLK_e); // Double taps cannot reverse a moving hatch.
        walk_key(&a, SDLK_F10);
        if (w->opening || !w->active)
            return 1;
        walk_tick(&a, 0, 0, 0, 0, 1.6f);
        if (!sealed(w))
            return 1;
        walk_key(&a, SDLK_F10);
        if (w->active)
            return 1;
        walk_enter(&a, false);
        walk_tick(&a, 0, 0, -1, 0, 7);
        if (w->station || fabsf(w->z + 4.52f + extra) > .005f)
            return 1;
    }
    a.p.model = 2;
    a.p.motion = 10;
    walk_enter(&a, true);
    w->opening = true;
    w->hatch = 1;
    w->sprint = true;
    w->yaw = PI_F;
    walk_tick(&a, 0, 0, 1, 0, .1f);
    if (w->pace < .4f || w->pace > .7f || w->z >= 2.63f || w->z < 2.38f)
        return 1;
    walk_tick(&a, 0, 0, 1, 0, 3.4f);
    if (!w->station || w->pace < .99f || fabsf(w->bob) > .026f)
        return 1;
    walk_tick(&a, 0, 0, -1, 0, .45f);
    if (w->station || w->z < -17 || w->z > -14)
        return 1;
    w->sprint = false;
    walk_tick(&a, 0, 0, 0, 0, .6f);
    if (w->pace > .001f || fabsf(w->bob) > .001f)
        return 1;
    walk_enter(&a, false);
    a.p.motion = 0;
    w->sprint = true;
    walk_tick(&a, 0, 0, -1, 0, 3);
    if (w->bob || w->pace < .99f)
        return 1;
    walk_tick(&a, 0, 0, -1, 0, 1);
    if (w->station || w->pace > .001f || fabsf(w->z + 16.52f) > .005f)
        return 1;
    a.p.model = 1;
    walk_enter(&a, true);
    walk_key(&a, SDLK_e);
    if (w->active || a.page != FLIGHT || !a.market.moored || !a.cruising)
        return 1;
    // The following station checks start on foot from Home, not in a live sortie.
    a = (App){.preview = true, .page = HOME, .p.model = 1};
    walk_enter(&a, true);
    walk_tick(&a, 10, -40, 0, 0, .01f);
    if (w->yaw <= 0 || w->pitch <= 0)
        return 1;
    w->opening = true;
    w->hatch = 1;
    w->z = -7.99f;
    w->yaw = PI_F;
    if (focus(&a) != &consoles[3])
        return 1;
    walk_tick(&a, 0, 0, 1, 0, .01f);
    if (!w->station || focus(&a))
        return 1;
    w->yaw = PI_F;
    if (focus(&a) != &consoles[4])
        return 1;
    walk_enter(&a, true);
    // Cross the same sill off-centre in both directions, including overshoot.
    w->x = .6f;
    w->opening = true;
    w->hatch = 1;
    w->z = -7.98f;
    w->yaw = PI_F;
    walk_tick(&a, 0, 0, 1, 0, .01f);
    if (!w->station || fabsf(w->x + .6f) > .001f || fabsf(w->z + 10.883f) > .002f || cosf(w->yaw) < .999f)
        return 1;
    walk_tick(&a, 0, 0, -1, 0, .01f);
    if (w->station || fabsf(w->x - .6f) > .001f || fabsf(w->z + 7.980f) > .002f)
        return 1;
    w->x = 2;
    w->z = -4;
    walk_tick(&a, 0, 0, 1, 0, .5f);
    if (w->station || w->z < -4.6f)
        return 1;
    for (int i = 1; i < 9; i++) {
        const Console *c = &consoles[i];
        if (c->op == DOOR)
            continue;
        w->station = i >= 4;
        w->z = c->z;
        w->x = c->x * .78f;
        w->yaw = c->x > 0 ? PI_F / 2 : -PI_F / 2;
        walk_key(&a, SDLK_e);
        if (a.op != c->op)
            return 1;
        float before = w->x;
        walk_tick(&a, 0, 0, 1, 0, .05f);
        if (w->x != before)
            return 1;
        a.op = 0;
    }
    walk_key(&a, SDLK_F10);
    if (!w->active || !w->station || cosf(w->yaw) >= 0)
        return 1;
    a.page = FLIGHT;
    start_game(&a.g, 0, 0);
    walk_enter(&a, false);
    walk_tick(&a, 0, 0, -1, 0, 3);
    if (w->station || w->z < -7.6f)
        return 1;
    w->z = 0;
    w->x = -1.7f;
    w->yaw = -PI_F / 2;
    walk_key(&a, SDLK_e);
    if (a.g.priority != 1 || a.op)
        return 1;
    w->x = 1.7f;
    w->yaw = PI_F / 2;
    walk_key(&a, SDLK_e);
    if (a.nav != 1 || a.op)
        return 1;
    walk_key(&a, SDLK_F10);
    if (w->active)
        return 1;
    walk_enter(&a, true);
    w->z = 0;
    w->x = 1.7f;
    w->yaw = PI_F / 2;
    walk_key(&a, SDLK_e);
    if (a.nav != 1 || a.op)
        return 1;
    w->station = true;
    a.g.hp = 80;
    a.g.energy = 50;
    a.g.armor = 0;
    a.bounty = (bountyState){.target = 0, .price = 120};
    a.g.target = -1;
    a.g.unit_count = 1;
    a.g.units[0].hp = 100;
    for (int i = 5; i <= 8; ++i) {
        w->x = consoles[i].x * .85f;
        w->z = consoles[i].z;
        w->yaw = w->x > 0 ? PI_F / 2 : -PI_F / 2;
        a.p.credits = 0;
        walk_key(&a, SDLK_e);
        if (a.op || a.p.credits)
            return 1;
        a.p.credits = 50;
        walk_key(&a, SDLK_e);
        walk_key(&a, SDLK_e);
        if (a.op || a.p.credits != (i == 6 ? 50 : i == 8 ? 20 : 40))
            return 1;
    }
    return a.g.hp != 100 || a.g.energy != 100 || a.g.armor != 20 || a.g.target != 0;
}
