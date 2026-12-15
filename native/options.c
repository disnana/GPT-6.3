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
    {"全体音量", "警告音を含むすべての音量を調整します。", 0, 10},
    {"音楽", "航行中や戦闘中に流れる音楽の音量です。", 0, 10},
    {"効果音", "エンジンや戦闘、操作時の音量です。", 0, 10},
    {"視点", "飛行中は V で切り替えられます。", 0, 2},
    {"マウス感度", "値を上げると小さなマウス操作で大きく旋回します。", 1, 10},
    {"レーダー", "飛行中は M で探知範囲を切り替えられます。", 0, 3},
    {"垂直同期", "モニターの更新に合わせて画面のずれを抑えます。", 0, 1},
    {"フレーム上限", "垂直同期によって実際の上限が下がる場合があります。", 0, 8},
    {"アンチエイリアス", "機体の輪郭を滑らかにします。負荷が高いときは倍率を下げてください。", 0, 2},
    {"星雲の描画品質", "星空の描画負荷を調整します。フレームが落ちるときは低をお試しください。", 0, 2},
    {"発光効果", "エンジンや光のにじみの強さを調整します。", 0, 6},
    {"カメラの揺れ", "画面の揺れを抑えても操縦感度は変わりません。", 0, 10},
};
enum { EXIT_ROW = 12 };
static const int fps[] = {60, 120, 240, 0, 30, 90, 100, 144, 165};
static const int order[] = {4, 0, 5, 6, 1, 7, 8, 2, 3};
static int *field(Profile *p, int i) {
    int *values[] = {&p->volume, &p->music, &p->effects, &p->view,    &p->sensitivity, &p->range,
                     &p->vsync,  &p->limit, &p->aa,      &p->quality, &p->glow,        &p->motion};
    return values[i];
}
static const char *display(int i, int n, char *s) {
    switch (i) {
    case 3:
        return (const char *[]){"追尾視点", "操縦席", "近接視点"}[n];
    case 4:
        snprintf(s, 32, "%d / 10", n);
        break;
    case 5:
        return (const char *[]){"300 m", "600 m", "1200 m", "オフ"}[n];
    case 6:
        return n ? "オン" : "オフ";
    case 7:
        if (!fps[n])
            return "無制限";
        snprintf(s, 32, "%d FPS", fps[n]);
        break;
    case 8:
        return (const char *[]){"オフ", "MSAA 2x", "MSAA 4x"}[n];
    case 9:
        return (const char *[]){"低", "中", "高"}[n];
    default:
        snprintf(s, 32, "%d%%", n * (i == 10 ? 25 : 10));
        break;
    }
    return s;
}
static int position(int i, int n) {
    if (i == 7)
        for (int j = 0; j < 9; j++)
            if (order[j] == n)
                return j;
    return n;
}
static void select_row(App *a, int row) {
    if (row != a->row) {
        a->row = row;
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
    *ptr = i == 7 ? order[target] : target;
    save_profile(a);
    audio_event(1);
}
void options_key(App *a, SDL_Keycode key) {
    int i = a->row;
    switch (key) {
    case SDLK_UP:
    case SDLK_w:
        select_row(a, (i + EXIT_ROW) % (EXIT_ROW + 1));
        break;
    case SDLK_DOWN:
    case SDLK_s:
        select_row(a, (i + 1) % (EXIT_ROW + 1));
        break;
    case SDLK_PAGEUP:
    case SDLK_PAGEDOWN:
    case SDLK_TAB:
        select_row(a, i == EXIT_ROW ? 0 : (i + 6) % 12);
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
void options_draw(App *a) {
    heading("環境設定", a->save_error ? "保存に失敗しました" : "変更は自動保存されます", a->row == EXIT_ROW);
    for (int i = 0; i < 12; i++) {
        float x = 96 + (i / 6) * 717, y = 202 + (i % 6) * 82;
        if (i % 6 == 0)
            text(x, 159, 20, GOLD, i ? "映像と演出" : "音量と操縦");
        const Setting *c = &controls[i];
        bool active = a->row == i;
        box(x, y, 691, 74, active ? 0x13435df8 : INK);
        if (active)
            box(x, y, 4, 74, CYAN);
        int value = *field(&a->p, i), pos = position(i, value);
        text(x + 23, y + 20, 22, active ? CYAN : PAPER, c->name);
        char tmp[32];
        centered(x + 532, y + 19, 23, GOLD, display(i, value, tmp));
        centered(x + 404, y + 18, 25, pos == c->min ? 0x54677aff : CYAN, "<");
        centered(x + 650, y + 18, 25, pos == c->max ? 0x54677aff : CYAN, ">");
        int count = c->max - c->min + 1;
        for (int j = 0; j < count; j++)
            box(x + 427 + j * (210.f / count), y + 55, 210.f / count - 3, 3,
                j <= pos - c->min ? CYAN : 0x395273ff);
    }
    box(96, 718, 1408, 64, INK);
    text(122, 735, 21, PAPER, a->row == EXIT_ROW ? "前の画面に戻ります。" : controls[a->row].help);
    text(99, 814, 19, CYAN, "上下   選択        左右   調整        TAB   列を切替        F11   全画面");
}

typedef struct {
    const char *key, *action, *hint;
} Note;
static const char *const chapters[] = {"操縦と航法", "戦闘と僚機", "傭兵生活"};
static const Note manual[3][8] = {
    {{"マウス / 矢印", "機首を動かす", "目標を中央に捉えたら、左クリックで射撃。"},
     {"W / S", "加速・減速", "旋回するときは減速してみましょう。"},
     {"A / D", "横移動", "同じキーを素早く2回押すと横へ緊急回避。"},
     {"左 SHIFT", "ブースト", "速度を一気に上げて追手を振り切ります。"},
     {"L / SPACE", "自動操縦・追尾", "L で自動操縦を切替。SPACE は押している間だけ追尾。"},
     {"C / X", "慣性飛行・反転", "C で機首と進路を分離。X で背後の敵に向き直ります。"},
     {"G / H", "ワープ・超光速", "G は3秒以内に再入力で帰還。H の出力は母港の N で変更。"},
     {"V / M", "視点・レーダー", "操縦席で周囲を確認し、索敵範囲を選びます。"}},
    {{"TAB", "目標切替", "救難艇も選べます。接近して回収してください。"},
     {"左クリック / F", "射撃", "熱量が上限に達する前に射撃を止めて冷却。"},
     {"1 ～ 4", "装備切替", "パルス、ランス、ノヴァ、ステイシスを選択。"},
     {"I / ALT + 1 ～ 4", "連動射撃", "I で連動を切替。ALT と数字で連動する装備を指定。"},
     {"中クリック / N", "一斉射撃", "長押しでロックし、離して発射。"},
     {"U / R / B", "特殊能力", "U は機体スキル、R は連鎖放電、B はセラフコア覚醒。"},
     {"Y / Z", "編隊指揮", "Y で陣形を変更。Z で僚機に指示を出します。"},
     {"T / J", "電力配分", "T で優先先を選び、J で40 ENを緊急給電。"}},
    {{"K", "傭兵契約", "母港で難易度と契約を選択。依頼主ごとに信頼を積みます。"},
     {"L", "艦隊編成", "母港で僚機を選択。N で募集、O で母船を配備。"},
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
        box(96, y, 1408, 62, INK);
        text(122, y + 16, 21, GOLD, n->key);
        text(410, y + 16, 21, CYAN, n->action);
        text(690, y + 17, 20, PAPER, n->hint);
    }
    text(98, 812, 19, CYAN, "左右 / PAGE UP・PAGE DOWN   ページ切替         ENTER   戻る");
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
    if (a->page != OPTIONS || y < 202 || y >= 694)
        return;
    int col = x >= 813, row = (int)((y - 202) / 82);
    float dx = x - 96 - 717 * col;
    if (dx >= 691 || y - 202 - row * 82 >= 74)
        return;
    select_row(a, col * 6 + row);
    if (!press)
        return;
    if (dx >= 427 && dx < 637) {
        const Setting *c = &controls[a->row];
        int n = c->min + (int)((dx - 427) * (c->max - c->min + 1) / 210);
        adjust(a, n - position(a->row, *field(&a->p, a->row)));
    } else if (dx >= 370)
        adjust(a, dx < 427 ? -1 : 1);
}
