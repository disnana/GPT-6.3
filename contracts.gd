extends RefCounted
## Standing orders apply to each sector until the pilot signs a different one.
const NAMES = ["FREE FLIGHT","SMALL CREW","UNSCATHED","WARP ACE","SOLO","EXPRESS"]
const ISSUERS = ["HAVEN DISPATCH","LANTERN RELIEF","ORBITAL MUTUAL","PARALLAX SURVEY","NIGHTJAR BUREAU","SUNDIAL COURIERS"]
# Each issuer's dispatch changes as the pilot earns their trust.
const REQUESTS = [
	[
		"Fly on your own terms. Standard rates apply.",
		"Keep our evacuation lanes clear for medical craft.",
		"Our underwriters need a clean hull inspection.",
		"Map the drift between successive jump anchors.",
		"One drive signature can slip past their observers.",
		"The next transmission window is closing fast."
	],
	[
		"",
		"The night medics asked for your flight again.",
		"Our risk desk asks for your flight log by name.",
		"Your last survey found a safe lane past the ice.",
		"Your callsign is off the public manifests.",
		"Our relay crews now set their clocks by you."
	],
	[
		"",
		"We saved a berth for you on the hospital ring.",
		"The guild wants to use your flight log in training.",
		"We named the new passage after your ship.",
		"Only you and our director have the full route.",
		"The embassy sealed this dispatch for your eyes."
	],
	[
		"",
		"The children on Ward Six painted your ship.",
		"Your flying set the new standard for the fleet.",
		"We put your name on every chart we publish.",
		"You have a seat at the bureau's midnight table.",
		"The relay bears your callsign above its doors."
	]
]
const OBJECTIVES = [
	"No additional conditions. Cancel any standing order.",
	"Deploy no more than two wingmates. Carrier permitted.",
	"Take no hull damage. Repairs cannot erase a breach.",
	"Complete two outbound jumps. Returns do not count.",
	"Leave all wingmates and your carrier at HAVEN.",
	"Finish the sector in less than 45 seconds."
]
const SECTORS = ["BLUE MERIDIAN","RING RUNNER","UMBRA"]
var cursor := 0

func open(g):
	cursor = g.contract
	g.change("contracts")

func input(g,k:Key):
	match k:
		KEY_UP,KEY_DOWN:
			cursor = posmod(cursor+(1 if k==KEY_DOWN else -1),NAMES.size())
		KEY_ESCAPE:
			g.change("title")
		KEY_ENTER,KEY_KP_ENTER:
			if not g.career.unlocked(cursor):
				g.score_audio.play("denied")
				return
			g.contract = cursor
			g.career.deal = cursor
			g.score_audio.play("buy")
			g.change("title")

func progress(g)->String:
	var status := ""
	match g.contract:
		1: status = "%d / 2 WINGMATES"%g.friends.size()
		2: status = "INTACT" if g.intact else "BREACHED"
		3: status = "%d / 2 JUMPS"%mini(g.jumps,2)
		4: status = "ALONE" if g.contract_met() else "ALLIES PRESENT"
		5: status = "%.1f s LEFT"%maxf(0,45.-g.time) if g.time<45. else "EXPIRED"
	return "%s   +%d%%   /   %s"%[NAMES[g.contract],g.career.deal_percent(g.contract),status]

func guidance(c)->String:
	if not c.unlocked(cursor):
		var i:int = c.DEAL_GRADE[cursor]
		return "LICENSE %s REQUIRED    /    %d REP TO GO"%[c.GRADES[i],c.THRESHOLDS[i]-c.reputation]
	if cursor==1 and c.active_count()>2: return "Squad   /   Deploy no more than two wingmates."
	if cursor==4 and (c.active_count()>0 or c.carrier): return "Stand down all wingmates and disable the carrier."
	return ""

func draw(h):
	var g = h.g
	var c = g.career
	var p := Vector2(h.size.x*.5-564,h.size.y*.5-295)
	h.draw_rect(Rect2(Vector2.ZERO,h.size),Color("030b19ed"))
	h.label("CONTRACT BOARD",p+Vector2(0,32),32)
	h.label(c.standing(),p+Vector2(1128,31),18,h.AQUA,1)
	h.draw_line(p+Vector2(0,55),p+Vector2(1128,55),h.FAINT)
	h.label("STANDING ORDER",p+Vector2(14,94),14,h.STEEL)
	h.label("PREMIUM",p+Vector2(433,94),14,h.STEEL,1)
	for i in NAMES.size():
		var row := p+Vector2(0,114+i*68)
		var ink:Color = h.AQUA if i==cursor else h.ICE
		var reward := "+%d%%"%c.deal_percent(i) if i else "BASE"
		if not c.unlocked(i):
			ink = h.STEEL
			reward = "LIC. "+c.GRADES[c.DEAL_GRADE[i]]
		h.dock.stripe(h,row,450,60,h.AQUA,i==cursor)
		h.label(NAMES[i],row+Vector2(16,26),18,ink)
		h.label(ISSUERS[i],row+Vector2(16,47),13,h.STEEL)
		if g.contract==i: h.label("SIGNED",row+Vector2(250,36),13,h.AQUA)
		h.label(reward,row+Vector2(433,36),16,ink,1)
	var q := p+Vector2(505,94)
	h.label(ISSUERS[cursor],q,15,h.AMBER)
	var tier:int = c.client_tier(cursor)
	if cursor:
		h.label("%s    /    %d COMPLETED"%[c.CLIENT_TIERS[tier],c.fulfilled[cursor]],q+Vector2(623,0),14,h.AMBER,1)
		var terms := "+%d%% BASE   +   %d%% LOYALTY"%[c.DEAL_PERCENT[cursor],c.CLIENT_POINTS[tier]]
		h.label(terms,q+Vector2(0,113),14,h.STEEL)
		var target := "MAX LOYALTY"
		if tier+1<c.CLIENT_TIERS.size():
			target = "%d MORE FOR %s   /   +%d%% TOTAL"%[c.CLIENT_TARGETS[tier+1]-c.fulfilled[cursor],c.CLIENT_TIERS[tier+1],c.DEAL_PERCENT[cursor]+c.CLIENT_POINTS[tier+1]]
		h.label(target,q+Vector2(623,113),14,h.AMBER,1)
	h.label(REQUESTS[tier][cursor],q+Vector2(0,45),20)
	h.label(OBJECTIVES[cursor],q+Vector2(0,82),17,h.AQUA)
	h.label(SECTORS[g.sector]+"     /     "+c.LEVELS[c.level],q+Vector2(0,145),15,h.STEEL)
	h.label("CLEAR ESTIMATE",q+Vector2(623,145),14,h.STEEL,1)
	for i in 2:
		var row := q+Vector2(0,164+55*i)
		var first:int = c.first_bonus(g.sector,i==1)
		h.draw_rect(Rect2(row,Vector2(623,51)),Color(h.STEEL,.075))
		h.label(["MISSION","BOSS HUNT"][i],row+Vector2(15,32),17)
		if first: h.label("INCL. FIRST +%d"%first,row+Vector2(201,32),14,h.STEEL)
		h.label("%d CR"%c.quote(cursor,g.sector,i==1),row+Vector2(607,33),21,h.AMBER,1)
	h.label("Excludes kills and salvage. Premium applies to base pay and kills.",q+Vector2(0,305),15,h.STEEL)
	h.label("Meet the order on each clear for +25 REP. Endless flights excluded." if cursor else "Standard reputation per clear.",q+Vector2(0,332),15,h.STEEL)
	var hint := guidance(c)
	h.label(hint if hint!="" else "READY TO SIGN",q+Vector2(0,399),16,h.AMBER if hint!="" else h.AQUA)
	h.draw_line(p+Vector2(0,538),p+Vector2(1128,538),h.FAINT)
	h.label("Tap a client, then Sign order. Choose Free Flight to cancel." if g.mobile else "UP / DOWN    Browse          ENTER    Sign order          ESC    Keep current order",p+Vector2(564,580),16,h.AQUA,.5)
