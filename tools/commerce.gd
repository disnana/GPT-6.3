extends SceneTree
var errors := 0
func _initialize(): call_deferred("run")

func verify(ok:bool,what:String):
	if not ok:
		push_error(what)
		errors += 1

func run():
	var g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	var a = g.career
	a.carrier = true
	a.level = 0
	g.contract = 1
	g.launch(false)
	g.linked = true
	g.fire()
	verify(g.arsenal.timers.min()>0 and is_equal_approx(g.heat,.89845) and not g.jammed,"linked shot and heat")
	g.p.position = g.orbital.station.position
	g.hp = 40
	g.jammed = true
	g.orbital.tick(.01)
	verify(g.orbital.flagship.visible and g.hp==72 and not g.jammed,"dock repair")
	g.salvage = 4
	g.trade()
	g.trade()
	verify(a.cash==40 and g.banked==40 and g.salvage==0,"station single payment")
	g.salvage = 5
	g.change("lost")
	verify(a.cash==40 and a.last.lost==5 and a.reputation==0,"banked credits survive")
	g.launch(false)
	g.salvage = 4
	g.complete()
	verify(a.cash==40+370+88+50 and a.reputation==95,"bonus and extraction")
	g.launch(false)
	g.complete()
	verify(a.grade()==1 and a.rate()==11 and a.cash==856,"promotion and repeat")
	var cfg = ConfigFile.new()
	a.write(cfg)
	var loaded = preload("res://career.gd").new()
	loaded.read(cfg)
	verify(loaded.reputation==190 and loaded.carrier and loaded.cash==856,"pilot round trip")
	if not errors: print("STARFALL_COMMERCE_PASS")
	g.finish(1 if errors else 0)
