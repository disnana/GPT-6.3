# STARFALL / Armada 開発引き継ぎ

## 襲撃後のハイパードライブ自動再開

目的港への自動航行中に宙族の妨害で超光速が切れた場合、撃退または振り切った後、針路・電力・冷却などの条件が整うと再充填します。F1 の「再開待機」中に H で取り消せます。目的地の変更や誘導の解除でも予約は消えます。通常航行から勝手に超光速に入ることはありません。目的港への最終進入では減速を優先します。

Windows 10 / 11 x64 ・ Vulkan ・ 日本語 / English。v0.3.16 と同じ SF14 セーブ形式です。

## ネイティブ移植版

v0.3.16 は SF14。Tab の船内案内は DECK_ATLAS。飛行中は deck_step を継続。deck_map.c と atlas.c の座標は walk.c の deck_point で共通化。調査進捗と地図設定は保存、手動目的地はセッション中のみ。出港時は Voyage.pending を ftl_departure で一度だけ消費。

v0.3.15 は SF13 継続。目的港未指定の自動出港は voyage.departing && !voyage.route。launch_tick の速度を位置の時間微分に合わせ、港外で停止。undock_test と home-max の日英キャプチャを追加。

v0.3.14 は SF13。port_ui は歩行を維持したまま端末に入力を限定。港運局、部品市場、軌道レースを services_gallery で検証。port_tier は simulate から Rust へ同期。Alt とマイナス単独はポインター専用、Shift＋マイナスで配置調整。

v0.3.13 は SF12 継続。係留時は berth_pose で位置・姿勢・僚機の待機隊形を確定。HOME からの船内散策では描画用コピーだけに適用。moored_gallery でアンブラの F1 → F10 のドック姿勢・視差と配置調整を検査。ポインターの自動表示と console_editing は別。

v0.3.12 は SF12。Profile の末尾に家具配置・格納庫・拿捕船体・予備部品を追加。SF11 は offsetof(Profile, furniture) まで読み込む。life.c の食事・仮眠・娯楽と crew_ai.c の当直はゲーム内時間を使う。carrier.c は母船格納庫。格納中の僚機は同じスロットのまま hangar_hp に耐久を退避し、帰投・発進は退室後も ops.c で進行。F1 通信は wrist.c、拿捕と復元は recovery.c。main.c の onboard_gallery で一連の操作を確認。CI は Windows・Linux で150場面。

v0.3.11 は voyage.c の prepare_berth → plan_departure → clear_berth で自動出港。main.c の departure_test で着席・離席、通常・超光速、係留・停船を検証。wake.left は復帰演出の残り時間。sim.rs と star.h の Game.wreck は撃破イベントで、ops.c から recovery_tick を呼び、宙賊のスロット再利用前に消費する。回収素材は航行ごとの一時在庫。製造済み補給品のみ Profile に保存。SF11 で parts の範囲を 0..3 に拡張したため、3 を装備したまま旧版に戻さない。residence.c は母港 D → H。Windows / Linux で make check と --capture を実施する。

v0.3.10 は SF11 の detailed=2 でシネマを選択。0 と 1 は従来通り。draw.c の R8 アトラス上段に凹凸と粗さを配置し、ui.frag で参照。ドック固有の材質は alpha=253、発光は254。room_dock が照明座標を Sky に渡す。--capture の cinema-port、cinema-dock、cinema-ship と pause_view_test を確認。旧版に戻す際は先に detailed=0 または 1 にして保存。

v0.3.8 の確認は N → 別の星系 → D で自由航行へ移り、ドッキング口の正面から自動係留。Enter の通常出航とは passage.c の dock_on_arrival で区別する。F8 → F1 → 目的港 → 自動着艦 → 着艦開始でも同じ進入誘導に入る。F10 離席中は係留後も歩行位置を保つ。

sim.rs の hyper は残り秒数ではなく航行状態。H で手動解除、または ftl.c で敵の人工重力井戸に入ると解除。リングとアンブラ間の超光速航行は interdict.c で干渉の2秒前に警告する。星図の専用航路と G は別処理。--capture で dock-route、jam-warning、jam-exit を確認。

v0.3.7 では station の z=11..23 が連絡橋、その先が展望デッキ。walk.c の通路境界と interior.c の床を合わせる。端末は bazaar.c、信号観測は op=10 と observatory.c。報酬フラグは起動中の一時状態。格納庫 H の展示中は inspection_model を使い、Profile.model と中断した Walk を変更しない。超光速の光跡は Sky の末尾4要素を sky.frag と揃える。

自由航行の宙賊は interdict.c で管理。リングとアンブラへの距離の合計で判定し、港に戻るまで再出現しない。ops.c の simulate で全自動AIの追尾中は nav=3 と waypoint を保持したまま航路補正を休止する。--capture は実際にリングからアンブラへ向かい、歩行中の警報・AI迎撃・停船を通す。

格納庫 C で機種別のパーツ交換（outfitting.c と parts.c）。母港 E → Tab の攻撃モジュールは4系統×4種。新規追加時は profile.c、modules.c、arsenal.c、audio.c、auto.c、module_fx.c の配列とテストを合わせて更新する。手動の入港補助は market.c の trim_inbound、フォーカス復帰は menu.c の resume_walk を参照。

手元と左右パネルの移動は console.c と helm.c。Alt + 上端をドラッグして Profile の hud_x / hud_y に保存。星蝕は engineering.c と eclipse.c。充填と解放後の再起動中は発電を停止する。

v0.3.7 の寄港試験は母港 F8 → リング正面から W で進入 → 係留 → 船尾 E で気圧調整と開扉 → W で下船。帰りは乗船後に船尾で E を押して密閉し、操縦席 E → W で係留解除・発進。walk.c の扉状態と market.c の moored / outbound を区別し、入出港の描画は corridor.c で確認する。母港 F10 からも操縦席 E で発進準備に入れる。

自由航行では F1 か右舷の航法端末 E で航法パネルを開く。wrist.c の表示とクリック領域は nav_buttons を共有。F13〜F15 は港の選択、F16 は自動着艦と約500 m手前での停船の切替に使う内部キー。B、セミコロンキー、H、9 は飛行中の離席時にも有効。F4 と F10 の投影座標からのクリック、歩行中の指示送信は route_controls_test で確認する。

voyage.c で宙域の境界を越える際に座標原点を移す。新たなワールド座標を追加したら rebase にも反映する。寄港中の徒歩時は N で星図へ。ops.c の free_flight と passage.c の到着処理で自由航行を維持する。飛行中の F10 で離席してもシミュレーションは進む。船内から F10 で戻った地点と視線は main.c の deck_pose に記録する。次回 F10 の return_to_deck は機種・港・停泊状態が一致する場合だけ復元する。ops.c の launch_ship で破棄し、セーブには含めない。main.c で離席前の AI 設定を退避し、着席時に復元する。左舷の発電機 G と補給品 1〜3 は engineering.c、港の食堂は bazaar.c、整備ドックは yard.c。

乗員の一括雇用と配置（母港 D → B）は homestead.c、会話と経験値は social.c。僚機の一括雇用と自動編成（母港 L → B → Tab）は fleet.c。どちらも確定前のキャンセル、所持金不足、既存の雇用・配置を含めたテストを維持する。

僚機の自動編成は F で無料と不足 AI の購入見積もりを切替。有料編成と roster.c の一括解雇は Enter → Y で確定し、確認中に他の変更を受け付けない。並べ替えでは Wing 全体と解放済み装備を保持する。

船内の戦術席・機関席と読書灯は quarters.c、乗員の当直位置は social.c。離席中の左右計器は console_deck で深度テストを有効にして描く。F1 は歩行中の視点に追従し、船内・ステーション・整備ドックの描画後に wrist_draw で一度だけ重ねる。歩行視点での投影、当たり判定、ドラッグは helm.c で同じ座標系を使う。マイナスキーでポインターを切り替える。飛行・寄港中の徒歩は Esc で一時停止、母港の徒歩は Esc で母港メニューへ戻る。F10 で歩行を再開し、港では F10 で自機に向く。

ui.frag は機体外装の金属、塗装、ガラスの反射を描き分ける。field.c は窓の端で視線方向を補正し、投影サイズと読み込み範囲、描画負荷から機体の詳細度を決める。sky.frag は海面反射、巨大惑星の嵐と環の影、深宇宙への遷移を担当する。

戦闘AIは auto.c。指示画面と Insert の両方で切替。crew_ai → auto_tick → arsenal_input の順を維持。60ケースの自動作戦試験は初期装備・標準設定。着艦は market.c の berth_request と berth_tick、下船後は walk.c。任務中に母港用の施設画面を開くと作戦状態が壊れるので、端末は panels.c と service_price を共有する。港は FLIGHT 中は mission、それ以外は p.port。通常の P 誘導では係留しない。

機体寸法は dimensions.c で管理する。格納庫 Tab で全機を同じ縮尺で確認できる。船尾を延ばす場合は walk.c、interior.c、room.c を同時に検証する。新しい30秒のトレーラーは main.c の reel_tick から再生する。

配置は crew.c、crew_menu.c、パッドは crewpads.c。orders.c の指示は crew_ai.h の席別 ID で crew_ai.c に渡す。start_sortie で配置以外を初期化。操縦席の機器は rack.c、grips.c。操縦席は helm.c で座席からの視線を機器に当てる。F1 の小型投影は wrist.c、K の左右パネルは console.c、F12 の独立窓は auxiliary.c。投影とクリック判定の座標系は共通。機器配置を変えたら interior.c、room.c と helm_test を合わせる。飛行時の回避判定は sim.rs の imminent が予告表示と成功判定を兼ねる。C の arsenal_tick と Rust の射撃間隔を同時に確認する。

対象は Windows x64 と Linux x86-64。native/README.md と native/star.h を先に読む。Godot は .gdignore で native/ を除外。CI の native と native-windows は make check と Vulkan のキャプチャ画像を検証する。native-windows は展開した ZIP から起動して確認する。装備は modules.c、連動と個別射撃は arsenal.c、演出は module_fx.c。個別射撃の押下状態は保存しない。配布物を作る game ジョブは従来の Godot 版用。

格納庫の機種別改修は menu.c の refit_buy と refit_apply。1機ごとに900 / 1,800 / 3,200 CR、各段階で攻撃力 +12% と固有能力を加算する。出撃ごとに Profile の共有値から Game の実効値を作り直す。再出撃や乗り換えで累積しないことを refit_test で確認する。

sim.rs の電力収支には射撃の有効時間、熱量65超の冷却負荷、防壁の実回復量を使う。射撃は0.1秒のうちシミュレーション刻みに含まれる時間だけ積算し、30〜240 Hz のテストを維持する。最高難易度 ECLIPSE は重装機の防壁が3.5秒後から毎秒12、最大45まで回復する。敵の速度・横移動・射撃間隔の追加補正は母船防衛線を除く。

pilot.cfg は --import-godot で初回のみ変換できる。刷新版は pilot-rework.dat (SF14) に保存し、未作成なら従来版の pilot.dat を読み込む。SF11 は hud_yaw、hud_pitch、hud_roll、hud_orbit を末尾に追加。SF10 は Profile 末尾に機種別の refit[5] と parts[5][3] を追加。SF9 は HUD 配置ありの長さ（refit の直前）と初期の短い長さ（hud_x の直前）の両方を受け入れ、それぞれの長さでチェックサムを検証する。旧版からの改修値は0（MK 1）、短い SF9 の HUD オフセットも0で初期化する。SF8 からは既存の進行を保持し、stock を各2、experience を各0で初期化する。SF7 からの移行では標準装備を各枠に設定する。SF6 からは配置を維持し、操縦席の任務表示を前方 HUD に初期化する。SF4・SF5 の進行を保持し、視野角や描画設定を補う。SF3 以前の操縦士は旧データを保ち、新しい物語・住宅・航法設定は初期状態から開始。変更時は profile.c、import_godot.c、移行試験を一緒に確認する。描画倍率などの残件は native/README.md 末尾を参照。RX 6800 XT 実機の検証は未了。以下は Godot 版の手順と記録。

## 2026-12-15 JST 更新

刷新版は starfall-rework で作業。従来の starfall とは分離する。main は VESPER。GitHubの最新コミットと [Actions](https://github.com/disnana/GPT-6.3/actions/workflows/starfall.yml?query=branch%3Astarfall-rework) を確認してから開始する。言語は日本語。ユーザーは積極的な並行開発、PCの画質と効率の両立、iPhoneの操作対応を希望。iOSビルドの依頼はない。参考作品の具体的な人物や機体名、固有の場面を移植せず、傭兵生活と機体操作をオリジナルとして設計する。

- まず README.md と DESIGN.md、次に main.gd を読む。前回の基点は 9c98566。今回の主要な統合は eb2d53d（交易・陣形・母船）、4c7b087（録画・負荷計測）、dadfd94（タッチ・海賊・依頼主）、e740d6b（日本語・操縦席・電源系統・レーダー・高速航行）。以降の履歴には飛行補助の切替、シールド突破、無線、冷却優先と慣性飛行を組み合わせた低出力潜航がある。
- Godot 4.8 stable 標準版。godot --headless --import の後に bash tools/test.sh。通常3作戦の最終自動試験は30,536点。操縦試験と120機のボス撃破シミュレーションは別。headlessの負荷試験は機能確認だけで、FPSは報告しない。
- テストは練習モードで実行し、通常の user://pilot.cfg を上書きしない。通常プレイ時に古いセーブを読み、新しい項目には既定値を適用する。市場の出撃費を先に引き、納品時に母港・現金を保存する。未納品分は再出撃で復元しない。
- 入力は main.gd、touch_menu.gd、touch_flight.gd。タッチ描画確認は godot --rendering-method mobile --rendering-driver vulkan --resolution 1136x524 --script tools/touch.gd -- --capture で user://touch-*.png を確認。PC向けは通常のForward+も確認する。
- 日本語は localization.gd と ja_*.gd。新しい文字列を追加したら python3 tools/font.py を実行し、Godotで再インポートする。依存は fontTools と Debian fonts-noto-cjk。フォントの出典とライセンスは NOTICE.txt。英語識別子はセーブ、テストと共通なので保持する。
- 追加の飛行系統は drive.gd、reactor.gd、barrier.gd、radar.gd。敵AIは tactics.gd と encounters.gd。プレイヤー操作とボット、撮影用カメラを混ぜない。docs/Armada.mp4 は演出用カメラの映像で、日本語UIと新操縦席より前の撮影。最新の静止画は docs/flight.jpg と docs/touch.jpg。
- 残る確認はiOS実機でのMetal、タッチ範囲、サスペンド復帰、発熱、Windows 11のRX 6800 XTでの通常と120機のベンチ。クラウドではソフトウェアVulkanで確認。惑星着陸、母船内の歩行、自由な星系間航行は未実装。交易は3軌道の選択制。次の拡張では傭兵の住居や母船内部の生活、機体固有の選択肢、フリーフライト中の航路を検討する。

---

## 旧版の記録（9c98566 時点、次の作業案の多くは実装済み）

# 次の Astra へ ｜ STARFALL・Armada 開発引き継ぎ

2026-12-15 JST。直近の実装は f8a04f97ba04a7879d87c367fbb44880f6ddb0cf。作業前に GitHub の starfall 最新コミットと [Actions](https://github.com/disnana/GPT-6.3/actions/workflows/starfall.yml?query=branch%3Astarfall-rework) を確認する。ローカル一時領域や前の会話には依存しない。

## ユーザーの意図

- disnana/GPT-6.3 の **starfall** が現在の作業対象。**main** は別ゲーム VESPER（Godot 4.7.2、魔法アクション）。混ぜずに維持する。ユーザーは複数エージェントの積極利用、節目ごとの GitHub 反映、CI、ビルドを明示的に希望している。
- 「動きやゲームが単調」「全部細かく作り込みたい」。判断の自由がある。出撃、飛行、戦闘、換金、次の機体の購入、編成を繰り返したくなる体験が目標。技術デモで止めない。依頼内容は実装・実行・改善を含む。会話は日本語。
- [perihelion](https://github.com/ruminotai/perihelion) は画作りや遊びの密度、実装規模の目標。比較は実際の画面とプレイを基に行う。Apex Legends や Spellbreak からは移動の気持ちよさと能力の組み合わせを参考にする。宇宙版の追加参考は『目覚めたら最強装備と宇宙船持ちだったので、一戸建て目指して傭兵として自由に生きたい』の傭兵生活。仲間と船が増え、仕事を選べる感覚を重視。世界・キャラクター・素材・音はオリジナルで、外部素材は出典とライセンスを NOTICE.txt に記載する。
- Windows 11、Ryzen 9 5900X、RX 6800 XT、2560×1440、平均100 FPS以上が目標。Vulkan 必須。映像、音楽、効果音、操作感、トレーラーを重視。実機未計測の数値を達成扱いしない。

## すぐに再開する手順

Godot 4.8 stable 標準版と同じ版のテンプレートを使用。導入と SHA512 検査は .github/workflows/starfall.yml を参照。既存の作業ツリーがある場合は変更を保持して同期する。新規環境では次の手順で開始できる。

```sh
git clone --single-branch --branch starfall https://github.com/disnana/GPT-6.3.git
cd GPT-6.3
git status --short --branch
godot --version
godot --headless --import
for t in check progression armada commerce; do
  godot --headless --script tools/$t.gd || exit 1
done
godot --headless --fixed-fps 30 -- --test
godot --rendering-driver vulkan
```

各 PASS とエラーの有無を両方確認する。ユーザーデータは user://pilot.cfg。既存セーブを壊さず、テストでは practice または独立したユーザーディレクトリを使う。Windows と Linux のエクスポートは bash tools/build.sh Windows と bash tools/build.sh Linux。READMEに録画・性能測定手順がある。

## 実装の現在地

- main.gd が状態遷移、入力、命中、報酬精算、撮影、ベンチを統括。flight.gd が120Hzの移動、jump.gd が240mの編隊ワープと3秒間の帰還。arsenal.gd が4装備、同時射撃、最上位装備。salvo.gd が独立した6枠ロック。画面内、遮蔽物、追尾、再装填を処理する。
- career.gd が永続状態。5機種、機体別スキル、5段階の難易度と報酬、機体別に所有する僚機AIとパーツ、傭兵ランク、ボス初回報酬。ライセンス F/E/D/C/B/A/S と難易度別の既存称号は別。hud.gd と dock.gd が英語UI。スキル本体は encounters.gd。
- squad.gd で最初の24機を詳細描画、以降はまとめて描画。購入数に固定上限なし。120機は機能試験の規模で、性能保証はない。tools/steering に Rust の比較試作。旧4.7.2で120機の算術部分だけ約24→4µs。GDExtension の受け渡しは未測定。本体に Rust 依存はない。
- 通常3作戦、無限戦、Jのボス連戦。tactics.gd、raider.gd、encounters.gd、overlord.gd に敵の判断、特殊敵3種、3ボスの形態変化と予告。orbital.gd の HAVEN は各宙域の換金・補給所、AEGIS はオプション支援母船。space.gd の惑星は現在背景。着陸、惑星間交易、母船内部、自由な星系移動は未実装。
- 直近のクラウド検証は Godot 4.8 で入力、経済、編隊、換金テスト通過。通常3作戦の自動クリア時スコア30026。ボス試験はHPを操作して遷移を検査する。通常操作での全ボス攻略の証明にはならない。ソフトウェアVulkanの llvmpipe でタイトル、造船所、僚機、ボス戦、強化選択の5画面を確認した。Windows実機、Radeon性能、新版の通しプレイ・音の確認・Armada専用動画は残っている。旧動画を新機能の映像として扱わない。

## 次のマルチエージェント作業案

親が main.gd と統合、コミット、CI、最終プレイを担当し、各担当に変更可能なファイルと接続APIを先に伝える。同じファイルの並行上書きを防ぐ。下記は提案で、ユーザー確定の仕様ではない。

1. 飛行・戦闘担当。flight.gd、jump.gd、arsenal.gd、salvo.gd。リンク射撃は現在4種の合計熱が1.057で初弾から過熱する。組み合わせ選択と熱の予告を試す。ワープ直後のカメラ、追尾、近接時の視認性を実プレイで詰める。
2. 経済・依頼担当。career.gd と新規の契約モジュール。現状はKで条件を切り替える。依頼主、報酬見積もり、達成状況、昇格時の解禁を画面化する。ステーション近辺で無限に稼げるか、再出撃で精算を重複できないか、旧セーブ移行を試す。
3. 編隊・敵担当。squad.gd、tactics.gd、encounters.gd。護衛、救助、分隊指示、敵の対抗行動で大編隊の役割を作る。ボスを実際の攻撃で倒す試験を加える。人数ごとのCPU負荷と報酬バランスを確認。
4. ワールド担当。space.gd、belt.gd、orbital.gd。惑星の近くで異なる仕事を選ぶ動機を作る。母船の帰投、補給、改装とワープを一つの遊びとして検討。現状は追従支援と自動補給・売却まで。
5. UI・映像・音担当。hud.gd、dock.gd、score.gd、tools/trailer.sh。日本語表示、入力の案内、ロック音、ランク昇格演出を改善。撮影用の main.gd の reel は親と調整する。造船、編隊ワープ、同時ロック、換金、ボスを実機映像に収める。
6. QA・性能担当。tools/ と CI。最新の配布物を起動し、実画面、動画、音声、保存・再読込を確認。Benchmark.cmd の既存コースに加えて120機と母船・ボスの負荷試験を別に作る。FPS、p99、GPU名、実解像度を区別する。

最初に短い1周を通して優先度を決める。同じ操縦の繰り返しで解決できる区間を探し、修正前後の映像とテストを比較する。節目ごとに starfall に反映し、最終的に成功した Actions、Windows配布物、実ゲーム映像、操作方法、未検証範囲をユーザーに返す。
