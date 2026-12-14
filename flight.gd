extends Node3D

var v := Vector3.FORWARD*68
var engine := 68.0
var reserve := 1.0
var locked := false
var boosting := false
var free_flight := false
var coasting := false
var pivot := 0.0
var pivot_cd := 0.0
var bank := 0.0
var spin := 0.0
var pitch := 0.0
var yaw := 0.0
var cam := Camera3D.new()
var craft := Node3D.new()
var skin
var shown := -1
func equip(id:int):
	if id==shown: return
	shown = id
	if skin:
		skin.hide()
		skin.queue_free()
	if id==0: skin = preload("res://ship.gd").new()
	else:
		skin = preload("res://frames.gd").new()
		skin.model = id
	craft.add_child(skin)

var view_id := 0
var preferred_view := 0
var cockpit = preload("res://cockpit.gd").new()
var g
var shake := 0.0
# Priorities shift regeneration only. A switch never refills a resource.
enum { BALANCED, DRIVE, COOLING, BARRIER }
const GRID = ["BALANCED","DRIVE","COOLING","BARRIER"]
const RESPONSE = ["ALL SYSTEMS NORMAL","FASTER BOOST   /   SLOWER SHIELD","FASTER COOLING   /   SLOWER BOOST","FASTER SHIELD   /   SLOWER COOLING"]
const RECHARGE = [1.,1.65,.55,1.]
const DISSIPATION = [1.,1.,1.45,.6]
const REPAIR = [1.,.5,1.,1.8]
var priority := BALANCED
var dash_cd := 0.
var last_side := 0
var tap_window := 0.
var warp_pulse := 0.
var mouse := Vector2.ZERO
var turn := Vector2.ZERO

func _ready():
	g = get_parent()
	add_child(craft)
	equip(g.career.frame)
	g.add_child(cam)
	cam.add_child(cockpit)
	cam.near = 0.16
	cam.far = 15000
	reset()

func cycle_view():
	preferred_view = (view_id+1)%3
	view_id = preferred_view
	view(0.)

func reset(sortie:=false):
	view_id = preferred_view if sortie else 0
	transform = Transform3D.IDENTITY
	v = Vector3.FORWARD*68
	engine = 68
	reserve = 1
	locked = false
	free_flight = false
	coasting = false
	boosting = false
	pivot = 0
	pivot_cd = 0
	priority = BALANCED
	dash_cd = 0.
	tap_window = 0.
	bank = 0
	spin = 0
	pitch = 0
	yaw = 0
	turn = Vector2.ZERO
	mouse = Vector2.ZERO
	shake = 0
	warp_pulse = 0.
	craft.rotation = Vector3.ZERO
	cam.fov = 70
	view(1)

func toggle_assist():
	free_flight = not free_flight
	g.note("ASSIST OFF    /    INERTIA" if free_flight else "ASSIST ON    /    CRUISE")
	g.score_audio.play("drift")

func route_power():
	priority = (priority+1)%GRID.size()
	g.score_audio.play("lock")
	g.note(GRID[priority]+"   /   "+RESPONSE[priority])

func tap_side(side:int):
	if last_side==side and tap_window>0:
		tap_window = 0.
		sidestep(side)
	else:
		last_side = side
		tap_window = .27

func sidestep(side:int):
	if dash_cd>0 or pivot>0: return
	if locked or reserve<.35:
		g.note("SIDE BURN    /    NEED 35% BOOST")
		return
	# Add lateral momentum, keeping the current heading and forward velocity.
	# Normal damping arrests the slide. Drift lets pilots carry it through.
	v += basis.x*side*255.
	reserve -= .35
	dash_cd = 1.7
	bank = -.68*side
	g.score_audio.play("drift")
	g.fx.blast(position-basis.x*side*3.,2.8,0)

func reverse():
	if pivot_cd>0: return
	pivot = 0.52
	pivot_cd = 2.8
	g.score_audio.play("roll")

func step(dt:float,steer:Vector2,axes:Vector3,roll:float,boost:bool,drift:bool):
	tap_window -= dt
	dash_cd = maxf(0,dash_cd-dt)
	pivot_cd -= dt
	var old := boosting
	if reserve>=0.32: locked = false
	boosting = boost and not locked and pivot<=0
	if boosting and not old: g.score_audio.play("boost")
	if drift and not coasting: g.score_audio.play("drift")
	coasting = drift or free_flight or pivot>0
	reserve = clampf(reserve+dt*(-0.36 if boosting else 0.20*RECHARGE[priority]*(1.+.25*g.career.ranks[3])),0,1)
	if reserve<=0: locked = true
	var goal := 72.0+axes.z*(58 if axes.z>0 else 63)
	engine = move_toward(engine,g.career.SPEED[g.career.frame] if boosting else goal,dt*(280 if boosting else 151))
	var agility := 2.18-clampf((engine-65)*.007,-.48,1.18)
	if coasting: agility = 3.2
	agility *= g.career.TURN[g.career.frame]
	turn = turn.lerp(steer.limit_length(),1.-exp(-16*dt))
	if pivot>0:
		var part := minf(dt,pivot)
		var a := 1.-pivot/.52
		pivot -= part
		var b := 1.-pivot/.52
		var phi := PI*(smoothstep(0.,1.,b)-smoothstep(0.,1.,a))
		rotate_object_local(Vector3.UP,phi)
		craft.rotation.z = TAU*smoothstep(0.,1.,b)
		if pivot<=0: craft.rotation.z = 0
	else:
		rotate_object_local(Vector3.UP,-turn.x*agility*dt)
		rotate_object_local(Vector3.RIGHT,-turn.y*agility*dt)
		spin = lerpf(spin,roll*2.8,1-exp(-10*dt))
		rotate_object_local(Vector3.BACK,spin*dt)
		bank = lerpf(bank,-turn.x*.96-axes.x*.32,1-exp(-7*dt))
		craft.rotation.z = bank
	basis = basis.orthonormalized()
	var wish := basis*Vector3(axes.x*48,axes.y*46,-engine)
	if not coasting:
		v = v.lerp(wish,1.-exp(-dt*(5.8 if boosting else 4.2)))
	else:
		if free_flight and pivot<=0:
			var thrust := 275. if boosting else axes.z*117.
			v = (v+basis*Vector3(axes.x*70.,axes.y*70.,-thrust)*dt).limit_length(g.career.SPEED[g.career.frame]+9)
		else:
			v = (v+basis*Vector3(axes.x,axes.y,0)*dt*43).limit_length(g.career.SPEED[g.career.frame]+9)
	position += v*dt
	if position.length()>1400:
		var n := position.normalized()
		position = n*1399
		v = v.bounce(n)*.74
		basis = Basis.looking_at(-n,basis.y if absf(n.dot(basis.y))<.98 else basis.x)
		g.note("RETURN TO FLIGHT ZONE")
	skin.fly(dt,clampf(engine/130,0,1),bank,boosting)
	view(dt)

func warp_view():
	# Snap the boom to the new pose. Ease the lens separately in all views.
	cam.basis = basis.rotated(basis.z,bank*.23)
	warp_pulse = .46
	view(0.)

func view(dt:float):
	shake = move_toward(shake,0,dt*2)
	var chase := basis.rotated(basis.z,bank*0.23)
	cam.basis = cam.basis.slerp(chase,1-exp(-dt*(22 if pivot<=0 else 15))).orthonormalized()
	var fov := 69+clampf((v.length()-70)*.106,-3,17)
	warp_pulse = maxf(0.,warp_pulse-dt)
	var pulse := (1.-smoothstep(.37,.46,warp_pulse))*smoothstep(0.,.37,warp_pulse)
	cam.fov = lerpf(cam.fov,fov+21.*pulse*g.motion,1-exp(-dt*(19 if warp_pulse>0 else 6)))
	cockpit.visible = view_id==1
	craft.visible = view_id!=1
	if view_id==1:
		cockpit.instruments(self,pulse)
		cam.basis = basis.rotated(basis.z,bank*.48)
		cam.position = position+basis*Vector3(0,1.25,-1.5)
		return
	var boom := Vector3(0,3.9 if view_id==2 else 5.2,10.3 if view_id==2 else 15.8)
	cam.position = position+cam.basis*(boom+Vector3(sin(g.time*93),cos(g.time*105),0)*shake*g.motion)
