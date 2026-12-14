extends RefCounted
## Translate the displayed labels only. Controls, save keys and callsigns stay intact.
const TEXT = {
	"A R M A D A      /      F L I G H T    O P S":"A R M A D A    /    出撃準備",
	"CLEARED":"攻略済み",
	"Tap < or > to change difficulty":"＜ ＞ をタップして難易度変更",
	"LEFT / RIGHT     Change difficulty":"← / →　難易度変更",
	"SELECT   SECTOR":"宙域選択", "TAP TO SELECT":"タップで選択", "KEYS   1 – 3":"1～3 キー",
	"RESCUE":"救助", "ESCORT":"護衛", "BREACH":"突入",
	"Recover four escape pods and reach the gate.":"脱出ポッド4基を回収し、ゲートへ向かえ。",
	"Keep the freighter alive until it reaches the gate.":"輸送船がゲートに着くまで守り抜け。",
	"Destroy three relays and fly through the core.":"中継器3基を破壊し、炉心を通り抜けろ。",
	"Hold GOAL to navigate or TRACK to pursue.":"「誘導」を長押しで目標へ。「追尾」で敵を追う。",
	"Hold F for guidance or RMB to pursue a target.":"F 長押しで目標へ。右クリック長押しで敵を追尾。",
	"ENTER   Launch":"ENTER　出撃", "E    Endless":"E　無限戦", "J    Boss hunt":"J　ボス連戦",
	"Settings     /     Landscape touch controls":"設定　/　横画面タッチ操作",
	"F2   Settings      /      F11   Fullscreen      /      ESC   Quit":"F2　設定　 /　 F11　全画面　 /　 ESC　終了",
	"Upgrade modules":"装備強化", "OFF":"オフ", "Endless":"無限戦", "Boss hunt":"ボス連戦",
	"CADET":"訓練生", "PILOT":"一般", "VETERAN":"熟練", "ACE":"エース", "ECLIPSE":"エクリプス",
	"ORBITAL":"軌道の騎士", "VANGUARD":"先鋒", "SENTINEL":"守護者",
	"SKYBREAKER":"天を裂く者", "ECLIPSE LORD":"蝕の覇者",
	# Touch action bar.
	"Exit":"終了", "Settings":"設定", "Contracts":"契約", "Market":"交易所", "Hangar":"格納庫",
	"Shipyard":"造船所", "Squad":"編成", "Carrier":"母船", "Carrier ON":"母船あり",
	"Carrier OFF":"母船なし", "Launch":"出撃", "Menu":"メニュー", "Restart":"再出撃",
	"Sensitivity −":"感度 −", "Sensitivity +":"感度 +", "Resume":"再開", "Revert":"取消",
	"Defaults":"初期設定", "Decrease":"減らす", "Increase":"増やす", "Save":"保存",
	"Back":"戻る", "Swap route":"航路変更", "Load −":"積荷 −", "Load +":"積荷 +",
	"Buy & launch":"購入して出撃", "Previous":"前へ", "Next":"次へ", "Sign order":"契約する",
	"Install":"取り付け", "Buy / equip":"購入・搭乗", "Unit ↑":"僚機 ↑", "Unit ↓":"僚機 ↓",
	"Recruit":"雇用", "Deploy all":"全機出撃", "Reserve all":"全機待機", "Small crew":"少数編成",
	"< Option":"＜ 候補", "Option >":"候補 ＞", "Confirm":"決定", "Replay":"再挑戦",
	"Upgrade":"強化", "Next sector":"次の宙域",
	# Flight panels.
	"PAUSED":"一時停止", "FLIGHT":"操縦", "SYSTEMS":"機体システム",
	"Mouse":"マウス", "Accelerate / brake":"加速 / 減速",
	"Strafe • Double tap for side burn":"横移動・2度押しで横噴射", "Rise / descend":"上昇 / 下降",
	"Roll":"ロール", "Boost / drift":"ブースト / 慣性飛行", "Reverse heading":"機首反転",
	"Change view":"視点切替", "Hold F":"F 長押し", "Follow objective":"目標へ旋回",
	"Hold P / O":"P / O 長押し", "Approach HAVEN / AEGIS":"HAVEN / AEGIS へ旋回",
	"LMB / 1–4":"左クリック / 1～4", "Fire / select system":"射撃 / 装備切替",
	"Link fire / toggle channels":"連動射撃 / 連動枠切替",
	"Hold N or MMB":"N・中ボタン長押し", "Lock, then release to fire":"ロック後に離して発射",
	"Tab / Hold RMB":"Tab / 右長押し", "Cycle / pursue target":"標的切替 / 追尾",
	"Discharge at full charge":"蓄電完了時に放電", "Warp / return within 3s":"ワープ / 3秒以内に帰還",
	"Ascend with Seraph Core":"セラフコアで覚醒", "Formation / power priority":"陣形 / 電力配分",
	"Focus fire / intercept":"集中攻撃 / 迎撃", "Settings / fullscreen":"設定 / 全画面",
	"ESC    Resume":"ESC　再開", "Restarting or leaving forfeits unsold cargo.":"再出撃・撤退で未売却の貨物を失います。",
	"T    Restart      /      M    Menu      •      Unbanked cargo will be lost":"T　再出撃　 /　 M　メニュー　　未売却の貨物は失われます。",
	"Slide sideways or change speed":"横移動・速度調整", "Drag to turn":"ドラッグで旋回",
	"Hold and drag to aim":"押しながらドラッグで照準",
	"BURN L / R":"左右回避", "Side burn costs 35% boost":"ブーストを35%消費",
	"Hold for objective guidance":"長押しで目標へ旋回", "Follow selected target":"選択した敵を追尾",
	"Accelerate":"加速", "Cycle power priority":"優先する系統を変更",
	"Hold to sell and refuel":"長押しで売却・補給へ", "Hold to resupply at carrier":"長押しで母船へ補給に向かう",
	"Sensitivity":"感度", "Hold to lock, release to fire":"長押しでロック、離して発射",
	"Return within 3 seconds":"3秒以内に再度押すと帰還", "Change formation":"陣形変更",
	"Focus / intercept":"集中攻撃 / 迎撃", "Reverse with momentum":"慣性を保って反転",
	"Change camera":"視点切替", "LINK 1–4":"連動 1～4", "Edit linked channels":"連動する装備を変更",
	"Retain your velocity":"現在の速度と進行方向を維持", "Cycle hostiles":"標的を切り替える",
	"MOVE":"移動", "AIM":"照準", "FIRE":"射撃", "BURN L":"左噴射", "BURN R":"右噴射",
	"GOAL":"誘導", "TRACK":"追尾", "BOOST":"ブースト", "POWER":"電力", "SALVO":"一斉射",
	"WARP":"ワープ", "SKILL":"スキル", "ARC":"放電", "FORM":"陣形", "ORDER":"指令",
	"FLIP":"反転", "VIEW":"視点", "DRIFT":"慣性飛行", "TARGET":"標的", "PAUSE":"停止",
	"ROLL L":"左ロール", "ROLL R":"右ロール", "UP":"上昇", "DOWN":"下降", "ASCEND":"覚醒",
	"LINK":"連動", "LINK 1":"連動 1", "LINK 2":"連動 2", "LINK 3":"連動 3", "LINK 4":"連動 4",
	"CLOSE":"閉じる", "MORE":"詳細", "RETURN":"帰還", "HOT":"過熱",
	"BALANCED":"均等", "DRIVE":"推進", "COOLING":"冷却", "BARRIER":"防御",
	"PULSE":"パルス", "LANCE":"ランス", "NOVA":"ノヴァ", "STASIS":"停滞",
	"REBOOT":"再起動", "PHASE DASH":"位相加速", "AEGIS DOME":"防御ドーム",
	"ECHO DECOY":"分身", "SOLAR FLARE":"太陽フレア",
	# Hangar, results and hunt upgrades.
	"HANGAR":"格納庫", "FLUX ARRAY":"フラックスアレイ", "HEAT SINK":"放熱板",
	"VECTOR DRIVE":"ベクタードライブ", "WING LINK":"僚機リンク", "SERAPH CORE":"セラフコア",
	"MAX":"最大",
	"Clear all 3 sectors at any level.  Cost 1,800 CR.":"難易度不問で全3宙域を攻略。価格 1,800 CR。",
	"Tap a module, then Install.":"装備を選んで「取り付け」をタップ。",
	"UP / DOWN    Select       ENTER    Install       ESC    Back":"↑ ↓　選択　　ENTER　装着　　ESC　戻る",
	"SERAPH    /    ASCENSION":"セラフ　/　覚醒",
	"SIGNAL LOST":"通信途絶", "SECTOR CLEAR":"宙域攻略", "MISSION COMPLETE":"作戦完了",
	"ENTER    Next sector      H    Hangar      M    Menu":"ENTER　次の宙域　　H　格納庫　　M　メニュー",
	"T    Replay          M    Menu":"T　再挑戦　　M　メニュー", "SAVE FAILED":"保存に失敗しました",
	"CHOOSE A HUNT UPGRADE":"連戦用の強化を選択", "+15% IMPACT":"威力 +15%",
	"+20 SHIELD":"シールド +20", "FASTER SKILLS":"スキル再使用を短縮",
	"Lasts until you leave the hunt     /     M   Menu":"連戦終了まで有効　 /　 M　メニュー",
	"ENDLESS":"無限戦", "B    ASCEND":"B　覚醒", "OVERHEAT":"過熱中", "I    LINKED":"I　連動射撃",
	"JAM":"過熱注意", "ALT + 1–4    /    EDIT LINK":"ALT + 1～4　連動枠切替",
	"LINKED":"連動", "READY":"使用可", "SPOOLING":"準備中",
	"INTERCEPT":"迎撃", "FOCUS FIRE":"集中攻撃", "FOCUS":"集中攻撃",
}

func _title(s:String)->String:
	return TEXT.get(s,"新人" if s=="RECRUIT" else s)

func dynamic(s:String)->String:
	if TEXT.has(s): return TEXT[s]
	if s.contains("     /     "):
		var level := s.get_slice("     /     ",1)
		if level in ["CADET","PILOT","VETERAN","ACE","ECLIPSE"]:
			return s.get_slice("     /     ",0)+"　/　"+_title(level)
	if s.begins_with("AI     <   "): return "難易度　< "+_title(s.trim_prefix("AI     <   ").trim_suffix("   >"))+" >"
	if s.begins_with("RECORD   "): return s.replace("RECORD   ","記録　")
	if s.ends_with(" FIRST CLEAR"): return "初回 "+s.trim_suffix(" FIRST CLEAR")
	if s.begins_with("HIGH SCORE      "): return s.replace("HIGH SCORE      ","最高記録　")
	if s.ends_with(" CR / salvage"): return s.replace(" CR / salvage"," CR / 回収品")
	if s.ends_with(" deployed"): return s.replace(" deployed","機出撃")
	if s.begins_with("Sensitivity    "): return s.replace("Sensitivity    ","感度　")
	if s.begins_with("PERMANENT MODULES     /     "): return "恒久強化　/　"+_title(s.get_slice("     /     ",1))
	if s.begins_with("LOCKED     "): return s.replace("LOCKED     ","未解禁　")
	if s.ends_with("    /    INSTALLED"): return _title(s.get_slice("    /    ",0))+"　/　装着済み"
	if s.begins_with("SCORE   "): return s.replace("SCORE   ","スコア　").replace("BEST   ","最高　")
	if s.contains("     /     ×"):
		var difficulty := s.get_slice("     /     ×",0)
		return _title(difficulty)+s.trim_prefix(difficulty)
	if s.begins_with("BASE ") or s.begins_with("WAVES CLEARED   "):
		return s.replace("BASE ","基本 ").replace("KILLS ","撃破 ").replace("FIRST CLEAR ","初回 ").replace("WAVES CLEARED","突破ウェーブ").replace("FINAL BOUNTY","最終報酬").replace("CONTRACT ","契約 ")
	if s.begins_with("SOLD "):
		return s.replace("SOLD ","売却 ").replace("EXTRACTED ","持ち帰り ").replace("LOST ","損失 ").replace(" units","個")
	if s.begins_with("WALLET    "):
		return "所持金　"+s.get_slice("      /      ",0).trim_prefix("WALLET    ")+"　/　"+_title(s.get_slice("      /      ",1))
	if s.begins_with("NAV   "): return s.replace("NAV   ","目標　")
	if s.begins_with("G    WARP    /    "):
		var state := s.trim_prefix("G    WARP    /    ")
		return "G　ワープ　/　"+_title(state).replace("RETURN   ","帰還　")
	if s.begins_with("U    "):
		var skill := s.trim_prefix("U    ")
		return "U　"+_title(skill.get_slice("   ",0))+"　"+_title(skill.get_slice("   ",1))
	if s.begins_with("P    HAVEN    /    "): return s.replace("SELL ","売却 ")
	if s.begins_with("ASCENSION    "): return s.replace("ASCENSION    ","覚醒中　")
	if s.contains(" HOSTILES    /    "): return "敵 "+s.replace(" HOSTILES    /    ","機　/　")
	if s.begins_with("Z    "): return s.replace("FOCUS FIRE","集中攻撃").replace("FOCUS","集中攻撃").replace("INTERCEPT","迎撃")
	if s.begins_with("CHAIN    "): return s.replace("CHAIN    ","連続撃破　")
	if s.begins_with("SIDE BURN    "): return s.replace("SIDE BURN    ","横噴射　")
	if s.begins_with("FLIP    "): return s.replace("FLIP    ","反転　")
	if s.begins_with("HULL  ") or s.begins_with("SHIELD    "): return s.replace("HULL","船体").replace("SHIELD","シールド")
	if s.begins_with("R    DISCHARGE    "): return s.replace("R    DISCHARGE    ","R　放電　")
	if s.begins_with("AEGIS   READY"): return "AEGIS　補給可"
	if s.ends_with("% HEAT") and s.contains("    /    "):
		return _title(s.get_slice("    /    ",0))+"　/　熱 "+s.get_slice("    /    ",1).trim_suffix(" HEAT")
	return s
