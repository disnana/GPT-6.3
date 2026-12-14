extends SceneTree
## Cargo intercept, theft and settlement. Every launch uses a fresh manifest.
const DT := 1./120.
var g
var errors := 0

func _initialize(): run.call_deferred()

func check(ok:bool,why:String):
	if not ok:
		push_error(why)
		errors += 1

func launch(units:=2):
	g.market.port = 0
	g.career.cash = 500
	g.market.open(g)
	g.market.units = units
	g.market.input(g,KEY_ENTER)
	g.belt.rocks.clear()
	g.time = 1.7
	g.p.v = Vector3.ZERO
	g.encounter.update(g,DT)

func advance(ticks:int):
	for i in ticks:
		g.time += DT
		g.encounter.update(g,DT)

func run():
	g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	var e = g.encounter
	var m = g.market
	launch(1)
	advance(420)
	check(not e.raided and m.aboard==1,"single crate exempt")
	launch()
	check(not e.raider.is_empty() and not e.raider.escort and not g.brain.can_fire(g,e.raider),"non-bomber sacrifices fire")
	g.squadron.cycle_formation(g)
	advance(68)
	check(e.raider.is_empty() and m.aboard==2,"screen counters tether")
	advance(480)
	check(e.raider.is_empty() and not e.stolen,"one raid per shipment")
	launch()
	for i in 180:
		g.p.step(DT,Vector2.ZERO,Vector3.RIGHT,0.,true,false)
		advance(1)
	check(e.raider.is_empty() and m.aboard==2,"evasive flight")
	for frame in [2,3]:
		g.career.frame = frame
		launch()
		e.skill(g)
		advance(2)
		check(e.raider.is_empty() and m.aboard==2,"frame counter "+str(frame))
	g.career.frame = 0
	launch()
	var middle: Vector3 = e.raider.node.position.lerp(g.p.position,.5)
	g.belt.rocks.append(Vector4(middle.x,middle.y,middle.z,21))
	advance(2)
	check(e.raider.is_empty() and m.aboard==2,"rock blocks tether")
	launch()
	e.raider.slow = 1.
	advance(2)
	check(e.raider.is_empty() and m.aboard==2,"stasis interrupts")
	launch()
	advance(240)
	check(e.lock_time>0 and m.aboard==2,"warning period")
	advance(60)
	check(m.aboard==1 and e.stolen and g.target==e.raider,"thief marked")
	var thief: Dictionary = e.raider
	g.brain.think(g,thief,g.p.position,g.p.v,false)
	check(thief.course.is_finite(),"escape course")
	g.hit(thief,300.)
	check(m.aboard==2 and e.raider.is_empty(),"destroy thief recovers crate")
	e.on_down(g,thief)
	check(m.aboard==2,"no duplicate recovery")
	launch()
	advance(300)
	var expected:int = g.career.cash+m.quote(1)
	g.p.position = g.orbital.station.position
	g.trade()
	g.hit(e.raider,300.)
	check(m.aboard==0 and g.career.cash==expected and m.cycle==1,"no post-sale recovery")
	g.launch(false)
	check(not e.raided and e.raider.is_empty() and not e.stolen,"reset")
	if errors==0: print("STARFALL_DUEL_PASS")
	g.finish(1 if errors else 0)
