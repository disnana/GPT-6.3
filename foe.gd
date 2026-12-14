extends Node3D

# Seraphs. All instances of a caste share baked geometry.
const F = preload("res://filigree.gd")
static var _cache: Dictionary = {}
var kind: int = 0
var _halo: Node3D
var _wings: Array[Node3D] = []
var _time := 0.0

func _body() -> ArrayMesh:
	var g := F.new()
	var shell: Color = [F.IVORY,F.STEEL,Color("8e3439"),F.GOLD][kind]
	var ruby := Color("ff0824")
	g.shape(Vector3.ZERO,[
		Vector4(-1.06,0,0,0),Vector4(-0.44,0.17,0.15,0),
		Vector4(-0.25,0.14,0.11,0),Vector4(0.1,0.36,0.24,0),
		Vector4(0.28,0.26,0.18,0),Vector4(0.35,0.08,0.08,0)],F.INK,1)
	for signum in [-1,1]:
		var s := float(signum)
		g.shape(Vector3.ZERO,[
			Vector4(-0.98,0,0,0.13*s),Vector4(-0.43,0.09,0.16,0.15*s),
			Vector4(-0.29,0.07,0.13,0.11*s)],shell,0,5)
		for j in 3:
			g.shape(Vector3(0,0,-0.05),[
				Vector4(-0.33+j*0.09,0,0,s*0.06),
				Vector4(-0.12+j*0.1,0.11,0.15,s*(0.19+j*0.04)),
				Vector4(-0.02+j*0.11,0.08,0.09,s*(0.2+j*0.058))],F.GOLD if j==1 else shell,0,5)
		g.shape(Vector3.ZERO,[
			Vector4(0.04,0,0,s*0.32),Vector4(0.2,0.18,0.22,s*0.39),
			Vector4(0.36,0.11,0.14,s*0.47),Vector4(0.51,0,0,s*0.59)],shell,0,6)
		g.rod(Vector3(0.4*s,0.18,0),Vector3(0.52*s,-0.17,0),0.075,F.INK,1)
		g.gem(Vector3(s*0.52,-0.17,0),Vector3.ONE*0.085,F.GOLD)
		g.frame = Transform3D(Basis(Vector3.RIGHT,0.42),Vector3(s*0.52,-0.17,0))
		g.shape(Vector3.ZERO,[Vector4(-0.68,0,0,-0.13*s),
			Vector4(-0.22,0.108,0.1,-0.07*s),Vector4(-0.08,0.1,0.1,0),
			Vector4(0.07,0,0,0.11*s)],F.GOLD,0,5)
		g.rod(Vector3(0,-0.1,-0.092),Vector3(-0.1*s,-0.55,-0.03),0.018,ruby,2,4)
		g.frame = Transform3D.IDENTITY
		g.shape(Vector3.ZERO,[Vector4(0.47,0,0,0.09*s),Vector4(0.65,0.07,0.11,0.14*s),
			Vector4(0.87+kind*0.08,0,0,(0.25+0.06*kind)*s)],F.GOLD,0,5)
	g.gem(Vector3(0,0.51,0),Vector3(0.17,0.23,0.15),F.INK,1)
	g.shape(Vector3(0,0,-0.105),[Vector4(0.33,0,0,0),Vector4(0.57,0.184,0.1,0),
		Vector4(0.61,0.155,0.072,0),Vector4(0.84,0,0,0)],shell,0,4)
	g.gem(Vector3(0,0.542,-0.184),Vector3(0.056,0.042,0.035),ruby,2)
	var heart := Vector3(0,0.028,-0.235)
	g.ring(heart,0.194,0.028,F.GOLD,0,Basis.IDENTITY,18)
	g.gem(heart,Vector3.ONE*0.157,ruby,2)
	g.gem(heart+Vector3.FORWARD*0.136,Vector3(0.038,0.084,0.031),Color("ffae82"),2)
	return g.bake()

func _wing() -> ArrayMesh:
	var g := F.new()
	var count := 5+kind
	for i in count:
		g.frame = Transform3D(Basis(Vector3.BACK,0.81-1.95*i/count),Vector3(0.04*i,-0.04*i,0.025*i))
		var length := (1.0-0.085*i)*(1+kind*0.13)
		g.shape(Vector3.ZERO,[Vector4(-0.1,0.015,0.02,0),Vector4(0.25,0.124,0.062,-0.05),
			Vector4(length*0.8,0.052,0.04,-0.18),Vector4(length,0,0,-0.27)],F.GOLD if i%2==0 else F.IVORY,0,4)
		g.rod(Vector3(-0.06,0.26,-0.062),Vector3(-0.22,length*0.88,-0.027),0.012,Color("ff3311"),2,4)
	return g.bake()

func _crown() -> ArrayMesh:
	var g := F.new()
	var r := 0.39+kind*0.06
	g.ring(Vector3.ZERO,r,0.026,F.GOLD)
	g.ring(Vector3.ZERO,r-0.053,0.009,Color("ff541b"),2)
	for i in 12:
		g.frame = Transform3D(Basis(Vector3.BACK,TAU*i/12),Vector3.ZERO)
		g.shape(Vector3.UP*r,[Vector4(-0.047,0,0,0),Vector4(0,0.048,0.04,0),
			Vector4(0.19 if i%3==0 else 0.065,0,0,0)],F.LIGHT,0,4)
	return g.bake()

func _ready() -> void:
	if not _cache.has(kind):
		_cache[kind] = [_body(),_wing(),_crown()]
	var parts: Array = _cache[kind]
	F.mount(self,parts[0])
	_halo = F.mount(self,parts[2],null,false)
	_halo.position = Vector3(0,0.57,0.21)
	for s in [-1,1]:
		var wing := F.mount(self,parts[1])
		wing.position = Vector3(-s*0.44,0.24,0.17)
		wing.scale.x = s
		_wings.append(wing)
	_time = float(get_instance_id()%97)
	_process(0)

func _process(dt: float) -> void:
	_time += dt
	_halo.rotation.z = _time*(0.62 if kind%2 else -0.42)
	var flap := 0.38+0.32*sin(_time*3.1)
	for i in 2:
		var s := 2*i-1
		_wings[i].rotation = Vector3(0.18,s*flap,s*(0.39+0.12*cos(3.1*_time)))
