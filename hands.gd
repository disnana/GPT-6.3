extends Node3D

const F = preload("res://filigree.gd")
const ELEMENTS = [Color("ff5712"),Color("29eaff"),Color("ba59ff"),Color("ffbc38")]
var _hands: Array[Node3D] = []
var _digits: Array[Node3D] = []
var _wheels: Array[Node3D] = []
var _charge := StandardMaterial3D.new()
var _clock := 0.0
var _stride := 0.0
var _cast := 1.0
var _active := 1
var _glide := 0.0
var _duck := 0.0
var _run := 0.0

func _bracer() -> ArrayMesh:
	var g := F.new()
	g.shape(Vector3.ZERO,[Vector4(-0.32,0.069,0.061,0),Vector4(-0.08,0.048,0.048,0),
		Vector4(0,0.032,0.031,0),Vector4(0.054,0.046,0.023,0),
		Vector4(0.084,0.042,0.018,0)],F.INK,1,14)
	for i in 3:
		var y := -0.06*i
		var r := 0.042+0.007*i
		g.shape(Vector3.UP*y,[Vector4(-0.072,r+0.009,r+0.009,0),
			Vector4(-0.012,r,r,0),Vector4(0.002,r-0.005,r-0.005,0)],F.STEEL,0,12)
		g.rod(Vector3.UP*y,Vector3.UP*(y-0.009),r+0.002,F.GOLD,0,12)
		g.rod(Vector3.UP*(y-0.012),Vector3.UP*(y-0.014),r,Color.WHITE,2,12)
		for j in 12:
			g.frame = Transform3D(Basis(Vector3.UP,TAU*j/12),Vector3.UP*y)
			g.shape(Vector3.BACK*r,[Vector4(-0.066,0,0,0),Vector4(-0.017,0.012,0.009,0),
				Vector4(-0.006,0,0,0)],F.BRASS if j%2 else F.GOLD,0,4)
		g.frame = Transform3D.IDENTITY
	g.gem(Vector3(-0.022,0.048,0.009),Vector3(0.024,0.037,0.018),F.STEEL)
	g.gem(Vector3(0.015,0.045,0.008),Vector3(0.028,0.038,0.017),F.STEEL)
	var anchor := Vector3(0,0.047,0.026)
	g.ring(anchor,0.029,0.003,F.GOLD)
	g.gem(anchor,Vector3(0.019,0.019,0.009),Color.WHITE,2)
	return g.bake()

func _finger(length: float, thumb: bool) -> ArrayMesh:
	var g := F.new()
	var p := Vector3.ZERO
	for i in 3:
		var r := (0.011-0.001*i)*(1.22 if thumb else 1.0)
		var l := length*[0.43,0.31,0.26][i] as float
		g.frame = Transform3D(Basis(Vector3.RIGHT,i*0.33),p)
		g.gem(Vector3.ZERO,Vector3.ONE*r,F.INK,1)
		g.shape(Vector3.ZERO,[
			Vector4(0,r*0.87,r*0.87,0),Vector4(0.004,r,r,0),
			Vector4(l*0.83,r*0.86,r*0.86,0),Vector4(l,r*0.75,r*0.75,0)],F.STEEL if i<2 else F.GOLD,0,10)
		g.rod(Vector3.UP*0.004,Vector3.UP*0.007,r*1.04,F.GOLD,0,10)
		g.rod(Vector3(0,0.008,r),Vector3(0,l*0.83,r*0.89),0.0013,Color.WHITE,2,5)
		p = g.frame * (Vector3.UP*l)
	g.gem(Vector3.UP*length*0.26,Vector3.ONE*0.0068,F.LIGHT)
	return g.bake()

func _wheel() -> ArrayMesh:
	var g := F.new()
	for i in 6:
		g.frame = Transform3D(Basis(Vector3.BACK,TAU*i/6),Vector3.ZERO)
		g.rod(Vector3(0,0.046,0),Vector3(0.04,-0.023,0),0.0008,Color.WHITE,2,4)
		g.gem(Vector3.UP*0.054,Vector3(0.002,0.006,0.002),Color.WHITE,2,4)
	g.ring(Vector3.ZERO,0.048,0.0009,Color.WHITE,2)
	g.ring(Vector3.ZERO,0.018,0.0007,Color.WHITE,2)
	g.gem(Vector3.ZERO,Vector3(0.007,0.014,0.007),Color.WHITE,2,5)
	return g.bake()

func _ready() -> void:
	_charge.emission_enabled = true
	_charge.albedo_color = Color.BLACK
	_charge.emission_energy_multiplier = 4
	var bracer := _bracer()
	var fingers := []
	for j in 5:
		fingers.append(_finger([0.079,0.088,0.082,0.066,0.068][j],j==4))
	var wheel := _wheel()
	for i in 2:
		var base := Node3D.new()
		add_child(base)
		_hands.append(base)
		var glove := F.mount(base,bracer,_charge,false)
		glove.scale.x = 2*i-1
		for j in 5:
			var digit := F.mount(glove,fingers[j],_charge,false)
			digit.position = Vector3((j-1.5)*0.022,0.085-0.003*abs(j-1),0.001)
			if j==4:
				digit.position = Vector3(-0.03,0.034,0.008)
			_digits.append(digit)
		_wheels.append(F.mount(glove,wheel,_charge,false))
	animate(0,0,false,false,0)

func fire() -> void:
	_active = 1-_active
	_cast = 0.0

func animate(dt: float,speed: float,air: bool,slide: bool,kind: int) -> void:
	_charge.emission = ELEMENTS[clampi(kind,0,3)]
	_clock += dt
	_stride += dt*clampf(speed*1.4,0,16)
	_cast = minf(1,_cast+dt*2.8)
	var w := 1-exp(-12*dt)
	_glide = lerpf(_glide,float(air),w)
	_duck = lerpf(_duck,float(slide),w)
	_run = lerpf(_run,minf(1,speed/9)*(1-_glide)*(1-_duck),w)
	for i in 2:
		var s := float(2*i-1)
		var push := sin(pow(_cast,0.57)*PI) if i==_active else 0.0
		var bob := sin(_stride)*_run*s
		var curl := 0.4-0.52*push+0.09*sin(_clock*2+s)+0.16*_run
		var base := _hands[i]
		base.position = Vector3(s*(0.34+0.012*bob+0.044*_glide-0.063*push),
			-0.263+0.012*bob+0.005*sin(_clock*2.5+s)+0.045*push-0.025*_duck,
			-0.324+0.025*bob-0.15*push+0.018*_run)
		base.basis = Basis(Vector3.BACK,s*(-0.36+0.24*push+0.16*_glide))*Basis(Vector3.UP,s*0.51)*Basis(Vector3.RIGHT,-1.28+0.07*bob-0.27*push)
		for j in 5:
			var d := _digits[i*5+j]
			d.rotation = Vector3(curl+0.075*j,0,(1.5-j)*(0.17+0.12*push))
			if j==4:
				d.rotation = Vector3(0.65+0.18*curl,0.45,1.08)
		var rune := _wheels[i]
		rune.position = Vector3(-0.043,0.074,0.105+0.017*push+0.006*sin(_clock*3))
		rune.rotation = Vector3(1.22,-0.35,_clock*1.6+push*1.2)
		rune.scale = Vector3.ONE*(0.75+push*0.64)
