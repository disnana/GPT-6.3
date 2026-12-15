#include "ops.h"
#include <math.h>
#include <stdio.h>

#define L(j, e) (english ? (e) : (j))
#define PAPER 0xeffaffff
#define ICE 0x76f5eeff
#define MUTED 0xaac5dcff
#define GOLD 0xffc56aff

typedef struct {
    const char *name[2], *effect[2];
} Module;
static const Module catalog[4][4] = {
    {{{"パルス", "Pulse"}, {"連続発射", "Rapid fire"}},
     {{"双星", "Gemini"}, {"近くの別の敵にも反射", "Bounces to another foe"}},
     {{"吸光", "Siphon"}, {"命中時に電力回復", "Restores energy on hit"}},
     {{"彗星", "Comet"}, {"3 EN を消費して威力上昇", "3 EN for extra damage"}}},
    {{{"ランス", "Lance"}, {"直線上の敵を貫通", "Pierces foes in a line"}},
     {{"星環", "Halo"}, {"目標の周囲にもダメージ", "Damages nearby foes"}},
     {{"極光", "Aurora"}, {"単体に大ダメージ・高熱", "Heavy single hit, high heat"}},
     {{"星痕", "Brand"}, {"減速付与・減速中は威力上昇", "Slows, bonus vs slowed foes"}}},
    {{{"ノヴァ", "Nova"}, {"周囲の敵を吸い寄せる", "Pulls foes inward"}},
     {{"氷晶", "Frost"}, {"低速場を展開", "Creates a slowing field"}},
     {{"超新星", "Supernova"}, {"時間差で大爆発", "Delayed detonation"}},
     {{"白夜", "Dawn"}, {"145 m 内の敵を攻撃し押し出す", "145 m   Damage and repel"}}},
    {{{"停滞", "Stasis"}, {"前方の敵を減速", "Slows foes ahead"}},
     {{"月蝕", "Eclipse"}, {"短時間、全周の敵を減速", "Briefly slows nearby foes"}},
     {{"光輪", "Corona"}, {"前方を減速し防壁を回復", "Slows ahead, restores shield"}},
     {{"反響", "Echo"}, {"230 m 範囲攻撃・減速消費で増幅", "230 m   Consume slow for DMG"}}}};
const char *module_name(int slot, int variant) {
    if ((unsigned)slot >= 4 || (unsigned)variant >= 4)
        return "-";
    return catalog[slot][variant].name[english];
}

enum { LEFT = 344, TOP = 196, DX = 296, DY = 145, WIDTH = 284, HEIGHT = 130 };

static void equip(App *a) {
    if (a->p.module[a->cursor] == a->option)
        return;
    a->p.module[a->cursor] = a->option;
    audio_event(SOUND_PANEL);
}
void modules_key(App *a, SDL_Keycode key) {
    if (key == SDLK_i) {
        a->p.linked ^= 1;
        audio_event(SOUND_PANEL);
        return;
    }
    if (key >= SDLK_1 && key <= SDLK_4) {
        link_toggle(a, key - SDLK_1);
        audio_event(SOUND_PANEL);
        return;
    }
    switch (key) {
    case SDLK_UP:
    case SDLK_DOWN:
        a->cursor = (a->cursor + (key == SDLK_UP ? 3 : 1)) % 4;
        a->option = a->p.module[a->cursor];
        break;
    case SDLK_LEFT:
    case SDLK_RIGHT:
        a->option = (a->option + (key == SDLK_LEFT ? 3 : 1)) % 4;
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        equip(a);
        return;
    default:
        return;
    }
    audio_event(0);
}
void modules_tap(App *a, float x, float y) {
    if (((x >= 84 && x < 328) || (x >= 1320 && x < 1520)) && y >= 789 && y < 853) {
        operations_key(a, SDLK_TAB);
        return;
    }
    if (x >= 760 && x <= 1516 && y >= 130 && y < 184) {
        modules_key(a, SDLK_i);
        return;
    }
    if (x >= 84 && x < 328 && y >= TOP && y < TOP + 4 * DY) {
        int slot = (int)(y - TOP) / DY;
        if (y < TOP + slot * DY + HEIGHT) {
            if (x >= 236) {
                modules_key(a, SDLK_1 + slot);
                return;
            }
            a->cursor = slot;
            a->option = a->p.module[slot];
            audio_event(0);
        }
        return;
    }
    if (x < LEFT || x >= LEFT + 4 * DX || y < TOP || y >= TOP + 4 * DY)
        return;
    int slot = (int)(y - TOP) / DY, variant = (int)(x - LEFT) / DX;
    if (x >= LEFT + variant * DX + WIDTH || y >= TOP + slot * DY + HEIGHT)
        return;
    a->cursor = slot;
    a->option = variant;
    equip(a);
}

// Each glyph shares a 72-unit aperture. Keep the silhouettes distinct without
// motion.
static void symbol(float x, float y, int slot, int v, Color c, float phase) {
    Color faint = (c & 0xffffff00u) | 75;
    glow(x, y, 56, (c & 0xffffff00u) | 63);
    ring(x, y, 36, 1.2f, faint);
    if (v == 3 && slot == 0) {
        tri(x - 24, y + 24, x + 16, y - 4, x + 2, y - 16, c);
        disk(x + 11, y - 11, 10, c);
        disk(x + 11, y - 11, 6, PAPER);
        line(x - 25, y + 10, x - 3, y - 12, 2, c);
    } else if (v == 3 && slot == 1) {
        ring(x, y, 19, 2, c);
        for (int i = -1; i <= 1; i += 2) {
            line(x + 10 * i, y, x + 27 * i, y, 3, c);
            line(x, y + 10 * i, x, y + 27 * i, 3, c);
        }
        disk(x, y, 5, PAPER);
    } else if (v == 3 && slot == 2) {
        for (int j = 0; j < 8; ++j) {
            float t = j * .78539816f + phase, u = cosf(t), w = sinf(t);
            line(x + 13 * u, y + 13 * w, x + 26 * u, y + 26 * w, 3, c);
            tri(x + 31 * u, y + 31 * w, x + 21 * u - 5 * w, y + 21 * w + 5 * u, x + 21 * u + 5 * w,
                y + 21 * w - 5 * u, c);
        }
        disk(x, y, 8, PAPER);
    } else if (v == 3) {
        for (int i = -1; i <= 1; i += 2)
            for (int j = 0; j < 2; ++j) {
                float u = x + i * (11 + 11 * j);
                line(u, y - 13 - 6 * j, u + i * 7, y, 3, c);
                line(u, y + 13 + 6 * j, u + i * 7, y, 3, c);
            }
        disk(x, y, 5, PAPER);
    } else if (slot == 0) {
        if (!v) {
            for (int i = -1; i <= 1; i++) {
                float u = x + i * 16;
                line(u - 8, y + 8, u + 8, y - 8, 4, c);
                disk(u + 8, y - 8, 3, PAPER);
            }
        } else if (v == 1) {
            line(x - 24, y + 14, x, y, 3, c);
            line(x, y, x + 8, y - 24, 3, c);
            line(x, y, x + 24, y + 10, 3, c);
            disk(x + 8, y - 24, 4, PAPER);
            disk(x + 24, y + 10, 4, PAPER);
        } else {
            ring(x, y, 18, 2, c);
            tri(x + 5, y - 25, x - 14, y + 4, x + 5, y + 4, c);
            tri(x - 5, y + 25, x + 14, y - 4, x - 5, y - 4, PAPER);
        }
    } else if (slot == 1) {
        if (v == 0) {
            for (int i = -1; i <= 1; i++)
                ring(x + 16 * i, y - 8 * i, 7, 2, c);
            line(x - 31, y + 15.5f, x + 31, y - 15.5f, 2.5f, PAPER);
        } else if (v == 1) {
            for (int i = 0; i < 3; i++)
                ring(x, y, 8 + i * 9, 2, i == 1 ? PAPER : c);
            disk(x, y, 3, PAPER);
        } else {
            for (int i = -1; i <= 1; i++)
                line(x - 22 + 6 * i, y + 21 + 6 * i, x + 22 + 6 * i, y - 21 + 6 * i, i ? 2 : 6,
                     i ? c : PAPER);
        }
    } else if (slot == 2) {
        for (int j = 0; j < 6; j++) {
            float t = j * 1.04719755f + phase, u = cosf(t), w = sinf(t);
            if (!v)
                tri(x + 9 * u, y + 9 * w, x + 28 * u, y + 28 * w, x + 19 * u - 9 * w, y + 19 * w, c);
            else if (v == 1) {
                line(x, y, x + 27 * u, y + 27 * w, 2.5f, c);
                for (int k = -1; k <= 1; k += 2)
                    line(x + 13 * u, y + 13 * w, x + 20 * u - k * 8 * w, y + 20 * w + k * 8 * u, 2, PAPER);
            } else {
                tri(x + 31 * u, y + 31 * w, x + 10 * u - 5 * w, y + 10 * w + 5 * u, x + 10 * u + 5 * w,
                    y + 10 * w - 5 * u, c);
            }
        }
        disk(x, y, v == 2 ? 9 : 5, PAPER);
    } else if (v == 1) {
        ring(x, y, 25, 2, c);
        disk(x, y, 18, c);
        disk(x + 7, y - 5, 16, 0x102337ff);
    } else {
        for (int i = 0; i < 3; i++) {
            float u = x - 25 + i * 12;
            line(u, y - 19, u + 12, y, 3, c);
            line(u + 12, y, u, y + 19, 3, c);
        }
        if (v == 2) {
            line(x + 21, y - 7, x + 21, y + 7, 3, PAPER);
            line(x + 14, y, x + 28, y, 3, PAPER);
        }
    }
}

static void fitted_text(float x, float y, float size, float width, Color c, const char *s) {
    float span = measure(size, s);
    text(x, y, span > width ? size * width / span : size, c, s);
}

void modules_draw(App *a) {
    static const Color tones[] = {ICE, 0x8ac5ffff, 0xc2aeffff, 0x8cf8baff};
    box(0, 0, 1600, 900, 0x030c19a3);
    text(85, 45, 18, ICE, "STARFALL    /    LOADOUT");
    text(84, 78, 44, PAPER, L("装備の組み替え", "Module loadout"));
    text(86, 146, 19, MUTED,
         L("1～4   連動する枠を選択     /     I   単独・連動の切替",
           "1–4   Toggle slots     /     I   Single or linked fire"));
    float heat = link_heat(a, a->p.mask);
    char label[120];
    snprintf(label, sizeof label,
             L("I    連動射撃  %s      /      連動初弾の発熱  +%.1f%%   %s",
               "I    LINK  %s      /      LINKED HEAT  +%.1f%%   %s"),
             a->p.linked ? "ON" : "OFF", heat, heat >= 100 ? L("過熱注意", "OVERHEAT") : "");
    box(760, 130, 756, 54, 0x0b273cfa);
    text(783, 144, 20, heat >= 100 ? 0xff917bff : ICE, label);
    text(LEFT + 2 * DX + 19, 92, 18, ICE, L("装着済み", "Equipped"));
    disk(LEFT + 2 * DX + 3, 105, 6, ICE);
    text(LEFT + 2 * DX + 218, 92, 18, GOLD, L("選択中", "Selected"));
    ring(LEFT + 2 * DX + 202, 105, 6, 2, GOLD);
    for (int r = 0; r < 4; r++) {
        int worn = a->p.module[r];
        Color hue = tones[r];
        float y = TOP + r * DY;
        box(84, y, 244, HEIGHT, 0x051428f7);
        box(84, y, 4, HEIGHT, hue);
        char id[32];
        snprintf(id, sizeof id, "SLOT    0%d", r + 1);
        text(109, y + 21, 18, hue, id);
        fitted_text(103, y + 58, 25, 128, PAPER, module_name(r, worn));
        bool member = a->p.mask & (1 << r);
        box(238, y + 18, 76, 92, member && a->p.linked ? 0x16545bff : 0x14283cff);
        text(254, y + 33, 16, member ? ICE : MUTED, "LINK");
        text(259, y + 63, 17, member ? ICE : MUTED, member ? "ON" : "OFF");
        for (int v = 0; v < 4; v++) {
            float x = LEFT + v * DX;
            bool chosen = r == a->cursor && v == a->option;
            bool fitted = v == worn;
            box(x, y, WIDTH, HEIGHT, chosen ? 0x283447fc : fitted ? 0x103044f7 : 0x081b2df4);
            if (chosen) {
                box(x, y, WIDTH, 3, GOLD);
                box(x, y + HEIGHT - 3, WIDTH, 3, GOLD);
                for (int i = 0; i < 2; i++)
                    box(x + i * (WIDTH - 2), y, 2, HEIGHT, GOLD);
            }
            if (fitted) {
                disk(x + WIDTH - 25, y + 25, 10, ICE);
                line(x + WIDTH - 30, y + 25, x + WIDTH - 26, y + 29, 2.3f, 0x05162cff);
                line(x + WIDTH - 26, y + 29, x + WIDTH - 20, y + 21, 2.3f, 0x05162cff);
            }
            symbol(x + 52, y + 47, r, v, hue, chosen ? a->time * a->p.motion * .055f : 0);
            fitted_text(x + 101, y + 30, 25, WIDTH - 140, chosen ? GOLD : PAPER, module_name(r, v));
            fitted_text(x + 16, y + 91, 18, WIDTH - 32, fitted ? PAPER : MUTED,
                        catalog[r][v].effect[english]);
        }
    }
    box(84, 789, 244, 64, 0x0b273cf7);
    text(107, 806, 20, ICE, L("TAB    装備強化", "TAB    Upgrades"));
    text(369, 808, 19, PAPER,
         L("上下   スロット     左右   装備     ENTER / クリック   装着",
           "Up / Down   Slot     Left / Right   Module     Enter / Click   "
           "Equip"));
    text(1351, 808, 19, ICE, L("ESC    戻る", "ESC    Back"));
}

int modules_test(void) {
    App a = {.preview = true, .op = 4, .column = 1};
    for (int slot = 0; slot < 4; ++slot) {
        for (int v = 0; v < 4; ++v) {
            float x = LEFT + DX * v, y = TOP + DY * slot;
            a.p.module[slot] = (v + 1) % 4;
            modules_tap(&a, x + WIDTH, y + 1);
            modules_tap(&a, x + 1, y + HEIGHT);
            if (a.p.module[slot] != (v + 1) % 4)
                return 1;
            modules_tap(&a, x + WIDTH / 2, y + HEIGHT / 2);
            if (a.p.module[slot] != v || a.cursor != slot || a.option != v)
                return 1;
            modules_key(&a, SDLK_RIGHT);
            if (a.option != (v + 1) % 4 || a.p.module[slot] != v)
                return 1;
            modules_key(&a, SDLK_LEFT);
            if (a.option != v)
                return 1;
        }
    }
    modules_key(&a, SDLK_DOWN);
    modules_key(&a, SDLK_RIGHT);
    modules_key(&a, SDLK_RETURN);
    return a.cursor != 0 || a.p.module[0] != 0 || a.p.module[3] != 3;
}
