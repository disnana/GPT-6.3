extends RefCounted
## Independent guidance channel. Bind once with setup(game); reset on each sortie.
## Pass the combined N/MMB state to tick in play only. A falling edge launches.
const SLOTS := 6
const INTERVAL := .14
const RELOAD := 4.6
const RANGE := 780.
const GOLD := Color("ffd575")
const TEAL := Color("82fff5")
var g
var locks:Array = []
var missiles:Array = []
var cooldown := 0.
var scanning := false
var progress := 0.
var empty_time := 0.
var body := SphereMesh.new()

func setup(game) -> void:
	g=game
	body.radius=.59
	body.height=1.18
	body.radial_segments=10
	body.rings=5
	var mat := StandardMaterial3D.new()
	mat.shading_mode=BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color=GOLD
	mat.emission_enabled=true
	mat.emission=GOLD
	mat.emission_energy_multiplier=4.
	body.material=mat
	reset()

func reset() -> void:
	for dart in missiles:
		if is_instance_valid(dart.node):
			dart.node.queue_free()
	missiles.clear()
	locks.clear()
	cooldown=0.
	progress=0.
	empty_time=0.
	scanning=false

func _alive(f:Dictionary) -> bool:
	return is_instance_valid(f.node) and not f.node.is_queued_for_deletion() and f.hp>0 and f in g.foes

func _blocked(a:Vector3,b:Vector3) -> bool:
	for rock:Vector4 in g.belt.rocks:
		var c := Vector3(rock.x,rock.y,rock.z)
		var closest := Geometry3D.get_closest_point_to_segment(c,a,b)
		if closest.distance_squared_to(c)<rock.w*rock.w*.81:
			return true
	return false

func _visible(f:Dictionary) -> bool:
	if not _alive(f) or not f.node.is_visible_in_tree():
		return false
	var pos:Vector3=f.node.position
	return g.p.position.distance_squared_to(pos)<RANGE*RANGE and g.cam.is_position_in_frustum(pos) and not _blocked(g.p.position,pos)

func prune_locks() -> void:
	for i in range(locks.size()-1,-1,-1):
		if not _visible(locks[i]):
			locks.remove_at(i)

# Give each visible ship one lock before stacking additional boss hits.
func _acquire() -> void:
	prune_locks()
	if locks.size()>=SLOTS:
		return
	var best := -INF
	var selected:Dictionary={}
	for f:Dictionary in g.foes:
		var used := locks.count(f)
		if used >= (3 if f.type>=3 else 1) or not _visible(f):
			continue
		var d:Vector3=f.node.position-g.p.position
		var score:float=-g.p.basis.z.dot(d.normalized())-.17*d.length()/RANGE-used*3.
		if score>best:
			best=score
			selected=f
	if not selected.is_empty():
		locks.append(selected)
		g.score_audio.acquire(locks.size())

func _launch() -> void:
	prune_locks()
	if locks.is_empty():
		empty_time=.65
		g.score_audio.play("denied")
		return
	var power:float=g.arsenal.damage(g)
	for i in locks.size():
		var side := -1. if i%2==0 else 1.
		var row := floorf(i*.5)
		var dart := MeshInstance3D.new()
		dart.mesh=body
		dart.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		g.fx.add_child(dart)
		dart.position=g.p.position+g.p.basis*Vector3(3.7*side,.36*row,-2.)
		g.fx.trail(dart,Vector3.ZERO,2)
		var dir:Vector3=g.p.basis*Vector3(side*(.61+row*.23),.35-row*.41,-1.).normalized()
		missiles.append({"node":dart,"target":locks[i],"dir":dir,"age":0.,"power":power})
	locks.clear()
	cooldown=RELOAD
	g.reactor.reveal()
	g.score_audio.play("burst")
	g.p.shake=maxf(g.p.shake,.11)

func _advance(dt:float) -> void:
	for i in range(missiles.size()-1,-1,-1):
		var m:Dictionary=missiles[i]
		var dart:MeshInstance3D=m.node
		var f:Dictionary=m.target
		m.age+=dt
		if not is_instance_valid(dart) or not _alive(f) or m.age>3.3:
			if is_instance_valid(dart):
				dart.queue_free()
			missiles.remove_at(i)
			continue
		var a:=dart.position
		var pos:Vector3=f.node.position
		var dist:=a.distance_to(pos)
		var speed:=lerpf(174.,486.,smoothstep(0.,.29,m.age))
		var lead:Vector3=pos+f.vel*minf(.23,dist/550.)
		var aim:=a.direction_to(lead)
		# The launcher fans out at long range. Close contacts steer immediately.
		var gain:=lerpf(4.,17.,smoothstep(.02,.24,m.age))
		if dist<45.: gain=45.
		var dir:Vector3=m.dir.lerp(aim,1.-exp(-gain*dt)).normalized()
		m.dir=dir
		var b:=a+dir*speed*dt
		var radius:=17. if f.type>=3 else (7. if f.heavy else 5.)
		var point:=Geometry3D.get_closest_point_to_segment(pos,a,b)
		var hit:=pos.distance_squared_to(point)<=radius*radius
		var blocked:=_blocked(a,point if hit else b)
		if blocked or hit:
			g.fx.blast(b if blocked else point,3. if blocked else 6.,2)
			dart.queue_free()
			missiles.remove_at(i)
			if not blocked:
				g.score_audio.play("impact")
				g.hit(f,49.*m.power)
			continue
		dart.position=b
		if dir.length_squared()>.5:
			dart.basis=Basis.looking_at(dir,Vector3.UP if absf(dir.y)<.97 else Vector3.RIGHT).scaled_local(Vector3(1.,1.,3.2))

func tick(dt:float,held:bool) -> void:
	_advance(dt)
	cooldown=maxf(0.,cooldown-dt)
	empty_time=maxf(0.,empty_time-dt)
	if held and cooldown<=0.:
		scanning=true
		empty_time=0.
		progress+=dt
		while progress>=INTERVAL:
			progress-=INTERVAL
			_acquire()
	elif scanning:
		scanning=false
		progress=0.
		_launch()

func draw(hud) -> void:
	var p:=Vector2(hud.size.x*.5,hud.size.y-144.)
	var tint:=TEAL
	var status:="N / MMB    HOLD TO LOCK"
	var fill:=1.
	if cooldown>0.:
		status="SALVO    %.1f s"%cooldown
		fill=1.-cooldown/RELOAD
		tint=hud.STEEL
	elif empty_time>0.:
		status="NO LOCK"
		tint=GOLD
		fill=0.
	elif scanning:
		var n:=locks.size()
		status="SCANNING   /   780 m" if n==0 else "RELEASE    /    %d LOCKED"%n
		fill=minf(1.,(n+progress/INTERVAL)/SLOTS)
		tint=GOLD
		var seen:={}
		for f:Dictionary in locks:
			if not _alive(f) or seen.has(f.node) or g.cam.is_position_behind(f.node.position):
				continue
			seen[f.node]=true
			var center:Vector2=g.cam.unproject_position(f.node.position)
			for i in 3:
				var a:float=TAU*i/3.+hud.clock*.7
				hud.draw_arc(center,27.,a,a+1.18,13,Color.BLACK,4.,true)
				hud.draw_arc(center,27.,a,a+1.18,13,GOLD,2.,true)
			var count:=locks.count(f)
			if count>1:
				hud.label("×%d"%count,center+Vector2(34,4),15,GOLD)
	hud.label(status,p,13,tint,.5)
	hud.meter(p+Vector2(-84,6),168,3,fill,tint,SLOTS)
