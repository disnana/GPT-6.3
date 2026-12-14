extends SceneTree
var errors := 0
const Career = preload("res://career.gd")
var g

func check(ok:bool,what:String):
	if not ok:
		push_error(what)
		errors += 1

func _initialize(): call_deferred("run")

func key(k:Key):
	var event := InputEventKey.new()
	event.keycode = k
	event.pressed = true
	g._unhandled_input(event)

func economy():
	var expected := [370,516,704,965,1360]
	for rank in 5:
		var c = Career.new()
		c.level = rank
		check(c.award(0,0,120,true)==expected[rank],"first clear "+str(rank))
		check(c.award(0,0,120,true)==0,"duplicate stage settlement")
		c.begin()
		check(c.award(0,0,120,true)==expected[rank]-c.BONUS[rank],"repeat bonus")
		c.begin()
		check(c.award(2,1,99,false)==roundi(4*c.MULT[rank]),"loss bounty")
		check(c.medals[rank]==1,"loss medal")
		c.begin()
		check(c.award(1,5,100,true,1)==roundi(140*c.MULT[rank]),"survival payout")
		check(c.award(1,5,100,true,1)==0,"duplicate wave")
		check(c.award(1,6,120,false,2)==roundi(4*c.MULT[rank]),"wave delta")
		check(c.medals[rank]==1,"survival medals")
		print(c.LEVELS[rank]," first ",expected[rank]," repeat ",expected[rank]-c.BONUS[rank])
	var c = Career.new()
	c.selected = 5
	c.cash = 10000
	check(not c.buy() and c.cash==10000,"locked core")
	for i in 3:
		c.level = i
		c.begin()
		c.award(i,0,10,true)
	var before:int = c.cash
	check(c.buy() and not c.buy() and c.cash==before-1800,"core install")
	for i in 5:
		c.selected = i
		for j in 3: check(c.buy(),"purchase")
		check(not c.buy(),"upgrade cap")
	var config := ConfigFile.new()
	c.write(config)
	var copy = Career.new()
	var parsed := ConfigFile.new()
	check(parsed.parse(config.encode_to_text())==OK,"serialize")
	copy.read(parsed)
	check(c.cash==copy.cash and c.ranks==copy.ranks and c.medals==copy.medals and c.level==copy.level,"restore")
	check(c.title()=="RECRUIT","mixed titles")
	c.medals[4]=7
	check(c.title()=="ECLIPSE LORD","highest title")

func run():
	economy()
	g = load("res://main.tscn").instantiate()
	root.add_child(g)
	g.set_physics_process(false)
	await physics_frame
	key(KEY_LEFT)
	check(g.career.level==0,"difficulty down")
	key(KEY_H)
	key(KEY_ENTER)
	check(g.career.cash==0 and g.career.ranks[0]==0,"no overdraft")
	key(KEY_H)
	key(KEY_ENTER)
	g.complete()
	var wallet:int = g.career.cash
	key(KEY_H)
	key(KEY_ENTER)
	key(KEY_ESCAPE)
	check(g.mode=="clear" and g.career.cash==wallet-180 and g.career.ranks[0]==1,"mid-campaign upgrade")
	key(KEY_ENTER)
	check(g.sector==1 and g.career.ranks[0]==1,"equipment carried")
	var f:Dictionary = g.foes[1]
	f.node.position=Vector3(0,0,-240)
	for i in 5:
		g.career.level = i
		g.heat = .91
		g.brain.think(g,f,g.p.position,g.p.v,false)
		if i==0: check(f.intent=="PURSUE","cadet")
		if i==2: check(f.intent=="FLANK","flanking")
		if i==4: check(f.intent=="PRESS","overheat punish")
		print("AI ",i," ",f.intent," reaction ",f.think)
	g.heat = 0.
	g.foes[0].node.position=Vector3(0,0,-170)
	g.foes[1].node.position=Vector3(0,0,-200)
	var count:int = g.foes.size()
	key(KEY_2)
	g.fire()
	check(g.foes.size()<=count-2,"piercing")
	g.foes[0].node.position=Vector3(0,0,-90)
	g.cd=0
	key(KEY_3)
	g.fire()
	check(g.arsenal.fields.size()==1,"nova created")
	g.cd=0
	g.shots.append({"pos":Vector3(0,0,-20)})
	key(KEY_4)
	g.fire()
	check(g.shots.is_empty() and g.foes[0].slow>0,"stasis")
	var old_hp:float=g.foes[0].hp
	g.arsenal.step(g,.1)
	check(g.foes[0].hp<old_hp,"nova tick")
	key(KEY_B)
	check(g.arsenal.overdrive==0,"ascension lock")
	g.career.ranks[5]=1
	key(KEY_B)
	check(g.arsenal.overdrive==6 and g.heat==0 and g.shield==60,"ascension")
	g.arsenal.step(g,7.)
	key(KEY_B)
	check(g.arsenal.overdrive==0,"cooldown")
	if errors==0: print("STARFALL_CAREER_PASS")
	g.finish(1 if errors else 0)
