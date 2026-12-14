extends Node3D
## HAVEN is a through-flight drydock. Its axis points at the entry corridor.
## AEGIS cruises on a parallel course and engages targets near the player.
const DOCKS := [Vector3(-325,-219,-552),Vector3(408,119,-536),Vector3(-320,170,-591)]
const RANGE := 104.
const SERVICE := 18.
const CURRENT := ["OCEAN  /  COOLING", "RINGS  /  BOOST", "ECLIPSE  /  ARC"]
const GLOW := [Color("52fff2"),Color("ffb745"),Color("d690ff")]
const DURATION := 12.
const X := Vector3.RIGHT
const Y := Vector3.UP
const Z := Vector3.BACK
const IVORY := Color("e4e9ed")
const STEEL := Color("53708a")
const INK := Color("162436")
const BRASS := Color("dd8637")
const CYAN := Color("52fff2")
const GOLD := Color("ffd789")
const BLUE := Color("6ebcff")
var g
var station := Node3D.new()
var flagship := Node3D.new()
var wheel := Node3D.new()
var channel := Node3D.new()
var deck := Node3D.new()
var previous := Vector3.ZERO
var current := 0.
var recovery := 0.
var refill := 0.
var cooldown := 0.
var volley := 0.
var side := 1.
var parts := []
var paint := ShaderMaterial.new()


func setup(game) -> void:
	g = game
	if not get_parent(): g.add_child(self)
	add_child(station)
	add_child(flagship)
	station.add_child(wheel)
	paint.shader = Shader.new()
	paint.shader.code = """
shader_type spatial;
varying vec4 tint;
void vertex() { tint=INSTANCE_CUSTOM; }
void fragment() {
	vec2 cell=abs(fract(UV*4.)-.5);
	float seam=smoothstep(.45,.5,max(cell.x,cell.y));
	ALBEDO=tint.rgb*(1.-seam*.2);
	METALLIC=.47;
	ROUGHNESS=.39;
	EMISSION=tint.rgb*tint.a;
}
"""
	_build_station()
	_build_carrier()
	station.add_child(channel)
	flagship.add_child(deck)
	deck.position = Y*50.
	_guide(deck,BLUE,19.)
	hide_all()


func _plate(pos:Vector3, size:Vector3, col:Color, rot:=Basis.IDENTITY, glow:=0.) -> void:
	var c := col.srgb_to_linear()
	c.a = glow
	parts.append([Transform3D(rot.scaled_local(size),pos),c])


func _bake(host:Node3D) -> void:
	var batch := MultiMesh.new()
	batch.transform_format = MultiMesh.TRANSFORM_3D
	batch.use_custom_data = true
	batch.mesh = BoxMesh.new()
	batch.instance_count = parts.size()
	for i in parts.size():
		batch.set_instance_transform(i,parts[i][0])
		batch.set_instance_custom_data(i,parts[i][1])
	var obj := MultiMeshInstance3D.new()
	obj.multimesh = batch
	obj.material_override = paint
	obj.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	host.add_child(obj)
	parts.clear()


func _build_station() -> void:
	for i in 64:
		var b := Basis(Z,TAU*i/64.)
		var out := b.y
		_plate(out*48,Vector3(4.84,7,12),INK,b)
		_plate(out*48,Vector3(4.52,6,14),STEEL if i%4 else BRASS,b)
		for sign_z in [-1.,1.]:
			_plate(out*47+Z*7.3*sign_z,Vector3(4.2,2.8,1.2),IVORY,b)
			_plate(out*44+Z*7.2*sign_z,Vector3(4.08,.56,1.3),CYAN,b,3.)
			_plate(out*50+Z*7.2*sign_z,Vector3(3.5,.51,.75),GOLD,b,1.7)
		if i%8==0:
			_plate(out*55,Vector3(9,11,23),IVORY,b)
			_plate(out*57,Vector3(9.4,3,23.4),INK,b)
			_plate(out*57,Vector3(7,1.1,24),CYAN,b,2.)
			_plate(out*64,Vector3(.6,9,.67),STEEL,b)
			_plate(out*69,Vector3(.86,.86,.86),GOLD,b,4.)
		_plate(out*35,Vector3(3.56,1.9,5),STEEL,b)
		_plate(out*34+Z*2.6,Vector3(3.3,.47,.68),CYAN,b,1.8)
		if i%4==0: _plate(out*40,Vector3(1.4,11,2),BRASS,b)
	_bake(wheel)
	# Fixed photovoltaic sails either side of the rotating slip.
	for s in [-1.,1.]:
		_plate(Vector3(67*s,0,-17),Vector3(65,2,2),STEEL)
		_plate(Vector3(48*s,0,-12),Vector3(5,6,11),INK)
		for j in 3:
			var p := Vector3((76+j*12)*s,0,-17)
			_plate(p,Vector3(11.6,57,.54),BRASS)
			for k in 10:
				_plate(p+Y*(k-4.5)*5.6,Vector3(11.2,5.3,.72),Color("264887"))
			_plate(p,Vector3(.22,57,.85),IVORY)
	_bake(station)


func _build_carrier() -> void:
	_plate(Vector3.ZERO,Vector3(18,9,96),INK)
	for i in 10:
		var z := -45.+i*10
		_plate(Vector3(0,0,z),Vector3(16,10,9.6),IVORY if i%3 else STEEL)
		for s in [-1.,1.]:
			_plate(Vector3(9*s,0,z),Vector3(3,4,8.7),BRASS)
			_plate(Vector3(10.6*s,1,z),Vector3(.38,.57,6),CYAN,Basis.IDENTITY,2.)
	_plate(Vector3(0,5.6,-6),Vector3(13,1,89),INK)
	for s in [-1.,1.]:
		_plate(Vector3(5*s,6.2,-6),Vector3(.36,.22,88),BLUE,Basis.IDENTITY,2.)
		for i in 12:
			_plate(Vector3(4*s,6.2,i*6-45),Vector3(1.25,.21,.62),GOLD,Basis.IDENTITY,1.8)
		_plate(Vector3(15*s,-1,4),Vector3(13,5,48),STEEL,Basis(Y,-s*.24))
		_plate(Vector3(19*s,0,20),Vector3(9,10,61),INK)
		_plate(Vector3(19*s,0,12),Vector3(10,11,35),IVORY)
		for i in 5:
			_plate(Vector3(19*s,0,31+i*4),Vector3(10.2,11.4,2),STEEL)
		for x in [5.,19.]:
			_plate(Vector3(x*s,0,51),Vector3(6,6,2),BLUE,Basis.IDENTITY,4.)
			_plate(Vector3(x*s,0,54),Vector3(3.4,3.4,5),CYAN,Basis.IDENTITY,3.)
	_plate(Vector3(0,11,32),Vector3(9,12,12),STEEL)
	_plate(Vector3(0,17,32),Vector3(21,4,10),IVORY)
	_plate(Vector3(0,17,32),Vector3(22,1.8,11),CYAN,Basis.IDENTITY,1.6)
	_plate(Vector3(3,23,32),Vector3(.8,10,.8),BRASS)
	_bake(flagship)


# Broken light rails show the flyable aperture. A single draw per guide.
func _guide(host:Node3D, tint:Color, radius:float) -> void:
	for child in host.get_children():
		host.remove_child(child)
		child.queue_free()
	for i in 8:
		var b := Basis(Z,i*PI*.25)
		for j in [-1.,1.]:
			var tip:Vector3 = b.y*radius+b.x*2.*j
			_plate(tip,Vector3(4,.42,.58),tint,b,3.)
			for k in 3:
				var pos:Vector3 = b.y*(radius+1.+k)+Z*j*(5.+k*6.)
				_plate(pos,Vector3(1.7,.44,2.),tint,b,1.9)
	_bake(host)


func recovery_point() -> Vector3:
	return deck.global_position


func hide_all() -> void:
	hide()
	station.hide()
	flagship.hide()


func reset(carrier:bool) -> void:
	show()
	station.show()
	station.position = DOCKS[g.sector]
	station.look_at(Vector3.ZERO)
	wheel.rotation.z = 0.
	_guide(channel,GLOW[g.sector],29.)
	channel.show()
	deck.hide()
	current = 0.
	recovery = 0.
	refill = 0.
	previous = station.to_local(g.p.position)
	flagship.visible = carrier
	flagship.position = Vector3(184,-79,-162)
	flagship.look_at(Vector3(-90,0,-490))
	cooldown = 0.
	volley = 2.
	side = 1.


func _passage(local:Vector3,dt:float) -> void:
	recovery = maxf(0.,recovery-dt)
	channel.visible = recovery<=0.
	channel.rotate_z(-.34*dt)
	# Require a continuous crossing. A warp across the dock is not a passage.
	if channel.visible and g.hp>0 and previous.z*local.z<=0. and previous.z!=0. and previous.distance_squared_to(local)<64.:
		var crossing := previous.lerp(local,previous.z/(previous.z-local.z))
		if crossing.length()<30.:
			current = DURATION
			recovery = 30.
			channel.hide()
			g.note(CURRENT[g.sector]+"    +12s")
			g.score_audio.play("ascend")
			for i in 8:
				var rim := Basis(Z,i*PI*.25)*Y*30.
				g.fx.beam(station.to_global(rim-Z*24.),station.to_global(rim+Z*24.),3)
	previous = local
	if current<=0.: return
	var elapsed := minf(current,dt)
	current -= elapsed
	match g.sector:
		0: g.heat = maxf(0.,g.heat-.32*elapsed)
		1: g.p.reserve = minf(1.,g.p.reserve+.30*elapsed)
		2: g.charge = minf(1.,g.charge+.14*elapsed)


func _rendezvous(pos:Vector3,dt:float) -> void:
	refill = maxf(0.,refill-dt)
	var guiding:bool = not g.auto and Input.is_key_pressed(KEY_O) and not Input.is_key_pressed(KEY_P)
	if not guiding:
		var offset:Vector3 = g.p.basis*Vector3(165,-68,94)
		flagship.position = flagship.position.move_toward((pos+offset).limit_length(1280.),dt*74.)
	deck.visible = guiding and refill<=0.
	if not deck.visible: return
	var inbound := pos-recovery_point()
	if inbound.length_squared()>900.:
		deck.look_at(pos,Y if absf(inbound.normalized().y)<.98 else X)
		return
	if g.hp<=0.: return
	# Leave any live return anchor and in-flight missiles intact.
	g.jump.cooldown = 0.
	g.salvo.cooldown = 0.
	g.p.reserve = 1.
	g.p.locked = false
	refill = 24.
	deck.hide()
	g.score_audio.play("reward")
	g.note("AEGIS    /    WARP + SALVO + BOOST")
	for side_x in [-1.,1.]:
		g.fx.beam(flagship.to_global(Vector3(5*side_x,6,-18)),pos,0)
		g.fx.beam(flagship.to_global(Vector3(5*side_x,6,18)),pos,0)


func tick(dt:float) -> void:
	if not visible: return
	wheel.rotate_z(.094*dt)
	cooldown = maxf(0.,cooldown-dt)
	var pos:Vector3 = g.p.position
	var local := station.to_local(pos)
	if local.length()<RANGE:
		# Magnetic guidance keeps ships away from the solid spinning rim.
		var radial := Vector3(local.x,local.y,0.)
		var r := radial.length()
		if absf(local.z)<12. and r>30. and r<54.:
			var n := station.basis*Z*(1. if local.z>=0. else -1.)
			g.p.position += n*(12.01-absf(local.z))
			if g.p.v.dot(n)<0.: g.p.v=g.p.v.slide(n)
		if cooldown<=0 and g.hp>0 and (g.hp<g.career.HULL[g.career.frame] or g.shield<g.career.max_shield() or g.p.reserve<.93 or g.heat>.15):
			g.hp = minf(g.hp+32.,g.career.HULL[g.career.frame])
			g.shield = g.career.max_shield()
			g.p.reserve = 1.
			g.p.locked = false
			g.heat = 0.
			g.jammed = false
			cooldown = SERVICE
			g.score_audio.play("reward")
			g.note("HAVEN    /    REPAIRED + RECHARGED")
			for i in 4: g.fx.beam(wheel.to_global(Basis(Z,i*PI*.5)*X*35.),pos,0)
	_passage(station.to_local(g.p.position),dt)
	if not flagship.visible: return
	_rendezvous(pos,dt)
	volley -= dt
	if volley>0.: return
	volley = .24
	var best := 530.*530.
	var mark := {}
	for enemy in g.foes:
		var d := flagship.position.distance_squared_to(enemy.node.position)
		if d<best and enemy.node.position.distance_squared_to(pos)<490.*490.:
			mark = enemy
			best = d
	if mark.is_empty(): return
	volley = 2.4
	side *= -1.
	var emitter := flagship.to_global(Vector3(side*19,5,-9))
	g.fx.beam(emitter,mark.node.position,0)
	g.fx.blast(mark.node.position,4,0)
	g.hit(mark,17.)


func draw(hud) -> void:
	if not visible: return
	var center:Vector2 = hud.size*.5
	var on_port := Input.is_key_pressed(KEY_P)
	var on_deck := flagship.visible and Input.is_key_pressed(KEY_O) and not on_port
	if flagship.visible:
		var state := "%ds"%ceili(refill) if refill>0 else "REFIT"
		hud.label("O    AEGIS    /    "+state,Vector2(hud.size.x-35,145),14,BLUE,1.)
	if current>0.:
		hud.label("%s    %.1fs"%[CURRENT[g.sector],current],center+Vector2.UP*149,15,GLOW[g.sector],.5)
		hud.meter(center+Vector2(-96,-141),192,3,current/DURATION,GLOW[g.sector])
	elif on_port:
		var bonus:String = "THREAD RING    /    "+CURRENT[g.sector] if recovery<=0. else "RING    /    %ds"%ceili(recovery)
		hud.label(bonus,center+Vector2.UP*149,14,GLOW[g.sector],.5)
	for node:Node3D in [station,flagship]:
		if not node.visible: continue
		var dock := node==station
		var active := on_port if dock else on_deck
		var goal := recovery_point() if not dock and active else node.position
		var tint := CYAN if dock else BLUE
		var q:Vector3 = g.cam.to_local(goal)
		var point:Vector2 = g.cam.unproject_position(goal) if q.z<-.1 else Vector2.INF
		var caption := "AEGIS" if not dock else ("HAVEN  %ds"%ceili(cooldown) if cooldown>0 else "HAVEN  +")
		if not Rect2(Vector2(110,90),hud.size-Vector2(220,235)).has_point(point):
			if not active: continue
			var arrow := Vector2(q.x,-q.y).normalized()
			if arrow==Vector2.ZERO: arrow = Vector2.DOWN
			point = center+arrow*hud.size.y*.23
			hud.trace([point-arrow*13+arrow.orthogonal()*8,point,point-arrow*13-arrow.orthogonal()*8],tint,2)
		var dist:float = g.p.position.distance_to(goal)
		var end := point+Vector2(76 if point.x<center.x*.7 else -76,39)
		hud.trace([point,end,end+Vector2.DOWN*4],Color(tint,.72))
		hud.label(caption+"   %dm"%roundi(dist),end+Vector2.DOWN*17,13,tint,.5)
