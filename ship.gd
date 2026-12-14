extends Node3D

# Meridian-class variable-geometry skiff. Bake a hull once per livery.
const DARK = Color("162031")
const RAIL = Color("38485d")
const METAL = Color("8594a6")
const BRASS = Color("c68d50")
const GLASS = Color("15416a")
const Z_AXIS = Basis(Vector3.RIGHT,PI/2)
static var fleet := {}
var kind:int = 0
var hull:Color
var accent:Color
var plasma:Color
var wings:Array[Node3D] = []
var jets:Array[Node3D] = []
var phase := 0.0
var _groups := {}
var frame := Transform3D.IDENTITY

func _surface(channel: int) -> SurfaceTool:
	if not _groups.has(channel):
		var s := SurfaceTool.new()
		s.begin(Mesh.PRIMITIVE_TRIANGLES)
		_groups[channel] = s
	return _groups[channel]

func _tri(s: SurfaceTool, a: Vector3, b: Vector3, c: Vector3) -> void:
	var n := (c-a).cross(b-a)
	if n.length_squared() < 1e-17:
		return
	s.set_normal(n.normalized())
	s.add_vertex(a)
	s.add_vertex(b)
	s.add_vertex(c)

# Section data: height along axis, radii on local X and Z, local X offset.
func shape(origin: Vector3, sections: Array, tint: Color, channel := 0, sides := 8, rot := Basis.IDENTITY) -> void:
	var s := _surface(channel)
	s.set_color(tint)
	var xf := frame * Transform3D(rot,origin)
	var prev := PackedVector3Array()
	for j in sections.size():
		var v: Vector4 = sections[j]
		var row := PackedVector3Array()
		for i in sides:
			var a := TAU*i/sides
			row.append(xf * Vector3(v.w+cos(a)*v.y,v.x,sin(a)*v.z))
		for i in sides:
			var k := (i+1)%sides
			if j:
				_tri(s,prev[i],prev[k],row[k])
				_tri(s,prev[i],row[k],row[i])
			if j == 0:
				_tri(s,row[0],row[k],row[i])
			if j == sections.size()-1:
				_tri(s,row[0],row[i],row[k])
		prev = row

func axis(delta: Vector3) -> Basis:
	var y := delta.normalized()
	var x := y.cross(Vector3.BACK if abs(y.z)<0.96 else Vector3.UP).normalized()
	return Basis(x,y,x.cross(y))

func rod(a: Vector3,b: Vector3,r: float,tint: Color,channel := 0, sides := 8) -> void:
	shape(a,[Vector4(0,r,r,0),Vector4(a.distance_to(b),r,r,0)],tint,channel,sides,axis(b-a))

func bake() -> ArrayMesh:
	var result := ArrayMesh.new()
	for ch in _groups:
		var s: SurfaceTool = _groups[ch]
		s.index()
		s.commit(result)
		var mat := StandardMaterial3D.new()
		mat.vertex_color_use_as_albedo = true
		mat.vertex_color_is_srgb = true
		mat.metallic = [0.65,0.26,0.10,0.72][ch]
		mat.roughness = [0.31,0.41,0.62,0.08][ch]
		if ch == 2:
			mat.emission_enabled = true
			mat.emission = Color.WHITE
			mat.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY
			mat.emission_energy_multiplier = 4.0
		result.surface_set_material(result.get_surface_count()-1,mat)
	_groups.clear()
	return result

func skin(rows:Array,col:Color,ch:=1,n:=8):
	var profile := []
	for v in rows:
		profile.append(Vector4(v[0],v[1],v[2],0))
	shape(Vector3.ZERO,profile,col,ch,n,Z_AXIS)

# Tapered panel with a chamfered leading edge, span and chord independent.
func panel(a:Vector4,b:Vector4,h:float,col:Color,ch:=1):
	var s := _surface(ch)
	s.set_color(col)
	var prev := []
	for v in [a,b]:
		var row := []
		for edge in [Vector2(-1,0),Vector2(-0.76,1),Vector2(0.92,1),Vector2(1,0),Vector2(0.92,-1),Vector2(-0.76,-1)]:
			row.append(frame*Vector3(v.x,v.y+h*edge.y,v.z+edge.x*v.w))
		for i in 6:
			var k := (i+1)%6
			if prev.is_empty():
				_tri(s,row[0],row[i],row[k])
			else:
				_tri(s,row[0],row[k],row[i])
				_tri(s,prev[i],row[i],row[k])
				_tri(s,prev[i],row[k],prev[k])
		prev = row

func _body()->ArrayMesh:
	var w := 1.32 if kind==3 else 1.0
	frame = Transform3D(Basis.IDENTITY.scaled(Vector3(w,1,1)),Vector3.ZERO)
	skin([[-6.2,0.08,0.08],[-4.3,0.52,0.28],[-1.1,1,0.56],[1,1,0.57],[3.9,0.59,0.36]],DARK)
	skin([[-6.15,0.11,0.08],[-4.9,0.41,0.24],[-4.5,0.47,0.25]],accent)
	skin([[-4.44,0.49,0.26],[-1,1.05,0.62],[0.42,1.08,0.64]],hull)
	skin([[0.49,1.08,0.64],[2.9,0.81,0.48],[3.7,0.66,0.41]],hull)
	frame.origin.y = 0.36
	skin([[-3.84,0.03,0.01],[-2.15,0.54,0.59],[-1.05,0.6,0.65],[0.46,0.31,0.24]],RAIL,0,12)
	skin([[-3.67,0.05,0.09],[-2.1,0.52,0.63],[-1.03,0.55,0.69],[0.27,0.32,0.31]],GLASS,3,12)
	skin([[-1.71,0.56,0.68],[-1.65,0.56,0.68]],BRASS,0,12)
	skin([[-0.86,0.57,0.68],[-0.66,0.53,0.65],[0.37,0.35,0.33],[2.92,0.24,0.16]],hull)
	frame = Transform3D.IDENTITY
	for i in 10:
		var z := 0.59+i*0.195
		var y := 0.706-i*0.013
		rod(Vector3(-0.23,y,z),Vector3(0.23,y,z),0.057,DARK,0,5)
		rod(Vector3(-0.17,y+0.047,z),Vector3(0.17,y+0.047,z),0.012,plasma,2,4)
	for s in [-1.0,1.0]:
		rod(Vector3(0.73*s,0.36,-1.85),Vector3(0.55*s,0.36,2.9),0.079,accent,1)
		rod(Vector3(0.47*s,0.30,2.86),Vector3(0.25*s,0.24,4.6),0.044,METAL)
		rod(Vector3(0.41*s,0.24,3.1),Vector3(0.12*s,0.24,3.1),0.05,plasma,2)
	frame.origin.y = 0.24
	skin([[2.19,0.32,0.22],[3.65,0.45,0.14],[4.67,0.08,0.08]],accent)
	frame = Transform3D.IDENTITY
	return bake()

func _wing()->ArrayMesh:
	var sweep := [0.0,-0.82,-4.0,0.2][kind] as float
	var rake := -0.48 if kind==2 else 0.17
	var depth := 1.7 if kind==3 else 0.65
	panel(Vector4(0.46,0,-0.3,2.6),Vector4(4.94,rake,3.59+sweep,depth),0.116,DARK)
	panel(Vector4(0.55,0,-0.42,2.47),Vector4(3.85,0.78*rake,2.56+0.77*sweep,depth+0.34),0.165,hull)
	panel(Vector4(3.9,rake*0.79,2.62+sweep*0.78,depth+0.31),Vector4(4.58,rake*0.94,3.24+0.92*sweep,depth+0.13),0.145,accent)
	panel(Vector4(4.64,rake*0.95,3.29+sweep*0.94,depth+0.11),Vector4(4.97,rake,3.62+sweep,depth),0.132,hull)
	panel(Vector4(1.8,0.069,0.22,0.27),Vector4(3.73,rake*0.77,2.19+0.75*sweep,0.14),0.177,accent)
	panel(Vector4(1.85,0,2.13,0.44),Vector4(3.66,rake*0.72,3.23+0.73*sweep,0.31),0.18,RAIL,0)
	for i in 4:
		var u := 2.25+i*0.30
		var z := 2.28+0.18*i+sweep*(0.45+0.06*i)
		rod(Vector3(u,0.22,z),Vector3(u+0.16,0.22,z+0.094),0.033,BRASS)
	frame.origin = Vector3(4.93,rake,3.59+sweep)
	skin([[-1.99,0.028,0.028],[-0.68,0.16,0.17],[0.69,0.13,0.11]],RAIL,0)
	skin([[-0.75,0.16,0.18],[0.04,0.19,0.19],[0.38,0.15,0.15]],hull)
	skin([[0.44,0.166,0.166],[0.6,0.15,0.15]],plasma,2)
	frame = Transform3D.IDENTITY
	# Canted stabilizers, mounted on the engine shoulders.
	frame.origin = Vector3(1.39,0.28,0.10)
	frame.basis = Basis(Vector3.BACK,0.94 if kind!=2 else -0.90)
	panel(Vector4(0,0,2.58,1.29),Vector4(1.88,0,4.12,0.29),0.079,RAIL,0)
	panel(Vector4(0.1,0,2.51,1.16),Vector4(1.39,0,3.59,0.56),0.084,hull)
	panel(Vector4(1.43,0,3.66,0.5),Vector4(1.83,0,4.05,0.32),0.087,accent)
	panel(Vector4(0.77,0,3.23,0.22),Vector4(1.19,0,3.62,0.058),0.092,accent)
	frame = Transform3D(Basis.IDENTITY,Vector3(1.4,0,0))
	skin([[-2.77,0.35,0.30],[-1.21,0.61,0.59],[2.96,0.58,0.58],[4.02,0.465,0.465]],DARK,0,12)
	skin([[-2.65,0.4,0.36],[-1.23,0.68,0.64],[0.12,0.66,0.64]],hull,1,12)
	skin([[0.16,0.65,0.65],[0.52,0.65,0.65]],accent,1,12)
	skin([[0.59,0.66,0.66],[1.56,0.64,0.64],[2.35,0.61,0.61]],hull,1,12)
	for i in 12:
		var v := Vector3.UP.rotated(Vector3.BACK,TAU*i/12)
		rod(v*0.58+Vector3.BACK*2.36,v*0.54+Vector3.BACK*3.34,0.042,BRASS if i%3==0 else RAIL,0,5)
		rod(v*0.54+Vector3.BACK*3.56,v*0.48+Vector3.BACK*4.06,0.079,METAL,0,5)
	for i in 3:
		var z := 2.49+0.26*i
		skin([[z,0.614,0.614],[z+0.09,0.614,0.614]],METAL,0,12)
	skin([[3.17,0.586,0.586],[3.28,0.586,0.586]],plasma,2,16)
	skin([[3.34,0.66,0.66],[3.59,0.63,0.63]],RAIL,0,16)
	skin([[4,0.42,0.42],[4.09,0.42,0.42]],plasma,2,16)
	skin([[4.09,0.31,0.31],[4.11,0.30,0.30]],Color.WHITE,2,16)
	frame = Transform3D.IDENTITY
	return bake()

func _jet()->ArrayMesh:
	skin([[0,0.4,0.4],[0.26,0.36,0.36],[1,0.001,0.001]],plasma,2,12)
	var m := bake()
	var material := ShaderMaterial.new()
	var shader := Shader.new()
	shader.code = """
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never;
uniform vec3 tint : source_color;
varying float distance_to_nozzle;
void vertex(){distance_to_nozzle=VERTEX.z;}
void fragment(){
	float f=1.-distance_to_nozzle;
	ALBEDO=mix(tint,vec3(1.),pow(f,6.))*3.2;
	ALPHA=f*f;
}"""
	material.shader = shader
	material.set_shader_parameter("tint",Vector3(plasma.r,plasma.g,plasma.b))
	m.surface_set_material(0,material)
	return m

func _part(parent:Node3D,mesh:ArrayMesh)->MeshInstance3D:
	var part := MeshInstance3D.new()
	part.mesh = mesh
	part.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(part)
	return part

func _ready():
	hull = [Color("f1ede3"),Color("a9c4d9"),Color("bc1d34"),Color("453347")][kind]
	accent = [Color("00a49f"),Color("2360a9"),Color("191829"),Color("b02831")][kind]
	plasma = Color("2deeff") if kind<2 else Color("ff3413")
	if not fleet.has(kind):
		fleet[kind] = [_body(),_wing(),_jet()]
	var meshes:Array = fleet[kind]
	_part(self,meshes[0])
	for i in [-1,1]:
		var wing := _part(self,meshes[1])
		wing.scale.x = i
		wings.append(wing)
		var jet := _part(wing,meshes[2])
		jet.position = Vector3(1.4,0,4.1)
		jets.append(jet)
	fly(0,0.46,0,false)

func fly(dt:float,throttle:float,bank:float,boost:bool):
	phase += dt
	for i in wings.size():
		var s := 2*i-1
		var sweep := (0.13 if boost else 0.0)-0.075*(1.0-throttle)
		wings[i].basis = Basis(Vector3.BACK,bank*0.065+0.03*s)*Basis(Vector3.UP,-s*sweep)*Basis.from_scale(Vector3(s,1,1))
		jets[i].scale.z = (0.47+throttle*1.28+(1.4 if boost else 0.0))*(1.0+0.065*sin(64*phase+i*3))
