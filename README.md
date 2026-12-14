# STARFALL / SLIPSTREAM

慣性で宇宙を滑りながら、背後の追手へ機首を向ける。オフライン1人用の3Dフライトアクション。Godot 4.7.2、Forward+、Vulkan。英語UI、キーボードとマウス用。魔法アクション [VESPER](https://github.com/disnana/GPT-6.3/tree/main) は別ブランチで管理している。

## 出撃

[Starfall のビルド一覧](https://github.com/disnana/GPT-6.3/actions/workflows/starfall.yml?query=branch%3Astarfall) の成功した実行から Starfall-Windows-x64 を取得し、フォルダごと展開。Starfall.exe と Starfall.pck を同じ場所に置く。Linux は chmod +x Starfall.x86_64 の後に起動。

タイトル画面で1〜3を選んで Enter。1から順に進めるほか、各宙域から開始可能。E で選んだ宙域の無限戦。

**まずは** 右クリックで敵を追いつつ左クリックで攻撃。追い抜く直前に X で反転すると、進行方向を保ったまま背後へ撃てる。追跡を切り上げて F を押すと金色の目標へ機首が向く。

| キー | 動作 |
|---|---|
| マウス、W/S | 旋回、加速／減速。手を離すと巡航 |
| A/D、Space/C | 左右、上下に平行移動 |
| Q/E | ロール |
| Shift、Ctrl | ブースト、慣性飛行。Ctrl中も平行移動できる |
| X | 0.52秒で180度回頭。再使用まで2.8秒 |
| 左クリック | パルス連射。熱量が上限に達すると冷却待ち |
| Tab、右クリック長押し | 追尾対象切替、追尾旋回 |
| F 長押し | 作戦目標へ旋回。W/Sで速度を上書き。障害物は自分で避ける |
| R | 蓄電100%で連鎖放電、周囲の敵弾を消去しシールド回復 |
| Z | 僚機に集中攻撃と迎撃を交互に指示。4秒持続、6秒間隔 |
| V | 追尾カメラ、操縦席、近接カメラ。操縦席の左から速度・シールド・熱 |
| Esc、T、M | 停止／再開、停止中の再出撃、停止中のタイトル復帰 |
| F11、− / ＋ | 全画面、感度調整 |

敵や岩のすぐそばを速度56m/s超で通過すると90点、蓄電36%、ブースト25%を得る。同じ対象の再判定は4秒後。撃破間隔を3秒以内に保つと最大6倍。シールドは3.7秒無傷で回復を始める。

## 作戦

1. **Blue Meridian**　青い惑星の軌道で遭難者4人を順に回収。金色の目標の28m以内を通って最後にゲートへ。全滅させる必要はない。
2. **Ring Runner**　環のそばで輸送船がゲートを通るまで護衛。船に向かう敵を優先し、迎撃指示と放電で被害を抑える。
3. **Umbra**　日食の下で3基の中継器を撃つ。盾が消えたら旗艦の手前で金色の誘導点を通り、赤いトンネルを軸に沿って抜けて脱出。入口では減速し、軸が合ってから加速する。

## 開発と計測

Godot Standard 4.7.2 と同版のエクスポートテンプレートを用意し、godot を PATH に追加。Windows は build.cmd、Linux は bash tools/build.sh。出力先は build/。

```sh
git clone --single-branch -b starfall https://github.com/disnana/GPT-6.3.git
cd GPT-6.3
godot --headless --import
godot --headless --script tools/check.gd
godot --headless --fixed-fps 30 -- --test
godot --rendering-driver vulkan --resolution 2560x1440 -- --benchmark
godot --rendering-driver vulkan --write-movie flight.avi --fixed-fps 24 --quit-after 410 -- --trailer
bash tools/trailer.sh flight.avi Starfall.mp4
```

--test は操縦入力を計算し、通常と同じ飛行処理で3作戦を通過する。--trailer は撮影用カメラと演出を使用。動画仕上げには FFmpeg、libx264、drawtext、DejaVu Sans が必要。

Windowsの Benchmark.cmd は2560×1440を指定して3宙域をゲーム内時間で36秒飛行。冒頭3秒を除き、宙域読み込みを含む平均FPSとフレーム時間p99を表示する。表示されたGPUと実解像度を確認。結果と設定は %APPDATA%\Godot\app_userdata\Starfall に保存。

[設計](DESIGN.md) ・ [ライセンスと素材](NOTICE.txt)
