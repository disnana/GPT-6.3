extends SceneTree
## Fixed physics steps, no live pilot data. Boss damage comes solely from wing AI.
const DT := 1./120.
var g
var errors := 0
var victories := 0

func _initialize():
	call_deferred("run")

func check(ok:bool,why:String):
	if not ok:
		errors += 1
		push_error(why)

func cycle():
	var e := InputEventKey.new()
	e.pressed = true
	e.keycode = KEY_Y
	g._unhandled_input(e)

func escort():
	g.sector = 1
	g.career.level = 2
	g.launch(false)
	var wing = g.squadron
	cycle()
	check(wing.formation_name()=="SCREEN","formation toggle")
	var center:Vector3 = g.capital.position
	for offset in [Vector3(0,0,-36),Vector3(0,0,-64),Vector3(40,0,-24)]:
		g.shots.append({"pos":center+offset,"v":Vector3.BACK*325,"bomb":true})
	wing.tick(g,DT)
	check(g.shots.size()==2 and g.shots[0].pos.z==center.z-64 and g.points==20,"closest collision first")
	for i in 90:
		g.time += DT
		wing.tick(g,DT)
	check(g.shots.size()==1 and g.points==40,"passing shots ignored")
	check(g.friends[0].position.distance_to(center)<100,"screen orbits cargo")
	cycle()
	check(wing.formation_name()=="PINCER","pincer selected")
	g.belt.rocks.clear()
	var bomber: Dictionary = g.foes[0]
	g.target = g.foes[1]
	for i in 2:
		g.friends[i].transform = bomber.node.transform*Transform3D(Basis.IDENTITY,wing.pilots[i].flank)
		wing.pilots[i].reload = 0.
	var life:float = bomber.hp
	wing.tick(g,DT)
	check(is_equal_approx(life-bomber.hp,2.*7.*1.65),"rear bonus and bomber priority")
	g.brain.think(g,bomber,center,Vector3.FORWARD*27,true)
	check(bomber.intent=="SHAKE TAIL" and not g.brain.can_fire(g,bomber),"veteran breaks off")
	g.command()
	life = g.target.hp
	wing.pilots[0].reload = 0.
	wing.tick(g,DT)
	check(g.target.hp<life and wing.formation_name()=="PINCER","focus overrides formation")

func solo():
	for entry in g.career.roster: entry.active = false
	g.launch(false)
	cycle()
	check(g.squadron.formation_name()=="AUTO" and g.friends.is_empty(),"no phantom wing")
	for entry in g.career.roster: entry.active = true

func hunt():
	g.career.level = 1
	while g.career.roster.size()<120:
		g.career.roster.append(g.career.wing(g.career.roster.size()%5))
	for id in 3:
		g.sector = id
		g.launch(false,true)
		check(g.squadron.formation_name()=="AUTO","formation reset")
		cycle()
		cycle()
		for i in 1800:
			g.time += DT
			g.hurt -= DT
			g.combat(DT)
			g.mission(DT)
			if g.mode!="play": break
		print("Fleet vs ",g.encounter.BOSS[id],"  ",g.time,"s  ",g.mode)
		if g.encounter.boss.is_empty() and g.hp>0 and g.mode in ["clear","win"]:
			victories += 1
		for ally in g.friends:
			check(ally.transform.is_finite(),"finite transform")

func run():
	g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	await physics_frame
	escort()
	solo()
	hunt()
	check(victories==3,"all three boss kills by fleet")
	if errors==0: print("STARFALL_FORMATION_PASS")
	g.finish(1 if errors else 0)
