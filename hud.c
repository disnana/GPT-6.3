#include "game.h"
#include <stddef.h>

static const Color dusk = {7, 13, 27, 231}, line = {133, 108, 71, 210},
                   brass = {249, 202, 120, 255}, ink = {242, 244, 239, 255},
                   mist = {175, 199, 220, 255}, sea = {92, 237, 233, 255},
                   ruby = {247, 72, 90, 255}, track = {38, 48, 67, 255},
                   violet = {188, 159, 255, 255};

const char *godname(int stage) {
  static const char *const names[] = {"灰燼の王ヴァルガ", "虚蝕の王ネブラ",
                                      "星喰の王アストラ"};
  return names[stage > 0 ? (stage - 1) % 3 : 0];
}

static void gem(int x, int y, int r, Color c) {
  Vector2 a = {x, y - r}, b = {x - r, y}, d = {x + r, y}, e = {x, y + r};
  DrawTriangle(a, b, e, c);
  DrawTriangle(a, e, d, c);
}

static void plaque(int x, int y, int w, int h) {
  DrawRectangle(x, y, w, h, dusk);
  DrawRectangleLinesEx((Rectangle){x, y, w, h}, 1, line);
  DrawRectangle(x, y, 29, 2, brass);
  DrawRectangle(x + w - 29, y, 29, 2, brass);
  DrawRectangle(x, y + h - 2, 12, 2, brass);
  DrawRectangle(x + w - 12, y + h - 2, 12, 2, brass);
}

static void meter(int x, int y, int w, int h, float ratio, Color c, int n) {
  int fill = (int)(Clamp(ratio, 0, 1) * w + .5f);
  DrawRectangle(x, y, w, h, track);
  if (fill > 0) {
    DrawRectangle(x, y, fill, h, c);
    DrawRectangle(x, y, fill, 2, Fade(WHITE, .39f));
  }
  for (int i = 1; i < n; i++)
    DrawRectangle(x + i * w / n, y, 2, h, dusk);
}

static void vitality(int x, int w, const char *name, const Unit *u, Color c) {
  plaque(x, 20, w, 78);
  gem(x + 24, 46, 10, c);
  gem(x + 24, 46, 5, dusk);
  label(name, x + 46, 32, 23, ink, -1);
  label(TextFormat("%.0f / %.0f", ceilf(u->hp), u->maxhp), x + w - 21, 33, 22,
        mist, 1);
  float hp = u->hp / fmaxf(1, u->maxhp);
  Color fill = (hp < .25f && c.r != ruby.r) ? ruby : c;
  meter(x + 21, 68, w - 42, 13, hp, u->hit > .67f ? WHITE : fill,
        w > 450 ? 10 : 5);
}

static void ability(int x, int w, const char *key, const char *name, float wait,
                    float charge, Color c) {
  plaque(x, 793, w, 65);
  label(key, x + 13, 800, 17, brass, -1);
  label(name, x + 13, 820, 20, wait > 0 ? mist : ink, -1);
  if (wait > 0)
    label(TextFormat("%.1f", wait), x + w - 12, 819, 20, mist, 1);
  meter(x + 3, 851, w - 6, 4, charge, c, 1);
}

static void construction(Game *g, V aim) {
  const char *names[] = {"陽光塔", "氷霜塔", "雷鳴塔"};
  Color colors[] = {brass, sea, violet};
  if (g->road == 6) {
    plaque(1130, 793, 442, 65);
    label("防衛塔   /   建設封印", 1147, 812, 21, ruby, -1);
    label(TextFormat("%d G", g->gold), 1552, 812, 21, brass, 1);
    return;
  }
  int count = 0, fee = cost(g, aim);
  Unit *over = NULL;
  for (int i = 0; i < 10; i++) {
    Unit *u = &g->tower[i];
    if (u->hp <= 0)
      continue;
    count++;
    if (hypotf(u->p.x - aim.x, u->p.z - aim.z) < 1.55f)
      over = u;
  }
  plaque(1130, 768, 442, 90);
  label(TextFormat("防衛塔  %d / 10", count), 1147, 778, 19, ink, -1);
  label(TextFormat("%d G", g->gold), 1552, 776, 22, brass, 1);
  Color ready = fee < 0 || fee > g->gold ? ruby : sea;
  const char *verb = over ? "強化" : "建設";
  label(fee < 0 ? "配置不可" : TextFormat("E  %s  %d G", verb, fee), 1358, 778,
        19, ready, 0);
  for (int i = 0; i < 3; i++) {
    int x = 1141 + 142 * i;
    int selected = i == g->selected;
    DrawRectangle(x, 809, 135, 39, selected ? Fade(colors[i], .2f) : track);
    if (selected)
      DrawRectangle(x, 846, 135, 2, colors[i]);
    label(TextFormat("%d  %s", i + 1, names[i]), x + 67, 816, 20,
          selected ? colors[i] : mist, 0);
  }
}

static const char *warning(const Game *g) {
  static const char *const spells[] = {"",           "灰燼の残火", "虚蝕の眼",
                                       "星葬の螺旋", "鏡界反転",   "時の牢獄",
                                       "逆行の針"};
  if (g->omen >= 1 && g->omen <= 6)
    return spells[g->omen];
  if (g->god.kind == 4)
    return g->warn > .85f ? "鏡撃   /   赤から青へ" : "老化の刻";
  return "邪神の攻撃予兆";
}

// Keep the second health bar directly under the boss, clear of the arena.
static void invasion(const Game *g) {
  for (int i = 0; i < 48; ++i) {
    const Unit *u = &g->mob[i];
    if (u->kind != 9 || u->hp <= 0)
      continue;
    DrawRectangle(573, 103, 454, 43, dusk);
    gem(592, 121, 7, violet);
    label("乱入   /   ミラーフレイバー", 610, 109, 19, violet, -1);
    float hp = u->hp / fmaxf(1, u->maxhp);
    label(TextFormat("%.0f%%", ceilf(hp * 100)), 1012, 109, 19, ink, 1);
    meter(573, 140, 454, 6, hp, u->hit > .67f ? WHITE : violet, 5);
    return;
  }
  if (g->reward > 0) {
    DrawRectangle(573, 103, 454, 39, dusk);
    label("乱入者撃破    +80 G    魔力 +35%", 800, 110, 19, brass, 0);
  }
}

static void skills(const Game *g) {
  static const char *const names[][3] = {{"斬撃", "光槍", "星天斬"},
                                         {"双斬", "焔渡り", "紅蓮渦"},
                                         {"月光線", "凍月", "星降り"}};
  int kit = g->hero.kind == 7 ? 1 : g->hero.kind == 8 ? 2 : 0;
  Color tint = kit == 1 ? ruby : kit == 2 ? violet : sea;
  float dash = (g->road == 2 ? 3.2f : 2.f) / (1 + .3f * g->relic[11]);
  float blast = g->road == 4 ? 4.5f : 3.f;
  ability(32, 139, "左クリック", names[kit][0], 0, 1, tint);
  ability(179, 139, "右クリック", names[kit][1], g->blast, 1 - g->blast / blast,
          tint);
  ability(326, 139, "SPACE", "回避", g->dash, 1 - g->dash / dash, sea);
  float charge = Clamp(g->mana * .01f, 0, 1);
  ability(473, 162, "Q", names[kit][2], 0, charge, brass);
  label(TextFormat("%d%%", (int)(charge * 100)), 623, 819, 19,
        charge >= 1 ? brass : mist, 1);
  ability(643, 162, "R   回復・修復", "聖域", g->grace, 1 - g->grace / 12.f,
          sea);
  if (g->road > 0 && g->road <= 6) {
    static const char *const rules[] = {"",
                                        "通常攻撃 +60%   被害 +35%",
                                        "眷属減速   回避待ち +60%",
                                        "金貨 2 倍   増援 +2",
                                        "塔強化   右技待ち +50%",
                                        "魔力 +4/秒   隕石注意",
                                        "開始時回復   建設封印"};
    plaque(813, 793, 309, 65);
    label(road_name(g->road), 829, 800, 18, violet, -1);
    label(rules[g->road], 829, 825, 17, ink, -1);
  }
}

static void oath_panel(const Game *g) {
  const char *goals[] = {"着弾直前に範囲内で回避", "連撃を10回つなぐ",
                         "眷属などを6体撃破"};
  const char *prizes[] = {"奥義ゲージ満タン", "軍資金  +60 G",
                          "英雄・核・全塔を50回復"};
  int n = g->oath;
  if (g->phase == 2) {
    plaque(1156, 113, 412, 152);
    plaque(1156, 277, 412, 55);
    const char *next = g->hero.kind == 0   ? "双剣士 カイ"
                       : g->hero.kind == 7 ? "魔女 リュネ"
                                           : "聖騎士 セリオン";
    label("X  英雄交代", 1176, 291, 21, brass, -1);
    label(next, 1546, 291, 21, ink, 1);
    label("誓約を選択", 1176, 127, 23, brass, -1);
    label(TextFormat("Z  切替    %d / 3", n + 1), 1546, 128, 20, sea, 1);
    DrawRectangle(1176, 163, 370, 1, line);
    label(goals[n], 1176, 178, 23, ink, -1);
    label(TextFormat("達成  /  %s", prizes[n]), 1176, 219, 21, sea, -1);
    return;
  }
  if (!g->fulfilled && !g->practice) {
    int total[] = {1, 10, 6};
    int count[] = {0, g->combo, g->kills - g->kill_start};
    plaque(32, 601, 345, 78);
    label("誓約", 48, 611, 18, brass, -1);
    label(TextFormat("%d / %d", count[n], total[n]), 356, 611, 18, ink, 1);
    label(goals[n], 48, 638, 20, ink, -1);
    meter(32, 674, 345, 5, (float)count[n] / total[n], sea, total[n]);
  } else if (g->blessing > 0) {
    plaque(32, 601, 345, 78);
    gem(60, 639, 10, brass);
    label("誓約達成", 83, 610, 20, brass, -1);
    label(prizes[n], 83, 638, 20, sea, -1);
    meter(32, 675, 345, 4, g->blessing / 2.2f, brass, 1);
  }
  if (g->counter > 0 || counter_ready(g)) {
    plaque(602, 658, 396, 65);
    label(g->counter > 0 ? "見切り成功  /  反撃！"
                         : "SPACE    今だ！  見切り反撃",
          800, 677, 23, g->counter > 0 ? brass : sea, 0);
  }
}

void hud(Game *g, V aim, int autoaim) {
  if (cinematic(g)) {
    float u = g->judgment < 0 ? 1 - g->fx[72].life / 7.f : 1;
    DrawRectangle(0, 0, 1600, 65, BLACK);
    DrawRectangle(0, 803, 1600, 97, BLACK);
    label("ゴッドスライサー", 45, 18, 22, brass, -1);
    label(g->judgment < 0 ? "ENTER   演出をスキップ" : "討伐完了", 1555, 18, 20,
          ink, 1);
    const char *chapter = u < .22f   ? "壱   /   時の封印"
                          : u < .50f ? "弐   /   十八天剣"
                          : u < .77f ? "参   /   千刃乱舞"
                          : u < 1    ? "終   /   神  断"
                                     : "全 敵  殲 滅";
    label(chapter, 800, 830, 34, brass, 0);
    meter(0, 802, 1600, 3, u, brass, 1);
    return;
  }
  if (g->phase == 8) {
    DrawRectangle(0, 0, 1600, 80, dusk);
    DrawRectangle(0, 745, 1600, 155, dusk);
    label("乱 入     /     王 座 簒 奪", 800, 15, 36, brass, 0);
    label(TextFormat("ミラーフレイバー が %s を葬った", godname(g->stage)), 800,
          768, 34, ink, 0);
    label("新たな邪神を討て     /     撃破報酬  +80 G    魔力 +35%", 800, 825,
          23, sea, 0);
    meter(0, 743, 1600, 3, g->death / 1.8f, brass, 1);
    return;
  }
  if (g->phase != 0 && g->phase != 2 && g->phase != 3)
    return;
  const char *hero = g->hero.kind == 7   ? "双剣士"
                     : g->hero.kind == 8 ? "月詠の魔女"
                                         : "聖騎士";
  vitality(32, 352, hero, &g->hero, sea);
  vitality(1216, 352, "聖晶核", &g->core, brass);
  const char *boss = g->god.kind == 4 ? "ミラーフレイバー" : godname(g->stage);
  const char *title =
      g->mirror ? "鏡界  %02d 戦   /   %s" : "第 %02d 戦   /   %s";
  vitality(461, 678, TextFormat(title, g->stage, boss), &g->god, ruby);
  if (g->phase == 3) {
    plaque(588, 156, 424, 70);
    gem(621, 191, 8, brass);
    gem(979, 191, 8, brass);
    label("邪 神 討 伐", 800, 168, 40, brass, 0);
    if (g->raid == 3)
      label("簒奪者撃破    +80 G    魔力 +35%", 800, 236, 22, brass, 0);
    return;
  }
  if (g->practice) {
    plaque(32, 244, 346, 143);
    label("鏡の稽古場    /    百の魔術", 49, 258, 21, brass, -1);
    label("左右  技変更     上下  10技移動", 49, 293, 19, ink, -1);
    label("ENTER  再開     ESC  終了", 49, 323, 19, ink, -1);
    label(TextFormat("被弾  %d 回", g->hits), 49, 352, 19, sea, -1);
  }
  oath_panel(g);
  if (g->timer > 0 || g->practice) {
    plaque(1174, 103, 394, 110);
    label(TextFormat("%03d   /   %s", g->spell, g->title), 1191, 113, 22, brass,
          -1);
    label(g->hint, 1191, 148, 19, ink, -1);
    static const char *checks[] = {"",
                                   "最後は移動を止める",
                                   "最後は移動キーを押す",
                                   "最後は照準を術者の逆へ",
                                   "最後は術者を狙う",
                                   "開始位置から6m離れる",
                                   "残り0.38秒でSPACE",
                                   "最後はRの聖域内へ",
                                   "最後は攻撃ボタンを離す",
                                   "術者に右クリック",
                                   "最後は聖晶核に照準",
                                   "最後は左右の反対側へ",
                                   "最後は開始位置に戻る"};
    int required = 0;
    float due = 99;
    for (int j = 0; j < 72; j++) {
      Effect e = g->fx[j];
      if (e.kind >= 28 && e.kind <= 30 && e.life > 0 && e.life < due) {
        due = e.life;
        required = e.kind;
      }
    }
    const char *rule = required == 28   ? "金の内側で待つ"
                       : required == 29 ? "紫をSPACEで横切る"
                       : required == 30 ? "緑に照準を合わせて攻撃"
                                        : checks[g->condition];
    label(rule, 1191, 176, 18, g->condition && !g->met ? brass : sea, -1);
    label(TextFormat("%.2f", g->timer), 1551, 177, 17, ink, 1);
    meter(1174, 209, 394, 4, g->timer / fmaxf(.01f, g->span), sea, 1);
  }
  if (g->god.kind == 4 && g->phase == 2) {
    plaque(32, 113, 435, 108);
    label("金は中へ  /  紫は回避で横切る", 48, 126, 21, ink, -1);
    label("緑は狙って攻撃  /  青は老化", 48, 155, 20, sea, -1);
    label("ENTER    戦闘開始", 48, 183, 23, brass, -1);
  } else if (g->phase == 2) {
    plaque(32, 113, 404, 70);
    label(g->road == 6 ? "聖域で聖晶核を修復して守れ"
                       : "防衛塔を配置して聖晶核を守れ",
          234, 120, 20, ink, 0);
    label("ENTER    戦闘開始", 234, 146, 24, brass, 0);
  } else if (g->warn > 0 && g->god.kind != 4 && g->timer > 0) {
    label(warning(g), 1350, 224, 20, ruby, 0);
  } else if (g->warn > 0 && g->timer <= 0) {
    DrawRectangle(1220, 102, 258, 38, dusk);
    label(warning(g), 1349, 108, 21, ruby, 0);
    meter(1220, 137, 258, 3, g->warn / (g->god.kind == 4 ? 2.f : 1.45f), ruby,
          1);
  }
  if (g->phase == 0) {
    invasion(g);
    for (int i = 0; i < 48; i++)
      if (g->mob[i].kind != 9 && g->mob[i].tier == 2 && g->mob[i].hp > 0) {
        plaque(32, 166, 392, 65);
        label(g->slayer ? "結界貫通中    /    ゴッドスライサー"
                        : "結界  75%軽減   /   金輪の眷属を倒せ",
              48, 185, 20, brass, -1);
        break;
      }
  }
  if (g->phase == 0 && g->combo > 1 && g->streak > 0) {
    DrawRectangle(32, 103, 177, 46, dusk);
    label(TextFormat("%d  COMBO", g->combo), 46, 110, 25, brass, -1);
    meter(32, 146, 177, 3, g->streak / 2.f, brass, 1);
  }
  if (g->hero.slow > 0) {
    plaque(1220, 258, 354, 55);
    label(TextFormat("老化  %.1f 秒   SPACE で解除", g->hero.slow), 1236, 271,
          22, sea, -1);
  }
  if (g->slayer) {
    Color c = g->judgment ? brass : mist;
    plaque(32, 704, 418, 75);
    gem(54, 726, 9, c);
    label(TextFormat("ゴッドスライサー   +%d", g->slayer), 76, 711, 22, c, -1);
    label(g->judgment < 0 ? "時空停止   /   神断発動"
          : g->judgment   ? "G  神断   /   全敵一撃必殺"
                          : "次戦で再装填",
          49, 747, 19, c, -1);
    if (g->discovery > 0) {
      plaque(32, 249, 395, 81);
      label("伝説の遺物を獲得", 50, 258, 19, ink, -1);
      label("ゴッドスライサー", 50, 284, 29, brass, -1);
      meter(32, 327, 395, 3, g->discovery / 4.f, brass, 1);
    }
  }
  skills(g);
  construction(g, aim);
  DrawRectangle(0, 865, 1600, 35, dusk);
  label("WASD  移動      左長押し  連撃", 32, 871, 18, mist, -1);
  label(autoaim ? "F  自動照準 ON" : "F  自動照準 OFF", 363, 871, 18,
        autoaim ? sea : mist, -1);
  label(g->practice ? "ESC  稽古を終える" : "TAB  遺物一覧      ESC  一時停止",
        800, 871, 18, mist, 0);
  label(g->road == 6 ? "R  聖域   /   自身を回復し、近くの聖晶核を修復"
                     : "1 / 2 / 3  塔を選択      E  カーソル位置に建設・強化",
        1568, 871, 18, mist, 1);
}
