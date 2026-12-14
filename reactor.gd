extends RefCounted
## The reserve is shared between long burns and emergency power transfers.
const PRICE := [260,540,900]
var rank := 0
var energy := 100.
var delay := 0.

var cold := false
var settle := 0.
var last_contact := Vector3.ZERO

func reveal():
	cold = false
	settle = 0.

func hidden_from(observer:Vector3,ship:Vector3)->bool:
	return cold and observer.distance_squared_to(ship)>180.*180.

func reset():
	reveal()
	last_contact = Vector3.ZERO
	energy = 100.
	delay = 0.

func upgrade(c)->bool:
	if rank>=PRICE.size():
		c.feedback = "ALREADY AT MAXIMUM"
		return false
	if not c.spend(PRICE[rank]): return false
	rank += 1
	c.feedback = "GENERATOR ONLINE"
	return true

func spend(cost:float)->bool:
	if cost<=0 or energy<cost: return false
	reveal()
	energy -= cost
	delay = 2.
	return true

func tick(g,dt:float):
	delay = maxf(0.,delay-dt)
	var p = g.p
	if p.free_flight and p.priority==p.COOLING and not p.boosting and delay<=0 and not g.drive.active() and g.arsenal.overdrive<=0 and p.v.length_squared()<=80.*80. and g.heat<=.1:
		settle = minf(1.25,settle+dt)
		cold = settle>=1.25
	else:
		reveal()
	if cold: return
	last_contact = p.position
	if delay>0 or g.drive.active(): return
	var rate := 5.+rank*2.
	if g.p.boosting or g.heat>.7: rate *= .4
	energy = minf(100.,energy+dt*rate)

func transfer(g):
	var p = g.p
	var shield:float = g.career.max_shield()
	var mode:int = p.priority
	var full:bool
	match mode:
		p.DRIVE: full = p.reserve>=1.
		p.COOLING: full = g.heat<=0.
		p.BARRIER: full = g.shield>=shield
		_: full = g.charge>=1.
	if full or energy<40.:
		g.note("SYSTEM FULL" if full else "NEED 40 EN")
		g.score_audio.play("denied")
		return
	spend(40.)
	match mode:
		p.DRIVE:
			p.reserve = minf(1.,p.reserve+.65)
			p.locked = false
			g.note("BOOST INJECTION")
		p.COOLING:
			g.heat = 0.
			g.jammed = false
			g.note("HEAT PURGED")
		p.BARRIER:
			g.shield = minf(shield,g.shield+35.)
			g.note("SHIELD SURGE")
		_:
			g.charge = minf(1.,g.charge+.45)
			g.note("ARC CHARGED")
	g.score_audio.play("reward")
