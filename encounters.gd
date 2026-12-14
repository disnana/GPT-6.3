extends RefCounted

const BOSS = ["IRIS","MOLOCH","ZENITH"]
const SPECIAL = ["MENDER","SENTINEL","RAMMER"]
const ATTACK = ["SOLAR RAY   /   BREAK AWAY","CHARGE   /   STRAFE","RIFT   /   LEAVE THE MARK"]
var boss := {}
var warning := ""
var mark := Vector3.ZERO
var phase := 1
var warning_time := 0.
var timer := 0.
var skill_cd := 0.
var buff := 0.
var wake := 0.
var decoy
var decoy_v := Vector3.ZERO
var shield_fx
# One attempt per paid manifest. The stolen crate is held by a real
# contact, so only its destruction before settlement can restore it.
const LOCK_TIME := 2.4
const SLIP := 54.
var raider := {}
var raided := false
var stolen := false
var lock_time := 0.
var cover := 0.
var track := Vector3.ZERO
var drift := Vector3.ZERO
var pulse := 0.
var perks := ["+15% IMPACT","+20 SHIELD","FASTER SKILLS"]

func reset():
	raider = {}
	raided = false
	stolen = false
	lock_time = 0.
	cover = 0.
	pulse = 0.
	boss = {}
	timer = 3.8
	phase = 1
	warning_time = 0
	warning = ""
	skill_cd = 0
	buff = 0
	wake = 0
	decoy = null
	shield_fx = null

func summon(g,id:int):
	var n = preload("res://overlord.gd").new()
	n.model = id
	g.fleet.add_child(n)
	n.position = g.p.position-g.p.basis.z*275
	n.look_at(g.p.position,g.p.basis.y)
	var life:float = [1350,1820,2380][id]*(.85+g.career.level*.15)
	boss = {"node":n,"hp":life,"max":life,"heavy":true,"phase":0.,"cool":1.,"run":0.,"evade":0.,"vel":Vector3.ZERO,"escort":false,"type":3+id,"aux":0.}
	g.brain.seed_pilot(boss,0)
	boss.intent = BOSS[id]
	g.foes.append(boss)
	g.target = boss
	timer = 3.4
	phase = 1
	warning_time = 0
	warning = ""
	g.note(BOSS[id]+"   /   CONTACT")

func skill(g):
	if skill_cd>0: return
	var id:int = g.career.frame
	skill_cd = g.career.DELAY[id]
	g.note(g.career.SKILLS[id])
	g.score_audio.play("ascend")
	match id:
		0:
			g.heat = 0
			g.jammed = false
			g.p.reserve = 1.
			g.p.locked = false
			g.arsenal.timers.fill(0.)
			g.phenomena.ascension(g.p.position)
		1:
			buff = 1.
			g.p.v = -g.p.basis.z*350.
			g.fx.blast(g.p.position,9,0)
		2:
			buff = 5.
			shield_fx = Node3D.new()
			g.fleet.add_child(shield_fx)
			for i in 3:
				var hoop := MeshInstance3D.new()
				var torus := TorusMesh.new()
				torus.inner_radius = 15.8
				torus.outer_radius = 16.1
				hoop.mesh = torus
				var material := StandardMaterial3D.new()
				material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
				material.albedo_color = Color(.1,1.6,2.)
				hoop.material_override = material
				hoop.rotation.x = i*PI/3.
				shield_fx.add_child(hoop)
		3:
			buff = 6.
			decoy = preload("res://frames.gd").new()
			decoy.model = 3
			g.fleet.add_child(decoy)
			decoy.transform = g.p.transform
			decoy_v = g.p.v*.7+g.p.basis.x*32
			g.fx.trail(decoy,Vector3.BACK*4,3)
		4:
			buff = 4.
			wake = 0.
			g.phenomena.ascension(g.p.position)

func update(g,dt:float):
	if not raider.is_empty() or (g.market.aboard>=2 and not raided and g.time>=1.65):
		_raid(g,dt)
	skill_cd = maxf(0,skill_cd-dt*(1.+.4*g.career.temp[2]))
	if buff<=0: return
	buff = maxf(0,buff-dt)
	match g.career.frame:
		1:
			g.p.v = -g.p.basis.z*330
		2:
			shield_fx.position = g.p.position
			shield_fx.rotate_y(dt*1.3)
			if buff<=0: shield_fx.queue_free()
		3:
			decoy.position += decoy_v*dt
			if buff<=0:
				g.fx.blast(decoy.position,12,3)
				decoy.queue_free()
		4:
			wake -= dt
			if wake<=0:
				wake = .4
				for f in g.foes.duplicate():
					if f.node.position.distance_to(g.p.position)<320:
						g.fx.beam(g.p.position,f.node.position,2)
						g.hit(f,11.*g.career.power())

func protect(g,f:Dictionary)->float:
	if f.type==1: return 1.
	for ally in g.foes:
		if ally.type==1 and ally.slow<=0 and ally.node.position.distance_squared_to(f.node.position)<12100: return .55
	return 1.

func special(g,f:Dictionary,dt:float,dir:Vector3,d:float):
	f.aux -= dt
	if f.slow>0: return
	var origin:Vector3 = f.node.position
	if f.type==2:
		if d<16 and f.aux<=0:
			g.hurt_player(24)
			g.fx.blast(origin,9,1)
			f.aux = 3.
			f.run = 1.4
		elif f.run<=0 and d<210:
			f.course = dir
			f.intent = "RAM"
	elif f.aux<=0:
		f.aux = 1.9 if f.type==0 else 1.1
		var best := 1.1
		var chosen := {}
		for ally in g.foes:
			if ally==f or ally.node.position.distance_to(origin)>(180 if f.type==0 else 110): continue
			var ratio:float = float(ally.hp)/ally.max
			if ratio<best:
				best = ratio
				chosen = ally
		if chosen.is_empty(): return
		if f.type==0 and best<1:
			chosen.hp = minf(chosen.max-chosen.get("capacity",0.)+chosen.get("field",0.),chosen.hp+16)
			g.fx.beam(origin,chosen.node.position,0)
			f.intent = "REPAIR"
		if f.type==1:
			g.fx.beam(origin,chosen.node.position,3)
			f.intent = "SHIELD"

func step_boss(g,f:Dictionary,dt:float):
	var n:Node3D = f.node
	var id:int = f.type-3
	var next_phase := 3 if f.hp<f.max*.32 else (2 if f.hp<f.max*.68 else 1)
	if next_phase>phase:
		phase = next_phase
		n.phase(phase)
		g.fx.blast(n.position,18,1)
		g.note(BOSS[id]+"    /    PHASE "+str(phase))
		if g.foes.size()<12: g.summons.append((id+phase)%3)
	var goal:Vector3 = g.p.position
	if g.career.frame==3 and buff>0: goal = decoy.position
	var to := goal-n.position
	var dir := to.normalized()
	if to.length()>1. and absf(dir.y)<.999: n.look_at(goal)
	var velocity:Vector3 = dir*clampf((to.length()-195)*.6,-64,111)+n.basis.x*cos(g.time*.58)*(27+phase*5)
	if f.run>0: velocity = f.vel
	else: f.vel = velocity
	n.position += velocity*dt*(.4 if f.slow>0 else 1.)
	f.run -= dt
	if to.length()<29: g.hurt_player(24)
	f.slow -= dt
	f.cool -= dt
	if f.cool<=0 and f.slow<=0:
		f.cool = (2.15-.19*phase)*g.brain.REST[g.career.level]
		var aim:Vector3 = (to+g.p.v*minf(to.length()/345.,.8)*.75).normalized()
		for i in range(-phase,phase+1):
			var v := aim.rotated(n.basis.y,i*.10).rotated(n.basis.x,.04*sin(g.time+i))
			g.shots.append({"pos":n.position,"v":v*305,"life":2.5,"bomb":false,"heavy":true,"tail":0.})
		g.score_audio.play("enemy")
	timer -= dt
	if timer<=0 and warning_time<=0:
		warning = ATTACK[id]
		warning_time = 1.7-.15*phase
		mark = goal+g.p.v*.33
		g.score_audio.play("lock")
		if id==2: g.phenomena.nova(mark,65)
	if warning_time>0:
		warning_time -= dt
		if warning_time<=0:
			timer = 5.25-phase*.65
			warning = ""
			var line:Vector3 = n.position.direction_to(mark)
			match id:
				0:
					var end:Vector3 = n.position+line*800
					g.phenomena.lance(n.position,end)
					if Geometry3D.get_closest_point_to_segment(g.p.position,n.position,end).distance_to(g.p.position)<24: g.hurt_player(34)
				1:
					f.vel = line*298
					f.run = 1.2
					g.fx.beam(n.position,mark,1)
				2:
					g.fx.blast(mark,63,2)
					if mark.distance_to(g.p.position)<65: g.hurt_player(40)
			g.score_audio.play("burst")

func _release(g,reason:String):
	if not raider.is_empty():
		raider.think = 0.
	raider = {}
	stolen = false
	lock_time = 0.
	if reason:
		g.note(reason)
		g.score_audio.play("gate")

func on_down(g,f:Dictionary):
	if raider.is_empty() or raider!=f: return
	if g.market.aboard<=0:
		_release(g,"")
	elif stolen:
		g.market.aboard += 1
		_release(g,"FREIGHT RECOVERED    /    +1 UNIT")
	else:
		_release(g,"RAIDER DOWN    /    CARGO SECURE")

func _raid(g,dt:float):
	if g.market.aboard==0 or g.p.position.distance_to(g.orbital.station.position)<g.orbital.RANGE:
		_release(g,"")
		return
	if stolen: return
	if raider.is_empty():
		var radius := 385.
		for f in g.foes:
			if f.type!=-1 or f.slow>0 or (g.sector==1 and f.escort): continue
			var dist:float = f.node.position.distance_to(g.p.position)
			if dist<radius:
				radius = dist
				raider = f
		if raider.is_empty(): return
		raided = true
		raider.think = 0.
		lock_time = LOCK_TIME
		track = g.p.position
		drift = g.p.v
		g.score_audio.play("lock")
		return
	var source: Vector3 = raider.node.position
	var pilot: Vector3 = g.p.position
	lock_time = maxf(0.,lock_time-dt)
	track += drift*dt
	if raider.slow>0 or source.distance_to(pilot)>485. or track.distance_to(pilot)>SLIP:
		_release(g,"LOCK BROKEN    /    CARGO SECURE")
		return
	if buff>0 and g.career.frame in [2,3]:
		g.fx.beam(source,decoy.position if g.career.frame==3 else pilot,1)
		_release(g,"DECOY LOCKED" if g.career.frame==3 else "CARGO SHIELDED")
		return
	# The screen spoofs the manifest over the wing link, including when
	# pilots are guarding a convoy. A focus order diverts their channel.
	if not g.friends.is_empty() and (not g.order if g.active_order>0 else g.squadron.formation==g.squadron.SCREEN):
		cover += dt
		if cover>=.5:
			g.fx.beam(g.friends[0].position,source,3)
			_release(g,"WING JAMMED THE LOCK")
			return
	else:
		cover = 0.
	pulse -= dt
	if pulse<=0 or lock_time<=0:
		for rock in g.belt.rocks:
			var c := Vector3(rock.x,rock.y,rock.z)
			if c.distance_to(Geometry3D.get_closest_point_to_segment(c,source,pilot))<rock.w*.9:
				_release(g,"TETHER CUT    /    CARGO SECURE")
				return
		pulse = .14+.12*lock_time
		g.fx.beam(source,track,1)
	if lock_time>0: return
	stolen = true
	g.market.aboard -= 1
	raider.think = 0.
	g.target = raider
	g.fx.beam(pilot,source,2)
	g.score_audio.play("denied")
	g.note("1 UNIT TAKEN    /    THIEF TARGETED")

func draw_raid(h):
	if raider.is_empty() or h.g.market.aboard==0: return
	var c := Vector2(h.size.x*.5,43)
	h.draw_rect(Rect2(c-Vector2(205,22),Vector2(410,42)),Color("090d1de8"))
	if stolen:
		h.label("TAKE DOWN THE THIEF BEFORE HAVEN",c,16,h.AMBER,.5)
	else:
		var hint := "STRAFE OR BOOST" if h.g.friends.is_empty() else ("BURN OR SCREEN" if h.g.mobile else "BOOST OR Y SCREEN")
		h.label("RAID   /   %s    %.1fs"%[hint,lock_time],c,16,h.AMBER,.5)
		h.meter(c+Vector2(-175,7),350,5,lock_time/LOCK_TIME,h.RED)
	var cam:Camera3D = h.g.cam
	if not is_instance_valid(raider.node): return
	var pos:Vector3 = raider.node.position
	if not cam.is_position_behind(pos):
		var at := cam.unproject_position(pos)
		h.draw_arc(at,28,0,TAU,36,h.AMBER,2,true)
		h.label("THIEF" if stolen else "RAIDER",at+Vector2.UP*42,13,h.AMBER,.5)
