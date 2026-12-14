extends Node3D
## Starfall fleet yard. Local origin is at the hull centre, bow faces -Z.
## Shared immutable geometry, one instanced batch per profile and movement.
@export_range(0,3) var kind: int = 0
const X := Vector3.RIGHT
const Y := Vector3.UP
const Z := Vector3.BACK
const WHITE := Color("e6e1d2")
const BLUE := Color("315679")
const TITAN := Color("677586")
const DARK := Color("202637")
const IRON := Color("384055")
const BRASS := Color("c77939")
const RED := Color("9d3045")
const AQUA := Color("5af5ff")
const ICE := Color("99caff")
const AMBER := Color("ffb834")
const CORE := Color("ff472c")
const RUBY := Color("ff1744")
const CUT = 0
const CAN = 1
const WEDGE = 2
const PLUME = 3
static var cache := {}
var parts := {}
var rng := RandomNumberGenerator.new()
var axis := Node3D.new()

func _ready() -> void:
	add_child(axis)
	if not cache.has(kind):
		rng.seed = 56124 + kind
		match kind:
			0: _hauler()
			1: _citadel()
			2: _beacon()
			3: _capsule()
		_compile()
	for k:int in cache[kind]:
		var group := MultiMeshInstance3D.new()
		group.multimesh = cache[kind][k]
		if k%8 == PLUME or kind>=2:
			group.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		if k>=8:
			axis.add_child(group)
		else:
			add_child(group)
	if kind<2:
		set_process(false)

func _process(dt:float) -> void:
	axis.rotate_z(dt*(.23 if kind==2 else .88))

func _part(pos:Vector3, size:Vector3, tint:Color, rot:=Basis.IDENTITY, power:=0., shape:=CUT, spin:=false) -> void:
	var key := shape + (8 if spin else 0)
	if not parts.has(key):
		parts[key]=[]
	parts[key].append([Transform3D(rot.scaled_local(size),pos),tint.srgb_to_linear(),Color(power,rng.randf(),0.,0.)])

# Flat facets with a chamfered cross section, recessed end seams and optional taper.
func _profile(shape:int) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var hull := PackedVector3Array()
	if shape==CAN or shape==PLUME:
		for i in 16:
			hull.append(Vector3(cos(i*TAU/16),sin(i*TAU/16),0)*.5)
	else:
		for i in 4:
			var b := Basis(Z,i*PI/2)
			hull.append(b*Vector3(.5,-.32,0))
			hull.append(b*Vector3(.5,.32,0))
	var scale_a := .22 if shape==WEDGE else 1.
	var scale_b := .035 if shape==PLUME else 1.
	var rows := [[scale_a*.91,-.5],[scale_a,-.455],[scale_b,.455],[scale_b*.91,.5]]
	for i in hull.size():
		var a := hull[i]
		var b := hull[(i+1)%hull.size()]
		var edge_a := [Z*-.5]
		var edge_b := [Z*-.5]
		for r:Array in rows:
			edge_a.append(a*r[0]+Z*r[1])
			edge_b.append(b*r[0]+Z*r[1])
		edge_a.append(Z*.5)
		edge_b.append(Z*.5)
		for j in 5:
			var v:Vector3 = edge_a[j]
			var w:Vector3 = edge_b[j]
			var u:Vector3 = edge_a[j+1]
			var t:Vector3 = edge_b[j+1]
			if j!=0:
				_tri(st,v,u,w)
			if j!=4:
				_tri(st,w,u,t)
	st.index()
	return st.commit()

func _tri(st:SurfaceTool,a:Vector3,b:Vector3,c:Vector3) -> void:
	st.set_normal((c-a).cross(b-a).normalized())
	st.add_vertex(a)
	st.add_vertex(b)
	st.add_vertex(c)

func _compile() -> void:
	cache[kind]={}
	var skin := ShaderMaterial.new()
	skin.shader=Shader.new()
	skin.shader.code="""
shader_type spatial;
varying vec2 driver;
varying vec3 local;
void vertex(){
	driver=INSTANCE_CUSTOM.xy;
	local=VERTEX;
}
void fragment(){
	float rim=1.-max(0.,dot(NORMAL,VIEW));
	float sweep=sin(TIME*4.+driver.y*5.);
	ALBEDO=COLOR.rgb*(.82+.22*driver.y);
	ROUGHNESS=.28+driver.y*.38;
	METALLIC=.42;
	EMISSION=COLOR.rgb*(.064+.17*rim*rim+driver.x*(.89+.11*sweep));
}
"""
	var flame := ShaderMaterial.new()
	flame.shader=Shader.new()
	flame.shader.code="""
shader_type spatial;
render_mode unshaded,blend_add,depth_draw_never,cull_disabled;
varying float h;
void vertex(){
	h=VERTEX.z+.5;
	VERTEX.z+=.09*h*sin(TIME*33.+INSTANCE_CUSTOM.y*17.);
}
void fragment(){
	ALBEDO=COLOR.rgb*2.7;
	ALPHA=pow(max(1.-h,0.),2.);
}
"""
	for key:int in parts:
		var mm := MultiMesh.new()
		mm.transform_format=MultiMesh.TRANSFORM_3D
		mm.use_colors=true
		mm.use_custom_data=true
		var mesh := _profile(key%8)
		mesh.surface_set_material(0,flame if key%8==PLUME else skin)
		mm.mesh=mesh
		mm.instance_count=parts[key].size()
		for i in mm.instance_count:
			var item:Array=parts[key][i]
			mm.set_instance_transform(i,item[0])
			mm.set_instance_color(i,item[1])
			mm.set_instance_custom_data(i,item[2])
		cache[kind][key]=mm
	parts.clear()

func _drive(p:Vector3, d:float, tint:Color) -> void:
	for row in [[-.39,1.18,.8,IRON,0.],[-.17,1.2,.16,TITAN,0.],[0.,1.,.21,DARK,0.],[.11,.91,.11,tint,4.],[.155,.74,.1,BLUE,0.],[.19,.62,.11,tint,7.]]:
		_part(p+Z*row[0]*d,Vector3(row[1],row[1],row[2])*d,row[3],Basis.IDENTITY,row[4],CAN)
	for i in 12:
		var b := Basis(Z,i*TAU/12)
		_part(p+b.y*d*.54, Vector3(.13,.105,.41)*d,TITAN,b)
	_part(p+Z*1.44*d,Vector3(.69,.69,2.65)*d,tint,Basis.IDENTITY,0,PLUME)

func _portholes(p:Vector3, n:int, spacing:float, b:Basis, tint:Color) -> void:
	for i in n:
		if rng.randf()>.22:
			_part(p+b.x*(i-(n-1)*.5)*spacing,Vector3(.63,.31,.21)*spacing,tint,b,rng.randf_range(1.,3.6))

func _hauler() -> void:
	_part(Vector3.ZERO,Vector3(16,14,85),DARK)
	_part(Z*-39,Vector3(23,18,16),WHITE)
	_part(Vector3(0,2,-46),Vector3(22,6,3),BLUE)
	_part(Vector3(0,2,-47.5),Vector3(18,2,.45),DARK)
	_portholes(Vector3(0,2,-47.77),14,1.18,Basis.IDENTITY,AQUA)
	_part(Vector3(0,8,-34),Vector3(16,4,12),TITAN)
	_part(Vector3(0,9.6,-34),Vector3(13,2,10),WHITE)
	for side in [-1,1]:
		var s:float=side
		var b := Basis(Y,-s*PI/2)
		_part(Vector3(s*9,0,33),Vector3(15,18,20),WHITE)
		_part(Vector3(s*10,0,39),Vector3(15.3,18.5,3.8),BLUE)
		_part(Vector3(s*9,0,-38),Vector3(6.5,18.2,4),BRASS)
		_part(Vector3(s*12,0,-34),Vector3(4,7,13),BLUE)
		_part(Vector3(s*14,0,-38),Vector3(1,2,4),AQUA,b,2.)
		_part(Vector3(s*6.7,7,0),Vector3(1.5,1.5,61),TITAN,Basis.IDENTITY,0.,CAN)
		for i in 6:
			var z := -24.+i*8.75
			var p := Vector3(s*11,0,z)
			var paint:Color=[WHITE,BLUE,WHITE,BRASS,WHITE,TITAN][i]
			_part(p,Vector3(12,16,8.26),paint)
			_part(p+X*s*5.94,Vector3(.49,8.3,6.44),DARK)
			_part(p+X*s*6.19,Vector3(.38,7.6,5.61),paint)
			for j in 4:
				_part(p+Vector3(s*6.39,j*1.45-2.21,0),Vector3(.25,.39,4.82),TITAN)
			for rail in [-1,1]:
				_part(p+Z*rail*3.77,Vector3(12.67,16.52,.57),IRON)
				_part(p+Vector3(s*5.92,5.3,rail*3.77),Vector3(.8,.85,.8),AMBER,Basis.IDENTITY,2.)
			_part(p+Y*8.,Vector3(6,.5,5.4),IRON)
			_part(p+Y*8.3,Vector3(4.9,.36,4.4),TITAN)
			_part(p-X*s*7.5+Y*7.,Vector3(3.8,1.6,7.2),WHITE)
		for h in [-4,4]:
			_drive(Vector3(s*9,h,45),6.3,AQUA)
		_portholes(Vector3(s*16.55,1,33),10,.87,b,ICE)
		_part(Vector3(s*10,9,34),Vector3(7,3,7),TITAN)
		_part(Vector3(s*11,12,34),Vector3(.43,7,.43),BLUE)
		_part(Vector3(s*11,15.6,34),Vector3(.46,.45,.46),RUBY,Basis.IDENTITY,4.)
	_drive(Z*43,4.8,ICE)

func _arc(r:float, z:float, width:float, length_m:float, count:int, tint:Color, power:float, moving:=false, gap:=.04) -> void:
	for i in count:
		var b := Basis(Z,i*TAU/count)
		_part(b.y*r+Z*z,Vector3((1.-gap)*2.*r*tan(PI/count),width,length_m),tint,b,power,CUT,moving)

func _beacon() -> void:
	# The flight corridor stays clear to a radius of 24 m.
	_arc(26.,0,3.4,2.5,36,IRON,0.)
	_arc(24.4,0,.78,2.9,64,AQUA,3.75,false,-.04)
	_arc(27.68,0,.25,.48,48,AMBER,2.,true)
	for i in 12:
		var b := Basis(Z,TAU*i/12)
		var p := b.y*26.35
		_part(p,Vector3(8.,2.4,3.41),WHITE,b)
		_part(p,Vector3(6.4,1.28,3.6),BLUE,b)
		_part(p,Vector3(5.3,.28,3.9),ICE,b,2.7)
		_part(p+b.x*5.5,Vector3(2.4,4.7,5.1),BRASS if i%3==0 else TITAN,b)
		_part(p+b.x*5.5,Vector3(1.6,3.8,5.38),DARK,b)
		for j in [-1,1]:
			_part(p+b.x*(5.5+j*.31),Vector3(.24,2.4,5.61),AQUA,b,3.4)
		_part(p+b.y*3.5,Vector3(6.,1.7,1.63),TITAN,b,0.,CUT,true)
		_part(p+b.y*3.5,Vector3(4.,.48,2.06),AMBER,b,2.3,CUT,true)
		if i%3==0:
			for side in [-1,1]:
				var arrow := b*Basis(Z,.81*side)
				_part(p+b.y*6.+b.x*side*1.14,Vector3(3.48,.85,1.3),AQUA,arrow,3.8,CUT,true)

func _capsule() -> void:
	_part(Vector3.ZERO,Vector3(3.36,3.36,4.8),BRASS,Basis.IDENTITY,0.,CAN)
	_part(Z*-1.4,Vector3(3.52,3.52,1.54),WHITE,Basis.IDENTITY,0.,CAN)
	_part(Z*-1.36,Vector3(3.61,3.61,.78),BLUE,Basis.IDENTITY,.45,CAN)
	_part(Z*-2.45,Vector3(2.1,2.1,.57),AMBER,Basis.IDENTITY,2.,CAN)
	_part(Z*-2.75,Vector3(1.69,1.69,.17),DARK,Basis.IDENTITY,0.,CAN)
	_part(Z*-2.86,Vector3(1.3,.37,.1),AMBER,Basis.IDENTITY,4.)
	_part(Z*-2.86,Vector3(.37,1.3,.1),AMBER,Basis.IDENTITY,4.)
	_part(Z*2.51,Vector3(2.95,2.95,.46),DARK,Basis.IDENTITY,0.,CAN)
	_part(Z*2.78,Vector3(1.6,1.6,.24),AMBER,Basis.IDENTITY,2.5,CAN)
	for i in 4:
		var b := Basis(Z,i*PI/2)
		var p := b.y*1.68+Z*.51
		_part(p,Vector3(1.41,.4,1.9),DARK,b)
		_part(p+b.y*.21,Vector3(.31,.09,1.13),AMBER,b,4.)
		_part(p+b.y*.21,Vector3(1.13,.09,.31),AMBER,b,4.)
		_part(b.y*2.52,Vector3(.43,.58,2.8),WHITE,b,0.,CUT,true)
		_part(b.y*2.52,Vector3(.59,.69,1.94),AMBER,b,4.,CUT,true)
	_arc(2.54,.06,.14,.21,28,AMBER,3.,true)

func _citadel() -> void:
	# A split keel, with a clear 30 m diameter axial route through the reactor.
	for z in [-53.,8.,69.]:
		_arc(18.,z,5.4,9.,20,IRON,0.)
		_arc(15.6,z,.9,9.7,32,RUBY,3.)
		_arc(19.,z,4.,4.,20,RED,0.)
		for i in 8:
			var b := Basis(Z,i*PI/4)
			_part(b.y*19.8+Z*z,Vector3(4,4.4,13),TITAN,b)
			_part(b.y*19.8+Z*z,Vector3(1.1,2.6,13.43),CORE,b,4.)
	for side in [-1,1]:
		var s:float=side
		var face := Basis(Y,s*PI/2)
		var keel := X*24.9*s
		_part(keel+Z*17.,Vector3(18.,24.,165.),DARK)
		_part(keel-Z*76.,Vector3(19.,22.,68.),IRON,Basis.IDENTITY,0,WEDGE)
		_part(keel-Z*80.,Vector3(2.4,1.6,61.),CORE,Basis.IDENTITY,4.)
		# Illuminated chevrons at the mouth, visible from the approach vector.
		for row in 8:
			var tip := keel-Z*(104.-row*5.1)
			for bank in [-1,1]:
				var y:float = bank*(3.49+row*.68)
				_part(tip+Y*y,Vector3(4.4+row*.91,.84,2.8),TITAN,Basis.IDENTITY,.13)
				_part(tip+Y*(y+bank*.39),Vector3(3.9+row*.91,.31,1.21),CORE,Basis.IDENTITY,2.8)
		for bank in [-1,1]:
			var bracket:Vector3 = keel+Y*bank*7.-Z*60.
			_part(bracket,Vector3(12.4,3.,6.),RED)
			_part(bracket-Z*3.,Vector3(10.5,1.1,.66),RUBY,Basis.IDENTITY,3.3)
		_part(keel-X*s*4.-Z*76.,Vector3(2.,5.,63.),RED)
		_part(keel-X*s*4.-Z*78.,Vector3(1.23,1.,63.),RUBY,Basis.IDENTITY,3.)
		_part(keel+X*s*6.+Z*51.,Vector3(16,20,79),RED,Basis.IDENTITY,0.,WEDGE)
		_part(keel+X*s*10.+Z*65.,Vector3(8,13,67),IRON)
		_part(keel+X*s*13.9+Z*60.,Vector3(1.,1.,64.),RUBY,Basis.IDENTITY,3.)
		_part(keel-X*s*9.+Z*19.,Vector3(.86,.86,152.),CORE,Basis.IDENTITY,2.8)
		_part(Y*s*18.9+Z*12.,Vector3(8,5.8,138),DARK)
		_part(Y*s*15.72+Z*10.,Vector3(2,.56,125),RUBY,Basis.IDENTITY,2.4)
		for i in 9:
			var pos := keel+Z*(i*17.6-52.)
			var paint := RED if i%4==1 else IRON
			_part(pos,Vector3(20.,26.,15.4),paint)
			_part(pos+X*s*10.,Vector3(2,15,14),DARK)
			_part(pos+X*s*10.8,Vector3(1.21,3.,12.8),TITAN)
			_part(pos+X*s*11.5,Vector3(.3,1.33,10.8),DARK)
			_portholes(pos+X*s*11.72,9,1.04,face,AMBER)
			for bank in [-1,1]:
				var t:float=bank
				var deck := pos+Y*t*13.1
				_part(deck,Vector3(13.1,1.7,14.5),TITAN)
				_part(deck+Y*t*.97,Vector3(11,1.6,13),paint)
				_part(deck+Y*t*1.8,Vector3(8.6,.5,9.3),DARK)
				for j in 5:
					_part(deck+Y*t*2.2+Z*(j-2)*1.66,Vector3(7.6,.68,.94),IRON if j!=0 else RED)
				var trench := pos+X*s*10.7+Y*t*5.
				_part(trench,Vector3(1.,2.3,12.),paint)
				_part(trench+X*s*.48,Vector3(.33,.57,10.),CORE, Basis.IDENTITY,2.)
				if i%3==1:
					_part(deck+Y*t*3.,Vector3(8,8,4.5),RED,Basis(X,PI/2),0.,CAN)
					_part(deck+Y*t*5.,Vector3(6.5,6.5,2),IRON,Basis(X,PI/2),0.,CAN)
					for j in [-1,1]:
						_part(deck+Vector3(j*1.6,t*5.4,-5.),Vector3(1.1,1.1,12),TITAN)
						_part(deck+Vector3(j*1.6,t*5.4,-11.),Vector3(.91,.91,1.),CORE,Basis.IDENTITY,2.)
		for t in [-1,1]:
			_drive(keel+Vector3(0,t*6.5,104),10.4,CORE)
		_drive(keel+X*s*10.+Z*101.,6.,RUBY)
		_part(Vector3(0,s*20.,37.),Vector3(11.,7.,42.),IRON)
		_part(Vector3(0,s*23.,36.),Vector3(15.,4.,20.),RED)
		_part(Vector3(0,s*26.3,41.),Vector3(17.,4.,11.),TITAN)
		_part(Vector3(0,s*26.4,35.46),Vector3(14.,2.,.6),DARK)
		_portholes(Vector3(0,s*26.4,35.1),14,.95,Basis.IDENTITY,RUBY)
