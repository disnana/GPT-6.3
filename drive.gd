extends RefCounted
## Continuous, steerable flight. No invulnerability, teleport or return anchor.
const COST := 35.
const TOP := 560.
const BRAKE := 1600.
const BOUND := 1360.
var spool := 0.
var burn := 0.
var speed := 0.
var cooldown := 0.
var streak := 0.
var angle := 0.
var reason := ""

func reset():
	spool = 0.
	burn = 0.
	speed = 0.
	cooldown = 0.
	streak = 0.
	angle = 0.
	reason = ""

func active()->bool:
	return spool>0 or burn>0 or speed>0

func status()->String:
	if spool>0: return "SPOOL %.1f"%spool
	if burn>0: return "BRAKE  %.1fs"%burn
	if speed>0: return "BRAKING"
	if cooldown>0: return "%.1fs"%cooldown
	return "35 EN"

func blocked(g)->String:
	if g.jump.windup>0 or g.jump.window>0: return "WARP ANCHOR"
	if g.p.pivot>0 or g.p.coasting: return "EXIT DRIFT"
	if not g.hunt and not g.endless and g.sector==2 and g.step in [1,2]: return "CORE INTERFERENCE"
	if g.reactor.energy<COST: return "NEED 35 EN"
	return ""

func press(g):
	if spool>0:
		cancel(g,"CANCELLED")
	elif burn>0:
		brake(g,"MANUAL")
	elif cooldown<=0 and speed<=0:
		var warning := blocked(g)
		if warning!="":
			cancel(g,warning)
			return
		spool = .7
		g.score_audio.play("spool")
		g.note("HYPERDRIVE    /    SPOOLING")

func cancel(g,warning:String):
	spool = 0.
	g.score_audio.play("denied")
	g.note("HYPERDRIVE    /    "+warning)

func brake(g,warning:String):
	burn = 0.
	g.score_audio.play("drift")
	g.note("BRAKING    /    "+warning)

# Distance to the near side of an inflated sphere along this tick's heading.
# It is safe to depart an exclusion zone when already facing away from it.
func approach(offset:Vector3,heading:Vector3,radius:float)->float:
	var depth := offset.dot(heading)
	if depth<=0: return INF
	var chord := radius*radius-offset.length_squared()+depth*depth
	return maxf(0.,depth-sqrt(chord)) if chord>0 else INF

func clearance(g,pos:Vector3,heading:Vector3)->float:
	var radial := pos.dot(heading)
	var free := sqrt(maxf(0.,BOUND*BOUND-pos.length_squared()+radial*radial))-radial
	reason = "SECTOR EDGE"
	for r:Vector4 in g.belt.rocks:
		var d := approach(Vector3(r.x,r.y,r.z)-pos,heading,r.w+11.)
		if d<free:
			free = d
			reason = "ASTEROID"
	var dock := approach(g.orbital.station.position-pos,heading,99.)
	if dock<free:
		free = dock
		reason = "HAVEN"
	if g.orbital.flagship.visible:
		var carrier := approach(g.orbital.flagship.position-pos,heading,100.)
		if carrier<free:
			free = carrier
			reason = "AEGIS"
	if g.capital and g.capital.visible:
		var hull := approach(g.capital.position-pos,heading,135. if g.sector==2 else 68.)
		if hull<free:
			free = hull
			reason = "CAPITAL SHIP"
	if not g.encounter.boss.is_empty():
		var boss := approach(g.encounter.boss.node.position-pos,heading,90.)
		if boss<free:
			free = boss
			reason = "BOSS"
	return maxf(0.,free)

func tick(g,dt:float):
	cooldown = maxf(0.,cooldown-dt)
	if not active() or dt<=0: return
	var p = g.p
	var heading:Vector3 = -p.basis.z
	if spool>0:
		var warning := blocked(g)
		if g.hurt>0: warning = "INTERRUPTED"
		if warning!="":
			cancel(g,warning)
			return
		spool = maxf(0.,spool-dt)
		if spool>0: return
		if clearance(g,p.position,heading)<120.:
			cancel(g,reason)
			return
		if not g.reactor.spend(COST):
			cancel(g,"NEED 35 EN")
			return
		burn = 1.65
		speed = maxf(1.,p.v.dot(heading))
		g.score_audio.play("warp")
		g.note("HYPERDRIVE    /    TAP AGAIN TO BRAKE")
		return

	# Flight has already applied normal thrust and steering. Replace just this
	# tick's translation, keeping the camera, velocity and collision pass aligned.
	var origin:Vector3 = p.position-p.v*dt
	var free := clearance(g,origin,heading)
	if burn>0:
		burn = maxf(0.,burn-dt)
		if free<=speed*speed/(2.*BRAKE)+speed*dt+24.: brake(g,reason)
		elif p.coasting: brake(g,"DRIFT")
		elif burn<=0: brake(g,"CRUISE")
	speed = move_toward(speed,TOP if burn>0 else 36.,dt*(980. if burn>0 else BRAKE))
	speed = minf(speed,free/dt)
	p.v = heading*speed
	p.position = origin+p.v*dt
	p.view(0.)
	if burn<=0 and speed<=36.:
		speed = 0.
		cooldown = 6.
		return

	# A sparse helix of local motes flows past the cockpit and chase views.
	streak -= dt
	if speed>190. and streak<=0 and g.motion>0:
		streak = .045
		angle += 2.4
		var rim:Vector3 = p.basis*Vector3(cos(angle),sin(angle),0)*18.
		for side in [-1.,1.]:
			var point:Vector3 = p.position+rim*side+heading*43.
			g.fx.beam(point,point-heading*speed*.095*g.motion,3)
