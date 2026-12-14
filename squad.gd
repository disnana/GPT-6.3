extends RefCounted

# Per-flight state only. The dock keeps ownership of persistent blueprints.
const Frame = preload("res://frames.gd")
const WING = 0
const CHASE = 1
const GUARD = 2
const REPAIR = 3
const SALVAGE = 4
const DETAIL = 24
const PERIOD = [.93,.76,1.2,1.65,1.45]
const POWER = [7.,8.,4.5,3.,3.5]

class Pilot:
	var role: int
	var home: Vector3
	var speed: float
	var period: float
	var strength: float
	var reload: float
	var utility: float
	var batch: int
	var slot: int

var pilots: Array[Pilot] = []
var batches := {}
var phase := 0

# Stacked circular flights. The first pair still flank the cockpit.
func _station(i:int) -> Vector3:
	if i < 2:
		return Vector3(24 if i else -24,4,-23)
	var rank := floori(sqrt((i-2)/8.0))
	var offset := i-2-8*rank*rank
	var theta := TAU*(offset+.5)/(16*rank+8) + rank*2.4
	return Vector3(cos(theta)*(41.+rank*34),sin(theta)*(33.+rank*29),-37.+(offset%3)*24.)

# Extra squadrons use a shared low-detail silhouette per frame. Each pilot
# retains a real transform, ability timer and target regardless of fleet size.
func _proxy(g, frame:int, count:int) -> MultiMesh:
	var mesh := ArrayMesh.new()
	var vertices := PackedVector3Array()
	var colors := PackedColorArray()
	var hull: Color = [Color("93ceff"),Color("f67430"),Color("3461cb"),Color("9864e2"),Color("ffbf48")][frame]
	var span:float = [4.9,3.7,5.1,7.,4.8][frame]
	for s in [-1.,1.]:
		var a := Vector3(0,0,-6)
		var b := Vector3(.9*s,0,4)
		var c := Vector3(0,1,2)
		var d := Vector3(span*s,0,3-frame*.46)
		var e := Vector3(0,-.6,2)
		var f := Vector3(0,0,7)
		for pt in [a,b,c,a,d,b,a,b,e,b,c,e,a,c,d,b,c,f,b,e,f]:
			vertices.append(pt)
			colors.append(Color(0.08,2,4) if pt.z>4. else (Color("213146") if pt.y!=0 else hull))
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = vertices
	arrays[Mesh.ARRAY_COLOR] = colors
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mesh.surface_set_material(0,mat)
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = mesh
	mm.instance_count = count
	var group := MultiMeshInstance3D.new()
	group.multimesh = mm
	group.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	g.fleet.add_child(group)
	return mm

func spawn(g):
	pilots.clear()
	batches.clear()
	phase = 0
	var active: Array = g.career.roster.filter(func(entry): return entry.active)
	var totals := [0,0,0,0,0]
	for i in range(DETAIL,active.size()):
		totals[active[i].frame] += 1
	for i in active.size():
		var item: Dictionary = active[i]
		var frame: int = item.frame
		var ai := Pilot.new()
		ai.role = item.chip
		ai.home = _station(i)
		ai.speed = g.career.SPEED[frame]/229.*(213. if ai.role == CHASE else 184.) * (1.33 if item.part == 1 else 1.)
		ai.period = PERIOD[ai.role] * (.72 if item.part == 3 else 1.)
		ai.strength = (1.45 if item.part == 2 else 1.)*g.career.IMPACT[frame]
		ai.reload = .54 + fmod(i*.381966,1.)*.68
		ai.utility = fmod(i*.381966,1.)*.55
		pilots.append(ai)
		var pos: Vector3 = g.p.position + g.p.basis*ai.home
		var ally
		if i >= DETAIL:
			if not batches.has(frame):
				batches[frame] = _proxy(g,frame,totals[frame])
			ally = Node3D.new()
			g.fleet.add_child(ally)
			ai.batch = frame
			totals[frame] -= 1
			ai.slot = totals[frame]
			batches[frame].set_instance_transform(ai.slot,Transform3D(g.p.basis,pos))
		elif frame == 0:
			ally = g.craft(1,pos)
		else:
			ally = Frame.new()
			ally.model = frame
			g.fleet.add_child(ally)
			g.fx.trail(ally,Vector3(0,0,4.3),3)
		ally.position = pos
		g.friends.append(ally)

func _intercept(g, ai:Pilot, pos:Vector3, convoy:bool, command:bool) -> bool:
	var radius := (115. if command else 89.)*ai.strength
	for j in range(g.shots.size()-1,-1,-1):
		var b: Dictionary = g.shots[j]
		var anchor: Vector3 = g.capital.position if convoy and b.bomb else g.p.position
		var delta: Vector3 = anchor-b.pos
		if delta.length_squared()>radius*radius or delta.dot(b.v)<=0:
			continue
		if pos.distance_squared_to(b.pos)>90000:
			continue
		g.fx.beam(pos,b.pos,3)
		g.fx.blast(b.pos,2,3)
		g.shots.remove_at(j)
		g.points += 20
		return true
	return false

func _support(g, ai:Pilot, pos:Vector3, convoy:bool) -> bool:
	if ai.role == REPAIR and convoy and g.cargo>0 and g.cargo<minf(100.,g.hp+1.) and pos.distance_to(g.capital.position)<230:
		g.cargo = minf(100.,g.cargo+2.2*ai.strength)
		g.fx.beam(pos,g.capital.position,3)
		return true
	if pos.distance_to(g.p.position)>200:
		return false
	if ai.role == REPAIR and g.hp>0 and g.hp<g.career.HULL[g.career.frame]:
		g.hp = minf(g.career.HULL[g.career.frame],g.hp+3.*ai.strength)
	elif ai.role == SALVAGE and (g.charge<1 or g.heat>.05):
		g.charge = minf(1.,g.charge+.041*ai.strength)
		g.heat = maxf(0.,g.heat-.145*ai.strength)
	else:
		return false
	g.fx.beam(pos,g.p.position,0)
	return true

func tick(g,dt:float):
	var convoy: bool = not g.hunt and not g.endless and g.sector==1 and g.capital!=null
	var defend: bool = g.active_order>0 and not g.order
	var focus: bool = g.active_order>0 and g.order
	var anchor: Vector3 = g.capital.position if convoy else g.p.position
	var axes: Basis = Basis.IDENTITY if convoy else g.p.basis
	# Split the outer formations over four 120 Hz ticks.
	phase = (phase+1)%4
	for i in mini(DETAIL,pilots.size()):
		_step(g,i,dt,convoy,defend,focus,anchor,axes)
	for i in range(DETAIL+phase,pilots.size(),4):
		_step(g,i,dt*4.,convoy,defend,focus,anchor,axes)

func _step(g,i:int,dt:float,convoy:bool,defend:bool,focus:bool,anchor:Vector3,axes:Basis):
	var ai := pilots[i]
	var ally: Node3D = g.friends[i]
	var foe: Dictionary = {}
	if (focus or ai.role==CHASE) and not g.target.is_empty():
		foe = g.target
	elif not g.foes.is_empty():
		foe = g.foes[i%g.foes.size()]
	var home := ai.home + Vector3(4*cos(g.time+i),6*sin(g.time*1.3+i),6*cos(g.time*.8+i))
	var dest := anchor + axes*home
	if defend or ai.role==GUARD and not focus:
		dest = anchor + axes*(home + Vector3.FORWARD*19)
	elif not foe.is_empty() and (focus or ai.role==CHASE):
		var n: Node3D = foe.node
		dest = n.position + n.basis*(home+Vector3(0,14,74))
	elif convoy and (ai.role==SALVAGE or ai.role==REPAIR and g.hp<g.cargo):
		dest = g.p.position + g.p.basis*home
	elif convoy:
		dest += Vector3.FORWARD*45
	var diff := dest-ally.position
	var vel := (diff*3.).limit_length(ai.speed)
	ally.position += vel*dt
	var course := vel.normalized()
	if course.length_squared()>.9 and absf(course.y)<.99:
		var bank := clampf(ally.basis.x.dot(course),-1.,1.)
		ally.basis = ally.basis.slerp(Basis.looking_at(course),1.-exp(-5.*dt)).orthonormalized()
		if i<DETAIL:
			ally.fly(dt,vel.length()/ai.speed,bank,vel.length()>156)
	if i>=DETAIL:
		batches[ai.batch].set_instance_transform(ai.slot,ally.transform)
	ai.utility -= dt
	if ai.utility<=0:
		ai.utility = .055
		if (defend or ai.role==GUARD) and _intercept(g,ai,ally.position,convoy,defend):
			ai.utility = ai.period*(.22 if defend else .66)
		elif ai.role>=REPAIR and _support(g,ai,ally.position,convoy):
			ai.utility = ai.period
	ai.reload -= dt*(2.58 if focus else 1.)
	if ai.reload<=0 and not foe.is_empty() and ally.position.distance_squared_to(foe.node.position)<129600:
		g.fx.beam(ally.position,foe.node.position,3)
		g.hit(foe,POWER[ai.role]*ai.strength*(1.+.35*g.career.ranks[4]))
		ai.reload = ai.period
