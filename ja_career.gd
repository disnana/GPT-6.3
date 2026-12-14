extends RefCounted

const TEXT = {
	"Slow pursuit, little lead": "追跡主体。予測は浅い",
	"Lead and break away": "先読みと離脱を使い分ける",
	"Flankers and evasive turns": "側面攻撃と回避旋回",
	"Crossfire and retreat": "十字砲火と戦術的撤退",
	"Squad coordination and heat punish": "編隊で連携し、過熱の隙を突く",
	"+12% impact per rank": "強化ごとに攻撃力 +12%",
	"Cooling +20% per rank": "強化ごとに冷却速度 +20%",
	"Shield +15 per rank": "強化ごとにシールド +15",
	"Boost recharge +25% per rank": "強化ごとにブースト回復速度 +25%",
	"Wing damage +35% per rank": "強化ごとに僚機の攻撃力 +35%",
	"Gold wings, +25% impact, B ascension": "黄金の翼、攻撃力 +25%、B で覚醒",
	"FREELANCE": "フリーランス",
	"REGULAR": "常連",
	"TRUSTED": "信頼",
	"PARTNER": "提携",
	"Vent heat and refill boost instantly.": "瞬時に排熱し、ブーストを全回復。",
	"Surge forward and evade for 1 second.": "前方へ急加速し、1秒間攻撃を回避。",
	"Block damage to you and the convoy for 5 seconds.": "5秒間、自機と輸送船へのダメージを防ぐ。",
	"Draw pursuit to a decoy for 6 seconds.": "6秒間、デコイが追手を引きつける。",
	"Burn hostiles within 320 m for 4 seconds.": "4秒間、半径320 mの敵を焼き払う。",
	"WING": "随伴",
	"HUNTER": "追撃",
	"GUARD": "護衛",
	"MEDIC": "修理",
	"SALVAGER": "回収",
	"Stay in formation and provide covering fire.": "隊形を保ち、援護射撃を行う。",
	"Flank the marked enemy at close range.": "指定した敵の側面に回り込み、近距離から攻撃する。",
	"Intercept incoming fire near allies.": "味方に迫る敵弾を迎撃する。",
	"Restore hull and repair the transport.": "自機と輸送船の船体を修理する。",
	"Recycle energy to cool and charge the player.": "エネルギーを再利用し、自機の冷却と蓄電を助ける。",
	"STOCK": "標準",
	"TURBO": "ターボ",
	"AMPLIFIER": "増幅器",
	"RELAY": "リレー",
	"Standard flight systems": "標準の飛行システム",
	"Higher flight speed": "飛行速度が上昇",
	"Stronger role effects": "役割に応じた効果を強化",
	"Shorter action intervals": "行動間隔を短縮",
	"FREE FLIGHT": "自由飛行",
	"SMALL CREW": "少数編成",
	"UNSCATHED": "無傷の帰還",
	"WARP ACE": "ワープの達人",
	"SOLO": "単独任務",
	"EXPRESS": "特急便",
	"Fly on your own terms. Standard rates apply.": "好きなように飛んでくれ。報酬は通常どおりだ。",
	"Keep our evacuation lanes clear for medical craft.": "救急艇が通れるよう、避難航路を空けてほしい。",
	"Our underwriters need a clean hull inspection.": "保険の引受条件は、船体に傷ひとつないことだ。",
	"Map the drift between successive jump anchors.": "連続ジャンプで生じる位置のずれを測ってくれ。",
	"One drive signature can slip past their observers.": "推進反応が一つなら、監視網を抜けられる。",
	"The next transmission window is closing fast.": "次の通信機会を逃すな。時間がない。",
	"The night medics asked for your flight again.": "夜勤の医療班から、また君に指名が入ったよ。",
	"Our risk desk asks for your flight log by name.": "査定部が君の飛行記録を名指しで求めている。",
	"Your last survey found a safe lane past the ice.": "前の調査で氷塊を避ける安全な航路が見つかった。",
	"Your callsign is off the public manifests.": "公開名簿から君のコールサインを消しておいた。",
	"Our relay crews now set their clocks by you.": "中継班は君の到着で時計を合わせているんだ。",
	"We saved a berth for you on the hospital ring.": "病院環に君のための寝台を確保しておいたよ。",
	"The guild wants to use your flight log in training.": "組合が君の飛行記録を教材に使いたいそうだ。",
	"We named the new passage after your ship.": "新航路には君の船の名を付けたよ。",
	"Only you and our director have the full route.": "航路の全容を知るのは君と局長だけだ。",
	"The embassy sealed this dispatch for your eyes.": "大使館から親展の封書だ。君だけが開封できる。",
	"The children on Ward Six painted your ship.": "第六病棟の子供たちが君の船を描いたよ。",
	"Your flying set the new standard for the fleet.": "君の飛び方が艦隊の新しい手本になった。",
	"We put your name on every chart we publish.": "発行する星図にはすべて君の名を刻んでいる。",
	"You have a seat at the bureau's midnight table.": "局の深夜会議に、君の席を用意した。",
	"The relay bears your callsign above its doors.": "中継局の扉の上には君のコールサインが輝いている。",
	"No additional conditions. Cancel any standing order.": "追加条件なし。現在の契約を解除する。",
	"Deploy no more than two wingmates. Carrier permitted.": "僚機は2機まで。支援母船は同行可能。",
	"Take no hull damage. Repairs cannot erase a breach.": "船体ダメージを受けない。修理しても達成不可。",
	"Complete two outbound jumps. Returns do not count.": "往路のジャンプを2回成功させる。帰還は対象外。",
	"Leave all wingmates and your carrier at HAVEN.": "全僚機と母船を HAVEN に待機させる。",
	"Finish the sector in less than 45 seconds.": "45秒未満で宙域をクリアする。",
	"REEF CULTURES": "サンゴ培養株",
	"RING TITANIUM": "環状帯チタン",
	"UMBRA OPTICS": "UMBRA 製光学機器",
	"ALL-ROUND": "汎用型",
	"RACER": "高速型",
	"ARMORED": "重装型",
	"DECEPTION": "かく乱型",
	"SOLAR": "太陽炉型",
	"3D RESOLUTION": "3D解像度",
	"ANTI-ALIASING": "アンチエイリアス",
	"GLOW": "発光効果",
	"VERTICAL SYNC": "垂直同期",
	"FRAME LIMIT": "FPS上限",
	"MASTER": "全体音量",
	"MUSIC": "音楽",
	"EFFECTS": "効果音",
	"CAMERA MOTION": "カメラの揺れ",
	"Lower the 3D pixel count to reduce GPU load. The HUD stays sharp.": "3Dの描画解像度を下げてGPU負荷を軽減。HUDの鮮明さは保たれます。",
	"FXAA is lightweight. MSAA smooths geometric edges at a higher cost.": "FXAAは軽量です。MSAAは負荷が増す代わりに輪郭を滑らかにします。",
	"Adjust the light that blooms around stars, engines and trails.": "星やエンジン、航跡の光のにじみを調整します。",
	"Sync frames to monitor refresh to reduce tearing.": "画面の更新に描画を同期させ、映像のずれを抑えます。",
	"Limit frame rate to save power. VSync can impose a lower ceiling.": "FPSを制限して消費電力を抑えます。垂直同期で上限がさらに下がる場合があります。",
	"Control the entire game mix, including cockpit alerts.": "操縦席の警告音を含むゲーム全体の音量を調整します。",
	"Adjust the adaptive score and dock ambience.": "戦況に応じて変化する音楽とドックの環境音を調整します。",
	"Adjust engines, battle sounds and interface cues.": "エンジン音、戦闘音、操作音を調整します。",
	"Reduce camera shake and warp motion without changing the flight controls.": "操縦感を変えずにカメラの揺れやワープ時の視点移動を抑えます。",
	"ALREADY AT MAXIMUM": "強化済み",
	"CLEAR EACH SECTOR ON ANY DIFFICULTY": "全宙域をクリアしてください（難易度不問）",
	"RECRUIT": "新人",
	"INSTALLED": "装着済み",
	"DEPLOYED": "出撃",
	"STANDBY": "待機",
	"CONTRACT BOARD": "依頼掲示板",
	"STANDING ORDER": "継続契約",
	"PREMIUM": "割増率",
	"BASE": "通常",
	"SIGNED": "契約中",
	"MAX LOYALTY": "信頼度最大",
	"CLEAR ESTIMATE": "達成時の見込額",
	"MISSION": "通常作戦",
	"BOSS HUNT": "ボス討伐",
	"Excludes kills and salvage. Premium applies to base pay and kills.": "撃破・回収品の報酬は見積外。割増は基本報酬と撃破報酬が対象。",
	"Meet the order on each clear for +25 REP. Endless flights excluded.": "契約達成ごとに信用 +25。無限戦は対象外。",
	"Standard reputation per clear.": "通常のクリア信用を獲得。",
	"READY TO SIGN": "契約可能",
	"Squad   /   Deploy no more than two wingmates.": "編成で僚機を2機以下にしてください。",
	"Stand down all wingmates and disable the carrier.": "全僚機を待機にし、母船を外してください。",
	"Tap a client, then Sign order. Choose Free Flight to cancel.": "依頼主をタップして契約。解除するには自由飛行を選択。",
	"UP / DOWN    Browse          ENTER    Sign order          ESC    Keep current order": "上下   選択          ENTER   契約          ESC   現在の契約を維持",
	"FREIGHT LOADED    /    HOLD P FOR HAVEN": "積載完了    /    P 長押しで HAVEN へ",
	"HAVEN   /   FREIGHT EXCHANGE": "HAVEN   /   交易所",
	"HOME PORT": "母港",
	"Purchase": "仕入額",
	"HAVEN payout": "売却額",
	"Net profit": "純利益",
	"Hold HAVEN in More to deliver within 104 m.": "追加操作の HAVEN を長押し。104 m以内で納品。",
	"Hold P to deliver within 104 m before mission end.": "P 長押しで誘導。作戦終了前に104 m以内で納品。",
	"Undelivered freight is lost on exit, restart or defeat.": "終了・再出撃・撃墜時に未納品の貨物を失います。",
	"Pirates target loads of 2+. Break lock or use SCREEN.": "貨物が2個以上だと海賊に狙われます。ロックを外すか、防御陣形を使いましょう。",
	"Capacity grows with license rank. AEGIS adds two slots.": "昇格で積載量が増加。AEGIS 同行でさらに2枠追加。",
	"Tap a destination, then choose how many units to carry.": "目的地をタップし、積載数を選択。",
	"UP / DOWN   Route        LEFT / RIGHT   Load        ENTER   Buy & launch        ESC   Back": "上下   航路        左右   積載数        ENTER   購入して出撃        ESC   戻る",
	"SHIPYARD": "造船所",
	"EQUIPPED": "搭乗中",
	"OWNED": "所有済み",
	"BASE PERFORMANCE": "基本性能",
	"Hull": "船体",
	"Shield": "シールド",
	"Boost": "ブースト",
	"Turn": "旋回",
	"Impact": "攻撃力",
	"Tap a hull to preview. Confirm to buy or equip.": "機体をタップして確認。決定で購入・搭乗。",
	"UP / DOWN   Select     ENTER   Buy / equip     ESC   Back": "上下   選択     ENTER   購入・搭乗     ESC   戻る",
	"WING COMMAND": "艦隊編成",
	"UNIT": "番号",
	"AIRFRAME": "機体",
	"AI CHIP": "AIチップ",
	"STATUS": "状態",
	"+      RECRUIT WINGMATE": "＋   僚機を募集",
	"ACTIVE": "出撃",
	"NEW WINGMATE": "新規僚機",
	"Select an independent hull for a new pilot.": "新しいパイロット専用の機体を選択。",
	"Starts deployed with a Wing chip and stock systems.": "随伴チップと標準装備で出撃します。",
	"Recruitment does not unlock the player airframe.": "僚機の機体にはプレイヤーは搭乗できません。",
	"PART": "部品",
	"DEPLOYMENT": "配備",
	"Join the next sortie.": "次の出撃に参加します。",
	"Remain in reserve.": "予備機として待機します。",
	"TOGGLE": "切替",
	"BUY + EQUIP": "購入して装着",
	"EQUIP": "装着",
	"PREVIEW": "プレビュー",
	"A   All      S   Standby      D   First two": "A   全機出撃      S   全機待機      D   先頭2機",
	"Swipe to scroll. Tap a unit, then a category. Confirm to apply.": "スワイプで移動。機体、項目の順にタップし、決定で適用。",
	"UP / DOWN    Unit          N    Recruit          TAB    Category          LEFT / RIGHT    Option          ENTER    Confirm          ESC    Back": "上下   機体      N   募集      TAB   項目      左右   候補      ENTER   決定      ESC   戻る",
	"ON": "オン",
	"NATIVE": "等倍",
	"UNCAPPED": "無制限",
	"SETTINGS": "設定",
	"SAVED": "保存済み",
	"OUTPUT": "出力",
	"3D TARGET": "3D描画",
	"LIVE FPS": "現在のFPS",
	"MSAA smooths geometric edges. Turn it off to save GPU time.": "MSAAで輪郭を滑らかにします。オフでGPU負荷を軽減できます。",
	"Preview includes menu overhead. Flight performance may vary.": "メニュー表示中の計測値です。飛行中とは異なります。",
	"UP / DOWN   Select       LEFT / RIGHT   Adjust       R   Defaults       ENTER   Save       ESC   Revert": "上下   選択       左右   調整       R   初期値       ENTER   保存       ESC   取消",
}

func dynamic(s:String)->String:
	if s.length()<5: return s
	if s.begins_with("LICENSE ") or s.begins_with("PROMOTED    LICENSE "):
		return s.replace("PROMOTED","昇格").replace("LICENSE ","免許 ").replace(" REQUIRED"," 必須").replace(" REP TO GO"," 信用で解禁").replace(" REP"," 信用")
	if s.begins_with("LIC. "): return "免許 "+s.right(1)
	if s.ends_with(" COMPLETED"):
		return TEXT.get(s.get_slice(" ",0),"")+"    /    "+s.get_slice("/",1).strip_edges().get_slice(" ",0)+"件達成"
	if s.ends_with("% LOYALTY"):
		return "基本 "+s.replace(" BASE","").replace("   +   ","    信頼 +").trim_suffix(" LOYALTY")
	if s.ends_with("% TOTAL") and s.contains(" MORE FOR "):
		return "あと%s件で%s   /   計 %s"%[s.get_slice(" ",0),TEXT.get(s.get_slice(" ",3),""),s.get_slice("/",1).strip_edges().trim_suffix(" TOTAL")]
	if s.begins_with("INCL. FIRST "): return "初回分 "+s.substr(12)+" 込み"
	if s.contains("   /   "):
		var key := s.get_slice("/",0).strip_edges().get_slice("   +",0)
		if key in ["SMALL CREW","UNSCATHED","WARP ACE","SOLO","EXPRESS"]:
			var out := s.replace(key,TEXT[key]).replace("WINGMATES","機").replace("INTACT","無傷").replace("BREACHED","船体損傷").replace("JUMPS","回").replace("ALONE","単独").replace("ALLIES PRESENT","味方同行").replace(" s LEFT","秒残り").replace("EXPIRED","時間切れ")
			out = out.replace("COMPLETE","達成").replace("UNFULFILLED","未達成").replace("NEXT +","次回 +")
			for tier in ["REGULAR","TRUSTED","PARTNER"]:
				out = out.replace(tier,TEXT[tier])
			return out
	if s.begins_with("Need ") and s.ends_with("first."): return "あと %s CR 必要です。出撃して資金を稼ぎましょう。"%s.get_slice(" ",1)
	if s.begins_with("NEED ") and s.ends_with(" MORE CR"): return "あと %s CR 必要です"%s.get_slice(" ",1)
	if s.ends_with(" DELIVERIES"): return s.trim_suffix(" DELIVERIES")+" 回納品"
	if s.ends_with(" CR / UNIT"): return s.trim_suffix("UNIT")+"個"
	if s.begins_with("EXPORT   /   "): return "輸出品   /   "+TEXT.get(s.substr(13),s.substr(13))
	if s.begins_with("Consignee "): return s.replace("Consignee","納品先")
	if s.begins_with("LOAD    "): return s.replace("LOAD","積載数").replace("CR EACH","CR / 個")
	if s.ends_with(" CR AT HAVEN"):
		var goods := s.get_slice(" x ",1).get_slice("/",0).strip_edges()
		return "%s × %s   /   HAVEN で %s"%[TEXT.get(goods,goods),s.get_slice(" ",0),s.get_slice("/",1).strip_edges().trim_suffix(" AT HAVEN")]
	if s.begins_with("HAVEN    /    "): return s.replace("DELIVERED","納品完了").replace("SALVAGE SOLD","回収品売却")
	if s.begins_with("PILOT AIRFRAMES"): return "自機    /    搭乗中    "+s.get_slice("/",1).strip_edges().trim_prefix("EQUIPPED    ")
	if s.begins_with("VS. "): return s.replace("VS. ","比較    ")
	if s.ends_with(" s    COOLDOWN"): return "再使用まで "+s.get_slice(" ",0)+"秒"
	if s.begins_with("SF–") and s.contains("/"):
		var kind := s.get_slice("/",1).strip_edges()
		return s.replace(kind,TEXT.get(kind,kind))
	if s.ends_with("   /   READY"): return s.trim_suffix("READY")+"搭乗完了"
	if s.ends_with("    /    INSTALLED"): return s.trim_suffix("INSTALLED")+"装着済み"
	if s.ends_with(" TOTAL") and s.contains(" DEPLOYED"): return s.replace(" DEPLOYED","機出撃").replace(" TOTAL","機保有")
	if s.ends_with(" DEPLOYED"): return s.trim_suffix(" DEPLOYED")+"機出撃"
	if s.begins_with("UNIT "): return s.replace("UNIT ","僚機 ")
	if s.begins_with("WINGMATE "): return s.replace("WINGMATE ","僚機 ").replace("ONLINE","配備完了")
	if s.ends_with(" m/s BOOST"): return s.replace(" HULL"," 耐久").replace(" SHIELD"," シールド").replace(" m/s BOOST"," m/s ブースト")
	if s.begins_with("<     ") and s.ends_with("     >"):
		var item := s.substr(6,s.length()-12)
		return "<     "+TEXT.get(item,item)+"     >"
	if s.begins_with("ENTER     /     "):
		var action := s.get_slice("/",1).strip_edges()
		return "ENTER     /     "+("募集" if action=="RECRUIT" else TEXT.get(action,action))
	if s.begins_with("3D   "): return s.replace("OUTPUT","出力")
	return s
