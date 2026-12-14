extends Node3D

# The lake occupies a glacial cirque. All distances are in metres.
const SUN := Vector3(-0.61, 0.39, -0.69)
const SEA := -1.8
const SIDE := 121
var software := false
var rng := RandomNumberGenerator.new()
var grain := ImageTexture.new()
var rock_noise := FastNoiseLite.new()


static func height(x: float, z: float) -> float:
	var r := sqrt(x*x + z*z)
	var hummock := 0.81*sin(x*0.18 + z*0.16) + 0.52*cos(z*0.31 - x*0.07) + 0.37*sin(x*0.36)
	var rim := r + 2.4*sin(x*0.3)*sin(z*0.27)
	return smoothstep(14.0, 27.0, r)*hummock - 6.0*smoothstep(47.0, 59.0, rim)


func _ready() -> void:
	software = "llvmpipe" in RenderingServer.get_video_adapter_name().to_lower()
	rng.seed = 73029
	rock_noise.noise_type = FastNoiseLite.TYPE_SIMPLEX
	rock_noise.frequency = 0.042
	rock_noise.fractal_octaves = 5
	rock_noise.fractal_gain = 0.56
	grain = ImageTexture.create_from_image(rock_noise.get_seamless_image(512, 512, false, false, 0.2))
	_lighting()
	_land()
	_cirque()
	_grove()
	_meadow()


func _material(code: String) -> ShaderMaterial:
	var mat := ShaderMaterial.new()
	mat.shader = Shader.new()
	mat.shader.code = code
	mat.set_shader_parameter("grain", grain)
	return mat


var daylight:DirectionalLight3D
var sky_env:Environment

func season(index:int):
	var dusk:float = [0.0,0.24,0.49,0.72,1.0][index%5]
	sky_env.sky.sky_material.set_shader_parameter("dusk",dusk)
	sky_env.ambient_light_color = Color("b5d3f6").lerp(Color("7e9cf4"),dusk)
	sky_env.ambient_light_energy = lerpf(0.42,0.31,dusk)
	sky_env.fog_light_color = Color("c2d6e6").lerp(Color("7864ae"),dusk)
	sky_env.fog_light_energy = lerpf(0.83,0.34,dusk)
	sky_env.fog_density = lerpf(0.003,0.008,dusk)
	daylight.light_color = Color("ffdda8").lerp(Color("ff8760"),dusk)
	daylight.light_energy = lerpf(1.78,0.65,dusk)
	daylight.look_at(-Vector3(SUN.x,SUN.y-0.3*dusk,SUN.z))

func _lighting() -> void:
	var we := WorldEnvironment.new()
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = Sky.new()
	env.sky.radiance_size = Sky.RADIANCE_SIZE_128
	env.sky.sky_material = _material("""
shader_type sky;
uniform sampler2D grain : repeat_enable, filter_linear_mipmap;
uniform float dusk = 0.;
void sky() {
	vec3 d = EYEDIR;
	float h = max(0.,d.y);
	vec3 sun = normalize(vec3(-0.61,0.39-.3*dusk,-0.69));
	float s = max(0., dot(sun,d));
	vec3 gold = vec3(1.,.64,.31);
	vec3 sky = mix(vec3(.91,.83,.64), vec3(.032,.235,.56), 1.-exp(-h*4.));
	sky = mix(sky,vec3(.014,.074,.22),smoothstep(.37,1.,h));
	vec2 uv = d.xz/(h+.075)*vec2(.14,.24);
	float density = texture(grain,uv*.27).r * .77 + texture(grain,uv*1.67).r * .23;
	float haze = smoothstep(.45,.68,density) * smoothstep(0.,.2,h);
	vec3 clouds = mix(vec3(1.62,1.32,.93),vec3(.45,.55,.72),smoothstep(.52,.74,density));
	sky = mix(sky,clouds,haze*.92);
	sky += gold*(pow(s,5.)*.3 + pow(s,60.)*.51 + pow(s,650.)*1.1 + smoothstep(.99961,.99967,s)*11.);
	vec3 night = mix(vec3(.54,.095,.06),vec3(.008,.011,.067),1.-exp(-h*9.));
	night += vec3(.13,.036,.12)*haze;
	vec2 cell = d.xz/(h+.4)*320.;
	float star = fract(sin(dot(floor(cell),vec2(34.43,78.12)))*47321.);
	night += step(.996,star)*(1.-smoothstep(.02,.32,length(fract(cell)-.5)))*smoothstep(.08,.32,h)*1.7;
	night += vec3(1.,.34,.07)*(pow(s,60.)*.9+smoothstep(.9989,.999,s)*12.);
	COLOR = mix(sky,night,dusk);
}
""")
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color("#b5d3f6")
	env.ambient_light_energy = 0.42
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 0.68
	env.fog_enabled = true
	env.fog_light_color = Color("#c2d6e6")
	env.fog_light_energy = 0.83
	env.fog_sun_scatter = 0.14
	env.fog_density = 0.003
	env.fog_sky_affect = 0.06
	env.glow_enabled = true
	env.glow_intensity = 0.63
	env.glow_strength = 1.0
	env.glow_hdr_threshold = 1.1
	we.environment = env
	add_child(we)
	var sun := DirectionalLight3D.new()
	sun.light_color = Color("#ffdda8")
	sun.light_energy = 1.78
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 90.0
	sun.directional_shadow_blend_splits = true
	sun.shadow_bias = 0.045
	sun.shadow_normal_bias = 1.4
	add_child(sun)
	sun.look_at(-SUN)
	daylight = sun
	sky_env = env


func _surface(pos: PackedVector3Array, cols: PackedColorArray, w: int, mat: Material, flip := false) -> MeshInstance3D:
	var idx := PackedInt32Array()
	var normals := PackedVector3Array()
	normals.resize(pos.size())
	for i in pos.size():
		if i % w == w-1 or i+w >= pos.size():
			continue
		var j := i+w if flip else i+1
		var k := i+1 if flip else i+w
		var end := i+w+1
		idx.append_array(PackedInt32Array([i,j,k, j,end,k]))
		var a := (pos[k]-pos[i]).cross(pos[j]-pos[i])
		var b := (pos[k]-pos[j]).cross(pos[end]-pos[j])
		normals[i] += a
		normals[j] += a+b
		normals[k] += a+b
		normals[end] += b
	for i in normals.size():
		normals[i] = normals[i].normalized()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = pos
	arrays[Mesh.ARRAY_INDEX] = idx
	arrays[Mesh.ARRAY_NORMAL] = normals
	if not cols.is_empty():
		arrays[Mesh.ARRAY_COLOR] = cols
	var obj := MeshInstance3D.new()
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
	obj.mesh = mesh
	obj.material_override = mat
	add_child(obj)
	return obj


func _land() -> void:
	var data := PackedFloat32Array()
	var pos := PackedVector3Array()
	for z in range(-60,61):
		for x in range(-60,61):
			var y := height(x,z)
			data.append(y)
			pos.append(Vector3(x,y,z))
	var ground := HeightMapShape3D.new()
	ground.map_width = SIDE
	ground.map_depth = SIDE
	ground.map_data = data
	var shape := CollisionShape3D.new()
	shape.shape = ground
	var body := StaticBody3D.new()
	body.add_child(shape)
	add_child(body)
	_surface(pos,[],SIDE,_material("""
shader_type spatial;
uniform sampler2D grain : repeat_enable,filter_linear_mipmap_anisotropic;
varying vec3 p;
void vertex(){ p=VERTEX; }
void fragment(){
	vec2 q = p.xz;
	float a = texture(grain,q*.009).r;
	float b = texture(grain,q*.082).r;
	float c = texture(grain,q*.56).r;
	float d = texture(grain,q*.0017).r;
	float dist = length(q);
	float path = abs(dist - 10. + (a-.5)*2.);
	float moss = smoothstep(.26,.58,d*.66+a*.29+c*.05)*smoothstep(0.,1.5,path);
	vec3 soil = mix(vec3(.13,.083,.048),vec3(.54,.39,.21),smoothstep(.26,.66,a*.5+b*.4+c*.1));
	vec3 turf = mix(vec3(.088,.12,.027),vec3(.43,.25,.042),smoothstep(.3,.73,a));
	vec3 albedo = mix(soil,turf,moss);
	float pebble = smoothstep(.60,.66,b*.69+c*.31);
	albedo = mix(albedo,vec3(.205,.19,.174),pebble);
	albedo *= (.38+.47*b+.43*c);
	// The floor echoes a rose window. A radial cut divides each hour into five.
	float rose = 0.;
	float stoneDisk = 0.;
	if (dist < 9.12) {
		float angle = atan(q.y,q.x + .000001);
		float radius = dist + (b-.5)*.026;
		float sector = mod(angle + .261799, .523599)-.261799;
		vec2 u = vec2(cos(sector),sin(sector))*radius;
		float lobe = length(u - vec2(4.8,0.));
		float star = length(u - vec2(3.2,0.));
		float ray = abs(u.y);
		float ring = min(abs(radius-8.72)-.092,abs(radius-7.81)-.052);
		ring = min(ring,min(abs(radius-2.3)-.068,abs(radius-2.05)-.029));
		ring = min(ring,abs(radius-7.53)-.021);
		float teeth = abs(mod(angle+.05236,.10472)-.05236)*radius;
		ring = min(ring,max(teeth-.046,abs(radius-8.265)-.215));
		float needle = abs(u.x-6.8)*.29+ray;
		ring = min(ring,needle-.27);
		float petal = min(abs(lobe-2.48)-.046,abs(lobe-2.26)-.025);
		petal = min(petal,abs(star-3.1)-.045);
		petal = min(petal,max(ray-.033,abs(radius-4.)-1.72));
		ring = min(ring,petal);
		rose = 1.-smoothstep(-.02,.022,ring);
		stoneDisk=1.-smoothstep(8.96,9.02,radius);
		float cracks = min(abs(mod(radius+.13,1.5)-.18),abs(mod(angle+.13,.261799)-.13)*radius);
		float mortar = smoothstep(.012,.037,cracks);
		vec3 slate = vec3(.045,.086,.113)*(.22+.82*a+b*.48+c*.26);
		if (radius>7.86 || (lobe<2.4 && star>3.06)) slate = vec3(.34,.294,.22)*(.52+b*.72+c*.28);
		albedo = mix(albedo,slate*(.23+.77*mortar),stoneDisk);
		albedo = mix(albedo,vec3(.94,.52,.13)*(.68+b*.67),rose);
		pebble = mix(pebble,mortar+.8*rose,stoneDisk);
	}
	METALLIC = rose*.52;
	EMISSION = vec3(.65,.33,.06)*rose*.42;
	float bump = (b*.65+c*.36+pebble*.28)*.012;
	vec3 n = normalize(cross(dFdx(VERTEX),dFdy(VERTEX)));
	vec3 u = cross(dFdy(VERTEX),n);
	vec3 v = cross(n,dFdx(VERTEX));
	float det = dot(dFdx(VERTEX),u);
	NORMAL = normalize(NORMAL - sign(det)*(u*dFdx(bump)+v*dFdy(bump))/max(.00001,abs(det)));
	ALBEDO = albedo;
	ROUGHNESS = .88-.19*stoneDisk-.32*rose;
}
"""))
	var lake := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(800,800)
	lake.mesh = plane
	lake.position.y = SEA
	lake.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	lake.material_override = _material("""
shader_type spatial;
render_mode unshaded;
uniform sampler2D grain : repeat_enable,filter_linear_mipmap;
varying vec3 p;
void vertex() {p=VERTEX;}
void fragment() {
	vec3 eye=normalize(CAMERA_POSITION_WORLD-p);
	vec2 q=p.xz*vec2(.026,.16);
	float a=texture(grain,q+vec2(TIME*.016,0.)).r;
	float b=texture(grain,q.yx*.59-vec2(TIME*.019,0.)).r;
	vec3 n=normalize(vec3((a-.5)*.43,1.,(b-.5)*.49));
	vec3 r=reflect(-eye,n);
	float sun=max(dot(r,normalize(vec3(-.61,.39,-.69))),0.);
	vec3 lake=mix(vec3(.026,.42,.36),vec3(.018,.16,.24),smoothstep(50.,94.,length(p.xz)+a*10.));
	ALBEDO=mix(lake,vec3(.47,.68,.83),pow(1.-max(0.,dot(eye,n)),5.)*.68)+vec3(1.,.8,.5)*pow(sun,350.)*5.;
}
""")
	add_child(lake)


func _cirque() -> void:
	var pos := PackedVector3Array()
	var cols := PackedColorArray()
	var steps := 720 if software else 960
	for j in range(128):
		var r := 82.0 + j*1.47
		for i in steps+1:
			var a := TAU*i/steps
			var p := Vector3(cos(a),0,sin(a))*r
			var ridge := rock_noise.get_noise_2d(p.x*.098,p.z*.098)
			var cut := absf(rock_noise.get_noise_2d(p.x*.42,p.z*.42))
			var small := rock_noise.get_noise_2d(p.x*1.25,p.z*1.25)
			var front := smoothstep(90,134,r+ridge*22)*(1.-smoothstep(136,162,r))
			var back := smoothstep(146,215,r)*(1.-smoothstep(219,267,r))
			p.y = -15. + (front*(33.+ridge*42.) + back*(88.+ridge*77.))*(1.-cut*.36) + small*4.4 + sin(a*7.)*back*11.
			pos.append(p)
			cols.append(Color(.5+ridge*.4,.5+small*.4,cut))
	var mountain := _surface(pos,cols,steps+1,_material("""
shader_type spatial;
uniform sampler2D grain : repeat_enable,filter_linear_mipmap;
varying vec3 p;
varying float slope;
void vertex(){p=VERTEX;slope=NORMAL.y;}
void fragment(){
	vec2 uv = vec2(p.x*.7+p.z*.48,p.y+.45*p.z);
	float a=texture(grain,uv*vec2(.029,.008)).r;
	float b=texture(grain,uv*vec2(.006,.073)).r;
	float strata = texture(grain,uv*.11+vec2(b*.12,a*.18)).r;
	float snow = smoothstep(42.,50.,p.y+slope*27.+a*21.+b*6.-27.+strata*12.)*smoothstep(-.03,.45,slope+.3*strata);
	vec3 stone=mix(vec3(.048,.066,.089),vec3(.31,.28,.27),smoothstep(.18,.81,a*.63+b*.28+COLOR.r*.09));
	stone*=(1.-COLOR.b*.6)*(.4+strata*1.25);
	stone=mix(stone,vec3(.036,.084,.061),smoothstep(.48,.95,slope)*(1.-smoothstep(12.,36.,p.y)));
	ALBEDO=mix(stone,vec3(.82,.88,.99),snow);
	ROUGHNESS=.92;
}
"""),true)
	mountain.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF


func _batch(mesh: Mesh, transforms: Array[Transform3D], mat: Material, shadows: bool) -> MultiMeshInstance3D:
	var m := MultiMesh.new()
	m.transform_format = MultiMesh.TRANSFORM_3D
	m.mesh = mesh
	m.instance_count = transforms.size()
	for i in transforms.size():
		m.set_instance_transform(i,transforms[i])
	var obj := MultiMeshInstance3D.new()
	obj.multimesh = m
	obj.material_override = mat
	if not shadows:
		obj.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(obj)
	return obj


func _tri(s: SurfaceTool, a: Vector3, b: Vector3, c: Vector3, color: Color) -> void:
	var n := (c-a).cross(b-a).normalized()
	if n.y < 0.0: n = -n
	s.set_color(color)
	s.set_normal(n)
	s.add_vertex(a)
	s.add_vertex(b)
	s.add_vertex(c)


func _fir() -> Mesh:
	var s := SurfaceTool.new()
	s.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 8:
		var a := Vector3(0.017,0,0).rotated(Vector3.UP,i*PI/4.)
		var b := a.rotated(Vector3.UP,PI/4.)
		_tri(s,a,b,Vector3.UP,Color(.126,.06,.031))
	var count := 42 if software else 95
	for i in count:
		var axis := Vector3.RIGHT.rotated(Vector3.UP,i*2.399)
		var across := axis.cross(Vector3.UP)
		var y := i/(count*1.11) + .097
		var branch := (1.14-y)*rng.randf_range(.14,.25)
		var p := Vector3.UP*y
		var tint := Color(.029,.085,.05).lerp(Color(.088,.21,.096),rng.randf()*.46+y*.47)
		for j in 4:
			var root := p+(axis-Vector3.UP*.47)*branch*j*.22
			var tip := root + (axis-Vector3.UP*.24)*branch*.58
			var wing := across*branch*(.38-.055*j)
			_tri(s,root,tip+wing,tip-wing,tint)
			_tri(s,root,tip+Vector3.UP*branch*.18,tip-wing,tint)
	return s.commit()


func _boulder() -> Mesh:
	var s := SurfaceTool.new()
	s.begin(Mesh.PRIMITIVE_TRIANGLES)
	var prev := PackedVector3Array()
	for layer in 4:
		var row := PackedVector3Array()
		for i in 8:
			var a := TAU*i/8.
			var p := Vector3(cos(a),0,sin(a))*rng.randf_range(.75,1.15)*(1.-pow(layer/3.,4.))
			p.y = layer*.39-.23+rng.randf_range(-.14,.1)
			if layer == 3: p = Vector3(0,.94,0)
			row.append(p)
		if layer > 0:
			for i in 8:
				var color := Color(.25,.206,.185).lerp(Color(.103,.084,.084),rng.randf())
				_tri(s,prev[i],row[i],row[i-1],color)
				_tri(s,prev[i],prev[i-1],row[i-1],color)
		prev = row
	return s.commit()


func _grove() -> void:
	var trees: Array[Transform3D] = []
	var rocks: Array[Transform3D] = []
	for i in 190:
		var a := rng.randf()*TAU
		var c := cos(a*9.)+sin(a*5.)
		var dist := rng.randf_range(47.3,52.)
		var p := Vector3(cos(a),0,sin(a))*dist
		p.y = height(p.x,p.z) - .44
		var size := rng.randf_range(1.8,4.5)
		var rot := Basis(Vector3.UP,a*8.)
		rocks.append(Transform3D(rot.scaled_local(Vector3(size,size*.65,size*.45)),p))
		if c > .15:
			var scale_y := rng.randf_range(4.,12.)
			trees.append(Transform3D(rot.scaled_local(Vector3(scale_y*.72,scale_y,scale_y*.72)),p))
	for i in (280 if software else 1600):
		var p := Vector3(rng.randf_range(-45,45),0,rng.randf_range(-45,45))
		if p.length()>46 or p.length()<10: continue
		p.y = height(p.x,p.z)-.018
		var size := rng.randf_range(.046,.26)
		rocks.append(Transform3D(Basis(Vector3.UP,i*2.).scaled_local(Vector3(size,size*.42,size*.63)),p))
	var mat := _material("""
shader_type spatial;
render_mode cull_disabled;
uniform sampler2D grain : repeat_enable,filter_linear_mipmap;
varying vec3 p;
void vertex(){p=(MODEL_MATRIX*vec4(VERTEX,1.)).xyz;}
void fragment(){
	float a=texture(grain,p.xz*.1+p.y*.14).r;
	ALBEDO=COLOR.rgb*(.48+a);
	ROUGHNESS=.91;
}
""")
	_batch(_fir(),trees,mat,true)
	_batch(_boulder(),rocks,mat,true)


func _tuft(flower: bool) -> Mesh:
	var s := SurfaceTool.new()
	s.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in (5 if flower else (8 if software else 13)):
		var axis := Vector3.RIGHT.rotated(Vector3.UP,i*2.399)
		var across := axis.cross(Vector3.UP)
		var root := axis*rng.randf_range(.02,.31)
		root.y = -.035
		var tip := root + Vector3.UP*rng.randf_range(.16,.39)+axis*.084
		var width := .006 if flower else rng.randf_range(.015,.042)
		var color := Color(.18,.23,.047) if flower else Color(.42,.25,.04).lerp(Color(.97,.69,.21),rng.randf())
		_tri(s,root+across*width,root-across*width,tip,color)
		if flower:
			var petal := Color(1.,.81,.54) if i%3==0 else Color(1.,.16,.04)
			for j in 5:
				var edge := Vector3(.034,.016,0).rotated(Vector3.UP,j*TAU/5.)
				_tri(s,tip,tip+edge,tip+edge.rotated(Vector3.UP,1.15),petal)
	return s.commit()


func _meadow() -> void:
	var grass: Array[Transform3D] = []
	var flowers: Array[Transform3D] = []
	for i in (10500 if software else 38000):
		var p := Vector3(rng.randf_range(-48,48),0,rng.randf_range(-48,48))
		var d := p.length()
		if d > 48. or d < 9. or absf(d-10.)<1.2: continue
		var clump := rock_noise.get_noise_2d(p.x*2.,p.z*2.)
		if clump < -.14: continue
		p.y = height(p.x,p.z)
		var scale_y := (.82+clump)*rng.randf_range(.6,1.35)*smoothstep(9.,10.,d)
		var xform := Transform3D(Basis(Vector3.UP,i*2.).scaled_local(Vector3(1.,scale_y,1.)),p)
		if i % 13 == 0: flowers.append(xform)
		else: grass.append(xform)
	var mat := _material("""
shader_type spatial;
render_mode cull_disabled, diffuse_lambert_wrap, specular_disabled, world_vertex_coords;
uniform sampler2D grain : repeat_enable,filter_linear;
varying vec3 tint;
void vertex(){
	vec3 base=MODEL_MATRIX[3].xyz;
	float h=max(0.,VERTEX.y-base.y);
	float phase=base.x*.84+base.z*.69-TIME*2.2;
	VERTEX.x+=h*h*(.35*sin(phase)+.19*sin(phase*2.3)+.25);
	float patch=textureLod(grain,base.xz*.004,0.).r;
	tint=mix(COLOR.rgb,vec3(.11,.16,.026),smoothstep(.35,.63,patch)*.82)*smoothstep(-.06,.26,h);
	NORMAL=vec3(0.,1.,0.);
}
void fragment(){
	ALBEDO=tint;
	EMISSION=tint*.32;
	ROUGHNESS=1.;
}
""")
	_batch(_tuft(false),grass,mat,false)
	_batch(_tuft(true),flowers,mat,false)
