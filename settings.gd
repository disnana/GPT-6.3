extends RefCounted
## Live preview. Only committed values are written, even if another save occurs.
enum { SCALE, AA, GLOW, VSYNC, CAP, MASTER, MUSIC, EFFECTS, MOTION }
const KEYS = ["scale", "aa", "glow", "vsync", "fps", "master", "music", "effects", "motion"]
const LABELS = ["3D RESOLUTION", "ANTI-ALIASING", "GLOW", "VERTICAL SYNC", "FRAME LIMIT", "MASTER", "MUSIC", "EFFECTS", "CAMERA MOTION"]
const HINTS = [
	"Lower the 3D pixel count to reduce GPU load. The HUD stays sharp.",
	"FXAA is lightweight. MSAA smooths geometric edges at a higher cost.",
	"Adjust the light that blooms around stars, engines and trails.",
	"Sync frames to monitor refresh to reduce tearing.",
	"Limit frame rate to save power. VSync can impose a lower ceiling.",
	"Control the entire game mix, including cockpit alerts.",
	"Adjust the adaptive score and dock ambience.",
	"Adjust engines, battle sounds and interface cues.",
	"Reduce camera shake and warp motion without changing the flight controls."
]
const AA_NAMES = ["OFF", "FXAA", "MSAA 2x", "MSAA 4x"]
const FPS = [0, 30, 60, 90, 100, 120, 144, 165, 240]
const DEFAULTS = [100, 1, 100, 0, 0, 100, 100, 100, 100]
const MOBILE_DEFAULTS = [75, 0, 0, 1, 2, 100, 100, 100, 100]
const MOBILE_FPS = [0, 30, 60, 90, 120]
const LOW = [50, 0, 0, 0, 0, 0, 0, 0, 0]
const HIGH = [100, 3, 150, 1, 8, 100, 100, 100, 100]
const STEP = [5, 1, 25, 1, 1, 5, 5, 5, 5]
var handheld := false
var fsr_available := RenderingServer.get_current_rendering_method()=="forward_plus"
var section := "settings"
var defaults := DEFAULTS
var caps := FPS
var limits := HIGH.duplicate()
var values := DEFAULTS.duplicate()
var committed := DEFAULTS.duplicate()
var cursor := 0
var previous := "title"

func read(prefs:ConfigFile,mobile:=false):
	# --touch uses an independent profile, preserving desktop preferences.
	handheld = mobile
	section = "settings_mobile" if mobile else "settings"
	defaults = MOBILE_DEFAULTS if mobile else DEFAULTS
	caps = MOBILE_FPS if mobile else FPS
	limits[CAP] = caps.size()-1

	for i in KEYS.size():
		var n = prefs.get_value(section,KEYS[i],defaults[i])
		values[i] = n if n is int and n>=LOW[i] and n<=limits[i] and n%STEP[i]==0 else defaults[i]
	if mobile:
		values[VSYNC] = 1
		if values[AA]==1: values[AA] = 0
	committed = values.duplicate()

func write(prefs:ConfigFile):
	for i in KEYS.size():
		prefs.set_value(section,KEYS[i],committed[i])

func apply(g):
	var vp:Viewport = g.get_viewport()
	vp.scaling_3d_mode = Viewport.SCALING_3D_MODE_FSR if fsr_available and not handheld and values[SCALE]<100 else Viewport.SCALING_3D_MODE_BILINEAR
	vp.scaling_3d_scale = values[SCALE]*.01
	vp.screen_space_aa = Viewport.SCREEN_SPACE_AA_FXAA if values[AA]==1 else Viewport.SCREEN_SPACE_AA_DISABLED
	vp.msaa_3d = [Viewport.MSAA_DISABLED,Viewport.MSAA_DISABLED,Viewport.MSAA_2X,Viewport.MSAA_4X][values[AA]]
	for child in g.sky.get_children():
		if child is WorldEnvironment:
			child.environment.glow_enabled = values[GLOW]>0
			child.environment.glow_intensity = .84*values[GLOW]*.01
	if not g.auto:
		Engine.max_fps = caps[values[CAP]]
		if DisplayServer.get_name()!="headless":
			var sync := DisplayServer.VSYNC_ENABLED if values[VSYNC] else DisplayServer.VSYNC_DISABLED
			if DisplayServer.window_get_vsync_mode()!=sync:
				DisplayServer.window_set_vsync_mode(sync)
	g.motion = values[MOTION]*.01
	AudioServer.set_bus_mute(0,values[MASTER]==0)
	AudioServer.set_bus_volume_db(0,linear_to_db(maxf(.00001,values[MASTER]*.01)))
	g.score_audio.music_volume = values[MUSIC]*.01
	g.score_audio.effects_volume = values[EFFECTS]*.01
	# Engine gain otherwise updates only on the next flight tick.
	g.score_audio.drive(0,0,false,0)

func open(g):
	previous = g.mode
	cursor = SCALE
	g.change("settings")

func input(g,k:Key):
	match k:
		KEY_UP,KEY_DOWN:
			var direction := 1 if k==KEY_DOWN else -1
			cursor = posmod(cursor+direction,KEYS.size())
			if handheld and cursor==VSYNC: cursor += direction
		KEY_LEFT,KEY_RIGHT:
			var delta:int = STEP[cursor]*(1 if k==KEY_RIGHT else -1)
			values[cursor] = clampi(values[cursor]+delta,LOW[cursor],limits[cursor])
			if handheld and cursor==AA and values[AA]==1: values[AA] += delta
			apply(g)
			if cursor in [MASTER,EFFECTS]: g.score_audio.play("buy")
		KEY_R:
			values = defaults.duplicate()
			apply(g)
		KEY_ENTER,KEY_KP_ENTER:
			committed = values.duplicate()
			g.change(previous)
		KEY_ESCAPE:
			values = committed.duplicate()
			apply(g)
			g.change(previous)

func value_label(i:int)->String:
	var n:int = values[i]
	match i:
		SCALE: return "NATIVE" if n==100 else ("%d%%"%n if handheld or not fsr_available else "FSR   %d%%"%n)
		AA: return AA_NAMES[n]
		VSYNC: return "ON" if n else "OFF"
		CAP: return "%d FPS"%caps[n] if n else "UNCAPPED"
	return "%d%%"%n if n else "OFF"

# Menu input is already transformed out of the safe-area and action bar.
const MOBILE_ROWS = [SCALE,AA,GLOW,CAP,MASTER,MUSIC,EFFECTS,MOTION]

func tile(size:Vector2,i:int)->Rect2:
	var width := minf(1360.,size.x-100.)
	var origin := size*.5-Vector2(width*.5,202)
	return Rect2(origin+Vector2((i>>2)*(width*.5+9),(i%4)*108),Vector2(width*.5-18,99))

func touch(g,pos:Vector2):
	if not handheld: return
	var size:Vector2 = g.get_viewport().get_visible_rect().size
	for i in MOBILE_ROWS.size():
		var box := tile(size,i)
		if not box.has_point(pos): continue
		cursor = MOBILE_ROWS[i]
		var local := pos-box.position
		if local.x<78: input(g,KEY_LEFT)
		elif local.x>box.size.x-78: input(g,KEY_RIGHT)
		elif cursor>=MASTER and local.y>=45:
			var ratio := clampf((local.x-100.)/(box.size.x-200.),0.,1.)
			values[cursor] = roundi(ratio*20)*5
			apply(g)
			if cursor in [MASTER,EFFECTS]: g.score_audio.play("buy")
		return

func draw_mobile(h):
	var a := tile(h.size,0).position
	var b := tile(h.size,7).end
	var out:Vector2i = h.get_window().size
	var internal := Vector2i(Vector2(out)*values[SCALE]*.01)
	h.draw_rect(Rect2(Vector2.ZERO,h.size),Color("030b19bd"))
	h.label("SETTINGS",a+Vector2(0,-40),32)
	h.label("PREVIEW" if values!=committed else "SAVED",a+Vector2(205,-42),19,h.AMBER if values!=committed else h.AQUA)
	h.label("3D   %d x %d     /     OUTPUT   %d x %d     /     %d FPS"%[internal.x,internal.y,out.x,out.y,Engine.get_frames_per_second()],Vector2(b.x,a.y-42),20,h.ICE,1)
	for i in MOBILE_ROWS.size():
		var box := tile(h.size,i)
		var id:int = MOBILE_ROWS[i]
		var ink:Color = h.AQUA if id==cursor else h.ICE
		h.draw_rect(box,h.INK)
		h.dock.stripe(h,box.position,box.size.x,box.size.y,h.AQUA,id==cursor)
		var y := box.get_center().y+8.
		h.label("−",Vector2(box.position.x+39,y),31,ink if values[id]>LOW[id] else h.FAINT,.5)
		h.label("+",Vector2(box.end.x-39,y),31,ink if values[id]<limits[id] else h.FAINT,.5)
		h.label(LABELS[id],box.position+Vector2(97,36),21,ink)
		h.label(value_label(id),Vector2(box.end.x-97,box.position.y+36),21,ink,1)
		var ratio:float = float(values[id]-LOW[id])/(limits[id]-LOW[id])
		h.meter(box.position+Vector2(100,63),box.size.x-200,10,ratio,ink,20 if id>=MASTER else 1)
	var hint:String = "MSAA smooths geometric edges. Turn it off to save GPU time." if cursor==AA else HINTS[cursor]
	h.label(hint,Vector2(h.size.x*.5,b.y+54),20,h.ICE,.5)

func draw(h):
	if handheld:
		draw_mobile(h)
		return
	var p := Vector2(h.size.x*.5-564,h.size.y*.5-295)
	h.draw_rect(Rect2(Vector2.ZERO,h.size),Color("030b19a0"))
	h.draw_rect(Rect2(p-Vector2(20,20),Vector2(588,551)),h.INK)
	h.label("SETTINGS",p+Vector2(0,35),32)
	h.label("PREVIEW" if values!=committed else "SAVED",p+Vector2(548,34),15,h.AMBER if values!=committed else h.AQUA,1)
	h.draw_line(p+Vector2(0,55),p+Vector2(548,55),h.FAINT)
	for i in KEYS.size():
		var row := p+Vector2(0,69+i*48+(13 if i>=MASTER else 0))
		if i==MASTER: h.draw_line(row-Vector2(0,10),row+Vector2(548,-10),h.FAINT)
		var ink:Color = h.AQUA if i==cursor else h.ICE
		h.dock.stripe(h,row,548,44,h.AQUA,i==cursor)
		h.label(LABELS[i],row+Vector2(16,30),17,ink)
		if i>=MASTER: h.meter(row+Vector2(188,21),165,6,values[i]*.01,ink,20)
		h.label(value_label(i),row+Vector2(453,30),17,ink,.5)
		if i==cursor:
			if values[i]>LOW[i]: h.label("<",row+Vector2(373,30),17,ink)
			if values[i]<limits[i]: h.label(">",row+Vector2(520,30),17,ink)
	var q := p+Vector2(600,0)
	h.draw_rect(Rect2(q,Vector2(528,103)),h.INK)
	h.label("OUTPUT",q+Vector2(20,28),14,h.STEEL)
	h.label("3D TARGET",q+Vector2(206,28),14,h.STEEL)
	h.label("LIVE FPS",q+Vector2(508,28),14,h.STEEL,1)
	var out:Vector2i = h.get_window().size
	var internal := Vector2i(Vector2(out)*values[SCALE]*.01)
	h.label("%d x %d"%[out.x,out.y],q+Vector2(20,60),21)
	h.label("%d x %d"%[internal.x,internal.y],q+Vector2(206,60),21,h.AQUA)
	h.label(str(Engine.get_frames_per_second()),q+Vector2(508,60),21,h.AQUA,1)
	h.label("Preview includes menu overhead. Flight performance may vary.",q+Vector2(20,87),14,h.STEEL)
	h.draw_rect(Rect2(p+Vector2(-20,537),Vector2(1168,76)),h.INK)
	h.label(HINTS[cursor],p+Vector2(564,564),16,h.ICE,.5)
	h.label("UP / DOWN   Select       LEFT / RIGHT   Adjust       R   Defaults       ENTER   Save       ESC   Revert",p+Vector2(564,596),16,h.AQUA,.5)
