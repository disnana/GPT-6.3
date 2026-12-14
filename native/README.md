# STARFALL / ARMADA　ネイティブ移植版

![ネイティブ版の母港](../docs/native-home.jpg)

Linux x86-64 向け試作。C11、Vulkan、SDL2、FreeType と、静的リンクした Rust で動く。起動時のネットワーク接続は不要。Godot 版とセーブ領域を分離している。

## 起動

Debian 13 または Ubuntu 24.04 で Vulkan 対応ドライバーを用意し、リポジトリ直下から実行する。

```sh
sudo apt-get install build-essential pkg-config rustc libsdl2-dev libvulkan-dev libfreetype-dev glslang-tools
cd native
make -j4 check
./starfall
```

実行時は作業ディレクトリに Pilot.otf と4個の .spv ファイルが必要。F11 で全画面切替。初期設定は 1280×720、120 FPS 上限。対応環境は4倍 MSAA。軽量化するには `STARFALL_MSAA=1 ./starfall` で起動する。

## 最初の任務

Enter を2回押すと「蒼海の救難信号」に出撃する。L で自動操縦を有効にすると、救命ポッドを優先して接近する。36 m 以内で回収。3基を救助し、残る敵を僚機と倒そう。敵を追う間は左クリックで射撃し、熱量が100に達する前に指を離す。任務達成後に「母港へ戻る」を選び、格納庫で新しい機体や発電機を購入する。

![追尾視点](../docs/native-pursuit.jpg)

| 操作 | 機能 |
|---|---|
| マウス移動、矢印 | 旋回と上下操作 |
| W/S、A/D、左Shift | 加減速、横移動、ブースト |
| 左クリックまたは F、Tab、Space | 射撃、目標切替、押している間追尾 |
| L、I | 自動操縦、慣性飛行。手動の慣性飛行では速度と機首を別々に操作できる |
| V、M | 操縦席と追尾視点、レーダーの距離 |
| T、J | 均等・推進・冷却・防壁の優先先変更、40 ENで緊急給電 |
| Y、G | 僚機2機の陣形、編隊ワープ。3秒以内の再操作で帰還 |
| H | 35 ENで高速航行、再操作で中断 |
| Esc、右クリック | 一時停止、メニューに戻る |

低温潜航は自動操縦を切り、減速後に慣性飛行と冷却優先を組み合わせる。速度35 m/s未満、熱量15未満、射撃停止で発電が止まり、215 mより遠い敵の追跡をかわせる。母船防衛時はその敵が母船に向かう。重装の敵は無傷で5秒経つと防壁を再生する。防壁が消えた直後に125 mまで接近すると追撃に有利。

![操縦席](../docs/native-battle.jpg)

「残光の迎撃戦」は13機の撃破、「母船防衛線」は母船を守りながら11機の撃破を目指す。作戦成功時は契約料と撃破報酬を受領。全機共通の発電機は3段階まで強化できる。機体、所持金、達成数、強化、設定は SDL_GetPrefPath の Starfall/Native/pilot.dat に保存する。

## 開発と試験

- main.c と menu.c が入力と画面遷移を担当。star.h が sim.rs と共有する C ABI。シミュレーションは1ステップ最大1/120秒。field.c と ship.c は機体を投影し、奥から順に描画する。gpu.c は空と描画バッチを Vulkan に送る。音楽と効果音は audio.c で合成する。
- `make check` は Rust の単体試験と C 経由の自動操縦、報酬、購入、セーブと再読込をテストする。実際のプロフィールは使用しない。
- `./starfall --capture` は Vulkan ウィンドウを開き、出撃から報告まで6枚の PPM を作業ディレクトリに出力する。CI では Xvfb とソフトウェア Vulkan を使う。
- 日本語文言変更後は fonts-noto-cjk と fontTools を用意し `python3 font.py` を実行する。ライセンスは [NOTICE.txt](../NOTICE.txt) を参照。
- タッチイベントでは左右のドラッグと画面下部の操作列を使用。iOS アプリ化、Windows 用移植、Godot 版の交易・装備一式・大艦隊・ボスは未対応。
