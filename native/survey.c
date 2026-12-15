#include "interior.h"
#include <stdio.h>

#define L(ja, en) (english ? (en) : (ja))

enum { STOPS = 4 };
typedef struct {
    int id;
    const char *line[2];
} Find;
typedef struct {
    const char *title[2];
    int credits, spares;
    Find stop[STOPS];
} Trail;

// Alphabetical order and localisation may change. Each stop references a
// physical deck marker. The save stores only the length of the visited prefix.
static const Trail trails[] = {
    {{"消えた積荷", "Lost Cargo"}, 1800, 3,
     {{5, {"帳簿にない酸素ボンベが毎週一箱届く", "An unlisted crate of oxygen arrives every week."}},
      {6, {"配送を頼んだのは引退した救難艇の船長だ", "A retired rescue captain placed the order."}},
      {12, {"宛先は閉鎖されたはずの第七桟橋", "The label points to the abandoned Pier Seven."}},
      {9, {"第七桟橋は今も漂流者を迎える避難所だ", "Pier Seven still shelters stranded crews."}}}},
    {{"最後の一周", "Last Lap"}, 2400, 4,
     {{7, {"初代王者の機体が無人で格納庫を出た", "The first champion's ship launched empty."}},
      {8, {"整備士の部屋に古い走行記録が残っている", "An old lap recorder lies in the mechanic's bunk."}},
      {13, {"姿勢制御盤に王者の操縦記録を転送した跡だ", "The champion's flight log was copied to the helm."}},
      {14, {"王者の走りは今も大会の先導機に生きている", "The pace ship still flies the champion's lap."}}}},
    {{"夜側の灯", "Night Signal"}, 3200, 5,
     {{6, {"夜側を回る船だけが古い呼出符号を拾う", "Only nightside ships hear the old call sign."}},
      {9, {"記録の主は三十年前の深海探査隊だった", "The code belongs to a dive team from 30 years ago."}},
      {10, {"発信源は海底をゆっくり北へ移動している", "The signal drifts north along the ocean floor."}},
      {11, {"探査艇の浮標を運んでいたのは巨大な回遊魚だ", "A giant fish carries the expedition beacon."}}}}
};

int survey_target(const App *a) {
    int p = port_id(a), n = a->p.survey[p];
    return (unsigned)n < STOPS ? trails[p].stop[n].id : -1;
}

const char *survey_title(const App *a) {
    return trails[port_id(a)].title[english];
}

void survey_scan(App *a) {
    if (!a->walk.active || !a->walk.docked || !a->walk.station || a->walk.yard || a->op || a->port_ui)
        return;
    int p = port_id(a), n = a->p.survey[p];
    const Trail *t = &trails[p];
    if ((unsigned)n > STOPS)
        return;
    char msg[224];
    // A discovered record remains readable at its source, including after
    // completion. Only the next unvisited stop can advance the trail.
    if (n == STOPS || !deck_near(a, t->stop[n].id)) {
        for (int j = 0; j < n; ++j) {
            if (deck_near(a, t->stop[j].id)) {
                notify(a, t->stop[j].line[english]);
                a->notice_until = a->time + 4;
                audio_event(SOUND_PANEL);
                return;
            }
        }
        if (n == STOPS)
            notify(a, L("調査完了   /   各地点で記録を再生できます", "Survey complete   /   Revisit sites to replay"));
        else {
            snprintf(msg, sizeof msg, L("次の調査地点   /   %s", "Next scan   /   %s"), deck_label(t->stop[n].id));
            notify(a, msg);
        }
        audio_event(SOUND_ROCKER);
        return;
    }
    const char *line = t->stop[n].line[english];
    if (n + 1 == STOPS) {
        // Leave the final record unclaimed if the full payout won't fit.
        if (a->p.credits > 9999999 - t->credits || a->p.spares > 999 - t->spares) {
            snprintf(msg, sizeof msg, L("報酬の空きが必要   /   %d CR   部品 %d", "Make room for %d CR and %d spares"),
                     t->credits, t->spares);
            notify(a, msg);
            audio_event(SOUND_ROCKER);
            return;
        }
        a->p.credits += t->credits;
        a->p.spares += t->spares;
        snprintf(msg, sizeof msg, L("%s   /   +%d CR   部品 +%d", "%s   /   +%d CR   +%d spares"),
                 line, t->credits, t->spares);
    } else
        snprintf(msg, sizeof msg, "%d / %d   %s", n + 1, STOPS, line);
    if (a->deck_pin[1] == t->stop[n].id + 1)
        a->deck_pin[1] = 0;
    a->p.survey[p]++;
    port_save(a);
    notify(a, msg);
    a->notice_until = a->time + 4.5f;
    audio_event(n + 1 == STOPS ? SOUND_SEAL : SOUND_COUNTER);
}

int survey_test(void) {
    App a = {.preview = true, .walk = {.active = true, .station = true, .docked = true}};
    static const float poses[][2] = {
        [5] = {-6.6f, -3}, [6] = {-6.6f, 5}, [7] = {6.6f, -3}, [8] = {6.6f, 5},
        [9] = {-12, 31}, [10] = {12, 31}, [11] = {0, 42}, [12] = {-12, 26}, [13] = {12, 26}, [14] = {12, 37}};
    for (int p = 0; p < 3; ++p) {
        a.page = p ? FLIGHT : HOME;
        a.mission = p;
        a.walk.x = a.walk.z = 0;
        int cr = a.p.credits, parts = a.p.spares;
        survey_scan(&a);
        for (int n = 0; n < STOPS; ++n) {
            int id = survey_target(&a);
            if (id != trails[p].stop[n].id || a.p.survey[p] != n || a.p.credits != cr || a.p.spares != parts)
                return 1;
            a.walk.x = poses[id][0];
            a.walk.z = poses[id][1];
            a.walk.yaw = !a.walk.x ? 0 : a.walk.x > 0 ? 1.57f : -1.57f;
            if (n == STOPS - 1) {
                a.p.spares = 999;
                survey_scan(&a);
                if (a.p.survey[p] != n || a.p.credits != cr)
                    return 1;
                a.p.spares = parts;
            }
            survey_scan(&a);
            survey_scan(&a);
        }
        if (survey_target(&a) != -1 || a.p.survey[p] != STOPS ||
            a.p.credits != cr + trails[p].credits || a.p.spares != parts + trails[p].spares)
            return 1;
    }
    return 0;
}
