extends SceneTree
## Run with --headless --script tools/fleet_profile.gd. Measures only tick(),
## including ally animation and firing calls, excluding rendering and enemy AI.
const DT := 1./120.
const WARMUP := 120
const SAMPLES := 1200

func _initialize():
	call_deferred("run")

func sample(g,count:int,formation:int):
	g.career.roster.clear()
	for i in count:
		var member: Dictionary = g.career.wing(i%5)
		member.chip = i%5
		g.career.roster.append(member)
	g.launch(false,true)
	var wing = g.squadron
	wing.formation = formation
	# Fixed target and crossing shots keep the number of contacts constant.
	for f in g.foes:
		f.hp = 1000000.
	for i in 16:
		g.shots.append({"bomb":false,"pos":Vector3(45+i*4,0,-48),"v":Vector3.BACK*325})
	var samples := PackedInt64Array()
	var total := 0
	for i in WARMUP+SAMPLES:
		g.time += DT
		g.p.position.x = 28.*sin(g.time*1.7)
		g.p.v = Vector3.RIGHT*47.6*cos(g.time*1.7)
		var start := Time.get_ticks_usec()
		wing.tick(g,DT)
		var duration := Time.get_ticks_usec()-start
		if i>=WARMUP:
			samples.append(duration)
			total += duration
	samples.sort()
	var damage := 0.
	for f in g.foes:
		damage += 1000000.-f.hp
	print("%3d %-6s  us/tick  mean %.1f  median %d  p99 %d  damage %.2f  points %d" %
		[count,wing.formation_name(),float(total)/SAMPLES,samples[SAMPLES/2],samples[floori(.99*SAMPLES)],damage,g.points])

func run():
	var g = load("res://main.tscn").instantiate()
	g.practice = true
	root.add_child(g)
	g.set_physics_process(false)
	await physics_frame
	for count in [24,120]:
		for formation in 3:
			sample(g,count,formation)
			await process_frame
	g.finish(0)
