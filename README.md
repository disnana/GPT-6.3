# STARFALL / ARMADA

## 襲撃後のハイパードライブ自動再開

目的港への自動航行中に宙族の妨害で超光速が切れた場合、撃退または振り切った後、針路・電力・冷却などの条件が整うと再充填します。F1 の「再開待機」中に H で取り消せます。目的地の変更や誘導の解除でも予約は消えます。通常航行から勝手に超光速に入ることはありません。目的港への最終進入では減速を優先します。

Windows 10 / 11 x64 ・ Vulkan ・ 日本語 / English。v0.3.16 と同じ SF14 セーブ形式です。

**starfall-rework** は Windows・Linux 向けの刷新版です。[従来版はこちら](https://github.com/disnana/GPT-6.3/tree/starfall)。

[Windows x64 版 v0.3.17](https://github.com/disnana/GPT-6.3/releases/tag/starfall-v0.3.17) ・ [日本語の操作ガイド](native/README.md)

## 船内とステーションの案内

- 歩行中の Tab で半透明の地図を展開。地図の施設名や右の一覧をクリックするか、上下キーと Enter で目的地を指定します。連絡橋を経由する経路と残りの距離が表示されます。
- 地図の展開中に P でミニマップの位置を右上・左下に切り替え、I で表示を切り替えます。F1 の手元パネルが重なると反対側に移動します。Delete で手動指定を解除し、Tab または Esc で閉じます。飛行中は船内で地図を見ている間も時間が進みます。
- ステーションで「調査」の地点へ行き、R で記録を読みます。各港に4地点ずつあり、メリディアン「消えた積荷」、リング「最後の一周」、アンブラ「夜側の灯」を追えます。完了報酬は港ごとに一度だけ受け取れます。現地での再読も可能です。

## 出港時の超光速航行

F1 で目的港を選んで H で予約した場合、港から220m以上離れて針路と機体状態が整った時点で一度だけ充填を始めます。H で予約を取り消せます。敵の干渉と目的港への接近では従来通り減速します。

[船内HUD](docs/native-deck-guide.jpg) ・ [船内案内](docs/native-deck-atlas.jpg) ・ [港内案内](docs/native-station-atlas.jpg) ・ [現地調査](docs/native-survey.jpg)

## ステーションの展望デッキ

母港で P を押すか、係留後にエアロックから下船し、中央の連絡橋を渡ってください。窓口に近づいて正面を向き、E で利用、Esc でその場に戻ります。

- 左の港運局で 1 / 2 から配送先を選び、Enter で受注。F1 に配送先が表示されます。目的港の港運局で Enter を押して納品すると、累計 2・5・10 件で以後の報酬が 10・25・50% 上がります。通常の交易貨物と同時に運べます。X を2回押すと契約を取り消せます。
- 右の部品市場では拿捕艦を解体し、部品を売買するほか、補給品を製造できます。7 → Enter で部品と CR を使い、メリディアンでは防壁再生、リングでは加速回復、アンブラでは発電効率を各3段階、最大30%まで恒久強化できます。
- 右奥の軌道レースは Space で開始。A / D でレーンを移り、輪の手前で Space を押して加速します。15個中10個以上通過すると賞金を獲得。自己記録は港ごとに保存されます。

[港運局](docs/native-courier-desk.jpg) ・ [配送契約](docs/native-courier.jpg) ・ [部品市場](docs/native-exchange.jpg) ・ [軌道レース](docs/native-port-race.jpg)

係留中も F10 で離席すると、船内の窓から同じドックと待機中の僚機が見えます。出港口を空けるため、僚機は港外に分散します。

F1 で出港計画を開き、目的港を選ばずに「出港のみ」をクリックするかセミコロンキーを押すと、係留を解除し、ゲートを抜けて係留位置から160m先で停船します。F10 で船内にいる場合も利用できます。エアロックは先に閉じてください。B で目的港を選ぶと自動航行に切り替わります。出港地の行を押すと行き先を解除できます。

[母港](docs/native-home-max.jpg) ・ [出港のみ](docs/native-umbra-seat.jpg) ・ [ゲート通過後](docs/native-undock.jpg)

配置を変えるときは Alt を押しながら見出しをドラッグします。Alt とマイナス単独では調整バーは出ません。角度調整は Shift＋マイナスで開閉します。船内マップは手元パネルが右上に重なると移動します。

[操縦席](docs/native-umbra-seat.jpg) ・ [離席後](docs/native-umbra-deck.jpg) ・ [配置調整](docs/native-umbra-layout.jpg)

[母船で僚機を帰投・再発進させる映像（音声付き、13.5秒）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-v0.3.12/docs/native-aegis.mp4)

**F10** で離席して、[調理](docs/native-galley.jpg)、[交代当直](docs/native-crew-watch.jpg)、[動力炉での修理](docs/native-repairs.jpg)ができます。手元の **F1** から[通信・補給](docs/native-comms.jpg)と[重艦の拿捕・解体・復元](docs/native-prizes.jpg)へ。自宅では **F** で[家具を配置](docs/native-furniture.jpg)、**J** で[専用格納庫](docs/native-annex.jpg)を増築できます。

更新前にセーブをバックアップしてください。旧版は新しい SF14 形式を読み込めません。

母港の **F1** から目的地を設定し、船内を歩いたまま自動出港できます。[出港からワープ復帰・自動着艦までの映像（音声付き・巡航の一部を省略）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-v0.3.11/docs/native-autovoyage.mp4)

**D → H** で購入した[海辺の家](docs/native-residence.jpg)へ。アンブラで[宙賊との連戦](docs/native-umbra-raid.jpg)に挑み、[ドローンが回収した素材を船内で加工](docs/native-recovery.jpg)できます。格納庫で機体を MK 4 に改修すると[最上位パーツ](docs/native-ultimate.jpg)を解放します。

[**F2 → 描画スタイル → シネマ**](docs/native-cinema-settings.jpg) で、第3の描画モードに切り替えられます。「建物・船内」を精密にすると、港の二重外壁と整備通路も表示します。操縦中は **Esc** で一時停止し、再開すると見回し角度や手元HUDが元に戻ります。

[自動着艦のプレイ映像（15.5秒、音声付き）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-v0.3.11/docs/native-cinema-docking.mp4) ・ [HELIOS](docs/native-cinema-ship.jpg) ・ [SWIFT](docs/native-cinema-swift.jpg) ・ [港外観](docs/native-cinema-port.jpg)

| リアル3D | シネマ |
| --- | --- |
| ![従来のドック](docs/native-docking.jpg) | ![シネマのドック](docs/native-cinema-dock.jpg) |

[展望デッキ、整備ドック、船窓からの超光速航行（20秒、音声付き）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-v0.3.11/docs/native-tour.mp4)

![連絡橋から展望デッキへ](docs/native-skywalk.jpg)

- **母港 → P → W** で[展望デッキ](docs/native-panorama.jpg)へ。正面の端末に近づいて **E** で[信号観測](docs/native-observatory.jpg)。左に航海日誌、右に星図があります。
- **格納庫 → H** で[展示機の周りを歩けます](docs/native-helios.jpg)。左右キーで機体を変更し、Space で発進・係留テスト。未購入機も見学できます。
- **母港 → N** で別の星系と経路を選び、**D「目的港に着艦」** で[ドッキング口へ直行](docs/native-dock-route.jpg)。到着後はドック正面から進入し、自動で係留します。
- **自由航行 → F10 → F1** で航路を選び、手元の「超光速」を押すと[船内からハイパードライブを起動](docs/native-hyperspace.jpg)できます。

[船内で航路を設定し、AIが宙賊を迎撃する様子（16秒、音声付き、移動の一部を省略）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-v0.3.11/docs/native-wrist-nav.mp4)

自由航行のリングとアンブラを結ぶ航路には[宙賊](docs/native-pirate-contact.jpg)が出現します。警報中に回避するか、AIに迎撃を任せて船内から見守れます。

[着艦と再出港（19秒・音声付きMP4）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-v0.3.5/docs/native-departure.mp4) ・ [格納庫 C でパーツ交換](docs/native-parts.jpg) ・ [入港補助](docs/native-trim.jpg)

[HUD移動と星蝕を見る（8秒・音声付きMP4）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-rework/docs/native-hud.mp4) ・ [自由航行と船内生活を見る（MP4）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-rework/docs/native-life.mp4) ・ [操縦席のレーダー](docs/native-radar-bank.jpg) ・ [船窓からの戦闘](docs/native-porthole.jpg)

母港で **F8** を押すと、任務を受けずに[自由航行](docs/native-cruise.jpg)に出られます。飛行中の **F10** で操縦と戦闘をAIに任せて離席できます。船内を歩いている間も時間は進み、開いていた[F1の手元HUD](docs/native-wrist-away.jpg)は歩行中も視界に残ります。Kの左右計器は操縦席に固定されます。F10 で着席してもう一度離席すると、同じ航行中なら直前の場所と視線に戻ります。

- **自由航行** では **F1** で[操縦席](docs/native-helm-route.jpg)や[船内](docs/native-wrist-route.jpg)から3港の距離を確認できます。目的港を選び、「自動着艦」で「着艦開始」を押します。[港の約500 m手前で待機](docs/native-wrist-hold.jpg)することもできます。到着までの目安が手元に出ます。
- **F10** で離席した後も **9** で[乗員に指示](docs/native-deck-orders.jpg)を出せます。自由航行中は右舷の航法端末で **E** を押すと航法パネルが開きます。**B** で目的地を切り替え、セミコロンキーで自動航行を開始・解除し、**H** で超光速航行を使えます。
- **入港** はリング正面から **W** で進入。係留後は船尾のエアロックを **E** で開き、気圧調整が終わったら **W** で下船します。[食堂](docs/native-diner.jpg)で補給し、[整備ドック](docs/native-drydock.jpg)で自機を見学できます。
- **出港** は乗船後に振り返り、扉から一歩離れて **E** で閉鎖。密閉後に操縦席で **E** を押し、**W** で係留を解除して発進します。
- **F6 → F4** で K または F1 を開き、Shift＋マイナスで[各パネルの角度と座席周りの位置](docs/native-hud-orbit.jpg)を調整できます。
- **Alt + 上端を左ドラッグ** で、[索敵・動力・手元の3枚](docs/native-workspace.jpg)を[好きな位置に移動](docs/native-reposition.jpg)。マイナスキーでポインターを切り替え、離席後も操作できます。
- **/** を2秒間押して離すと、60 EN を使って[星蝕](docs/native-starfall.jpg)を発動。充填中と発動後4秒間は発電が止まります。
- ホイールを押し込んでドラッグすると旋回を維持。真上・真下を越えて宙返りできます。**F6 → F4** で下を向くと、[操縦桿・推力レバー・ペダル](docs/native-grips.jpg)を直接操作できます。
- **D → B** で[乗員を一括雇用](docs/native-staffing.jpg)。土地を購入後、Tab でブリッジへの自動配置を選べます。船内では戦術席・機関席で **E** を押して担当を変更できます。
- **L → B** で[僚機を一括雇用](docs/native-recruit.jpg)。Tab で[自動編成](docs/native-balance.jpg)へ。**F** で無料編成と不足AIの購入見積もりを切り替え、もう一度 Tab で並べ替えと一括解雇を開きます。

[旧版の自動戦闘から着艦・下船まで（20秒・音声付きMP4）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-rework/docs/native-docking.mp4)

母港の **P** で港を歩けます。出撃中は **9** の[ブリッジ指示](docs/native-order-list.jpg)で戦闘AIと着艦を操作できます。**Insert** で全自動 → 射撃のみ → 解除。**Enter** で自動着艦も選べます。飛行中・寄港中は徒歩でも **Esc** で一時停止します。母港から歩いている場合は **Esc** で母港メニューに戻り、**F10** で歩行を再開できます。港で自機の方向を向く操作は **F10** です。

「リアル3D」では機体外装の金属・塗装・ガラスで光の反射が変わります。[船窓から見る艦隊](docs/native-fleet-window.jpg)も画面上の大きさに応じて細部を描き分けます。宙域を移動すると、海面の反射や巨大惑星の環の影が遠ざかり、深宇宙の星空へ移ります。

![アンブラ港](docs/native-umbra.jpg)

母港で **E → Tab** を押すと[16種類の装備](docs/native-modules.jpg)を組み替えられます。**I** で[連動射撃](docs/native-linked.jpg)、飛行中に **0** で[個別射撃](docs/native-direct.jpg)を有効にすると、左クリックで連射しながら **1～4** で別の装備を使えます。

[IRIS](docs/native-iris.jpg) ・ [MOLOCH](docs/native-moloch.jpg) ・ [ZENITH](docs/native-zenith.jpg) ・ [AEGIS](docs/native-aegis.jpg)

[個別射撃と同時押し（12秒・音声付きMP4）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-rework/docs/native-direct.mp4)

[新トレーラーを見る（30秒・音声付きMP4）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-rework/docs/native-trailer.mp4) ・ [ATLAS 船内](docs/native-atlas.jpg) ・ [近接視点](docs/native-heavy.jpg)

格納庫の **搭乗機改修** で機種ごとに MK 4 まで強化できます。1段階ごとに攻撃力が12%分上がり、KITE なら発電、SWIFT ならブースト回復も強化されます。射撃や高熱時の冷却、防壁の回復にも電力を使います。最高難易度 **ECLIPSE** では重装機の防壁が被弾から3.5秒で再生を始めます。

v0.3.17 は **SF14** に保存します。SF10 の機体改修・パーツ・HUD位置は引き継ぎます。SF8 と、HUD配置の記録がある版・ない版の両方の SF9 を読み込めます。SF9以前の機体改修は全機 MK 1 から始まります。

格納庫で **Tab** を押すと5機を同じ縮尺で比較できます。操縦席から連絡口までは SWIFT で11 m、ATLAS で20 mです。

![5機のサイズ比較](docs/native-comparison.jpg)

[操縦席からノアに指示を送る（12秒・音声付きMP4）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-rework/docs/native-orders.mp4)

**ブリッジ指示**　Backspace → 1 → Enter で戦術と機関を AI に任せます。出撃中に 9 で[指示一覧](docs/native-order-list.jpg)を開き、4 で[機関](docs/native-orders.jpg)、4 で冷却優先を選び、[宛先を確認](docs/native-send.jpg)して Enter で送信します。

[乗員配置](docs/native-crew.jpg) ・ [操縦桿とスロットル](docs/native-grips.jpg) ・ [船内からの視点](docs/native-observer.jpg) ・ [機体正面](docs/native-front.jpg)

**任務表示の切り替え**　[F2 の設定](docs/native-wrist-settings.jpg)で「手元 HUD」を選ぶと、[F6 の操縦席](docs/native-wrist-flight.jpg)で目標・進捗・懸賞情報が[左手元](docs/native-wrist-mission.jpg)に移ります。初期設定は前方表示です。

![左手元の投影パネル](docs/native-palm.jpg)

[操縦席での操作と戦闘を見る（18秒・音声付きMP4）](https://raw.githubusercontent.com/disnana/GPT-6.3/starfall-rework/docs/native-flight.mp4) ・ [立体スイッチ](docs/native-switch.jpg) ・ [空中表示](docs/native-glass.jpg) ・ [副画面](docs/native-telemetry.jpg)

出撃したら **F6 → F4 → F1**。左下を見て、手元の光る「冷却」に視線を合わせてクリックします。Alt を押すと視線を固定したままポインターを動かせます。**K** で左右の計器を展開し、同じ配電先が反映されたことを確認できます。

母港で **F10** を押して乗船し、振り返って船尾の連絡口へ。**E** で扉を開き、船から歩いて港に降り、そのまま交易所やギルドを利用できます。飛行中は **F6 → F4** で操縦席を見回せます。

[船内デッキ](docs/native-cabin.jpg) ・ [動力炉](docs/native-reactor.jpg) ・ [連絡口](docs/native-airlock.jpg) ・ [港湾ステーション](docs/native-station.jpg) ・ [交易端末](docs/native-trade-counter.jpg) ・ [HAVEN 外観](docs/native-haven.jpg)

**[Windows / Linux ネイティブ版の起動・セーブ移行・操作](native/README.md)**

C11・Rust・Vulkan で飛ぶ宇宙傭兵の世界。5機種から愛機を選び、最大120機の僚機を率いて救助や護衛、討伐連戦に挑む。3港を結ぶ交易で稼ぎ、母船を配備できる。[母港](docs/native-home.jpg) ・ [艦隊編成](docs/native-fleet.jpg) ・ [環境設定](docs/native-settings.jpg)

母港の N で[星図](docs/native-chart.jpg)、J で[分岐物語「岬の灯」](docs/native-journal.jpg)、D で[住まいと乗員](docs/native-homestead.jpg)を開ける。

![ネイティブ版の戦闘](docs/native-hunt.jpg)

## Godot 版

慣性で宇宙を滑りながら、背後の追手へ機首を向ける。オフライン1人用の3Dフライトアクション。Godot 4.8。PCはForward+とVulkan、iPhone向けはMobileとMetal。日本語・英語、キーボードとマウス、横画面タッチ操作に対応。魔法アクション [VESPER](https://github.com/disnana/GPT-6.3/tree/main) は別ブランチで管理している。

## 最初の仕事

**契約 → 少数編成 → 出撃** の順がおすすめ。初期の僚機2機で追加報酬の条件を満たせる。最初の救助作戦を終えたら、交易所で積荷を買って護衛作戦に向かおう。護衛対象を離れる前に陣形を「護衛」にしておくと、輸送船を守りながら貨物の強奪も阻止できる。

[ゲーム内映像（約20秒）](docs/Armada.mp4) ・ [操縦席](docs/flight.jpg) ・ [横画面のタッチ操作](docs/touch.jpg)

### iPhone向け操作

横画面で使用。下の操作バーから契約や造船所などに入り、一覧をタップして選ぶ。左スティックで加減速と横移動、右側をドラッグして旋回。射撃ボタンを押しながらドラッグしてもよい。「追尾」を押しながら「射撃」、または「誘導」を押しながらブーストを試そう。

- 「視点」で操縦席に切り替える。「詳細」にはレーダー、陣形、飛行補助、反転、装備、HAVENと母船への誘導がある。ワープ中の「帰還」は元の位置へ戻る。
- 「電力配分」で優先先を選択し、「給電」で緊急転送。「高速航行」は再タップで中止または減速。左上に任務と船体、右上にレーダーを表示。
- 「設定」で3D解像度、アンチエイリアス、発光、FPS上限、音量、カメラの揺れを調整。言語は設定の下段から切替。PCではF2で設定、F3で日英切替。言語は即時保存、それ以外は保存操作で確定する。
- モバイル用の画質設定はPCと独立。初期値は内部解像度75%、上限60 FPS、発光とAAはオフ。UIは画面解像度のまま描画する。
- Godot 4.8のiPhone向けプリセットは署名情報を含まない。実機版にはmacOS、Xcode、対応するGodotテンプレート、署名と一意のBundle IDが必要。現状の確認はLinux上のMobileレンダラーと模擬マルチタッチまで。iOS版の配布、実機でのMetal描画、発熱と持続性能は未検証。

### 戦闘機の運用

| 飛行中のキー | 操作 |
|---|---|
| V / M | 追尾→操縦席→近接。レーダーは600→1,200→300 m→非表示。選択を保存 |
| L | 飛行補助の切替。オフでは機首を振っても速度ベクトルは維持され、W/Sで前後に推力を加える。目標・補給誘導で補助が復帰 |
| A / D 2度押し | 左右への横噴射。ブースト35%消費、再使用1.7秒。無敵時間なし |
| T / J | 電力配分を変更／40 ENを使って優先系統へ緊急給電 |
| H | ハイパードライブ。0.7秒の準備完了時に35 EN消費。標準出力は560 m/s。自由航行では再入力か[敵の干渉](docs/native-jam-exit.jpg)まで持続。自動航行は目的地の手前で減速 |
| Y | 自動→護衛→挟撃。護衛では迎撃を優先。挟撃では特定の僚機が敵の後方へ回り込み、後方からの威力が上がる |
| Alt＋1～4 | 連動する装備を個別に切替。最低1枠。4種同時使用では熱の合計を15%軽減。熱量計に次の発熱を予告 |
| O 長押し | 母船を有効にしていれば甲板へ接近。ブースト、ワープと一斉射を補給。再補給まで24秒 |

**レーダー** は機首が上。赤が敵、白い括弧が標的、桃色が貨物を狙う敵、金の菱形が作戦目標。水色の十字がHAVEN、青い山形がAEGIS。縦線は自機から見た高低差。外周の印は範囲外。大部隊は僚機をまとめて表示する。

**電力管理** は給電先と回復速度に影響する。均等なら放電用蓄電＋45%、推進ならブースト＋65%、冷却なら熱を全排出、防御ならシールド＋35。各系統を優先すると順にシールド、ブースト、冷却の回復が遅くなる。発電は消費後2秒間と高速航行中は停止。通常は毎秒5 EN、格納庫の強化1段階ごとに＋2 EN。ブースト中や熱量70%超では出力40%。

**低出力潜航** は飛行補助をオフにして電力配分を冷却へ。速度80 m/s以下、熱量10%以下で1.25秒間静かに滑ると、発電が止まり、180 mより遠い通常の敵は最後に観測した位置を追う。ブースト、射撃、給電、ワープで解除。ボス、輸送船への攻撃、発射済みの弾には効かない。

**敵の青いゲージ** は重戦闘機と防御支援機のシールド。パルスで2倍の速さで削れる。消失後3.6秒間、125 m以内のパルスとランスは威力1.65倍。5秒間無傷ならシールドが再生し始める。敵の離脱に合わせて加速するか、慣性飛行で次の標的に回り込むかを選ぼう。

### 契約と交易

- 依頼は変更するまで各作戦に適用。無限戦は対象外。同じ依頼主から3、7、12件を達成すると次の仕事からプレミアムが5、10、15ポイント上がる。契約画面の見積もりは撃破・回収品を除く。
- タイトルのMで交易所。上下で納品先、左右で積載量、Enterで購入して出撃。初期母港はBlue Meridian。購入後はPで納品先のHAVENへ。作戦終了、再出撃、撤退、ゲーム終了までに納品しないと未納分を失う。売却後は納品先が新しい母港となり、相場が変わる。
- 免許昇格ごとに積載枠＋1、母船で＋2。2個以上積むと海賊に1個を狙われる。回避、岩陰への退避、停滞、分身、防御ドーム、護衛陣形で妨害できる。盗まれても納品前に逃走機を倒せば回収可能。
- ステーションの中央を通過すると、宙域ごとに冷却、推進、蓄電が12秒間強化される。ワープでリングを飛び越えても発動しない。
- 編成画面でAは全機、Sは全機待機、Dは先頭2機だけを配備。機体別の装備とAIチップは維持される。

## Armada の遊び方

[開発状況と引き継ぎ](HANDOFF.md)

- タイトルの Y で機体購入、L で編成、N で新規僚機。上下で対象、Tab でAI・部品・配備を選び、左右で候補を変更して Enter。O で支援母船を切り替える。
- K で追加契約、J で選んだ宙域からボス連戦。討伐後に Enter、1〜3で次の戦いの強化を選択。難易度とは別に信用を得てFからSへ昇格する。Dで単独契約、Bで時間制限契約が開く。
- U で機体スキル。G で編隊ワープ、転移後3秒以内のGで帰還。Nを長押しして最大6枠をロックし、離すと発射。左クリックと併用可能。I で4装備の連動を切り替える。連動中は使用可能な装備をまとめて発射し、熱も合算する。
- P 長押しで HAVEN に旋回。104m以内で自動売却し、損傷時は18秒ごとに補給できる。回収品1単位は10〜16 CR。未売却分は作戦成功で25%増し、撃墜時は失う。無限戦では途中で換金しよう。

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

## Ascension 更新

タイトルで左右キーを押して難易度を変更。初期値は Pilot。H で格納庫に入り、上下で選択、Enter で購入・自動装着、Esc で戻る。作戦クリア後も H で次の出撃に備えられる。強化は永続。難易度を変えても所持金と装備は共通。

| AI | 通常報酬倍率 | 初回加算 | 判断間隔 | 特徴 |
|---|---:|---:|---:|---|
| Cadet | 1.00倍 | 150 CR | 520ms | 追跡主体、予測が浅い |
| Pilot | 1.30倍 | 230 CR | 340ms | 移動先の予測、被弾後の回避 |
| Veteran | 1.70倍 | 330 CR | 230ms | 側面展開、旋回、進路への先回り |
| Ace | 2.25倍 | 470 CR | 145ms | 損傷時の退避、味方の援護、ブーストの迎撃 |
| Eclipse | 3.00倍 | 700 CR | 90ms | 熱量上昇を見て一斉に詰める |

作戦の基礎報酬は順に220、300、380 CR。撃破報酬は1機12 CRで20機分まで。合計に難易度倍率をかけて四捨五入し、その難易度で初めてクリアした宙域なら初回分を加算する。失敗時は基礎報酬なしで撃破1機4 CRに倍率を適用。途中でメニューに戻った場合は未精算分が失われる。無限戦はウェーブごとに基礎70＋10×ウェーブ番号（20で上限）とその回の撃破分を精算し、作戦の初回加算は付かない。同じ難易度で全3宙域を制覇すると称号を獲得。最高位は ECLIPSE LORD。

| 左クリックの切替 | 用途 |
|---|---|
| 1 Pulse | 小刻みな連射で熱を抑える |
| 2 Lance | 直線上を貫く。敵の列が重なる瞬間を狙う |
| 3 Nova | 敵を引き込む重力場を1.8秒展開。範囲内に継続ダメージ |
| 4 Stasis | 前方の敵を2.7秒減速・射撃停止。前方の敵弾を消して蓄電 |

ホイールでも切り替え可能。再使用時間は個別、熱は共通。Stasis → Nova → Lance の順で密集した敵を狙える。旧来の R 放電も併用できる。

装備は攻撃力、冷却、シールド、ブースト回復、僚機火力をそれぞれ3段階まで強化できる。各ランクの費用は初期価格の1倍、2倍、3倍。上位装備 SERAPH CORE は難易度を問わず全3宙域をクリアした後、1,800 CR で購入可能。発光翼と常時攻撃力1.25倍を得る。B で6秒間の Ascension を発動すると、シールドとブーストを全回復し、発熱ゼロ、攻撃力さらに1.55倍、各攻撃の再使用時間の経過が2倍速になる。発動から24秒で再使用可能。

以前の最高点と感度は引き継ぐ。以前の版には作戦別クリア履歴がないため、初回判定はこの更新以降のプレイが対象。トレーラーでは演出用に最強装備を有効にしている。通常のセーブには反映しない。

## 作戦

1. **Blue Meridian**　青い惑星の軌道で遭難者4人を順に回収。金色の目標の28m以内を通って最後にゲートへ。全滅させる必要はない。
2. **Ring Runner**　環のそばで輸送船がゲートを通るまで護衛。船に向かう敵を優先し、迎撃指示と放電で被害を抑える。
3. **Umbra**　日食の下で3基の中継器を撃つ。盾が消えたら旗艦の手前で金色の誘導点を通り、赤いトンネルを軸に沿って抜けて脱出。入口では減速し、軸が合ってから加速する。

## 開発と計測

Godot Standard 4.8 と同版のエクスポートテンプレートを用意し、godot を PATH に追加。Windows は build.cmd、Linux は bash tools/build.sh。出力先は build/。

```sh
git clone --single-branch -b starfall https://github.com/disnana/GPT-6.3.git
cd GPT-6.3
godot --headless --import
bash tools/test.sh
godot --headless --script tools/fleet_profile.gd
godot --rendering-method mobile --rendering-driver vulkan -- --touch
godot --rendering-driver vulkan --resolution 2560x1440 -- --benchmark
godot --rendering-driver vulkan --write-movie flight.avi --fixed-fps 24 -- --trailer
bash tools/trailer.sh flight.avi Starfall.mp4
```

--test は操縦入力を計算し、通常と同じ飛行処理で3作戦を通過する。--trailer は撮影用カメラと演出を使用。動画仕上げには FFmpeg、libx264、drawtext、DejaVu Sans が必要。

Windowsの FleetBenchmark.cmd は母船と僚機120機で3ボスに連続して挑み、結果を fleet-benchmark.txt に記録する。敵を倒すと再出現する計測専用コース。両計測とも保存した画質設定を使わず、等倍・FXAA・発光100%・上限なしで実行する。

Windowsの Benchmark.cmd は2560×1440を指定して3宙域をゲーム内時間で36秒飛行。冒頭3秒を除き、宙域読み込みを含む平均FPSとフレーム時間p99を表示する。表示されたGPUと実解像度を確認。結果と設定は %APPDATA%\Godot\app_userdata\Starfall に保存。

[設計](DESIGN.md) ・ [ライセンスと素材](NOTICE.txt)
