extends SceneTree
var errors := 0
func _initialize(): run.call_deferred()
func check(ok:bool,msg:String):
	if not ok:
		errors += 1
		push_error(msg)

func run():
	var g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	g.launch(false)
	var f:Dictionary = g.foes[3]
	f.node.position = Vector3.FORWARD*100.
	g.target = f
	var hull:float = f.hp-f.field
	g.hit(f,10.,0)
	check(f.field==14. and f.hp-f.field==hull,"pulse strips shield before hull")
	g.hit(f,7.,0)
	check(f.field==0 and f.opening>0 and f.hp==hull,"break opens attack window")
	g.brain.think(g,f,g.p.position,g.p.v,false)
	check(f.intent=="DISENGAGE","withdraw")
	g.hit(f,10.,0)
	check(is_equal_approx(f.hp,hull-16.5),"close pressure")
	f.node.position=Vector3.FORWARD*130.
	g.hit(f,10.,0)
	check(is_equal_approx(f.hp,hull-26.5),"outside range")
	for i in 1080: g.barrier.step(f,1./120.)
	check(f.opening==0 and f.field>30. and is_equal_approx(f.hp-f.field,hull-26.5),"only field can regenerate")
	g.touch_key(KEY_L)
	var velocity:Vector3 = g.p.v
	for i in 70: g.p.step(1./120.,Vector2.RIGHT,Vector3.ZERO,0.,false,false)
	check(g.p.free_flight and g.p.v==velocity and absf(g.p.basis.z.x)>.8,"rotating without pulling velocity")
	var r = g.reactor
	g.p.priority = g.p.COOLING
	r.energy = 50.
	g.heat = .15
	r.tick(g,2.)
	check(not r.cold,"hot engine")
	g.heat = 0.
	r.tick(g,1.)
	var energy:float = r.energy
	var contact:Vector3 = g.p.position
	g.p.position += Vector3.RIGHT*16.
	r.tick(g,.3)
	check(r.cold and r.last_contact==contact and r.energy==energy,"cold drift freezes contact and generation")
	check(r.hidden_from(g.p.position+Vector3.UP*181.,g.p.position) and not r.hidden_from(g.p.position+Vector3.UP*179.,g.p.position),"sensor range")
	# A ramming drone reaching stale coordinates cannot damage a distant ship.
	g.p.position = contact+Vector3.RIGHT*260.
	f.node.position = contact
	f.type = 2
	f.aux = 0.
	f.think = 0.
	var shield:float = g.shield
	g.combat(1./120.)
	check(g.shield==shield and f.aux==0. and f.node.basis.is_finite(),"no collision at stale contact")
	g.arsenal.trigger(g)
	check(not r.cold and r.settle==0.,"firing reveals ship")
	g.touch_key(KEY_L)
	check(not g.p.free_flight,"resume assist")
	g.pods.pop_back()
	g.comms.tick(g,2.)
	check(g.comms.line==g.comms.RESCUE,"survivor message")
	g.launch(false)
	check(g.comms.line.is_empty(),"clear stale radio")
	if not errors: print("STARFALL_FIGHTER_PASS")
	g.finish(1 if errors else 0)
