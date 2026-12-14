extends Node3D
## A spell is built from two-sided ribbons in local space. All filaments, branches,
## runes and sparks in a layer share a draw call. Position is always world-space.

const TINT := [
	Color(1, .189, .022), Color(.045, .71, 1), Color(.51, .13, 1),
	Color(1, .57, .066), Color(1, .025, .097)
]
const UP := Vector3.UP

const RIBBON := """
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;
uniform vec3 tint;
uniform float age = 0.;
uniform float gain = 1.;
uniform float travel = 0.;
uniform float gravity = 0.;
void vertex(){
	// Velocity in normal and per-spark speed in UV2. The mesh's extra
	// cull margin covers the trajectory outside the initial bounds.
	VERTEX += NORMAL * UV2.x * travel * (1.-exp(-age*3.));
	VERTEX.y -= gravity*UV2.x*age*age;
}
void fragment(){
	float w = max(0.,1.-abs(UV.y));
	float pulse = .84 + .16*sin(UV.x*13.-TIME*18.);
	float body = w*w;
	float core = pow(body, 5.);
	ALBEDO = tint * (body * 2.0 + core * 1.8) + vec3(1.)*core*.87;
	ALPHA = COLOR.r * gain * pulse;
}
"""

const SHELL := """
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_back, shadows_disabled;
uniform vec3 tint;
uniform float gain = 1.;
uniform float heart = 0.;
varying vec3 p;
void vertex(){p = normalize(VERTEX);}
void fragment(){
	float t = TIME * 5.;
	float bands = sin(p.y*12. + t + 3.*sin(p.z*6.-t) + 2.*sin(p.x*9.+t));
	float facing = abs(dot(NORMAL,VIEW));
	float edge = pow(1.-min(1.,facing),3.);
	float coil = pow(max(0.,bands),6.);
	ALBEDO = tint * (edge*2.5 + .045 + coil*.24 + heart*(.8+coil*2.))
		+ vec3(1.)*heart*(pow(facing, 3.)*2.+coil*.4);
	ALPHA = gain;
}
"""

var _strip := Shader.new()
var _shell := Shader.new()
var _sphere := SphereMesh.new()
var _rng := RandomNumberGenerator.new()
var _glyphs: Array[ArrayMesh] = []
var _lights := 0


func _init() -> void:
	_strip.code = RIBBON
	_shell.code = SHELL
	_sphere.radius = 1
	_sphere.height = 2
	_sphere.radial_segments = 24
	_sphere.rings = 12
	_rng.randomize()


class Threads:
	var vertices := PackedVector3Array()
	var colors := PackedColorArray()
	var uv := PackedVector2Array()
	var speeds := PackedVector2Array()
	var velocities := PackedVector3Array()
	var indices := PackedInt32Array()

	func point(p: Vector3, side: Vector3, dist: float, power: float, velocity: Vector3, speed: float) -> void:
		for s in [-1., 1.]:
			vertices.append(p + side*s)
			colors.append(Color(power, 0, 0))
			uv.append(Vector2(dist, s))
			speeds.append(Vector2(speed, 0))
			velocities.append(velocity)

	func line(a: Vector3, b: Vector3, side: Vector3, power: float, end := 1., v := Vector3.UP, speed := 0.) -> void:
		var n := vertices.size()
		point(a, side, 0., power, v, speed)
		point(b, side*end, a.distance_to(b), power, v, speed)
		indices.append_array([n,n+1,n+2,n+1,n+3,n+2])

	func ring(r: float, width: float, alpha: float, y := 0., count := 80, wall := false) -> void:
		for i in count:
			var theta := TAU * (i+.5)/count
			var normal := Vector3(cos(theta), 0, sin(theta))
			var side := (Vector3.UP if wall else normal) * width
			var p := normal*r + Vector3.UP*y
			var step := normal.cross(Vector3.UP)*r*tan(PI/count)
			line(p-step,p+step,side,alpha)

	func build() -> ArrayMesh:
		var data := []
		data.resize(Mesh.ARRAY_MAX)
		data[Mesh.ARRAY_VERTEX] = vertices
		data[Mesh.ARRAY_COLOR] = colors
		data[Mesh.ARRAY_TEX_UV] = uv
		data[Mesh.ARRAY_TEX_UV2] = speeds
		data[Mesh.ARRAY_NORMAL] = velocities
		data[Mesh.ARRAY_INDEX] = indices
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, data)
		return mesh


func _layer(parent: Node3D, mesh: Mesh, k: int, gain := 1.) -> MeshInstance3D:
	var layer := MeshInstance3D.new()
	var mat := ShaderMaterial.new()
	mat.shader = _shell if mesh == _sphere else _strip
	mat.set_shader_parameter("tint", Vector3(TINT[k].r,TINT[k].g,TINT[k].b))
	mat.set_shader_parameter("gain",gain)
	layer.mesh = mesh
	layer.material_override = mat
	layer.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(layer)
	return layer


func _at(p: Vector3) -> Node3D:
	var node := Node3D.new()
	add_child(node)
	node.global_position = p
	return node


func _light(parent: Node3D, kind: int, reach: float, time: float) -> void:
	if _lights >= 5: return
	_lights += 1
	var l := OmniLight3D.new()
	l.light_color = TINT[kind]
	l.omni_range = reach
	l.light_energy = 5.
	l.omni_attenuation = 1.35
	parent.add_child(l)
	l.tree_exited.connect(func(): _lights -= 1)
	l.create_tween().tween_property(l, "light_energy", 0., time).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)


func _fade(t: Tween, node: MeshInstance3D, d: float, delay := 0.) -> void:
	t.tween_property(node.material_override,"shader_parameter/gain",0.,d).set_delay(delay)


func cast(a: Vector3, b: Vector3, kind: int) -> void:
	var distance := a.distance_to(b)
	if distance < .01: return
	var axis := a.direction_to(b)
	var u := axis.cross(UP if abs(axis.y)<.9 else Vector3.RIGHT).normalized()
	var v := axis.cross(u)
	var beam := Threads.new()
	var count := clampi(ceili(distance*1.7), 6, 75)
	var electric := kind == 2 or kind == 3
	for j in (4 if electric else 3):
		var last := Vector3.ZERO
		var side := u
		for i in range(1,count+1):
			var f := float(i)/count
			var amplitude := sin(PI*f)*minf(1.,distance*.12)
			var angle := f*distance*(1.85 if kind == 1 else .95)+PI*j
			var pt := (b-a)*f
			if electric:
				pt += (u*_rng.randfn()+v*_rng.randfn())*(.095+.094*j)*amplitude
			elif j>0:
				pt += (u*cos(angle)+v*sin(angle))*amplitude*(.1+.21*f)
			var width := (.138 if j==0 else .041)*(.3+.7*minf(f*10.,1.))
			side = v if j%2 else u
			var gain := 1. if j==0 else .56
			beam.line(last,pt,side*width,gain)
			beam.line(last,pt,axis.cross(side)*width,gain)
			if j==0:
				beam.line(last,pt,side*width*4.,.135)
				if electric and i%5==0:
					var tail := pt+axis*.9+(u*_rng.randfn()+v*_rng.randfn())*.86
					beam.line(pt,tail,side*.056,.68,.015)
			last = pt
	var root := _at(a)
	var mesh := _layer(root,beam.build(),kind,1.25)
	var t := root.create_tween().set_parallel()
	_fade(t,mesh,.19 if electric else .26,.026)
	t.chain().tween_callback(root.queue_free)


func burst(p: Vector3, kind: int, radius: float) -> void:
	var root := _at(p)
	var r := maxf(.28,radius)
	var t := root.create_tween().set_parallel()
	var bubble := _layer(root,_sphere,kind,1.25)
	bubble.scale = Vector3.ONE*r*.13
	t.tween_property(bubble,"scale",Vector3.ONE*r,.35).set_trans(Tween.TRANS_QUART).set_ease(Tween.EASE_OUT)
	_fade(t,bubble,.36)
	var shock := Threads.new()
	shock.ring(1.,.076,.97)
	shock.ring(.91,.016,.65)
	shock.ring(1.,.094,.6,0.,64,true)
	var disc := _layer(root,shock.build(),kind)
	disc.scale = Vector3.ONE*r*.14
	t.tween_property(disc,"scale",Vector3.ONE*r*1.12,.44).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	_fade(t,disc,.34,.1)
	var spray := Threads.new()
	for i in clampi(int(48+r*16),48,154):
		var dir := Vector3(_rng.randfn(),_rng.randfn()+.36,_rng.randfn()).normalized()
		var side := dir.cross(UP).normalized()
		var speed := _rng.randf_range(.32,1.23)
		var size := r*_rng.randf_range(.004,.026)
		var tip := dir*size*(12. if kind==1 else 7.)
		spray.line(Vector3.ZERO,tip,side*size,.94,.045,dir,speed)
		spray.line(Vector3.ZERO,tip,dir.cross(side)*size,.81,.045,dir,speed)
	var sparks := _layer(root,spray.build(),kind,1.8)
	sparks.extra_cull_margin = 3.*r
	sparks.material_override.set_shader_parameter("age",0.)
	sparks.material_override.set_shader_parameter("travel",r)
	sparks.material_override.set_shader_parameter("gravity",r*.75)
	t.tween_property(sparks.material_override,"shader_parameter/age",1.,.78).from(0.)
	_fade(t,sparks,.56,.22)
	if r>.65: _light(root,kind,r*1.6+.9,.36)
	t.chain().tween_callback(root.queue_free)


func echo(a: Vector3, b: Vector3, duration: float) -> Node3D:
	var root := _at(a)
	var length := a.distance_to(b)
	if length < .02:
		root.queue_free()
		return root
	var axis := a.direction_to(b)
	var u := axis.cross(UP if abs(axis.y)<.9 else Vector3.RIGHT).normalized()
	var v := axis.cross(u)
	var lines := Threads.new()
	lines.line(Vector3.ZERO,b-a,u*.055,.94)
	lines.line(Vector3.ZERO,b-a,v*.055,.94)
	lines.line(Vector3.ZERO,b-a,u*.24,.18)
	lines.line(Vector3.ZERO,b-a,v*.24,.18)
	var count := clampi(int(length*6.),12,120)
	for j in 2:
		var prev := Vector3.ZERO
		for i in range(1,count+1):
			var f := float(i)/count
			var t := f*length*2.1+j*PI
			var wing := u*cos(t)+v*sin(t)
			var p := axis*f*length + wing*sin(PI*f)*.19
			lines.line(prev,p,wing*.033,.63)
			if i%7==0:
				lines.line(p,p+wing*.13,axis*.067,.84,.01)
			prev = p
	var mesh := _layer(root,lines.build(),3)
	var tw := root.create_tween().set_parallel()
	tw.tween_method(func(t: float): mesh.basis = Basis(axis,t), 0., duration*2.5,duration)
	_fade(tw,mesh,duration*.21,duration*.79)
	tw.chain().tween_callback(root.queue_free)
	return root


func _glyph(pattern: int) -> ArrayMesh:
	if _glyphs.is_empty():
		for j in 3:
			var lines := Threads.new()
			var r := [1.,.748,.52][j] as float
			lines.ring(r,.012,.88)
			lines.ring(r-.043,.005,.68)
			lines.ring(r,.028,.39,0.,80,true)
			var n := 12-j*3
			for i in n:
				var angle := TAU*i/n
				var radial := Vector3(cos(angle),0.,sin(angle))
				var tangent := radial.cross(UP)
				var p := radial*(r-.085)
				for s in [-1.,1.]:
					var point: Vector3 = p+tangent*s*.051
					lines.line(p+radial*.08,point,tangent*.009,.93)
					lines.line(point,p-radial*.1,tangent*.012,.69,.12)
					lines.line(p+tangent*s*.08,p+tangent*s*.13,radial*.012,.82,.12)
				lines.line(p-radial*.04,p+radial*.041,tangent*.023,.9,.04)
				if j>0:
					var step := TAU*2./n
					var next := Vector3(cos(angle+step),0.,sin(angle+step))*(r-.085)
					lines.line(p,next,(next-p).normalized().cross(UP)*.008,.62)
			_glyphs.append(lines.build())
	return _glyphs[pattern]


func field(p: Vector3, kind: int, duration: float) -> void:
	var root := _at(p+UP*.115)
	var t := root.create_tween().set_parallel()
	for j in 3:
		var wheel := _layer(root,_glyph(j),kind)
		wheel.position.y = j*.044
		wheel.scale = Vector3.ONE*.08
		t.tween_property(wheel,"scale",Vector3.ONE*4.,minf(.38,duration*.45)).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
		t.tween_property(wheel,"rotation:y",duration*[.29,-.46,.77][j],duration)
		_fade(t,wheel,duration*.19,duration*.81)
	var flare := Threads.new()
	for j in 96:
		var phi := TAU*j/96.
		var d := Vector3(cos(phi),0,sin(phi))
		var base := d*_rng.randf_range(3.71,4.05)
		var height := _rng.randf_range(.14,1.43)
		flare.line(base,base+UP*height,d.cross(UP)*.078,.43,.01)
	var pillars := _layer(root,flare.build(),kind)
	t.tween_property(pillars,"rotation:y",duration*.23,duration)
	_fade(t,pillars,duration*.4,duration*.6)
	t.chain().tween_callback(root.queue_free)


func orb(kind: int) -> Node3D:
	var root := Node3D.new()
	var size := .26 if kind==4 else .18
	var core := _layer(root,_sphere,kind,1.9)
	core.scale = Vector3.ONE*size
	core.material_override.set_shader_parameter("heart",1.)
	var shell := _layer(root,_sphere,kind,.88)
	shell.scale = Vector3.ONE*size*1.6
	var wheel := _layer(root,_glyph(0),kind,1.5)
	wheel.scale = Vector3.ONE*size*2.
	wheel.rotation.x = .85
	# Tween creation requires a node that has entered the tree.
	wheel.ready.connect(func():
		wheel.create_tween().set_loops().tween_property(wheel,"rotation:y",TAU,.78).from(0.)
	)
	var sparks := CPUParticles3D.new()
	sparks.amount = 34
	sparks.lifetime = .25
	sparks.local_coords = false
	sparks.direction = UP
	sparks.spread = 180.
	sparks.initial_velocity_min = .27
	sparks.initial_velocity_max = 1.33
	sparks.gravity = Vector3.ZERO
	sparks.scale_amount_min = size*.23
	sparks.scale_amount_max = size*.94
	var falloff := Curve.new()
	falloff.add_point(Vector2(0,1))
	falloff.add_point(Vector2(1,.025))
	sparks.scale_amount_curve = falloff
	var jewel := SphereMesh.new()
	jewel.height = 2.
	jewel.radius = 1.
	jewel.radial_segments = 6
	jewel.rings = 3
	sparks.mesh = jewel
	sparks.material_override = core.material_override
	sparks.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(sparks)
	return root
