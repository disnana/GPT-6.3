# STARFALL / ARMADA　PC ネイティブ版

![母港](../docs/native-home.jpg)

Windows x64 と Linux x86-64 向けのオフライン宇宙フライトアクション。C11、Rust、SDL2、FreeType、Vulkan を使用。Godot のインストールは不要です。**以前の操縦士を引き継ぐ場合は、初回起動の前に下記の移行を行ってください。**

## 準備

Vulkan 対応のグラフィックスドライバーを導入し、starfall ブランチのリポジトリ直下で作業します。GitHub Actions の Godot 用配布物と、このディレクトリで作る実行ファイルは別です。

### Windows

[MSYS2](https://www.msys2.org/) の **UCRT64** シェルで実行します。実行時もこのシェルを使うと SDL2 や FreeType の DLL を参照できます。

```sh
pacman -S --needed make mingw-w64-ucrt-x86_64-{gcc,pkgconf,rust,SDL2,freetype,vulkan-headers,vulkan-loader,glslang}
cd native
make -j4 check
```

### Linux

Ubuntu 24.04 / Debian 13 の例です。

```sh
sudo apt-get install build-essential pkg-config rustc libsdl2-dev libvulkan-dev libfreetype-dev glslang-tools
cd native
make -j4 check
```

### Godot からの引き継ぎ（任意）

ゲームを終了してから、該当する OS のコマンドを一度だけ実行します。入力ファイルは読み取り専用で開きます。移植版の pilot.dat が既にあると移行を中止します。

```sh
# Windows / UCRT64
./starfall.exe --import-godot "$APPDATA/Godot/app_userdata/Starfall/pilot.cfg"
# Linux
./starfall --import-godot "$HOME/.local/share/godot/app_userdata/Starfall/pilot.cfg"
```

所持金、信用、難易度別記録、契約、所有機、僚機の装備と出撃指定、母船、強化、寄港地、納品回数、言語などを変換します。音量や感度は設定の段階に丸め、FXAA は MSAA 2x に置換します。内部解像度倍率、モバイル設定、旧 best は引き継ぎません。以後は SDL_GetPrefPath の Starfall/Native/pilot.dat に独立して保存します。

## 起動と最初の仕事

native 内で Windows は `./starfall.exe`、Linux は `./starfall` を実行します。同じ作業ディレクトリの Pilot.otf と4個の .spv が必要です。

Enter を2回押すと「蒼海の救難信号」に出撃します。L で自動操縦を入れ、救難艇に36 mまで接近して3基を回収します。敵を追う間は左クリックで射撃し、熱量が100に達する前に指を離しましょう。帰港後は格納庫で機体を購入するか、E で発電機を強化できます。

![追尾視点](../docs/native-pursuit.jpg)

出撃画面で左右を押して通常任務、無限戦、討伐連戦、軌道戦役を選びます。討伐連戦では IRIS、MOLOCH、ZENITH の間で一時強化を選択。戦役では救助、護衛、旗艦突入を攻略します。

| 母港のキー | できること |
|---|---|
| K | 難易度と傭兵契約を選択 |
| L | 艦隊編成。N で募集、Tab で変更箇所を選択、Space で出撃指定、O で母船を配備 |
| A / S / D（編成中） | 全機出撃、全機待機、先頭2機のみ出撃。最大120機 |
| E | 共有装備と発電機を強化 |
| M | 交易所。上下で行先、左右で数量、Enter で仕入れ。出撃後は P で寄港して納品 |
| F2 / F3 / F11 | 環境設定、日本語と英語の切替、全画面切替 |

[艦隊編成](../docs/native-fleet.jpg) ・ [交易所](../docs/native-market.jpg) ・ [討伐連戦](../docs/native-hunt.jpg) ・ [大艦隊](../docs/native-armada.jpg) ・ [環境設定](../docs/native-settings.jpg)

## 飛行中のキー

| 操作 | 機能 |
|---|---|
| マウス移動、矢印 | 旋回と上下操作 |
| W/S、A/D、左 Shift | 加減速、横移動、ブースト。A または D を素早く2回押すと緊急回避 |
| Q/E、Page Up/Down | ロール、上下移動 |
| L、C、X | 自動操縦、慣性飛行、反転 |
| 左クリックまたは F、Tab、Space | 射撃、目標切替、押している間追尾 |
| 1〜4、I、Alt + 1〜4 | 装備切替、連動射撃、連動する装備を個別に指定 |
| 中クリックまたは N | 長押しで複数目標をロックし、離して発射 |
| U、R、B | 機体スキル、連鎖放電、セラフコア覚醒 |
| V、M | 追尾・操縦席・近接視点、レーダーを300/600/1200 mまたはオフに変更 |
| F9 | 撮影用の周回カメラ。HUD を隠したまま操縦でき、再入力または V で通常視点に戻る |
| T、J | 均等・推進・冷却・防壁の優先先変更、緊急給電 |
| Y、Z | 陣形変更、僚機への指示 |
| G | 編隊ワープ。3秒以内の再操作で帰還 |
| H | 35 ENで高速航行。0.7秒の準備中に被弾すると中断。再入力で中止 |
| P、O | ステーションへの誘導、支援母船に帰艦 |
| Esc、右クリック | 一時停止、メニューに戻る |

![操縦席](../docs/native-battle.jpg)

## 計測と開発

![撮影用カメラ](../docs/native-orbit.jpg)

- `./starfall --trailer` は3宙域を巡る自動飛行を周回カメラで再生します。Esc で終了します。セーブへの書き込みや動画の自動保存は行いません。

- `./starfall --bench` と `./starfall --fleet-bench` は2560×1440で僚機2機と120機をそれぞれ計測します。Windows では starfall.exe を指定します。標準はウォームアップ60フレーム、計測1200フレーム。引数で1〜1200フレームを指定できます。実際の描画領域が異なると中止します。平均 FPS と遅い側の99パーセンタイルのフレーム時間を出力します。RX 6800 XT で平均100 FPS以上が目標です。
- F2 で垂直同期、上限 FPS、MSAA、星雲の品質、発光、揺れなどを調整できます。GPU が非対応の MSAA 倍率は下げて描画します。
- `make check` は Rust 単体試験と C 経由の進行・取引・保存・移行試験を実行します。`./starfall --capture` は Vulkan で自動出撃し、母港から戦果報告、英語表示、大艦隊まで15枚の PPM を作業ディレクトリに出力します。いずれも普段のセーブを使いません。
- 日本語文言変更後は fonts-noto-cjk と fontTools を用意し `python3 font.py` を実行します。[フォントのライセンス](../NOTICE.txt)
- 機体造形、描画、音声、戦闘の数値や敵の出現条件は独自実装です。Godot 固有の FSR・FXAA、独立した内部解像度倍率は未移植です。
