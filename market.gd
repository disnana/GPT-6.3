extends RefCounted
## One paid manifest per sortie. Only the home port and demand cycle survive
## a restart. Quitting with cargo aboard cannot restore the investment.
const GOODS = ["REEF CULTURES","RING TITANIUM","UMBRA OPTICS"]
const CLIENTS = ["PELAGIC LABS","ANVIL FOUNDRY","NIGHTGLASS ARRAY"]
const COST = [35,50,65]
const COLOR = [Color("62ecd7"),Color("ffba66"),Color("be9cff")]
const PORTS = [Vector2(134,190),Vector2(420,89),Vector2(380,329)]
var port := 0
var cycle := 0
var destination := 1
var units := 1
var aboard := 0
var warning := ""

func read(cfg:ConfigFile):
	port = clampi(int(cfg.get_value("exchange","port",0)),0,2)
	cycle = maxi(0,int(cfg.get_value("exchange","shipments",0)))

func write(cfg:ConfigFile):
	cfg.set_value("exchange","port",port)
	cfg.set_value("exchange","shipments",cycle)

func capacity(g)->int:
	return 2+g.career.grade()+(2 if g.career.carrier else 0)

func quote(to:int)->int:
	return COST[port]+[28,42,55][(cycle+to)%3]

func open(g):
	units = 1
	destination = (port+1)%3
	warning = ""
	g.change("market")

func input(g,k:Key):
	warning = ""
	match k:
		KEY_ESCAPE,KEY_M: g.change("title")
		KEY_UP,KEY_DOWN: destination = 3-port-destination
		KEY_LEFT,KEY_RIGHT: units = clampi(units+(1 if k==KEY_RIGHT else -1),1,capacity(g))
		KEY_ENTER,KEY_KP_ENTER:
			var cost:int = units*COST[port]
			if g.career.cash<cost:
				warning = "Need %d more CR. Earn credits on a sortie first."%(cost-g.career.cash)
				g.score_audio.play("denied")
				return
			g.career.cash -= cost
			g.sector = destination
			g.launch(false)
			aboard = units
			g.score_audio.play("buy")
			g.note("FREIGHT LOADED    /    HOLD P FOR HAVEN")

func status(g)->String:
	if aboard==0: return ""
	return "%d x %s    /    %d CR AT HAVEN"%[aboard,GOODS[port],aboard*quote(g.sector)]

func unload(g)->int:
	if aboard==0 or g.sector!=destination or g.hp<=0: return 0
	var sale := aboard*quote(destination)
	aboard = 0
	port = destination
	cycle += 1
	return sale

func draw(h):
	var g = h.g
	var p := Vector2(h.size.x*.5-560,h.size.y*.5-300)
	h.draw_rect(Rect2(Vector2.ZERO,h.size),Color("040b18f4"))
	h.label("HAVEN   /   FREIGHT EXCHANGE",p+Vector2(0,40),30)
	h.label("%d CR    /    %d DELIVERIES"%[g.career.cash,cycle],p+Vector2(1120,38),18,h.AQUA,1)
	h.draw_line(p+Vector2(0,62),p+Vector2(1120,62),h.FAINT)
	var map := p+Vector2(0,96)
	h.draw_rect(Rect2(map,Vector2(582,414)),Color("0a192c"))
	for i in 5:
		h.draw_arc(map+Vector2(282,208),44+i*39,0,TAU,96,Color(h.FAINT,.28),1,true)
	for i in 3:
		var a:Vector2 = map+PORTS[i]
		h.draw_dashed_line(a,map+PORTS[(i+1)%3],h.FAINT,1,6)
	var start:Vector2 = map+PORTS[port]
	var end:Vector2 = map+PORTS[destination]
	h.draw_line(start,end,h.AQUA,2,true)
	h.draw_circle(start.lerp(end,fmod(h.clock*.35,1.)),5,h.ICE)
	for i in 3:
		var a:Vector2 = map+PORTS[i]
		h.draw_circle(a,26,Color("0a192c"))
		h.draw_circle(a,21,COLOR[i])
		h.draw_circle(a+Vector2(6,0),17,COLOR[i].darkened(.55))
		if i==destination: h.draw_arc(a,31,0,TAU,60,h.AQUA,2,true)
		h.label(g.NAMES[i],a+Vector2.DOWN*53,16,COLOR[i],.5)
		h.label("HOME PORT" if i==port else "%d CR / UNIT"%quote(i),a+Vector2.DOWN*74,13,h.STEEL,.5)
	var b := p+Vector2(630,120)
	var cost:int = units*COST[port]
	var revenue := units*quote(destination)
	h.label("EXPORT   /   "+GOODS[port],b,17,COLOR[port])
	h.label(g.NAMES[destination],b+Vector2.DOWN*54,32)
	h.label("Consignee    /    "+CLIENTS[destination],b+Vector2.DOWN*88,17,h.STEEL)
	h.label("LOAD    %d / %d     •     %d CR EACH"%[units,capacity(g),COST[port]],b+Vector2.DOWN*143,17)
	h.meter(b+Vector2.DOWN*161,490,7,float(units)/capacity(g),h.AQUA,capacity(g))
	for i in 3:
		var line := b+Vector2.DOWN*(211+36*i)
		h.label(["Purchase","HAVEN payout","Net profit"][i],line,18,h.STEEL)
		h.label("%+d CR"%[-cost,revenue,revenue-cost][i],line+Vector2.RIGHT*490,19,h.AQUA if i else h.AMBER,1)
	h.label("Hold HAVEN in More to deliver within 104 m." if g.mobile else "Hold P to deliver within 104 m before mission end.",b+Vector2.DOWN*343,16)
	h.label("Undelivered freight is lost on exit, restart or defeat.",b+Vector2.DOWN*371,16,h.AMBER)
	h.label(warning if warning else ("Pirates target loads of 2+. Break lock or use SCREEN." if units>=2 else "Capacity grows with license rank. AEGIS adds two slots."),p+Vector2.DOWN*547,16,h.RED if warning else h.STEEL)
	h.label("Tap a destination, then choose how many units to carry." if g.mobile else "UP / DOWN   Route        LEFT / RIGHT   Load        ENTER   Buy & launch        ESC   Back",p+Vector2.DOWN*590,18,h.AQUA)
