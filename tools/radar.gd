extends SceneTree
## Exercises local bearings, capped wing aggregation and live contacts.
var g
var errors := 0

func _initialize():
	run.call_deferred()

func check(ok:bool,reason:String):
	if not ok:
		push_error(reason)
		errors += 1

func run():
	g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	g.career.carrier = true
	g.launch(false)
	var radar = g.radar
	check(radar.index==0,"default range")
	for i in 128:
		var a := Node3D.new()
		g.fleet.add_child(a)
		a.position = g.p.position+Vector3.FORWARD.rotated(Vector3.UP,i*.05)*100.
		g.friends.append(a)
	g.encounter.raider = g.foes.back()
	g.hud.queue_redraw()
	await process_frame
	await process_frame
	var c:Vector2 = radar._center
	check(c!=Vector2.ZERO,"scope did not render")
	check(radar._project(Vector3.FORWARD*200).y<c.y,"forward bearing")
	check(radar._project(Vector3.RIGHT*200).x>c.x,"right bearing")
	check(is_equal_approx(radar._project(Vector3.BACK*900).distance_to(c),radar._radius-2.),"edge clamp")
	var total := 0
	for n in radar._counts: total += n
	check(total==radar.ALLY_LIMIT,"sample large wing")
	g.p.rotate_y(PI*.5)
	g.target = g.encounter.raider
	for i in 4:
		g.touch_key(KEY_M)
		check(radar.index==(i+1)%4,"range cycle")
		g.hud.queue_redraw()
		await process_frame
	check((radar._local*(g.p.position-g.p.basis.z*10.)).is_equal_approx(Vector3.FORWARD*10.),"rotated frame")
	if errors==0: print("STARFALL_RADAR_PASS")
	quit(1 if errors else 0)
