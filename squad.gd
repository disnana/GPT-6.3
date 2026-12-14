extends RefCounted

# Per-flight state only. The dock keeps ownership of persistent blueprints.
const Frame = preload("res://frames.gd")
const WING = 0
const CHASE = 1
const GUARD = 2
const REPAIR = 3
const SALVAGE = 4
const DETAIL = 24
enum { AUTO, SCREEN, PINCER }
const FORMATIONS = ["AUTO", "SCREEN", "PINCER"]
const BRIEF = ["FOLLOW CHIP AI", "COVER INBOUND FIRE", "STRIKE REAR ARMOR"]
const PERIOD = [.93,.76,1.2,1.65,1.45]
const POWER = [7.,8.,4.5,3.,3.5]

class Pilot:
	var ship: Node3D
	var role: int
	var home: Vector3
	var ring: Vector3
	var flank: Vector3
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
var formation := AUTO
var _ring_axes := Basis.IDENTITY
var _priority := {}
var _boss_scale := 1.
var _tracer_stride := 1
var _screen := false
var _pincer := false
var _reload_rate := 1.
var _turn := 0.
var _time := 0.
var _scanned := false
var _threats: Array[Dictionary] = []
var _ranges: Array[float] = []
var _arrival: Array[float] = []

func formation_name() -> String:
	return FORMATIONS[formation]

func cycle_formation(g):
	if pilots.is_empty():
		g.note("NO WING DEPLOYED")
		return
	formation = (formation+1)%FORMATIONS.size()
	g.score_audio.play("lock")
	g.note(formation_name()+"   /   "+BRIEF[formation])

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
	formation = AUTO
	_priority = {}
	var active: Array = g.career.roster.filter(func(entry): return entry.active)
	# Boss armor disperses concurrent wing fire. Six pilots deal full
	# damage. Above that combined output grows as sqrt(fleet size).
	_boss_scale = sqrt(6./maxi(6,active.size()))
	_tracer_stride = ceili(maxi(1,active.size())/float(DETAIL))
	var totals := [0,0,0,0,0]
	for i in range(DETAIL,active.size()):
		totals[active[i].frame] += 1
	for i in active.size():
		var item: Dictionary = active[i]
		var frame: int = item.frame
		var ai := Pilot.new()
		ai.role = item.chip
		ai.home = _station(i)
		# Partial rings distribute evenly. Each pair takes opposite flanks.
		var count := mini(12,active.size()-i+i%12)
		var angle := TAU*(i%12)/count+PI*.09
		var layer := floori(i/12.)
		ai.ring = Vector3(cos(angle),sin(angle),0)*(67.+(layer%4)*23.)
		ai.ring.z = -42.+(layer%3)*39.+floori(layer/4.)*21.
		ai.flank = Vector3((-1 if i%2==0 else 1)*(58.+18.*(layer%4)),(floori(i/2.)%6-2.5)*14.,96.+layer*12.)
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
		ai.ship = ally
		g.friends.append(ally)

# Relative velocity and closest approach depend on the protected ship,
# not on the interceptor. Scan lazily once for every pilot on this tick.
func _scan(g, convoy:bool):
	_scanned = true
	_threats.clear()
	_ranges.clear()
	_arrival.clear()
	var player_pos: Vector3 = g.p.position
	var player_v: Vector3 = g.p.v
	var cargo_pos: Vector3 = g.capital.position if convoy else Vector3.ZERO
	for b: Dictionary in g.shots:
		var transport: bool = convoy and b.bomb
		var delta: Vector3 = (cargo_pos if transport else player_pos)-b.pos
		var relative: Vector3 = b.v-(Vector3.FORWARD*27 if transport else player_v)
		var eta := delta.dot(relative)/maxf(relative.length_squared(),.01)
		if eta<=0 or (delta-relative*eta).length_squared()>(625 if transport else 225):
			continue
		_threats.append(b)
		_ranges.append(delta.length_squared())
		_arrival.append(eta)

func _intercept(g, ai:Pilot, pos:Vector3, convoy:bool, command:bool) -> bool:
	if not _scanned: _scan(g,convoy)
	var radius := (115. if command else 89.)*ai.strength
	var best := INF
	var selected := -1
	for j in _threats.size():
		if _arrival[j]>=best or _ranges[j]>radius*radius or pos.distance_squared_to(_threats[j].pos)>90000:
			continue
		best = _arrival[j]
		selected = j
	if selected<0: return false
	var intercept: Vector3 = _threats[selected].pos
	g.fx.beam(pos,intercept,3)
	g.fx.blast(intercept,2,3)
	g.shots.erase(_threats[selected])
	_arrival[selected] = INF
	g.points += 20
	return true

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

# Once per formation, not once per ship. Clear support ships and bombers
# first, then use the selected contact. Never keep shooting a dead contact.
func _choose(g,convoy:bool) -> Dictionary:
	var best := INF
	var choice: Dictionary = g.target
	for f in g.foes:
		var weight := 0
		if convoy and f.escort: weight = 3
		elif f.type==1: weight = 2
		elif f.type==0: weight = 1
		else: continue
		var dist: float = f.node.position.distance_to(g.capital.position if convoy else g.p.position)
		if dist>540: continue
		var cost := dist-weight*600.
		if cost<best:
			best = cost
			choice = f
	return choice

func tick(g,dt:float):
	var convoy: bool = not g.hunt and not g.endless and g.sector==1 and g.capital!=null
	var defend: bool = g.active_order>0 and not g.order
	var focus: bool = g.active_order>0 and g.order
	var anchor: Vector3 = g.capital.position if convoy else g.p.position
	var axes: Basis = Basis.IDENTITY if convoy else g.p.basis
	_screen = formation==SCREEN and not focus and not defend
	_pincer = formation==PINCER and not focus and not defend
	_reload_rate = 2.58 if focus else (.65 if _screen else 1.)
	_turn = 1.-exp(-5.*dt)
	_time = g.time
	_scanned = false
	if _screen:
		_ring_axes = axes*Basis(Vector3.BACK,.59*_time)
	elif _pincer:
		_priority = _choose(g,convoy)
	# Split the outer formations over four 120 Hz ticks.
	phase = (phase+1)%4
	for i in mini(DETAIL,pilots.size()):
		_step(g,i,dt,convoy,defend,focus,anchor,axes)
	for i in range(DETAIL+phase,pilots.size(),4):
		_step(g,i,dt*4.,convoy,defend,focus,anchor,axes)

func _step(g,i:int,dt:float,convoy:bool,defend:bool,focus:bool,anchor:Vector3,axes:Basis):
	var ai := pilots[i]
	var ally := ai.ship
	var flank := _pincer and ai.role<=CHASE
	var chase := focus or ai.role==CHASE
	ai.reload -= dt*_reload_rate
	# Pilots holding station only need a target on firing ticks.
	var foe: Dictionary
	if flank:
		foe = _priority
	elif ai.reload<=0 or (chase and not _screen and not defend):
		if chase and not g.target.is_empty():
			foe = g.target
		elif not g.foes.is_empty():
			foe = g.foes[i%g.foes.size()]
	var dest: Vector3
	if _screen:
		dest = anchor + _ring_axes*ai.ring
	elif flank and not foe.is_empty():
		dest = foe.node.transform*ai.flank
	else:
		var home := ai.home + Vector3(4*cos(_time+i),6*sin(_time*1.3+i),6*cos(_time*.8+i))
		if defend or ai.role==GUARD and not focus:
			dest = anchor + axes*(home + Vector3.FORWARD*19)
		elif chase and not foe.is_empty():
			var n: Node3D = foe.node
			dest = n.position + n.basis*(home+Vector3(0,14,74))
		elif convoy and (ai.role==SALVAGE or ai.role==REPAIR and g.hp<g.cargo):
			dest = g.p.position + g.p.basis*home
		else:
			dest = anchor + axes*home
			if convoy: dest += Vector3.FORWARD*45
	# Update position and attitude together to dirty the scene tree once.
	var pose := ally.transform
	var vel := ((dest-pose.origin)*3.).limit_length(ai.speed)
	pose.origin += vel*dt
	var speed := vel.length()
	if speed>0. and absf(vel.y)<.99*speed:
		var course := vel/speed
		if i<DETAIL:
			var bank := clampf(pose.basis.x.dot(course),-1.,1.)
			pose.basis = pose.basis.slerp(Basis.looking_at(course),_turn).orthonormalized()
			ally.fly(dt,speed/ai.speed,bank,speed>156)
		else:
			pose.basis = Basis.looking_at(course)
	ally.transform = pose
	if i>=DETAIL:
		batches[ai.batch].set_instance_transform(ai.slot,pose)
	ai.utility -= dt
	if ai.utility<=0:
		ai.utility = .055
		if (defend or ai.role==GUARD or (_screen and i<8)) and not g.shots.is_empty() and _intercept(g,ai,pose.origin,convoy,defend):
			ai.utility = ai.period*(.22 if defend else (.66 if ai.role==GUARD else 1.6))
		elif ai.role>=REPAIR and _support(g,ai,pose.origin,convoy):
			ai.utility = ai.period
	if ai.reload<=0 and not foe.is_empty() and pose.origin.distance_squared_to(foe.node.position)<129600:
		# Sample distant tracers once fleets exceed a full detail group.
		# Simulated hits and reloads are independent of this visual budget.
		if i<DETAIL or i%_tracer_stride==floori(_time*3.)%_tracer_stride:
			g.fx.beam(pose.origin,foe.node.position,3)
		var damage: float = POWER[ai.role]*ai.strength*(1.+.35*g.career.ranks[4])
		if flank:
			var rear: float = foe.node.basis.z.dot(foe.node.position.direction_to(pose.origin))
			if rear>.45:
				damage *= 1.65
				foe.tail_side = signf(foe.node.basis.x.dot(pose.origin-foe.node.position))
		if foe.type>=3: damage *= _boss_scale
		g.hit(foe,damage)
		if formation==PINCER and foe.hp<=0 and foe==_priority:
			_priority = _choose(g,convoy)
		ai.reload = ai.period
