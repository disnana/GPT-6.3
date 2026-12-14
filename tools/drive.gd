extends SceneTree

const DT := 1./120
var errors := 0
var g
var d

func _initialize():
	call_deferred("run")

func check(ok:bool,why:String):
	if not ok:
		push_error(why)
		errors += 1

func advance(n:int,turn:=0.):
	for i in n:
		g.p.step(DT,Vector2(turn,0),Vector3.ZERO,0,false,false)
		d.tick(g,DT)
		g.reactor.tick(g,DT)

func prepare():
	d.reset()
	g.p.reset()
	g.belt.rocks.clear()
	g.reactor.reset()
	g.orbital.station.position = Vector3(500,0,0)
	g.orbital.flagship.hide()
	g.hurt = 0.

func run():
	g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	g.launch(false)
	d = g.drive
	prepare()
	g.jump.window = .5
	g.touch_key(KEY_H)
	check(not d.active(),"respect return anchor")
	g.jump.window = 0.
	g.reactor.energy = 34.
	g.touch_key(KEY_H)
	check(not d.active(),"minimum energy")
	g.reactor.reset()
	g.touch_key(KEY_H)
	advance(25)
	g.touch_key(KEY_H)
	check(not d.active() and g.reactor.energy==100,"manual cancellation is free")
	g.touch_key(KEY_H)
	g.hurt = .42
	advance(1)
	check(not d.active() and g.reactor.energy==100,"damage interrupts spool")
	prepare()
	g.belt.rocks.append(Vector4(0,0,-135,25))
	g.touch_key(KEY_H)
	advance(90)
	check(not d.active() and g.reactor.energy==100,"blocked lane costs nothing")
	prepare()
	g.touch_key(KEY_H)
	g.touch_key(KEY_G)
	check(g.jump.windup==0 and d.active(),"cannot jump during spool")
	advance(160)
	check(g.reactor.energy==65 and g.p.v.length()>550,"paid once and reached cruise")
	advance(18,.6)
	check(g.p.position.x>3.,"steer while cruising")
	g.touch_key(KEY_H)
	advance(50)
	check(not d.active() and d.cooldown>0 and g.p.v.length()<100,"manual brake")
	g.touch_key(KEY_H)
	check(not d.active(),"cooldown enforced")
	prepare()
	g.belt.rocks.append(Vector4(0,0,-570,12))
	g.touch_key(KEY_H)
	advance(90)
	for i in 230:
		if not d.active(): break
		advance(1)
	check(not d.active() and g.p.position.z> -547. and g.p.position.z< -480.,"asteroid auto brake")
	prepare()
	g.orbital.station.position = Vector3(0,0,-610)
	g.touch_key(KEY_H)
	advance(90)
	for i in 230:
		if not d.active(): break
		advance(1)
	check(not d.active() and g.p.position.z> -511. and g.p.position.z< -430.,"HAVEN approach")
	prepare()
	g.encounter.boss = g.foes[0]
	g.encounter.boss.node.position = Vector3(0,0,-237)
	g.touch_key(KEY_H)
	advance(90)
	check(not d.active() and g.reactor.energy==100,"boss exclusion zone")
	g.encounter.boss = {}
	prepare()
	g.orbital.flagship.show()
	g.orbital.flagship.position = Vector3(0,0,-238)
	g.touch_key(KEY_H)
	advance(90)
	check(not d.active() and g.reactor.energy==100,"carrier exclusion zone")
	prepare()
	g.touch_key(KEY_H)
	advance(345)
	check(not d.active() and g.p.position.z< -900. and g.p.position.z> -1050.,"finite flight")
	check(g.jumps==0 and g.jump.window==0 and g.hurt<=0,"no teleport credit or protection")
	prepare()
	g.p.position = Vector3(0,0,-750)
	g.touch_key(KEY_H)
	advance(250)
	check(not d.active() and g.p.position.length()<1360 and g.p.basis.z.z>.99,"boundary auto brake")
	if not errors: print("STARFALL_DRIVE_PASS")
	g.finish(1 if errors else 0)
