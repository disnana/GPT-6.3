extends Node3D

# Canopy coordinates are specified at the vertical FOV of 69 degrees.
const FRAME = Color("101721")
const TRIM = Color("394759")
const EDGE = Color("718097")
const CYAN = Color("39ebde")
const GOLD = Color("ffae34")
const CENTERS := [-.465,-.234,.234,.465]
const TITLES := ["DRIVE","BARRIER","HEAT","WARP"]
const POWER := [1,3,2,-1]
const ICE := Color("91c9ff")
const ALERT := Color("ff573d")
const TINT := [CYAN,ICE,GOLD,CYAN]
var displays:Array[Label3D] = []
var glass := ShaderMaterial.new()
var groups := {}
var gauges := []
var materials := {}

func mat(c:Color,glow:=false)->StandardMaterial3D:
	if materials.has(c): return materials[c]
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.metallic = 0.27
	m.roughness = 0.72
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

func panel(index:int):
	var x:float = CENTERS[index]
	var c:Color = TINT[index]
	var p := Vector3(x,-.49,.84*-1)
	piece(p+Vector3.LEFT*.108,p+Vector3.RIGHT*.108,.096,.06,TRIM)
	p.z += .032
	piece(p+Vector3.LEFT*.101,p+Vector3.RIGHT*.101,.084,.006,FRAME)
	p.z += .005
	var label := Label3D.new()
	label.position = p+Vector3(0,.022,.003)
	label.pixel_size = .00072
	label.font_size = 27
	label.outline_size = 2
	label.modulate = c
	label.text = TITLES[index]
	label.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(label)
	displays.append(label)
	for i in 17:
		var a := p+Vector3(.011*(i-8),.001,0)
		piece(a,a+Vector3.UP*(.003 if i%4 else .007),.0015,.001,c,true)
		piece(a+Vector3.DOWN*.025,a+Vector3.DOWN*.038,.008,.001,TRIM)
	var value := MeshInstance3D.new()
	value.mesh = BoxMesh.new()
	value.material_override = mat(c,true)
	value.position = p+Vector3(-.092,-.013,.003)
	value.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(value)
	gauges.append(value)

func _ready():
	for s in [-1.,1.]:
		var path := [Vector3(.18*s,.68,-.91),Vector3(.65*s,.54,-.86),
			Vector3(.97*s,.25,-.83),Vector3(.93*s,-.17,-.81),
			Vector3(.74*s,-.41,-.77),Vector3(.63*s,-.57,-.82)]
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
	for i in CENTERS.size(): panel(i)
	# Insulated center spine between the two instrument banks.
	for s in [-1.,1.]:
		beam(Vector3(.116*s,-.452,-.82),Vector3(.116*s,-.56,-.81),.016)
		for i in 5:
			var a := Vector3((.18+i*.028)*s,-.442,-.787)
			piece(a,a+Vector3(.015*s,.004,0),.004,.003,EDGE)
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
	var shader := Shader.new()
	shader.code = """
shader_type spatial;
render_mode unshaded, depth_draw_never, blend_add;
uniform float stress;
uniform float jump;
void fragment(){
	vec2 p=SCREEN_UV*2.-1.;
	float rim=smoothstep(.72,1.32,length(p));
	float glint=.5+.5*cos(18.*p.y+6.*p.x);
	vec3 pane=mix(vec3(.22,.61,.87),vec3(1.,.16,.045),stress);
	ALBEDO=pane+vec3(.15,.68,1.)*jump;
	ALPHA=rim*(.043+.04*glint+.15*stress+.3*jump);
}"""
	glass.shader = shader
	pane.material_override = glass
	pane.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(pane)

func instruments(pilot,pulse:float):
	var g = pilot.g
	var k := tan(deg_to_rad(pilot.cam.fov*.5))/tan(deg_to_rad(34.5))
	scale = Vector3(k,k,1)
	# Head movement affects the canopy, never the aim ray.
	position = Vector3(-pilot.bank*.012,pilot.turn.y*.008,0.)*k*g.motion
	var shield:float = g.shield/g.career.max_shield()
	var stress := maxf(1.-smoothstep(0.,.22,shield),smoothstep(.78,1.,g.heat))
	glass.set_shader_parameter("stress",stress)
	glass.set_shader_parameter("jump",maxf(pulse,.56*g.drive.speed/g.drive.TOP)*g.motion)
	var drive = g.jump
	var status := "WARP READY"
	var warp := 1.
	var hue := CYAN
	if g.drive.spool>0.:
		status = "HYPER SPOOL"
		warp = 1.-g.drive.spool/.7
		hue = ICE
	elif g.drive.burn>0.:
		status = "HYPER"
		warp = g.drive.burn/1.65
		hue = GOLD
	elif g.drive.speed>0.:
		status = "BRAKING"
		warp = g.drive.speed/g.drive.TOP
		hue = ALERT
	elif drive.windup>0.:
		status = "SPOOL"
		warp = 1.-drive.windup/.68
		hue = ICE
	elif drive.window>0.:
		status = "RETURN"
		warp = drive.window/3.
		hue = GOLD
	elif drive.cooldown>0.:
		status = "RECHARGE"
		warp = 1.-drive.cooldown/10.
		hue = ICE
	var values := [pilot.v.length()/g.career.SPEED[g.career.frame],shield,g.heat,warp]
	for i in gauges.size():
		var length := .184*clampf(values[i],.001,1)
		gauges[i].position.x = CENTERS[i]-.092+length*.5
		gauges[i].scale = Vector3(length,.012,.001)
		var caption:String = status if i==3 else TITLES[i]
		if displays[i].font!=g.hud.ui_font(): displays[i].font = g.hud.ui_font()
		caption = g.lang.local(caption)
		if pilot.priority==POWER[i]: caption = "+ "+caption+" +"
		if displays[i].text!=caption: displays[i].text = caption
		var color:Color = hue if i==3 else TINT[i]
		if (i==1 and shield<.2) or (i==2 and g.heat>.8): color = ALERT
		if displays[i].modulate!=color:
			displays[i].modulate = color
			gauges[i].material_override = mat(color,true)
