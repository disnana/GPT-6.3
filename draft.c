#include "game.h"

extern void label(const char *s, float x, float y, float size, Color c,
                  int align);

static const Color gold = {248, 202, 124, 255}, paper = {249, 244, 231, 255},
                   silver = {183, 200, 220, 255}, night = {8, 14, 29, 255},
                   aqua = {98, 245, 222, 255};
static const struct {
  const char *name, *effect;
} items[12] = {{"断罪の剣", "英雄の攻撃力 +32%"},
               {"刻の砂時計", "通常攻撃の速度 +25%"},
               {"緋色の聖杯", "眷属撃破で英雄の HP +2.5"},
               {"不滅の大盾", "英雄と聖晶核の最大 HP +50"},
               {"氷華の槍", "固有技に減速を付与・半径 +1"},
               {"雷帝の印", "通常攻撃に連鎖雷を追加・威力 +20"},
               {"黎明の金貨", "眷属撃破で獲得金 +3 G"},
               {"天守の冠", "防衛塔の攻撃力 +45%"},
               {"月詠の雫", "眷属撃破で奥義のゲージ +2"},
               {"星辰の羅針盤", "奥義の威力 +100"},
               {"風切の翼", "回避時に範囲攻撃・威力 +60"},
               {"巡礼の靴", "回避の再使用速度 +30%"}};
static const struct {
  Color tint;
  const char *name, *bonus;
} bonds[6] = {{{255, 114, 130, 255}, "紅蓮", "連撃の 3 撃ごとに威力 2 倍"},
              {{107, 242, 187, 255}, "再生", "眷属撃破で聖晶核の HP +2"},
              {{113, 210, 255, 255}, "霜雷", "減速中の眷属への威力 1.8 倍"},
              {{253, 199, 99, 255}, "黄金", "防衛塔の威力 1.5 倍"},
              {{192, 156, 255, 255}, "星界", "奥義の半径 2 倍"},
              {{128, 243, 250, 255}, "疾風", "回避時に英雄の HP +8"}};

static void facet(Vector2 a, Vector2 b, Vector2 c, Color col) {
  if ((b.x - a.x) * (c.y - a.y) > (b.y - a.y) * (c.x - a.x))
    DrawTriangle(a, c, b, col);
  else
    DrawTriangle(a, b, c, col);
}
static void lozenge(float x, float y, float w, float h, Color c) {
  Vector2 top = {x, y - h}, bot = {x, y + h};
  facet(top, (Vector2){x - w, y}, bot, c);
  facet(top, (Vector2){x + w, y}, bot, ColorBrightness(c, -.28f));
}
static void dial(float x, float y, float r, float width, Color c) {
  DrawRing((Vector2){x, y}, r - width, r, 0, 360, 72, c);
}
static Vector2 radial(float x, float y, float a, float r) {
  return (Vector2){x + cosf(a) * r, y + sinf(a) * r};
}
static void crest(float x, float y, float scale, int id) {
  Color c = bonds[id / 2].tint, shade = ColorBrightness(c, -.46f);
#define P(a, b) ((Vector2){x + (a) * scale, y + (b) * scale})
#define T(a, b, d, e, f, h, k) facet(P(a, b), P(d, e), P(f, h), k)
#define L(a, b, d, e, w, k) DrawLineEx(P(a, b), P(d, e), (w) * scale, k)
#define D(a, b, w, h, k)                                                       \
  lozenge(x + (a) * scale, y + (b) * scale, (w) * scale, (h) * scale, k)
  for (int s = -1; s <= 1; s += 2) {
    Color side = s < 0 ? paper : c;
    switch (id) {
    case 0:
      T(0, -65, s * 13, -33, 0, 24, side);
      T(s * 13, -33, s * 10, 24, 0, 24, s < 0 ? c : shade);
      L(s * 37, 9, s * 28, 24, 5, gold);
      L(s * 28, 24, 0, 29, 7, gold);
      L(0, 25, 0, 54, 7, gold);
      D(0, 56, 8, 10, c);
      D(0, 25, 10, 14, c);
      break;
    case 1:
      L(-39, s * 49, 39, s * 49, 7, gold);
      L(-32, s * 40, 32, s * 40, 3, c);
      for (int j = -1; j <= 1; j += 2) {
        L(j * 30, s * 39, j * 26, s * 24, 3, c);
        L(j * 26, s * 24, 0, 0, 3, c);
      }
      T(-22, -27, 22, -27, 0, -4, c);
      T(-25, 37, 25, 37, 0, 18, gold);
      L(0, -9, 0, 25, 2, paper);
      break;
    case 2:
      T(0, 17, s * 39, -25, 0, -25, side);
      T(s * 39, -25, s * 27, 10, 0, 17, shade);
      L(0, 17, 0, 45, 8, gold);
      T(0, 32, s * 35, 51, 0, 51, gold);
      L(-42, -25, 42, -25, 5, gold);
      D(0, -49, 9, 15, c);
      D(0, -6, 7, 12, gold);
      break;
    case 3:
      T(0, -52, s * 46, -34, 0, 60, side);
      T(s * 46, -34, s * 32, 26, 0, 60, shade);
      T(0, -42, s * 34, -28, 0, 44, night);
      D(0, -6, 11, 26, gold);
      L(s * 40, -31, 0, -47, 3, gold);
      break;
    case 4:
      T(0, -67, s * 22, -8, 0, 8, side);
      T(s * 22, -8, s * 8, -1, s * 40, 10, shade);
      L(0, 6, 0, 63, 6, gold);
      L(s * 33, -23, 0, 14, 4, c);
      D(0, 14, 10, 11, paper);
      break;
    case 5:
      T(s * 32, -s * 59, -s * 29, s * 7, s * 6, s * 7, side);
      T(s * 32, -s * 59, s * 6, s * 7, -s * 6, -s * 7, c);
      D(s * 42, -s * 3, 6, 13, gold);
      break;
    case 6:
      dial(x, y, 51 * scale, 6 * scale, gold);
      dial(x, y, 42 * scale, 2 * scale, c);
      D(0, 0, 23, 36, c);
      D(0, 0, 12, 21, night);
      D(s * 32, 0, 4, 9, paper);
      break;
    case 7:
      T(0, 23, s * 55, -36, s * 37, 23, c);
      T(0, 23, s * 24, 23, 0, -56, side);
      L(0, 34, s * 37, 34, 7, gold);
      D(s * 53, -36, 6, 9, paper);
      D(0, 5, 9, 12, night);
      break;
    case 8:
      T(0, -62, s * 37, 5, 0, 47, side);
      T(s * 37, 5, s * 28, 36, 0, 47, shade);
      D(0, 10, 18, 27, night);
      D(0, 10, 7, 14, gold);
      D(s * 42, -31, 5, 11, paper);
      break;
    case 9:
      for (int j = 0; j < 4; j++) {
        float a = j * PI * .5f;
        facet(radial(x, y, a, 63 * scale),
              radial(x, y, a + s * PI * .25f, 19 * scale), P(0, 0), side);
        facet(radial(x, y, a + PI * .25f, 47 * scale),
              radial(x, y, a + PI * .25f + s * .5f, 14 * scale), P(0, 0), gold);
      }
      D(0, 0, 11, 15, night);
      D(0, 0, 6, 10, gold);
      break;
    case 10:
      for (int j = 0; j < 4; j++) {
        T(s * 6, j * 13, s * (63 - j * 8), -49 + j * 24, s * 14, 8 + j * 13,
          j % 2 ? shade : side);
      }
      D(0, 12, 8, 31, gold);
      break;
    case 11:
      T(-23, -37, 11, -37, -10, 31, side);
      T(-23, -37, -10, 31, -29, 31, shade);
      T(-30, 31, -10, 8, 38, 31, c);
      L(-32, 40, 37, 40, 6, gold);
      for (int j = 0; j < 3; j++)
        T(0, -23 + j * 9, 46 - j * 8, -55 + j * 20, 6, -15 + j * 9,
          j == 1 ? shade : c);
      break;
    }
    if (id == 11)
      break;
  }
#undef P
#undef T
#undef L
#undef D
}

static void heading(const char *title, const char *sub) {
  DrawRectangle(0, 0, 1600, 900, (Color){3, 7, 18, 213});
  for (int s = -1; s <= 1; s += 2) {
    DrawLineEx((Vector2){800 + s * 205, 78}, (Vector2){800 + s * 604, 78}, 1,
               Fade(gold, .62f));
    lozenge(800 + s * 205, 78, 7, 7, gold);
    lozenge(800 + s * 604, 78, 18, 3, gold);
  }
  label(title, 800, 44, 50, paper, 0);
  label(sub, 800, 115, 22, gold, 0);
}
static void icon(int x, int y, int id, float t, int focus) {
  Color c = bonds[id / 2].tint;
  DrawCircleGradient(x, y, 138, Fade(c, focus ? .36f : .21f), Fade(c, 0));
  dial(x, y, 100, 1, Fade(gold, .57f));
  dial(x, y, 85, 2, Fade(c, .43f));
  for (int i = 0; i < 48; i++) {
    float a = i * PI / 24 + t * .12f;
    DrawLineEx(radial(x, y, a, 89), radial(x, y, a, i % 3 ? 93 : 98), 1.6f,
               i % 3 ? Fade(c, .5f) : gold);
    if (i % 6 == 0) {
      facet(radial(x, y, a - .054f, 102), radial(x, y, a + .054f, 102),
            radial(x, y, a, 122), gold);
      Vector2 p = radial(x, y, a, 112);
      lozenge(p.x, p.y, 3, 3, paper);
    }
  }
  crest(x, y + 3 * sinf(t * 2 + id), 1, id);
}

static void card(Game *g, int i, int x, int y, float time, int hover) {
  int id = g->offers[i], pair = id / 2, owned = g->relic[id],
      linked = g->relic[id ^ 1] > 0;
  Color tint = bonds[pair].tint,
        edge = hover ? gold : (Color){157, 132, 93, 255};
  DrawRectangle(x - 194, y + 8, 388, 555, (Color){0, 0, 5, 130});
  DrawRectangleGradientV(x - 190, y, 380, 550,
                         ColorLerp(night, tint, hover ? .23f : .11f), night);
  DrawRectangleLinesEx((Rectangle){x - 190, y, 380, 550}, hover ? 3 : 1.5f,
                       edge);
  DrawRectangleLinesEx((Rectangle){x - 182, y + 8, 364, 534}, 1,
                       Fade(edge, .5f));
  for (int s = -1; s <= 1; s += 2) {
    for (int j = -1; j <= 1; j += 2) {
      int a = x + 182 * s, b = y + 275 + 267 * j;
      facet((Vector2){a, b}, (Vector2){a - s * 25, b}, (Vector2){a, b - j * 25},
            edge);
      lozenge(a - s * 9, b - j * 9, 3, 3, night);
    }
    DrawLineEx((Vector2){x + s * 30, y + 36}, (Vector2){x + s * 125, y + 36}, 1,
               edge);
    lozenge(x + s * 125, y + 36, 9, 3, edge);
  }
  lozenge(x, y + 36, 22, 22, hover ? gold : edge);
  label(TextFormat("%d", i + 1), x, y + 21, 23, night, 0);
  icon(x, y + 185, id, time, hover);
  label(items[id].name, x, y + 310, 35, paper, 0);
  label(items[id].effect, x, y + 363, 21, tint, 0);
  label(owned ? TextFormat("所持 %d  +  1", owned) : "新規獲得", x, y + 400, 18,
        gold, 0);
  DrawRectangle(x - 171, y + 440, 342, 90,
                Fade(linked ? aqua : silver, linked ? .14f : .07f));
  DrawRectangle(x - 171, y + 440, 342, 2, linked ? aqua : Fade(edge, .6f));
  label(linked ? (owned ? "共鳴中" : "共鳴発動") : "共鳴条件", x - 156, y + 451,
        18, linked ? aqua : gold, -1);
  label(items[id ^ 1].name, x + 156, y + 451, 18, paper, 1);
  label(bonds[pair].bonus, x, y + 487, 20, linked ? aqua : silver, 0);
}

int draft(Game *g, Vector2 mouse, float time) {
  heading(
      "聖遺物の選択",
      TextFormat("第 %02d 戦    /    残り %d 枚    /    対の遺物を揃えると共鳴",
                 g->stage, g->picks));
  int clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT), choice = 0;
  for (int i = 0; i < 3; i++) {
    int x = 800 + (i - 1) * 410;
    int hover =
        CheckCollisionPointRec(mouse, (Rectangle){x - 190, 175, 380, 562});
    card(g, i, x, hover ? 175 : 187, time, hover);
    if (hover && clicked)
      choice = i + 1;
  }
  Rectangle button = {629, 766, 342, 60};
  int over = g->reroll && CheckCollisionPointRec(mouse, button);
  Color c = g->reroll ? gold : silver;
  DrawRectangleRec(button, over ? gold : night);
  DrawRectangleLinesEx(button, 1.5f, c);
  label(g->reroll ? "R    無料で引き直す   1 / 1" : "R    引き直し済み", 800,
        780, 23, over ? night : c, 0);
  label(
      "1  /  2  /  3    またはクリックで選択                  ESC    一時停止",
      800, 850, 20, silver, 0);
  return over && clicked ? 4 : choice;
}

void collection(Game *g) {
  int total = 0, active = 0;
  for (int i = 0; i < 12; i++)
    total += g->relic[i];
  for (int i = 0; i < 12; i += 2)
    active += g->relic[i] && g->relic[i + 1];
  heading("聖遺物一覧",
          TextFormat(
              "所持 %d 枚      /      共鳴 %d 組      /      効果は 1 枚あたり",
              total, active));
  for (int j = 0; j < 6; j++) {
    int y = 167 + j * 108, linked = g->relic[2 * j] && g->relic[2 * j + 1];
    Color c = bonds[j].tint;
    DrawRectangle(86, y, 1428, 99, ColorLerp(night, c, linked ? .14f : .045f));
    DrawRectangle(86, y, 4, 99, c);
    for (int k = 0; k < 2; k++) {
      int id = 2 * j + k, x = 103 + k * 482, n = g->relic[id];
      dial(x + 45, y + 50, 38, 1, Fade(c, .65f));
      crest(x + 45, y + 50, .46f, id);
      label(items[id].name, x + 100, y + 14, 25, n ? paper : silver, -1);
      label(TextFormat("x %d", n), x + 438, y + 15, 23, n ? c : silver, 1);
      label(items[id].effect, x + 100, y + 54, 19, n ? c : silver, -1);
      DrawRectangle(x + 457, y + 16, 1, 67, Fade(c, .38f));
    }
    lozenge(1089, y + 30, 8, 12, linked ? aqua : silver);
    label(bonds[j].name, 1110, y + 14, 24, c, -1);
    label(linked ? "共鳴中" : "未共鳴", 1480, y + 16, 21,
          linked ? aqua : silver, 1);
    label(bonds[j].bonus, 1081, y + 54, 21, linked ? paper : silver, -1);
  }
  label(g->slayer ? TextFormat("ゴッドスライサー   +%d     /     結界貫通     "
                               "G   神断   全敵一撃必殺       TAB  戻る",
                               g->slayer)
                  : "TAB    戻る",
        800, 844, 22, gold, 0);
}
