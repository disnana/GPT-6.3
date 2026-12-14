extends SceneTree
## Launch with --script tools/touch.gd. Add -- --capture to save viewport images.
var g
var errors := 0
var bounds:Rect2

func _initialize():
	run.call_deferred()

func verify(valid:bool,reason:String):
	if valid: return
	push_error(reason)
	errors += 1

func frame(label:String):
	if "--capture" not in OS.get_cmdline_user_args(): return
	await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_png("user://"+label+".png")

func finger(id:int,point:Vector2,pressed:bool):
	var e := InputEventScreenTouch.new()
	e.index = id
	e.position = point
	e.pressed = pressed
	root.push_input(e,true)

func tap(point:Vector2,id:=0):
	finger(id,point,true)
	finger(id,point,false)

func action(k:Key):
	var list:Array = g.menu_pad.buttons(g)
	for i in list.size():
		if list[i][1]==k:
			tap(g.menu_pad.button_rect(bounds,list.size(),i).get_center())
			return
	verify(false,"missing menu action "+str(k))

func button(name:String)->Vector2:
	return g.pad._buttons[name].get_center()

func run():
	g = load("res://main.tscn").instantiate()
	g.mobile = true
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	await process_frame
	bounds = g.safe_rect()
	print("Touch viewport ",bounds)
	await frame("touch-title")
	action(KEY_F2)
	verify(g.mode=="settings" and g.settings.handheld,"touch settings")
	await frame("touch-settings")
	action(KEY_F3)
	verify(not g.lang.japanese,"English toggle")
	action(KEY_F3)
	verify(g.lang.japanese,"Japanese toggle")
	action(KEY_ESCAPE)
	action(KEY_K)
	action(KEY_DOWN)
	await frame("touch-contract")
	action(KEY_ENTER)
	verify(g.contract==1,"sign order")
	action(KEY_L)
	await frame("touch-roster")
	action(KEY_S)
	verify(g.career.active_count()==0,"stand down")
	action(KEY_D)
	verify(g.career.active_count()==2,"small crew")
	action(KEY_ESCAPE)
	action(KEY_O)
	g.career.cash = 500
	action(KEY_M)
	action(KEY_RIGHT)
	await frame("touch-market")
	action(KEY_ENTER)
	verify(g.mode=="play" and g.market.aboard==2,"depart with freight")
	g.pad._layout(bounds)
	tap(button("POWER"))
	verify(g.p.priority==g.p.DRIVE and g.p.RECHARGE[g.p.priority]>1.,"power to drive")
	for i in 3: tap(button("POWER"))
	verify(g.p.priority==g.p.BALANCED,"balanced power")
	tap(button("BURN R"))
	verify(g.p.v.x>240 and g.p.reserve<.66 and g.p.pivot==0,"side burn")
	tap(button("BURN L"))
	verify(g.p.v.x>240,"burn cooldown")
	finger(1,g.pad._pad+Vector2.UP*70,true)
	finger(2,button("FIRE"),true)
	var drag := InputEventScreenDrag.new()
	drag.index = 2
	drag.position = button("FIRE")+Vector2.LEFT*64
	root.push_input(drag,true)
	verify(g.pad.axes.z>.8 and g.pad.steer.x<-.8 and g.pad.fire,"simultaneous thrust, turn and fire")
	g._physics_process(1./120.)
	verify(g.heat>0,"live fire")
	finger(1,Vector2.ZERO,false)
	verify(g.pad.fire and g.pad.axes==Vector3.ZERO,"one finger released")
	tap(button("PAUSE"),3)
	verify(g.mode=="pause" and not g.pad.fire and g.pad.steer==Vector2.ZERO,"pause clears touches")
	finger(2,Vector2.ZERO,false)
	await frame("touch-pause")
	action(KEY_ESCAPE)
	for i in 206: g._physics_process(1./120.)
	await frame("touch-flight")
	tap(button("MORE"))
	tap(button("FORM"))
	verify(g.squadron.formation==1,"screen via panel")
	await frame("touch-panel")
	finger(3,button("HAVEN"),true)
	for i in 2000:
		g._physics_process(1./120.)
		if not g.market.aboard: break
	verify(g.market.port==1 and g.career.cash>=584,"touch delivery")
	finger(3,Vector2.ZERO,false)
	tap(button("CLOSE"))
	await frame("touch-delivery")
	tap(button("VIEW"))
	verify(g.p.view_id==1 and g.p.cockpit.visible,"cockpit")
	await frame("touch-cockpit")
	g._notification(Node.NOTIFICATION_APPLICATION_PAUSED)
	verify(g.mode=="pause","background suspends")
	if not errors: print("STARFALL_TOUCH_PASS")
	g.finish(1 if errors else 0)
