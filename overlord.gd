extends Node3D
## Starfall sentinels. All profiles are generated in local space (anterior -Z).
## One cached opaque mesh per moving joint, including lamps and engraved trim.
@export_range(0,2) var model:int = 0
const X := Vector3.RIGHT
const Y := Vector3.UP
const Z := Vector3.BACK
const O := Vector3.ZERO
const INK := Color("17172d")
const GUN := Color("353650")
const CHROME := Color("889eb8")
const WHITE := Color("efefff")
const BLUE := Color("2152a5")
const CYAN := Color("32dfff")
const CORAL := Color("ff4351")
const IRON := Color("67283a")
const SCARLET := Color("bd331c")
const COPPER := Color("de6524")
const FIRE := Color("ff680f")
const LIME := Color("ffea72")
const GOLD := Color("f6b443")
const PURPLE := Color("793cbe")
const NOVA := Color("bc53ff")
static var library := {}
var joints:Array = []
var target := 0.
var fury := 0.
var clock := 0.
var sent_fury := -1.
var st:SurfaceTool
var origin := O
var motion:Array
var render:ShaderMaterial

func phase(value:int) -> void:
	target = clampf(value-1,0.,2.)*.5

func _ready() -> void:
	if not library.has(model):
		library[model]=[]
		render=ShaderMaterial.new()
		render.shader=Shader.new()
		render.shader.code="""
shader_type spatial;
instance uniform float fury = 0.;
void fragment(){
	float rim=pow(1.-clamp(dot(NORMAL,VIEW),0.,1.),3.);
	float power=COLOR.a*6.;
	float pulse=sin(TIME*4.3+VERTEX.y*.49)*.09;
	vec3 c=COLOR.rgb;
	ALBEDO=c;
	METALLIC=.56;
	ROUGHNESS=.29;
	EMISSION=c*(.105+power*(.97+pulse+fury*.65))+rim*(c+.12)*(.64+.65*fury);
}
"""
		_joint()
		match model:
			0: _iris()
			1: _moloch()
			2: _zenith()
		_finish()
	for spec:Array in library[model]:
		var joint := MeshInstance3D.new()
		joint.mesh=spec[0]
		joint.position=spec[1]
		joint.cast_shadow=GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(joint)
		joints.append([joint,spec[2]])

func _process(dt:float) -> void:
	fury = lerpf(fury,target,1.-exp(-dt*3.))
	if absf(target-fury)<.0001:
		fury=target
	clock += dt*(1.+fury*.78)
	for entry:Array in joints:
		var limb:MeshInstance3D=entry[0]
		var m:Array=entry[1]
		var angle:float = m[1]*clock+m[2]*(1.+.5*fury)*sin(m[3]*clock+m[4])+m[5]*fury
		limb.basis=Basis(m[0],angle)
		if sent_fury!=fury:
			limb.set_instance_shader_parameter("fury",fury)
	sent_fury=fury

func _joint(p:=O, axis:=Z, spin:=0., arc:=0., tempo:=1., offset:=0., open:=0.) -> void:
	if st:
		_finish()
	st=SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	origin=p
	motion=[axis,spin,arc,tempo,offset,open]

func _finish() -> void:
	st.index()
	var mesh := st.commit()
	mesh.surface_set_material(0,render)
	library[model].append([mesh,origin,motion])
	st=null

func _triangle(a:Vector3,b:Vector3,c:Vector3) -> void:
	st.set_normal((c-a).cross(b-a).normalized())
	st.add_vertex(a-origin)
	st.add_vertex(b-origin)
	st.add_vertex(c-origin)

# Octagonal struts and tapered faceted blades; tangent orientation remains
# deterministic even for the axial eye assemblies.
func _shaft(a:Vector3,b:Vector3,r:float,t:float,tint:Color,glow:=0.,n:=8) -> void:
	var col := tint.srgb_to_linear()
	col.a=glow/6.
	st.set_color(col)
	var axis := (b-a).normalized()
	var u := axis.cross(Y if absf(axis.y)<.92 else X).normalized()
	var v := axis.cross(u)
	var prev := u
	for j in range(1,n+1):
		var rad := j*TAU/n
		var next := u*cos(rad)+v*sin(rad)
		var p := a+prev*r
		var q := a+next*r
		var e := b+prev*t
		var f := b+next*t
		_triangle(a,p,q)
		_triangle(p,e,q)
		if t>0.:
			_triangle(q,e,f)
			_triangle(b,f,e)
		prev=next

func _gem(p:Vector3,r:float,c:Color,glow:=0.,depth:=1.) -> void:
	_shaft(p-Z*r*depth,p,.01,r,c,glow,10)
	_shaft(p,p+Z*r*depth,r,.01,c,glow,10)

func _halo(r:float,z:float,width:float,c:Color,power:=0.,n:=32) -> void:
	for i in n:
		var a := Basis(Z,i*TAU/n).y*r+Z*z
		var b := Basis(Z,(i+1)*TAU/n).y*r+Z*z
		_shaft(a+(a-b)*.046,b+(b-a)*.046,width,width,c,power,6)

func _iris() -> void:
	_shaft(-Z*5,Z*4,8.9,7.4,BLUE,0,20)
	_shaft(Z*4,Z*10,7.4,1.8,GUN,0,20)
	_gem(Z*9,3.,CORAL,3.)
	_halo(8.7,-5.,.51,CHROME)
	_halo(7.86,-5.5,.24,CYAN,3.)
	_shaft(-Z*5.2,-Z*6.4,7.69,6.4,INK,0,32)
	_shaft(-Z*6.45,-Z*8.,5.8,4.05,CYAN,1.7,32)
	_shaft(-Z*8.,-Z*8.46,4.05,3.85,INK,0,32)
	_gem(-Z*8.4,2.28,CORAL,3.,.6)
	_gem(-Z*9.5,.92,WHITE,5.)
	_joint(O,Z,.34)
	_halo(12.,0,1.33,GUN)
	_halo(13.4,0,.23,CORAL,3.)
	for i in 16:
		var b := Basis(Z,TAU*i/16)
		var a := b.y*8.-Z*4.75
		var tip := b.y*14.4+b.x*3.4+Z*2.45
		_shaft(a,tip,1.44,.93,BLUE)
		_shaft(a-Z*.86,tip-Z*.88,.46,.26,CHROME)
		_gem(a-Z*1.21,.43,CYAN,3.)
	_joint(O,Y,0,.59,.79,0,.18)
	_halo(16.7,0,.62,CYAN,1.4)
	_halo(17.8,0,.88,BLUE)
	for i in 8:
		var b := Basis(Z,i*PI/4.)
		_gem(b.y*17.7,2.26,CHROME)
		_gem(b.y*17.7-Z*1.58,.88,CORAL,3.)
	_joint(O,Z,-.215)
	_halo(21.,0,.68,GUN)
	_halo(21.8,0,.19,CORAL,2.7)
	for i in 12:
		var b := Basis(Z,i*PI/6.)
		var p := b.y*21.
		_shaft(p-b.x*4.3,p+b.x*4.3,1.31,1.76,BLUE)
		_shaft(p-Z*1.11-b.x*3.62,p-Z*1.68+b.x*3.8,.21,.14,CYAN,3.)
		_shaft(p,p+b.y*(7.7 if i%2==0 else 4.4)+b.x*4.3,2.,0.,CHROME,0.,5)
		_shaft(p-Z,p+b.y*3.8+b.x*2.4-Z,1.,0.,CORAL,1.)
	for s:float in [-1.,1.]:
		_joint(Y*s*8.-Z*7.,X,0.,s*.23,1.63,.35,s*.54)
		for i in range(-4,5):
			var dir := Basis(Z,i*.284).y*s
			_shaft(dir*6.52-Z*7.45,dir*9.5-Z*6.,.9,1.57,GUN)
			_shaft(dir*6.54-Z*8.23,dir*9.5-Z*7.4,.41,.24,CORAL,2.)

func _moloch() -> void:
	# Interleaved abdominal plates over a continuous incandescent spine.
	_shaft(Y*6,-Y*16+Z*9,5.8,3.4,IRON)
	for i in 7:
		var p := Vector3(0,4.-i*3.,i*1.63)
		var d := 8.3-i*.67
		_shaft(p-Y*2.,p+Y*1.46,d*.66,d,SCARLET if i%2==0 else IRON,0.,10)
		_shaft(p+Y*1.43,p+Y*1.8,d,d*.9,FIRE,2.3,10)
		_gem(p-Z*d*.88,d*.197,FIRE,1.54)
		_shaft(p+Z*d*.71,p+Z*(d+5.)-Y*3.,2.,.03,COPPER)
	_shaft(-Y*14+Z*9,-Y*25+Z*17,3.73,.03,COPPER)
	_gem(Vector3(0,7,-5),7.41,IRON)
	_gem(Vector3(0,8,-7),5.72,SCARLET)
	_gem(Vector3(0,8,-11.2),1.87,FIRE,1.83)
	for s:float in [-1.,1.]:
		if s>0.:
			_joint() # Resume the fixed mask after the first articulated side.
		var cheek := Vector3(6.2*s,8.4,-7.4)
		_shaft(Vector3(1.3*s,6.,-11.6),cheek,1.5,2.63,INK)
		_shaft(Vector3(1.3*s,6.,-12.7),cheek-Z*2.,.46,.78,LIME,1.9)
		_shaft(cheek,Vector3(12*s,19.,-3),1.88,.09,COPPER)
		_shaft(Vector3(1.9*s,7.9,-12.2),Vector3(8.4*s,11.7,-8.2),.7,.19,IRON)
		_shaft(Vector3(1.1*s,4.7,-11.6),Vector3(4.4*s,1.6,-13.8),1.09,.02,INK)
		for j in 3:
			_gem(Vector3(s*(3.+j*1.32),8.55+j*.7,-11.85+j*.73),.32,FIRE,1.3)
		_shaft(cheek+Y,Vector3(6*s,16.,-5),1.22,0.,SCARLET)
		_shaft(cheek,Vector3(3*s,1.,-14),1.54,.03,COPPER)
		_shaft(Vector3(5*s,6.,0),Vector3(10*s,7,1),4.,2.41,GUN)
		_joint(Vector3(10*s,7,1),Z,0.,s*.13,1.65,.34,s*.31)
		var elbow := Vector3(s*20,13.,-1.)
		var fist := Vector3(s*23.,4.,-6.)
		_shaft(Vector3(9*s,7,1),elbow,3.21,4.2,IRON)
		_shaft(Vector3(9*s,7,-2),elbow-Z*3.,1.83,.34,COPPER)
		_gem(elbow,4.37,SCARLET)
		_gem(elbow-Z*3.21,1.5,FIRE,1.35)
		_shaft(elbow,fist,3.,3.21,INK)
		for j in 4:
			var a := elbow.lerp(fist,j*.25)
			var b := elbow.lerp(fist,j*.25+.24)
			_shaft(a,b,3.78,3.,SCARLET if j%2 else IRON)
			_shaft(b,b+(fist-elbow)*.032,3.13,3.13,FIRE,1.25)
			_shaft(a-X*s*2.9-Z*1.4,a+X*s*2.65-Z*3.18,.49,.24,INK)
			_gem(a-Z*3.45,.48,FIRE,1.37)
		var hook := Vector3(s*19.,-8.,-10.)
		var tip := Vector3(s*9.,-14.,-14.)
		_shaft(fist,hook,3.48,2.03,COPPER,0.,6)
		_shaft(hook,tip,2.08,.02,SCARLET,0.,6)
		_shaft(fist-X*s*2.81,hook-X*s*1.56,.93,.76,FIRE,3.)
		_shaft(hook-X*s*1.56,tip,.76,0.,LIME,2.)
		for j in 5:
			var tooth := fist.lerp(hook,j*.18)
			_shaft(tooth,tooth-X*s*5.-Y*1.82,1.56,0.,COPPER)
		for i in 3:
			var hip := Vector3(s*4.,-3.-i*3.,2+i*2.)
			_joint(hip,Z,0.,s*.15,1.83,i*.67,s*.13)
			var knee := hip+Vector3(s*(10.-i),-1.,7.-i*2.)
			var claw := knee+Vector3(s*3.,-11.,-5.)
			_shaft(hip,knee,1.75,1.32,IRON)
			_gem(knee,1.53,FIRE,1.03)
			_shaft(knee,claw,1.45,.12,SCARLET)
			_shaft(knee-Z,claw,.41,.03,FIRE,2.)

func _zenith() -> void:
	# A hollow royal cuirass, gilded mask and triple hinged fan on each side.
	_shaft(Y*6,-Y*11,7.1,2.8,INK,0.,8)
	_shaft(Y*4,-Y*13,5.3,1.1,PURPLE,0.,6)
	_halo(4.61,-6.4,.47,GOLD)
	_gem(-Z*6.6,3.77,NOVA,1.55)
	_gem(-Z*9.6,1.04,WHITE,3.)
	_gem(Y*10,5.04,INK)
	_shaft(Y*6,Y*13,3.6,5.3,GUN)
	_shaft(Y*6-Z*4,Y*13-Z*4,.12,2.2,GOLD,0.,5)
	for i in range(-3,4):
		var root := Vector3(i*1.3,12,-1)
		var end := Vector3(i*3.,23.-abs(i)*1.5,1.)
		_shaft(root,end,1.56,.01,GOLD,0.,6)
		_gem(end,.63,NOVA,2.9)
	for s:float in [-1.,1.]:
		if s>0.:
			_joint()
		_shaft(Y*8.-Z*4,Vector3(s*4.,11.,-4.),.13,.71,NOVA,4.)
		_shaft(Vector3(s*2,5.,-4.),Vector3(s*11,9.,1.),3.54,.16,INK)
		_shaft(Vector3(s*3,6.,-6.),Vector3(s*11,9.,0.),1.,.04,GOLD)
		for i in 4:
			var p := Vector3(4.6*s,-3.-i*2.,-2.)
			var end := Vector3(s*(12.-i*3.),-15.-i*3.7,1.)
			_shaft(p,end,2.65,0.,INK,0.,5)
			_shaft(p-Z*2.2,end,.76,0.,GOLD,0.,5)
			_gem(p-Z*2.81,.59,NOVA,3.)
		for i in 3:
			var joint := Vector3(s*5.,4.-i*3.,2.)
			_joint(joint,Z,0.,s*.136,1.24,i*.92,s*(.32-i*.31))
			var tip := Vector3(s*(23.+i*2.),18.-i*14.,4.-i*2.)
			var edge := tip+Vector3(-s*7.,-8.,3.)
			_shaft(joint,tip,3.85,.11,INK,0.,6)
			_shaft(joint+Y*1.6+Z,tip+Y*1.3,1.73,.06,PURPLE)
			_shaft(joint+Y*2.93+Z*.56,tip+Y*1.3,.31,.02,GOLD)
			_shaft(joint-Z*3.,tip,.71,.04,GOLD,0.,5)
			for j in 6:
				var f := .26+j*.119
				var start := joint.lerp(tip,f)
				var end := start+Vector3(3.8*s,-10.+j*1.17,6.)
				var mid := start.lerp(end,.38)
				_shaft(start,mid,1.2,2.22,PURPLE if j%2 else INK,0.,5)
				_shaft(mid,end,2.22,.01,PURPLE if j%2 else GUN,0.,5)
				_shaft(start+Z*2.,end+Vector3(3.*s,-2.,1.),1.86,.01,INK,0.,5)
				_shaft(mid-X*s*1.72,end,.28,.0,NOVA,.73,5)
				_shaft(start-Z*1.46,end,.48,.01,GOLD)
				_gem(start-Z*2.75,.67,NOVA,3.)
			_shaft(joint+Z*2.,edge,.76,.01,NOVA,1.6)
	_joint(O,Z,.34)
	_halo(13.6,6.,.31,GOLD)
	_halo(14.3,6.,.16,NOVA,2.7)
	for i in 12:
		var b := Basis(Z,i*TAU/12.)
		var p := b.y*14.+Z*6.
		_gem(p,1.34,GOLD)
		_gem(p-Z,.69,NOVA,3.1)
		_shaft(p,p+b.y*4.5,1.1,.0,GOLD)
