extends SceneTree
var errors := 0

func _initialize():
	call_deferred("run")

func check(ok:bool,why:String):
	if not ok:
		push_error(why)
		errors += 1

func run():
	var g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	g.launch(false)
	g.linked = true
	var a = g.arsenal
	a.index = 3
	check(a.toggle_link(1) and a.toggle_link(2),"configure pulse and stasis")
	var forecast:float = a.preview_heat(g)
	g.fire()
	check(is_equal_approx(forecast,.317*.95) and is_equal_approx(g.heat,forecast),"linked cost")
	check(a.timers[0]>0 and a.timers[3]>0 and a.timers[1]==0 and a.timers[2]==0,"only selected channels")
	check(a.index==3 and a.toggle_link(3) and not a.toggle_link(0),"preserve selection and one active channel")
	a.reset()
	check(a.is_linked(0) and not a.is_linked(3),"keep links between sorties")
	for i in [1,2,3]: a.toggle_link(i)
	a.timers[2] = .4
	g.cd = 0
	g.heat = .8
	forecast = a.preview_heat(g)
	g.fire()
	check(g.jammed and is_equal_approx(g.heat,forecast),"warn on hot burst")
	check(a.timers[2]==.4 and a.timers.min()>0,"fire every ready channel before jamming")
	g.launch(false)
	a.overdrive = 1.
	check(a.preview_heat(g)==0,"ascension preview")
	g.fire()
	check(a.timers.min()>0 and g.heat==0,"ascension burst")
	g.belt.rocks.clear()
	g.foes[0].node.position = Vector3(0,0,-110)
	g.salvo.locks.append(g.foes[0])
	g.jump.press(g)
	var fov:float = g.cam.fov
	g.jump.tick(g,.7)
	check(g.jump.ring and g.jump.ring.position.is_equal_approx(g.jump.origin.origin),"anchor retained")
	check(g.salvo.locks.is_empty() and g.cam.fov==fov,"clear rear lock without lens snap")
	g.p.view(.1)
	check(g.cam.fov>fov,"warp lens pulse")
	g.jump.tick(g,3.)
	check(g.jump.ring==null and g.jump.window==0,"anchor expired")
	if not errors: print("STARFALL_LINKED_PASS")
	g.finish(1 if errors else 0)
