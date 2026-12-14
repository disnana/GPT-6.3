extends SceneTree

var errors := 0

func _initialize():
	call_deferred("run")

func check(ok:bool,what:String):
	if not ok:
		push_error(what)
		errors+=1

func key(down:bool,code:=KEY_O):
	var e:=InputEventKey.new()
	e.keycode = code
	e.pressed = down
	Input.parse_input_event(e)
	Input.flush_buffered_events()

func run():
	var g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	var port = g.orbital
	for sector in 3:
		g.sector = sector
		g.launch(false)
		for rock:Vector4 in g.belt.rocks:
			var p := Vector3(rock.x,rock.y,rock.z)
			var nearest := Geometry3D.get_closest_point_to_segment(p,Vector3.ZERO,port.station.position)
			check(nearest.distance_to(p)>rock.w+10.,"clear approach %d"%sector)
		g.p.position = port.station.to_global(Vector3.BACK*120.)
		port.tick(.01)
		g.p.position = port.station.to_global(Vector3.FORWARD*120.)
		port.tick(.01)
		check(port.current==0.,"warp skips ring")
		g.p.position = port.station.to_global(Vector3.FORWARD)
		port.tick(.01)
		g.p.position = port.station.to_global(Vector3.BACK)
		port.tick(.01)
		check(port.current>11. and not port.channel.visible,"continuous passage")
		g.heat=.9
		g.charge=.3
		g.p.reserve=.2
		port.cooldown=10.
		g.p.position = port.station.to_global(Vector3.FORWARD)
		port.tick(1.)
		check(port.current<11.,"no stacking")
		match sector:
			0: check(is_equal_approx(g.heat,.58),"cooling")
			1: check(is_equal_approx(g.p.reserve,.5),"boost")
			2: check(is_equal_approx(g.charge,.44),"arc")
		port.tick(30.)
		check(port.current==0. and port.channel.visible,"recharged ring")
	port.reset(true)
	var initial:Vector3 = port.recovery_point()
	key(true)
	port.tick(.1)
	check(initial.is_equal_approx(port.recovery_point()) and port.deck.visible,"rendezvous holds position")
	g.jump.cooldown = 7.
	g.jump.window = 1.
	g.salvo.cooldown = 2.
	g.p.reserve = .2
	g.p.locked = true
	g.p.position = initial
	port.tick(.01)
	check(g.jump.cooldown==0 and g.jump.window==1 and g.salvo.cooldown==0 and g.p.reserve==1. and not g.p.locked,"refit preserves anchor")
	g.salvo.cooldown=2.
	port.tick(.01)
	check(g.salvo.cooldown==2.,"deck cooldown")
	key(false)
	port.tick(.1)
	check(not initial.is_equal_approx(port.recovery_point()),"follow resumes")
	# Verify both approaches with real 120 Hz steering from launch.
	for sector in 3:
		g.sector = sector
		g.launch(false)
		key(true,KEY_P)
		for i in 1800:
			g.controls(1./120)
			port.tick(1./120)
			g.collide()
			if port.current>0: break
		key(false,KEY_P)
		check(port.current>0 and g.intact,"station approach %d"%sector)
	g.career.carrier = true
	g.launch(false)
	key(true)
	for i in 720:
		g.controls(1./120)
		port.tick(1./120)
		if port.refill>0: break
	key(false)
	check(port.refill>0,"carrier approach")
	if not errors: print("STARFALL_ORBIT_PASS")
	g.finish(1 if errors else 0)
