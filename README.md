# VESPER • The Sunken Choir

![夜の聖堂で指揮者と交戦するゲーム内映像](docs/conductor.jpg)

黄昏の聖堂を舞台にした、一人称の空中魔法アクション。鐘を守り、機械天使の指揮者を倒す。オフライン1人用。Godot 4.7.2 / Forward+ / Vulkan。ゲーム内表記は英語。

## Windowsで遊ぶ

[Actions](https://github.com/disnana/GPT-6.3/actions/workflows/build.yml) の成功した実行から Vesper-Windows-x64 を入手し、全て展開して Vesper.exe を起動。Vesper.pck は隣に置く。Enter で5章のキャンペーン、E で続く限り挑む無限戦。最初の起動ではシェーダーの準備に時間がかかる場合があります。

| 操作 | 効果 |
|---|---|
| タイトルで Tab | 標準の Dawn、突進回復が速い Gale、体力と威力が高い Bastion を選ぶ |
| WASD、マウス | 移動、視点 |
| C または Ctrl → Space | スライドから速度を保ったジャンプ。Space 長押しで浮上し着地で回復 |
| 右クリック または Shift | 視線方向へ突進。2回分まで蓄積し、突進中は無敵 |
| Q | 残響線を消費して最後の突進の出発点へ戻る。攻撃との二択 |
| 左クリック長押し | 連続詠唱 |
| 1、2、3 またはホイール | 炎、氷、雷を切り替え |
| Esc | 中断・再開。中断中 R で再挑戦、Q でタイトル |
| F11、F12 | 全画面、表示を隠して写真保存 |
| タイトル・中断中に G、M、V、± | 描画倍率、音量、視点の傾き・反動、感度 |

**最初の一手**　敵の横をすり抜け、振り返って金の軌跡を撃つ。4.2秒以内なら軌跡に沿って連続起爆し、ダッシュの半回分が戻る。撃破から3秒以内に次を倒すと倍率が上がる。撃破時は体力とダッシュも少し回復する。赤い敵弾に向かって突進すると、近くの敵に弾き返せる。

同じ敵に3.2秒以内に別の属性を重ねる。炎と氷なら蒸気が近くの自分も打ち上げる。氷と雷なら近接する敵を伝って凍結させる。炎と雷なら広範囲に爆発。地面に残した術式にも別属性を重ねられる。足元で発動して高所に飛び上がろう。

1. First Light で属性連携を試す。
2. The High Road では5個の門を順に通過して敵を倒す。門を通るたび飛行資源が全回復。
3. Hold the Bell では中央の鐘を防衛する。鐘を狙う赤い弾に注意。
4. Counterpoint は属性連携を3回以上成功させて敵を全滅させる。
5. The Conductor で扇状の攻撃をかわしながら指揮者と護衛を倒す。

章の間に1で威力、2で突進回復、3で最大体力を強化。勝敗画面の R で再挑戦。設定・最高得点・写真は Windows の %APPDATA%\Godot\app_userdata\Vesper に保存。

## ビルドと検証

Godot 4.7.2 Standard と同版のエクスポートテンプレートを用意。Godot を PATH に追加するか GODOT に実行ファイルのパスを設定して build.cmd または bash tools/build.sh を実行。出力先は build ディレクトリ。Linux 配布物は chmod +x Vesper.x86_64 後に起動。

```sh
godot --headless --import
godot --headless --script tools/check.gd
godot --headless --fixed-fps 30 -- --test
godot --rendering-driver vulkan --resolution 2560x1440 -- --benchmark
godot --rendering-driver vulkan --write-movie reel.avi --fixed-fps 24 --quit-after 336 -- --trailer
bash tools/trailer.sh reel.avi Vesper.mp4
```

--test は照準と門への移動を補助して5章を進める回帰試験。実際のマウス操作の難易度や性能は測らない。--trailer は撮影用のカメラ制御を含む。仕上げには FFmpeg（drawtext、libx264）、Liberation Serif、DejaVu Sans を使用。

Benchmark.cmd でWQHD、描画倍率100%、垂直同期なしの自動走行を開始。40秒のゲーム内時間のうち冒頭4秒を除く描画フレーム間隔から平均FPSと99パーセンタイルを算出。結果は画面と設定フォルダ内の benchmark.txt に出力。実際の出力解像度とアダプターを確認すること。RX 6800 XTでの目標は平均100 FPS以上。CPU、ドライバー、録画の有無でも変動する。GPU単体の所要時間ではない。

[設計と参考資料](DESIGN.md) ・ [使用ライセンス](NOTICE.txt)
