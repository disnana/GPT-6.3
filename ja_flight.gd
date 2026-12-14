extends RefCounted
## Flight events only. Keep internal mission names and saved keys in English.
const TEXT := {
	"KEEP ONE CHANNEL ACTIVE":"連動する装備を1つ以上選択",
	"F   GUIDE TO SURVIVORS":"F 長押しで遭難者へ旋回",
	"PROTECT THE TRANSPORT":"輸送船を守れ",
	"F + LMB    BREAK THREE RELAYS":"F ＋ 左クリックで中継器を3基破壊",
	"SURVIVE THE WAVES":"敵の波状攻撃をしのげ",
	"EXTRACT    /    GOLD GATE":"金色のゲートから離脱",
	"LINE UP WITH THE TUNNEL":"トンネルの軸に合わせろ",
	"ENTER THE CORE":"炉心へ突入",
	"FLY THROUGH":"そのまま通過",
	"ESCAPE THE BLAST":"爆発圏から離脱",
	"SKIM ROCKS OR ENEMIES TO CHARGE":"岩や敵機をかすめて蓄電",
	"ARC CASCADE":"連鎖放電",
	"SLIPSTREAM    +90":"すれ違い    +90",
	"ARC READY   /   R":"蓄電完了    R で放電",
	"CORE BLOCKED":"炉心は閉鎖中",
	"MISSED ENTRY   /   REALIGN":"進入失敗    入口に再接近",
	"PILOT ABOARD    +400":"救助成功    +400",
	"REACTOR BREACH":"動力炉に突入",
	"CORE DOWN    /    ESCAPE":"炉心破壊    脱出せよ",
	"SHIELD DOWN   /   ALIGN WITH CORE":"防壁解除    炉心へ進路を合わせろ",
	"SERAPH CORE   /   HANGAR REQUIRED":"格納庫でセラフコアを購入",
	"ASCENSION   /   SIX SECONDS":"覚醒    6秒間",
	"PULSE":"パルス", "LANCE":"ランス", "NOVA":"ノヴァ", "STASIS":"停滞",
	"N / MMB    HOLD TO LOCK":"N ／ 中ボタン長押しでロック",
	"NO LOCK":"捕捉なし",
	"SCANNING   /   780 m":"索敵中    780 m",

	"CORE INTERFERENCE":"炉心の干渉でワープ不可",
	"SQUADRON RECALLED":"編隊帰還",
	"RETURN POINT BLOCKED":"帰還地点に障害物",
	"EXIT OBSTRUCTED":"ワープ先に障害物",
	"JUMP CANCELLED":"ワープ中止",
	"G   /   RETURN TO ANCHOR":"G で転移前の地点へ帰還",
	"AEGIS    /    WARP + SALVO + BOOST":"AEGIS    ワープ・一斉射・推進を補給",
	"HAVEN    /    REPAIRED + RECHARGED":"HAVEN    修理・補給完了",
	"O    AEGIS    /    REFIT":"O    AEGIS    補給",
	"OCEAN  /  COOLING":"海洋    冷却",
	"RINGS  /  BOOST":"環    ブースト",
	"ECLIPSE  /  ARC":"日食    蓄電",
	"BALANCED":"均等", "DRIVE":"推進", "COOLING":"冷却", "BARRIER":"防御",
	"BALANCED   /   ALL SYSTEMS NORMAL":"均等配分    全系統通常出力",
	"DRIVE   /   FASTER BOOST   /   SLOWER SHIELD":"推進優先    ブースト回復↑  シールド回復↓",
	"COOLING   /   FASTER COOLING   /   SLOWER BOOST":"冷却優先    冷却速度↑  ブースト回復↓",
	"BARRIER   /   FASTER SHIELD   /   SLOWER COOLING":"防御優先    シールド回復↑  冷却速度↓",
	"SIDE BURN    /    NEED 35% BOOST":"横噴射にはブースト35%が必要",
	"RETURN TO FLIGHT ZONE":"作戦空域へ戻れ",

	"AUTO":"自動", "SCREEN":"護衛", "PINCER":"挟撃",
	"AUTO   /   FOLLOW CHIP AI":"自動    各機のAIに従う",
	"SCREEN   /   COVER INBOUND FIRE":"護衛    接近する敵弾を迎撃",
	"PINCER   /   STRIKE REAR ARMOR":"挟撃    背後から攻撃",
	"NO WING DEPLOYED":"僚機未配備",
	"WING    /    FOCUS FIRE":"僚機    集中攻撃",
	"WING    /    INTERCEPT":"僚機    迎撃",
	"SOLAR RAY   /   BREAK AWAY":"光線    射線から離脱",
	"CHARGE   /   STRAFE":"突進    横へ回避",
	"RIFT   /   LEAVE THE MARK":"裂け目    危険圏から離脱",
	"[1]    +15% IMPACT":"[1]    威力 +15%",
	"[2]    +20 SHIELD":"[2]    シールド +20",
	"[3]    FASTER SKILLS":"[3]    スキル再使用を短縮",
	"REBOOT":"再起動", "PHASE DASH":"位相加速", "AEGIS DOME":"防御ドーム",
	"ECHO DECOY":"分身", "SOLAR FLARE":"太陽フレア",
	"FREIGHT RECOVERED    /    +1 UNIT":"貨物を1個奪還",
	"RAIDER DOWN    /    CARGO SECURE":"襲撃機撃破    貨物は無事",
	"LOCK BROKEN    /    CARGO SECURE":"捕捉を振り切った    貨物は無事",
	"DECOY LOCKED":"デコイに誘導成功",
	"CARGO SHIELDED":"防御ドームで貨物を保護",
	"WING JAMMED THE LOCK":"僚機が敵の捕捉を妨害",
	"TETHER CUT    /    CARGO SECURE":"牽引を遮断    貨物は無事",
	"1 UNIT TAKEN    /    THIEF TARGETED":"貨物1個を強奪された    強奪機を捕捉",
	"TAKE DOWN THE THIEF BEFORE HAVEN":"HAVEN到着前に強奪機を撃破",
	"THIEF":"強奪機", "RAIDER":"襲撃機",
	"RAM":"体当たり", "REPAIR":"修理", "SHIELD":"防護",
	"PURSUE":"追跡", "BREAK":"離脱", "FLANK":"側面展開", "ORBIT":"周回",
	"CUT OFF":"先回り", "RETREAT":"退避", "INTERCEPT":"迎撃", "COVER":"援護",
	"SHAKE TAIL":"追跡回避", "PRESS":"追撃", "DODGE":"回避", "SIPHON":"強奪中",
	"AVOID":"障害物回避", "MENDER":"修理機", "RAMMER":"突撃機",
}

const DIFFICULTY := {
	"CADET":"訓練生", "PILOT":"一般", "VETERAN":"熟練", "ACE":"エース", "ECLIPSE":"エクリプス"
}
const RAID := {
	"STRAFE OR BOOST":"横移動か加速",
	"BURN OR SCREEN":"横回避か護衛陣形",
	"BOOST OR Y SCREEN":"加速か Y で護衛",
}

func dynamic(s:String)->String:
	if TEXT.has(s): return TEXT[s]
	match s.get_slice(" ",0):
		"BLUE","RING","UMBRA":
			var mission := s.split("    /    ",true,1)
			if mission.size()==2 and mission[0] in ["BLUE MERIDIAN","RING RUNNER","UMBRA"]:
				return mission[0]+"    /    "+dynamic(mission[1])
			if s.begins_with("RING    /    "): return s.replace("RING","リング")
		"HUNT":
			if s.begins_with("HUNT    /    "): return s.replace("HUNT    /    ","討伐    ")
		"WAVE":
			if s.begins_with("WAVE CLEAR    +"): return s.replace("WAVE CLEAR","撃退成功")
			if s.ends_with(" HOSTILES"): return s.replace("WAVE ","第").replace("    /    ","波    敵機 ").replace(" HOSTILES","機")
		"RESCUE":
			if s.contains(" / 4    •    "):
				return "救助  %s / 4    %s"%[s.split(" ",false)[1],"目標へ" if s.ends_with("GOAL") else "F で誘導"]
		"ESCORT":
			if s.contains("%    /    "): return s.replace("ESCORT    ","護衛  ").replace("    /    ","    残り ")
		"FIRE":
			if s.begins_with("FIRE ON RELAYS    "): return s.replace("FIRE ON RELAYS","中継器を破壊")
		"HAVEN":
			if s.begins_with("HAVEN    /    "): return s.replace("DELIVERED","納品完了").replace("SALVAGE SOLD","回収品売却")
		"IRIS","MOLOCH","ZENITH":
			if s.ends_with("   /   CONTACT"): return s.replace("CONTACT","出現")
			if s.contains("   PHASE "): return s.replace("PHASE ","段階 ")
		"SOLAR","CHARGE","RIFT":
			var message := s.rsplit("   ",true,1)
			if message.size()==2 and TEXT.has(message[0]): return TEXT[message[0]]+"    "+message[1]
		"RAID":
			var parts := s.trim_prefix("RAID   /   ").split("    ")
			if parts.size()==2 and RAID.has(parts[0]): return "襲撃    "+RAID[parts[0]]+"    "+parts[1]
		"CADET","PILOT","VETERAN","ACE","ECLIPSE":
			if s.begins_with("ECLIPSE  /  ARC"): return s.replace("ECLIPSE  /  ARC",TEXT["ECLIPSE  /  ARC"])
			var parts := s.split("    /    ")
			if parts.size()==2:
				var intent := parts[1].split("   ")
				if TEXT.has(intent[0]) or intent[0]=="SENTINEL" or intent[0] in ["IRIS","MOLOCH","ZENITH"]:
					var label:String = "護衛機" if intent[0]=="SENTINEL" else TEXT.get(intent[0],intent[0])
					if intent.size()==2: label += "    "+TEXT.get(intent[1],intent[1])
					return DIFFICULTY[parts[0]]+"    /    "+label
		"THREAD":
			var ring := s.trim_prefix("THREAD RING    /    ")
			if TEXT.has(ring): return "リング通過で "+TEXT[ring]
		"OCEAN","RINGS":
			var key := s.get_slice("    ",0)
			if TEXT.has(key): return s.replace(key,TEXT[key])
		"SALVO":
			if s.begins_with("SALVO    "): return s.replace("SALVO","一斉射")
		"RELEASE":
			if s.ends_with(" LOCKED"): return s.replace("RELEASE    /    ","離して発射    ").replace(" LOCKED","枠捕捉")
		"T","Y":
			var token := s.get_slice("    ",1).get_slice("   ",0)
			if TEXT.has(token): return s.replace(token,TEXT[token])
		"AUTO","SCREEN","PINCER":
			if s.contains("  ×"): return s.replace(s.get_slice(" ",0),TEXT[s.get_slice(" ",0)])
		"1","2","3","4":
			var weapon := s.get_slice("  ",1)
			if TEXT.has(weapon): return s.left(3)+TEXT[weapon]
		"PULSE","LANCE","NOVA","STASIS":
			var weapon := s.get_slice(" ",0)
			if s.ends_with("   /   LMB"): return TEXT[weapon]+"    /    左クリック"
			if s.ends_with("% HEAT"): return s.replace(weapon,TEXT[weapon]).replace("% HEAT","% 熱")
		"FLEET","CAMPAIGN":
			if s.contains(" FPS   P99 "): return s.replace("FLEET 120","編隊120機").replace("CAMPAIGN","通常作戦").replace("ESC EXIT","Esc 終了")
	if s.ends_with(" DEPLOYED"): return s.trim_suffix(" DEPLOYED")+"機を配備中"
	return s
