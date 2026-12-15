#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

Font font;
bool safe_mode;
static const Color gold = {248, 207, 132, 255}, fog = {177, 191, 213, 255},
                   aqua = {98, 236, 226, 255}, navy = {6, 10, 23, 235};
static Game g;
enum { TITLE, PLAY, PAUSE, RELICS, FORGE, OPTIONS, GUIDE, HEROES };
static int special, champion;
static char mastery[101];
static int mastered;
static int screen, focus, back, capture, saveError;
static int shards, level[3], music = 6, volume = 7, assist, quality = 1, best;
static Profile profile;
static Vector2 mouse;
static int click, notice;
static double alertUntil, retryAt;
static void progress(void) {
  shards = profile.shards;
  memcpy(level, profile.level, sizeof level);
  best = profile.best;
  memcpy(mastery, profile.mastery, 100);
  mastered = 0;
  for (int j = 0; j < 100; j++)
    mastered += mastery[j] == '1';
}
static void flush(void) {
  if (capture || (saveError && GetTime() < retryAt))
    return;
  int changed = live_flush(&profile);
  if (changed < 0) {
    if (!saveError)
      TraceLog(LOG_WARNING,
               "Profile save failed or concurrent change detected");
    retryAt = GetTime() + 5;
    saveError = 1;
  } else
    saveError = 0;
  if (changed)
    progress();
}
static void save(void) {
  if (!capture) {
    live_options(music, volume, assist, safe_mode ? profile.quality : quality);
    flush();
  }
}
void label(const char *s, float x, float y, float size, Color c, int align) {
  if (align >= 0)
    x -= MeasureTextEx(font, s, size, 1).x * (align ? 1 : 0.5f);
  DrawTextEx(font, s, (Vector2){roundf(x), roundf(y)}, size, 1, c);
}
static void goto_screen(int n) {
  screen = n;
  focus = 0;
  sfx(1);
}
static void start(int mirror) {
  live_start(&g, GetRandomValue(1, 2000000000), champion, mirror, 0);
  goto_screen(PLAY);
}
static void rehearsal(int n) {
  if (capture) {
    reset(&g, 71, 0, 0, 0);
    action(&g, 7);
    action(&g, 8 + champion);
    g.phase = 0;
    g.practice = n;
    g.cd = .01f;
    g.gold = 0;
    g.mana = 100;
  } else
    live_start(&g, 71, champion, 1, (n + 99) % 100 + 1);
  goto_screen(PLAY);
}
static void panel(int top, int h, const char *s) {
  DrawRectangle(0, 0, 1600, 900, (Color){1, 4, 12, 153});
  DrawRectangle(413, top, 774, h, navy);
  DrawRectangleLinesEx((Rectangle){423, top + 10, 754, h - 20}, 1,
                       Fade(gold, .6f));
  label(s, 800, top + 38, 41, gold, 0);
  DrawLine(514, top + 110, 1086, top + 110, Fade(gold, .45f));
}
static int choices(int x, int y, int w, int count, const char **names) {
  int old = focus;
  if (IsKeyPressed(KEY_UP))
    focus = (focus + count - 1) % count;
  if (IsKeyPressed(KEY_DOWN))
    focus = (focus + 1) % count;
  int hover = -1;
  for (int j = 0; j < count; j++)
    if (CheckCollisionPointRec(mouse, (Rectangle){x, y + j * 70, w, 58}))
      hover = j;
  if (hover >= 0 && (click || Vector2Length(GetMouseDelta()) > 0))
    focus = hover;
  if (focus != old)
    sfx(0);
  for (int j = 0; j < count; j++) {
    int b = y + j * 70, on = j == focus;
    DrawRectangle(x, b, w, 58,
                  on ? (Color){244, 201, 127, 255} : (Color){13, 21, 37, 214});
    DrawRectangle(x, b, 3, 58, on ? WHITE : Fade(gold, .5f));
    Color col = on ? navy : WHITE;
    char digits[16];
    snprintf(digits, sizeof digits, "%02d", j + 1);
    label(digits, x + 23, b + 16, 20, on ? navy : gold, -1);
    label(names[j], x + 80, b + 10, 28, col, -1);
    if (on)
      label(">", x + w - 28, b + 10, 28, navy, 1);
  }
  return IsKeyPressed(KEY_ENTER) ? focus : click ? hover : -1;
}
static void init_scene(void) {
  int w = (int[]){960, 1600, 2240}[quality];
  scene_init(w, w * 9 / 16);
}
static int menus(float t) {
  int esc = IsKeyPressed(KEY_ESCAPE);
  switch (screen) {
  case TITLE: {
    DrawRectangleGradientH(0, 0, 1030, 900, (Color){2, 5, 14, 250}, BLANK);
    for (int j = 0; j < 4; j++) {
      DrawPolyLinesEx((Vector2){330, 178}, 4, 66 - j * 11, t * 6 + j * 22.5,
                      1.5f, Fade(gold, .65f));
    }
    DrawLine(100, 178, 256, 178, gold);
    DrawLine(404, 178, 560, 178, gold);
    label("神  墜  戦  線", 330, 262, 28, gold, 0);
    label("GODBREAK", 330, 294, 84, WHITE, 0);
    label("神 を 討 ち 、 星 の 灯 を 守 れ", 330, 378, 20, fog, 0);
    const char *n[] = {"戦線へ赴く", "特別戦　鏡の老紳士", "星晶の鍛冶場",
                       "戦闘指南",   "環境設定",           "終了"};
    int a = choices(112, 416, 436, 6, n);
    if (focus == 1) {
      DrawRectangle(855, 701, 660, 114, navy);
      DrawRectangle(855, 701, 4, 114, aqua);
      label("ミラーフレイバー", 887, 712, 36, gold, -1);
      label("鏡に映った青い時計を避けろ。老化は回避で解除。", 887, 766, 22,
            WHITE, -1);
    }
    Rectangle lab = {620, 825, 390, 51};
    bool hovered = CheckCollisionPointRec(mouse, lab);
    DrawRectangleRec(lab, hovered ? gold : navy);
    label("M    鏡の稽古場    /    百の魔術", 815, 838, 21,
          hovered ? navy : aqua, 0);
    if (IsKeyPressed(KEY_M) || (hovered && click)) {
      rehearsal(1);
      break;
    }
    if (a == 0 || a == 1) {
      special = a == 1;
      goto_screen(HEROES);
      focus = champion;
    }
    if (a == 2)
      goto_screen(FORGE);
    if (a == 3 || a == 4) {
      back = TITLE;
      goto_screen(a == 3 ? GUIDE : OPTIONS);
    }
    if (a == 5)
      return 1;
    label(TextFormat("星晶  %d     /     最高討伐数  %d", shards, best), 112,
          837, 22, gold, -1);
    label("F11    全画面切替     /     0.6.0", 1547, 840, 18, fog, 1);
    break;
  }
  case HEROES: {
    const char *names[] = {"聖騎士　セリオン", "紅蓮の双剣士　カイ",
                           "月詠の魔女　リュネ"};
    const char *style[] = {"前衛    /    広い間合いで群れを断つ",
                           "遊撃    /    炎をまとって敵陣を駆ける",
                           "遠距離    /    敵を凍らせ、光線で貫く"};
    const char *kit[][3] = {
        {"斬撃    正面を薙ぎ払う", "光槍    指定地点を爆破",
         "星天斬    自身を中心に衝撃波"},
        {"双斬    短い間合いで高速連撃", "焔渡り    突進して着地時に炎撃",
         "紅蓮渦    周囲を焼く大火柱"},
        {"月光線    直線上の敵を貫通", "凍月    広範囲の眷属を減速",
         "星降り    指定地点に星を落とす"}};
    Color accent =
        (Color[]){aqua, {255, 129, 80, 255}, {197, 155, 255, 255}}[focus];
    DrawRectangleGradientH(0, 0, 970, 900, (Color){3, 7, 18, 255}, BLANK);
    label(special ? "02    /    鏡界連戦" : "01    /    神墜戦線", 95, 70, 25,
          gold, -1);
    label("出撃する英雄を選択", 91, 112, 49, WHITE, -1);
    int a = choices(96, 210, 552, 3, names);
    DrawRectangle(96, 449, 574, 296, navy);
    DrawRectangle(96, 449, 4, 296, accent);
    label(style[focus], 124, 473, 24, accent, -1);
    label(TextFormat("HP   %d", (int[]){150, 135, 120}[focus] + 20 * level[1]),
          634, 473, 22, gold, 1);
    DrawLine(124, 516, 635, 516, Fade(accent, .4f));
    for (int j = 0; j < 3; j++) {
      label((const char *[]){"左", "右", "Q"}[j], 130, 537 + 46 * j, 23, accent,
            -1);
      label(kit[focus][j], 186, 537 + 46 * j, 23, WHITE, -1);
    }
    label("R    聖域    周囲の味方施設と自身を回復", 128, 685, 21, gold, -1);
    label("上下キーで選択     ENTER  決定     ESC  戻る", 96, 808, 22, fog, -1);
    if (esc) {
      goto_screen(TITLE);
      focus = special;
    } else if (a >= 0) {
      champion = a;
      start(special);
    }
    break;
  }
  case FORGE: {
    panel(100, 700, "星晶の鍛冶場");
    label(
        TextFormat("所持星晶   %d     /     邪神討伐で入手・永続強化", shards),
        800, 236, 24, aqua, 0);
    const char *names[] = {"剣技    威力 +12%", "加護    体力 +20  核 +40",
                           "備蓄    初期資金 +20"};
    char rows[3][160];
    const char *n[4];
    for (int j = 0; j < 3; j++) {
      snprintf(rows[j], sizeof rows[j], "%s   Lv.%d   %s", names[j], level[j],
               level[j] == 10 ? "MAX" : TextFormat("%d晶", level[j] + 1));
      n[j] = rows[j];
    }
    n[3] = "戻る";
    int a = choices(483, 320, 634, 4, n);
    if (esc || a == 3)
      goto_screen(TITLE);
    else if (a >= 0 && !capture && live_upgrade(a)) {
      sfx(15);
      flush();
    } else if (a >= 0)
      sfx(0);
    label("必要な星晶が揃った項目を選ぶと強化できます", 800, 671, 23, fog, 0);
    break;
  }
  case GUIDE: {
    panel(57, 786, "戦闘指南");
    const char *guide[] = {"聖晶核と英雄を守りながら、北の邪神を倒せ。",
                           "遺物は同じ紋章の二種を揃えると共鳴する。",
                           "塔で進路を塞ぎ、金輪の眷属を倒して結界を破れ。",
                           "WASD   移動    /    SPACE   着弾直前の回避で反撃",
                           "左長押し   連撃    /    F   自動照準・連撃",
                           "右   固有技     Q   奥義     R   回復の聖域",
                           "1  陽光・単体    2  氷霜・減速    3  雷鳴・連鎖",
                           "E   建設・同じ塔を強化    /    TAB   遺物一覧",
                           "準備中    Z   誓約を選ぶ    /    X   英雄交代"};
    for (int j = 0; j < 9; j++)
      label(guide[j], 800, 193 + j * 54, 24, j < 3 ? gold : WHITE, 0);
    if (choices(555, 714, 490, 1, (const char *[]){"戻る"}) == 0 || esc)
      goto_screen(back);
    break;
  }
  case OPTIONS: {
    panel(83, 734, "環境設定");
    const char *n[] = {
        TextFormat("音楽     %d / 10", music),
        TextFormat("効果音     %d / 10", volume),
        TextFormat("描画解像度     %d p", (int[]){540, 900, 1260}[quality]),
        assist ? "自動連撃    ON" : "自動連撃    OFF", "戻る"};
    int a = choices(500, 240, 600, 5, n);
    int dec = IsKeyPressed(KEY_LEFT);
    if (dec || IsKeyPressed(KEY_RIGHT))
      a = focus;
    if (esc || a == 4)
      goto_screen(back);
    else if (a >= 0) {
      if (a == 0)
        music = (music + (dec ? 10 : 1)) % 11;
      if (a == 1)
        volume = (volume + (dec ? 10 : 1)) % 11;
      if (a == 2) {
        scene_close();
        quality = (quality + (dec ? 2 : 1)) % 3;
        init_scene();
      }
      if (a == 3)
        assist = !assist;
      sfx(1);
      save();
    }
    label("左右キー または クリックで変更", 800, 648, 23, fog, 0);
    label("F11    全画面切替", 800, 700, 22, gold, 0);
    break;
  }
  case PAUSE: {
    panel(113, 674, "一時停止");
    int a =
        choices(505, 270, 590, 6,
                (const char *[]){"戦線に戻る", "遺物一覧", "戦闘指南",
                                 "環境設定", "最初から再挑戦", "戦線を離脱"});
    if (a == 0 || esc)
      goto_screen(PLAY);
    if (a == 1) {
      back = PAUSE;
      goto_screen(RELICS);
    }
    if (a == 2 || a == 3) {
      back = PAUSE;
      goto_screen(a == 2 ? GUIDE : OPTIONS);
    }
    if (a == 4)
      start(duel(&g));
    if (a == 5)
      goto_screen(TITLE);
    break;
  }
  case RELICS:
    collection(&g);
    if (esc || IsKeyPressed(KEY_TAB) || click)
      goto_screen(back);
    break;
  }
  return 0;
}
static int test(void) {
  if (abi() != sizeof(Game) || profile_size() != sizeof(Profile))
    return 2;
  reset(&g, 42, 0, 0, 0);
  for (int j = 1; j <= 3; j++) {
    if (g.phase != 1 || g.stage != j)
      return 3;
    while (g.phase == 1)
      action(&g, 1);
    simulate(&g, (Input){.build = 1, .aim = {3, -4}}, .016f);
    if (g.tower[0].hp <= 0)
      return 4;
    action(&g, 5);
    for (int i = 0; i < 3000 && (g.phase == 0 || g.phase == 3 || g.phase == 8);
         i++)
      simulate(&g,
               (Input){.move = {0, g.hero.p.z > -5 ? -1 : 0},
                       .aim = {0, -9},
                       .attack = 1,
                       .spell = 1,
                       .ult = 1},
               1.f / 120);
  }
  if (g.phase != 5)
    return 5;
  action(&g, 6);
  if (g.phase != 7)
    return 11;
  action(&g, 1);
  if (g.stage != 4 || g.god.kind != 4 || duel(&g))
    return 8;
  reset(&g, 42, 0, 0, 0);
  action(&g, 7);
  if (!duel(&g))
    return 9;
  action(&g, 1);
  action(&g, 1);
  for (int side = -1; side <= 1; side += 2)
    simulate(&g, (Input){.aim = {5 * side, -2}, .build = 1}, .016f);
  action(&g, 5);
  for (int i = 0; i < 3000 && g.phase < 4; i++) {
    simulate(&g,
             (Input){.move = {g.hero.p.x < 3 ? 1 : 0, g.hero.p.z > -5 ? -1 : 0},
                     .aim = {0, -9},
                     .attack = 1,
                     .spell = 1,
                     .ult = 1},
             1.f / 120);
  }
  if (g.phase != 6)
    return 10;
  action(&g, 6);
  if (g.phase != 7)
    return 12;
  action(&g, 2);
  if (g.phase != 1 || g.stage != 2 || !duel(&g) || g.god.kind != 4)
    return 13;
  // Exercise the shipped C/Rust boundary without writing the user's profile.
  Profile check;
  reset(&g, 42, 0, 0, 0);
  if (live_load(&g, &check) < 0)
    return 14;
  live_start(&g, 42, 0, 0, 0);
  live_action(&g, 1);
  live_action(&g, 1);
  live_action(&g, 5);
  live_commit();
  int hp = g.hero.hp, original = check.shards;
  g.hero.hp = 0;
  check.shards = -1;
  if (!live_sync(&g, &check) || g.hero.hp != hp || check.shards != original)
    return 15;
  live_step(&g, (Input){.move = {0, -1}}, .016f);
  live_clear_events(&g);
  live_commit();
  if (live_sync(&g, &check) || g.age <= 0 || g.phase != 0)
    return 16;
  puts("GODBREAK_INTEGRITY_PASS");
  puts("GODBREAK_MIRROR_PASS");
  puts("GODBREAK_CAMPAIGN_PASS");
  return 0;
}
static void command(int key) {
  if (!capture)
    live_action(&g, key);
}
static void play(V aim, float dt, float t) {
  if (g.practice) {
    if (IsKeyPressed(KEY_ESCAPE)) {
      live_start(&g, 71, champion, 0, 0);
      goto_screen(TITLE);
      return;
    }
    int advance = IsKeyPressed(KEY_RIGHT) - IsKeyPressed(KEY_LEFT) +
                  10 * (IsKeyPressed(KEY_UP) - IsKeyPressed(KEY_DOWN));
    if (IsKeyPressed(KEY_N)) {
      for (int j = 1; j <= 100; j++)
        if (mastery[(g.practice - 1 + j) % 100] == '0') {
          advance = j;
          break;
        }
    }
    if (advance || IsKeyPressed(KEY_ENTER)) {
      rehearsal(g.practice + advance);
      return;
    }
  }
  if (IsKeyPressed(KEY_ESCAPE) && (g.phase < 4 || g.phase >= 7)) {
    goto_screen(PAUSE);
    return;
  }
  if (IsKeyPressed(KEY_TAB) && (g.phase < 4 || g.phase >= 7)) {
    back = PLAY;
    goto_screen(RELICS);
    return;
  }
  int key = 0;
  for (int j = 1; j <= 3; j++)
    if (IsKeyPressed(KEY_ZERO + j))
      key = j;
  if (g.phase == 1) {
    int n = draft(&g, mouse, t);
    command(IsKeyPressed(KEY_R) ? 4 : n ? n : key);
  } else if (g.phase == 7) {
    int choice = routes(&g, mouse, t);
    if (choice)
      command(choice);
  } else if (g.phase >= 4 && g.phase <= 6) {
    int win = g.phase == 5 || g.phase == 6;
    panel(174, 552,
          g.phase == 6     ? "鏡を砕き、時を取り戻した"
          : win            ? "三柱討伐   /   夜明け"
          : g.core.hp <= 0 ? "聖晶核 崩壊"
                           : "英雄 敗北");
    label(TextFormat("邪神討伐   %d      撃破数   %d      所持星晶   %d",
                     g.stage - !win, g.kills, shards),
          800, 321, 24, gold, 0);
    int a = choices(533, 423, 534, 2,
                    (const char *[]){g.phase == 6   ? "鏡界連戦へ進む"
                                     : g.phase == 5 ? "無限戦へ進む"
                                                    : "再挑戦する",
                                     "タイトルへ"});
    if (a == 0) {
      if (win)
        command(6);
      else
        start(duel(&g));
    }
    if (a == 1 || IsKeyPressed(KEY_ESCAPE))
      goto_screen(TITLE);
  } else {
    if (g.phase != 8 && IsKeyPressed(KEY_F)) {
      assist = !assist;
      save();
    }
    if (key)
      command(key);
    if (g.phase == 2 && IsKeyPressed(KEY_X)) {
      command(12);
      champion = g.hero.kind == 7 ? 1 : g.hero.kind == 8 ? 2 : 0;
    }
    if (IsKeyPressed(KEY_Z))
      command(11);
    if (IsKeyPressed(KEY_ENTER))
      command(5);
    Input i = {{IsKeyDown(KEY_D) - IsKeyDown(KEY_A),
                IsKeyDown(KEY_S) - IsKeyDown(KEY_W)},
               aim,
               IsMouseButtonDown(0),
               IsMouseButtonDown(1),
               IsKeyPressed(KEY_SPACE),
               IsKeyPressed(KEY_Q),
               IsKeyPressed(KEY_E),
               assist,
               IsKeyPressed(KEY_R),
               IsKeyPressed(KEY_G)};
    if (!capture) {
      live_step(&g, i, dt);
      flush();
    }
    hud(&g, aim, assist);
    if (g.practice) {
      DrawRectangle(32, 390, 346, 79, navy);
      label(TextFormat("無傷達成   %03d / 100", mastered), 49, 398, 20, gold,
            -1);
      label(mastery[g.practice - 1] == '1' ? "達成済   /   N  次の未達成へ"
                                           : "N   次の未達成へ",
            49, 431, 19, aqua, -1);
    }
  }
  for (int j = 0; j < 31; j++)
    if (g.events & (1 << j))
      sfx(j);
  if (!capture)
    live_clear_events(&g);
  else
    g.events = 0;
}
static void showcase(int frame) {
  if (frame == 1)
    screen = PLAY;
  if (frame == 2) {
    action(&g, 1);
    action(&g, 2);
  }
  if (frame == 3 || frame == 4) {
    reset(&g, 71, 0, 0, 0);
    action(&g, 1);
    action(&g, 2);
    g.gold = 200;
    g.stage = frame - 1;
    g.god.hp = g.god.maxhp = (700 + 350 * g.stage) * powf(1.13f, g.stage - 1);
    for (int j = 0; j < 3; j++) {
      action(&g, j + 1);
      simulate(&g, (Input){.aim = {(j - 1) * 5, 1}, .build = 1}, .01f);
    }
    action(&g, 5);
    for (int j = 0; j < (frame == 4 ? 290 : 206); j++)
      simulate(&g,
               (Input){.move = {0, j < 55 ? -1 : 0},
                       .aim = {0, -9},
                       .autoaim = 1,
                       .attack = 1,
                       .spell = j == 163},
               1.f / 60);
  }
  if (frame >= 28) {
    if (frame == 28) {
      reset(&g, 71, 0, 0, 0);
      action(&g, 7);
      g.phase = 0;
      g.judgment = g.slayer = 1;
      g.hero.p = (V){-2, 1};
      screen = PLAY;
    }
    int steps = (int[]){47, 108, 112, 94, 49, 32}[frame - 28];
    for (int j = 0; j < steps; j++)
      simulate(&g, (Input){.smite = frame == 28 && j == 0}, 1.f / 60);
  }
  if (frame >= 21 && frame < 28) {
    rehearsal((int[]){1, 32, 51, 60, 68, 85, 100}[frame - 21]);
    for (int j = 0; j < 50; j++)
      simulate(&g, (Input){0}, 1.f / 60);
  }
  if (frame == 19 || frame == 20) {
    if (frame == 19) {
      reset(&g, 71, 0, 0, 0);
      action(&g, 7);
      action(&g, 1);
      action(&g, 2);
      action(&g, 5);
      g.god.tier = 6;
      g.cd = 2.6f;
      for (int j = 0; j < 215; j++)
        simulate(&g, (Input){.move = {j < 32 ? 1 : 0, j < 55 ? -1 : 0}},
                 1.f / 60);
    } else {
      for (int j = 0; j < 14; j++)
        simulate(&g, (Input){.dash = j == 0, .aim = {-5, -5}}, 1.f / 60);
    }
  }
  if (frame == 5)
    screen = RELICS;
  if (frame == 6)
    screen = FORGE;
  if (frame == 7) {
    screen = TITLE;
    focus = 1;
  }
  if (frame == 8) {
    screen = PLAY;
    reset(&g, 71, 0, 0, 0);
    action(&g, 7);
    action(&g, 1);
    action(&g, 2);
    for (int j = 0; j < 2; j++)
      simulate(&g, (Input){.aim = {j ? 6 : -6, 1}, .build = 1}, .01f);
    action(&g, 5);
    g.god.tier = 6;
    g.cd = 2.6f;
    for (int j = 0; j < 207; j++)
      simulate(&g,
               (Input){.move = {j < 38 ? 1 : 0, j < 65 ? -1 : 0},
                       .aim = {0, -9},
                       .attack = 1},
               1.f / 60);
  }
  if (frame >= 9 && frame <= 11) {
    screen = HEROES;
    focus = frame - 9;
    special = frame == 11;
  }
  if (frame == 12) {
    screen = PLAY;
    g.phase = 6;
    action(&g, 6);
  }
  if (frame >= 13 && frame <= 18) {
    screen = PLAY;
    reset(&g, 71, 0, 0, 0);
    action(&g, frame == 13 ? 9 : 10);
    action(&g, 1);
    action(&g, 2);
    g.raid = frame == 13 || frame >= 16 ? 1 : 0;
    for (int side = -1; side <= 1; side += 2)
      simulate(&g, (Input){.aim = {side * 5, 2}, .build = 1}, .01f);
    action(&g, 5);
    for (int j = 0; j < 235; j++) {
      if (j == 179)
        g.rng = frame == 18 ? 10 : frame == 13 ? 56 : 5;
      if (j == 217)
        g.mana = 100;
      simulate(&g,
               (Input){.move = {0, j < 42 ? -1 : 0},
                       .aim = {1, -4},
                       .attack = 1,
                       .ult = frame == 14 && j == 217,
                       .smite = frame == 17 && j == 194,
                       .sanctuary = j == 178},
               1.f / 60);
    }
    if (frame == 17)
      for (int j = 0; j < 400; j++)
        simulate(&g, (Input){0}, 1.f / 60);
    if (frame == 15) {
      g.phase = 5;
      g.stage = 3;
      action(&g, 6);
    }
  }
}
int main(int argc, char **argv) {
  memset(mastery, '0', 100);
  if (argc > 1 && !strcmp(argv[1], "--test"))
    return test();
  if (abi() != sizeof(Game) || profile_size() != sizeof(Profile))
    return 2;
  for (int arg = 1; arg < argc; arg++) {
    if (!strcmp(argv[arg], "--capture"))
      capture = 1;
    if (!strcmp(argv[arg], "--safe"))
      safe_mode = true;
  }
#ifndef _WIN32
  ChangeDirectory(GetApplicationDirectory());
#endif
  boot_begin();
  SetTraceLogCallback(boot_log);
  TraceLog(LOG_INFO, "GODBREAK 0.6.0 / startup / safe %d", safe_mode);
  reset(&g, 71, 0, 0, 0);
  if (!capture) {
    notice = live_load(&g, &profile);
    if (notice < 0)
      return boot_failure("保存先を確認できません");
    if (notice)
      TraceLog(LOG_WARNING, "Profile migration/recovery status %d", notice);
    progress();
    music = profile.music;
    volume = profile.volume;
    assist = profile.assist;
    quality = profile.quality;
  }
  if (safe_mode)
    quality = 0;
  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
  InitWindow(1280, 720, "GODBREAK  /  神墜戦線");
  if (!IsWindowReady())
    return boot_failure("画面を初期化できません。OpenGL 3.3 対応ドライバーと "
                        "godbreak.log を確認してください。");
  SetWindowMinSize(960, 540);
  SetExitKey(KEY_NULL);
  SetTargetFPS(144);
  TraceLog(LOG_INFO, "Loading embedded Japanese font");
  int count = 0;
  int *codes = LoadCodepoints((const char *)alphabet, &count);
  font =
      LoadFontFromMemory(".ttf", typeface, typeface_length, 56, codes, count);
  UnloadCodepoints(codes);
  if (!IsFontValid(font) || font.glyphCount != count)
    return boot_failure("日本語フォントの初期化に失敗しました。");
  SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
  TraceLog(LOG_INFO, "Initializing renderer");
  init_scene();
  if (!safe_mode) {
    TraceLog(LOG_INFO, "Initializing audio");
    music_init();
  }
  TraceLog(LOG_INFO, "Starting title screen");
  float t = 0;
  alertUntil = GetTime() + 10;
  flush();
  int stop = 0;
  const char *pics[] = {
      "title.png",    "draft.png",      "plan.png",    "battle.png",
      "night.png",    "collection.png", "forge.png",   "mirror.png",
      "echo.png",     "knight.png",     "blades.png",  "witch.png",
      "junction.png", "raid.png",       "moon.png",    "roads.png",
      "slayer.png",   "judgment.png",   "usurper.png", "timing.png",
      "counter.png",  "clock.png",      "blaze.png",   "beacon.png",
      "dash.png",     "seal.png",       "hunt.png",    "finale.png",
      "awaken.png",   "legion.png",     "flurry.png",  "descent.png",
      "cleave.png",   "wings.png"};
  for (int frame = 0; !stop && !WindowShouldClose(); frame++) {
    if (capture)
      showcase(frame);
    else {
      if (live_sync(&g, &profile)) {
        notice = 4;
        if (GetTime() > alertUntil || frame == 0)
          TraceLog(LOG_WARNING, "Battle display restored from simulation");
        alertUntil = GetTime() + 5;
      }
      progress();
      if (saveError)
        flush();
    }
    if (IsKeyPressed(KEY_F11))
      ToggleBorderlessWindowed();
    if (!capture && !g.practice && !IsWindowFocused() && screen == PLAY &&
        (g.phase < 4 || g.phase >= 7))
      goto_screen(PAUSE);
    float dt = capture ? 0 : fminf(.1f, GetFrameTime());
    t = capture ? 3.f : t + dt;
    music_tick(screen == PLAY && g.phase == 0
                   ? .72f + .28f * (1 - g.god.hp / g.god.maxhp)
                   : .18f,
               music * .1f, volume * .1f);
    float sx = GetScreenWidth() / 1600.f, sy = GetScreenHeight() / 900.f;
    if (sx <= 0 || sy <= 0)
      continue;
    mouse = capture ? (Vector2){1010, 520}
                    : (Vector2){GetMouseX() / sx, GetMouseY() / sy};
    click = IsMouseButtonPressed(0);
    BeginDrawing();
    ClearBackground(BLACK);
    V aim = scene_draw(
        &g, t,
        screen == HEROES ? 3 + focus
        : screen == TITLE && focus == 1
            ? 2
            : screen == TITLE || screen == FORGE ||
                  ((screen == OPTIONS || screen == GUIDE) && back == TITLE),
        mouse);
    rlPushMatrix();
    rlScalef(sx, sy, 1);
    if (screen == PLAY)
      play(aim, dt, t);
    else
      stop = menus(t);
    if (!capture)
      live_commit();
    if (saveError || (notice && GetTime() < alertUntil)) {
      const char *messages[] = {
          "", "旧セーブを保護形式に移行しました",
          "セーブの検証に失敗し、バックアップを復元しました",
          "記録を確認できません。次の保存時に原本を退避します",
          "戦闘データの不一致を検出し、表示を復元しました"};
      DrawRectangle(0, 0, 1600, 43, navy);
      label(saveError ? "保存できません。書き込み権限や他の起動中のゲームを確認"
                        "してください"
                      : messages[notice],
            800, 7, 21, saveError ? RED : gold, 0);
    }
    rlPopMatrix();
    if (capture) {
      rlDrawRenderBatchActive();
      Image shot = LoadImageFromScreen();
      ExportImage(shot, pics[frame]);
      UnloadImage(shot);
      stop = frame + 1 == (int)(sizeof pics / sizeof *pics);
    }
    EndDrawing();
    if (frame == 0)
      TraceLog(LOG_INFO, "First frame presented");
  }
  if (!capture)
    live_flush(&profile);
  music_close();
  scene_close();
  UnloadFont(font);
  CloseWindow();
  return 0;
}
