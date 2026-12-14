extends SceneTree
var errors := 0
var g
func _initialize(): run.call_deferred()
func check(ok:bool,msg:String):
	if not ok:
		errors += 1
		push_error(msg)

func run():
	g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	var lang = g.lang
	check(lang.local("GENERATOR")=="ジェネレーター","Japanese default")
	check(lang.local("CONTRACT BOARD")!="CONTRACT BOARD","contracts")
	check(lang.local("H   HYPER    /    BRAKING").contains("制動"),"dynamic status")
	g.touch_key(KEY_F3)
	check(lang.local("GENERATOR")=="GENERATOR","English")
	g.touch_key(KEY_F3)
	for word in lang.words.values():
		for i in word.length():
			var ch:int = word.unicode_at(i)
			if ch>0x3000: check(g.hud.JP.has_char(ch),"missing character "+word[i])
	g.touch_key(KEY_H)
	g.touch_key(KEY_UP)
	g.touch_key(KEY_ENTER)
	var r = g.reactor
	check(r.rank==0 and g.career.cash==0,"insufficient credits")
	g.career.cash = 2000
	for i in 4: g.touch_key(KEY_ENTER)
	check(r.rank==3 and g.career.cash==300,"upgrade cap")
	g.touch_key(KEY_ESCAPE)
	g.touch_key(KEY_ENTER)
	g.touch_key(KEY_V)
	check(g.p.view_id==1 and g.p.cockpit.visible,"cockpit")
	g.touch_key(KEY_ESCAPE)
	g.touch_key(KEY_M)
	check(g.p.view_id==0 and g.p.craft.visible,"title")
	g.touch_key(KEY_ENTER)
	check(g.p.view_id==1,"preferred camera restored")
	g.charge=0.
	g.touch_key(KEY_J)
	check(is_equal_approx(r.energy,60.) and is_equal_approx(g.charge,.45),"arc surge")
	g.touch_key(KEY_T)
	g.p.reserve=.1
	g.touch_key(KEY_J)
	check(is_equal_approx(g.p.reserve,.75) and is_equal_approx(r.energy,20.),"drive surge")
	g.touch_key(KEY_H)
	check(not g.drive.active(),"shared energy")
	r.tick(g,1.)
	check(r.energy==20.,"recharge delay")
	for i in 480: r.tick(g,1./120.)
	check(r.energy>=52. and r.energy<=54.,"upgraded output")
	g.touch_key(KEY_T)
	g.heat=1.
	g.jammed=true
	g.touch_key(KEY_J)
	check(g.heat==0 and not g.jammed,"purge")
	g.touch_key(KEY_T)
	g.shield=0
	r.energy=100
	g.touch_key(KEY_J)
	check(g.shield==35. and r.energy==60.,"shield surge")
	g.touch_key(KEY_D)
	g.touch_key(KEY_D)
	check(g.p.dash_cd>0 and g.p.v.x>240,"double tap")
	if errors==0: print("STARFALL_SYSTEMS_PASS")
	g.finish(1 if errors else 0)
