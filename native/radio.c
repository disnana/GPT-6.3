#include "app.h"
#include <math.h>

// Ambient crew calls never alter simulation state or combat RNG.
enum Call {
    SILENT,
    NIA,
    IVES,
    SOL,
    ROOK,
    MIRA,
    PICKUP,
    SAFE,
    DISTRESS,
    RELAYS,
    LAB,
    FOUNDRY,
    NIGHT,
    ESCORT,
    CARRIER,
    WING,
    SOLO,
    WARP,
    BROKER,
    CRITICAL,
    HUNT
};
static const struct {
    const char *name, *line;
} calls[] = {[NIA] = {"ニア  /  医療班", "君の回線を空けておいたよ。"},
             [IVES] = {"イヴス  /  査定部", "いつも通り、塗装の傷は大目に見るよ。"},
             [SOL] = {"ソル  /  測量局", "前の星図のおかげで帰れたよ。"},
             [ROOK] = {"ルーク  /  管制", "前と同じ秘密回線でいこう。"},
             [MIRA] = {"ミラ  /  仲介人", "君の到着で時計を合わせてるよ。"},
             [PICKUP] = {"カイ  /  救難艇", "船体越しに君のエンジンが聞こえた。"},
             [SAFE] = {"カイ  /  救難艇", "全員そろった。飯は俺のおごりだ。"},
             [DISTRESS] = {"ヴェラ  /  輸送船", "貨物区画に被弾！  そばにいて！"},
             [RELAYS] = {"ルーク  /  管制", "中継器沈黙。中枢に軸を合わせろ。"},
             [LAB] = {"HAVEN  /  荷受所", "研究班からお礼の伝言だよ。"},
             [FOUNDRY] = {"HAVEN  /  荷受所", "これで朝まで炉を回せる。"},
             [NIGHT] = {"HAVEN  /  荷受所", "夜勤班が積荷を受け取ったよ。"},
             [ESCORT] = {"ヴェラ  /  輸送船", "船員みんなで君の分の豆も挽いたよ。"},
             [CARRIER] = {"AEGIS  /  母船", "君の寝台はいつもの窓際だ。"},
             [WING] = {"ピップ  /  僚機", "3連続！  私の分も残してよ。"},
             [SOLO] = {"船内AI", "回収品を記録。マイホーム貯金ですか？"},
             [WARP] = {"ピップ  /  僚機", "ついてきたよ。朝食も無事。"},
             [BROKER] = {"ミラ  /  仲介人", "代金は HAVEN で受け取ってね。"},
             [CRITICAL] = {"船内AI  /  警告", "船体危険。HAVEN での修理を推奨。"},
             [HUNT] = {"ルーク  /  管制", "奴の動きが変わった。軌道に気をつけろ。"}};

void radio_start(App *a) {
    a->radio = (radioState){.deliveries = a->p.trips, .delay = 1.9f, .kills = a->g.kills};
}
static bool heard(const radioState *r, int id) { return (r->spoken & (1u << id)) != 0; }
static void transmit(radioState *r, int id) {
    r->line = id;
    r->remaining = 3.2f;
    r->delay = 8;
    r->spoken |= 1u << id;
    audio_event(5);
}
static bool busy(const App *a) { return a->market.raider >= 0 || a->battle.warning > 0 || a->battle.waiting; }
void radio_tick(App *a, float dt) {
    const Game *g = &a->g;
    if (a->page != FLIGHT || g->hp <= 0 || g->status)
        return;
    radioState *r = &a->radio;
    r->remaining = fmaxf(0, r->remaining - dt);
    r->delay = fmaxf(0, r->delay - dt);
    r->combo = fmaxf(0, r->combo - dt);
    if (!r->combo)
        r->streak = 0;
    if (g->kills > r->kills) {
        r->streak += g->kills - r->kills;
        r->combo = 3;
    }
    r->kills = g->kills;
    if (busy(a))
        return;
    bool escort = (a->mode == 0 && a->mission == 2) || (a->mode == 3 && a->mission == 1);
    bool rescue = (a->mode == 0 || a->mode == 3) && !a->mission;
    bool freighter = escort && g->unit_count && g->units[0].kind == 4;
    int deal = a->p.deal;
    // Fresh deliveries and emergencies can interrupt routine chatter.
    if (freighter && g->units[0].hp < 75 && !heard(r, DISTRESS))
        transmit(r, DISTRESS);
    else if (g->hp < 30 && !heard(r, CRITICAL))
        transmit(r, CRITICAL);
    else if (r->deliveries < a->p.trips && !r->remaining) {
        r->deliveries = a->p.trips;
        transmit(r, LAB + a->mission % 3);
    } else if (r->delay > 0)
        return;
    else if (rescue && g->rescued >= (a->mode == 3 ? 4 : 3) && !heard(r, SAFE))
        transmit(r, SAFE);
    else if (rescue && g->rescued > 0 && g->rescued < (a->mode == 3 ? 4 : 3) && !heard(r, PICKUP))
        transmit(r, PICKUP);
    else if (a->mode == 3 && a->mission == 2 && a->battle.stage == 1 && !heard(r, RELAYS))
        transmit(r, RELAYS);
    else if (a->mode == 2 && a->battle.phase >= 2 && !heard(r, HUNT))
        transmit(r, HUNT);
    else if (g->time < 6 && a->mode != 1 && deal > 0 && deal <= 5 && a->p.fulfilled[deal] >= 3 &&
             !heard(r, deal))
        transmit(r, deal);
    else if (g->time < 6 && a->market.cargo > 0 && !heard(r, BROKER))
        transmit(r, BROKER);
    else if (g->time < 6 && freighter && g->units[0].hp >= 100 && !heard(r, ESCORT))
        transmit(r, ESCORT);
    else if (g->time < 6 && a->p.carrier && !heard(r, CARRIER))
        transmit(r, CARRIER);
    else if (a->deployed && r->streak >= 3 && !heard(r, WING))
        transmit(r, WING);
    else if (a->deployed && g->warp_cd > 8.5f && !heard(r, WARP))
        transmit(r, WARP);
    else if (!a->deployed && a->market.salvage >= 3 && !heard(r, SOLO))
        transmit(r, SOLO);
}

void radio_hud(App *a) {
    const radioState *r = &a->radio;
    if (a->page != FLIGHT || !r->line || r->remaining <= 0 || busy(a))
        return;
    unsigned alpha = (unsigned)(255 * fminf(1, 3 * r->remaining));
    Color tint = (r->line == DISTRESS || r->line == CRITICAL ? 0xffbd6800 : 0x69ece600) | alpha;
    box(55, 242, 430, 68, 0x03112300 | (alpha * 9 / 10));
    box(55, 242, 3, 68, tint);
    disk(76, 261, 4, tint);
    ring(76, 261, 8, 1, tint);
    text(93, 249, 16, tint, calls[r->line].name);
    text(71, 276, 17, 0xe9f8ff00 | alpha, calls[r->line].line);
    for (int i = 0; i < 23; i++) {
        float phase = 20 * a->g.time + i * .72f;
        float h = 2 + 6 * fabsf(sinf(phase) * cosf(phase * .37f));
        box(355 + i * 5, 261 - h, 3, h * 2, tint);
    }
}
