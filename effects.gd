extends Node3D
## Geometry is shared. Only the ship's recent exhaust positions are streamed.
const COLORS := [
	Vector3(.014,.82,1.),Vector3(1.,.029,.018),Vector3(1.,.39,.028),Vector3(.075,.27,1.)
]

const LIGHT := """
shader_type spatial;
render_mode blend_add, unshaded, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;
uniform vec3 tint;
uniform float age;
uniform int mode;
void vertex(){
	if(mode==1) {
		// Radial speed and direction are stored directly in the mesh.
		VERTEX *= .055 + 1.42*(1.-exp(-age*3.3));
	}
}
void fragment(){
	float h = max(0.,1.-abs(UV.y));
	float hot = pow(h,10.);
	float envelope = 1.;
	if(mode==0) {
		float head = age*1.42+.055;
		float pulse = 1.-smoothstep(.018,.36,abs(UV.x-head));
		envelope = (1.-smoothstep(.46,1.,age))*(.42+2.8*pulse);
	} else {
		envelope = (1.-smoothstep(.0,1.,age))*COLOR.r;
		if(mode==1) envelope *= smoothstep(0.,.95,UV.x);
	}
	ALBEDO = tint*(.54*h*h + 5.*hot)+vec3(1.)*hot*.83;
	ALPHA = envelope * smoothstep(.8, mode==0 ? 5. : 16., -VERTEX.z);
}
"""
const FIRE := """
shader_type spatial;
render_mode blend_add, unshaded, cull_back, depth_draw_never, shadows_disabled, fog_disabled;
uniform float age;
uniform vec3 tint;
varying vec3 coord;
float field(vec3 p){
	return sin(p.x+sin(p.y))*cos(p.y+sin(p.z))*sin(p.z+cos(p.x));
}
void vertex(){
	coord = VERTEX;
	float wave = field(coord*5.5+age*2.)+.39*field(coord*13.-age*3.);
	VERTEX *= (.09+.83*(1.-exp(-age*6.)))*(1.+.34*wave);
}
void fragment(){
	vec3 p=coord*5.5+age*2.;
	float a = field(p) + .61*field(p*2.4-age*6.) + .27*field(p*5.3);
	float ember = smoothstep(-.52,.55,a+.5-age*1.24);
	float edge = pow(1.-clamp(dot(NORMAL,VIEW),0.,1.),2.);
	ALBEDO = mix(tint*.19,tint*4.+vec3(.97,.67,.28)*ember,ember*ember) + tint*edge*.74
		+ vec3(1.,.89,.65)*5.*(1.-smoothstep(.0,.21,age));
	// Near-camera plasma must not fill the cockpit with white.
	ALPHA = (1.-smoothstep(.22,1.,age))*smoothstep(2.,24.,-VERTEX.z);
}
"""
const EXHAUST := """
shader_type spatial;
render_mode blend_add, unshaded, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;
uniform vec3 track[16];
uniform vec3 tint;
uniform float fraction;
varying float progress;
void vertex(){
	int i = int(VERTEX.x);
	vec3 center = track[i];
	vec3 tangent = track[max(i-1,0)]-track[min(i+2,15)];
	vec3 camera = CAMERA_POSITION_WORLD - MODEL_MATRIX[3].xyz;
	vec3 side = normalize(cross(tangent,camera-center)+vec3(.000001));
	progress = max(0.,(float(i)-fraction)/14.);
	VERTEX = center+side*UV.y*mix(1.21,.32,progress);
}
void fragment(){
	float edge = max(0.,1.-abs(UV.y));
	float core = pow(edge,7.);
	ALBEDO = tint*(.78*edge*edge+core*3.5)+vec3(1.)*core*.85;
	ALPHA = smoothstep(.8,4.,-VERTEX.z)*pow(max(1.-progress,0.),2.)*(.91+.09*sin(TIME*36.-progress*30.));
}
"""

var _light := Shader.new()
var _plasma := Shader.new()
var _wake := Shader.new()
var _shell := SphereMesh.new()
var _bolt: ArrayMesh
var _ring: ArrayMesh
var _jets: ArrayMesh
var _rail: ArrayMesh
var _rng := RandomNumberGenerator.new()


func _init() -> void:
	_light.code = LIGHT
	_plasma.code = FIRE
	_wake.code = EXHAUST
	_shell.radius = 1.
	_shell.height = 2.
	_shell.radial_segments = 36
	_shell.rings = 19
	_rng.randomize()
	var s := SurfaceTool.new()
	s.begin(Mesh.PRIMITIVE_TRIANGLES)
	for d in [Vector3.RIGHT,Vector3.UP]:
		_quad(s,Vector3.ZERO,Vector3.BACK,d,d)
	_bolt = s.commit()
	s.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 15:
		_quad(s,Vector3.RIGHT*i,Vector3.RIGHT*(i+1),Vector3.UP,Vector3.UP)
	_rail = s.commit()
	s.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 184:
		var n := Vector3(_rng.randfn(),_rng.randfn(),_rng.randfn()).normalized()
		var b := n*_rng.randf_range(.52,1.9)
		var a := b*_rng.randf_range(.44,.97)
		var edge := n.cross(Vector3.UP).normalized()*_rng.randf_range(.009,.041)
		_quad(s,a,b,edge*.18,edge)
		_quad(s,a,b,n.cross(edge)*.18,n.cross(edge))
	_jets = s.commit()
	s.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 80:
		var a := Vector3.RIGHT.rotated(Vector3.UP,TAU*i/80.)
		var b := Vector3.RIGHT.rotated(Vector3.UP,TAU*(i+1)/80.)
		_quad(s,a,b,a*.053,b*.053)
		_quad(s,a,b,Vector3.UP*.032,Vector3.UP*.032)
	_ring = s.commit()


func _quad(s: SurfaceTool,a: Vector3,b: Vector3,u: Vector3,v: Vector3) -> void:
	for i in [0,1,2,2,1,3]:
		var edge := -1. if i%2==0 else 1.
		s.set_color(Color.WHITE)
		s.set_uv(Vector2(0. if i<2 else 1.,edge))
		s.add_vertex(a+u*edge if i<2 else b+v*edge)


func _item(parent: Node3D,mesh: Mesh,k: int,shader: Shader,mode := 0) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var mat := ShaderMaterial.new()
	mat.shader = shader
	mat.set_shader_parameter("tint",COLORS[k])
	if shader == _light:
		mat.set_shader_parameter("mode",mode)
	if shader != _wake:
		mat.set_shader_parameter("age",0.)
	m.mesh = mesh
	m.material_override = mat
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(m)
	return m


func beam(a: Vector3,b: Vector3,k: int) -> void:
	var dist := a.distance_to(b)
	if dist < .01: return
	var laser := _item(self,_bolt,k,_light)
	var z := a.direction_to(b)
	var x := z.cross(Vector3.UP if absf(z.y)<.95 else Vector3.RIGHT).normalized()
	var w := clampf(.43+dist*.0017,.5,1.8)*(2.1 if k==2 else 1.)
	laser.global_transform = Transform3D(Basis(x*w,z.cross(x)*w,z*dist),a)
	var t := laser.create_tween()
	t.tween_property(laser.material_override,"shader_parameter/age",1.,.19 if k==2 else .14)
	t.tween_callback(laser.queue_free)


func blast(p: Vector3,r: float,k: int) -> void:
	var root := Node3D.new()
	add_child(root)
	root.global_position = p
	var duration := clampf(.36+r*.031,.42,1.44)
	var t := root.create_tween().set_parallel()
	var plasma := _item(root,_shell,k,_plasma)
	plasma.scale = Vector3.ONE*r
	plasma.rotation = Vector3(_rng.randf(),_rng.randf(),_rng.randf())*TAU
	t.tween_property(plasma.material_override,"shader_parameter/age",1.,duration)
	var sparks := _item(root,_jets,k,_light,1)
	sparks.scale = Vector3.ONE*r
	sparks.rotation = -plasma.rotation
	sparks.extra_cull_margin = 1.
	t.tween_property(sparks.material_override,"shader_parameter/age",1.,duration*1.39)
	if r >= 2.:
		var wave := _item(root,_ring,k,_light,2)
		wave.rotation.z = _rng.randf_range(-.45,.45)
		wave.rotation.x = _rng.randf_range(-.29,.29)
		wave.scale = Vector3.ONE*r*.17
		t.tween_property(wave,"scale",Vector3.ONE*r*2.54,duration*.74).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_OUT)
		t.tween_property(wave.material_override,"shader_parameter/age",1.,duration*.74)
		var flash := OmniLight3D.new()
		flash.omni_range = r*3.5
		flash.light_color = Color(COLORS[k].x,COLORS[k].y,COLORS[k].z)
		flash.light_energy = 7.
		root.add_child(flash)
		t.tween_property(flash,"light_energy",0.,duration*.43)
	t.chain().tween_callback(root.queue_free)


class Wake extends Node3D:
	var offset: Vector3
	var ribbon: MeshInstance3D
	var points := PackedVector3Array()
	var elapsed := 0.
	const INTERVAL := .036

	func _process(delta: float) -> void:
		var pos := to_global(offset)
		if points.is_empty() or points[0].distance_squared_to(pos)>4900.:
			points.resize(16)
			points.fill(pos)
		elapsed += delta
		while elapsed >= INTERVAL:
			elapsed -= INTERVAL
			for i in range(15,1,-1):
				points[i] = points[i-1]
			points[1] = points[0].lerp(pos,clampf(1.-elapsed/maxf(delta,.0001),0.,1.))
		points[0] = pos
		ribbon.global_transform = Transform3D(Basis.IDENTITY,pos)
		var local := points.duplicate()
		for i in 16:
			local[i] -= pos
		ribbon.material_override.set_shader_parameter("track",local)
		ribbon.material_override.set_shader_parameter("fraction",1.-elapsed/INTERVAL)


func trail(ship: Node3D,offset: Vector3,k: int) -> void:
	var wake := Wake.new()
	wake.offset = offset
	ship.add_child(wake)
	wake.ribbon = _item(wake,_rail,k,_wake)
	wake.ribbon.top_level = true
	wake.ribbon.extra_cull_margin = 160.
