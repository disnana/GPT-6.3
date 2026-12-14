extends Node3D

const Metal = preload("res://filigree.gd")
const SUN := Color("ffbf4e")
const ZERO := Vector3.ZERO
const UP := Vector3.UP
const FLAT := Basis(Vector3.RIGHT,PI/2)
static var corona: ArrayMesh
static var bell: ArrayMesh
var shrine := false
var halo: MeshInstance3D
var chime: MeshInstance3D
var clock := 0.


func _ready() -> void:
	if not corona:
		corona = _forge()
	halo = Metal.mount(self,corona,null,false)
	if shrine:
		if not bell:
			bell = _cast_bell()
		chime = Metal.mount(self,bell)
		halo.rotation.x = PI/2
		halo.scale = Vector3.ONE*.65
		var lamp := OmniLight3D.new()
		lamp.light_color = SUN
		lamp.light_energy = 3.
		lamp.omni_range = 5.
		add_child(lamp)


func _process(delta: float) -> void:
	clock += delta
	halo.rotate_object_local(Vector3.BACK,delta*(.49 if shrine else .26))
	if shrine:
		halo.position.y = -.8 + .21*cos(clock*2.)
		chime.position.y = .16*sin(clock*2.)
		chime.rotation.y = clock*.24
		chime.rotation.z = .09*sin(clock*2.)


func _forge() -> ArrayMesh:
	var f := Metal.new()
	f.ring(ZERO,2.61,.064,SUN,2,Basis.IDENTITY,96)
	f.ring(ZERO,2.72,.058,Metal.GOLD,0,Basis.IDENTITY,96)
	f.ring(ZERO,3.,.026,SUN,2,Basis.IDENTITY,96)
	for i in 36:
		f.frame = Transform3D(Basis(Vector3.BACK,i*TAU/36),ZERO)
		if i%3 == 0:
			var tip := 3.75 if i%9==0 else 3.38
			f.shape(UP*2.62,[Vector4(0,.08,.11,0),Vector4(.26,.18,.16,0),Vector4(tip-2.62,0,0,0)],Metal.GOLD,0,4)
			f.gem(UP*2.9,Vector3(.083,.15,.19),SUN,2,6)
			for signum in [-1.,1.]:
				var edge := Vector3(signum*.34,2.74,0.)
				f.rod(edge,UP*(tip-.09),.023,Metal.GOLD)
				f.rod(edge,UP*2.91,.015,SUN,2)
		else:
			f.rod(UP*2.73,UP*2.98,.016,Metal.GOLD)
			f.gem(UP*2.87,Vector3(.035,.063,.035),SUN,2,4)
	return f.bake()


func _cast_bell() -> ArrayMesh:
	var f := Metal.new()
	var profile := []
	for p in [Vector2(-.74,1.),Vector2(-.65,1.),Vector2(-.53,.84),Vector2(-.19,.68),Vector2(.48,.57),Vector2(.62,.5),Vector2(.77,.29),Vector2(.85,.09)]:
		profile.append(Vector4(p.x,p.y,p.y,0))
	f.shape(ZERO,profile,Metal.BRASS,0,48)
	f.ring(UP*.99,.23,.065,Metal.GOLD)
	f.gem(UP*-.81,Vector3(.27,.36,.27),SUN,2,16)
	for p in [Vector2(-.72,1.),Vector2(-.61,.96),Vector2(-.42,.79),Vector2(.26,.61),Vector2(.42,.59),Vector2(.57,.54)]:
		f.ring(UP*p.x,p.y,.027,SUN,2,FLAT,48)
	for i in 12:
		f.frame = Transform3D(Basis(UP,i*TAU/12),ZERO)
		f.rod(Vector3(.82,-.49,0),Vector3(.57,.55,0),.034,Metal.GOLD)
		f.gem(Vector3(.7,-.09,0),Vector3(.07,.19,.09),SUN,2,6)
		f.rod(Vector3(.82,-.49,0),Vector3(.65,.22,.18),.018,Metal.GOLD)
		f.rod(Vector3(.82,-.49,0),Vector3(.65,.22,-.18),.018,Metal.GOLD)
	return f.bake()
