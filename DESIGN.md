# VESPER / The Sunken Choir — 開発仕様
夕暮れの湖上聖堂に最後の鐘を鳴らす。Windows x64 主対象、オフラインの一人称スコアアタック。

* 120 Hzの物理更新。着地直前入力と踏み切り猶予、低摩擦の滑走、空中旋回、浮遊、視線方向への突進。速度を視野角と手の姿勢に反映する。
* 残響線。突進で空間に線を残し、射線と交差させると線上に魔法が伝播。軌道をプレイヤー自身が描く。炎と氷の蒸気噴出、凍結からの雷撃連鎖、炎雷の爆発。敵の予兆と回避、撃破による回復。
* 5楽章。浮遊する機械天使の異なる行動、楽章間の強化選択、最後は巨大な指揮者との戦い。敗北、勝利、リトライ、自己ベスト保存。
* 湖と山々、金色の遺構。昼光と影、発光、粒子、動く魔術師の両手、戦況で変化する音楽。外部作品の素材を流用しない。
* Vulkan Forward+。RX 6800 XT、2560×1440、平均100 fps以上が目標。固定走行のフレーム時間を記録し実機で判定する。CIで起動、ゲーム進行、配布物を検査。

## 参考調査
- [Apex Legends 移動解説 4分56秒](https://www.youtube.com/watch?v=lr5dr7mdSTo&t=296s) 滑走からジャンプへの接続。速度の連続性を優先。
- [Spellbreak 組み合わせ解説](https://www.youtube.com/watch?v=p9sxx64GmLg)・[開発者による属性説明](https://store.epicgames.com/news/combine-the-power-of-the-elements-in-spellbreak) 空間に残った効果を次の術で変える。
- [Immortals of Aveum 戦闘解説](https://ascendantstudios.beehiiv.com/p/combat-deep-dive)・[描画技術](https://www.privacyappendix.ea.com/games/immortals-of-aveum/immortals-of-aveum/news/technology) 色による識別と遠景の密度。こちらではメッシュの一括描画を活用。
- [PERIHELION](https://github.com/ruminotai/perihelion) Windows向けの導入、操作説明、テスト、ゲーム全体の充実度を参考にする。
- [Godot rendering methods](https://docs.godotengine.org/en/stable/tutorials/rendering/renderers.html)
