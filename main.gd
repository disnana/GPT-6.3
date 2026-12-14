extends Node3D

const Enemy = preload("res://foe.gd")
const Gate = preload("res://gates.gd")
const Landscape = preload("res://world.gd")
const TITLES = ["FIRST LIGHT","THE HIGH ROAD","HOLD THE BELL","COUNTERPOINT","THE CONDUCTOR"]
const ROUTE = [Vector3(0,3,-3),Vector3(-10,6,-12),Vector3(-12,4,4),Vector3(4,8,10),Vector3(12,5,-4)]
const SPELLS = ["CINDER","RIME","VOLT"]
var valley = Landscape.new()
var player = preload("res://pilot.gd").new()
var cam:Camera3D
var sound = preload("res://sound.gd").new()
var fx = preload("res://fx.gd").new()
var hud = preload("res://hud.gd").new()
var mode := "title"
var foes := []
var bolts := []
var lines := []
var fields := []
var gate
var ring := 0
var bell := 100.0
var wave := 0
var endless := false
var score := 0
const ORDERS = ["DAWN","GALE","BASTION"]
const TRAITS = ["Balanced  /  100 HP","Fast dash recovery  /  75 HP","Heavy spells  /  135 HP  /  slow dash"]
var order := 0
var best := 0
var hp := 100.0
var maxhp := 100.0
var power := 1.0
var recharge := 0.55
var kind := 0
var cast_pending := false
var cd := 0.0
var hurt := 0.0
var hit := 0.0
var chain := 0
var chain_time := 0.0
var clock := 0.0
var elapsed := 0.0
var message := ""
var notice := 0.0
var sense := 0.002
var motion := 1.0
var volume := 0.85
var quality := 2
var settings := ConfigFile.new()
var args := OS.get_cmdline_user_args()
var testing := args.has("--test")
var filming := args.has("--trailer")
var bench := args.has("--benchmark")
var capture := args.has("--capture")
var auto := testing or filming or bench or capture
var frames := PackedFloat64Array()
var last := 0
var result := ""
var tick := 0
var storms := []
var trace := 0
var reactions := 0

func _ready():
	add_child(valley)
	add_child(preload("res://ruins.gd").new())
	add_child(fx)
	add_child(sound)
	add_child(player)
	cam = player.cam
	var layer := CanvasLayer.new()
	add_child(layer)
	layer.add_child(hud)
	hud.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	hud.g = self
	if not auto and not OS.get_cmdline_args().has("--script"):
		settings.load("user://settings.cfg")
		for k in ["best","sense","motion","volume","quality","order"]:
			set(k,settings.get_value("player",k,get(k)))
	apply_settings()
	if auto:
		begin(false)
		if testing: Engine.max_fps = 0
		if filming or capture:
			RenderingServer.directional_shadow_atlas_set_size(1024,true)
			Engine.physics_ticks_per_second = 60
			Engine.max_physics_steps_per_frame = 12
	if capture: snapshot()

func snapshot():
	for i in 6: await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png("user://capture.png")
	sound.queue_free()
	set_physics_process(false)
	await get_tree().process_frame
	OS.delay_msec(250)
	await get_tree().process_frame
	get_tree().quit()

func apply_settings():
	AudioServer.set_bus_volume_db(0,linear_to_db(volume))
	get_viewport().scaling_3d_scale = [0.65,0.82,1.0][quality]
	if not auto and not OS.get_cmdline_args().has("--script"):
		for k in ["best","sense","motion","volume","quality","order"]:
			settings.set_value("player",k,get(k))
		settings.save("user://settings.cfg")

func state(s:String):
	mode = s
	cast_pending = false
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED if s=="play" and not auto else Input.MOUSE_MODE_VISIBLE
	fx.process_mode = Node.PROCESS_MODE_DISABLED if s=="pause" else Node.PROCESS_MODE_INHERIT
	if s=="title":
		clear()
		player.reset()
		valley.season(0)
		sound.intensity(0)
	if s in ["win","lose"]:
		sound.play(s)
		best = maxi(best,score)
		apply_settings()

func _notification(what):
	if what == NOTIFICATION_APPLICATION_FOCUS_OUT and mode=="play" and not auto:
		state("pause")

func _unhandled_input(e):
	if auto: return
	if e is InputEventMouseMotion and mode=="play":
		player.rotate_y(-e.screen_relative.x*sense)
		cam.rotation.x = clampf(cam.rotation.x-e.screen_relative.y*sense,-1.49,1.49)
	if e is InputEventMouseButton and e.pressed and mode=="play":
		if e.button_index==MOUSE_BUTTON_WHEEL_UP: kind = (kind+1)%3
		if e.button_index==MOUSE_BUTTON_WHEEL_DOWN: kind = (kind+2)%3
		if e.button_index==MOUSE_BUTTON_RIGHT: player.blink()
		if e.button_index==MOUSE_BUTTON_LEFT: cast_pending = true
	if not e is InputEventKey or not e.pressed or e.echo: return
	var k = e.keycode
	if k==KEY_F11:
		var full = DisplayServer.window_get_mode()==DisplayServer.WINDOW_MODE_FULLSCREEN
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED if full else DisplayServer.WINDOW_MODE_FULLSCREEN)
	if k==KEY_F12: photo()
	if k==KEY_ESCAPE:
		if mode=="play": state("pause")
		elif mode=="pause": state("play")
		elif mode=="title": get_tree().quit()
		elif mode!="choice": state("title")
		return
	if mode in ["pause","title"]:
		match k:
			KEY_MINUS: sense = maxf(0.0005,sense-0.00025)
			KEY_EQUAL, KEY_PLUS: sense = minf(0.006,sense+0.00025)
			KEY_TAB:
				if mode=="title": order = (order+1)%3
			KEY_M: volume = 0.0 if volume>=0.99 else minf(1,volume+0.25)
			KEY_G: quality = (quality+1)%3
			KEY_V: motion = 1.0-motion
			KEY_Q:
				if mode=="pause": state("title")
		apply_settings()
	if mode=="title" and k in [KEY_ENTER,KEY_E]: begin(k==KEY_E)
	elif mode in ["win","lose","pause"] and k==KEY_R: begin(endless)
	elif mode=="choice" and k>=KEY_1 and k<=KEY_3: upgrade(k-KEY_1)
	elif mode=="play":
		match k:
			KEY_1,KEY_2,KEY_3: kind = k-KEY_1
			KEY_SPACE: player.buffer = 0.14
			KEY_CTRL,KEY_C: player.skid()
			KEY_SHIFT: player.blink()
			KEY_Q: recall()

func recall():
	if lines.is_empty() or player.dash>0: return
	var line = lines.pop_back()
	if is_instance_valid(line.node): line.node.queue_free()
	var dest:Vector3 = line.origin
	fx.cast(cam.global_position,line.a,3)
	player.position = dest
	player.velocity = Vector3.UP*6
	player.slide = 0
	hurt = maxf(hurt,0.19)
	sound.play("dash")
	say("RECALL")

func photo():
	hud.hide()
	await RenderingServer.frame_post_draw
	var path = "user://Vesper-%s.png"%Time.get_unix_time_from_system()
	get_viewport().get_texture().get_image().save_png(path)
	hud.show()
	say("PHOTO SAVED")

func say(s:String):
	message = s
	notice = 1.55

func clear():
	for group in [foes,bolts,fields,lines,storms]:
		for item in group:
			if is_instance_valid(item.node): item.node.queue_free()
		group.clear()
	if is_instance_valid(gate): gate.queue_free()
	gate = null
	for n in fx.get_children(): n.queue_free()

func begin(survival:bool):
	endless = survival
	maxhp = [100,75,135][order]
	hp = maxhp
	score = 0
	chain = 0
	chain_time = 0
	kind = 0
	wave = 0
	elapsed = 0
	power = [1.0,0.95,1.16][order]
	recharge = [0.55,0.94,0.34][order]
	next()

func next():
	valley.season(wave)
	reactions = 0
	clear()
	player.reset()
	clock = 0
	hurt = 0
	hit = 0
	cd = 0
	ring = 0
	bell = 100
	notice = 0
	state("play")
	if wave==1: portal()
	if wave==2:
		gate = Gate.new()
		gate.shrine = true
		add_child(gate)
		gate.position = Vector3(0,2,0)
	var count := mini(4+wave*2,16)
	for i in count:
		var a = (i-(count-1)*0.5)*minf(0.57,TAU/count) + (wave*0.83 if wave>4 else 0.0)
		var pos := Vector3(sin(a)*15,3.2+sin(i*4.0)*1.7,-cos(a)*15)
		var type := i%mini(wave+1,3)
		if wave>=4 and i==0:
			type = 3
			pos = Vector3(0,7,-13)
		spawn(pos,type,i)

func portal():
	if is_instance_valid(gate): gate.queue_free()
	gate = null
	if ring>=ROUTE.size(): return
	gate = Gate.new()
	add_child(gate)
	gate.position = ROUTE[ring]
	gate.look_at(player.position+Vector3.UP)

func spawn(pos:Vector3,type:int,id:int):
	var n = Enemy.new()
	n.kind = type
	add_child(n)
	n.position = pos
	if type==3: n.scale = Vector3.ONE*2.3
	var life = [62,90,115,830][type]*(1+wave*0.08)
	foes.append({"node":n,"hp":life,"max":life,"kind":type,"time":1.6+id*0.34,"seed":id,"mark":-1,"storm":3.1,"age":0.0,"stun":0.0,"aim":Vector3.ZERO})

func upgrade(index:int):
	match index:
		0: power += 0.24
		1: recharge += 0.32
		2: maxhp += 35
	hp = minf(maxhp,hp+40+(35 if index==2 else 0))
	wave += 1
	sound.play("upgrade")
	next()

func wall(a:Vector3,b:Vector3)->Vector3:
	var q = PhysicsRayQueryParameters3D.create(a,b,1,[player.get_rid()])
	var r = get_world_3d().direct_space_state.intersect_ray(q)
	return r.get("position",b)

func echo(a:Vector3,b:Vector3):
	if a.distance_to(b)<1: return
	lines.append({"origin":player.departure,"a":a,"b":b,"life":4.2,"node":fx.echo(a,b,4.2)})

func damage(f:Dictionary,amount:float):
	if f.hp<=0: return
	f.hp -= amount*power
	hit = 0.15
	if f.hp<=0:
		var p:Vector3 = f.node.position
		fx.burst(p,3,2.3)
		sound.play("kill")
		chain = mini(chain+1,10)
		chain_time = 3
		score += 100*chain
		hp = minf(maxhp,hp+4)
		player.charge = minf(2,player.charge+0.25)
		f.node.queue_free()
		foes.erase(f)

func area(p:Vector3,r:float,amount:float,k:int):
	fx.burst(p,k,r*0.6)
	for f in foes.duplicate():
		if p.distance_to(f.node.position)<r:
			damage(f,amount)
			if k==1: f.stun = 1.25

func cast():
	if cd>0: return
	cd = [0.26,0.38,0.145][kind]
	var a := cam.global_position
	var dir := -cam.global_basis.z
	var b := wall(a,a+dir*115)
	var target = null
	var closest := a.distance_to(b)
	for f in foes:
		var off:Vector3 = f.node.position-a
		var t := off.dot(dir)
		if t<0 or t>closest: continue
		if (off-dir*t).length() < (2.8 if f.kind==3 else 1.05)+t*0.019:
			closest = t
			target = f
			b = f.node.position
	player.hands.fire()
	player.kick = 2.6*motion
	sound.play("cast",kind)
	fx.cast(a+cam.global_basis*Vector3(.32,-.2,-.6),b,kind)
	for l in lines.duplicate():
		var pair := Geometry3D.get_closest_points_between_segments(a+dir*1.6,b,l.a,l.b)
		if pair[0].distance_to(pair[1])<1.1:
			say("RESONANCE   +250")
			score += 250
			trace += 1
			sound.play("combo")
			for j in 5:
				area(l.a.lerp(l.b,j/4.0),4.5,36,kind)
			lines.erase(l)
			if is_instance_valid(l.node): l.node.queue_free()
			player.charge = minf(2,player.charge+0.5)
	if target!=null and target.hp>0:
		var old:int = target.mark
		target.mark = kind
		target.age = 3.2
		sound.play("impact",kind)
		if kind==1: target.stun = 0.84
		if old>=0 and old!=kind:
			reactions += 1
			score += 75
			sound.play("combo")
			target.mark = -1
			match old+kind:
				1:
					say("STEAM VAULT")
					if player.position.distance_to(b)<12: player.velocity.y = 17
					area(b,6,70,3)
				2:
					say("SOLAR FLARE")
					area(b,8,83,0)
				3:
					say("SHATTER CHAIN")
					var last_pos := b
					for other in foes.duplicate():
						if last_pos.distance_to(other.node.position)<14:
							fx.cast(last_pos,other.node.position,2)
							last_pos = other.node.position
							other.stun = 1.5
							damage(other,54)
		damage(target,[37,23,16][kind])
		if kind==0: area(b,3,8,0)
	elif a.distance_to(b)<85 and target==null:
		for field in fields.duplicate():
			if field.pos.distance_to(b)<4.5 and kind!=field.kind:
				area(b,7,75,3)
				if player.position.distance_to(b)<7: player.velocity.y = 17
				field.life = 0
				say("UPDRAFT")
				sound.play("combo")
				return
		if fields.size()<10:
			fx.field(b,kind,3.0)
			fields.append({"node":null,"pos":b,"kind":kind,"life":3.0,"pulse":0.0})

func enemies(dt:float):
	for f in foes:
		var n:Node3D = f.node
		f.age -= dt
		if f.age<=0: f.mark = -1
		f.stun -= dt
		if f.kind==3:
			f.storm -= dt
			if f.storm<=0:
				f.storm = 4.5 if f.hp>f.max*0.5 else 2.7
				var spot:Vector3 = player.position
				spot.y = Landscape.height(spot.x,spot.z)
				fx.field(spot,4,1.6)
				storms.append({"node":null,"pos":spot,"life":1.5})
				say("ECLIPSE   /   MOVE")
			if f.stun>0.21: f.stun=0.21
		if f.stun>0: continue
		var altar:bool = wave==2 and f.seed%2==0
		var goal:Vector3 = gate.position if altar else cam.global_position
		var toward := goal-n.position
		var dir := toward.normalized()
		var side := dir.cross(Vector3.UP)
		var step:Vector3 = dir*clampf(toward.length()-[11,5,17,14][f.kind],-4,3.5+f.kind)
		step += side*sin(clock*0.9+f.seed)*3
		step.y += sin(clock*2+f.seed)*0.7
		var next_pos := n.position+step*dt
		next_pos.y = maxf(next_pos.y,Landscape.height(next_pos.x,next_pos.z)+2.1+(2 if f.kind==3 else 0))
		if f.time>0.52:
			if Vector2(next_pos.x,next_pos.z).length()>16 and wall(n.position,next_pos).distance_squared_to(next_pos)>0.0000001:
				next_pos = n.position+Vector3.UP*dt*6
			n.position = next_pos
		if side.length_squared()>0.001: n.look_at(goal)
		f.time -= dt
		if f.time<=0.52 and f.aim==Vector3.ZERO:
			f.aim = goal
			fx.cast(n.position,n.position+dir*1.6,4)
		if f.time<=0:
			var fan:int = [0,0,1,3][f.kind]
			for i in range(-fan,fan+1):
				var o = fx.orb(4)
				add_child(o)
				o.position = n.position
				var v:Vector3 = (f.aim-n.position).normalized().rotated(Vector3.UP,i*0.16)
				bolts.append({"node":o,"vel":v*(12+f.kind*2),"life":4.0,"altar":altar})
			f.aim = Vector3.ZERO
			f.time = maxf(1.25,[3.25,2.65,4.2,1.9][f.kind]-wave*0.055)
			if n.position.distance_to(cam.global_position)<24: sound.play("enemy")
	for b in bolts.duplicate():
		var p:Vector3 = b.node.position
		var dest:Vector3 = p+b.vel*dt
		b.node.position = dest
		b.life -= dt
		if player.dash>0 and dest.distance_to(cam.global_position)<2.25 and not foes.is_empty():
			var nearest = foes[0]
			for defender in foes:
				if defender.node.position.distance_squared_to(dest)<nearest.node.position.distance_squared_to(dest):
					nearest = defender
			fx.cast(dest,nearest.node.position,3)
			sound.play("combo")
			damage(nearest,50)
			score += 120
			say("PARRY   +120")
			b.life = 0
		elif b.altar and dest.distance_to(gate.position)<1.25:
			bell -= 5
			b.life = 0
			fx.burst(dest,4,1.2)
		elif dest.distance_to(player.position+Vector3.UP*cam.position.y*0.75)<0.91:
			if player.dash<=0 and hurt<=0:
				hp -= 9
				hurt = 0.45
				sound.play("hurt")
			b.life = 0
		elif wall(p,dest).distance_squared_to(dest)>0.000001: b.life = 0
		if b.life<=0:
			b.node.queue_free()
			bolts.erase(b)

func process_fields(dt:float):
	for storm in storms.duplicate():
		storm.life -= dt
		if storm.life<=0:
			fx.cast(storm.pos+Vector3.UP*36,storm.pos,4)
			fx.burst(storm.pos,4,4)
			sound.play("impact",0)
			var off:Vector3 = player.position-storm.pos
			if Vector2(off.x,off.z).length()<4 and player.dash<=0 and hurt<=0:
				hp-=22
				hurt=0.45
				sound.play("hurt")
			storms.erase(storm)
	for l in lines.duplicate():
		l.life -= dt
		if l.life<=0: lines.erase(l)
	for field in fields.duplicate():
		field.life -= dt
		field.pulse -= dt
		if field.pulse<=0:
			field.pulse = 0.48
			for f in foes.duplicate():
				if f.node.position.distance_to(field.pos)<5:
					f.mark = field.kind
					f.age = 2.0
					damage(f,10)
		if field.life<=0: fields.erase(field)

func _physics_process(dt):
	if mode!="play": return
	cd -= dt
	hit -= dt
	hurt -= dt
	notice -= dt
	chain_time -= dt
	if chain_time<=0: chain = 0
	clock += dt
	elapsed += dt
	tick += 1
	if testing or filming or capture or bench: direct(dt)
	else:
		var move = Vector2(int(Input.is_physical_key_pressed(KEY_D))-int(Input.is_physical_key_pressed(KEY_A)),int(Input.is_physical_key_pressed(KEY_S))-int(Input.is_physical_key_pressed(KEY_W)))
		player.step(dt,move,Input.is_key_pressed(KEY_SPACE))
		if cast_pending or Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT): cast()
		cast_pending = false
	enemies(dt)
	process_fields(dt)
	sound.intensity(minf(1,0.21+wave*0.13+chain*0.075))
	if wave==1 and is_instance_valid(gate) and cam.global_position.distance_to(gate.position)<2.65:
		ring += 1
		sound.play("upgrade")
		score += 350
		player.charge = 2
		player.mana = 1
		portal()
	if hp<=0 or bell<=0:
		state("lose")
	elif foes.is_empty() and not (wave==1 and ring<ROUTE.size()):
		if wave==3 and reactions<3:
			spawn(Vector3(0,4,-9),2,1)
			say("SWITCH SPELLS ON HIT")
		elif not filming and not bench:
			score += maxi(0,1000-int(clock*12))
			state("win" if wave==4 and not endless else "choice")

func face(pos:Vector3):
	var v := (pos-cam.global_position).normalized()
	player.rotation.y = atan2(-v.x,-v.z)
	cam.rotation.x = asin(clampf(v.y,-1,1))

func direct(dt:float):
	if testing:
		if tick==10: player.skid()
		if tick==36: player.buffer = 0.14
		if tick==62: player.blink()
		player.step(dt,Vector2(0,-1) if tick<80 else Vector2.ZERO,false)
		if tick<102: return
		if tick==102 and not lines.is_empty():
			face(lines[0].a)
			cast()
		if wave==1 and is_instance_valid(gate):
			face(gate.position)
			player.velocity = Vector3.ZERO
			player.floor_snap_length = 0
			player.position += (gate.position-cam.global_position).limit_length(18*dt)
		if not foes.is_empty() and cd<=0:
			face(foes[0].node.position)
			kind = (kind+1)%3
			cast()
		return
	if capture:
		player.step(dt,Vector2.ZERO,false)
		return
	if filming:
		cinema(dt)
		return
	var stage := int(elapsed/8.0)
	if stage!=wave and stage<=4:
		wave = stage
		next()
	hp = 100
	bell = 100
	player.rotation.y = clock*0.79
	cam.rotation.x = 0.14*sin(clock*1.5)
	if tick%300==1: player.blink()
	if tick%200==0: player.buffer = 0.14
	player.step(dt,Vector2(1,0),tick%200<45)
	kind = int(clock*1.5)%3
	cast()

func cinema(dt:float):
	var t := elapsed
	if t<3.0:
		player.hands.hide()
		player.position = Vector3(-15+5*t,9-t*2,30-t*5)
		face(Vector3(0,6,-34))
	elif t<7:
		if wave!=1:
			wave = 1
			next()
			player.hands.show()
		if clock<0.7:
			player.step(dt,Vector2(0,-1),false)
			if clock>0.28: player.skid()
		elif clock<1.04:
			player.buffer = 0.14
			player.step(dt,Vector2(0,-1),true)
		else:
			if clock<1.1: player.blink()
			player.step(dt,Vector2(-0.5,0),clock<1.7)
			if not foes.is_empty():
				face(foes[0].node.position)
				kind = int(clock*2)%3
				cast()
	elif t<11:
		if wave!=4:
			wave = 4
			next()
		player.position = Vector3(sin(clock*1.15)*9,3+2*sin(clock),5-clock*2)
		player.hands.animate(dt,12,true,false,kind)
		if not foes.is_empty():
			face(foes[0].node.position)
			kind = int(clock*2.6)%3
			if clock>0.65: cast()
	else:
		player.hands.hide()
		player.position = Vector3(10-(t-11)*3,8+(t-11)*2,19+(t-11)*4)
		face(Vector3(0,5,-15))

func _process(_dt):
	if testing:
		if mode=="choice":
			print("Cleared ",wave," / reactions ",reactions)
			upgrade(wave%3)
		if mode=="win" or mode=="lose" or tick>18000:
			var ok := mode=="win" and score>0 and wave==4 and trace>0
			print("VESPER_PASS" if ok else "VESPER_FAIL", " ",mode," tick ",tick," score ",score," echoes ",trace)
			testing = false
			state("title")
			sound.queue_free()
			await get_tree().process_frame
			OS.delay_msec(250)
			await get_tree().create_timer(0.18).timeout
			get_tree().quit(0 if ok else 1)
	if bench:
		var now := Time.get_ticks_usec()
		if elapsed>4 and last>0: frames.append((now-last)*0.001)
		last = now
		if elapsed>=40 and frames.size()>0:
			bench = false
			frames.sort()
			var total := 0.0
			for v in frames: total+=v
			result = "%s   %s   %.1f FPS   P99 %.2f ms"%[RenderingServer.get_video_adapter_name(),get_viewport().get_texture().get_size(),frames.size()*1000/total,frames[int(frames.size()*0.99)]]
			print(result)
			var file = FileAccess.open("user://benchmark.txt",FileAccess.WRITE)
			file.store_line(result)
			state("pause")
			auto = false
