extends RefCounted
## Ambient radio only. No simulation RNG, audio triggers or changes to the pilot.
const DISPATCH = [
	[],
	["NIA   /   The medics kept your channel open.","ニア　医療班が君の回線を空けておいたよ。"],
	["IVES   /   Same deal. Paint scratches are fine.","イヴス　いつも通り、塗装の傷は大目に見るよ。"],
	["SOL   /   Your last chart got us home.","ソル　前の星図のおかげで帰れたよ。"],
	["ROOK   /   Same quiet channel as last time.","ルーク　前と同じ秘密回線でいこう。"],
	["MIRA   /   We set our clocks by your runs.","ミラ　君の到着で時計を合わせてるよ。"]
]
const RESCUE = ["KAI   /   I heard your engines through the hull.","カイ　船体越しに君のエンジンが聞こえた。"]
const RESCUED = ["KAI   /   All four here. I owe you dinner.","カイ　4人そろった。飯は俺のおごりだ。"]
const DISTRESS = ["VERA   /   Cargo deck hit! Stay with us!","ヴェラ　貨物区画に被弾！　そばにいて！"]
const RELAYS = ["ROOK   /   Relays dark. Line up with the core.","ルーク　中継器沈黙。中枢に軸を合わせろ。"]
const DELIVERY = [
	["HAVEN   /   The lab crew sends their thanks.","HAVEN　研究班からお礼の伝言だよ。"],
	["HAVEN   /   The foundry can run all night.","HAVEN　これで朝まで炉を回せる。"],
	["HAVEN   /   Night shift signed for your load.","HAVEN　夜勤班が積荷を受け取ったよ。"]
]
const ESCORT = ["VERA   /   We ground extra coffee for you.","ヴェラ　船員みんなで君の分の豆も挽いたよ。"]
const CARRIER = ["AEGIS   /   Your bunk is still by the window.","AEGIS　君の寝台はいつもの窓際だ。"]
const WING = ["PIP   /   Three in a row! Save one for me.","ピップ　3連続！　私の分も残してよ。"]
const SOLO = ["SHIP   /   Salvage logged. Saving for a home?","船内AI　回収品を記録。マイホーム貯金ですか？"]
const WARP = ["PIP   /   Still with you. So is my breakfast.","ピップ　ついてきたよ。朝食も無事。"]
const BROKER = ["MIRA   /   Payment clears at HAVEN.","ミラ　代金は HAVEN で受け取ってね。"]
const CRITICAL = ["SHIP   /   Hull critical. Try HAVEN for repairs.","船内AI　船体危険。HAVEN での修理を推奨。"]

var line := []
var remaining := 0.
var delay := 0.
var deliveries := 0
var spoken := {}

func reset(g):
	line = []
	remaining = 0.
	delay = 1.9
	deliveries = g.market.cycle
	spoken.clear()

func transmit(id:String,words:Array):
	spoken[id] = true
	line = words
	remaining = 3.2
	delay = 8.

func tick(g,dt:float):
	remaining = maxf(0.,remaining-dt)
	delay = maxf(0.,delay-dt)
	if g.mode!="play" or g.hp<=0: return
	var mission:bool = not g.endless and not g.hunt
	# A fresh delivery and a damaged transport can break the quiet period.
	if g.market.cycle>deliveries:
		deliveries = g.market.cycle
		transmit("delivery",DELIVERY[g.market.port])
		return
	if mission and g.sector==1 and g.cargo<75 and not spoken.has("distress"):
		transmit("distress",DISTRESS)
		return
	if delay>0 or not g.encounter.raider.is_empty() or g.encounter.warning!="": return
	if g.hp<.3*g.career.HULL[g.career.frame] and not spoken.has("critical"):
		transmit("critical",CRITICAL)
	elif mission and g.sector==0 and g.pods.is_empty() and not spoken.has("safe"):
		transmit("safe",RESCUED)
	elif mission and g.sector==0 and g.pods.size() in [1,2,3] and not spoken.has("rescue"):
		transmit("rescue",RESCUE)
	elif mission and g.sector==2 and g.pods.is_empty() and g.step==0 and not spoken.has("relays"):
		transmit("relays",RELAYS)
	elif g.time<6 and not g.endless and g.contract and g.career.client_tier(g.contract)>0:
		transmit("client",DISPATCH[g.contract])
	elif g.time<6 and g.market.aboard>0:
		transmit("broker",BROKER)
	elif g.time<6 and mission and g.sector==1 and g.cargo==100:
		transmit("escort",ESCORT)
	elif g.time<6 and g.career.carrier:
		transmit("carrier",CARRIER)
	elif not g.friends.is_empty():
		if g.chain>=3 and not spoken.has("chain"): transmit("chain",WING)
		elif g.jump.window>1.5 and not spoken.has("jump"): transmit("jump",WARP)
	elif g.salvage>=3 and not spoken.has("salvage"):
		transmit("salvage",SOLO)

func draw(h):
	if remaining<=0 or line.is_empty(): return
	var g = h.g
	if g.mode!="play" or not g.encounter.raider.is_empty() or g.encounter.warning!="": return
	if not g.encounter.boss.is_empty() and g.notice>0: return
	if g.mobile and g.pad.expanded: return
	var text:String = line[1 if g.lang.japanese else 0]
	var cx:float = h.size.x*.5
	var y := 161. if g.mobile else 165.
	var limit := 430.
	if g.mobile: limit = minf(limit,2.*(cx-g.safe_rect().position.x-400.))
	var font:Font = h.ui_font()
	var pt := 16
	var width := font.get_string_size(text,HORIZONTAL_ALIGNMENT_LEFT,-1,pt).x+26.
	while width>limit and pt>13:
		pt -= 1
		width = font.get_string_size(text,HORIZONTAL_ALIGNMENT_LEFT,-1,pt).x+26.
	if width>limit: return
	var alpha := minf(1.,remaining*3.)
	var box := Rect2(cx-width*.5,y-16,width,30)
	h.draw_rect(box,Color(h.INK,.87*alpha))
	h.draw_rect(Rect2(box.position,Vector2(3,30)),Color(h.AQUA,alpha))
	h.label(text,Vector2(cx,y+5),pt,Color(h.ICE,alpha),.5)
