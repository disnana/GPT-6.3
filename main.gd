extends Node3D
const Ship = preload("res://ship.gd")
const Fleet = preload("res://fleet.gd")
const NAMES = ["BLUE MERIDIAN","RING RUNNER","UMBRA"]
const ROUTE = [Vector3(0,0,-250),Vector3(265,90,-405),Vector3(400,-55,-75),Vector3(-130,-80,190)]
const STATIONS = [Vector3(-164,68,-385),Vector3(129,-60,-520),Vector3(48,129,-655)]
var p = preload("res://flight.gd").new()
var score_audio = preload("res://score.gd").new()
var hud = preload("res://hud.gd").new()
var cam:Camera3D
var sky
var belt
var fx
var fleet:Node3D
var friends := []
var foes := []
var shots := []
var target := {}
var pods := []
var capital
var gate
var mode := "title"
var sector := 0
var hunt := false
var orbital = preload("res://orbital.gd").new()
var salvo = preload("res://salvo.gd").new()
var salvage := 0
var banked := 0
var linked := false
var start_grade := 0
var squadron = preload("res://squad.gd").new()
var encounter = preload("res://encounters.gd").new()
var lang = preload("res://localization.gd").new()
var comms = preload("res://comms.gd").new()
var barrier = preload("res://barrier.gd").new()
var reactor = preload("res://reactor.gd").new()
var drive = preload("res://drive.gd").new()
var radar = preload("res://radar.gd").new()
var jump = preload("res://jump.gd").new()
var summons := []
var settings = preload("res://settings.gd").new()
var market = preload("res://market.gd").new()
var board = preload("res://contracts.gd").new()
var contract := 0
var intact := true
var jumps := 0
var endless := false
var round_no := 1
var points := 0
var best := 0
var time := 0.
var total := 0.
var hp := 100.
var shield := 60.
var cargo := 100.
var heat := 0.
var jammed := false
var charge := 0.45
var hurt := 0.
var quiet := 0.
var confirm := 0.
var sense := 1.
var motion := 1.
var cd := 0.
var notice := 0.
var banner := ""
var step := 0
var kills := 0
var result := ""
var graze := {}
var click := false
var rng := RandomNumberGenerator.new()
var args := OS.get_cmdline_user_args()
var testing := "--test" in args
var filming := "--trailer" in args
var stress := "--fleet-benchmark" in args
var bench := stress or "--benchmark" in args
var auto := testing or filming or bench
var mobile := not auto and (OS.has_feature("mobile") or "--touch" in args)
var pad = preload("res://touch_flight.gd").new()
var menu_pad = preload("res://touch_menu.gd").new()
var frames := PackedFloat64Array()
var last := 0
var prefs := ConfigFile.new()
var order := 0
var active_order := 0.
var order_cd := 0.
var chain := 0
var combo_time := 0.
var spawn_timer := 0.
var checkpoint := 0
var quitting := false
var practice := OS.get_cmdline_args().has("--script") or auto

var career = preload("res://career.gd").new()
var brain = preload("res://tactics.gd").new()
var arsenal = preload("res://arsenal.gd").new()
var crown = preload("res://regalia.gd").new()
var phenomena
var save_error := false
var hangar_return := "title"

func _ready():
	get_tree().auto_accept_quit = false
	if not auto and not practice:
		prefs.load("user://pilot.cfg")
		career.read(prefs)
		contract = career.deal
		market.read(prefs)
		lang.japanese = prefs.get_value("game","language","ja")!="en"
		p.preferred_view = clampi(int(prefs.get_value("game","view",0)),0,2)
		radar.index = clampi(int(prefs.get_value("game","radar",0)),0,3)
		reactor.rank = clampi(int(prefs.get_value("gear","generator",0)),0,3)
		arsenal.link_mask = clampi(int(prefs.get_value("game","links",15)),1,15)
		best = prefs.get_value("game","best",0)
		sense = prefs.get_value("game","sense",1.)
	settings.read(prefs,mobile)
	if mobile:
		Input.emulate_mouse_from_touch = false
		if "--touch" in args: Input.emulate_touch_from_mouse = true
	add_child(score_audio)
	add_child(p)
	p.craft.add_child(crown)
	crown.energize(0,0,career.ranks[5]>0)
	cam = p.cam
	var layer := CanvasLayer.new()
	add_child(layer)
	layer.add_child(hud)
	hud.g = self
	hud.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	orbital.setup(self)
	salvo.setup(self)
	if auto:
		if filming:
			career.ranks[5] = 1
			career.carrier = true
		if stress:
			career.carrier = true
			career.roster.clear()
			for i in 120:
				var member:Dictionary = career.wing(i%5)
				member.chip = i%5
				career.roster.append(member)
		launch(false,stress)
	else:
		setup()
		title()

func setup():
	# Geometry and lighting are immutable within a sector, even on retry.
	var rebuild:bool = not is_instance_valid(sky) or sky.sector!=sector
	for node in ([sky,belt,fx,fleet] if rebuild else [fx,fleet]):
		if is_instance_valid(node):
			remove_child(node)
			node.queue_free()
	if rebuild:
		sky = preload("res://space.gd").new()
		belt = preload("res://belt.gd").new()
		sky.sector = sector
		belt.sector = sector
		add_child(sky)
		add_child(belt)
	fx = preload("res://effects.gd").new()
	phenomena = preload("res://phenomena.gd").new()
	fx.add_child(phenomena)
	fleet = Node3D.new()
	add_child(fx)
	add_child(fleet)
	settings.apply(self)

func title():
	market.aboard = 0
	score_audio.route(-1,false)
	orbital.hide_all()
	career.temp.fill(0)
	change("title")
	hunt = false
	p.equip(career.frame)
	p.view_id = 0
	points = 0
	endless = false
	p.reset()
	cam.position = Vector3(-9,4,-10)
	cam.look_at(Vector3(3,0,-2))
	fleet.visible = false
	fx.visible = false
	score_audio.drive(.1,0,false,0)

func change(s:String):
	pad.reset()
	menu_pad.reset()
	mode = s
	click = false
	p.mouse = Vector2.ZERO
	Input.mouse_mode = Input.MOUSE_MODE_CAPTURED if mode=="play" and not auto and not mobile else Input.MOUSE_MODE_VISIBLE
	fleet.process_mode = Node.PROCESS_MODE_INHERIT if s=="play" else Node.PROCESS_MODE_DISABLED
	fx.process_mode = fleet.process_mode
	if s in ["clear","lost","win"] and not career.settled:
		var carried := salvage
		market.aboard = 0
		var extracted := roundi(salvage*career.rate()*1.25) if s!="lost" else 0
		salvage = 0
		career.award(sector,kills,points,s!="lost",round_no if endless else 0,hunt)
		career.last.cargo = extracted
		career.last.lost = carried if s=="lost" else 0
		career.cash += extracted
		career.earned += banked+extracted
		if not endless and s!="lost" and contract_met():
			career.pay_deal(contract)
		if career.grade()>start_grade: score_audio.play("promotion")
		best = maxi(best,points)
		score_audio.play("lose" if s=="lost" else "win")
	save_progress()

func contract_met()->bool:
	match contract:
		1: return friends.size()<=2
		2: return intact
		3: return jumps>=2
		4: return friends.is_empty() and not career.carrier
		5: return time<45.
	return false

func save_progress():
	if not auto and not practice:
		career.write(prefs)
		market.write(prefs)
		prefs.set_value("game","language","ja" if lang.japanese else "en")
		prefs.set_value("game","view",p.preferred_view)
		prefs.set_value("game","radar",radar.index)
		prefs.set_value("gear","generator",reactor.rank)
		settings.write(prefs)
		prefs.set_value("game","links",arsenal.link_mask)
		prefs.set_value("game","best",best)
		prefs.set_value("game","sense",sense)
		save_error = prefs.save("user://pilot.cfg")!=OK

func _notification(what):
	if what==NOTIFICATION_WM_CLOSE_REQUEST and not quitting: finish(0)
	if what in [NOTIFICATION_APPLICATION_FOCUS_OUT,NOTIFICATION_APPLICATION_PAUSED] and mode=="play" and not auto and not quitting:
		change("pause")

func touch_key(key:Key,alt:=false):
	var event := InputEventKey.new()
	event.keycode = key
	event.alt_pressed = alt
	event.pressed = true
	_unhandled_input(event)

func safe_rect()->Rect2:
	var view := get_viewport()
	var bounds := view.get_visible_rect()
	if not OS.has_feature("mobile"): return bounds
	# iOS reports the cutout and home indicator in physical pixels.
	var physical := Rect2(DisplayServer.get_display_safe_area())
	if not physical.has_area(): return bounds
	var clipped := bounds.intersection(view.get_screen_transform().affine_inverse()*physical)
	return clipped if clipped.has_area() else bounds

func guiding_port()->bool: return pad.port or Input.is_key_pressed(KEY_P)
func guiding_deck()->bool: return pad.deck or Input.is_key_pressed(KEY_O)

func _unhandled_input(e):
	if auto or quitting: return
	if mobile:
		if e is InputEventMouse: return
		if e is InputEventScreenTouch or e is InputEventScreenDrag:
			if mode=="play": pad.input(self,e,safe_rect())
			else: menu_pad.input(self,e,safe_rect())
			return
	if result!="":
		if e is InputEventKey and e.pressed and e.keycode==KEY_ESCAPE: finish(0)
		return
	if e is InputEventMouseMotion and mode=="play":
		p.mouse += e.screen_relative*sense
	if e is InputEventMouseButton and e.pressed and mode=="play":
		if e.button_index==MOUSE_BUTTON_LEFT: click = true
		if e.button_index==MOUSE_BUTTON_WHEEL_UP: arsenal.index = (arsenal.index+1)%4
		if e.button_index==MOUSE_BUTTON_WHEEL_DOWN: arsenal.index = (arsenal.index+3)%4
	if not e is InputEventKey or not e.pressed or e.echo: return
	var k = e.keycode
	if k==KEY_F3 and mode in ["settings","title","pause"]:
		lang.japanese = not lang.japanese
		save_progress()
		return
	if k==KEY_F11:
		DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED if DisplayServer.window_get_mode()==DisplayServer.WINDOW_MODE_FULLSCREEN else DisplayServer.WINDOW_MODE_FULLSCREEN)
	if k==KEY_EQUAL or k==KEY_PLUS: sense = minf(3,sense+.1)
	if k==KEY_MINUS: sense = maxf(.2,sense-.1)
	if k==KEY_F2 and mode in ["title","pause"]:
		settings.open(self)
		return
	match mode:
		"settings": settings.input(self,k)
		"contracts": board.input(self,k)
		"market": market.input(self,k)
		"yard":
			if k in [KEY_Y,KEY_ESCAPE]: title()
			if k in [KEY_UP,KEY_DOWN]:
				career.preview = posmod(career.preview+(1 if k==KEY_DOWN else -1),5)
				p.equip(career.preview)
				career.feedback = ""
			if k==KEY_ENTER:
				if career.equip():
					score_audio.play("buy")
					save_progress()
				else: score_audio.play("denied")
		"roster":
			if k in [KEY_L,KEY_ESCAPE]: title()
			elif k in [KEY_A,KEY_S,KEY_D]:
				for i in career.roster.size():
					career.roster[i].active = k==KEY_A or (k==KEY_D and i<2)
				career.select_member(career.member)
				career.feedback = "%d DEPLOYED"%career.active_count()
				score_audio.play("lock")
				save_progress()
			elif k==KEY_N: career.select_member(career.roster.size())
			elif k in [KEY_UP,KEY_DOWN]: career.select_member(career.member+(1 if k==KEY_DOWN else -1))
			elif k==KEY_TAB and career.member<career.roster.size():
				career.row = (career.row+1)%3
				var unit:Dictionary = career.roster[career.member]
				career.choice = [unit.chip,unit.part,int(unit.active)][career.row]
				career.feedback = ""
			elif k in [KEY_LEFT,KEY_RIGHT]:
				career.feedback = ""
				var count:int = 5 if career.member==career.roster.size() else [5,4,2][career.row]
				career.choice = posmod(career.choice+(1 if k==KEY_RIGHT else -1),count)
			elif k==KEY_ENTER:
				if career.outfit():
					score_audio.play("buy")
					save_progress()
				else: score_audio.play("denied")
		"draft":
			if k in [KEY_1,KEY_2,KEY_3]:
				career.temp[k-KEY_1]+=1
				sector += 1
				start()
			if k==KEY_M: title()
		"hangar":
			if k in [KEY_H,KEY_ESCAPE]:
				if hangar_return=="clear": change("clear")
				else: title()
			if k in [KEY_UP,KEY_DOWN]:
				career.selected = posmod(career.selected+(1 if k==KEY_DOWN else -1),7)
				career.feedback = ""
			if k==KEY_ENTER:
				if (reactor.upgrade(career) if career.selected==6 else career.buy()):
					save_progress()
					score_audio.play("buy")
				else: score_audio.play("denied")
		"title":
			if k==KEY_Y:
				career.preview = career.frame
				career.feedback = ""
				change("yard")
			if k==KEY_L:
				career.select_member(0)
				change("roster")
			if k==KEY_K: board.open(self)
			if k==KEY_M: market.open(self)
			if k==KEY_O:
				career.carrier = not career.carrier
				save_progress()
			if k==KEY_J: launch(false,true)
			if k==KEY_H:
				hangar_return = "title"
				career.feedback = ""
				change("hangar")
			if k in [KEY_LEFT,KEY_RIGHT]:
				career.level = posmod(career.level+(1 if k==KEY_RIGHT else -1),5)
				score_audio.play("lock")
				save_progress()
			if k in [KEY_1,KEY_2,KEY_3]:
				sector = k-KEY_1
				setup()
				title()
			if k in [KEY_ENTER,KEY_E]: launch(k==KEY_E)
			if k==KEY_ESCAPE: finish(0)
		"play":
			match k:
				KEY_A,KEY_D: p.tap_side(-1 if k==KEY_A else 1)
				KEY_BRACKETLEFT,KEY_BRACKETRIGHT: p.sidestep(-1 if k==KEY_BRACKETLEFT else 1)
				KEY_L: p.toggle_assist()
				KEY_T: p.route_power()
				KEY_Y: squadron.cycle_formation(self)
				KEY_1,KEY_2,KEY_3,KEY_4:
					if e.alt_pressed:
						if arsenal.toggle_link(k-KEY_1):
							linked = true
							score_audio.play("lock")
						else: note("KEEP ONE CHANNEL ACTIVE")
					else: arsenal.index = k-KEY_1
				KEY_B: arsenal.evolve(self)
				KEY_G:
					if not drive.active(): jump.press(self)
				KEY_H: drive.press(self)
				KEY_J: reactor.transfer(self)
				KEY_M: radar.cycle(self)
				KEY_U: encounter.skill(self)
				KEY_I: linked = not linked
				KEY_TAB: cycle()
				KEY_Z: command()
				KEY_V: p.cycle_view()
				KEY_R: discharge()
				KEY_X: p.reverse()
				KEY_ESCAPE: change("pause")
		_:
			if k==KEY_H and mode=="clear":
				hangar_return = "clear"
				career.feedback = ""
				change("hangar")
			if k==KEY_M: title()
			if k==KEY_T:
				if endless:
					round_no = 1
					checkpoint = 0
				points = checkpoint
				start()
			if mode=="pause" and k==KEY_ESCAPE: change("play")
			if mode=="clear" and k==KEY_ENTER:
				if hunt:
					change("draft")
					return
				sector += 1
				start()

func note(s:String):
	banner = s
	notice = 1.65

func launch(survival:bool,boss_run:=false):
	hunt = boss_run
	career.temp.fill(0)
	result = ""
	endless = survival
	round_no = 1
	points = 0
	total = 0.
	start()

func start():
	market.aboard = 0
	score_audio.route(sector,hunt)
	career.begin()
	encounter.reset()
	jump.reset()
	drive.reset()
	reactor.reset()
	salvo.reset()
	salvage = 0
	banked = 0
	start_grade = career.grade()
	summons.clear()
	intact = true
	jumps = 0
	p.equip(career.frame)
	arsenal.reset()
	setup()
	rng.seed = 837+sector*29+round_no
	foes.clear()
	friends.clear()
	shots.clear()
	pods.clear()
	graze.clear()
	target = {}
	capital = null
	gate = null
	p.reset(not auto)
	time = 0.
	step = 0
	kills = 0
	heat = 0
	jammed = false
	hp = career.HULL[career.frame]
	shield = career.max_shield()
	cargo = 100
	charge = .45
	hurt = 0
	quiet = 0
	cd = 0
	confirm = 0
	notice = 0
	order = 0
	active_order = 0
	order_cd = 0
	chain = 0
	combo_time = 0
	spawn_timer = 7.
	checkpoint = points
	change("play")
	if not p.craft.has_meta("wake"):
		for i in [-1,1]: fx.trail(p.craft,Vector3(1.4*i,0,4.5),0)
		p.craft.set_meta("wake",true)
	orbital.reset(career.carrier)
	squadron.spawn(self)
	comms.reset(self)
	if hunt:
		encounter.summon(self,sector)
		for i in sector+1: extra(i)
		return
	if not endless:
		match sector:
			0:
				for point in ROUTE: pods.append(big(3,point))
				gate = big(2,Vector3(80,90,-300))
			1:
				capital = big(0,Vector3(0,-24,-94))
				gate = big(2,Vector3(0,-24,-950))
				gate.scale *= 2.5
			2:
				capital = big(1,Vector3(0,0,-520))
				for point in STATIONS:
					var station = big(3,point)
					station.scale *= 3
					pods.append(station)
	squad(5 if sector==0 else 7)
	if not auto: note(["F   GUIDE TO SURVIVORS","PROTECT THE TRANSPORT","F + LMB    BREAK THREE RELAYS"][sector] if not endless else "SURVIVE THE WAVES")

func big(kind:int,pos:Vector3):
	var n = Fleet.new()
	n.kind = kind
	fleet.add_child(n)
	n.position = pos
	return n

func craft(kind:int,pos:Vector3):
	var n = Ship.new()
	n.kind = kind
	fleet.add_child(n)
	n.position = pos
	fx.trail(n,Vector3(0,0,4.3),3 if kind==1 else 1)
	return n

func extra(kind:int):
	var n := Node3D.new()
	fleet.add_child(n)
	var angle := time+foes.size()*2.4
	n.position = p.position+p.basis*Vector3(sin(angle)*127,cos(angle)*66,-205)
	var model = preload("res://raider.gd").new()
	model.model = kind
	n.add_child(model)
	n.look_at(p.position)
	var life:int = [58,98,48][kind]
	foes.append({"node":n,"hp":life,"max":life,"heavy":false,"phase":angle,"cool":2.,"run":0.,"evade":0.,"vel":-n.basis.z*60,"escort":false,"type":kind,"aux":.35})
	brain.seed_pilot(foes.back(),kind)
	barrier.equip(foes.back())
	if target.is_empty(): cycle()

func squad(count:int):
	for i in count:
		var angle := TAU*i/count+time
		var pos := Vector3(sin(angle)*135,cos(angle)*54,-285-i*30)
		if time>1: pos = p.position+p.basis*Vector3(sin(angle)*180,cos(angle)*95,-330)
		var heavy := i%4==3
		var n := Node3D.new()
		fleet.add_child(n)
		n.position = pos
		var hull = craft(3 if heavy else 2,pos)
		hull.reparent(n)
		n.look_at(p.position)
		hull.scale = Vector3.ONE*(1.65 if heavy else 1.22)
		var life := (102 if heavy else 58)+mini(100,(round_no-1)*6)
		foes.append({"node":n,"type":-1,"hp":life,"max":life,"heavy":heavy,"phase":angle,"cool":1.15+i*.34,"run":0.,"evade":0.,"vel":-n.basis.z*61,"escort":i%2==0})
		brain.seed_pilot(foes.back(),i)
		barrier.equip(foes.back())
	if endless or time>1:
		extra((round_no-1+sector)%3)
	elif sector!=2: extra(sector)
	if target.is_empty(): cycle()

func command():
	if order_cd>0: return
	order = 1-order
	order_cd = 6
	active_order = 4
	score_audio.play("lock")
	note("WING    /    FOCUS FIRE" if order else "WING    /    INTERCEPT")

func cycle():
	if foes.is_empty():
		target = {}
		return
	target = foes[(foes.find(target)+1)%foes.size()]
	score_audio.play("lock")

func objective()->Vector3:
	if hunt: return encounter.boss.node.position if not encounter.boss.is_empty() else Vector3.INF
	if endless: return Vector3.INF
	if sector==0: return pods[0].position if not pods.is_empty() else gate.position
	if sector==1: return capital.position
	if not pods.is_empty(): return pods[0].position
	if step==0: return capital.position+Vector3.BACK*165
	if step==1: return capital.position+Vector3.BACK*102
	if step==2: return capital.position+Vector3.FORWARD*126
	return gate.position

func task()->String:
	if hunt: return "HUNT    /    "+encounter.BOSS[sector]
	if endless: return "WAVE %02d    /    %d HOSTILES"%[round_no,foes.size()]
	if sector==0: return "RESCUE    %d / 4    •    F   HOME IN"%[4-pods.size()] if pods.size() else "EXTRACT    /    GOLD GATE"
	if sector==1: return "ESCORT    %d%%    /    %d m"%[ceili(cargo),maxi(0,int(capital.position.z+950))]
	if pods.size(): return "FIRE ON RELAYS    %d / 3"%[3-pods.size()]
	return ["LINE UP WITH THE TUNNEL","ENTER THE CORE","FLY THROUGH","ESCAPE THE BLAST"][step]

func aim_at(pos:Vector3)->Vector2:
	var d:Vector3 = p.to_local(pos).normalized()
	var x := atan2(d.x,-d.z)
	return (Vector2(x,-asin(clampf(d.y,-1,1)))*2.6).limit_length()

func controls(dt:float):
	var axes := Vector3(int(Input.is_key_pressed(KEY_D))-int(Input.is_key_pressed(KEY_A)),int(Input.is_key_pressed(KEY_SPACE))-int(Input.is_key_pressed(KEY_C)),int(Input.is_key_pressed(KEY_W))-int(Input.is_key_pressed(KEY_S)))
	var steer:Vector2 = p.mouse*.0034/maxf(.001,dt*2.18)
	var fraction := minf(1.,1./maxf(steer.length(),1.))
	p.mouse = (p.mouse*(1.-fraction)).limit_length(75)
	if mobile:
		axes = pad.axes
		steer = pad.steer*sense
	# An explicit navigation order restores velocity matching.
	var navigating:bool = guiding_port() or (guiding_deck() and orbital.flagship.visible) or ((pad.goal or Input.is_key_pressed(KEY_F)) and not endless)
	if navigating and p.free_flight: p.toggle_assist()
	if guiding_port():
		steer = aim_at(orbital.station.position)
		if axes.z==0: axes.z = .8 if steer.length()<.6 and p.position.distance_to(orbital.station.position)>110 else -.96
	elif guiding_deck() and orbital.flagship.visible:
		steer = aim_at(orbital.recovery_point())
		if axes.z==0: axes.z = .8 if steer.length()<.6 else -.96
	elif (pad.goal or Input.is_key_pressed(KEY_F)) and objective()!=Vector3.INF:
		var goal := objective()
		if not hunt and sector==1: goal+=Vector3(50,28,-65)
		steer = aim_at(goal)
		if axes.z==0 and not endless:
			var d:float = p.position.distance_to(goal)
			axes.z = clampf((d-140)/135,-.91,.65) if steer.length()<.7 else -.91
			if sector==2 and step==2: axes.z = .5
	elif (pad.track or Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT)) and not target.is_empty(): steer = aim_at(target.node.position)
	var roll := int(Input.is_key_pressed(KEY_Q))-int(Input.is_key_pressed(KEY_E))
	p.step(dt,steer,axes,pad.roll if mobile else roll,pad.boost or Input.is_key_pressed(KEY_SHIFT),pad.drift or Input.is_key_pressed(KEY_CTRL))
	if click or pad.fire or (not mobile and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT)): fire()
	click = false

func hurt_player(value:float):
	if hurt>0 or p.pivot>0 or (career.frame in [1,2] and encounter.buff>0): return
	if value>shield: intact = false
	hp -= maxf(0,value-shield)
	shield = maxf(0,shield-value)
	quiet = 3.7
	hurt = .42
	p.shake = .48
	score_audio.play("hit")

func hit(f:Dictionary,value:float,channel:=-1):
	barrier.impact(self,f,value*encounter.protect(self,f),channel)
	f.evade = .65
	confirm = .15
	if f.hp>0: return
	encounter.on_down(self,f)
	if f.type>=3:
		encounter.boss = {}
		encounter.warning = ""
		points += 2500
		fx.blast(f.node.position,59,2)
	else: fx.blast(f.node.position,13 if f.heavy else 8,2)
	score_audio.play("kill")
	chain = mini(6,chain+1)
	combo_time = 3.
	points += (300 if f.heavy else 150)*chain
	charge = minf(1.,charge+.09)
	salvage += 6 if f.type>=3 else (2 if f.heavy or f.type>=0 else 1)
	kills += 1
	f.node.queue_free()
	foes.erase(f)
	if target==f: cycle()

func discharge():
	if charge<1:
		note("SKIM ROCKS OR ENEMIES TO CHARGE")
		return
	charge = 0
	shield = minf(career.max_shield(),shield+20)
	fx.blast(p.position,12,3)
	score_audio.play("burst")
	var origin:Vector3 = p.position
	for f in foes.duplicate():
		if origin.distance_to(f.node.position)<285 or p.position.distance_to(f.node.position)<215:
			fx.beam(origin,f.node.position,2)
			origin = f.node.position
			hit(f,95*arsenal.damage(self))
	shots.clear()
	note("ARC CASCADE")

func fire():
	if linked: arsenal.volley(self)
	else: arsenal.trigger(self)

func trade():
	if hp<=0 or (salvage<=0 and market.aboard==0): return
	if p.position.distance_squared_to(orbital.station.position)>=orbital.RANGE*orbital.RANGE: return
	var freight:int = market.unload(self)
	var sale:int = salvage*career.rate()+freight
	if sale<=0: return
	banked += sale
	salvage = 0
	career.cash += sale
	save_progress()
	note("HAVEN    /    %s    +%d CR"%["DELIVERED" if freight else "SALVAGE SOLD",sale])
	score_audio.play("sale")

func skim(id:int,dist:float):
	if dist<24 and p.v.length()>56 and graze.get(id,-10.)+4.<time:
		graze[id] = time
		points += 90
		charge = minf(1,charge+.36)
		p.reserve = minf(1,p.reserve+.25)
		score_audio.play("gate")
		note("SLIPSTREAM    +90" if charge<1 else "ARC READY   /   R")

func collide():
	for r in belt.rocks:
		var c := Vector3(r.x,r.y,r.z)
		var d2:float = p.position.distance_squared_to(c)
		if d2>=(r.w+24.)*(r.w+24.): continue
		var dist:float = sqrt(d2)-r.w
		if dist<2:
			var n:Vector3 = (p.position-c).normalized()
			p.position = c+n*(r.w+2.1)
			if n.dot(p.v)<0: p.v = p.v.bounce(n)*.68
			hurt_player(19)
		else: skim(hash(c),dist)
	if capital:
		var rel:Vector3 = p.position-capital.position
		var radius := Vector2(rel.x,rel.y).length()
		if sector==1 and radius<16 and absf(rel.z)<48:
			p.position.y = capital.position.y+17
			hurt_player(12)
		if sector==2 and step!=3 and radius<39 and absf(rel.z)<108:
			if radius>12 or pods.size():
				hurt_player(28)
				p.position = capital.position+Vector3(0,0,177)
				p.v = Vector3.ZERO
				p.basis = Basis.IDENTITY
				step = 0
				note("CORE BLOCKED" if pods.size() else "MISSED ENTRY   /   REALIGN")

func combat(dt:float):
	var convoy := sector==1 and not endless and not hunt
	for f in foes:
		var n:Node3D = f.node
		if f.type>=3:
			encounter.step_boss(self,f,dt)
			continue
		var bomber:bool = convoy and f.escort
		var dest:Vector3 = capital.position if bomber else p.position
		if not bomber and career.frame==3 and encounter.buff>0: dest = encounter.decoy.position
		var lost:bool = not bomber and dest==p.position and reactor.hidden_from(n.position,p.position)
		if lost: dest = reactor.last_contact
		var rel := dest-n.position
		var d := rel.length()
		var dir := rel.normalized()
		f.cool -= dt
		f.run -= dt
		f.evade -= dt
		f.think -= dt
		f.slow -= dt
		barrier.step(f,dt)
		f.break_cd -= dt
		if f.think<=0:
			brain.think(self,f,dest,Vector3.FORWARD*27 if bomber else (Vector3.ZERO if lost else p.v),bomber)
		if f.type>=0 and not (lost and f.type==2): encounter.special(self,f,dt,dir,d)
		var course:Vector3 = f.course
		var up := n.basis.y if absf(course.dot(n.basis.y))<.95 else n.basis.x
		n.basis = n.basis.slerp(Basis.looking_at(course,up),dt*(1.45 if f.heavy else 2.2)).orthonormalized()
		f.vel = -n.basis.z*(158 if f.type==2 else (49 if f.heavy else 78))*(.17 if f.slow>0 else 1.)
		n.position += f.vel*dt
		skim(n.get_instance_id(),n.position.distance_to(p.position))
		if not lost and f.type!=2 and f.cool<=0 and f.slow<=0 and d<465 and -n.basis.z.dot(dir)>.72:
			if not brain.can_fire(self,f):
				f.cool = .16
				continue
			var aim:Vector3 = f.aim
			var path := (aim-n.position).normalized()
			shots.append({"pos":n.position,"v":path*325,"life":1.7,"bomb":bomber,"heavy":f.heavy,"tail":0.})
			f.cool = rng.randf_range(1.7,3.3) if not bomber else rng.randf_range(2.4,4.2)
			f.cool *= brain.REST[career.level]
			score_audio.play("enemy")
	# Stable in-place compaction preserves hit priority without a copy per tick.
	var live := 0
	for b in shots:
		var a:Vector3 = b.pos
		b.pos += b.v*dt
		b.life -= dt
		b.tail -= dt
		if b.tail<=0:
			b.tail = .055
			fx.beam(a-b.v*.045,b.pos+b.v*.025,1)
		var nearest := Geometry3D.get_closest_point_to_segment(p.position,a,b.pos)
		if nearest.distance_to(p.position)<6:
			hurt_player(17 if b.heavy else 10)
			b.life = -1
		elif convoy and b.bomb and b.pos.distance_to(capital.position)<18:
			if not (career.frame==2 and encounter.buff>0): cargo -= 3.6
			fx.blast(b.pos,6,2)
			b.life = -1
		if b.life>=0:
			shots[live] = b
			live += 1
	if live!=shots.size(): shots.resize(live)
	for kind in summons: extra(kind)
	summons.clear()
	squadron.tick(self,dt)

func mission(dt:float):
	if hp<=0 or cargo<=0:
		change("lost")
		return
	if hunt:
		if encounter.boss.is_empty(): complete()
		return
	if endless:
		if foes.is_empty():
			var credits:int = career.award(sector,kills,points,true,round_no)
			save_progress()
			score_audio.play("reward")
			round_no += 1
			squad(mini(4+round_no*2,20))
			if round_no%3==0: encounter.summon(self,(floori(round_no/3.)-1)%3)
			hp = minf(career.HULL[career.frame],hp+20)
			note("WAVE CLEAR    +%d CR"%credits)
		return
	var distance:float = p.position.distance_to(objective())
	spawn_timer -= dt
	if spawn_timer<=0 and foes.size()<=3:
		spawn_timer = 8
		squad(3)
	match sector:
		0:
			if distance<28:
				if pods.is_empty(): complete()
				else:
					var pod = pods.pop_front()
					pod.queue_free()
					score_audio.play("gate")
					charge = minf(1,charge+.28)
					shield = minf(career.max_shield(),shield+18)
					points += 400
					note("PILOT ABOARD    +400")
		1:
			capital.position.z -= dt*27
			if capital.position.z<=-950: complete()
		2:
			if not pods.is_empty(): return
			var side := Vector2(p.position.x,p.position.y).length()
			if step==0 and distance<22: step = 1
			if step==1 and side<12 and p.position.z<capital.position.z+108:
				step = 2
				score_audio.play("gate")
				note("REACTOR BREACH")
			if step==2 and p.position.z>capital.position.z+110: step = 0
			if step==2 and p.position.z<capital.position.z-113:
				step = 3
				fx.blast(capital.position,134,2)
				score_audio.play("kill")
				capital.hide()
				gate = big(2,Vector3(68,20,-940))
				note("CORE DOWN    /    ESCAPE")
			elif step==3 and distance<24: complete()

func complete():
	points += maxi(500,3000-int(time*24))+int(hp*4)
	change("win" if sector==2 else "clear")

func bot(dt:float):
	var goal := objective()
	var axes := Vector3.ZERO
	var steering := Vector2.ZERO
	var boost := false
	var drift := false
	if sector==1 or endless:
		if not target.is_empty():
			goal = target.node.position
			steering = aim_at(goal)
			axes.z = clampf((p.position.distance_to(goal)-140)/130,-.91,1)
			axes.x = .38*sin(time*1.4)
			drift = time>3 and fmod(time,7)<.75
		else:
			steering = aim_at(capital.position+Vector3(60,30,-40))
			axes.z = -.65
	elif goal.is_finite():
		steering = aim_at(goal)
		var d:float = goal.distance_to(p.position)
		var angle:float = -p.basis.z.dot((goal-p.position).normalized())
		axes.z = clampf((d-125)/125,-.97,.75) if angle>.80 else -.97
		boost = d>380 and angle>.95
		if sector==2 and pods.size(): axes.z = -.75
		if sector==2 and step==2: axes.z = .6
	p.step(dt,steering,axes,0,boost,drift)
	if heat<.92: fire()
	if charge>=1 and sector!=2: discharge()

func _physics_process(dt):
	if quitting: return
	crown.energize(dt,1. if arsenal.overdrive>0 else charge,career.ranks[5]>0)
	if mode in ["title","hangar","yard","roster"]:
		if mode in ["title","yard"] or hangar_return=="title": p.craft.rotate_y(dt*.18)
		p.skin.fly(dt,.45,0,false)
		return
	if mode!="play": return
	time += dt
	total += dt
	cd -= dt
	order_cd -= dt
	active_order -= dt
	combo_time -= dt
	if combo_time<=0: chain=0
	quiet -= dt
	confirm -= dt
	notice -= dt
	hurt -= dt
	if quiet<=0: shield = minf(career.max_shield(),shield+dt*5*p.REPAIR[p.priority])
	arsenal.step(self,dt)
	heat = maxf(0,heat-dt*(.65 if jammed else .29)*(1.+.2*career.ranks[1])*p.DISSIPATION[p.priority])
	if jammed and heat<.16: jammed = false
	if filming or bench: reel(dt)
	elif testing: bot(dt)
	else: controls(dt)
	drive.tick(self,dt)
	reactor.tick(self,dt)
	jump.tick(self,dt)
	encounter.update(self,dt)
	salvo.tick(dt,(time>.4 and time<1.55) if filming else (not auto and (pad.salvo or Input.is_key_pressed(KEY_N) or Input.is_mouse_button_pressed(MOUSE_BUTTON_MIDDLE))))
	orbital.tick(dt)
	trade()
	if not auto: comms.tick(self,dt)
	collide()
	combat(dt)
	score_audio.drive(dt,p.engine/157.,p.boosting,minf(1,.24+foes.size()*.067+heat*.31))
	if not filming and not bench: mission(dt)

func reel(dt:float):
	if filming:
		arsenal.index = [2,1,3,0][int(total/2.)%4]
		if total>5.2 and total<5.3 and arsenal.ultimate_cd<=0: arsenal.evolve(self)
	if filming and total>=15 and not hunt:
		hunt = true
		start()
		p.view_id = 0
	if filming and hunt:
		if not encounter.boss.is_empty():
			p.step(dt,aim_at(encounter.boss.node.position),Vector3(.3,0,-.4),0,false,false)
			fire()
		return
	var stage := mini(2,int(total/(5. if filming else 12.)))
	if sector!=stage:
		sector = stage
		start()
	if stress:
		if encounter.boss.is_empty(): encounter.summon(self,sector)
		var boss_pos:Vector3 = encounter.boss.node.position
		var throttle := clampf((p.position.distance_to(boss_pos)-180.)/140.,-.98,.5)
		p.step(dt,aim_at(boss_pos),Vector3(.3*sin(time),0,throttle),0,false,false)
		hp = 100
		if heat<.9: fire()
		return
	if bench:
		bot(dt)
		hp = 100
		if int(time*2.)%4==0: fire()
		return
	if sector==0:
		p.step(dt,Vector2(.16*sin(time*2.6),-.06*cos(time*3)),Vector3(0,0,.15),.14*sin(time*2),time>2 and time<2.8,false)
		if time<2.2:
			cam.position = p.position+p.basis*Vector3(-11+time*2,3, -7+time*8)
			cam.look_at(p.position-p.basis.z*2)
		if time>1.3: fire()
		if time>2.35 and time-dt<=2.35: jump.press(self)
	if sector==1:
		p.view_id = 1 if time>1.0 and time<3.4 else 0
		if time<.1 and p.position.z> -15:
			p.position = Vector3(28,-12,-24)
			p.view(1)
		bot(dt)
		if time>2.6 and time<2.66 and p.pivot_cd<=0: p.reverse()
	if sector==2:
		p.view_id = 1 if time>2.4 and time<4.15 else 0
		if pods.size():
			for n in pods: n.hide()
			pods.clear()
		p.step(dt,Vector2.ZERO,Vector3(0,0,.36),.14*sin(time*2),time>2.4,false)
		if time<2: fire()
		if p.position.z< -640 and capital.visible:
			capital.hide()
			fx.blast(capital.position,122,2)
			score_audio.play("kill")
		if time>4.2:
			cam.position = p.position+Vector3(10,3,-14)
			cam.look_at(p.position)

func _process(_dt):
	if quitting: return
	if filming and total>=20.:
		finish(0)
		return
	if testing:
		if mode in ["clear","win","lost"] or time>98:
			print("SECTOR ",sector," ",mode," t=",time," HP=",hp," kills=",kills," nav=",objective()," pos=",p.position," step=",step)
			if mode=="clear":
				sector += 1
				start()
			elif mode=="win":
				print("STARFALL_PASS ",points)
				finish(0)
			else: finish(1)
	if bench:
		var now := Time.get_ticks_usec()
		if last and total>3: frames.append((now-last)*.001)
		last = now
		if total>=36:
			frames.sort()
			var sum := 0.
			for t in frames: sum+=t
			var course := "FLEET 120" if stress else "CAMPAIGN"
			var output := get_window().size
			var gpu := RenderingServer.get_video_adapter_name()
			var p99 := frames[ceili(frames.size()*.99)-1]
			result = "%s   %s   %s   %.1f FPS   P99 %.2f ms"%[course,gpu,output,1000*frames.size()/sum,p99]
			if DisplayServer.get_name()=="headless":
				print("STARFALL_BENCH_PASS ",course,"  simulation only")
				finish(0)
				return
			var path := "user://fleet-benchmark.txt" if stress else "user://benchmark.txt"
			var file := FileAccess.open(path,FileAccess.WRITE)
			if file:
				file.store_line(result)
				file.store_line("Native 100%%  FXAA  Glow 100%%  VSync off  Uncapped  Samples %d"%frames.size())
			else: push_warning("Cannot write "+path)
			print(result)
			bench = false
			change("pause")
			auto = false
			result += "   /   ESC EXIT"

func finish(code:int):
	quitting = true
	score_audio.queue_free()
	await get_tree().process_frame
	if filming:
		# Movie Maker mixes audio only as frames advance.
		for i in 8: await get_tree().process_frame
	else: OS.delay_msec(230)
	await get_tree().process_frame
	get_tree().quit(code)
