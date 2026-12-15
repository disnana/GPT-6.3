#include "app.h"
#include <stdio.h>

#define PAPER 0xeeffffff
#define DIM 0xadc6d9ff
#define GOLD 0xffc478ff
#define CYAN 0x77f5eeff
#define INK 0x071526ea

typedef struct {
    const char *name, *help;
    int min, max;
} Setting;
static const Setting controls[] = {
    {"操縦モード", "リアルでは慣性で移動。C でダンパー切替、CTRL で制動、S で逆噴射。", 0, 1},
    {"視点", "V で順に切替。F5 追尾、F6 操縦席、F7 近接、F8 枠なし、F9 周回。", 0, 3},
    {"描画スタイル", "クラシック、リアル3D、シネマから選択。シネマでは質感と光の表現を強化します。", 0, 2},
    {"垂直視野角", "広げるほど周囲が見えますが、遠くの目標は小さく映ります。", 0, 6},
    {"マウス感度", "値を上げると小さなマウス操作で大きく旋回します。", 1, 10},
    {"レーダー", "飛行中は M で探知範囲を切り替えられます。", 0, 3},
    {"全体音量", "警告音を含むすべての音量を調整します。", 0, 10},
    {"音楽", "航行中や戦闘中に流れる音楽の音量です。", 0, 10},
    {"効果音", "エンジンや戦闘、操作時の音量です。", 0, 10},
    {"垂直同期", "モニターの更新に合わせて画面のずれを抑えます。", 0, 1},
    {"フレーム上限", "垂直同期によって実際の上限が下がる場合があります。", 0, 8},
    {"アンチエイリアス", "機体の輪郭を滑らかにします。負荷が高いときは倍率を下げてください。", 0, 2},
    {"星雲の描画品質", "星空の描画負荷を調整します。フレームが落ちるときは低をお試しください。", 0, 2},
    {"発光効果", "エンジンや光のにじみの強さを調整します。", 0, 6},
    {"カメラの揺れ", "画面の揺れを抑えても操縦感度は変わりません。", 0, 10},
    {"読み込み範囲", "機体の細部と船内データの先読み範囲です。敵を探知できる距離は変わりません。", 0, 3},
    {"画質調整", "自動では目標FPSを優先し、指定した画質を上限に描画負荷を調整します。", 0, 1},
    {"建物・船内", "港の建物、外壁、船内設備の立体表現を切り替えます。", 0, 1},
    {"操縦席の任務表示", "F6 の操縦席で任務情報を手元に移します。F1 で手元 HUD を開閉できます。", 0, 1},
};
enum { PRELOAD = 15, ADAPTIVE = 16, STRUCTURES = 17, WRIST_MISSION = 18, EXIT_ROW = 19 };
static const int fps[] = {60, 120, 240, 0, 30, 90, 100, 144, 165};
static const int order[] = {4, 0, 5, 6, 1, 7, 8, 2, 3};
static int *field(Profile *p, int i) {
    int *values[] = {&p->realistic, &p->view,     &p->detailed,   &p->fov,          &p->sensitivity,
                     &p->range,     &p->volume,   &p->music,      &p->effects,      &p->vsync,
                     &p->limit,     &p->aa,       &p->quality,    &p->glow,         &p->motion,
                     &p->preload,   &p->adaptive, &p->structures, &p->wrist_mission};
    return values[i];
}
static const char *display(int i, int n, char *s) {
    switch (i) {
    case 0:
        return english ? (n ? "Real" : "Arcade") : (n ? "リアル" : "アーケード");
    case 1:
        return english ? (const char *[]){"Chase", "Cockpit", "Close", "Frameless"}[n]
                       : (const char *[]){"追尾視点", "操縦席", "近接視点", "フレームなし"}[n];
    case 2:
        return english ? (const char *[]){"Classic", "Realistic 3D", "Cinematic"}[n]
                       : (const char *[]){"クラシック", "リアル3D", "シネマ"}[n];
    case 3:
        return (const char *[]){"48°", "54°", "60°", "63.3°", "70°", "78°", "86°"}[n];
    case 4:
        snprintf(s, 32, "%d / 10", n);
        break;
    case 5:
        return (const char *[]){"300 m", "600 m", "1200 m", "オフ"}[n];
    case 9:
        return n ? "オン" : "オフ";
    case 10:
        if (!fps[n])
            return "無制限";
        snprintf(s, 32, "%d FPS", fps[n]);
        break;
    case 11:
        return (const char *[]){"オフ", "MSAA 2x", "MSAA 4x"}[n];
    case WRIST_MISSION:
        return english ? (n ? "Wrist HUD" : "Forward HUD") : (n ? "手元 HUD" : "前方 HUD");
    case STRUCTURES:
        return english ? (n ? "Detailed" : "Simple") : (n ? "精密" : "簡易");
    case PRELOAD:
        return english ? (const char *[]){"Near", "Standard", "Far", "Maximum"}[n]
                       : (const char *[]){"近距離", "標準", "遠距離", "最大"}[n];
    case ADAPTIVE:
        return english ? (n ? "Adaptive" : "Fixed") : (n ? "自動" : "固定");
    case 12:
        return (const char *[]){"低", "中", "高"}[n];
    default:
        snprintf(s, 32, "%d%%", n * (i == 13 ? 25 : 10));
        break;
    }
    return s;
}
static int position(int i, int n) {
    if (i == 10)
        for (int j = 0; j < 9; j++)
            if (order[j] == n)
                return j;
    return n;
}
static void select_row(App *a, int row) {
    if (row != a->row) {
        a->row = row;
        if (!a->preview)
            audio_event(0);
    }
}
static void adjust(App *a, int delta) {
    int i = a->row;
    const Setting *c = &controls[i];
    int *ptr = field(&a->p, i);
    int n = position(i, *ptr);
    int target = SDL_clamp(n + delta, c->min, c->max);
    if (target == n)
        return;
    *ptr = i == 10 ? order[target] : target;
    if (i == 1 && a->flight_settings)
        a->front_view = a->aft_view = a->cinematic = a->free_look = false;
    save_profile(a);
    if (!a->preview)
        audio_event(1);
}
// Keep public row indices stable even when adding controls below the two columns.
static int next_row(int i, int delta) {
    static const int sequence[] = {
        0,  1,  2,        STRUCTURES,    3,       4, 5, 6, 7, 8, PRELOAD, 9, 10, 11, 12,
        13, 14, ADAPTIVE, WRIST_MISSION, EXIT_ROW};
    for (int j = 0; j <= EXIT_ROW; j++)
        if (sequence[j] == i)
            return sequence[(j + delta + EXIT_ROW + 1) % (EXIT_ROW + 1)];
    return 0;
}
void options_key(App *a, SDL_Keycode key) {
    int i = a->row;
    switch (key) {
    case SDLK_UP:
    case SDLK_w:
        select_row(a, next_row(i, -1));
        break;
    case SDLK_DOWN:
    case SDLK_s:
        select_row(a, next_row(i, 1));
        break;
    case SDLK_PAGEUP:
    case SDLK_PAGEDOWN:
    case SDLK_TAB:
        if (i == STRUCTURES || i == 2)
            select_row(a, i == 2 ? STRUCTURES : 0);
        else if (i == PRELOAD || i == ADAPTIVE)
            select_row(a, i == PRELOAD ? ADAPTIVE : PRELOAD);
        else
            select_row(a, i >= WRIST_MISSION ? 0 : i < 3 ? (i + 1) % 3 : i < 9 ? i + 6 : i - 6);
        break;
    case SDLK_HOME:
        select_row(a, 0);
        break;
    case SDLK_END:
        select_row(a, EXIT_ROW);
        break;
    case SDLK_LEFT:
    case SDLK_RIGHT:
        if (i != EXIT_ROW)
            adjust(a, key == SDLK_LEFT ? -1 : 1);
        break;
    case SDLK_RETURN:
    case SDLK_SPACE:
    case SDLK_KP_ENTER:
        if (i == EXIT_ROW)
            back(a);
        else
            adjust(a, position(i, *field(&a->p, i)) == controls[i].max ? -controls[i].max : 1);
        break;
    }
}
static void centered(float x, float y, float n, Color c, const char *s) {
    text(x - measure(n, s) * .5f, y, n, c, s);
}
static void heading(const char *title, const char *subtitle, bool selected) {
    box(0, 0, 1600, 900, 0x021020b8);
    box(96, 65, 5, 67, CYAN);
    text(122, 58, 43, PAPER, title);
    text(123, 115, 17, CYAN, subtitle);
    box(1314, 69, 190, 60, selected ? 0x1a5266ff : INK);
    centered(1409, 85, 22, selected ? PAPER : CYAN, "ESC     戻る");
}
// Drawing and pointer hit testing share the same tile geometry.
static SDL_Rect tile(int i) {
    if (i == WRIST_MISSION)
        return (SDL_Rect){96, 709, 1408, 50};
    if (i < 3 || i == STRUCTURES)
        return (SDL_Rect){96 + (i == STRUCTURES ? 3 : i) * 356, 164, 340, 112};
    int column = i >= PRELOAD ? i - PRELOAD : (i - 3) / 6;
    int row = i >= PRELOAD ? 6 : (i - 3) % 6;
    return (SDL_Rect){96 + 717 * column, 324 + 55 * row, 691, 50};
}
static int control_left(SDL_Rect r, int i) { return i < 3 || i == STRUCTURES ? r.x + 35 : r.x + r.w - 286; }
static const char *top_label(const App *a, int i) {
    if (i == WRIST_MISSION && english)
        return "Cockpit mission display";
    if (i == STRUCTURES && english)
        return "Architecture";
    if (i == 12 && a->p.adaptive)
        return english ? "Quality ceiling" : "画質上限";
    if (i == PRELOAD && english)
        return "Load range";
    if (i == ADAPTIVE && english)
        return "Quality control";
    static const char *const names[] = {"Flight model", "Camera", "Rendering", "Vertical FOV"};
    return english && i < 4 ? names[i] : controls[i].name;
}
static const char *hint(const App *a) {
    int i = a->row;
    if (i == WRIST_MISSION && english)
        return "Move mission details to your wrist in the F6 cockpit view. Press F1 to toggle the wrist HUD.";
    if (i == EXIT_ROW)
        return english ? "Return to the previous screen." : "前の画面に戻ります。";
    if (i == STRUCTURES && english)
        return "Choose simple or detailed ship interiors and station architecture.";
    if (i == PRELOAD && english)
        return "Controls ship detail and interior caching distance. Enemy detection is unchanged.";
    if (i == ADAPTIVE || (i == 12 && a->p.adaptive))
        return english ? "Adaptive rendering prioritizes the FPS target, up to the selected quality ceiling."
                       : controls[ADAPTIVE].help;
    if (i == 0 && !a->p.realistic)
        return english ? "Arcade maintains cruise speed. Press C to drift, S to slow down."
                       : "アーケードは巡航速度を維持します。C で慣性飛行、S で減速。";
    static const char *const tips[] = {
        "Real preserves momentum. C toggles dampers. Hold CTRL to brake or S for reverse thrust.",
        "V cycles views. F5 chase, F6 cockpit, F7 close, F8 frameless. F9 orbits your ship.",
        "Choose Classic, Realistic 3D or Cinematic. Cinematic enhances materials and lighting.",
        "A wider vertical field of view shows more of the sky but makes distant targets smaller."};
    return english && i < 4 ? tips[i] : controls[i].help;
}
void options_draw(App *a) {
    heading("環境設定", a->save_error ? "保存に失敗しました" : "変更は自動保存されます", a->row == EXIT_ROW);
    for (int i = 0; i < EXIT_ROW; i++) {
        SDL_Rect r = tile(i);
        const Setting *c = &controls[i];
        int value = *field(&a->p, i), pos = position(i, value);
        bool active = a->row == i, featured = i < 3 || i == STRUCTURES;
        int x = r.x, y = r.y;
        box(x, y, r.w, r.h, active ? 0x124360fc : INK);
        if (active)
            box(x, y, 4, r.h, CYAN);
        if (i == 3 || i == 9)
            text(x, y - 36, 18, GOLD,
                 i == 3 ? (english ? "Controls and sound" : "操作と音量") : "映像と演出");
        text(x + 23, y + (featured ? 13 : 10), featured ? 19 : 20, active ? CYAN : PAPER, top_label(a, i));
        int left = control_left(r, i), right = x + r.w - 35;
        int baseline = y + (featured ? 46 : 7);
        char tmp[32];
        centered((left + right) * .5f, baseline, featured ? 29 : 21, GOLD, display(i, value, tmp));
        centered(left, baseline, 24, pos == c->min ? 0x557a90ff : CYAN, "<");
        centered(right, baseline, 24, pos == c->max ? 0x557a90ff : CYAN, ">");
        int count = c->max - c->min + 1;
        float step = (right - left - 52.f) / count;
        for (int j = 0; j < count; j++)
            box(left + 26 + j * step, y + r.h - 10, step - 3, 3, j <= pos - c->min ? CYAN : 0x395273ff);
    }
    box(96, 774, 1408, 58, INK);
    text(122, 788, 21, PAPER, hint(a));
    text(99, 849, 19, CYAN,
         english
             ? "UP / DOWN    Select      LEFT / RIGHT    Adjust      TAB    Switch column      F3    "
               "Language      F11    Fullscreen"
             : "上下   選択        左右   調整        TAB   列を切替        F3   言語        F11   全画面");
}

typedef struct {
    const char *key, *action, *hint;
} Note;
static const char *const chapters[] = {"操縦と航法", "戦闘と僚機", "傭兵生活"};
static const Note manual[3][8] = {
    {{"マウス / 矢印", "機首を動かす", "中ボタンを押してドラッグで旋回維持。離すと中立。"},
     {"W / S", "加速・減速", "F6 → F4 で下を向き、操縦桿・推力レバーを左ドラッグ。"},
     {"A / D", "横移動", "同じキーを素早く2回押すと横へ緊急回避。"},
     {"左 SHIFT", "ブースト", "速度を一気に上げて追手を振り切ります。"},
     {"L / SPACE", "自動操縦・追尾", "L で自動操縦を切替。SPACE は押している間だけ追尾。"},
     {"C / X", "慣性飛行・反転", "C で機首と進路を分離。X で背後の敵に向き直ります。"},
     {"G / H", "ワープ・超光速", "G は3秒以内に再入力で帰還。H で超光速を起動・解除。"},
     {"V / M", "視点・レーダー", "操縦席で周囲を確認し、索敵範囲を選びます。"}},
    {{"TAB", "目標切替", "救難艇も選べます。接近して回収してください。"},
     {"左クリック / F", "射撃", "熱量が上限に達する前に射撃を止めて冷却。"},
     {"0 / 1 ～ 4", "装備切替", "0 で装備切替と個別射撃を切替。個別射撃は同時押し可。"},
     {"I / ALT + 1 ～ 4", "連動射撃", "I で連動を切替。ALT と数字で連動する装備を指定。"},
     {"N", "一斉射撃", "長押しでロックし、離して発射。"},
     {"U / R / B", "特殊能力", "U は機体スキル、R は連鎖放電、B はセラフコア覚醒。"},
     {"Y / Z", "編隊指揮", "Y で陣形を変更。Z で僚機に指示を出します。"},
     {"T / J", "電力配分", "T で優先先を選び、J で40 ENを緊急給電。"}},
    {{"K", "傭兵契約", "母港で難易度と契約を選択。依頼主ごとに信頼を積みます。"},
     {"L", "艦隊編成", "B で一括雇用、Tab で自動編成。O で母船を配備。"},
     {"E", "装備強化", "母港で恒久強化を購入。機体を替えても効果が残ります。"},
     {"M", "交易所", "母港で荷物を仕入れ、出撃先の HAVEN で納品。"},
     {"P / O", "寄港・帰艦", "飛行中に P で HAVEN、O で支援母船に誘導。"},
     {"左右", "作戦切替", "出撃画面で通常、無限戦、ボス連戦、戦役を選択。"},
     {"F2 / F11", "環境設定・全画面", "感度、音量、描画品質を環境設定から変更できます。"},
     {"ESC", "一時停止", "飛行中に停止。メニューでは前の画面に戻ります。"}}};
void guide_draw(App *a) {
    heading("操縦ガイド", "飛行前に覚えておきたい操作", false);
    for (int j = 0; j < 3; j++) {
        float x = 96 + 473 * j;
        box(x, 169, 462, 57, j == a->row ? 0x165570ff : INK);
        centered(x + 231, 182, 23, j == a->row ? CYAN : DIM, chapters[j]);
        if (j == a->row)
            box(x, 223, 462, 3, CYAN);
    }
    for (int i = 0; i < 8; i++) {
        float y = 248 + 66 * i;
        const Note *n = &manual[a->row][i];
        if (a->row == 0) {
            static const Note jp[] = {
                {"W / S / CTRL", "推進・逆噴射・制動",
                 "リアルでは操作を離しても慣性で進みます。CTRL 長押しで制動。"},
                {"C / X", "慣性制御・反転", "C でダンパーを切替。X で背後の敵に向き直ります。"},
                {"V / F5 ～ F9 / M", "視点・レーダー",
                 "V で順送り。F5 追尾、F6 操縦席、F7 近接、F8 枠なし、F9 周回。M で索敵。"}};
            static const Note en[] = {
                {"W / S / CTRL", "Thrust / reverse / brake",
                 "Real flight keeps momentum after release. Hold CTRL to brake."},
                {"C / X", "Dampers / flip", "C toggles inertial dampers. X turns to face pursuers."},
                {"V / F5 - F9 / M", "Camera / radar",
                 "V cycles. F5 chase, F6 cockpit, F7 close, F8 frameless, F9 orbit. M radar."}};
            const Note *m = english ? en : jp;
            if (a->p.realistic && i == 1)
                n = &m[0];
            if (a->p.realistic && i == 5)
                n = &m[1];
            if (i == 7)
                n = &m[2];
            static const Note dodge[] = {{"A A / D D    , / .", "緊急回避",
                                          "白い印が金色になった瞬間に回避。成功すると1.5秒間連射が加速。"},
                                         {"A A / D D    , / .", "Evade",
                                          "Dodge as white chevrons turn gold for 1.5 s of faster fire."}};
            if (i == 2)
                n = &dodge[english];
        }
        static const Note ai[] = {{"L / SPACE / INS", "自動操縦・戦闘AI",
                                   "L は操縦補助、SPACE は追尾。INS で全自動 → 射撃のみ → 解除。"},
                                  {"L / SPACE / INS", "Combat AI",
                                   "L assist, Space track. Insert cycles full AI, fire only, off."}};
        static const Note port[] = {
            {"P / ENTER / O", "港に降りる", "母港は P。F8 で自由航行。W でリングへ進入、Enter で自動着艦。"},
            {"P / ENTER / O", "Visit station",
             "P at home. F8 free flight. W through the ring or Enter to dock."}};
        if (a->row == 0 && i == 4)
            n = &ai[english];
        if (a->row == 2 && i == 4)
            n = &port[english];
        box(96, y, 1408, 62, INK);
        text(122, y + 16, 21, GOLD, n->key);
        text(410, y + 16, 21, CYAN, n->action);
        text(690, y + 17, 20, PAPER, n->hint);
    }
    text(98, 801, 18, PAPER,
         english ? "9   Orders    Backspace   Crew    Home / End   Cameras    F1   Palm    K   Panels    F12 "
                   "  Display"
                 : "9   指示    Backspace   配置    Home / End   視点    F1   手元    K   パネル    "
                   "F12   副画面");
    text(98, 837, 19, CYAN, "左右 / PAGE UP・PAGE DOWN   ページ切替         ENTER   戻る");
}
void guide_key(App *a, SDL_Keycode k) {
    switch (k) {
    case SDLK_LEFT:
    case SDLK_UP:
    case SDLK_PAGEUP:
    case SDLK_w:
        select_row(a, (a->row + 2) % 3);
        break;
    case SDLK_RIGHT:
    case SDLK_DOWN:
    case SDLK_PAGEDOWN:
    case SDLK_s:
    case SDLK_TAB:
        select_row(a, (a->row + 1) % 3);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
        back(a);
        break;
    }
}
void options_tap(App *a, float x, float y, bool press) {
    if (x >= 1314 && x < 1504 && y >= 69 && y < 129) {
        if (a->page == OPTIONS)
            select_row(a, EXIT_ROW);
        if (press)
            back(a);
        return;
    }
    if (x < 96 || x >= 1504)
        return;
    if (a->page == GUIDE) {
        if (press && y >= 169 && y < 226)
            select_row(a, (int)((x - 96) / 473));
        return;
    }
    if (a->page != OPTIONS)
        return;
    for (int i = 0; i < EXIT_ROW; i++) {
        SDL_Rect r = tile(i);
        if (x < r.x || x >= r.x + r.w || y < r.y || y >= r.y + r.h)
            continue;
        select_row(a, i);
        if (!press)
            return;
        float left = control_left(r, i), right = r.x + r.w - 35;
        if (x < left - 35)
            return;
        if (x < left + 26 || x >= right - 26)
            adjust(a, x < left + 26 ? -1 : 1);
        else if (y >= r.y + r.h - 19) {
            const Setting *c = &controls[i];
            int n = c->min + (int)((x - left - 26) * (c->max - c->min + 1) / (right - left - 52));
            adjust(a, n - position(i, *field(&a->p, i)));
        } else
            options_key(a, SDLK_RETURN);
        return;
    }
}

int options_test(void) {
    App a = {.page = OPTIONS, .preview = true};
    a.p.fov = 3;
    a.p.sensitivity = 5;
    options_key(&a, SDLK_RIGHT);
    if (!a.p.realistic)
        return 1;
    options_key(&a, SDLK_TAB);
    for (int n = 0; n < 4; n++) {
        if (a.p.view != n)
            return 1;
        options_key(&a, SDLK_RETURN);
    }
    if (a.p.view)
        return 1;
    options_tap(&a, 1114, 223, true);
    if (a.p.detailed != 1)
        return 1;
    options_key(&a, SDLK_RETURN);
    if (a.p.detailed != 2 || !a.p.realistic)
        return 1;
    options_key(&a, SDLK_RETURN);
    if (a.p.detailed != 0)
        return 1;
    options_key(&a, SDLK_DOWN);
    if (a.row != STRUCTURES)
        return 1;
    options_key(&a, SDLK_DOWN);
    if (a.row != 3)
        return 1;
    options_tap(&a, 722, 372, true);
    if (a.p.fov != 6)
        return 1;
    for (int i = 0; i < EXIT_ROW; i++) {
        SDL_Rect r = tile(i);
        for (int j = 0; j < 12; j++)
            options_tap(&a, r.x + r.w - 34, r.y + 24, true);
        if (position(i, *field(&a.p, i)) != controls[i].max)
            return 1;
        for (int j = 0; j < 12; j++)
            options_key(&a, SDLK_LEFT);
        if (position(i, *field(&a.p, i)) != controls[i].min)
            return 1;
    }
    if (a.p.limit != 4 || a.p.sensitivity != 1)
        return 1;
    a.row = 8;
    options_key(&a, SDLK_DOWN);
    if (a.row != PRELOAD)
        return 1;
    options_key(&a, SDLK_RIGHT);
    options_key(&a, SDLK_TAB);
    options_key(&a, SDLK_RETURN);
    if (a.p.preload != 1 || a.p.adaptive != 1 || a.row != ADAPTIVE)
        return 1;
    options_key(&a, SDLK_DOWN);
    if (a.row != WRIST_MISSION)
        return 1;
    options_key(&a, SDLK_RETURN);
    if (!a.p.wrist_mission)
        return 1;
    options_key(&a, SDLK_DOWN);
    return a.row != EXIT_ROW;
}
