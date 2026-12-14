extends RefCounted
const NAMES = ["PULSE","LANCE","NOVA","STASIS"]
const PERIOD = [.105,1.35,3.8,5.0]
const HEAT = [.077,.40,.34,.24]
var index := 0
var link_mask := 0b1111
var timers := [0.,0.,0.,0.]
var fields := []
var overdrive := 0.
var ultimate_cd := 0.

func reset():
	timers = [0.,0.,0.,0.]
	fields.clear()
	overdrive = 0
	ultimate_cd = 0

func evolve(g):
	if not g.career.ranks[5]:
		g.note("SERAPH CORE   /   HANGAR REQUIRED")
		return
	if ultimate_cd>0: return
	ultimate_cd = 24.
	overdrive = 6.
	g.heat = 0
	g.jammed = false
	g.shield = g.career.max_shield()
	g.p.reserve = 1.
	g.phenomena.ascension(g.p.position)
	g.score_audio.play("ascend")
	g.note("ASCENSION   /   SIX SECONDS")

func step(g,dt:float):
	overdrive = maxf(0.,overdrive-dt)
	ultimate_cd = maxf(0.,ultimate_cd-dt)
	for i in 4: timers[i] = maxf(0.,timers[i]-dt*(2 if overdrive>0 else 1))
	for well in fields.duplicate():
		well.life -= dt
		well.tick -= dt
		if well.tick<=0:
			well.tick += .25
			for f in g.foes.duplicate():
				if f.node.position.distance_to(well.pos)<85:
					g.hit(f,12.*well.power)
		for f in g.foes:
			if f.type<3 and f.node.position.distance_to(well.pos)<85:
				f.node.position = f.node.position.move_toward(well.pos,dt*54)
		if well.life<=0: fields.erase(well)

func damage(g)->float:
	return g.career.power()*(1.55 if overdrive>0 else 1.)

func is_linked(i:int)->bool:
	return i>=0 and i<HEAT.size() and (link_mask & (1 << i))!=0

func toggle_link(i:int)->bool:
	if i<0 or i>=HEAT.size(): return false
	var next := link_mask ^ (1 << i)
	if next==0: return false
	link_mask = next
	return true

# Shared cooling applies only to channels firing on the same tick.
# Commit heat once so the chosen firing order never truncates a volley.
func _linked_cost()->float:
	if overdrive>0: return 0.
	var cost := 0.
	var count := 0
	for i in HEAT.size():
		if is_linked(i) and timers[i]<=0:
			count += 1
			cost += HEAT[i]
	return cost*(1.-.05*maxi(0,count-1))

func preview_heat(g)->float:
	if g.jammed or overdrive>0: return g.heat
	if g.linked: return g.heat+_linked_cost()
	return g.heat+(HEAT[index] if timers[index]<=0 else 0.)

func volley(g):
	if g.cd>0 or g.jammed: return
	var cost := _linked_cost()
	var primary := index
	for offset in HEAT.size():
		index = (primary+offset)%HEAT.size()
		if is_linked(index) and timers[index]<=0: _emit(g)
	index = primary
	g.heat += cost
	if g.heat>=1: g.jammed = true

func trigger(g):
	if g.cd>0 or g.jammed or timers[index]>0: return
	if overdrive<=0: g.heat += HEAT[index]
	if g.heat>=1: g.jammed = true
	_emit(g)

func _emit(g):
	g.reactor.reveal()
	timers[index] = PERIOD[index]
	g.cd = .055 if overdrive>0 else .105
	var a:Vector3 = g.p.position
	var forward:Vector3 = -g.p.basis.z
	var reach:float = [650.,960.,490.,340.][index]
	var victim = null
	var align:float = [.987,.995,.953,.88][index]
	if g.sector==2 and not g.endless:
		for relay in g.pods:
			var r:Vector3 = relay.position-a
			if r.length()<minf(440,reach) and r.normalized().dot(forward)>.985:
				victim = relay
				break
	if victim==null:
		for f in g.foes:
			var offset:Vector3 = f.node.position-a
			var dot := forward.dot(offset.normalized())
			if dot>align and offset.length()<reach:
				align = dot
				victim = f.node
	var dir:Vector3 = (victim.position-a).normalized() if victim else forward
	var b := a+dir*reach
	for rock in g.belt.rocks:
		var c := Vector3(rock.x,rock.y,rock.z)
		var foot := Geometry3D.get_closest_point_to_segment(c,a,b)
		if foot.distance_to(c)<rock.w*.9: b = foot
	if victim and a.distance_to(victim.position)>a.distance_to(b)+.01: victim = null
	if victim and index!=1: b = victim.position
	var power := damage(g)
	match index:
		0:
			for side in [-1,1]:
				g.fx.beam(a+g.p.basis*Vector3(side*3.1,0,-2),b,0)
			g.score_audio.play("pulse")
			for f in g.foes:
				if f.node==victim:
					g.hit(f,17*power,0)
					g.score_audio.play("impact")
					break
		1:
			g.phenomena.lance(a+forward*5,b)
			g.score_audio.play("lance")
			g.p.shake = .23
			for f in g.foes.duplicate():
				var c:Vector3 = f.node.position
				if Geometry3D.get_closest_point_to_segment(c,a,b).distance_to(c)<13:
					g.hit(f,85*power,1)
		2:
			if not victim: b = a+dir*minf(175,a.distance_to(b))
			g.phenomena.nova(b,85)
			g.fx.beam(a+forward*6,b,3)
			g.score_audio.play("nova")
			fields.append({"pos":b,"life":1.8,"tick":0.,"power":power})
		3:
			g.phenomena.stream(a+forward*4,b)
			g.score_audio.play("stasis")
			for f in g.foes.duplicate():
				var off:Vector3 = f.node.position-a
				if off.length()<reach and off.normalized().dot(forward)>.83:
					f.slow = 2.7
					f.cool = maxf(f.cool,2.7)
					g.hit(f,24*power,3)
			for shot in g.shots.duplicate():
				var off:Vector3 = shot.pos-a
				if off.length()<reach and off.normalized().dot(forward)>.5:
					g.shots.erase(shot)
					g.charge = minf(1,g.charge+.12)
	if victim and victim in g.pods and g.sector==2 and not g.endless:
		var hp:int = victim.get_meta("hp",6)-[1,4,3,2][index]
		victim.set_meta("hp",hp)
		g.confirm = .13
		if hp<=0:
			g.pods.erase(victim)
			g.fx.blast(victim.position,24,2)
			victim.queue_free()
			g.points += 500
			g.score_audio.play("kill")
			if g.pods.is_empty(): g.note("SHIELD DOWN   /   ALIGN WITH CORE")
