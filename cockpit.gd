extends Node3D

# Canopy coordinates are specified at the vertical FOV of 69 degrees.
const FRAME = Color("101721")
const TRIM = Color("394759")
const EDGE = Color("718097")
const CYAN = Color("39ebde")
const GOLD = Color("ffae34")
var groups := {}
var gauges := []
var materials := {}

func mat(c:Color,glow:=false)->StandardMaterial3D:
	if materials.has(c): return materials[c]
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.metallic = 0.52
	m.roughness = 0.39
	if glow:
		m.emission_enabled = true
		m.emission = c
		m.emission_energy_multiplier = 1.7
	materials[c] = m
	return m

func piece(a:Vector3,b:Vector3,w:float,h:float,c:Color,glow:=false):
	if not groups.has(c): groups[c] = []
	var axis := (b-a).normalized()
	var side := Vector3.BACK.cross(axis).normalized()
	groups[c].append(Transform3D(Basis(axis*a.distance_to(b),side*w,axis.cross(side)*h),(a+b)/2))
	mat(c,glow)

func beam(a:Vector3,b:Vector3,w:float):
	piece(a,b,w,0.06,FRAME)
	piece(a+Vector3.BACK*.033,b+Vector3.BACK*.033,w*.58,.012,TRIM)
	var edge := Vector3.BACK*.037+Vector3.BACK.cross((b-a).normalized())*w*.40
	piece(a+edge,b+edge,.002,.004,EDGE)
	for i in [0.1,0.9]:
		var p := a.lerp(b,i)+Vector3.BACK*.04
		piece(p,p+Vector3.RIGHT*.006,.006,.004,EDGE)

func panel(x:float,c:Color):
	var p := Vector3(x,-.49,.84*-1)
	piece(p+Vector3.LEFT*.108,p+Vector3.RIGHT*.108,.096,.06,TRIM)
	p.z += .032
	piece(p+Vector3.LEFT*.101,p+Vector3.RIGHT*.101,.084,.006,FRAME)
	p.z += .005
	for i in 17:
		var a := p+Vector3(.011*(i-8),.011,0)
		piece(a,a+Vector3.UP*(.010 if i%4 else .018),.0015,.001,c,true)
		piece(a+Vector3.DOWN*.012,a+Vector3.DOWN*.025,.008,.001,TRIM)
	for i in 4:
		var a := p+Vector3(-.089+i*.012,-.029,.002)
		piece(a,a+Vector3.RIGHT*.007,.003,.002,c,true)
	var value := MeshInstance3D.new()
	value.mesh = BoxMesh.new()
	value.material_override = mat(c,true)
	value.position = p+Vector3(-.092,-.007,.003)
	value.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(value)
	gauges.append(value)

func _ready():
	for s in [-1.,1.]:
		var path := [Vector3(.18*s,.68,-.91),Vector3(.65*s,.54,-.86),
			Vector3(.97*s,.25,-.83),Vector3(.93*s,-.17,-.81),
			Vector3(.74*s,-.41,-.77),Vector3(.28*s,-.50,-.82)]
		for i in path.size()-1:
			beam(path[i],path[i+1],.042 if i<3 else .065)
		beam(path[3],Vector3(1.23*s,-.25,-.81),.035)
		beam(path[1],Vector3(.79*s,.72,-.84),.06)
		for i in 8:
			var a:Vector3 = path[3].lerp(path[4],.28+i*.052)+Vector3.BACK*.041
			piece(a,a+Vector3(.004*s,.006,0),.004,.003,GOLD if i<2 else CYAN,true)
		for i in 5:
			var a:Vector3 = path[4].lerp(path[5],.39+i*.066)+Vector3.BACK*.043
			piece(a,a+Vector3(.012*s,.002,0),.006,.005,EDGE)
	piece(Vector3(-.61,-.615,-.86),Vector3(.61,-.615,-.86),.32,.08,FRAME)
	beam(Vector3(-.4,-.45,-.88),Vector3(.4,-.45,-.88),.028)
	panel(-.235,CYAN)
	panel(0,Color("91c9ff"))
	panel(.235,GOLD)
	for c in groups:
		var inst := MultiMeshInstance3D.new()
		var multi := MultiMesh.new()
		multi.transform_format = MultiMesh.TRANSFORM_3D
		multi.mesh = BoxMesh.new()
		multi.instance_count = groups[c].size()
		for i in multi.instance_count: multi.set_instance_transform(i,groups[c][i])
		inst.multimesh = multi
		inst.material_override = materials[c]
		inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(inst)
	groups.clear()
	var pane := MeshInstance3D.new()
	pane.mesh = QuadMesh.new()
	pane.scale = Vector3(3.5,2,1)
	pane.position.z = -.96
	var glass := ShaderMaterial.new()
	var shader := Shader.new()
	shader.code = """
shader_type spatial;
render_mode unshaded, depth_draw_never, blend_add;
void fragment(){
	vec2 p=SCREEN_UV*2.-1.;
	float rim=smoothstep(.72,1.32,length(p));
	ALBEDO=vec3(.22,.61,.87);
	ALPHA=rim*(.055+.04*max(0.,cos(18.*p.y+6.*p.x)));
}"""
	glass.shader = shader
	pane.material_override = glass
	pane.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(pane)
	instruments(65,60,0)

func instruments(speed:float,shield:float,heat:float):
	if get_parent() is Camera3D:
		var k := tan(deg_to_rad(get_parent().fov*.5))/tan(deg_to_rad(34.5))
		scale = Vector3(k,k,1)
	var values := [speed/240.,shield/60.,heat]
	for i in gauges.size():
		var length := .184*clampf(values[i],.001,1)
		gauges[i].position.x = .235*(i-1)-.092+length*.5
		gauges[i].scale = Vector3(length,.012,.001)
