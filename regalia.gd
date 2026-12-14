extends Node3D

# Sun choir: broken orreries behind two fans of cut luminous crystal.
const GOLD = Color(1.0,0.56,0.13,0.95)
const IVORY = Color(1.0,0.89,0.61,1.0)
const ICE = Color(0.1,0.94,1.0,0.98)
const AETHER = Color(0.01,0.52,0.75,0.13)
const DUSK = Color(0.12,0.4,0.75,0.018)
var _s := SurfaceTool.new()
var _light := ShaderMaterial.new()
var _fans: Array[Node3D] = []
var _rings: Array[Node3D] = []
var _phase := 0.0
var _intensity := 0.0

func _vertex(v:Vector3,c:Color):
	_s.set_color(c)
	_s.add_vertex(v)

func _face(a:Vector3,b:Vector3,c:Vector3,ca:Color,cb:Color,cc:Color):
	_vertex(a,ca)
	_vertex(b,cb)
	_vertex(c,cc)

func _strip(a:Vector3,b:Vector3,w0:float,w1:float,c0:Color,c1:Color):
	var n := Vector3.BACK.cross(b-a).normalized()
	_face(a-n*w0,a+n*w0,b+n*w1,c0,c0,c1)
	_face(b+n*w1,b-n*w1,a-n*w0,c1,c1,c0)

func _star(p:Vector3,r:float):
	for i in 4:
		var u := Vector3.RIGHT.rotated(Vector3.BACK,i*PI/2)
		var v := u.cross(Vector3.BACK)
		_face(p+u*r,p+v*r*.16,p-v*r*.16,ICE,IVORY,IVORY)
		_face(p+u*r*1.5,p+v*r*.59,p-v*r*.59,DUSK,AETHER,AETHER)

func _orbital(radius:float,start:float,extent:float,width:float,color:Color):
	var count := ceili(20*extent)
	for j in count:
		var a := start+extent*j/count
		var b := start+extent*(j+1)/count
		_strip(Vector3.RIGHT.rotated(Vector3.BACK,a)*radius,Vector3.RIGHT.rotated(Vector3.BACK,b)*radius,width*1.25,width*1.25,color,color)

func _halo()->Mesh:
	_s.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 6:
		var a := i*TAU/6
		_orbital(0.98,a+0.09,0.85,0.017,GOLD)
		_orbital(0.91,a+0.18,0.68,0.009,IVORY)
		_orbital(0.70,a+0.12,0.46,0.018,ICE)
		for j in 7:
			var d := Vector3.RIGHT.rotated(Vector3.BACK,a+j*TAU/42)
			_strip(d*1.03,d*(1.2 if j==0 else 1.08),.018,.003,IVORY,GOLD)
		_star(Vector3.RIGHT.rotated(Vector3.BACK,a)*0.93,0.134)
	_star(Vector3.ZERO,0.28)
	return _s.commit()

func _fan()->Mesh:
	_s.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 6:
		var t := i/5.
		var base := Vector3(0.08+t*.34,0.12-t*.42,t*.12)
		var tip := Vector3(3.52-1.38*t,1.45-2.24*t,0.23+t*.83)
		var d := (tip-base).normalized()
		var n := Vector3.BACK.cross(d).normalized()
		var joint := base.lerp(tip,0.43)
		var a := joint+n*.164
		var b := joint-n*.086
		_face(base,a,tip,DUSK,AETHER,Color(0.0,0.75,1.0,.42))
		_face(base,b,tip,DUSK,Color(0.0,0.7,1,.29),DUSK)
		_strip(base,a,.005,.014,AETHER,GOLD)
		_strip(a,tip,.014,.006,GOLD,IVORY)
		_strip(b,tip,.023,.004,ICE,IVORY)
		_strip(joint+d*.18,tip,.054,0.002,AETHER,ICE)
		_star(tip,.13 if i else .24)
		for j in 3:
			var p := tip+d*(.13+j*.102)
			_strip(p,p+d*.04,.014,.006,ICE,AETHER)
	_strip(Vector3(-.6,.06,0),Vector3(-1.36,.06,0),.023,.005,GOLD,AETHER)
	return _s.commit()

func _mount(m:Mesh,parent:Node3D)->Node3D:
	var o := MeshInstance3D.new()
	o.mesh = m
	o.material_override = _light
	o.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(o)
	return o

func _ready():
	var sh := Shader.new()
	sh.code = """
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never;
uniform float phase;
uniform float intensity;
varying vec3 coord;
void vertex(){ coord=VERTEX; }
void fragment(){
	float pulse=pow(max(0.,cos(length(coord)*5.0-phase*4.)),6.);
	ALBEDO=COLOR.rgb*(1.3+intensity*1.1+pulse*1.2);
	ALPHA=COLOR.a;
}"""
	_light.shader = sh
	var fan := _fan()
	var orbit := _halo()
	for s in [-1.,1.]:
		var shoulder := Node3D.new()
		add_child(shoulder)
		shoulder.position = Vector3(s*3.85,.89,3.04)
		shoulder.scale.x = s
		_fans.append(_mount(fan,shoulder))
		_rings.append(_mount(orbit,shoulder))
	energize(0,0,false)

func energize(dt:float,ratio:float,active:bool):
	visible = active
	if not active: return
	_intensity = lerpf(_intensity,clampf(ratio,0.,1.),1.-exp(-7*dt))
	_phase += dt*(1.+_intensity*1.5)
	_light.set_shader_parameter("phase",_phase)
	_light.set_shader_parameter("intensity",_intensity)
	for i in _fans.size():
		_fans[i].rotation.z = -.14+.17*_intensity+.043*sin(_phase*2.1)
		_fans[i].scale = Vector3(.84+.16*_intensity,.79+.21*_intensity,1.)
		_rings[i].basis = Basis(Vector3.RIGHT,-.34)*Basis(Vector3.BACK,.48*_phase)
