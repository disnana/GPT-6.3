#include "game.h"
#include <stddef.h>

extern void label(const char *s, float x, float y, float size, Color c,
                  int align);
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

void hud(Game *g, V aim, int autoaim) {
  if (g->phase != 0 && g->phase != 2 && g->phase != 3)
    return;
  vitality(32, 352, "聖騎士", &g->hero, sea);
  vitality(1216, 352, "聖晶核", &g->core, brass);
  vitality(461, 678,
           duel(g) ? "特別戦   /   ミラーフレイバー"
                   : TextFormat("第 %02d 戦   /   %s", g->stage,
                                g->god.kind == 4 ? "ミラーフレイバー"
                                                 : godname(g->stage)),
           &g->god, ruby);
  if (g->phase == 3) {
    plaque(588, 156, 424, 70);
    gem(621, 191, 8, brass);
    gem(979, 191, 8, brass);
    label("邪 神 討 伐", 800, 168, 40, brass, 0);
    return;
  }
  if (g->god.kind == 4 && g->phase == 2) {
    plaque(32, 113, 435, 108);
    label("赤の後、左右反転した青の時計が発動", 48, 126, 21, ink, -1);
    label("老化で移動速度低下   /   SPACE で解除", 48, 155, 20, sea, -1);
    label("ENTER    戦闘開始", 48, 183, 23, brass, -1);
  } else if (g->phase == 2) {
    plaque(32, 113, 404, 70);
    label("防衛塔を配置して聖晶核を守れ", 234, 120, 20, ink, 0);
    label("ENTER    戦闘開始", 234, 146, 24, brass, 0);
  } else if (g->warn > 0) {
    DrawRectangle(1220, 102, 258, 38, dusk);
    label(g->god.kind == 4
              ? (g->warn > .85f ? "鏡撃   /   赤から青へ" : "老化の刻")
              : "邪神の攻撃予兆",
          1349, 108, 21, ruby, 0);
    meter(1220, 137, 258, 3, g->warn / (g->god.kind == 4 ? 2.f : 1.45f), ruby,
          1);
  }
  if (g->phase == 0)
    for (int i = 0; i < 48; i++)
      if (g->mob[i].tier == 2 && g->mob[i].hp > 0) {
        plaque(32, 166, 392, 65);
        label("結界  75%軽減   /   金輪の眷属を倒せ", 48, 185, 20, brass, -1);
        break;
      }
  if (g->phase == 0 && g->combo > 1 && g->streak > 0) {
    DrawRectangle(32, 103, 177, 46, dusk);
    label(TextFormat("%d  COMBO", g->combo), 46, 110, 25, brass, -1);
    meter(32, 146, 177, 3, g->streak / 2.f, brass, 1);
  }
  if (g->hero.slow > 0) {
    plaque(1220, 155, 354, 55);
    label(TextFormat("老化  %.1f 秒   SPACE で解除", g->hero.slow), 1236, 168,
          22, sea, -1);
  }
  ability(32, 139, "左クリック", "斬撃", 0, 1, sea);
  ability(179, 139, "右クリック", "光槍", g->blast, 1 - g->blast / 3.f, sea);
  ability(326, 139, "SPACE", "回避", g->dash,
          1 - g->dash * (1 + .3f * g->relic[11]) / 2.f, sea);
  float charge = Clamp(g->mana * .01f, 0, 1);
  ability(473, 162, "Q", "星天斬", 0, charge, brass);
  label(TextFormat("%d%%", (int)(charge * 100)), 623, 819, 19,
        charge >= 1 ? brass : mist, 1);
  construction(g, aim);
  DrawRectangle(0, 865, 1600, 35, dusk);
  label("WASD  移動      左長押し  連撃", 32, 871, 18, mist, -1);
  label(autoaim ? "F  自動照準 ON" : "F  自動照準 OFF", 363, 871, 18,
        autoaim ? sea : mist, -1);
  label("TAB  遺物一覧      ESC  一時停止", 800, 871, 18, mist, 0);
  label("1 / 2 / 3  塔を選択      E  カーソル位置に建設・強化", 1568, 871, 18,
        mist, 1);
}
