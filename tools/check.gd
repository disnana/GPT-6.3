extends SceneTree
# Exercise the input router and failure paths that the campaign bot cannot hit.
var game
var problems := 0

func check(ok:bool, label:String):
	if not ok:
		push_error(label)
		problems += 1

func key(code:Key):
	var e := InputEventKey.new()
	e.keycode = code
	e.pressed = true
	game._unhandled_input(e)

func _initialize():
	call_deferred("run")

func run():
	game = load("res://main.tscn").instantiate()
	root.add_child(game)
	game.set_physics_process(false)
	await physics_frame
	check(game.mode=="title","title")
	key(KEY_TAB)
	key(KEY_ENTER)
	check(game.maxhp==75 and game.recharge>0.9,"gale")
	key(KEY_ESCAPE)
	key(KEY_Q)
	key(KEY_TAB)
	key(KEY_ENTER)
	check(game.maxhp==135 and game.power>1,"bastion")
	key(KEY_ESCAPE)
	key(KEY_Q)
	key(KEY_TAB)
	key(KEY_ENTER)
	check(game.mode=="play" and game.foes.size()==4,"campaign")
	key(KEY_ESCAPE)
	game._physics_process(0.1)
	check(game.mode=="pause" and game.clock==0,"pause")
	key(KEY_ESCAPE)
	key(KEY_3)
	check(game.kind==2,"spell switch")
	var start:Vector3 = game.player.position
	var orb = game.fx.orb(4)
	game.add_child(orb)
	orb.position = game.cam.global_position
	game.bolts.append({"node":orb,"vel":Vector3.ZERO,"life":3,"altar":false})
	key(KEY_SHIFT)
	for i in 30: game._physics_process(1./120)
	check(game.bolts.is_empty() and game.score==120,"parry")
	check(game.lines.size()==1 and game.player.position.distance_to(start)>8,"dash")
	key(KEY_Q)
	check(game.lines.is_empty() and game.player.position.distance_to(start)<0.01,"recall")
	game.auto = true # Do not save test scores
	game.hp = 0
	game._physics_process(1./120)
	check(game.mode=="lose","death")
	game.auto = false
	key(KEY_R)
	check(game.hp==100 and game.score==0 and game.foes.size()==4,"retry")
	key(KEY_ESCAPE)
	key(KEY_Q)
	key(KEY_E)
	check(game.endless,"endless")
	game.wave=2
	game.next()
	game.auto = true
	game.bell=0
	game._physics_process(1./120)
	check(game.mode=="lose","objective failure")
	game.wave=4
	game.next()
	game.foes.clear()
	game._physics_process(1./120)
	check(game.mode=="choice","endless continues")
	game.upgrade(2)
	check(game.wave==5 and game.maxhp==135,"blessing")
	game.queue_free()
	await process_frame
	await process_frame
	OS.delay_msec(250)
	await process_frame
	if problems==0: print("VESPER_INPUT_PASS")
	quit(problems)
