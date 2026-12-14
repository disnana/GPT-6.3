extends SceneTree
## Run from the project root with godot --headless --script tools/armada.gd.
## No pilot file is read or written. The flight clock is stepped explicitly.
const DT := 1./120.
var g
var errors := 0
var finished := 0

func _initialize():
	call_deferred("run")

func check(ok:bool, what:String):
	if not ok:
		push_error(what)
		errors+=1

func key(k:Key):
	var e:=InputEventKey.new()
	e.keycode=k
	e.pressed=true
	g._unhandled_input(e)

func yard():
	var c=g.career
	key(KEY_Y)
	key(KEY_DOWN)
	key(KEY_ENTER)
	check(g.mode=="yard" and c.frame==0 and c.owned==1,"reject unaffordable blueprint")
	c.cash=120000
	key(KEY_ENTER)
	check(c.frame==1 and c.owned==3 and c.cash==120000-c.COSTS[1],"Swift purchase")
	var balance:int=c.cash
	key(KEY_ENTER)
	check(balance==c.cash,"equipping an owned frame is free")
	key(KEY_ESCAPE)
	key(KEY_L)
	key(KEY_N)
	key(KEY_RIGHT)
	key(KEY_ENTER)
	check(c.roster.size()==3 and c.roster[2].frame==1,"recruit Swift")
	key(KEY_RIGHT)
	key(KEY_ENTER)
	key(KEY_TAB)
	key(KEY_RIGHT)
	key(KEY_RIGHT)
	key(KEY_ENTER)
	check(c.roster[2].chip==1 and c.roster[2].part==2,"hunter with amplifier")
	key(KEY_TAB)
	key(KEY_ENTER)
	check(c.active_count()==2,"standby")
	var saved:=ConfigFile.new()
	var restored:=ConfigFile.new()
	c.write(saved)
	check(restored.parse(saved.encode_to_text())==OK,"fleet save")
	var copy=preload("res://career.gd").new()
	copy.read(restored)
	check(copy.frame==c.frame and copy.owned==c.owned and copy.roster==c.roster and copy.cash==c.cash,"fleet restore")
	key(KEY_ENTER)
	key(KEY_ESCAPE)
	check(g.mode=="title" and c.active_count()==3,"redeploy")
	finished+=1

func armada():
	var c=g.career
	for i in range(c.roster.size(),120):
		c.select_member(i)
		c.choice=i%5
		check(c.outfit(),"recruit "+str(i))
		c.choice=i%5
		check(c.outfit(),"chip "+str(i))
	var wing=g.squadron
	key(KEY_ENTER)
	check(g.friends.size()==120 and wing.pilots.size()==120,"120 pilots deployed")
	var slots:=0
	for mm in wing.batches.values(): slots+=mm.instance_count
	check(slots==120-wing.DETAIL and wing.batches.size()==5,"outer flight batching")
	check(wing.pilots[2].role==1 and wing.pilots[2].strength>1.,"deployed hunter amplification")
	var start:Vector3=g.friends.back().position
	var reload:float=wing.pilots.back().reload
	for i in 12:
		g.time+=DT
		wing.tick(g,DT)
	check(g.friends.back().position!=start and is_equal_approx(wing.pilots.back().reload,reload-12.*DT),"outer pilot update cadence")
	for ally in g.friends: check(ally.transform.is_finite(),"finite wing transform")
	var origin:Transform3D=g.p.transform
	var speed:Vector3=g.p.v
	g.belt.rocks.clear()
	g.belt.rocks.append(Vector4(0,0,-240,5))
	key(KEY_G)
	check(g.jump.windup==0,"blocked exit")
	g.belt.rocks.clear()
	key(KEY_G)
	g.jump.tick(g,.72)
	check(g.p.position.is_equal_approx(Vector3(0,0,-240)) and g.jump.window>0,"jump")
	g.p.v=Vector3.ZERO
	key(KEY_G)
	check(g.p.transform.is_equal_approx(origin) and g.p.v==speed and g.jump.window==0,"return pose and momentum")
	check(g.friends.back().position.is_equal_approx(origin*wing.pilots.back().home),"recall outer formation")
	key(KEY_G)
	check(g.jump.windup==0 and g.jump.cooldown>0,"jump cooldown")
	c.roster.resize(2)
	finished+=1

func skills():
	var c=g.career
	for i in 5:
		c.preview=i
		check(c.equip(),"buy frame "+str(i))
		g.launch(false)
		var e=g.encounter
		g.heat=.8
		g.p.reserve=.1
		g.foes[0].node.position=Vector3(0,0,-105)
		var before:float=g.foes[0].hp
		key(KEY_U)
		check(e.skill_cd==c.DELAY[i],"skill cooldown "+str(i))
		e.update(g,.1)
		match i:
			0: check(g.heat==0 and g.p.reserve==1,"reboot")
			1: check(g.p.v.length()>320. and e.buff>0,"dash")
			2:
				g.hurt_player(1000.)
				check(is_instance_valid(e.shield_fx) and g.shield==c.max_shield(),"aegis")
			3: check(is_instance_valid(e.decoy) and e.decoy.position!=g.p.position,"moving decoy")
			4: check(g.foes[0].hp<before,"solar flare")
		key(KEY_U)
		check(e.skill_cd<c.DELAY[i],"skill cannot retrigger while cooling")
		e.update(g,24.)
		check(e.buff==0 and e.skill_cd==0,"skill expiry")
	c.preview=0
	c.equip()
	finished+=1

func ordnance():
	g.launch(false)
	var s=g.salvo
	g.belt.rocks.clear()
	g.cam.transform=Transform3D.IDENTITY
	for i in g.foes.size():
		var f=g.foes[i]
		f.node.position=Vector3((i-2)*42.,0,-220.) if i<5 else Vector3(0,0,130)
		f.vel=Vector3.ZERO
		f.hp=150
		f.max=150
	g.belt.rocks.append(Vector4(0,0,-45,28))
	for i in 90: s.tick(DT,true)
	s.tick(DT,false)
	check(s.missiles.is_empty() and s.cooldown==0,"occluded contacts cost no reload")
	g.belt.rocks.clear()
	for i in 120: s.tick(DT,true)
	check(s.locks.size()==5,"five visible locks")
	s.tick(DT,false)
	check(s.missiles.size()==5,"simultaneous launch")
	g.fire()
	check(g.cd>0,"primary fire during salvo")
	for i in 180: s.tick(DT,false)
	check(s.missiles.is_empty() and s.cooldown>0,"salvo spent")
	for i in 5: check(g.foes[i].hp<=101,"guided impact "+str(i))
	check(g.foes.back().hp==150,"no rear target")
	g.hp=25
	g.shield=0
	g.p.position=g.orbital.station.position
	g.orbital.tick(DT)
	check(g.hp==57 and g.shield==g.career.max_shield(),"Haven service")
	g.orbital.tick(DT)
	check(g.hp==57,"Haven cooldown")
	finished+=1

func hunt():
	g.title()
	key(KEY_1)
	key(KEY_J)
	check(g.hunt and g.salvo.cooldown==0,"fresh boss sortie")
	var c=g.career
	for i in 3:
		var e=g.encounter
		var f:Dictionary=e.boss
		check(f.type==3+i and e.phase==1,"boss spawn "+str(i))
		for phase in [2,3]:
			f.hp=f.max*(.54 if phase==2 else .22)
			e.step_boss(g,f,DT)
			check(e.phase==phase and g.summons.size()==phase-1,"phase "+str(phase))
		e.timer=0
		e.step_boss(g,f,DT)
		check(e.warning!="" and e.warning_time>0,"attack telegraph")
		g.hit(f,99999.)
		g.mission(DT)
		check(c.last.extra==c.BONUS[c.level]+100 and c.trophies[c.level]&(1<<i),"first boss bounty")
		if i<2:
			key(KEY_ENTER)
			check(g.mode=="draft","perk selection")
			key(KEY_1 if i==0 else KEY_2)
			check(g.mode=="play" and c.temp[i]==1,"perk retained")
	check(g.mode=="win" and c.trophies[c.level]==7,"complete hunt")
	g.title()
	key(KEY_1)
	key(KEY_J)
	check(c.temp==[0,0,0],"temporary perks cleared")
	g.hit(g.encounter.boss,99999.)
	g.mission(DT)
	check(c.last.extra==0,"repeat boss bounty")
	finished+=1

func run():
	g=load("res://main.tscn").instantiate()
	g.practice=true
	root.add_child(g)
	g.set_physics_process(false)
	await physics_frame
	yard()
	armada()
	skills()
	ordnance()
	hunt()
	check(finished==5,"all test groups completed")
	if errors==0: print("STARFALL_ARMADA_PASS")
	g.finish(1 if errors else 0)
