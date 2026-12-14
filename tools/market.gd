extends SceneTree
var g
var errors := 0

func _initialize():
	run.call_deferred()

func check(ok:bool,reason:String):
	if not ok:
		push_error(reason)
		errors += 1

func key(k:Key,alt:=false):
	var e := InputEventKey.new()
	e.pressed = true
	e.keycode = k
	e.alt_pressed = alt
	g._unhandled_input(e)

func run():
	g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	var m = g.market
	key(KEY_K)
	key(KEY_DOWN)
	key(KEY_ENTER)
	check(g.contract==1 and g.career.deal==1,"signed")
	key(KEY_M)
	key(KEY_ENTER)
	check(g.mode=="market" and m.aboard==0 and g.career.cash==0,"insufficient funds")
	g.career.cash = 500
	key(KEY_RIGHT)
	key(KEY_RIGHT)
	check(m.units==2,"capacity")
	var expected:int = 430+2*m.quote(1)
	key(KEY_ENTER)
	check(g.mode=="play" and g.sector==1 and m.aboard==2 and g.career.cash==430,"purchase")
	key(KEY_Y)
	key(KEY_2,true)
	check(g.squadron.formation==1 and g.linked and not g.arsenal.is_linked(1),"flight inputs")
	g.trade()
	check(g.career.cash==430,"out of range")
	var e := InputEventKey.new()
	e.keycode = KEY_P
	e.pressed = true
	Input.parse_input_event(e)
	Input.flush_buffered_events()
	for i in 1800:
		g._physics_process(1./120.)
		if m.aboard==0: break
	e = e.duplicate()
	e.pressed = false
	Input.parse_input_event(e)
	Input.flush_buffered_events()
	g.trade()
	check(m.port==1 and m.cycle==1 and g.career.cash==expected,"single payout via actual approach")
	var cfg := ConfigFile.new()
	m.write(cfg)
	var loaded = preload("res://market.gd").new()
	loaded.read(cfg)
	check(loaded.port==1 and loaded.cycle==1 and loaded.aboard==0,"manifest round trip")
	key(KEY_ESCAPE)
	key(KEY_M)
	key(KEY_M)
	key(KEY_UP)
	key(KEY_ENTER)
	check(m.aboard==1 and g.sector==0,"return trip")
	var cost_paid:int = g.career.cash
	var prior = g.belt
	key(KEY_ESCAPE)
	key(KEY_T)
	check(g.belt==prior and m.aboard==0 and g.career.cash==cost_paid,"retry does not restore goods or cash")
	if errors==0: print("STARFALL_MARKET_PASS")
	g.finish(1 if errors else 0)
