#include "game.h"

static const Color ink = {9, 14, 31, 255}, gold = {250, 202, 121, 255},
                   pearl = {255, 247, 227, 255}, frost = {179, 203, 226, 255};
typedef struct {
  const char *name, *gift, *price;
  Color tint;
} Road;
static const Road roads[] = {{"", "", "", {0}},
                             {"血の月",
                              "通常攻撃の威力  1.6 倍",
                              "英雄の被ダメージ  1.35 倍",
                              {255, 97, 113, 255}},
                             {"凍れる刻",
                              "全ての眷属の移動速度  -35%",
                              "回避の再使用時間  1.6 倍",
                              {108, 218, 255, 255}},
                             {"黄金の群れ",
                              "眷属撃破で獲得する金貨  2 倍",
                              "一群ごとの眷属  +2 体",
                              {255, 190, 77, 255}},
                             {"雷の聖域",
                              "防衛塔の威力  1.6 倍",
                              "固有技の再使用時間  1.5 倍",
                              {193, 147, 255, 255}},
                             {"星の雨",
                              "奥義のゲージが毎秒  +4",
                              "2.5 秒ごとに戦場のどこかに隕石",
                              {116, 149, 255, 255}},
                             {"沈黙の庭",
                              "英雄と聖晶核の HP を即時  +60",
                              "防衛塔の建設・強化が不可",
                              {115, 245, 188, 255}}};

const char *road_name(int id) {
  return id > 0 && id <= 6 ? roads[id].name : "";
}

static void gem(float x, float y, float w, float h, Color c) {
  Vector2 a = {x, y - h}, b = {x, y + h};
  DrawTriangle(a, (Vector2){x - w, y}, b, c);
  DrawTriangle(a, b, (Vector2){x + w, y}, ColorBrightness(c, -.32f));
}

static Vector2 orbit(Vector2 p, float a, float r) {
  return (Vector2){p.x + r * cosf(a), p.y + r * sinf(a)};
}

// The emblem floats over the horizon, inside the brass astrolabe.
static void emblem(Vector2 p, int id, float t, Color c) {
  float x = p.x, y = p.y;
  switch (id) {
  case 1:
    DrawCircleV(p, 58, c);
    DrawCircleV((Vector2){x + 15, y - 13}, 49, ink);
    DrawRing(p, 57, 58, 0, 360, 64, pearl);
    gem(x + 13, y - 8, 15, 30, c);
    gem(x + 13, y - 8, 6, 19, pearl);
    break;
  case 2:
    for (int i = 0; i < 6; i++) {
      float a = t * .18f + i * PI / 3;
      DrawLineEx(p, orbit(p, a, 64), 5, c);
      for (int s = -1; s <= 1; s += 2)
        DrawLineEx(orbit(p, a, 31), orbit(p, a + s * .34f, 52), 4, pearl);
      Vector2 v = orbit(p, a, 64);
      DrawPoly(v, 6, 6, 0, pearl);
    }
    DrawPoly(p, 6, 22, t * 10, c);
    DrawPoly(p, 6, 14, t * 10, ink);
    break;
  case 3:
    for (int i = -1; i <= 1; i++) {
      Vector2 q = {x + i * 41, y + (i ? 18 : -22)};
      float r = i ? 24 : 37;
      DrawCircleV(q, r, ink);
      DrawRing(q, r - 4, r, 0, 360, 40, c);
      DrawRing(q, r - 9, r - 8, 0, 360, 40, gold);
      gem(q.x, q.y, r * .33f, r * .63f, pearl);
    }
    break;
  case 4:
    for (int s = -1; s <= 1; s += 2) {
      float a = x + 48 * s;
      DrawRectangle(a - 7, y - 12, 14, 55, ColorBrightness(c, -.4f));
      gem(a, y - 12, 10, 23, c);
      DrawRectangle(a - 1, y, 2, 32, pearl);
    }
    DrawTriangle((Vector2){x + 22, y - 67}, (Vector2){x - 34, y + 7},
                 (Vector2){x + 4, y + 7}, c);
    DrawTriangle((Vector2){x - 4, y - 7}, (Vector2){x - 22, y + 67},
                 (Vector2){x + 34, y - 7}, pearl);
    break;
  case 5:
    for (int i = -1; i <= 1; i++) {
      float a = x + i * 38 - 17, b = y + (i ? 3 : 31);
      DrawTriangle((Vector2){a + 42, b - 77}, (Vector2){a - 9, b - 3},
                   (Vector2){a + 8, b + 4}, c);
      gem(a, b, 10, 18, pearl);
      gem(a, b, 20, 5, pearl);
    }
    break;
  case 6:
    for (int i = -2; i <= 2; i++) {
      float a = -PI / 2 + i * .62f;
      Vector2 stem = {x, y + 32};
      Vector2 tip = orbit(stem, a, 90 - i * i * 6);
      Vector2 l = orbit(stem, a - .37f, 44), r = orbit(stem, a + .37f, 44);
      DrawTriangle(tip, l, stem, ColorBrightness(c, -.4f));
      DrawTriangle(tip, stem, r, c);
    }
    gem(x, y + 20, 11, 30, pearl);
    break;
  }
}

static void horizon(int x, int y, int id, float t, int hover) {
  Color c = roads[id].tint;
  Vector2 p = {x, y};
  DrawRectangleGradientV(x - 262, y - 126, 524, 247, ink,
                         ColorLerp(ink, c, .39f));
  DrawCircleGradient(x, y, 120, Fade(c, hover ? .7f : .5f), Fade(c, 0));
  for (int i = 0; i < 58; i++) {
    float k = (i * 71 + id * 13) % 507 - 253;
    float h = (i * i * 47 + 31 * id) % 194 - 114;
    float glow = .56f + .41f * sinf(t * 2 + i * 23);
    gem(x + k, y + h, 1.6f, i % 5 ? 2 : 5, Fade(pearl, glow));
  }
  for (int s = -1; s <= 1; s += 2) {
    for (int i = 0; i < 8; i++) {
      int a = x + s * (112 + i * 20);
      int h = y + 67 - ((id + 17 * i) * 13) % 69;
      Color stone = ColorLerp(ink, c, i % 3 * .066f);
      DrawRectangle(a - 10, h, 20, y + 121 - h, stone);
      gem(a, h, 10, i % 3 ? 20 : 54, stone);
      for (int j = 0; j < 3; j++)
        gem(a, h + 20 + j * 13, 1.7f, 4, Fade(gold, .75f));
    }
    for (int i = 0; i < 6; i++)
      DrawRectangle(x + (s < 0 ? -262 : 39 + 14 * i), y + 113 - 5 * i,
                    223 - 14 * i, 8, ink);
  }
  DrawRing(p, 85, 86, 0, 360, 96, Fade(pearl, .53f));
  DrawRing(p, 102, 104, 0, 360, 96, gold);
  for (int i = 0; i < 48; i++) {
    float a = i * PI / 24 + t * .13f;
    DrawLineEx(orbit(p, a, 89), orbit(p, a, i % 4 ? 94 : 100), 1.8f, gold);
  }
  emblem((Vector2){x, y + sinf(2 * t) * 3}, id, t, c);
}

int routes(Game *g, Vector2 mouse, float t) {
  DrawRectangle(0, 0, 1600, 900, (Color){3, 6, 16, 219});
  for (int s = -1; s <= 1; s += 2) {
    DrawLine(800 + s * 176, 75, 800 + s * 564, 75, Fade(gold, .6f));
    gem(800 + s * 176, 75, 8, 8, gold);
    gem(800 + s * 564, 75, 17, 3, gold);
  }
  label("運命の岐路", 800, 40, 51, pearl, 0);
  label(TextFormat("第 %02d 戦    /    選んだ道の効果は次の一戦のみ",
                   g->stage + 1),
        800, 115, 23, gold, 0);
  int answer = 0;
  for (int i = 0; i < 2; i++) {
    int x = 500 + 600 * i, id = g->roads[i];
    if (id < 1 || id > 6)
      continue;
    const Road *road = &roads[id];
    bool hover =
        CheckCollisionPointRec(mouse, (Rectangle){x - 278, 178, 556, 602});
    int y = hover ? 178 : 188;
    Color border = hover ? gold : ColorLerp(ink, gold, .56f);
    DrawRectangle(x - 278, y, 556, 592, ink);
    DrawRectangleLinesEx((Rectangle){x - 278, y, 556, 592}, hover ? 3 : 1.5f,
                         border);
    DrawRectangleLinesEx((Rectangle){x - 271, y + 7, 542, 578}, 1,
                         Fade(border, .55f));
    horizon(x, y + 142, id, t, hover);
    DrawRectangle(x - 262, y + 263, 524, 1, border);
    gem(x, y + 263, 11, 11, gold);
    label(road->name, x, y + 276, 38, road->tint, 0);
    for (int j = 0; j < 2; j++) {
      int b = y + 342 + j * 71;
      Color c = j ? (Color){255, 152, 144, 255} : (Color){121, 239, 199, 255};
      DrawRectangle(x - 251, b, 502, 62, Fade(c, .085f));
      DrawRectangle(x - 251, b, 3, 62, c);
      label(j ? "代償" : "恩恵", x - 229, b + 16, 21, c, -1);
      label(j ? road->price : road->gift, x - 153, b + 16, 21, pearl, -1);
    }
    DrawRectangle(x - 225, y + 499, 450, 64, hover ? gold : Fade(gold, .1f));
    DrawRectangleLinesEx((Rectangle){x - 225, y + 499, 450, 64}, 1, border);
    label(TextFormat("%d     この道を進む", i + 1), x, y + 513, 26,
          hover ? ink : gold, 0);
    if (IsKeyPressed(KEY_ONE + i) ||
        (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
      answer = i + 1;
  }
  label("1  /  2    またはクリックで選択                  ESC    一時停止", 800,
        834, 21, frost, 0);
  return answer;
}
