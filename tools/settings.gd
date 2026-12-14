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
	if not errors: print("STARFALL_SETTINGS_PASS")
	g.finish(1 if errors else 0)
