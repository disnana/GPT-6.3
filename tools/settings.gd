extends SceneTree

const Settings = preload("res://settings.gd")
var g
var errors := 0

func _initialize():
	check.call_deferred()

func verify(ok:bool,reason:String):
	if not ok:
		push_error(reason)
		errors += 1

func key(k:Key):
	var e := InputEventKey.new()
	e.pressed = true
	e.keycode = k
	g._unhandled_input(e)

func check():
	var cfg := ConfigFile.new()
	var restored = Settings.new()
	cfg.set_value("settings","scale",47)
	cfg.set_value("settings","aa","bad")
	cfg.set_value("settings","fps",999)
	restored.read(cfg)
	verify(restored.values==Settings.DEFAULTS,"malformed config")
	g = load("res://main.tscn").instantiate()
	root.add_child(g)
	g.set_physics_process(false)
	await physics_frame
	key(KEY_F2)
	verify(g.mode=="settings","title settings")
	key(KEY_LEFT)
	verify(is_equal_approx(root.scaling_3d_scale,.95),"scale")
	key(KEY_DOWN)
	key(KEY_RIGHT)
	verify(root.msaa_3d==Viewport.MSAA_2X and root.screen_space_aa==Viewport.SCREEN_SPACE_AA_DISABLED,"MSAA")
	key(KEY_DOWN)
	for i in 4: key(KEY_LEFT)
	verify(not g.get_world_3d().environment.glow_enabled,"glow")
	key(KEY_DOWN)
	key(KEY_DOWN)
	for i in 4: key(KEY_RIGHT)
	verify(Engine.max_fps==100,"FPS cap")
	key(KEY_DOWN)
	for i in 20: key(KEY_LEFT)
	verify(AudioServer.is_bus_mute(0),"master mute")
	key(KEY_DOWN)
	key(KEY_LEFT)
	key(KEY_DOWN)
	key(KEY_LEFT)
	verify(is_equal_approx(g.score_audio.music_volume,.95) and is_equal_approx(g.score_audio.effects_volume,.95),"mix")
	key(KEY_DOWN)
	for i in 20: key(KEY_LEFT)
	verify(g.motion==0.,"camera motion off")
	g.settings.write(cfg)
	restored.read(cfg)
	verify(restored.values==Settings.DEFAULTS,"preview accidentally saved")
	await process_frame
	key(KEY_ENTER)
	verify(g.mode=="title","save return")
	g.settings.write(cfg)
	restored.read(cfg)
	verify(restored.values==g.settings.values and restored.values!=Settings.DEFAULTS,"save roundtrip")
	key(KEY_2)
	key(KEY_ENTER)
	verify(not g.get_world_3d().environment.glow_enabled,"sector setup")
	key(KEY_ESCAPE)
	key(KEY_F2)
	verify(g.mode=="settings","pause settings")
	key(KEY_R)
	verify(Engine.max_fps==0 and not AudioServer.is_bus_mute(0),"restore defaults")
	key(KEY_ESCAPE)
	verify(g.mode=="pause" and Engine.max_fps==100 and AudioServer.is_bus_mute(0),"revert preview")
	key(KEY_F2)
	key(KEY_R)
	key(KEY_ENTER)
	verify(g.mode=="pause" and g.settings.committed==Settings.DEFAULTS,"commit defaults")
	verify(g.motion==1.,"camera motion restored")
	# Test mobile profile against the same pilot file without changing desktops.
	var desktop:Array = restored.values.duplicate()
	g.settings.read(cfg,true)
	g.settings.apply(g)
	verify(g.settings.values==Settings.MOBILE_DEFAULTS,"independent touch settings")
	verify(Engine.max_fps==60 and is_equal_approx(root.scaling_3d_scale,.75),"mobile budget")
	verify(root.scaling_3d_mode==Viewport.SCALING_3D_MODE_BILINEAR and root.screen_space_aa==Viewport.SCREEN_SPACE_AA_DISABLED,"mobile scaling")
	verify(not g.get_world_3d().environment.glow_enabled,"mobile glow")
	key(KEY_F2)
	var size := root.get_visible_rect().size
	var aa:Rect2 = g.settings.tile(size,1)
	g.settings.touch(g,aa.end-Vector2(35,50))
	verify(root.msaa_3d==Viewport.MSAA_2X,"touch AA")
	g.settings.touch(g,aa.position+Vector2(35,50))
	verify(root.msaa_3d==Viewport.MSAA_DISABLED,"touch AA off")
	var motion:Rect2 = g.settings.tile(size,7)
	g.settings.touch(g,motion.get_center()+Vector2.DOWN*13)
	verify(is_equal_approx(g.motion,.5),"touch motion slider")
	await process_frame
	key(KEY_ENTER)
	g.settings.write(cfg)
	restored.read(cfg,true)
	verify(restored.values[Settings.MOTION]==50,"mobile save")
	restored.read(cfg)
	verify(restored.values==desktop,"desktop profile preserved")
	for width in [1280,1560,1920]:
		var safe := Rect2(0,0,width,720)
		for i in Settings.MOBILE_ROWS.size():
			verify(safe.encloses(g.settings.tile(safe.size,i)),"landscape layout")
	if not errors: print("STARFALL_SETTINGS_PASS")
	g.finish(1 if errors else 0)
