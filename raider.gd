extends Node3D
## Alien silhouettes share the Meridian yard's alloy and plasma materials.
## The builder never enters the tree; cached parts are reused by all squadrons.
const Yard := preload("res://ship.gd")
const X := Vector3.RIGHT
const Y := Vector3.UP
const Z := Vector3.BACK
const INK := Color("16162c")
const PLATE := Color("596078")
const EDGE := Color("ddbf83")
const MINT := Color("18ff6b")
const JADE := Color("18ac74")
const BONE := Color("dcebd8")
const ARC := Color("aa36ff")
const AMETHYST := Color("6b39bf")
const QUARTZ := Color("d7c2ff")
const ION := Color("ff180c")
const CARAPACE := Color("b31324")

static var _fleet := {}
var model: int = 0
var _rotor: MeshInstance3D
var _vanes: MeshInstance3D
var _time := 0.


func _ready() -> void:
	if not _fleet.has(model):
		var y := Yard.new()
		match model:
			0: _fleet[model] = _mender(y)
			1: _fleet[model] = _sentinel(y)
			2: _fleet[model] = _rammer(y)
		y.free()
	var meshes: Array = _fleet[model]
	_mount(meshes[0])
	_rotor = _mount(meshes[1])
	_vanes = _mount(meshes[2])
	_time = float(get_instance_id()%113)*.077
	_process(0.)


func _mount(mesh: ArrayMesh) -> MeshInstance3D:
	var part := MeshInstance3D.new()
	part.mesh = mesh
	part.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(part)
	return part


func _process(delta: float) -> void:
	_time += delta
	match model:
		0:
			_rotor.rotation.z = _time*.87
			_vanes.rotation.z = -_time*1.32
			_vanes.position.z = .28*sin(_time*3.)
		1:
			_rotor.rotation.z = _time*.38
			_vanes.rotation.z = -_time*.46
			_vanes.scale = Vector3.ONE*(.95+.06*sin(_time*2.7))
		2:
			var cant := .18+.14*sin(_time*4.)
			_rotor.rotation.z = cant
			_vanes.rotation.z = -cant
			_rotor.rotation.y = .082*cos(_time*4.)
			_vanes.rotation.y = -_rotor.rotation.y


func _hoop(y: Yard,z: float,r: float,w: float,col: Color,ch: int,n: int) -> void:
	for i in n:
		var a := X.rotated(Z,TAU*i/n)*r
		var b := X.rotated(Z,TAU*(i+1)/n)*r
		y.rod(a+Z*z,b+Z*z,w,col,ch,5)


func _mender(y: Yard) -> Array:
	# Orbital repair skiff. Four outboard bioreactors orbit a forward optical lens.
	y.skin([[-2.1,.75,.75],[-1.2,1.61,1.61],[.64,1.7,1.7],[2.39,.87,.87]],INK,0,12)
	y.skin([[-2.75,.3,.3],[-2.42,.79,.79],[-2.,.8,.8]],MINT,2,12)
	y.skin([[-1.84,1.12,1.12],[-1.15,1.77,1.77],[-.32,1.81,1.81]],JADE,1,12)
	y.skin([[.01,1.81,1.81],[.42,1.82,1.82],[1.38,1.45,1.45]],BONE,1,12)
	y.skin([[1.58,1.27,1.27],[2.12,1.18,1.18],[2.24,1.,1.]],JADE,1,12)
	y.skin([[2.27,.78,.78],[2.59,.62,.62],[3.6,.03,.03]],MINT,2)
	_hoop(y,-2.,1.,.07,EDGE,0,16)
	_hoop(y,-.16,1.77,.076,MINT,2,24)
	var core := y.bake()
	for i in 4:
		var rot := Basis(Z,i*PI/2.)
		y.frame = Transform3D(rot,Vector3.ZERO)
		y.panel(Vector4(1.6,0,.3,.27),Vector4(4.48,.4,.08,.65),.24,PLATE,0)
		y.rod(Vector3(1.46,.05,-.05),Vector3(4.54,.46,-.58),.077,MINT,2)
		y.frame.origin = rot*Vector3(4.62,.4,0)
		y.skin([[-1.8,.11,.18],[-1.1,.48,.89],[.96,.59,.92],[1.73,.32,.67]],INK)
		y.skin([[-1.66,.27,.49],[-.88,.57,1.],[.07,.64,1.09]],BONE)
		y.skin([[.22,.67,1.09],[.87,.68,1.02],[1.38,.51,.83]],JADE)
		y.skin([[1.51,.43,.68],[2.12,.27,.48],[2.8,.02,.02]],MINT,2)
		y.rod(Vector3(0,-.63,-1.7),Vector3(0,.63,-1.7),.129,MINT,2)
		y.rod(Vector3(-.45,0,-1.7),Vector3(.45,0,-1.7),.129,MINT,2)
		y.panel(Vector4(.47,0,.36,.47),Vector4(1.51,0,1.56,.07),.12,JADE)
		y.rod(Vector3(.54,0,-.09),Vector3(1.52,0,1.49),.062,MINT,2)
	var pods := y.bake()
	y.frame = Transform3D.IDENTITY
	_hoop(y,-.76,3.39,.117,EDGE,0,28)
	_hoop(y,-.94,3.39,.072,MINT,2,28)
	for i in 8:
		y.frame = Transform3D(Basis(Z,i*PI/4.),Vector3.ZERO)
		y.panel(Vector4(2.86,0,-1.53,.06),Vector4(3.52,0,-.76,.32),.23,JADE)
		y.rod(Vector3(2.89,0,-1.62),Vector3(3.5,0,-1.09),.101,MINT,2)
	return [core,pods,y.bake()]


func _sentinel(y: Yard) -> Array:
	# A sixfold cage of amethyst spears and a counter-rotating shield.
	y.skin([[-4.45,.04,.04],[-1.18,2.11,2.11],[.68,1.86,1.86],[3.6,.05,.05]],AMETHYST,3,6)
	y.skin([[-1.18,2.16,2.16],[-.36,2.28,2.28],[.92,1.88,1.88]],INK,0,6)
	_hoop(y,-1.12,2.17,.114,ARC,2,6)
	_hoop(y,.35,2.21,.084,EDGE,0,6)
	for i in 6:
		y.frame = Transform3D(Basis(Z,i*PI/3.),Vector3.ZERO)
		y.rod(Vector3(0,0,-4.45),Vector3(2.14,0,-1.18),.076,ARC,2)
		y.rod(Vector3(1.9,0,.92),Vector3(0,0,3.64),.072,ARC,2)
	var core := y.bake()
	for i in 6:
		var rot := Basis(Z,i*PI/3.)
		y.frame = Transform3D(rot*Basis(Y,.56),rot*Vector3(3.79,0,.1))
		y.skin([[-3.6,.04,.04],[-1.25,.92,.94],[.5,1.,1.19],[4.63,.01,.01]],AMETHYST,1,5)
		y.skin([[-.88,1.11,1.12],[.02,1.17,1.32],[.71,1.02,1.24]],INK,0,5)
		y.skin([[.09,1.18,1.35],[.41,1.13,1.32]],ARC,2,5)
		y.rod(Vector3(0,0,-3.61),Vector3(1.14,0,-.89),.085,QUARTZ,2)
		y.rod(Vector3(1.04,0,.71),Vector3(0,0,4.65),.096,ARC,2)
		y.rod(Vector3(.08,0,4.25),Vector3(.87,0,1.88),.083,QUARTZ,0)
	var crystals := y.bake()
	y.frame = Transform3D.IDENTITY
	_hoop(y,-2.,4.28,.13,PLATE,0,6)
	_hoop(y,-2.17,4.28,.076,ARC,2,6)
	for i in 6:
		var rot := Basis(Z,i*PI/3.)
		y.frame = Transform3D(rot,rot*Vector3(4.28,0,-2.))
		y.skin([[-1.37,.01,.01],[0,.72,.56],[.84,.03,.03]],QUARTZ,1,4)
		y.rod(Vector3(0,0,-1.43),Vector3(.73,0,0),.084,ARC,2)
	return [core,crystals,y.bake()]


func _rammer(y: Yard) -> Array:
	y.skin([[-7.,.02,.02],[-2.2,1.23,.92],[.42,1.45,1.04],[3.66,.78,.63]],INK,0,6)
	y.skin([[-6.92,.09,.09],[-3.92,.93,.67],[-2.48,1.32,.98]],CARAPACE,1,6)
	y.skin([[-1.78,1.39,.99],[1.28,1.59,1.13],[2.88,1.08,.88]],CARAPACE,1,6)
	y.skin([[3.51,.79,.64],[4.26,.54,.36],[5.89,.01,.01]],ION,2,8)
	for i in 6:
		y.frame = Transform3D(Basis(Z,TAU*i/6.),Vector3.ZERO)
		y.rod(Vector3(.03,0,-7.),Vector3(1.34,0,-2.47),.064,ION,2)
		y.rod(Vector3(1.39,0,-1.81),Vector3(1.59,0,1.27),.073,EDGE,0)
	var parts := [y.bake()]
	for side in [-1.,1.]:
		y.frame = Transform3D(Basis(Z,PI if side<0 else 0.),Vector3.ZERO)
		y.panel(Vector4(.92,0,.1,1.9),Vector4(4.61,.06,1.09,1.01),.41,INK)
		y.panel(Vector4(1.14,0,1.19,.89),Vector4(4.73,0,2.97,.21),.49,CARAPACE)
		y.panel(Vector4(4.29,0,1.12,1.4),Vector4(6.46,0,-5.1,.086),.32,CARAPACE)
		y.panel(Vector4(4.72,0,1.27,.8),Vector4(5.97,0,-3.33,.12),.355,INK,0)
		y.rod(Vector3(4.28,0,-.29),Vector3(6.48,0,-5.22),.136,ION,2)
		y.rod(Vector3(1.22,0,-1.84),Vector3(4.35,0,-.23),.112,ION,2)
		y.panel(Vector4(2.31,0,.25,.94),Vector4(3.92,0,-4.31,.09),.22,CARAPACE)
		y.rod(Vector3(2.3,0,-.71),Vector3(3.94,0,-4.4),.091,ION,2)
		for i in 4:
			y.rod(Vector3(1.57+i*.49,.48*side,.64+i*.23),Vector3(1.88+i*.49,.48*side,1.56+i*.29),.067,ION,2)
		y.frame.origin = Vector3(2.59*side,0,2.14)
		y.skin([[-.87,.21,.36],[.64,.56,.62],[1.64,.42,.43]],PLATE,0,6)
		y.skin([[1.56,.39,.39],[2.12,.32,.32],[3.83,.01,.01]],ION,2,6)
		parts.append(y.bake())
	return parts
