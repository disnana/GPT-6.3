extends Node3D
## The Meridian. Distances are in metres. Ornaments are batched by geometry
## and surface, independently from the much simpler traversal colliders.

const ASHLAR = 0
const BRONZE = 1
const LIGHT = 2
const BOX = 0
const DRUM = 1
const FINIAL = 2
const PEARL = 3
const SAND = Color("dfc8a3")
const CHALK = Color("fff1d0")
const SHALE = Color("706158")
const SLATE = Color("33404a")
const GOLD = Color("e6ae4c")
const JADE = Color("6fffff")
const Z = Vector3.BACK
const Y = Vector3.UP
const X = Vector3.RIGHT
var frame := Transform3D.IDENTITY
var batches := {}
var masonry: ShaderMaterial
var brass: StandardMaterial3D
var light: StandardMaterial3D
var cloth: ShaderMaterial
var body := StaticBody3D.new()
var rng := RandomNumberGenerator.new()

func _ready() -> void:
	rng.seed = 243510
	_materials()
	add_child(body)
	frame.origin.z = -55
	_sanctuary()
	for i in 4:
		frame = Transform3D(Basis(Y, (i+0.5)*PI/2), Vector3.ZERO).translated_local(Vector3(0,0,-23))
		_arcade(i)
	for s in [-1,1]:
		frame = Transform3D(Basis(Y, s*PI/2),Vector3.ZERO).translated_local(Vector3(0,0,-32))
		_terrace(s)
		for i in 3:
			frame = Transform3D(Basis(Y, s*(1.04+i*.75)), Vector3.ZERO).translated_local(Vector3(0,0,-68-i*9))
			_tower(Vector3.ZERO,0.54+0.26*i)
			_tower(Vector3(-10,0,-5),0.4)
	_build()

func _materials() -> void:
	masonry = ShaderMaterial.new()
	masonry.shader = Shader.new()
	masonry.shader.code = """
shader_type spatial;
varying vec3 p;
void vertex() {p = (MODEL_MATRIX * vec4(VERTEX,1.)).xyz;}
float hash(vec3 q) {
	q = fract(q * vec3(.1031,.103,.0973));
	q += dot(q,q.yzx+33.33);
	return fract((q.x+q.y)*q.z);
}
float n(vec3 q) {
	vec3 i=floor(q), f=fract(q);
	f=f*f*(3.-2.*f);
	vec3 a=vec3(1.,0.,0.);
	return mix(mix(mix(hash(i),hash(i+a),f.x),
		mix(hash(i+a.yxy),hash(i+a+a.yxy),f.x),f.y),
		mix(mix(hash(i+a.yyx),hash(i+a+a.yyx),f.x),
		mix(hash(i+a.yyx+a.yxy),hash(i+1.),f.x),f.y),f.z);
}
void fragment() {
	float rain=n(p*vec3(3.,.38,3.));
	float grain=n(p*19.);
	float grit=grain*.21+rain*.33+n(p*.7)*.46;
	float seam=1.-smoothstep(.0,.025,abs(grit-.42));
	float age=smoothstep(.58,.8,grit+max(0.,1.-p.y*.6)*.23);
	ALBEDO = COLOR.rgb * (grit*.63+.64-seam*.13) * mix(vec3(1.),vec3(.32,.40,.23),age);
	ROUGHNESS=.77+.22*grain;
}
"""
	brass = StandardMaterial3D.new()
	brass.vertex_color_use_as_albedo = true
	brass.metallic = .72
	brass.roughness = .28
	light = StandardMaterial3D.new()
	light.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	light.albedo_color = JADE
	light.emission_enabled = true
	light.emission = JADE
	light.emission_energy_multiplier = 3.2
	cloth = ShaderMaterial.new()
	cloth.shader = Shader.new()
	cloth.shader.code = """
shader_type spatial;
render_mode cull_disabled;
void vertex() {
	float phase=TIME*2.8 + MODEL_MATRIX[3].x + UV.y*7.;
	VERTEX.z += UV.y*(.47+.21*sin(phase)+.07*sin(phase*2.7+UV.x*4.));
	VERTEX.y += UV.y*(.13*sin(phase*.61)+.35*abs(UV.x-.5));
}
void fragment() {
	vec2 v=abs(UV-vec2(.5,.48));
	float sigil=abs(v.x+v.y*2.7-.28);
	float trim=step(min(min(sigil,abs(v.x-.44)),abs(v.y-.47)*3.),.022);
	ALBEDO=mix(vec3(.32,.017,.022),vec3(.96,.62,.15),trim);
	ROUGHNESS=.8;
}
"""

func _piece(kind:int, pos:Vector3, size:Vector3, color:Color, rot:=Basis.IDENTITY, surface:=ASHLAR) -> void:
	var key := kind*3+surface
	if not batches.has(key):
		batches[key] = []
	var shade := rng.randf_range(.77,1.) if surface==ASHLAR else 1.
	var tint := color.srgb_to_linear()*shade
	tint.a = 1
	batches[key].append([frame*Transform3D(rot.scaled_local(size),pos),tint])

func _build() -> void:
	var column := CylinderMesh.new()
	column.radial_segments=12
	column.rings=0
	column.height=1
	var cone := column.duplicate() as CylinderMesh
	cone.top_radius=.025
	var gem := SphereMesh.new()
	gem.radial_segments=16
	gem.rings=8
	var geometries := [BoxMesh.new(),column,cone,gem]
	for key:int in batches:
		var pieces:Array = batches[key]
		var mm := MultiMesh.new()
		mm.transform_format=MultiMesh.TRANSFORM_3D
		mm.use_colors=true
		mm.mesh=geometries[floori(key/3.0)]
		mm.instance_count=pieces.size()
		for i in pieces.size():
			mm.set_instance_transform(i,pieces[i][0])
			mm.set_instance_color(i,pieces[i][1])
		var group := MultiMeshInstance3D.new()
		group.multimesh=mm
		group.material_override=[masonry,brass,light][key%3]
		if key%3==LIGHT:
			group.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(group)
	batches.clear()

func _collider(p:Vector3, dims:Vector3, rot:=Basis.IDENTITY) -> void:
	var shape := BoxShape3D.new()
	shape.size=dims
	var node := CollisionShape3D.new()
	node.shape=shape
	node.transform=frame*Transform3D(rot,p)
	body.add_child(node)

func _block(p:Vector3, dims:Vector3, c:=SAND, rot:=Basis.IDENTITY) -> void:
	_piece(BOX,p,dims,c,rot)
	_collider(p,dims,rot)

func _banner(p:Vector3, width:float, length_m:float) -> void:
	var flag := PlaneMesh.new()
	flag.orientation=PlaneMesh.FACE_Z
	flag.size=Vector2(width,length_m)
	flag.subdivide_depth=22
	flag.subdivide_width=6
	flag.material=cloth
	var node := MeshInstance3D.new()
	node.mesh=flag
	node.transform=frame.translated_local(p-Y*length_m*.5)
	add_child(node)
	_piece(DRUM,p,Vector3(.09,width*1.35,.09),GOLD,Basis(Z,PI/2),BRONZE)

# Radiating voussoirs, brass archivolt and a suspended diamond keystone.
func _arch(p:Vector3, r:float, depth:float, count:int, first:=0, end:=-1) -> void:
	var arc := PI/count
	for i in range(first,count if end<0 else end):
		var b := Basis(Z,(i+.5)*arc-PI/2)
		var u := b.y*r
		var key := i*2+1==count
		_piece(BOX,p+u,Vector3(r*arc*1.023,r*(.35 if key else .19),depth*(1.18 if key else 1.)),CHALK if key else SAND,b)
		_piece(BOX,p+u*.899,Vector3(r*arc*.92,r*.044,depth*1.06),SHALE,b)
		_piece(BOX,p+u*1.104,Vector3(r*arc*1.11,r*.047,depth*1.13),CHALK,b)
		_piece(BOX,p+u*1.065,Vector3(r*arc*1.08,r*.022,depth*1.14),GOLD,b,BRONZE)
		if i%2:
			_piece(BOX,p+u,Vector3(r*.064,r*.064,depth*1.23),GOLD,b*Basis(Z,PI/4),BRONZE)

func _pier(p:Vector3, h:float, w:float, solid:bool) -> void:
	var d := Vector3(w,1,w)
	_piece(BOX,p-Y*.9,d*Vector3(1.52,3.4,1.52),SHALE)
	var n := ceili(h/1.4)
	for j in n:
		_piece(DRUM,p+Y*((j+.5)*h/n),d*Vector3(1,h/n-.017,1),SAND)
	for j in 8:
		var b := Basis(Y,j*PI/4)
		_piece(DRUM,p+Y*h*.5+b.x*w*.49,Vector3(.145*w,h*.94,.145*w),CHALK,b)
	for side in [0.,1.]:
		var a := p+Y*lerpf(.76,h,side)
		var inward: float = 1.-2.*side
		_piece(BOX,a,d*Vector3(1.58,.31,1.58),CHALK)
		_piece(DRUM,a+Y*inward*.28,d*Vector3(1.39,.34,1.39),SHALE)
		_piece(DRUM,a+Y*inward*.48,d*Vector3(1.25,.09,1.25),GOLD,Basis.IDENTITY,BRONZE)
		_piece(DRUM,a+Y*inward*.59,d*Vector3(1.2,.12,1.2),CHALK)
	if solid:
		_collider(p-Y*.9,Vector3(1.52*w,3.4,1.52*w))
		_collider(p+Y*(h-2.44)*.5,Vector3(1.09*w,h+2.8,1.09*w))

func _arcade(idx:int) -> void:
	for i in 3:
		var h := 3.6 if i==2 and idx%2 else 5.7
		_pier(Vector3((i-1)*8,0,0),h,1.15,true)
		if i==1:
			_banner(Vector3(0,5.56,.88),1.1,3.65)
			_collider(Vector3(0,7.35,0),Vector3(.76,3,.76))
			_piece(FINIAL,Vector3(0,7.62,0),Vector3(1.53,3.7,1.53),SLATE)
			_piece(PEARL,Vector3(0,9.65,0),Vector3(.27,.6,.27),JADE,Basis.IDENTITY,LIGHT)
	for s in [-1,1]:
		var p := Vector3(s*4,5.7,0)
		if s==1 and idx%2:
			_arch(p,4,1.24,17,13)
			var broken := Basis(Z,PI*.379)
			_collider(p+broken.y*4.,Vector3(2.94,.94,1.24),broken)
		else:
			_arch(p,4,1.24,17)
			for j in 5:
				var b := Basis(Z,(j-2)*PI/5)
				_collider(p+b.y*4.,Vector3(2.55,.82,1.24),b)
	if idx%2:
		var b := Basis(Y,.36)*Basis(Z,.27)
		_block(Vector3(8,-1.1,-2.5),Vector3(1.51,3.32,1.45),SAND,b)

func _terrace(s:int) -> void:
	_block(Vector3(0,.25,0),Vector3(10,5.9,7),SHALE)
	for i in 5:
		_piece(BOX,Vector3((i-2)*2,2.92,0),Vector3(1.99,.56,7.26),CHALK)
	for i in [-1,1]:
		# 12 metre run up either side, with the toe below meadow level.
		var b := Basis(Z,-i*atan(5.4/12.))
		var mid := Vector3(i*11.,.5,0)
		_block(mid-b.y*.65,Vector3(sqrt(144.+5.4*5.4),1.3,6.8),SAND,b)
		for j in [-1,1]:
			_piece(BOX,mid+Z*(3.*j),Vector3(13.16,.04,.12),GOLD,b,BRONZE)
		var p := Vector3(i*3.84,3.2,-2.65)
		_pier(p,5.,1.,true)
		_banner(p+Vector3(0,4.9,.84),1.06,3.4)
	if s>0:
		_arch(Vector3(0,8.2,-2.65),3.84,1.2,17)
		for j in 5:
			var b := Basis(Z,(j-2)*PI/5)
			_collider(Vector3(0,8.2,-2.65)+b.y*3.84,Vector3(2.45,.82,1.2),b)

# A campanile silhouetted against the cirque.
func _tower(p:Vector3, k:float) -> void:
	var save := frame
	frame = frame.translated_local(p)*Transform3D(Basis.IDENTITY.scaled(Vector3.ONE*k),Vector3.ZERO)
	_piece(BOX, Vector3(0,-5,0),Vector3(7,21,7),SHALE)
	_piece(BOX, Vector3(0,-6,0),Vector3(9.6,16,9.6),SHALE)
	_piece(BOX, Y*2,Vector3(9.7,.55,9.7),SAND)
	for j in 4:
		var corner := Basis(Y,j*PI/2)*Vector3(3.2,0,3.2)
		_piece(FINIAL,corner+Y*4.6,Vector3(2.6,6.5,2.6),SHALE)
	_piece(BOX, Vector3(0,11,0),Vector3(5.7,18,5.7),SAND)
	for h in [4.,4.6,15.,19.6,25.]:
		_piece(BOX,Y*h,Vector3(6.55,.46,6.55),CHALK)
		_piece(BOX,Y*(h-.37),Vector3(6.16,.34,6.16),SLATE)
		_piece(BOX,Y*(h-.13),Vector3(6.59,.07,6.59),GOLD,Basis.IDENTITY,BRONZE)
	var base := frame
	for side in 4:
		frame = base*Transform3D(Basis(Y,side*PI/2),Vector3.ZERO)
		var corner := Vector3(2.7,0,2.7)
		_piece(BOX,corner+Y*10,Vector3(1,31,1),SAND)
		_piece(FINIAL,corner+Y*27,Vector3(1.7,5.2,1.7),SLATE)
		_piece(PEARL,corner+Y*29.45,Vector3(.32,.6,.32),GOLD,Basis.IDENTITY,BRONZE)
		for i in [-1,0,1]:
			_piece(BOX,Vector3(1.24*i,10.4,2.87),Vector3(.6,6,.11),SLATE)
			_piece(FINIAL,Vector3(1.24*i,14.,2.87),Vector3(.61,1.5,.61),SLATE)
			_piece(BOX,Vector3(1.24*i,10.4,2.95),Vector3(.09,6,.11),GOLD,Basis.IDENTITY,BRONZE)
		_piece(BOX,Vector3(0,22,2.7),Vector3(.32,5,.38),CHALK)
		_piece(BOX,Vector3(0,24,2.7),Vector3(1.53,1.53,.4),CHALK,Basis(Z,PI/4))
	frame = base
	_piece(FINIAL,Y*30,Vector3(7.9,10,7.9),SLATE)
	_piece(FINIAL,Y*35.7,Vector3(1.44,6.1,1.44),GOLD,Basis.IDENTITY,BRONZE)
	_piece(PEARL,Y*36.8,Vector3(.6,.6,.6),JADE,Basis.IDENTITY,LIGHT)
	frame = save

func _ring(p:Vector3, r:float, thickness:float, b:Basis, surface:int) -> void:
	var ring := TorusMesh.new()
	ring.inner_radius = r-thickness
	ring.outer_radius = r+thickness
	ring.rings = 80
	ring.ring_segments = 6
	var mat := brass.duplicate() as StandardMaterial3D
	mat.albedo_color=GOLD
	ring.material=light if surface==LIGHT else mat
	var n := MeshInstance3D.new()
	n.mesh=ring
	n.transform=frame*Transform3D(b*Basis(X,PI/2),p)
	add_child(n)

func _sanctuary() -> void:
	_piece(BOX,Y*-2.2,Vector3(45,6,10),SHALE)
	for s in [-1,1]:
		_tower(Vector3(s*18.,0,-.5),1.12)
		_tower(Vector3(s*26.,0,-6),.68)
		_pier(Vector3(s*12,0,0),14,2.9,false)
		_banner(Vector3(s*12,13,2.5),2.7,10.6)
		_piece(BOX,Vector3(s*12,17,-2),Vector3(2.8,10,2.7),SAND)
		_piece(FINIAL,Vector3(s*12,25.8,-2),Vector3(4.5,8,4.5),SLATE)
		_piece(FINIAL,Vector3(s*12,30.35,-2),Vector3(.88,3,.88),GOLD,Basis.IDENTITY,BRONZE)
	var p := Y*14.
	_arch(p,12.,3.8,39)
	_pier(Vector3(0,27.,0),3.8,1.8,false)
	_piece(FINIAL,Y*34.,Vector3(3.1,7.2,3.1),GOLD,Basis.IDENTITY,BRONZE)
	# A giant bell turned from nested, flared sections.
	for i in 10:
		var t := i/9.
		var d := 3.+2.35*pow(t,4.)
		_piece(DRUM,p+Y*(2.55-.55*i),Vector3(d,.68,d),GOLD if i%3==0 else SLATE,Basis.IDENTITY,BRONZE if i%3==0 else ASHLAR)
	_piece(PEARL,p+Y*2.81,Vector3(3.22,2.9,3.22),GOLD,Basis.IDENTITY,BRONZE)
	_piece(PEARL,p-Y*3.,Vector3.ONE*1.35,JADE,Basis.IDENTITY,LIGHT)
	_piece(DRUM,p+Y*7.,Vector3(.34,8,.34),GOLD,Basis.IDENTITY,BRONZE)
	_ring(p,9.45,.15,Basis.IDENTITY,BRONZE)
	_ring(p,8.92,.047,Basis.IDENTITY,LIGHT)
	_ring(p,7.5,.11,Basis(Z,.3)*Basis(Y,.92),BRONZE)
	_ring(p,7.5,.11,Basis(Z,-.3)*Basis(Y,-.92),BRONZE)
	for i in 60:
		var b := Basis(Z,TAU*i/60)
		var major := i%5==0
		_piece(BOX,p+b.y*9.83,Vector3(.23 if major else .087,1.5 if major else .57,.18),GOLD,b,BRONZE)
		if major:
			_piece(BOX,p+b.y*8.6,Vector3.ONE*.57,GOLD,b*Basis(Z,PI/4),BRONZE)
			_piece(PEARL,p+b.y*8.6+Z*.31,Vector3.ONE*.22,JADE,b,LIGHT)
