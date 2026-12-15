#include "app.h"
#include "ops.h"

#define L(ja, en) (english ? (en) : (ja))
#define WHITE 0xf1f7ffff
#define ICE 0x7debf9ff
#define GOLD 0xffbf79ff
#define DIM 0xa7bed4ff
#define INK 0x081624ff

enum {
  LEFT = 340,
  TOP = 203,
  STEP = 394,
  PITCH = 173,
  WIDTH = 376,
  HEIGHT = 155,
  FOOT = 763
};
typedef struct {
  const char *name[2], *gain[2], *loss[2];
} Part;

static const Part tuning[3][2] = {
    {{{"瞬発型", "Sprint"},
      {"ブースト回復   +50%", "Boost recovery   +50%"},
      {"発電量   -2 EN/s", "Reactor   -2 EN/s"}},
     {{"巡航型", "Cruise"},
      {"発電量   +2 EN/s", "Reactor   +2 EN/s"},
      {"ブースト回復   -25%", "Boost recovery   -25%"}}},
    {{{"防壁強化", "Barrier"},
      {"防壁強度   +30", "Shield strength   +30"},
      {"冷却速度   -20%", "Cooling   -20%"}},
     {{"放熱板", "Heat sink"},
      {"冷却速度   +40%", "Cooling   +40%"},
      {"防壁強度   -15", "Shield strength   -15"}}},
    {{{"集中型", "Focus"},
      {"自機攻撃力   +24%", "Player damage   +24%"},
      {"僚機攻撃力   -35%", "Wing damage   -35%"}},
     {{"連携型", "Relay"},
      {"僚機攻撃力   +70%", "Wing damage   +70%"},
      {"自機攻撃力   -12%", "Player damage   -12%"}}}};

static void centered(float x, float y, int size, Color ink, const char *s) {
  text(x - measure(size, s) * .5f, y, size, ink, s);
}

static void socket_icon(int row, float x, float y, Color c) {
  if (!row) {
    for (int i = -1; i <= 1; ++i) {
      float tip = y + 12 * i;
      line(x - 17, tip + 6, x, tip - 4, 4, c);
      line(x + 17, tip + 6, x, tip - 4, 4, c);
    }
  } else if (row == 1) {
    line(x - 16, y - 16, x + 16, y - 16, 3, c);
    for (int i = -1; i <= 1; i += 2) {
      line(x + i * 16, y - 16, x + i * 14, y + 7, 3, c);
      line(x + i * 14, y + 7, x, y + 20, 3, c);
    }
    box(x - 2, y - 10, 4, 19, c);
  } else {
    ring(x, y, 13, 3, c);
    disk(x, y, 4, c);
    for (int i = -1; i <= 1; i += 2) {
      line(x + i * 9, y, x + i * 21, y, 3, c);
      line(x, y + i * 9, x, y + i * 21, 3, c);
    }
  }
}

static void choice(const App *a, int row, int col) {
  float x = LEFT + STEP * col, y = TOP + PITCH * row;
  bool selected = a->parts_draft[row] == col;
  bool installed = a->p.parts[a->p.model][row] == col;
  bool focus = selected && a->parts_row == row;
  Color accent = selected ? ICE : DIM;
  const Part *part = col ? &tuning[row][col - 1] : NULL;
  box(x, y, WIDTH, HEIGHT,
      focus      ? 0x1d475aff
      : selected ? 0x143449ff
                 : 0x0d2032ff);
  box(x, y, WIDTH, focus ? 4 : 2, selected ? ICE : 0x385368ff);
  ring(x + 30, y + 37, 10, 2, accent);
  if (selected)
    disk(x + 30, y + 37, 5, ICE);
  text(x + 54, y + 20, 26, WHITE,
       part ? part->name[english] : L("標準型", "Standard"));
  if (installed || selected)
    centered(x + WIDTH - 67, y + 26, 16, installed ? DIM : GOLD,
             installed ? L("装備中", "Installed") : L("変更予定", "Pending"));
  box(x + 22, y + 67, WIDTH - 44, 1, 0x7dbfd645);
  if (part) {
    text(x + 22, y + 79, 20, ICE, part->gain[english]);
    text(x + 22, y + 112, 20, GOLD, part->loss[english]);
  } else {
    text(x + 22, y + 95, 20, DIM, L("性能補正なし", "No modifiers"));
  }
}

void parts_draw(const App *a) {
  static const char *const hulls[] = {"KITE", "SWIFT", "ATLAS", "MIRAGE",
                                      "HELIOS"};
  static const char *const slots[][2] = {
      {"エンジン", "Engine"}, {"装甲", "Armour"}, {"管制", "Control"}};
  static const char *const tags[] = {"01   /   ENG", "02   /   ARM",
                                     "03   /   SYS"};
  int m = a->p.model;
  box(0, 0, 1600, 900, 0x020915f7);
  text(96, 55, 17, ICE, "ARMADA    /    HANGAR");
  text(93, 88, 42, WHITE, L("機体カスタム", "Outfitting"));
  text(96, 151, 19, DIM,
       L("交換は無料です。装備は機体ごとに保存されます。",
         "Free swaps. Each hull keeps its own loadout."));
  glow(1168, 110, 140, 0x449dd635);
  ship(1168, 110, 108, 0, 1.5707963f, 0, (m >= 3 ? m + 2 : m) | 32, 0, a->time);
  text(1270, 74, 17, ICE, L("搭乗機", "Active hull"));
  text(1268, 100, 33, WHITE, hulls[m]);
  for (int r = 0; r < 3; r++) {
    float y = TOP + PITCH * r;
    Color c = a->parts_row == r ? ICE : DIM;
    if (a->parts_row == r)
      box(96, y, 4, HEIGHT, ICE);
    socket_icon(r, 144, y + 76, c);
    text(182, y + 44, 16, c, tags[r]);
    text(181, y + 73, 24, WHITE, slots[r][english]);
    for (int col = 0; col < 3; col++)
      choice(a, r, col);
  }
  box(96, 733, 1408, 1, 0x88eaff60);
  text(96, FOOT + 4, 19, WHITE,
       L("W / S   部位を選ぶ       A / D   パーツを選ぶ",
         "W / S   Select slot       A / D   Select part"));
  text(96, FOOT + 38, 17, DIM,
       L("1 / 2 / 3   直接選択", "1 / 2 / 3   Pick directly"));
  box(940, FOOT, 244, 70, 0x152d43ff);
  centered(1062, FOOT + 21, 20, WHITE, L("ESC   取り消す", "ESC   Cancel"));
  box(1200, FOOT, 304, 70, ICE);
  centered(1352, FOOT + 21, 20, INK, L("ENTER   装備を確定", "ENTER   Apply"));
}

void parts_key(App *a, SDL_Keycode key) {
  int *choice = &a->parts_draft[a->parts_row];
  if (key == SDLK_ESCAPE || key == SDLK_c) {
    a->parts_open = false;
    audio_event(SOUND_RETRACT);
    return;
  }
  if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
    for (int i = 0; i < 3; i++)
      a->p.parts[a->p.model][i] = a->parts_draft[i];
    save_profile(a);
    a->parts_open = false;
    audio_event(SOUND_SEAL);
    notify(a, L("装備を変更しました", "Loadout applied"));
    return;
  }
  if (key == SDLK_UP || key == SDLK_w)
    a->parts_row = (a->parts_row + 2) % 3;
  else if (key == SDLK_DOWN || key == SDLK_s)
    a->parts_row = (a->parts_row + 1) % 3;
  else if (key == SDLK_LEFT || key == SDLK_a)
    *choice = (*choice + 2) % 3;
  else if (key == SDLK_RIGHT || key == SDLK_d)
    *choice = (*choice + 1) % 3;
  else if (key >= SDLK_1 && key <= SDLK_3)
    *choice = key - SDLK_1;
  else
    return;
  audio_event(SOUND_ROCKER);
}

void parts_tap(App *a, float x, float y, bool press) {
  if (y >= TOP && y < TOP + 3 * PITCH && x >= 96 && x < 1504) {
    int row = (int)(y - TOP) / PITCH;
    if (y >= TOP + PITCH * row + HEIGHT)
      return;
    a->parts_row = row;
    if (press && x >= LEFT) {
      int col = (int)(x - LEFT) / STEP;
      if (x < LEFT + col * STEP + WIDTH)
        parts_key(a, SDLK_1 + col);
    }
  } else if (press && y >= FOOT && y < FOOT + 70) {
    if (x >= 940 && x < 1184)
      parts_key(a, SDLK_ESCAPE);
    if (x >= 1200 && x < 1504)
      parts_key(a, SDLK_RETURN);
  }
}
