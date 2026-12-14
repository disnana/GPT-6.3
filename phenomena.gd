extends Node3D
## Signature skill visuals. Spatial arguments are in world metres.
## Each ribbon mesh is baked once per scene; animation runs on the GPU.

const RIBBON := """
shader_type spatial;
render_mode blend_add, unshaded, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;
uniform float age;
uniform int style;
uniform float spread;
varying float intensity;
void vertex(){
	intensity = COLOR.r;
	if(style == 0) {
		// Two families of orbit: outgoing shock front and collapsing spiral.
		float a = age*(COLOR.g-.5)*8.;
		VERTEX.xz = mat2(vec2(cos(a),sin(a)),vec2(-sin(a),cos(a))) * VERTEX.xz;
		VERTEX *= mix(.09+.91*(1.-pow(1.-age,4.)),1.-.95*age,COLOR.b);
	} else if(style == 1) {
		float a = age*6.5;
		VERTEX.xy = mat2(vec2(cos(a),sin(a)),vec2(-sin(a),cos(a))) * VERTEX.xy;
		VERTEX.xy *= spread * (1.-.88*smoothstep(.72,1.,age));
	} else if(style == 2) {
		VERTEX.xy *= spread*(.43+.57*age);
		VERTEX.z += .36*age*(1.-VERTEX.z);
	} else {
		float a = age*COLOR.g*.65;
		VERTEX.xz = mat2(vec2(cos(a),sin(a)),vec2(-sin(a),cos(a))) * VERTEX.xz;
		VERTEX *= .08+.92*(1.-pow(1.-age,2.5));
		VERTEX.y -= 10.*age*age*COLOR.g;
	}
}
void fragment(){
	float edge = max(0.,1.-abs(UV.y));
	float core = pow(edge,7.);
	float power = intensity * (1.-smoothstep(.62,1.,age));
	vec3 hue = vec3(1.,.42,.043);
	if(style == 0) {
		hue = mix(vec3(.15,.038,1.),vec3(.86,.093,1.),.5+.5*sin(UV.x*34.+age*15.));
		power *= .55+.45*cos(24.*UV.x-age*25.);
	} else if(style == 1) {
		power *= (.86+.14*sin(UV.x*38.-age*32.))*(1.+1.6*exp(-abs(UV.x-age)*17.));
	} else if(style == 2) {
		hue = vec3(.034,.61,1.);
		power *= .17+1.6*(1.-smoothstep(.0,.31,abs(UV.x-age)));
	} else {
		power *= .75+.25*sin(age*17.+UV.x*5.);
	}
	ALBEDO = hue*(1.9*edge*edge+3.2*core)+vec3(1.,.96,.85)*core*.92;
	ALPHA = power*smoothstep(1.4,7.,-VERTEX.z);
}
"""

const HORIZON := """
shader_type spatial;
render_mode blend_add, unshaded, depth_draw_never, cull_back, shadows_disabled, fog_disabled;
uniform float age;
varying vec3 p;
void vertex(){
	p = VERTEX;
	VERTEX *= .09+.91*(1.-pow(1.-age,4.));
}
void fragment(){
	float rim = pow(1.-clamp(dot(NORMAL,VIEW),0.,1.),3.);
	vec3 q = p*13.+vec3(4.,-6.,1.)*age;
	float wisp = sin(q.y+cos(q.x*1.6)+sin(q.z))*sin(q.x+q.z);
	float veil = pow(.5+.5*wisp,4.);
	ALBEDO = vec3(.52,.057,1.)*(rim*3.+.17*veil)+vec3(.16,.12,.74)*rim*veil;
	ALPHA = (1.-smoothstep(.46,1.,age))*smoothstep(1.4,7.,-VERTEX.z);
}
"""

var _ribbon := Shader.new()
var _horizon := Shader.new()
var _shell := SphereMesh.new()
var _meshes := {}


func _init() -> void:
	_ribbon.code = RIBBON
	_horizon.code = HORIZON
	_shell.radius = 1.
	_shell.height = 2.
	_shell.radial_segments = 64
	_shell.rings = 32


func _quad(s: SurfaceTool, a: Vector3, b: Vector3, u: Vector3, v: Vector3, t0: float, t1: float, data: Color) -> void:
	for i in [0,1,2,2,1,3]:
		var side := -1. if i%2==0 else 1.
		s.set_color(data)
		s.set_uv(Vector2(t0 if i<2 else t1,side))
		s.add_vertex(a+u*side if i<2 else b+v*side)


func _nova_mesh(s: SurfaceTool) -> void:
	for j in 11:
		var frame := Basis(Vector3.FORWARD, .29*j)*Basis(Vector3.RIGHT,.48+j*.22)
		for i in 96:
			var t := i/96.
			var f := (i+1)/96.
			var a := frame*Vector3(cos(t*TAU),0,sin(t*TAU))
			var b := frame*Vector3(cos(f*TAU),0,sin(f*TAU))
			var r := 1.-j*.058
			var w := .027 if j==0 else .011
			_quad(s,a*r,b*r,a*w,b*w,t,f,Color(1.,j%2,float(j>2)))


func _lance_mesh(s: SurfaceTool) -> void:
	for dir in [Vector3.RIGHT,Vector3.UP]:
		_quad(s,Vector3.ZERO,Vector3.BACK,dir*.41,dir*.41,0.,1.,Color(1.,0,0))
		_quad(s,Vector3.ZERO,Vector3.BACK,dir,dir,0.,1.,Color(.19,0,0))
	for j in 6:
		var previous := Vector3.ZERO
		var normal := Vector3.RIGHT
		for i in range(1,81):
			var t := i/80.
			var theta := TAU*(t*(3.+j*.35)+j/6.)
			var n := Vector3(cos(theta),sin(theta),0)
			var p := Vector3.BACK*t + n*(.26+.46*sin(t*PI))
			_quad(s,previous,p,normal*.064,n*.064,(i-1)/80.,t,Color(.81,0,0))
			previous = p
			normal = n


func _ice_mesh(s: SurfaceTool) -> void:
	for j in 6:
		var a := Vector3.RIGHT.rotated(Vector3.BACK,j*TAU/6.)
		var b := a.rotated(Vector3.BACK,TAU/6.)
		var side := (a+b).normalized()
		_quad(s,a*.1,Vector3.BACK*.99+a,a*.021,a*.056,0.,1.,Color(.6,0,0))
		for i in 14:
			var t := i/14.
			var r := .1+.9*t
			var axis := Vector3.BACK*t
			_quad(s,axis+a*r,axis+b*r,side*.053,side*.053,t,t,Color(.96,0,0))
			_quad(s,axis+a*r,axis+a*(r+.16)+Vector3.BACK*.035,side*.066,side*.001,t,t+.035,Color(.91,0,0))


func _feathers(s: SurfaceTool) -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 1447
	for j in 72:
		var theta := j*2.39996
		var y := 1.-(j+.5)/36.
		var d := Vector3(cos(theta)*sqrt(1.-y*y),y,sin(theta)*sqrt(1.-y*y))
		var u := d.cross(Vector3.UP).normalized()
		var v := d.cross(u)
		var tip := d*rng.randf_range(21.,48.)
		var data := Color(1.,rng.randf(),0)
		_quad(s,tip*.38,tip,u*.024,u*.46,0.,1.,data)
		_quad(s,tip*.38,tip,v*.024,v*.46,0.,1.,data)
		for i in 6:
			var t := i/6.
			var p := tip*(.74+t*.26)
			for signum in [-1.,1.]:
				var edge: Vector3 = p-d*2.+u*signum*(1.8-t)
				_quad(s,p,edge,d*.32,d*.01,t,t+.16,data)


func _layer(mesh: Mesh, xf: Transform3D, style: int, duration: float, spread := 1.) -> void:
	var instance := MeshInstance3D.new()
	var mat := ShaderMaterial.new()
	mat.shader = _horizon if mesh == _shell else _ribbon
	mat.set_shader_parameter("age",0.)
	if mesh != _shell:
		mat.set_shader_parameter("style",style)
		mat.set_shader_parameter("spread",spread)
	instance.mesh = mesh
	instance.material_override = mat
	instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	if style==1 or style==2:
		instance.custom_aabb = AABB(Vector3(-spread*1.3,-spread*1.3,0.),Vector3(spread*2.6,spread*2.6,1.))
	add_child(instance)
	instance.global_transform = xf
	var t := instance.create_tween()
	t.tween_property(mat,"shader_parameter/age",1.,duration)
	t.tween_callback(instance.queue_free)


func _mesh(style: int) -> ArrayMesh:
	if not _meshes.has(style):
		var s := SurfaceTool.new()
		s.begin(Mesh.PRIMITIVE_TRIANGLES)
		match style:
			0: _nova_mesh(s)
			1: _lance_mesh(s)
			2: _ice_mesh(s)
			3: _feathers(s)
		_meshes[style] = s.commit()
	return _meshes[style]


func nova(p: Vector3,r: float) -> void:
	var xf := Transform3D(Basis.IDENTITY.scaled(Vector3.ONE*maxf(.01,r)),p)
	_layer(_mesh(0),xf,0,1.8)
	_layer(_shell,xf,0,1.8)


func _ray(a: Vector3,b: Vector3,style: int,duration: float) -> void:
	var length := a.distance_to(b)
	if length<.01: return
	var z := a.direction_to(b)
	var x := z.cross(Vector3.UP if absf(z.y)<.95 else Vector3.RIGHT).normalized()
	var xf := Transform3D(Basis(x,z.cross(x),z*length),a)
	var spread := clampf(length*.025,3.8,12.) if style==1 else clampf(length*.092,6.,32.)
	_layer(_mesh(style),xf,style,duration,spread)


func lance(a: Vector3,b: Vector3) -> void:
	_ray(a,b,1,.34)


func stream(a: Vector3,b: Vector3) -> void:
	_ray(a,b,2,.4)


func ascension(p: Vector3) -> void:
	_layer(_mesh(3),Transform3D(Basis.IDENTITY,p),3,1.57)
