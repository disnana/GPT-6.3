extends RefCounted
## Keep persistent identifiers and simulated actions independent of the UI language.
const EXTRA = {
	"COLD RUN":"低出力潜航","COOLING DOWN":"潜航準備",
	"ASSIST":"飛行補助","ASSIST OFF":"飛行補助オフ","ASSIST OFF    /    INERTIA":"飛行補助オフ　慣性飛行",
	"ASSIST ON    /    CRUISE":"飛行補助オン　巡航復帰","SHIELD DOWN    /    CLOSE TO 125 m":"敵シールド消失　125 m以内で追撃",
	"BREACH x1.65":"追撃 ×1.65","BREACH    /    x1.65":"至近追撃　×1.65","DISENGAGE":"離脱",
	"HYPER SPOOLING":"高速航行準備", "TURN":"旋回", "Turn":"旋回",
	"Boost / drift / assist":"加速／慣性飛行／飛行補助","DRIFT / ASSIST":"慣性／飛行補助","Hold drift / toggle assist":"慣性飛行／飛行補助の切替",
	"HYPER SPOOL":"高速準備", "GENERATOR":"ジェネレーター","GENERATOR ONLINE":"発電機を強化しました",
	"Generator +2 EN/s per rank. Powers drive and transfer.":"発電量は強化ごとに毎秒＋2 EN。高速航行と緊急給電に使用。",
	"SHIELD SURGE":"シールドに緊急給電","BOOST INJECTION":"推進器に緊急給電",
	"HEAT PURGED":"急速冷却完了","ARC CHARGED":"放電回路に緊急給電",
	"SYSTEM FULL":"給電先は満充電です","NEED 40 EN":"給電には40 EN必要です",
	"FEED":"給電","HYPER":"高速航行","BRAKE":"減速","RADAR":"レーダー",
	"M   RADAR":"M　索敵距離","RADAR    /    OFF":"レーダー　オフ",
	"Skill / hyperdrive / transfer":"スキル／高速航行／給電",
	"Formation / power / radar":"陣形／電力配分／レーダー",
	"VIEW / RADAR":"視点／索敵","Camera / radar range":"視点変更／索敵距離",
	"HYPER / FEED":"高速航行／給電","Drive / transfer 40 EN":"高速航行／40 ENを供給",
	"BURN L":"左回避","BURN R":"右回避","POWER":"電力配分",
	"DRIVE":"推進","BARRIER":"防御","HEAT":"熱量","WARP":"ワープ","WARP READY":"転移可能",
	"SPOOL":"準備中","RETURN":"帰還","RECHARGE":"充填中","BRAKING":"制動中",
	"SPOOLING":"起動準備","WARP ANCHOR":"ワープ中は使用不可","EXIT DRIFT":"慣性飛行を解除",
	"CANCELLED":"中止","MANUAL":"手動","INTERRUPTED":"被弾で中断","NEED 35 EN":"35 EN必要です",
	"SECTOR EDGE":"宙域境界","ASTEROID":"小惑星","CAPITAL SHIP":"大型艦","BOSS":"敵旗艦",
	"TAP AGAIN TO BRAKE":"もう一度押して減速","CRUISE":"巡航に復帰","DRIFT":"慣性飛行",
	"BURN OR SCREEN":"横回避か護衛陣形","TAP TO SELECT":"タップで選択",
	"Tap a destination, then choose how many units to carry.":"目的地をタップして積載数を選んでください。",
	"Hold HAVEN in More to deliver within 104 m.":"詳細のHAVENを長押し。104 m以内で自動納品。",
	"Tap a client, then Sign order. Choose Free Flight to cancel.":"依頼主を選んで受注。自由飛行を選ぶと契約を解除できます。",
	"Squad   /   Deploy no more than two wingmates.":"編成画面で僚機を2機以下にしてください。",
	"Stand down all wingmates and disable the carrier.":"僚機を全機待機させ、母船の支援を解除してください。",
	"Tap a hull to preview. Confirm to buy or equip.":"機体をタップして性能を比較。決定で購入・搭乗します。",
	"Swipe to scroll. Tap a unit, then a category. Confirm to apply.":"スワイプで一覧を移動。機体と項目を選び、決定で反映。",
	"Tap a module, then Install.":"装備を選び、取り付けをタップしてください。",
	"Pirates target loads of 2+. Break lock or use SCREEN.":"積荷が2個以上だと襲撃の危険あり。横回避か護衛陣形で対処。",
}
var japanese := true
var cache := {}
var dictionaries := [preload("res://ja_career.gd").new(),preload("res://ja_hud.gd").new(),preload("res://ja_flight.gd").new()]
var words := EXTRA.duplicate()

func _init():
	for book in dictionaries: words.merge(book.TEXT)

func local(s:String)->String:
	if not japanese or s.is_empty(): return s
	if words.has(s): return words[s]
	if cache.has(s): return cache[s]
	var answer := _format(s)
	if cache.size()>=2048: cache.clear()
	cache[s] = answer
	return answer

func _format(s:String)->String:
	if s.begins_with("RADAR    /    "): return "レーダー　"+s.get_slice("    /    ",1)
	if s.begins_with("H   HYPER    /    "):
		var status := s.get_slice("    /    ",1)
		return "H　高速航行　"+str(words.get(status,status.replace("SPOOL","準備").replace("BRAKE","減速")))
	if s.begins_with("J   TRANSFER"): return s.replace("J   TRANSFER","J　給電")
	if s.begins_with("HYPERDRIVE    /    ") or s.begins_with("BRAKING    /    "):
		var reason := s.get_slice("    /    ",1)
		return ("高速航行　" if s.begins_with("HYPER") else "減速　")+str(words.get(reason,reason))
	if s.begins_with("RAID   /   BURN OR SCREEN"): return s.replace("RAID   /   BURN OR SCREEN","襲撃　横回避か護衛陣形")
	if s.contains("    /    Y "): return s.replace("    /    Y ","　相対高度 ")
	for book in dictionaries:
		var result:String = book.dynamic(s)
		if result!=s: return result
	return s
