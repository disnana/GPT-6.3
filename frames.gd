extends "res://ship.gd"

# Alternative player hulls. Use the Meridian's section lofts and panel baker,
# but keep their mesh cache and articulated parts separate from squadron craft.
var model:int = 1
static var designs := {}
const WHITE = Color("f5f1dc")
const SUN = Color("ffcb6b")
const AUBERGINE = Color("261e40")
const ALLOY = Color("adc3d4")
var _sweep := 0.0
var _steer := 0.0

func _keel()->Mesh:
	var w:float = [1.,.77,1.46,1.23,.94][model]
	var h:float = [1.,.86,1.33,.67,1.05][model]
	var nose:float = [0.,-6.9,-5.1,-6.1,-6.4][model]
	var tip:float = .57 if model==2 else .055
	frame = Transform3D(Basis.from_scale(Vector3(w,h,1)),Vector3.ZERO)
	skin([[nose,tip,tip*.54],[-2.1,.84,.55],[.43,1,.64],[3.75,.7,.39]],DARK)
	skin([[nose+.02,tip+.03,tip*.55],[nose+1.1,tip+.23,tip*.5+.15]],accent)
	skin([[nose+1.14,tip+.23,tip*.5+.15],[-2,.89,.57],[.32,1.02,.67]],hull)
	skin([[.45,1.03,.67],[2.95,.84,.53],[3.62,.68,.42]],hull)
	# Segmented rear heat exchanger, with a service beacon in its collar.
	if model!=3:
		skin([[3.74,.62,.34],[3.81,.57,.31]],RAIL,0)
		skin([[3.81,.52,.27],[3.84,.48,.24]],DARK,0)
		for j in 5:
			var y := (j-2)*.072
			var span := .42-.058*absf(j-2)
			rod(Vector3(-span,y,3.85),Vector3(span,y,3.85),.022,METAL if j!=2 else plasma,0 if j!=2 else 2,5)
	frame.origin.y = .39*h
	var glass_color:Color = [GLASS,Color("064761"),Color("703417"),Color("522c86"),Color("8e3518")][model]
	skin([[-4,.04,.04],[-2,.58,.62],[-.65,.55,.65],[.49,.31,.24]],glass_color,3,12)
	for j in 3:
		var z := -1.94+.59*j
		skin([[z,.59,.672],[z+.036,.59,.672]],accent,0,12)
	skin([[-.54,.58,.66],[-.08,.52,.61],[1.14,.49,.33],[3.97,.19,.034]],accent)
	frame = Transform3D.IDENTITY
	for s in [-1.,1.]:
		rod(Vector3(.46*s*w,.49*h,-2),Vector3(.58*s*w,.47*h,2.47),.065,RAIL)
		rod(Vector3(.47*s*w,.53*h,-1),Vector3(.55*s*w,.52*h,2.15),.016,plasma,2,5)
	for i in 9:
		var z := .76+i*.204
		var y := h*(.83-.027*i)
		rod(Vector3(-.28*w,y,z),Vector3(.28*w,y,z),.067,RAIL,0,6)
		rod(Vector3(-.19*w,y+.047,z),Vector3(.19*w,y+.047,z),.021,plasma,2,4)
	match model:
		1:
			frame = Transform3D(Basis(Vector3.BACK,PI*.5),Vector3(0,.39,0))
			panel(Vector4(0,0,2.1,1.99),Vector4(1.16,0,3.53,.54),.058,hull)
			panel(Vector4(1.16,0,3.53,.54),Vector4(1.35,0,3.84,.43),.064,accent)
			panel(Vector4(.42,0,2.73,.18),Vector4(1.16,0,3.51,.082),.071,WHITE)
		2:
			for j in 3:
				frame.origin = Vector3(0,.44,j*1.26)
				skin([[-.55,1.12,.28],[-.35,1.18,.56],[.48,1.18,.53],[.58,.98,.32]],hull)
				skin([[.32,1.19,.55],[.4,1.19,.55]],accent)
		3:
			skin([[1.31,.9,.35],[3.37,1.05,.18],[4.88,.01,.018]],accent,0,4)
			rod(Vector3(0,.21,3.34),Vector3(0,0,4.88),.028,plasma,2)
		4:
			for i in 12:
				var a := TAU*i/12
				var p := Vector3.UP.rotated(Vector3.BACK,a)
				var q := p.rotated(Vector3.BACK,TAU/12)
				var o := Vector3(0,.49,3.3)
				rod(o+p*.68,o+q*.68,.038,SUN,0,6)
				rod(o+p*.58,o+p*(.95 if i%3==0 else .73),.024,plasma,2,5)
	frame = Transform3D.IDENTITY
	return bake()

func _turbine():
	frame = Transform3D(Basis.from_scale(Vector3(1.36,1.18,1) if model==2 else Vector3.ONE),Vector3(1.4,0,0))
	skin([[-3.05,.31,.27],[-.76,.53,.48],[2.51,.55,.54],[4.07,.43,.43]],DARK,0,12)
	skin([[-2.98,.32,.29],[-1.36,.59,.52],[.89,.59,.54]],hull,1,12)
	skin([[-1.21,.6,.53],[-.98,.6,.53]],accent,1,12)
	skin([[.95,.60,.56],[1.24,.6,.56],[2.58,.54,.54]],accent,1,12)
	for j in 12:
		var u := Vector3.UP.rotated(Vector3.BACK,TAU*j/12)
		rod(u*.51+Vector3.BACK*2.54,u*.47+Vector3.BACK*3.33,.055,BRASS if j%3==0 else RAIL,0,5)
		rod(u*.52+Vector3.BACK*3.54,u*.45+Vector3.BACK*4.08,.067,hull if j%2 else METAL,0,5)
	for i in 3:
		var z := 2.72+i*.245
		skin([[z,.56,.56],[z+.08,.56,.56]],RAIL if i<2 else plasma,0 if i<2 else 2,12)
	skin([[3.36,.61,.61],[3.58,.58,.58]],METAL,0,12)
	skin([[4.05,.4,.4],[4.11,.39,.39]],plasma,2,16)
	skin([[4.11,.25,.25],[4.13,.24,.24]],WHITE,2,16)
	frame = Transform3D.IDENTITY

func _swift():
	panel(Vector4(.43,0,-.3,2.45),Vector4(4.71,.31,4.15,.17),.108,DARK)
	panel(Vector4(.53,0,-.52,2.04),Vector4(3.58,.23,2.84,.68),.144,hull)
	panel(Vector4(3.62,.24,2.91,.66),Vector4(4.6,.31,4.07,.22),.123,WHITE)
	panel(Vector4(1.84,.08,1.24,.25),Vector4(3.56,.23,3.22,.09),.158,WHITE)
	panel(Vector4(.54,0,-3.72,.56),Vector4(2.78,.15,-1.69,.08),.074,accent)
	for j in 3:
		var x := 2.36+.33*j
		var z := 1.65+.28*j
		rod(Vector3(x,.297,z),Vector3(x+.18,.305,z+.46),.032,RAIL)
	frame = Transform3D(Basis(Vector3.BACK,1.13),Vector3(4.37,.25,3.77))
	panel(Vector4(0,0,0,.47),Vector4(.91,0,.78,.09),.052,hull)
	rod(Vector3(0,0,.46),Vector3(.91,0,.87),.028,plasma,2)
	frame = Transform3D.IDENTITY

func _bastion():
	panel(Vector4(.71,0,0,2.76),Vector4(5.13,0,1.12,1.48),.24,RAIL)
	for i in 3:
		var x := 2.13+.89*i
		var z := -.26+.35*i
		panel(Vector4(x,0,z,2.33-.27*i),Vector4(x+.83,0,z+.19,2.1-.27*i),.43,hull)
		panel(Vector4(x,0,z+1.13,.18),Vector4(x+.84,0,z+1.31,.18),.445,accent)
		for j in 4:
			var p := Vector3(x+.15,.45,z-.87+.25*j)
			rod(p,p+Vector3(.57,0,.13),.061,DARK,0,4)
	frame.origin = Vector3(4.78,0,.25)
	skin([[-3.62,.15,.16],[-1.73,.6,.58],[2.6,.53,.53],[2.94,.28,.32]],DARK,0,8)
	skin([[-1.83,.58,.52],[-1.22,.72,.6],[1.38,.72,.6]],hull)
	skin([[1.51,.74,.61],[1.94,.72,.61],[2.58,.55,.55]],METAL,0)
	skin([[2.91,.24,.24],[2.97,.24,.24]],plasma,2)
	frame = Transform3D(Basis(Vector3.BACK,1.32),Vector3(2.44,.32,.27))
	panel(Vector4(0,0,1.53,1.43),Vector4(1.29,0,2.42,.45),.126,hull)
	panel(Vector4(1.29,0,2.42,.45),Vector4(1.48,0,2.54,.4),.13,accent)
	frame = Transform3D.IDENTITY

func _mirage():
	panel(Vector4(.48,0,1.1,2.86),Vector4(4.63,.28,-.09,1.64),.146,hull)
	panel(Vector4(2.06,.06,2.01,1.07),Vector4(4.9,.34,.53,.41),.17,accent)
	panel(Vector4(3.68,.21,-.42,1.85),Vector4(5.45,.56,-4.33,.075),.17,hull)
	panel(Vector4(2.01,.107,1.93,.46),Vector4(3.89,.33,-.81,.11),.169,DARK)
	for i in 3:
		var p := Vector3(2.08,.28,2.75-.28*i)
		rod(p,p+Vector3(1.45,.15,-1.03),.024,plasma,2,4)
	rod(Vector3(4.62,.29,-1.12),Vector3(5.45,.56,-4.33),.04,plasma,2)
	frame = Transform3D(Basis(Vector3.BACK,.64),Vector3(1.08,.18,1.56))
	panel(Vector4(0,0,0,1.65),Vector4(1.92,0,1.92,.035),.085,AUBERGINE)
	rod(Vector3(0,0,1.69),Vector3(1.92,0,1.95),.023,plasma,2)
	frame = Transform3D.IDENTITY

func _helios():
	panel(Vector4(.5,0,-.28,2.09),Vector4(5.16,0,3.52,.125),.114,hull)
	panel(Vector4(1.18,0,.16,1.65),Vector4(4.86,0,3.27,.18),.127,accent)
	for j in 7:
		var x := 1.48+.46*j
		var z := .4+.38*j
		var w := 1.32-.19*j
		panel(Vector4(x,0,z,w),Vector4(x+.406,0,z+.35,w-.14),.139,Color("8d2027"),0)
		rod(Vector3(x,.15,z-w*.74),Vector3(x,.15,z+w*.77),.016,SUN)
	rod(Vector3(1.63,0,2.1),Vector3(5.16,0,3.64),.035,plasma,2)
	rod(Vector3(4.75,0,3.32),Vector3(5.58,0,4.18),.064,SUN)
	rod(Vector3(5.58,0,4.18),Vector3(5.76,0,4.34),.046,plasma,2)

func _ready():
	hull = [WHITE,Color("ff6814"),Color("2654a9"),Color("392359"),Color("efb13f")][model]
	accent = [WHITE,WHITE,ALLOY,Color("663799"),Color("b12721")][model]
	plasma = [WHITE,Color("40dbff"),Color("ff8431"),Color("e351ff"),Color("ffb733")][model]
	if not designs.has(model):
		var keel := _keel()
		_turbine()
		var engine := bake()
		match model:
			1: _swift()
			2: _bastion()
			3: _mirage()
			4: _helios()
		designs[model] = [keel,engine,bake(),_jet()]
	var pieces:Array = designs[model]
	_part(self,pieces[0])
	for s in [-1,1]:
		var engine := _part(self,pieces[1])
		engine.scale.x = s
		var jet := _part(engine,pieces[3])
		jet.position = Vector3(1.4,0,4.1)
		if model==2: jet.scale = Vector3(1.36,1.18,1.)
		jets.append(jet)
		wings.append(_part(self,pieces[2]))
	if model==4:
		for i in 2: wings.append(_part(self,pieces[2]))
	fly(0,.5,0,false)

func fly(dt:float,throttle:float,bank:float,boost:bool):
	phase += dt
	_sweep = lerpf(_sweep,1. if boost else throttle*.4,1.-exp(-8*dt))
	_steer = lerpf(_steer,bank,1.-exp(-13*dt))
	var angle:float = [.0,.14,.038,.25,.095][model]
	for i in wings.size():
		var s := 2*(i%2)-1
		var incline := .012
		if model==4:
			incline = (.41-.18*_sweep) if i<2 else (-.22+.13*_sweep)
		wings[i].basis = Basis(Vector3.BACK,s*incline+.075*_steer)*Basis(Vector3.UP,-angle*s*_sweep)*Basis.from_scale(Vector3(s,1,1))
	for j in jets.size():
		jets[j].scale.z = (.51+throttle*1.12+1.56*_sweep)*(1.+.067*sin(phase*72+j*PI))
