extends Node3D
## HAVEN is a through-flight drydock. Its axis points at the entry corridor.
## AEGIS cruises on a parallel course and engages targets near the player.
const DOCKS := [Vector3(-325,-219,-552),Vector3(408,119,-536),Vector3(-320,170,-591)]
const RANGE := 104.
const SERVICE := 18.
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
	flagship.visible = carrier
	flagship.position = Vector3(184,-79,-162)
	flagship.look_at(Vector3(-90,0,-490))
	cooldown = 0.
	volley = 2.
	side = 1.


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
	if not flagship.visible: return
	var offset:Vector3 = g.p.basis*Vector3(165,-68,94)
	flagship.position = flagship.position.move_toward(pos+offset,dt*74.)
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
	for node:Node3D in [station,flagship]:
		if not node.visible or g.cam.is_position_behind(node.position): continue
		var point:Vector2 = g.cam.unproject_position(node.position)
		var dist:float = g.p.position.distance_to(node.position)
		if not Rect2(Vector2(88,90),hud.size-Vector2(176,214)).has_point(point): continue
		var dock := node==station
		var tint := CYAN if dock else BLUE
		var caption := "AEGIS" if not dock else ("HAVEN  %ds"%ceili(cooldown) if cooldown>0 else "HAVEN  +")
		var end := point+Vector2(-18,21)
		if point.x<hud.size.x*.5: end.x+=36
		hud.trace([point,end,end+Vector2.DOWN*4],Color(tint,.72))
		hud.label(caption+"   %dm"%roundi(dist),end+Vector2.DOWN*17,12,tint,.5)
