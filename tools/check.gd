extends SceneTree
var g
var errors := 0

func _initialize():
	call_deferred("check_all")

func expect(valid:bool,reason:String):
	if not valid:
		errors += 1
		push_error(reason)

func key(k:Key):
	var e := InputEventKey.new()
	e.pressed = true
	e.keycode = k
	g._unhandled_input(e)

func check_all():
	g = load("res://main.tscn").instantiate()
	root.add_child(g)
	g.set_physics_process(false)
	await physics_frame
	expect(g.mode=="title","menu")
	key(KEY_2)
	key(KEY_ENTER)
	expect(g.sector==1 and g.mode=="play","launch")
	key(KEY_ESCAPE)
	g._physics_process(.1)
	expect(g.time==0,"pause")
	key(KEY_ESCAPE)
	key(KEY_X)
	var start:Vector3 = g.p.v
	for i in 63: g.p.step(1./120,Vector2.ZERO,Vector3.ZERO,0,false,true)
	expect(g.p.basis.z.z<-.99 and g.p.v.distance_to(start)<.1,"flip with momentum")
	key(KEY_V)
	g.p.view(.1)
	expect(g.p.cockpit.visible and not g.p.craft.visible,"cockpit")
	key(KEY_Z)
	expect(g.active_order>0 and g.order==1,"wing focus")
	g.skim(777,6)
	var initial:float = g.charge
	g.skim(777,6)
	expect(g.charge==initial and g.points==90,"skim cooldown")
	g.charge=1
	key(KEY_R)
	expect(is_equal_approx(g.charge,minf(1,g.kills*.09)) and g.banner=="ARC CASCADE","cascade")
	g.cargo=0
	g.mission(.01)
	expect(g.mode=="lost","escort failure")
	key(KEY_T)
	expect(g.cargo==100 and g.points==0,"restart")
	key(KEY_ESCAPE)
	key(KEY_M)
	key(KEY_E)
	expect(g.endless and g.mode=="play","endless")
	for f in g.foes.duplicate(): g.hit(f,1000)
	g.mission(.01)
	expect(g.round_no==2 and not g.foes.is_empty(),"reinforcements")
	var rock:Vector4 = g.belt.rocks[0]
	g.p.position = Vector3(rock.x+1,rock.y,rock.z)
	g.collide()
	expect(g.shield<60,"collision")
	key(KEY_ESCAPE)
	key(KEY_M)
	key(KEY_3)
	key(KEY_ENTER)
	g.p.position = g.capital.position
	g.collide()
	expect(g.p.position.z>g.capital.position.z+110,"closed tunnel")
	if not errors: print("STARFALL_INPUT_PASS")
	g.finish(1 if errors else 0)
